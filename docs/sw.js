// Asset cache: repeat visits load photos from device, not network.
// HTML is network-first so game updates always arrive.
const C='openrw-assets-v4';
self.addEventListener('install',e=>self.skipWaiting());
self.addEventListener('activate',e=>e.waitUntil(caches.keys().then(ks=>Promise.all(ks.filter(k=>k!==C).map(k=>caches.delete(k)))).then(()=>self.clients.claim())));
self.addEventListener('fetch',e=>{const u=new URL(e.request.url);
 if(u.pathname.includes('/assets/')){e.respondWith(caches.open(C).then(async c=>{
   const hit=await c.match(e.request);if(hit)return hit;
   const r=await fetch(e.request);if(r.ok)c.put(e.request,r.clone());return r}))}
 else if(e.request.mode==='navigate'){e.respondWith(fetch(e.request).catch(()=>caches.match(e.request)))}});
