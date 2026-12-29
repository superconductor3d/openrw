// Bodycam cache worker v123: HTML network-first (new builds arrive),
// assets stale-while-revalidate (repeat loads fast, updates still land).
// Scope is docs/bodycam/ only; Syfy untouched.
const CACHE='bodycam-assets-v123';
self.addEventListener('install',e=>self.skipWaiting());
self.addEventListener('activate',e=>e.waitUntil(clients.claim()));
self.addEventListener('fetch',e=>{
 const u=new URL(e.request.url);
 if(e.request.method!=='GET'||u.origin!==location.origin)return;
 if(e.request.mode==='navigate'||u.pathname.endsWith('/bodycam/')||u.pathname.endsWith('index.html')){
  e.respondWith(fetch(e.request).catch(()=>caches.match(e.request)));return}
 e.respondWith(caches.open(CACHE).then(async c=>{
  const hit=await c.match(e.request);
  const net=fetch(e.request).then(r=>{if(r&&r.ok)c.put(e.request,r.clone());return r}).catch(()=>hit);
  return hit||net}))});
