const CACHE = 'madge-console-v2';
const SHELL = ['./', 'index.html'];

self.addEventListener('install', (e) => {
    e.waitUntil(caches.open(CACHE).then((c) => c.addAll(SHELL)).then(() => self.skipWaiting()));
});

self.addEventListener('activate', (e) => {
    e.waitUntil(
        caches.keys()
            .then((keys) => Promise.all(keys.filter((k) => k !== CACHE).map((k) => caches.delete(k))))
            .then(() => self.clients.claim())
    );
});

// Serve the cached page immediately, and refresh the cache from the network in the background
// so the next open has the latest version. Falls back to the cache alone when offline.
self.addEventListener('fetch', (e) => {
    const req = e.request;
    if (req.method !== 'GET' || new URL(req.url).origin !== location.origin) return;
    e.respondWith(
        caches.open(CACHE).then(async (cache) => {
            const cached = await cache.match(req, { ignoreSearch: true });
            const network = fetch(req, { cache: 'no-cache' })
                .then((res) => { if (res.ok) cache.put(req, res.clone()); return res; })
                .catch(() => null);
            if (cached) { e.waitUntil(network); return cached; }
            return (await network) || (req.mode === 'navigate' ? cache.match('index.html') : Response.error());
        })
    );
});
