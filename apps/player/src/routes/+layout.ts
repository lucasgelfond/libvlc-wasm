// Prerender every route to full HTML for crawlers, unfurlers, and fast first paint;
// VLC itself boots client-side inside onMount().
export const ssr = true;
export const prerender = true;
