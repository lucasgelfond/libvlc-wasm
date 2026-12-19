<script lang="ts">
	const SITE = 'https://libvlc.lucasgelfond.online';

	let {
		title,
		description,
		path = '/',
		image = '/og.png',
		jsonLd
	}: {
		title: string;
		description: string;
		path?: string;
		image?: string;
		jsonLd?: Record<string, unknown> | Record<string, unknown>[];
	} = $props();

	const canonical = $derived(`${SITE}${path === '/' ? '/' : path.replace(/\/$/, '')}`);
	const imageUrl = $derived(image.startsWith('http') ? image : `${SITE}${image}`);
	const ldScript = $derived(
		jsonLd
			? `<script type="application/ld+json">${JSON.stringify(jsonLd).replace(/</g, '\\u003c')}<\/script>`
			: ''
	);
</script>

<svelte:head>
	<title>{title}</title>
	<meta name="description" content={description} />
	<link rel="canonical" href={canonical} />
	<meta property="og:site_name" content="libvlc-wasm" />
	<meta property="og:type" content="website" />
	<meta property="og:title" content={title} />
	<meta property="og:description" content={description} />
	<meta property="og:url" content={canonical} />
	<meta property="og:image" content={imageUrl} />
	{#if image === '/og.png'}
		<meta property="og:image:width" content="1200" />
		<meta property="og:image:height" content="630" />
	{/if}
	<meta name="twitter:card" content="summary_large_image" />
	<meta name="twitter:title" content={title} />
	<meta name="twitter:description" content={description} />
	<meta name="twitter:image" content={imageUrl} />
	{#if ldScript}{@html ldScript}{/if}
</svelte:head>
