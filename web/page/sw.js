// Keeps a copy of the page on this device, so it opens and speaks with no internet. app.js registers this only when the
// visitor saves the voice, and "Remove it" takes it away again. The voice itself is worker.js's to keep, not ours.
// scripts/build-web.sh fills in FILES: what the page needs, each with its hash. A copy is one whole version or nothing: a
// file that doesn't match (a new version still spreading) fails the install, and the browser tries again on a later visit.
// A new version takes over once every window of the old one is closed, so the two never mix.
const FILES = {};
const NAME = 'bloodtts-page-', CACHE = `${NAME}VERSION`, ROOT = new URL('./', location.href).href;
const kept = (url) => { const u = new URL(url); return u.href.startsWith(ROOT) ? decodeURIComponent(u.pathname).slice(new URL(ROOT).pathname.length) || './' : null; };

self.addEventListener('install', (e) => e.waitUntil((async () => {
  const cache = await caches.open(CACHE);
  try {
    await Promise.all(Object.entries(FILES).map(async ([path, integrity]) => { const res = await fetch(path, {integrity, cache: 'no-cache'}); if (!res.ok) throw new Error(`${path}: ${res.status}`); await cache.put(path, res); }));
  } catch (err) { await caches.delete(CACHE); throw err; }
})()));
self.addEventListener('activate', (e) => e.waitUntil((async () => {
  for (const k of await caches.keys()) if (k.startsWith(NAME) && k !== CACHE) await caches.delete(k);
})()));
self.addEventListener('fetch', (e) => {
  const path = e.request.method === 'GET' && kept(e.request.url);
  if (path && Object.hasOwn(FILES, path)) e.respondWith(caches.match(path, {cacheName: CACHE}).then((hit) => hit ?? fetch(e.request)));
});
