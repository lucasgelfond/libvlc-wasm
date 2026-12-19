<script lang="ts">
	import SeoHead from '$lib/components/SeoHead.svelte';
	import SiteHeader from '$lib/components/SiteHeader.svelte';
	import { PACKAGES, PORTS_MATRIX, SPEED } from '$lib/benchmarks';

	const fmtMs = (n: number | undefined) => (n == null || !isFinite(n) ? '—' : `${Math.round(n)} ms`);
	const fmtMb = (bytes: number | undefined) => (bytes == null ? '—' : `${(bytes / 1e6).toFixed(1)} MB`);

	const vlcSize = SPEED.size['libvlc-wasm (libvlc.wasm)'];
	const ffSize = SPEED.size['ffmpeg.wasm core-mt 0.12.10'];
	const portTools = PORTS_MATRIX?.tools ?? [];
	const engines = PORTS_MATRIX?.engines ?? ['chromium', 'webkit', 'firefox'];
	const engineLabel: Record<string, string> = {
		chromium: 'Chrome / Chromium',
		webkit: 'Safari / WebKit',
		firefox: 'Firefox'
	};
	const matrixDate = PORTS_MATRIX?.date?.slice(0, 10);
</script>

<SeoHead
	title="libvlc-wasm vs ffmpeg.wasm, vlc.js & browser video players"
	description="Side-by-side comparison of libvlc-wasm against ffmpeg.wasm, vlc.js (jbk, addyosmani, Krowemoh), webvlc, libav.js, mediabunny, web-demuxer, ogv.js, jsmpeg, and hls.js — with measured playback and startup benchmarks."
	path="/compare"
/>

<main class="mx-auto flex min-h-svh max-w-[1400px] flex-col gap-10 px-4 py-4 sm:px-6">
	<SiteHeader />

	<section class="flex max-w-4xl flex-col gap-3">
		<h1 class="font-display text-3xl font-semibold tracking-tight">libvlc-wasm vs ffmpeg.wasm, vlc.js, and other browser video players</h1>
		<p class="text-muted-foreground text-sm leading-relaxed">
			How <strong>libvlc-wasm</strong> compares to other ways of playing obscure video formats in the browser: transcoding with
			<a href="https://github.com/ffmpegwasm/ffmpeg.wasm" target="_blank" rel="noreferrer" class="text-foreground underline decoration-foreground/30 underline-offset-2 hover:decoration-foreground">ffmpeg.wasm</a>,
			older <code class="text-foreground">vlc.js</code> WebAssembly builds, FFmpeg-based libraries, WebCodecs demuxers, and MSE streaming players.
		</p>
	</section>

	<section class="flex flex-col gap-4" id="ffmpeg-wasm">
		<h2 class="font-display text-2xl font-semibold tracking-tight">libvlc-wasm vs ffmpeg.wasm</h2>
		<p class="text-muted-foreground max-w-4xl text-sm leading-relaxed">
			<code>ffmpeg.wasm</code> is great for editing and converting files, but it does not play media directly in a page — to play an unsupported MKV, AVI, WMV, or RealMedia file, you first have to transcode it and feed the result to <code>&lt;video&gt;</code>. <code>libvlc-wasm</code> runs VLC's playback pipeline directly in WebAssembly with WebGL2 video, Web Audio sync, WebCodecs hardware decoding, and styled <code>libass</code> subtitles, reading files on demand with seeks instead of copying whole files into memory.
		</p>
		<div class="grid gap-4 sm:grid-cols-2">
			<div class="border-border bg-card flex flex-col gap-3 rounded-2xl border p-5">
				<div class="text-muted-foreground text-xs font-medium uppercase tracking-wide">Playback showdown ({SPEED.machine.cpu}, {SPEED.browser})</div>
				<dl class="grid grid-cols-[1fr_auto] gap-x-4 gap-y-2 text-sm">
					<dt class="text-muted-foreground">libvlc-wasm time to first frame</dt>
					<dd class="font-medium tabular-nums">{fmtMs(SPEED.showdown.vlcFirstFrameMs)}</dd>
					<dt class="text-muted-foreground">ffmpeg.wasm load time</dt>
					<dd class="tabular-nums">{fmtMs(SPEED.showdown.ffmpegLoadMs)}</dd>
					<dt class="text-muted-foreground">ffmpeg.wasm transcode first 10 s</dt>
					<dd class="tabular-nums">{fmtMs(SPEED.showdown.ffmpegWasm_first10s_Ms)}</dd>
					<dt class="text-muted-foreground">ffmpeg.wasm transcode whole clip</dt>
					<dd class="tabular-nums">{fmtMs(SPEED.showdown.ffmpegWasm_whole_Ms)}</dd>
				</dl>
				<p class="text-muted-foreground text-xs">
					Full codec-by-codec decode fps results are on the <a href="/benchmarks" class="text-foreground underline underline-offset-2">Benchmarks</a> page.
				</p>
			</div>
			<div class="border-border bg-card flex flex-col gap-3 rounded-2xl border p-5">
				<div class="text-muted-foreground text-xs font-medium uppercase tracking-wide">Bundle size (core engine wasm)</div>
				<dl class="grid grid-cols-[1fr_auto] gap-x-4 gap-y-2 text-sm">
					<dt class="text-muted-foreground">libvlc-wasm (raw / gzip / brotli)</dt>
					<dd class="font-medium tabular-nums">{fmtMb(vlcSize?.raw)} / {fmtMb(vlcSize?.gzip)} / {fmtMb(vlcSize?.brotli)}</dd>
					<dt class="text-muted-foreground">ffmpeg.wasm core-mt (raw / gzip / brotli)</dt>
					<dd class="tabular-nums">{fmtMb(ffSize?.raw)} / {fmtMb(ffSize?.gzip)} / {fmtMb(ffSize?.brotli)}</dd>
				</dl>
				<p class="text-muted-foreground text-xs">
					If you also need in-browser transcoding, remuxing, or recording, install the optional
					<a href="https://www.npmjs.com/package/libvlc-wasm-sout" target="_blank" rel="noreferrer" class="text-foreground underline underline-offset-2">libvlc-wasm-sout</a>
					companion package.
				</p>
			</div>
		</div>
	</section>

	{#if portTools.length}
		<section class="flex flex-col gap-4" id="vlc-js">
			<div class="flex flex-col gap-1.5">
				<h2 class="font-display text-2xl font-semibold tracking-tight">libvlc-wasm vs vlc.js &amp; other Web VLC ports</h2>
				<p class="text-muted-foreground max-w-4xl text-sm leading-relaxed">
					Measured on the same 94-sample corpus across Chromium, WebKit, and Firefox{matrixDate ? ` (${matrixDate})` : ''}. Most existing <code>vlc.js</code> projects wrap a prebuilt 2024 VideoLabs <code>experimental.wasm</code> binary with no reproducible build scripts. <code>libvlc-wasm</code> builds from VLC 4 source with patches, automated tests, and WebCodecs fallback.
				</p>
			</div>
			<div class="border-border bg-card overflow-x-auto rounded-2xl border">
				<table class="w-full min-w-[760px] text-sm">
					<thead class="text-muted-foreground text-left text-xs">
						<tr>
							<th class="px-4 py-3 font-medium">Project</th>
							{#each engines as e (e)}
								<th class="w-36 px-3 py-3 text-center font-medium">{engineLabel[e] ?? e}</th>
							{/each}
							<th class="px-4 py-3 font-medium">Notes</th>
						</tr>
					</thead>
					<tbody>
						{#each portTools as t (t.key)}
							{@const totals = PORTS_MATRIX?.totals?.[t.key]}
							<tr class="border-border border-t {t.key === 'libvlc-wasm' ? 'bg-primary/5' : ''}">
								<td class="px-4 py-3 font-medium">
									{#if t.repo}
										<a href={t.repo} target="_blank" rel="noreferrer" class="hover:text-primary underline-offset-4 hover:underline">{t.label}</a>
									{:else}
										{t.label}
									{/if}
								</td>
								{#each engines as e (e)}
									{@const cell = totals?.[e]}
									<td class="px-3 py-3 text-center tabular-nums">
										{#if cell}
											<span class={cell.plays >= 85 ? 'font-semibold text-emerald-700 dark:text-emerald-400' : cell.plays === 0 ? 'text-red-600 dark:text-red-400' : ''}>
												{cell.plays} / {cell.of}
											</span>
										{:else}—{/if}
									</td>
								{/each}
								<td class="text-muted-foreground px-4 py-3 text-xs leading-relaxed">
									{t.key === 'libvlc-wasm'
										? 'Built from VLC 4 source; full player, WebGL2 + WebCodecs + AudioWorklet'
										: t.key === 'ffmpeg.wasm'
											? 'Decode-only check (no built-in player, audio clock, or live subtitles)'
											: t.key === 'vlcjs'
												? 'Prebuilt VideoLabs binary; uses COEP credentialless (fails in WebKit)'
												: t.key === 'webvlc'
													? 'React UI over native <video>/<audio> (no wasm)'
													: t.key === 'native'
														? 'Browser built-in <video>/<audio> playback only'
														: t.key === 'jbk-source'
															? 'Rebuilt from 2022 jbk/vlc.js CI image'
															: 'Wraps prebuilt 2024 VideoLabs experimental.wasm'}
								</td>
							</tr>
						{/each}
					</tbody>
				</table>
			</div>
			<p class="text-muted-foreground text-xs">
				See every individual format across browsers and tools on the <a href="/formats" class="text-foreground underline underline-offset-2">Supported formats</a> page.
				Note: the corpus summary on <code>/formats</code> counts 86/94 strict full passes (including extra checks), while this cross-port playback matrix counts 89/94 playable.
			</p>
		</section>
	{/if}

	<section class="flex flex-col gap-4" id="alternatives">
		<div class="flex flex-col gap-1.5">
			<h2 class="font-display text-2xl font-semibold tracking-tight">Browser media libraries compared</h2>
			<p class="text-muted-foreground max-w-4xl text-sm leading-relaxed">
				Comparing <code>libvlc-wasm</code> with <code>ffmpeg.wasm</code>, <code>libav.js</code>, <code>mediabunny</code>, <code>web-demuxer</code>, <code>ogv.js</code>, <code>jsmpeg</code>, <code>hls.js</code> / Shaka / <code>dash.js</code>, and tracker players.
			</p>
		</div>
		<div class="border-border bg-card overflow-x-auto rounded-2xl border">
			<table class="w-full min-w-[820px] text-sm">
				<thead class="text-muted-foreground text-left text-xs">
					<tr>
						<th class="px-4 py-3 font-medium">Library</th>
						<th class="px-3 py-3 font-medium">What it is</th>
						<th class="px-3 py-3 font-medium">Plays in page?</th>
						<th class="px-3 py-3 font-medium">Formats / codecs</th>
						<th class="px-3 py-3 font-medium">Subtitles</th>
						<th class="px-4 py-3 font-medium">Size</th>
					</tr>
				</thead>
				<tbody>
					{#each PACKAGES as p (p.name)}
						<tr class="border-border border-t {p.name === 'libvlc-wasm' ? 'bg-primary/5' : ''}">
							<td class="px-4 py-3 font-medium whitespace-nowrap">
								<a href={p.url} target="_blank" rel="noreferrer" class="hover:text-primary underline-offset-4 hover:underline">{p.name}</a>
								{#if p.version}<span class="text-muted-foreground ml-1 text-xs font-normal">{p.version}</span>{/if}
							</td>
							<td class="px-3 py-3">{p.what}</td>
							<td class="text-muted-foreground px-3 py-3">{p.playsInPage}</td>
							<td class="text-muted-foreground px-3 py-3">{p.formats}</td>
							<td class="text-muted-foreground px-3 py-3">{p.subtitles}</td>
							<td class="text-muted-foreground px-4 py-3 whitespace-nowrap">{p.size}</td>
						</tr>
					{/each}
				</tbody>
			</table>
		</div>
		<p class="text-muted-foreground text-xs">
			Have questions about browser support, React/Svelte usage, or COOP/COEP headers? Read the <a href="/faq" class="text-foreground underline underline-offset-2">FAQ</a>.
		</p>
	</section>
</main>
