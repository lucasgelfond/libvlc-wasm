/*****************************************************************************
 * webcodecs.c: video decoder backed by the browser's WebCodecs
 *****************************************************************************
 * Copyright (C) 2026 Lucas Gelfond
 *
 * SPDX-License-Identifier: MIT
 * See LICENSE at the root of the libvlc-wasm repository. Linked into VLC,
 * which is (L)GPL, the resulting binary is distributed under the GPL.
 *****************************************************************************/

/*
 * webcodecs: a VLC video decoder backed by the browser's WebCodecs
 * VideoDecoder, i.e. the platform's (usually hardware) H.264/HEVC/VP9/AV1
 * decoders instead of FFmpeg/dav1d compiled to wasm.
 *
 * WebCodecs is asynchronous and lives in a JS event loop, while VLC's decoder
 * threads run C code that never yields to one. So the VideoDecoder lives on
 * the Emscripten main runtime thread (our Worker, which is otherwise idle):
 * this module posts it packets with MAIN_THREAD_ASYNC_EM_ASM and never waits
 * on it except for backpressure, open and drain. Decoded frames are copied
 * straight into wasm memory by VideoFrame.copyTo() on that thread, handed back
 * through wv_wc_push(), and turned into ordinary VLC pictures here, so every
 * video output and filter keeps working.
 *
 * The JS half is Module.wvWc in packages/core/src/engine.js. When the browser
 * cannot decode a stream (or has no WebCodecs, as under Node), Open fails and
 * VLC falls back to avcodec on its own.
 */
#ifdef HAVE_CONFIG_H
# include "config.h"
#endif

#include <emscripten.h>
#include <stdatomic.h>
#include <string.h>

#include <vlc_common.h>
#include <vlc_plugin.h>
#include <vlc_codec.h>
#include <vlc_picture.h>

#include "shared.h"

#define MAX_QUEUED   16   /* decoded frames waiting for the decoder thread */
#define MAX_INFLIGHT 6    /* packets submitted but not yet decoded */

typedef struct
{
    uint8_t *data;       /* malloc'd by JS, freed here */
    vlc_fourcc_t chroma;
    unsigned width, height, planes;
    unsigned offset[4], stride[4];
    int64_t ts;
    int colour; /* WV_COLOUR_* bits */
} wc_frame_t;

typedef struct
{
    vlc_mutex_t lock;
    vlc_cond_t  wait;
    wc_frame_t  queue[MAX_QUEUED];
    unsigned    queued;
    int         inflight;
    uint32_t    gen;       /* bumped on every flush; stale frames are dropped */
    int         open_result;  /* 0 pending, 1 ok, -1 failed */
    bool        drained;
    bool        failed;
    bool        need_key;
    bool        verified;  /* the browser has decoded a first frame */
    uint8_t    *xps;       /* Annex B parameter sets for key frames (H.264/HEVC) */
    uint8_t    *description; /* avcC/hvcC, read by JS in open() */
    unsigned    nal_length; /* NAL length-prefix size (avcC/hvcC), 0 for Annex B */
    size_t      xps_size;
    char       *codec;
    vlc_fourcc_t out_chroma;
    unsigned    out_w, out_h;
    int         out_colour;
    /* Throughput, for the player's performance readout (shared.h). */
    wv_decode_stats_t *stats;
    vlc_tick_t  last_output;
    bool        backlog;     /* at the last output, packets were waiting */
} decoder_sys_t;

/* The browser's decoder is a black box that holds frames until later packets
 * arrive (to put them in display order), so the time from a packet to its
 * frame says nothing: while playback paces the input, every frame comes out
 * just after the next packet goes in. Only while it has a backlog -- as many
 * packets in flight as Decode lets it have, far more than it holds for
 * reordering -- is it decoding flat out, and then the gaps between its frames
 * are its throughput. That happens when VLC catches up (after opening, or
 * decoding up to a seek's target) rather than while it keeps pace, so the
 * figure is only updated then. Called with the lock held, after a frame. */
static void count_output(decoder_sys_t *sys)
{
    vlc_tick_t now = vlc_tick_now();
    if (sys->backlog) {
        atomic_fetch_add(&sys->stats->busy_us, US_FROM_VLC_TICK(now - sys->last_output));
        atomic_fetch_add(&sys->stats->frames, 1);
    }
    sys->last_output = now;
    sys->backlog = sys->inflight >= MAX_INFLIGHT - 1;
}

/* --- called from JS, on the runtime thread ------------------------------- */

EMSCRIPTEN_KEEPALIVE void wv_wc_opened(decoder_sys_t *sys, int ok)
{
    vlc_mutex_lock(&sys->lock);
    sys->open_result = ok ? 1 : -1;
    vlc_cond_broadcast(&sys->wait);
    vlc_mutex_unlock(&sys->lock);
}

/* A decoded frame, copied into data (malloc'd by JS, ours now). format is an
 * enum wv_layout; colour is WV_COLOUR_* bits (WV_COLOUR_KNOWN if the frame
 * described itself). */
EMSCRIPTEN_KEEPALIVE void wv_wc_push(decoder_sys_t *sys, uint32_t gen, uint8_t *data,
                                     int format, unsigned w, unsigned h, double ts,
                                     unsigned o0, unsigned s0, unsigned o1, unsigned s1,
                                     unsigned o2, unsigned s2, int colour)
{
    static const vlc_fourcc_t chroma[WV_LAYOUT_COUNT] = {
        [WV_LAYOUT_I420] = VLC_CODEC_I420,
        [WV_LAYOUT_I422] = VLC_CODEC_I422,
        [WV_LAYOUT_I444] = VLC_CODEC_I444,
        [WV_LAYOUT_NV12] = VLC_CODEC_NV12,
        [WV_LAYOUT_I420_10] = VLC_CODEC_I420_10L,
        [WV_LAYOUT_RGBX] = VLC_CODEC_RGBX,
        [WV_LAYOUT_BGRX] = VLC_CODEC_BGRX,
    };
    static const unsigned planes[WV_LAYOUT_COUNT] = {
        [WV_LAYOUT_I420] = 3, [WV_LAYOUT_I422] = 3, [WV_LAYOUT_I444] = 3,
        [WV_LAYOUT_NV12] = 2, [WV_LAYOUT_I420_10] = 3,
        [WV_LAYOUT_RGBX] = 1, [WV_LAYOUT_BGRX] = 1,
    };
    vlc_mutex_lock(&sys->lock);
    if (gen != sys->gen) {
        vlc_mutex_unlock(&sys->lock);
        free(data);
        return;
    }
    if (sys->inflight > 0)
        sys->inflight--;
    if (sys->queued == MAX_QUEUED || format < 0 || format >= WV_LAYOUT_COUNT) {
        /* Wake Decode() if it was waiting on inflight backpressure. */
        vlc_cond_broadcast(&sys->wait);
        vlc_mutex_unlock(&sys->lock);
        free(data);
        return;
    }
    wc_frame_t *f = &sys->queue[sys->queued++];
    *f = (wc_frame_t) {
        .data = data, .chroma = chroma[format], .width = w, .height = h,
        .planes = planes[format], .offset = { o0, o1, o2 }, .stride = { s0, s1, s2 },
        .ts = (int64_t)ts, .colour = colour,
    };
    if (sys->stats != NULL)
        count_output(sys);
    vlc_cond_broadcast(&sys->wait);
    vlc_mutex_unlock(&sys->lock);
}

EMSCRIPTEN_KEEPALIVE void wv_wc_drained(decoder_sys_t *sys, uint32_t gen)
{
    vlc_mutex_lock(&sys->lock);
    if (gen == sys->gen) {
        sys->drained = true;
        sys->inflight = 0;
        sys->backlog = false;
    }
    vlc_cond_broadcast(&sys->wait);
    vlc_mutex_unlock(&sys->lock);
}

EMSCRIPTEN_KEEPALIVE void wv_wc_error(decoder_sys_t *sys)
{
    vlc_mutex_lock(&sys->lock);
    sys->failed = true;
    vlc_cond_broadcast(&sys->wait);
    vlc_mutex_unlock(&sys->lock);
}

/* --- decoder thread -------------------------------------------------------- */

static void output_frame(decoder_t *dec, wc_frame_t *f)
{
    decoder_sys_t *sys = dec->p_sys;
    if (f->chroma != sys->out_chroma || f->width != sys->out_w || f->height != sys->out_h ||
        f->colour != sys->out_colour) {
        video_format_t *v = &dec->fmt_out.video;
        /* The browser's decoder knows the frame's colour description (a
         * hardware decoder may even hand back full range from a limited
         * stream); trust it over the container's. */
        if (f->colour & WV_COLOUR_KNOWN) {
            v->color_range = (f->colour & WV_COLOUR_FULL_RANGE) ? COLOR_RANGE_FULL
                                                                : COLOR_RANGE_LIMITED;
            switch ((f->colour >> WV_COLOUR_MATRIX_SHIFT) & 0xf) {
            case WV_MATRIX_BT601:  v->space = COLOR_SPACE_BT601; break;
            case WV_MATRIX_BT709:  v->space = COLOR_SPACE_BT709; break;
            case WV_MATRIX_BT2020: v->space = COLOR_SPACE_BT2020; break;
            default: break;
            }
        }
        sys->out_colour = f->colour;
        dec->fmt_out.i_codec = f->chroma;
        v->i_chroma = f->chroma;
        v->i_width = v->i_visible_width = f->width;
        v->i_height = v->i_visible_height = f->height;
        v->i_x_offset = v->i_y_offset = 0;
        if (!v->i_sar_num || !v->i_sar_den) {
            v->i_sar_num = dec->fmt_in->video.i_sar_num ? dec->fmt_in->video.i_sar_num : 1;
            v->i_sar_den = dec->fmt_in->video.i_sar_den ? dec->fmt_in->video.i_sar_den : 1;
        }
        if (decoder_UpdateVideoFormat(dec) != 0) {
            msg_Err(dec, "cannot set up output for %4.4s %ux%u", (char *)&f->chroma, f->width, f->height);
            free(f->data);
            return;
        }
        sys->out_chroma = f->chroma;
        sys->out_w = f->width;
        sys->out_h = f->height;
    }

    picture_t *pic = decoder_NewPicture(dec);
    if (pic == NULL) {
        free(f->data);
        return;
    }
    for (unsigned k = 0; k < f->planes && k < (unsigned)pic->i_planes; k++) {
        plane_t *p = &pic->p[k];
        const uint8_t *src = f->data + f->offset[k];
        unsigned rows = p->i_visible_lines;
        unsigned bytes = __MIN((unsigned)p->i_visible_pitch, f->stride[k]);
        for (unsigned y = 0; y < rows; y++)
            memcpy(p->p_pixels + (size_t)y * p->i_pitch, src + (size_t)y * f->stride[k], bytes);
    }
    free(f->data);
    pic->date = f->ts;
    pic->b_progressive = true;
    decoder_QueueVideo(dec, pic);
}

/* Moves decoded frames out from under the lock and queues them. */
static void output_ready(decoder_t *dec)
{
    decoder_sys_t *sys = dec->p_sys;
    wc_frame_t ready[MAX_QUEUED];
    vlc_mutex_lock(&sys->lock);
    unsigned n = sys->queued;
    memcpy(ready, sys->queue, n * sizeof(*ready));
    sys->queued = 0;
    vlc_mutex_unlock(&sys->lock);
    for (unsigned k = 0; k < n; k++)
        output_frame(dec, &ready[k]);
}

/* Copies a packet for JS. In Annex B mode, key frames get the parameter sets
 * from p_extra prepended: a VideoDecoder only recognises a key frame that
 * carries them in-band. */
static uint8_t *packet_copy(decoder_t *dec, const block_t *block, bool key, size_t *size)
{
    decoder_sys_t *sys = dec->p_sys;
    size_t extra = key ? sys->xps_size : 0;
    uint8_t *buf = malloc(extra + block->i_buffer);
    if (buf == NULL)
        return NULL;
    if (extra)
        memcpy(buf, sys->xps, extra);
    memcpy(buf + extra, block->p_buffer, block->i_buffer);
    *size = extra + block->i_buffer;
    return buf;
}

/* Whether an H.264/HEVC access unit starts a coded video sequence. Blocks
 * from demuxers that hand over whole samples (MP4) skip the packetizer and
 * carry no BLOCK_FLAG_TYPE_I, so read the NAL unit types instead. */
static bool IsRandomAccess(const decoder_sys_t *sys, vlc_fourcc_t codec,
                           const uint8_t *p, size_t size)
{
    const size_t len = sys->nal_length;
    size_t i = 0;
    while (i < size) {
        size_t nal_size;
        if (len) {
            if (size - i < len)
                break;
            nal_size = 0;
            for (size_t k = 0; k < len; k++)
                nal_size = (nal_size << 8) | p[i + k];
            i += len;
            if (nal_size == 0 || nal_size > size - i)
                break;
        } else {
            /* Annex B: skip to the byte after the next start code. */
            while (i + 3 <= size && !(p[i] == 0 && p[i + 1] == 0 && p[i + 2] == 1))
                i++;
            if (i + 3 > size)
                break;
            i += 3;
            nal_size = 1;
        }
        if (i >= size)
            break;
        if (codec == VLC_CODEC_H264) {
            if ((p[i] & 0x1f) == 5) /* IDR slice */
                return true;
        } else {
            unsigned type = (p[i] >> 1) & 0x3f;
            if (type >= 16 && type <= 21) /* BLA, IDR, CRA */
                return true;
        }
        i += nal_size;
    }
    return false;
}

static int Decode(decoder_t *dec, block_t *block)
{
    decoder_sys_t *sys = dec->p_sys;

    if (block == NULL) {
        /* Drain: flush the VideoDecoder, then hand over everything it had. */
        vlc_mutex_lock(&sys->lock);
        sys->drained = false;
        uint32_t gen = sys->gen;
        vlc_mutex_unlock(&sys->lock);
        MAIN_THREAD_ASYNC_EM_ASM({ Module["wvWc"].drain($0, $1); }, sys, gen);
        vlc_tick_t deadline = vlc_tick_now() + VLC_TICK_FROM_SEC(5);
        vlc_mutex_lock(&sys->lock);
        while (!sys->drained && !sys->failed)
            if (vlc_cond_timedwait(&sys->wait, &sys->lock, deadline))
                break;
        vlc_mutex_unlock(&sys->lock);
        /* VideoDecoder.flush() leaves it expecting a key frame. */
        sys->need_key = true;
        output_ready(dec);
        return VLCDEC_SUCCESS;
    }

    vlc_mutex_lock(&sys->lock);
    bool failed = sys->failed;
    vlc_mutex_unlock(&sys->lock);
    if (failed) {
        /* Hand the stream to the next decoder (avcodec, dav1d): mark this
         * ES so Open refuses it, and leave the block untouched for it. */
        msg_Warn(dec, "WebCodecs failed on %s, falling back", sys->codec);
        var_Create(dec, "webcodecs-failed", VLC_VAR_VOID);
        return VLCDEC_RELOAD;
    }
    if (block->i_flags & BLOCK_FLAG_CORRUPTED) {
        block_Release(block);
        return VLCDEC_SUCCESS;
    }
    const vlc_fourcc_t fourcc = dec->fmt_in->i_codec;
    bool key = (block->i_flags & BLOCK_FLAG_TYPE_I) != 0;
    if (!key && (fourcc == VLC_CODEC_H264 || fourcc == VLC_CODEC_HEVC))
        key = IsRandomAccess(sys, fourcc, block->p_buffer, block->i_buffer);
    /* A VideoDecoder rejects anything but a key frame after configure/reset.
     * Packetizers do not flag key frames for every codec; after the first
     * packet we stop insisting and let the decoder judge. */
    if (sys->need_key && !key && fourcc != VLC_CODEC_VP9 && fourcc != VLC_CODEC_AV1) {
        if (!sys->verified) {
            /* The stream does not start on a random access point (intra
             * refresh, or a cut starting on a non-IDR picture): WebCodecs
             * would drop everything until an IDR that may never come, while
             * avcodec recovers. Hand it over with this very block. */
            msg_Dbg(dec, "%s does not start on a key frame, falling back", sys->codec);
            var_Create(dec, "webcodecs-failed", VLC_VAR_VOID);
            return VLCDEC_RELOAD;
        }
        block_Release(block);
        return VLCDEC_SUCCESS;
    }
    if (sys->need_key)
        key = true;
    sys->need_key = false;

    vlc_tick_t ts = block->i_pts != VLC_TICK_INVALID ? block->i_pts : block->i_dts;

    if (!sys->verified) {
        /* isConfigSupported() can say yes to a stream the platform decoder
         * then rejects (Chromium without proprietary codecs does for H.264).
         * Try the first key frame on a throwaway VideoDecoder -- flushing the
         * real one would make it demand another key frame -- and fall back
         * with this very block untouched if no picture comes out. */
        size_t probe_size;
        uint8_t *probe = packet_copy(dec, block, true, &probe_size);
        if (probe == NULL) {
            block_Release(block);
            return VLCDEC_SUCCESS;
        }
        vlc_mutex_lock(&sys->lock);
        sys->open_result = 0;
        vlc_mutex_unlock(&sys->lock);
        MAIN_THREAD_ASYNC_EM_ASM({ Module["wvWc"].verify($0, $1, $2, $3); },
                                 sys, probe, (int)probe_size, (double)ts);
        vlc_tick_t until = vlc_tick_now() + VLC_TICK_FROM_SEC(2);
        vlc_mutex_lock(&sys->lock);
        while (sys->open_result == 0)
            if (vlc_cond_timedwait(&sys->wait, &sys->lock, until))
                break;
        bool ok = sys->open_result == 1;
        vlc_mutex_unlock(&sys->lock);
        if (!ok) {
            msg_Warn(dec, "WebCodecs produced no picture for %s, falling back", sys->codec);
            var_Create(dec, "webcodecs-failed", VLC_VAR_VOID);
            return VLCDEC_RELOAD; /* the same block goes to the next decoder */
        }
        sys->verified = true;
    }

    size_t size;
    uint8_t *copy = packet_copy(dec, block, key, &size);
    if (copy == NULL) {
        block_Release(block);
        return VLCDEC_SUCCESS;
    }

    vlc_mutex_lock(&sys->lock);
    sys->inflight++;
    uint32_t gen = sys->gen;
    vlc_mutex_unlock(&sys->lock);
    MAIN_THREAD_ASYNC_EM_ASM({ Module["wvWc"].decode($0, $1, $2, $3, $4, $5); },
                             sys, gen, copy, (int)size, (double)ts, key);
    block_Release(block);

    /* Backpressure: the browser decodes ahead happily, but VLC's clock and
     * picture pool expect a decoder to keep only a handful of frames. */
    vlc_mutex_lock(&sys->lock);
    vlc_tick_t deadline = vlc_tick_now() + VLC_TICK_FROM_MS(500);
    while (sys->inflight > MAX_INFLIGHT && !sys->failed && sys->queued == 0)
        if (vlc_cond_timedwait(&sys->wait, &sys->lock, deadline))
            break;
    vlc_mutex_unlock(&sys->lock);

    output_ready(dec);
    /* A failure seen here is handled on the next call, which hands that
     * block to the next decoder (VLCDEC_RELOAD); VLCDEC_ECRITICAL would stop
     * video altogether. */
    return VLCDEC_SUCCESS;
}

static void Flush(decoder_t *dec)
{
    decoder_sys_t *sys = dec->p_sys;
    vlc_mutex_lock(&sys->lock);
    sys->gen++;
    uint32_t gen = sys->gen;
    for (unsigned k = 0; k < sys->queued; k++)
        free(sys->queue[k].data);
    sys->queued = 0;
    sys->inflight = 0;
    sys->backlog = false;
    sys->need_key = true;
    vlc_mutex_unlock(&sys->lock);
    MAIN_THREAD_ASYNC_EM_ASM({ Module["wvWc"].reset($0, $1); }, sys, gen);
}

/* WebCodecs codec strings. Profile and level only have to be plausible:
 * support is decided on the codec family and the decoder reads the real
 * parameters from the stream. */
static char *codec_string(const es_format_t *fmt)
{
    char *s = NULL;
    int profile = fmt->i_profile, level = fmt->i_level;
    switch (fmt->i_codec) {
    case VLC_CODEC_H264:
        /* High 10, 4:2:2, 4:4:4 (Predictive or CAVLC intra): browsers'
         * software H.264 decoders are 8-bit 4:2:0 only, and some accept the
         * configuration and then output nothing. avcodec decodes these. */
        if (profile == 110 || profile == 122 || profile == 244 || profile == 44)
            return NULL;
        if (profile <= 0) profile = 100;
        if (level <= 0) level = 51;
        if (asprintf(&s, "avc1.%02X00%02X", profile & 0xff, level & 0xff) < 0) s = NULL;
        break;
    case VLC_CODEC_HEVC:
        if (profile <= 0) profile = 1;
        if (level <= 0) level = 153;
        if (asprintf(&s, "hev1.%d.%d.L%d.B0", profile, profile == 2 ? 4 : 6, level) < 0) s = NULL;
        break;
    case VLC_CODEC_VP9:
        if (profile < 0) profile = 0;
        if (asprintf(&s, "vp09.%02d.51.%s", profile, profile >= 2 ? "10" : "08") < 0) s = NULL;
        break;
    case VLC_CODEC_AV1:
        if (profile < 0) profile = 0;
        if (asprintf(&s, "av01.%d.15M.08", profile) < 0) s = NULL;
        break;
    default:
        break;
    }
    return s;
}

static int Open(vlc_object_t *obj)
{
    decoder_t *dec = (decoder_t *)obj;
    if (!var_InheritBool(dec, "webcodecs") || var_Type(dec, "webcodecs-failed") != 0)
        return VLC_EGENERIC;
    char *codec = codec_string(dec->fmt_in);
    if (codec == NULL)
        return VLC_EGENERIC;

    decoder_sys_t *sys = calloc(1, sizeof(*sys));
    if (unlikely(sys == NULL)) {
        free(codec);
        return VLC_ENOMEM;
    }
    vlc_mutex_init(&sys->lock);
    vlc_cond_init(&sys->wait);
    sys->codec = codec;
    sys->need_key = true;
    dec->p_sys = sys;

    /* Two bitstream shapes reach an H.264/HEVC decoder in VLC 4. From MP4 and
     * Matroska: length-prefixed NAL units with avcC/hvcC in p_extra, which is
     * exactly WebCodecs' "AVC/HEVC format": pass it as the description and
     * send blocks untouched. From TS/ES: Annex B, where p_extra (if any) holds
     * start-code-prefixed parameter sets to repeat in front of key frames. */
    const es_format_t *in = dec->fmt_in;
    const void *description = NULL;
    size_t description_size = 0;
    if ((in->i_codec == VLC_CODEC_H264 || in->i_codec == VLC_CODEC_HEVC) && in->i_extra > 4) {
        const uint8_t *e = in->p_extra;
        if (e[0] == 1) {
            /* A copy: JS reads it asynchronously, after Open may have
             * returned and fmt_in gone. */
            sys->description = malloc(in->i_extra);
            if (sys->description != NULL) {
                memcpy(sys->description, e, in->i_extra);
                description = sys->description;
                description_size = in->i_extra;
            }
            if (in->i_codec == VLC_CODEC_H264)
                sys->nal_length = (e[4] & 3) + 1;
            else if (in->i_extra > 21)
                sys->nal_length = (e[21] & 3) + 1;
            else
                sys->nal_length = 4;
        } else if (e[0] == 0 && e[1] == 0 && (e[2] == 1 || (e[2] == 0 && e[3] == 1))) {
            sys->xps = malloc(in->i_extra);
            if (sys->xps) { memcpy(sys->xps, e, in->i_extra); sys->xps_size = in->i_extra; }
        }
    }

    const video_format_t *v = &dec->fmt_in->video;
    MAIN_THREAD_ASYNC_EM_ASM({ Module["wvWc"].open($0, UTF8ToString($1), $2, $3, $4, $5); },
                             sys, codec, v->i_width, v->i_height, description, (int)description_size);
    vlc_tick_t deadline = vlc_tick_now() + VLC_TICK_FROM_SEC(3);
    vlc_mutex_lock(&sys->lock);
    while (sys->open_result == 0)
        if (vlc_cond_timedwait(&sys->wait, &sys->lock, deadline))
            break;
    int result = sys->open_result;
    vlc_mutex_unlock(&sys->lock);
    if (result != 1) {
        msg_Dbg(dec, "WebCodecs cannot decode %s here", codec);
        /* JS may not have answered yet: it frees sys when it is done. */
        MAIN_THREAD_ASYNC_EM_ASM({ Module["wvWc"].close($0); }, sys);
        return VLC_EGENERIC;
    }
    msg_Dbg(dec, "decoding %s with WebCodecs", codec);
    sys->stats = var_InheritAddress(dec, "webcodecs-stats");
    if (sys->stats != NULL)
        atomic_fetch_add(&sys->stats->active, 1);

    es_format_Copy(&dec->fmt_out, dec->fmt_in);
    dec->fmt_out.i_cat = VIDEO_ES;
    dec->pf_decode = Decode;
    dec->pf_flush = Flush;
    return VLC_SUCCESS;
}

static void Close(vlc_object_t *obj)
{
    decoder_t *dec = (decoder_t *)obj;
    decoder_sys_t *sys = dec->p_sys;
    if (sys->stats != NULL)
        atomic_fetch_sub(&sys->stats->active, 1);
    vlc_mutex_lock(&sys->lock);
    sys->gen++; /* anything still in flight is dropped by wv_wc_push */
    sys->stats = NULL; /* the player's, which may go before JS frees sys */
    for (unsigned k = 0; k < sys->queued; k++)
        free(sys->queue[k].data);
    sys->queued = 0;
    vlc_mutex_unlock(&sys->lock);
    /* wv_wc_push checks the generation, and JS frees sys (wv_wc_free) once
     * nothing it has in flight can call back into it. */
    MAIN_THREAD_ASYNC_EM_ASM({ Module["wvWc"].close($0); }, sys);
}

/* The only place sys is freed: JS calls it once close() has run there and
 * every call it had in flight (open, verify, drain, frame copies) has settled,
 * so no callback can reach sys afterwards -- even when C gave up waiting. */
EMSCRIPTEN_KEEPALIVE void wv_wc_free(decoder_sys_t *sys)
{
    for (unsigned k = 0; k < sys->queued; k++)
        free(sys->queue[k].data);
    free(sys->codec);
    free(sys->xps);
    free(sys->description);
    free(sys);
}

#define WEBCODECS_TEXT N_("Use WebCodecs")
#define WEBCODECS_LONGTEXT N_("Decode H.264, HEVC, VP9 and AV1 with the " \
    "browser's decoders when it can.")

vlc_module_begin()
    set_shortname(N_("WebCodecs"))
    set_description(N_("WebCodecs (browser / hardware) video decoder"))
    set_capability("video decoder", 20000) /* above dav1d (10000) and avcodec */
    set_subcategory(SUBCAT_INPUT_VCODEC)
    add_bool("webcodecs", true, WEBCODECS_TEXT, WEBCODECS_LONGTEXT)
    set_callbacks(Open, Close)
vlc_module_end()
