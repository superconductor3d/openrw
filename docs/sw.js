// Asset cache: repeat visits load photos from device, not network.
// HTML is network-first so game updates always arrive; the last good
// HTML is stored so the game still opens offline / on a dead connection.
// Bump C whenever any asset file's contents change under the same name,
// or returning phones keep serving the old cached photo indefinitely.
const C='openrw-assets-v33';
self.addEventListener('install',e=>self.skipWaiting());
self.addEventListener('activate',e=>e.waitUntil(caches.keys().then(ks=>Promise.all(ks.filter(k=>k!==C).map(k=>caches.delete(k)))).then(()=>self.clients.claim())));
self.addEventListener('fetch',e=>{const u=new URL(e.request.url);
 if(u.pathname.includes('/assets/')){e.respondWith(caches.open(C).then(async c=>{
   const hit=await c.match(e.request);if(hit)return hit; // cache-first: instant repeat loads
   const r=await fetch(e.request);if(r.ok)c.put(e.request,r.clone());return r}))}
 else if(e.request.mode==='navigate'){e.respondWith(caches.open(C).then(async c=>{
   try{const r=await fetch(e.request);if(r.ok)c.put(e.request,r.clone());return r}
   catch(err){const hit=await c.match(e.request);if(hit)return hit;throw err}}))}});
