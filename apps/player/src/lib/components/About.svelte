<!--
  The description under the header on the start screen. Plain text and links:
  edit freely.
-->
<script lang="ts">
	const link = 'text-foreground underline decoration-foreground/30 underline-offset-2 hover:decoration-foreground';
	const a = (href: string) => ({ href, target: '_blank', rel: 'noreferrer', class: link });
</script>

<div class="text-muted-foreground flex max-w-4xl flex-col gap-3 text-sm leading-relaxed">
	<h1 class="text-foreground font-display text-2xl font-semibold tracking-tight sm:text-3xl">
		VLC in the browser, compiled to WebAssembly
	</h1>
	<p>
		<strong>libvlc-wasm</strong> compiles and patches <a {...a('https://www.videolan.org/vlc/libvlc.html')}>libvlc</a>, the engine behind VLC Media Player,
		into WebAssembly and pairs it with WebGL2, Web Audio, and <strong>WebCodecs</strong> hardware-accelerated decoding. Play MKV, AVI, WMV, RealMedia/RMVB,
		FLV, MPEG-TS, ProRes, chiptunes, ASS/SSA subtitles, and clickable DVD/Blu-ray ISO menus directly in JavaScript — no extension, no upload, no transcode wait.
	</p>
	<p>
		It builds on prior <code class="text-foreground">vlc.js</code> implementations (<a {...a('https://code.videolan.org/jbk/vlc.js')}>1</a>,
		<a {...a('https://github.com/addyosmani/vlc.js')}>2</a>, <a {...a('https://github.com/Krowemoh/vlc.js')}>3</a>,
		<a {...a('https://github.com/addyosmani/webvlc')}>4</a>) and media-to-WebAssembly ports like
		<a {...a('https://github.com/neslinesli93/qpdf-wasm')}>qpdf</a>, <a {...a('https://github.com/6over3/exiftool')}>exiftool</a>,
		<a {...a('https://github.com/ffmpegwasm/ffmpeg.wasm')}>ffmpeg.wasm</a>, and <a {...a('https://github.com/dlemstra/magick-wasm')}>imagemagick</a>.
		See <a href="/formats" class={link}>supported formats</a>, <a href="/compare" class={link}>how it compares to ffmpeg.wasm &amp; vlc.js</a>,
		or the <a href="/faq" class={link}>FAQ</a>.
	</p>
	<p>
		View the <a {...a('https://github.com/lucasgelfond/libvlc-wasm')}>source code</a> or install via
		<a {...a('https://www.npmjs.com/package/libvlc-wasm')}>npm</a> (<code class="text-foreground">&lt;vlc-player&gt;</code> web component, JS/TS SDK, or
		<code class="text-foreground">libvlc-wasm-sout</code> for transcoding). Built in New York City by <a {...a('https://lucasgelfond.online')}>Lucas Gelfond</a> (and Claude!).
	</p>
</div>
