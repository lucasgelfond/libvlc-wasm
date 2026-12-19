<script lang="ts">
	import SeoHead from '$lib/components/SeoHead.svelte';
	import SiteHeader from '$lib/components/SiteHeader.svelte';

	type Faq = { id: string; q: string; a: string; html?: string };
	const FAQS: Faq[] = [
		{
			id: 'run-vlc-in-browser',
			q: 'How do I run VLC in a web browser?',
			a: 'Install the libvlc-wasm npm package (or try the demo on this site) in a cross-origin isolated page. Use the drop-in <vlc-player src="video.mkv" controls></vlc-player> web component or call createVLC() and vlc.createPlayer({ canvas }) in JavaScript.'
		},
		{
			id: 'vlc-webassembly',
			q: 'Is there a WebAssembly version of VLC?',
			a: 'Yes. libvlc-wasm compiles VLC 4 (libvlc) and 260+ modules — including FFmpeg, dav1d, libass, libmatroska, libmodplug, game-music-emu, and FluidLite — directly to WebAssembly using Emscripten, with full build scripts to rebuild from VLC source.'
		},
		{
			id: 'libvlc-javascript',
			q: 'Can you use libvlc in JavaScript or TypeScript?',
			a: 'Yes. libvlc-wasm ships full TypeScript definitions and an async JS API for playback (play, pause, seek, tracks, subtitles, chapters, DVD menu navigation, equalizer, deinterlacing), probing (vlc.probe), and JPEG thumbnails (vlc.thumbnail).'
		},
		{
			id: 'vlc-browser-extension',
			q: 'Is libvlc-wasm a VLC browser extension?',
			a: 'No. Unlike legacy NPAPI browser plugins or desktop extensions, libvlc-wasm runs 100% client-side inside standard browsers using WebAssembly, WebGL2, Web Audio, and WebCodecs. Users do not need VLC installed and nothing is uploaded to a server.'
		},
		{
			id: 'play-any-format',
			q: 'How do I play MKV, AVI, WMV, RealMedia, or DVD ISOs in the browser?',
			a: 'HTML5 <video> rejects many containers and codecs like RMVB, WMV/VC-1, DivX/Xvid AVI, MPEG-TS with AC-3/DTS, ProRes, and DVD/Blu-ray ISOs. Pass a File, Blob, ArrayBuffer, or CORS-enabled HTTP URL to libvlc-wasm and VLC demuxes and decodes it on demand using range seeks. See the full matrix on /formats (86/94 corpus formats passing strict checks; 89/94 playable).'
		},
		{
			id: 'compare-ffmpeg-vlcjs',
			q: 'How does libvlc-wasm compare to ffmpeg.wasm and vlc.js?',
			a: 'Unlike ffmpeg.wasm — which transcodes files before <video> can play them — libvlc-wasm plays files directly in-page (~42 ms to first frame in our benchmark). Compared to older vlc.js ports based on a 2024 prebuilt VideoLabs binary, libvlc-wasm rebuilds cleanly from VLC 4 source, passes more formats across Chrome/Safari/Firefox, and integrates WebCodecs fallback. See /compare for measured numbers.'
		},
		{
			id: 'webcodecs',
			q: 'How does WebCodecs hardware decoding work in libvlc-wasm?',
			a: 'For H.264, HEVC, VP9, and AV1 streams, libvlc-wasm probes the browser WebCodecs decoder and verifies the first frame before switching to hardware-accelerated decoding. Any profile the browser refuses automatically falls back to FFmpeg or dav1d in WebAssembly without dropping a frame.'
		},
		{
			id: 'frameworks',
			q: 'How do I use libvlc-wasm with React, Svelte, or vanilla HTML?',
			a: 'Import libvlc-wasm/element to register the <vlc-player> custom element, which works in plain HTML, React, Svelte, Vue, and other frameworks like a native <video> tag. For custom controls and playlists, use the imperative createVLC() API.'
		},
		{
			id: 'nodejs',
			q: 'Can I use libvlc-wasm in Node.js?',
			a: 'Yes, for media inspection and thumbnails. Import createVLC from libvlc-wasm/node (Node 20+) to call vlc.probe(path) for ffprobe-style metadata and tracks, or vlc.thumbnail(path, options) to extract JPEG frames. Full interactive playback is browser-only.'
		},
		{
			id: 'transcoding',
			q: 'Can libvlc-wasm transcode or remux video in the browser?',
			a: 'Yes, via the optional libvlc-wasm-sout package (kept separate so playback-only apps stay smaller). Load it with createVLC({ engine: sout }) to access vlc.transcode(), lossless remuxing (remux: true), and player.startRecording()/stopRecording().'
		},
		{
			id: 'coop-coep',
			q: 'Why are COOP/COEP headers (SharedArrayBuffer) required?',
			a: 'VLC runs multithreaded pthreads inside WebAssembly, which requires SharedArrayBuffer. Browsers only expose SharedArrayBuffer on cross-origin isolated pages serving Cross-Origin-Opener-Policy: same-origin and Cross-Origin-Embedder-Policy: require-corp. For Vite/SvelteKit, use the bundled libvlc-wasm/vite plugin; for static hosts that cannot set headers, use libvlc-wasm/coi-serviceworker.js.'
		},
		{
			id: 'license',
			q: 'What is the license for libvlc-wasm?',
			a: 'The JavaScript/TypeScript SDK, patches, build scripts, bridge code, tests, benchmarks, and demo site are licensed under MIT. The compiled WebAssembly engine (libvlc.wasm) links libvlc (LGPL-2.1+) alongside GPL modules such as libdvdnav/libdvdread, making the compiled binary GPL-2.0-or-later.'
		}
	];

	const jsonLd = {
		'@context': 'https://schema.org',
		'@type': 'FAQPage',
		mainEntity: FAQS.map((item) => ({
			'@type': 'Question',
			name: item.q,
			acceptedAnswer: {
				'@type': 'Answer',
				text: item.a
			}
		}))
	};
</script>

<SeoHead
	title="FAQ · libvlc-wasm (VLC in WebAssembly & JavaScript)"
	description="Answers to common questions about running VLC in the browser with WebAssembly: libvlc-wasm vs ffmpeg.wasm and vlc.js, WebCodecs, MKV/AVI/WMV/DVD playback, React & Svelte usage, Node.js probing, transcoding, COOP/COEP, and licensing."
	path="/faq"
	{jsonLd}
/>

<main class="mx-auto flex min-h-svh max-w-[1400px] flex-col gap-8 px-4 py-4 sm:px-6">
	<SiteHeader />

	<section class="flex max-w-4xl flex-col gap-3">
		<h1 class="font-display text-3xl font-semibold tracking-tight">Frequently asked questions</h1>
		<p class="text-muted-foreground text-sm leading-relaxed">
			Quick answers about running VLC (<code>libvlc</code>) in WebAssembly and JavaScript, supported codecs,
			<a href="/compare" class="text-foreground underline underline-offset-2">comparisons</a>, and setup requirements.
		</p>
	</section>

	<div class="grid max-w-4xl gap-4 pb-8">
		{#each FAQS as item (item.id)}
			<section id={item.id} class="border-border bg-card flex flex-col gap-2 rounded-2xl border p-5">
				<h2 class="font-display text-lg font-semibold tracking-tight">
					<a href="#{item.id}" class="hover:text-primary underline-offset-4 hover:underline">{item.q}</a>
				</h2>
				<p class="text-muted-foreground text-sm leading-relaxed">{item.a}</p>
			</section>
		{/each}
	</div>
</main>
