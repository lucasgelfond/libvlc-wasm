<script lang="ts">
	import { page } from '$app/state';

	const INTERNAL: [href: string, label: string][] = [
		['/', 'Demo'],
		['/formats', 'Supported formats'],
		['/benchmarks', 'Benchmarks'],
		['/tests', 'Test coverage'],
		['/compare', 'Compare'],
		['/faq', 'FAQ']
	];
	const current = $derived(page.url.pathname.replace(/\/$/, '') || '/');
	const linkCls = 'text-muted-foreground hover:text-foreground underline-offset-4 hover:underline transition-colors';
</script>

<footer class="border-border mx-auto mt-10 w-full max-w-[1400px] border-t px-4 py-6 text-xs sm:px-6">
	<div class="flex flex-wrap items-center justify-between gap-x-6 gap-y-3">
		<nav class="flex flex-wrap items-center gap-x-4 gap-y-2" aria-label="Footer">
			{#each INTERNAL as [href, label] (href)}
				<a {href} class="{linkCls} {current === href ? 'text-foreground font-medium' : ''}">{label}</a>
			{/each}
		</nav>
		<div class="flex flex-wrap items-center gap-x-4 gap-y-2">
			<a href="https://github.com/lucasgelfond/libvlc-wasm" target="_blank" rel="noreferrer" class={linkCls}>GitHub</a>
			<a href="https://www.npmjs.com/package/libvlc-wasm" target="_blank" rel="noreferrer" class={linkCls}>npm</a>
			<a href="https://www.npmjs.com/package/libvlc-wasm-sout" target="_blank" rel="noreferrer" class={linkCls}>libvlc-wasm-sout</a>
			<a href="https://lucasgelfond.online" target="_blank" rel="noreferrer" class={linkCls}>Lucas Gelfond</a>
		</div>
	</div>
</footer>
