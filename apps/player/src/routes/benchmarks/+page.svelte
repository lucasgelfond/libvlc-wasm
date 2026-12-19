<script lang="ts">
	import * as Tabs from '$lib/components/ui/tabs';
	import { SPEED, SPEED_TOOLS, codecOf } from '$lib/benchmarks';
	import SiteHeader from '$lib/components/SiteHeader.svelte';
	import SeoHead from '$lib/components/SeoHead.svelte';

	let threads = $state('1');
	// A click moves focus to the tab; the focus ring then flashed on every switch.
	const quietTab = 'focus-visible:ring-0 focus-visible:outline-none focus-visible:border-transparent transition-none';
	const rows = $derived(
		SPEED.results
			.map((r) => ({ codec: codecOf(r.clip), clip: r.clip, run: r.runs[threads] ?? {} }))
			.filter((r) => Object.keys(r.run).length)
	);
	// One scale for both thread counts, so switching moves the bars rather than rescaling them all.
	const scaleMax = Math.max(1, ...SPEED.results.flatMap((r) => Object.values(r.runs).flatMap((run) => SPEED_TOOLS.map(([k]) => run[k]?.fps ?? 0))));
	const fmt = (n: number | undefined) => (n == null || !isFinite(n) ? '—' : n >= 100 ? Math.round(n).toString() : n.toFixed(1));


</script>

<SeoHead
	title="Benchmarks · libvlc-wasm WebCodecs & software decode speed"
	description="Decode speed benchmarks (fps) for libvlc-wasm with WebCodecs hardware decoding and software WebAssembly decoding vs ffmpeg.wasm, native VLC 3, and FFmpeg across H.264, HEVC, AV1, VP9, MPEG-2, and legacy codecs."
	path="/benchmarks"
/>

<main class="mx-auto flex min-h-svh max-w-[1400px] flex-col gap-10 px-4 py-4 sm:px-6">
	<SiteHeader />

	<section class="flex max-w-4xl flex-col gap-2">
		<h1 class="font-display text-3xl font-semibold tracking-tight">Decode speed benchmarks</h1>
		<p class="text-muted-foreground text-sm leading-relaxed">
			Measured frames per second across 1-thread and 4-thread runs on {SPEED.machine.cpu} ({SPEED.browser}), comparing <strong>libvlc-wasm</strong> with WebCodecs hardware acceleration and software decoding against <code>ffmpeg.wasm</code>, native VLC 3, and FFmpeg.
		</p>
	</section>

	<section class="flex flex-col gap-4">
		<div class="flex flex-wrap items-end justify-between gap-3">
			<div>
				<h2 class="font-display text-2xl font-semibold tracking-tight">Decode speed, fps <span class="text-muted-foreground text-base font-normal">(higher is better)</span></h2>
			</div>
			<Tabs.Root bind:value={threads}>
				<Tabs.List>
					<Tabs.Trigger value="1" class={quietTab}>1 thread</Tabs.Trigger>
					<Tabs.Trigger value="4" class={quietTab}>4 threads</Tabs.Trigger>
				</Tabs.List>
			</Tabs.Root>
		</div>
		<div class="border-border bg-card overflow-x-auto rounded-2xl border">
			<!-- Fixed layout: the columns must not resize when the numbers change with the thread count. -->
			<table class="w-full min-w-[820px] table-fixed text-sm">
				<thead class="text-muted-foreground text-left text-xs">
					<tr>
						<th class="w-40 px-4 py-3 font-medium">Codec</th>
						{#each SPEED_TOOLS as [k, label] (k)}<th class="px-3 py-3 font-medium">{label}</th>{/each}
					</tr>
				</thead>
				<tbody>
					{#each rows as r (r.clip)}
						<tr class="border-border border-t">
							<td class="px-4 py-2.5 font-medium">{r.codec}</td>
							{#each SPEED_TOOLS as [k] (k)}
								{@const v = r.run[k]?.fps}
								<td class="px-3 py-2.5">
									{#if v}
										<div class="flex items-center gap-2">
											<div class="bg-muted h-1.5 w-20 overflow-hidden rounded-full">
												<div class="h-full rounded-full transition-[width] duration-300 {k.startsWith('libvlc') ? 'bg-primary' : 'bg-foreground/40'}" style="width: {(v / scaleMax) * 100}%"></div>
											</div>
											<span class="tabular-nums">{fmt(v)}</span>
										</div>
									{:else}<span class="text-muted-foreground text-xs">{k === 'ffmpegWasm' && r.run[k] ? 'no decoder' : k === 'libvlcWebCodecs' ? 'no hardware decoder' : '—'}</span>{/if}
								</td>
							{/each}
						</tr>
					{/each}
				</tbody>
			</table>
		</div>
		<p class="text-muted-foreground text-xs">
			Comparing <code>libvlc-wasm</code> against <code>ffmpeg.wasm</code>, <code>vlc.js</code>, <code>libav.js</code>, <code>web-demuxer</code>, <code>mediabunny</code>, or <code>hls.js</code>?
			<a href="/compare" class="text-foreground underline underline-offset-2">See the full comparison →</a>
		</p>
	</section>


</main>
