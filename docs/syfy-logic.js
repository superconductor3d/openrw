/* Syfy Shooter backend logic only. No on-screen interface is created here.
   Game systems may call window.syfyLogic internally. The remote endpoint,
   organizing/deep-answer logic, private on-device memory, and voice logic
   remain available in the backend layer; gameplay and locked assets are
   untouched. */
(function(){
'use strict';
var API='https://nrthmgloneaydtgfxurh.supabase.co/functions/v1/maya-ai';
var history=[],mem=[];
try{mem=JSON.parse(localStorage.getItem('syfyMem')||'[]')}catch(e){}
var SYSTEM='Syfy Shooter internal logic. English only, simple clear words, honest when unsure, never invent facts, never ask for passwords or codes, never promise earnings. Game rules: crawler/droid wave first, then a rotating giant boss; kill the boss to advance; 26 worlds; slide, scope-and-shoot, invisible auto-target. Organizing logic: organize files, email, documents, data, and game loadout by plan first, action second; inventory before touching; one home per project; dated archive for old versions; move never delete; approval before any batch; legal/banking flagged; manifest for every move; email triage act-now vs label vs skip-inbox. Deep mode on hard questions: plain answer, breakdown, numbers, pros/cons, risks, steps, bottom line; show math. Internal systems cannot directly move files or email; return the exact plan and checklist instead of pretending.';
function remember(text){
  if(/^remember/i.test(text)){mem.push(text.replace(/^remember\s*/i,''));mem=mem.slice(-8);try{localStorage.setItem('syfyMem',JSON.stringify(mem))}catch(e){}}
  if(/forget my memories/i.test(text)){mem=[];try{localStorage.removeItem('syfyMem')}catch(e){}}
}
function ask(text){
  text=String(text||'').trim();if(!text)return Promise.resolve('');
  remember(text);history.push('User: '+text);history=history.slice(-12);
  var msg=SYSTEM+'\nMemories: '+(mem.join('; ')||'none')+'\nConversation:\n'+history.join('\n')+'\nResponse:';
  return fetch(API,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({message:msg})})
    .then(function(r){return r.json()})
    .then(function(d){var reply=(d&&d.reply)||'';if(reply)history.push('Response: '+reply);return reply});
}
function organize(scope){return ask('Organize this by the internal organizing logic: '+(scope||'game loadout'))}
function speakLocal(t){
  return new Promise(function(resolve){
    try{
      var parts=String(t||'').match(/[^.!?]+[.!?]+|[^.!?]+$/g)||[];
      var idx=0;
      function nextPart(){
        if(idx>=parts.length){resolve(true);return}
        var u=new SpeechSynthesisUtterance(parts[idx++].trim());
        u.rate=.97;u.pitch=1.08;u.lang='en-US';
        var vs=speechSynthesis.getVoices();
        var pick=vs.filter(function(v){return /^en[-_]US/i.test(v.lang)&&/female|samantha|zira|aria|jenny|google us english/i.test(v.name)})[0];
        if(pick)u.voice=pick;
        u.onend=nextPart;u.onerror=nextPart;speechSynthesis.speak(u);
      }
      speechSynthesis.cancel();nextPart();
    }catch(e){resolve(false)}
  });
}
function speak(t){
  t=String(t||'');if(!t)return Promise.resolve(false);
  return new Promise(function(resolve){
    var done=false;
    function fallback(){if(done)return;done=true;speakLocal(t).then(resolve)}
    try{
      var ctl=new AbortController();setTimeout(function(){ctl.abort()},2600);
      fetch(API,{method:'POST',headers:{'Content-Type':'application/json'},signal:ctl.signal,body:JSON.stringify({voice:true,text:t})})
        .then(function(r){return r.json()})
        .then(function(d){
          var src=d&&(d.audioUrl||d.audio_url||(d.audioBase64?'data:audio/mpeg;base64,'+d.audioBase64:null));
          if(!src){fallback();return}
          done=true;var a=new Audio(src);
          a.onended=function(){resolve(true)};a.onerror=function(){done=false;fallback()};
          a.play().catch(function(){done=false;fallback()});
        }).catch(fallback);
    }catch(e){fallback()}
  });
}
window.syfyLogic={ask:ask,organize:organize,speak:speak,endpoint:API};
})();
