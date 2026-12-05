/* keeps the page on this device (sw.js, whose build.txt is at buildPath,
 * from the worker) and tells with a toast when a new build emptied the cache.
 * A classic script, for the pages that are not modules */
function keepCache(tag, buildPath) {
  if (!navigator.serviceWorker) return;
  navigator.serviceWorker.addEventListener('message', (event) => {
    if (!event.data?.cleared) return;
    const toast = document.createElement('div');
    toast.textContent = 'Cache cleared: new version';
    toast.style.cssText = 'position:fixed;left:50%;bottom:24px;transform:translateX(-50%);z-index:99;'
      + 'padding:10px 18px;border-radius:8px;background:#222d;color:#fff;font:14px sans-serif;pointer-events:none';
    document.body.append(toast);
    setTimeout(() => toast.remove(), 4000);
  });
  navigator.serviceWorker.register(`sw.js?build=${buildPath}`)
    .then(() => navigator.serviceWorker.ready)
    .then((registration) => registration.active.postMessage({
      cache: [location.href.split('#')[0],
              ...performance.getEntriesByType('resource').map((entry) => entry.name)],
    }))
    .catch((e) => console.warn(`[${tag}] cache:`, e));
}
