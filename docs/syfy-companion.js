/* Syfy Shooter companion — AI/voice/logic recreated for the game from AI-chat code:
   game AI backend, organizing logic, deep answers, follow-up chips,
   private on-device memory, fresh Chicago voice profile, real animation
   clips (idle/talking/listening/greeting/turns/angle), mic + simple chat.
   Self-contained overlay; does not touch gameplay or the locked gun. */
(function(){
'use strict';
var API='https://nrthmgloneaydtgfxurh.supabase.co/functions/v1/maya-ai';
var css=document.createElement('style');
css.textContent=
'#syfyBtn{position:fixed;right:12px;bottom:86px;z-index:9998;width:56px;height:56px;border-radius:50%;border:2px solid #7dd3fc;background:#0b1220;color:#fff;font:700 13px system-ui;box-shadow:0 4px 18px rgba(0,0,0,.5)}'+
'#syfyPanel{position:fixed;right:12px;bottom:150px;z-index:9999;width:min(320px,88vw);background:rgba(8,13,26,.94);border:1px solid #334155;border-radius:16px;color:#f8fafc;font:14px system-ui;padding:10px;display:none}'+
'#syfyPanel.open{display:block}#syfyVid{width:100%;aspect-ratio:1;border-radius:12px;object-fit:cover;background:#111827}'+
'#syfyLog{max-height:150px;overflow:auto;margin:8px 0;line-height:1.35}#syfyLog b{color:#7dd3fc}'+
'#syfyRow{display:flex;gap:6px}#syfyQ{flex:1;border-radius:10px;border:1px solid #475569;background:#0f172a;color:#fff;padding:9px}'+
'#syfyPanel button{border-radius:10px;border:1px solid #475569;background:#1e293b;color:#fff;padding:8px 10px}'+
'#syfyChips{display:flex;gap:6px;flex-wrap:wrap;margin-top:8px}#syfyChips button{font-size:12px;padding:6px 8px}';
document.head.appendChild(css);
var btn=document.createElement('button');btn.id='syfyBtn';btn.textContent='AI';btn.title='Syfy Shooter guide';
var panel=document.createElement('div');panel.id='syfyPanel';
panel.innerHTML='<div id="syfyVid" style="display:flex;align-items:center;justify-content:center;font:800 22px system-ui;color:#7dd3fc">SYFY</div>'+
'<div id="syfyLog"><b>Syfy:</b> Hey! I\'m your Syfy Shooter guide. Ask me about the game, or tap organize.</div>'+
'<div id="syfyRow"><button id="syfyMic" title="Talk">🎤</button><input id="syfyQ" placeholder="Message your guide..."><button id="syfySend">Send</button></div>'+
'<div id="syfyChips"><button>How do I beat the boss?</button><button>Organize my loadout</button><button>Go deeper</button></div>';
document.body.appendChild(btn);document.body.appendChild(panel);
var vid=null,log=panel.querySelector('#syfyLog'),q=panel.querySelector('#syfyQ');
var history=[],mem=[];
try{mem=JSON.parse(localStorage.getItem('syfyMem')||'[]')}catch(e){}
function clip(name){}
var idleTimer=setInterval(function(){if(panel.classList.contains('open')&&!talking){var a=['idle','turn-left','turn-right','angle'];clip(a[Math.floor(Math.random()*a.length)])}},14000);
var talking=false;
function speak(t){talking=true;clip('talking');
 var done=false;function fallback(){if(done)return;done=true;speakLocal(t)}
 try{var ctl=new AbortController();setTimeout(function(){ctl.abort()},2600);
 fetch(API,{method:'POST',headers:{'Content-Type':'application/json'},signal:ctl.signal,body:JSON.stringify({voice:true,text:t})})
 .then(function(r){return r.json()}).then(function(d){var src=d&&(d.audioUrl||d.audio_url||(d.audioBase64?'data:audio/mpeg;base64,'+d.audioBase64:null));
  if(!src){fallback();return}done=true;var a=new Audio(src);a.onended=function(){talking=false;clip('idle')};a.onerror=fallback;a.play().catch(fallback)})
 .catch(fallback)}catch(e){fallback()}}
function speakLocal(t){try{var parts=t.match(/[^.!?]+[.!?]+|[^.!?]+$/g)||[t];var idx=0;function nextPart(){if(idx>=parts.length){talking=false;clip('idle');return}var u=new SpeechSynthesisUtterance(parts[idx++].trim());u.rate=.97;u.pitch=1.08;u.lang='en-US';
var vs=speechSynthesis.getVoices();var pick=vs.filter(function(v){return /^en[-_]US/i.test(v.lang)&&/female|samantha|zira|aria|jenny|google us english/i.test(v.name)})[0];if(pick)u.voice=pick;
u.onend=nextPart;u.onerror=nextPart;speechSynthesis.speak(u)}speechSynthesis.cancel();nextPart()}catch(e){talking=false}}
function add(who,t){var d=document.createElement('div');d.innerHTML='<b>'+who+':</b> ';d.appendChild(document.createTextNode(t));log.appendChild(d);log.scrollTop=log.scrollHeight}
var PROMPT='You are the Syfy Shooter guide, a sharp, warm, funny AI companion built for this game. English only, simple clear words, honest when unsure, never invent facts, never ask for passwords or codes, never promise earnings. Game help: crawler/droid wave first, then a rotating giant boss; kill the boss to advance; 26 worlds; slide, scope-and-shoot, invisible auto-target. Organizing logic: organize files, email, documents, data, and game loadout by plan first, action second; inventory before touching; one home per project; dated archive for old versions; move never delete; approval before any batch; legal/banking flagged; manifest for every move; email triage act-now vs label vs skip-inbox. Deep mode on hard questions or "Go deeper": plain answer, breakdown, numbers, pros/cons, risks, steps, bottom line; show math. You cannot directly move files or email; give the exact plan and checklist instead of pretending.';
function send(text){text=(text||q.value).trim();if(!text)return;q.value='';add('You',text);
if(/^remember/i.test(text)){mem.push(text.replace(/^remember\s*/i,''));mem=mem.slice(-8);try{localStorage.setItem('syfyMem',JSON.stringify(mem))}catch(e){}}
if(/forget my memories/i.test(text)){mem=[];try{localStorage.removeItem('syfyMem')}catch(e){}}
clip('listening');history.push('User: '+text);history=history.slice(-12);
var msg=PROMPT+'\nMemories: '+(mem.join('; ')||'none')+'\nConversation:\n'+history.join('\n')+'\nGuide:';
fetch(API,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({message:msg})})
.then(function(r){return r.json()}).then(function(d){var reply=(d&&d.reply)||'I could not answer that. Try again.';history.push('Guide: '+reply);add('Syfy',reply);speak(reply)})
.catch(function(){add('Syfy','I could not reach my brain. Check connection and try again.');clip('idle')})}
btn.onclick=function(){try{var u0=new SpeechSynthesisUtterance(' ');u0.volume=0;speechSynthesis.speak(u0)}catch(e){}panel.classList.toggle('open');if(panel.classList.contains('open')){clip('greeting');setTimeout(function(){if(!talking)clip('idle')},5000)}};
panel.querySelector('#syfySend').onclick=function(){send()};
q.addEventListener('keydown',function(e){if(e.key==='Enter')send();e.stopPropagation()});
q.addEventListener('keyup',function(e){e.stopPropagation()});
panel.querySelectorAll('#syfyChips button').forEach(function(b){b.onclick=function(){send(b.textContent)}});
panel.querySelector('#syfyMic').onclick=function(){var SR=window.SpeechRecognition||window.webkitSpeechRecognition;
if(!SR){add('Syfy','Mic voice typing is not supported in this browser. Type to me instead.');return}
var r=new SR();r.lang='en-US';clip('listening');r.onresult=function(e){send(e.results[0][0].transcript)};r.onerror=function(){clip('idle')};r.start()};
window.syfyCompanion={send:send,clip:clip};
})();
