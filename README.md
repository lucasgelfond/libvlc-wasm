# libvlc-wasm

**Run VLC in the browser with WebAssembly.** `libvlc-wasm` compiles VLC 4's playback engine (`libvlc`) to WebAssembly and offers it as a JavaScript/TypeScript SDK (plus a drop-in `<vlc-player>` web component). Play MKV, AVI, WMV, RealMedia/RMVB, FLV, MPEG-TS, ProRes, chiptunes, and even clickable DVD/Blu-ray ISO menus — formats that HTML5 `<video>` [cannot handle natively](https://libvlc.lucasgelfond.online/formats) — directly in the browser with no extension or server transcoding:

![A DVD's menus, clicked through in the browser](docs/demo.gif)

It pairs VLC's demuxers, clock, audio pipeline, and subtitle renderer (`libass`/FreeType) with WebGL2 rendering, Web Audio, and **WebCodecs** hardware-accelerated decoding (falling back seamlessly to FFmpeg/dav1d). Files are never loaded whole into memory — local `File`s and HTTP URLs use on-demand seeks / range requests so memory stays flat on multi-GB videos. It decodes native-codec streams at >600 fps on my M5 MacBook Pro, stays several multiples ahead of realtime on legacy software-decoded codecs, and avoids the transcode-then-play overhead of `ffmpeg.wasm`.

## Comparisons to other work

`libvlc-wasm` exceeds native VLC 3 compatibility on our curated test corpus (86/94 full passes; 89/94 playable in Chromium, WebKit, and Firefox) and is near parity with VLC 4. See the full [format compatibility matrix](https://libvlc.lucasgelfond.online/formats), [FFmpeg FATE & test coverage](https://libvlc.lucasgelfond.online/tests), [speed benchmarks](https://libvlc.lucasgelfond.online/benchmarks), and [side-by-side comparisons](https://libvlc.lucasgelfond.online/compare) vs. `ffmpeg.wasm`, `vlc.js`, `libav.js`, `web-demuxer`, `mediabunny`, `ogv.js`, `jsmpeg`, and `hls.js`.

There's prior art for `vlc.js` / VLC in the browser ([jbk/vlc.js](https://code.videolan.org/jbk/vlc.js), [addyosmani/vlc.js](https://github.com/addyosmani/vlc.js), [Krowemoh/vlc.js](https://github.com/Krowemoh/vlc.js), [webvlc](https://github.com/addyosmani/webvlc)), most of which use an older, prebuilt WASM bundle. Inspired by [ffmpeg.wasm](https://github.com/ffmpegwasm/ffmpeg.wasm), which I co-maintain, `libvlc-wasm` includes the tooling to rebuild from VLC source code plus an automated testing harness so bumping commits or changing patches doesn't require lots of manual checks.

- **vs. `ffmpeg.wasm`**: `ffmpeg.wasm` runs the FFmpeg CLI to transcode files before `<video>` can play them. `libvlc-wasm` plays media directly in-page with A/V sync and styled subtitles (~42 ms to first frame in our showdown benchmark vs. waiting for a transcode). Need browser video transcoding or remuxing? Install the optional [`libvlc-wasm-sout`](https://www.npmjs.com/package/libvlc-wasm-sout) package.
- **vs. `hls.js` / Shaka / `dash.js`**: MSE players only decode codecs the browser natively supports. `libvlc-wasm` plays legacy and obscure codecs in WebAssembly while still using WebCodecs when the browser can hardware-decode them.

## Supported formats

Interactive matrix comparing Chrome, Safari, Firefox, VLC 3, VLC 4, `ffmpeg.wasm`, and `vlc.js`: **[libvlc.lucasgelfond.online/formats](https://libvlc.lucasgelfond.online/formats)**.

Verified playback highlights from our test corpus (86/94 samples passing full video, audio, and subtitle checks):

- **Modern & everyday**: MP4 (H.264, HEVC, AV1, Dolby Vision), WebM (VP8, VP9, AV1), MKV (H.264), QuickTime (ProRes), AVI (MPEG-4), MP3, AAC (`.m4a`), FLAC, WAV, Ogg Vorbis, Opus
- **RealMedia**: RealVideo 2/3/G2, RealMedia VBR (`.rmvb`), RealAudio (Cook, SIPR, 28.8), RealVideo 2 in Matroska
- **Windows Media**: WMV7, WMV8, VC-1 (WMV9), MS-MPEG4 v3, WMA Voice, WMA Lossless, Windows Media Screen
- **AVI-era & QuickTime/3GP**: MS-MPEG4 v1, Cinepak, Indeo 3/4/5, Motion JPEG, On2 VP5/VP6, Sorenson Video 1/3, DVCPRO HD, H.263 + AMR, 3GP, QDesign Music, IMA ADPCM, MACE *(clean Xvid/DivX AVIs also play; two truncated, index-less fixtures fail VLC's AVI demuxer)*
- **MPEG & Flash**: MPEG-1, interlaced MPEG-2, DVD video (VOB), DTS in MPEG-TS, Flash Video (FLV H.264/VP6), Nellymoser
- **Discs & DRM**: DVD-Video (`.iso` / `VIDEO_TS` folders with interactive menus; unencrypted only, or build with `WITH_DVDCSS=1`), Blu-ray (`.iso`), ClearKey DRM (MP4 CENC)
- **Surround & rare audio**: Dolby Digital (AC-3), E-AC-3, DTS-ES, Dolby TrueHD, MLP, Musepack (SV7/SV8), True Audio (TTA), AMR
- **Subtitles & captions**: ASS/SSA (styled via `libass`), DVD subtitles (VOB), Matroska with VobSub, EIA-608 closed captions, SRT, WebVTT
- **Game & oddball video**: Smacker, Bink, id RoQ, Autodesk FLIC/FLC, NuppelVideo, PlayStation STR
- **Chiptunes, trackers & MIDI**: SNES SPC, NES Sound Format (NSF), Sega Genesis VGM, C64 SID, MIDI (`.mid` with SoundFont), MOD, XM, S3M, IT

## A note on LLMs

I used LLMs, particularly Claude Opus 5.5, very heavily in development here. In essence: I pointed Claude at the libvlc source, a set of obscure-format files to test with, some reference implementations from the internet, and some existing native-library-to-wasm ports like [@uswriting/exiftool](https://github.com/6over3/exiftool), [neslinesli93/qpdf-wasm](https://github.com/neslinesli93/qpdf-wasm), and [dlemstra/magick-wasm](https://github.com/dlemstra/magick-wasm). I steered a bunch throughout re what to include/leave out, how to implement patching / benchmarking / testing. I also built the demo interface, did manual QA, and wrote the words in this README and on the site.

In essence, this is to say: I am greatly indebted to the work that precedes this, particularly the existing libvlc source; little of this is truly "original." I think it remains valuable to publish packages like this because they are composable, reusable, and abstract complexity for other developers. For example, rather than spending a few days wrangling WASM, spending a ton of tokens, and wrangling Claude, other developers can just install the SDK. In any case though: this is very much glue work on top of [lots of phenomenal prior art](https://x.com/garrytan/status/1909255029372203090) (including other vlc.js-in-the-browser implementations).

[AGENTS.md](AGENTS.md) includes a much more verbose description of how the package was constructed, and also how to install / use its API.

### Using this package

```sh
npm install libvlc-wasm          # playback, probing, thumbnails
npm install libvlc-wasm-sout     # optional: transcoding, remuxing, recording
```

**HTML**

```html
<script type="module">import 'libvlc-wasm/element';</script>
<vlc-player src="old-trailer.rm" controls autoplay></vlc-player>
```

**JavaScript**

```js
import { createVLC } from 'libvlc-wasm';

const vlc = await createVLC();                     // one engine per page
const player = await vlc.createPlayer({ canvas }); // draws into a <canvas>
await player.open(fileInput.files[0]);             // File, Blob, bytes or URL
player.on('timeupdate', (t) => console.log(t, player.duration));

console.log(await vlc.probe(file));                // tracks and metadata, no playback
```

**React**

```jsx
import 'libvlc-wasm/element';

export function Video({ src }) {
  return <vlc-player src={src} controls style={{ width: '100%', aspectRatio: '16 / 9' }} />;
}
```

**Svelte**

```svelte
<script>
  import { createVLC } from 'libvlc-wasm';
  let { file } = $props();
  let canvas;
  $effect(() => {
    let player;
    createVLC().then(async (vlc) => {
      player = await vlc.createPlayer({ canvas });
      await player.open(file);
    });
    return () => player?.destroy();
  });
</script>

<canvas bind:this={canvas}></canvas>
```

Note that in any case, pages must be cross-origin isolated so that they can use `SharedArrayBuffer`. Set these two headers on every response:

```
Cross-Origin-Opener-Policy: same-origin
Cross-Origin-Embedder-Policy: require-corp
```

**Node.js (probing & thumbnails)**

```js
import { createVLC } from 'libvlc-wasm/node';

const vlc = await createVLC();
const info = await vlc.probe('video.mkv');               // ffprobe-style metadata & tracks
const { jpeg } = await vlc.thumbnail('video.mkv', { time: 5 });
await vlc.destroy();
```

**Transcoding & remuxing (`libvlc-wasm-sout`)**

```js
import { createVLC } from 'libvlc-wasm';
import sout from 'libvlc-wasm-sout';

const vlc = await createVLC({ engine: sout });
const mp4 = await vlc.transcode(mkvFile, { to: 'mp4', remux: true });
```

## Quick FAQ

- **Is this a VLC browser extension?** No — it's pure WebAssembly + JavaScript that runs inside any cross-origin isolated web page, with nothing to install.
- **Why are `COOP`/`COEP` headers required?** VLC uses pthreads backed by `SharedArrayBuffer`, which browsers only enable when `Cross-Origin-Opener-Policy: same-origin` and `Cross-Origin-Embedder-Policy: require-corp` are set.
- **Can I use it in React, Svelte, or vanilla HTML?** Yes — use the `<vlc-player>` custom element (`libvlc-wasm/element`) or `createVLC()` directly.

More answers: **[libvlc.lucasgelfond.online/faq](https://libvlc.lucasgelfond.online/faq)**.

## Building from source

The build fetches VLC, builds its dependencies (FFmpeg, dav1d, libass, etc). It takes about 20 minutes on my M5 MacBook Pro, probably an hour or so on a CI runner. It needs Docker.

```sh
./build.sh                    # toolchain image, VLC for wasm, link → packages/core/wasm/
./build.sh link               # relink only (a minute or two): after changing native/
PROFILE=debug ./build.sh      # assertions and symbols
VARIANT=sout ./build.sh       # the stream-output build (libvlc-sout.wasm), its own build tree
VLC_COMMIT=<sha> ./build.sh   # try another VLC master commit
WITH_DVDCSS=1 ./build.sh      # your own engine with libdvdcss → build/engines/dvdcss/
```

Passing the argument `WITH_DVDCSS=1` will bundle CSS-encrypted DVD processing into your binary. This is disabled in the default build because [distributing libdvdcss has questionable legal status](https://en.wikipedia.org/wiki/Libdvdcss). The engine it builds is never packaged or published; serve its two files yourself and load them with `createVLC({ engine: { moduleUrl, wasmUrl } })`.

## License

A ton of the dependencies rely on the GPL. I love free software but also you should use this package however you want. **The code in this repository — the SDK, the patches, the build scripts, bridge, tests, benchmarks, player app — are all [licensed under MIT](LICENSE).**

The compiled engine / binary this ships, however, is based on libvlc which is LGPL-2.1+, and links to many GPL modules. As such, the whole binary is [GPL](COPYING).
