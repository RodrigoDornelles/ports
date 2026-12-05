/**
 * The installed games' cache, one per folder it serves: every file a game
 * page loads is kept, so the game starts offline too. The site's own files
 * (pages, player, engine) come from the network first, the cache only
 * offline, so an update never mixes an old engine with a new player; the
 * game's files (other origins: WADs, soundfonts) come from the cache first
 * and are fetched again behind. Requests with cache: 'no-store' (the
 * netplay lobby's list) are left alone. The site's files are asked again
 * of the server (not the browser's HTTP cache), and the page can empty this
 * cache with postMessage({ clear: true }).
 *
 * The build's date is in build.txt, at the root of the site (its path from
 * this file, in the ?build= of the worker's url). When it is not the one seen
 * last, as a page opens the cache is emptied and the page is told
 * ({ cleared: true }, see cache.js) once it asks to keep what it loaded.
 */
const CACHE = self.registration.scope;
const MARKS = `build:${CACHE}`;
const build = new URL(self.location).searchParams.get('build');
const STAMP = build && new URL(build, self.location);

async function checkBuild() {
  const stamp = STAMP && await fetch(STAMP, { cache: 'no-store' }).then((r) => (r.ok ? r.text() : null)).catch(() => null);
  if (!stamp) return;
  const marks = await caches.open(MARKS);
  const last = await marks.match('stamp').then((r) => r?.text());
  if (last === stamp) return;
  await marks.put('stamp', new Response(stamp));
  if (last === undefined) return;
  await caches.delete(CACHE);
  await marks.put('cleared', new Response(''));
}

self.addEventListener('install', () => self.skipWaiting());
self.addEventListener('activate', (event) => event.waitUntil(self.clients.claim()));

/* what a page loaded before this worker took it over, the first time:
 * the page, its scripts and the core */
self.addEventListener('message', (event) => {
  if (event.data?.clear) {
    event.waitUntil(caches.delete(CACHE));
    return;
  }
  const urls = event.data?.cache;
  if (!Array.isArray(urls)) return;
  event.waitUntil((async () => {
    if (await (await caches.open(MARKS)).delete('cleared')) event.source.postMessage({ cleared: true });
    const cache = await caches.open(CACHE);
    for (const url of urls) {
      if (await cache.match(url)) continue;
      await cache.add(url).catch(() => {});
    }
  })());
});

self.addEventListener('fetch', (event) => {
  const { request } = event;
  if (request.method !== 'GET' || !request.url.startsWith('http') || request.headers.has('range')
      || request.cache === 'no-store')
    return;
  event.respondWith((async () => {
    if (request.mode === 'navigate') await checkBuild();
    const cache = await caches.open(CACHE);
    const own = new URL(request.url).origin === self.location.origin;
    const fresh = fetch(own ? new Request(request, { cache: 'no-cache' }) : request).then((response) => {
      if (response.ok) cache.put(request, response.clone());
      return response;
    });
    if (own)
      return fresh.catch(async (e) => (await cache.match(request)) ?? Promise.reject(e));
    const cached = await cache.match(request);
    if (!cached) return fresh;
    event.waitUntil(fresh.catch(() => {}));
    return cached;
  })());
});
