// v139 persistent asset cache: repeat visits load photos from device, not
// network. The cache name NO LONGER changes per build -- bumping it (plus
// ?v=NNN asset URLs) forced phones to re-download ~55MB after every fix.
// Asset URLs are stable now; if an asset's contents ever change, ship it
// under a NEW filename. HTML stays network-first bypassing HTTP cache.
const C='openrw-assets';
self.addEventListener('install',e=>self.skipWaiting());
self.addEventListener('activate',e=>e.waitUntil((async()=>{
 const c=await caches.open(C);
 for(const k of await caches.keys()){if(k===C)continue;
  const old=await caches.open(k);
  for(const req of await old.keys()){const u=new URL(req.url);
   if(u.pathname.includes('/assets/')){const r=await old.match(req);
    if(r)await c.put(u.origin+u.pathname,r)}} // migrate, query stripped
  await caches.delete(k)}
 await self.clients.claim()})()));
self.addEventListener('fetch',e=>{const u=new URL(e.request.url);
 if(u.pathname.includes('/assets/')){e.respondWith(caches.open(C).then(async c=>{
   const hit=await c.match(u.origin+u.pathname);if(hit)return hit;
   const r=await fetch(e.request,{cache:'reload'});
   if(r.ok)await c.put(u.origin+u.pathname,r.clone());return r}))}
 else if(e.request.mode==='navigate'){e.respondWith(caches.open(C).then(async c=>{
   try{const r=await fetch(e.request,{cache:'no-store'});if(r.ok)c.put(e.request,r.clone());return r}
   catch(err){const hit=await c.match(e.request);if(hit)return hit;throw err}}))}});
