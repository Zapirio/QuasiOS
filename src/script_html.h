// Web pages of the script apps (proc_script.h).
//
// FRAME: the system's own page at "/", around the app. It has the title bar
// with log in and "Close app", the app's page inside an isolated iframe, the
// error box and the Log panel (the script's log() lines, its RAM).
// It hands the isolated page a token (postMessage): with it the page can call
// /app/api/* of its script, and nothing else.
//
// QA_JS: /app/qa.js, the helper for the app's own page:
//   qa.get(path, args)         GET  /app/api<path>   -> text, or an object if JSON
//   qa.post(path, body, args)  POST /app/api<path>   (body: text, or an object sent as JSON)
//   qa.toast(text, isError)    a message in the frame
//   qa.fs.list(dir) .get(path) .rm(path) .put(path, data, overwrite)   the user's files
//   qa.openFolder(path)   closes the app and opens that folder in the NAS (e.g. the results)
//                              (only with the "files" permission: proc_script.h)
//   qa.download(name, data)    saves a file on this phone / PC (Downloads, or the folder of
//                              qa.pickFolder): -> {name, where}. The isolated page can't download
//                              by itself: this page does it.
//   qa.pickFolder()            the user picks a folder of this device for qa.download (Chrome
//                              and Edge on a computer: qa.canPickFolder) -> its name; qa.pickFolder(null): Downloads again
//   qa.openPage(path)          closes the app and opens a page of the NAS: /music, /weather, /btc,
//                              /traffic, /notify, /gallery, / (no other)
//   qa.img(url)                a picture from the internet through the board (max 64 KB), as a Blob
//                              whose pixels the page may read (a canvas): not otherwise (CORS)
//   qa.openApp(id, arg)        closes this app and opens another script app ("radio"), handing it
//                              arg (text, max 300); that app's page finds it in qa.arg ("" if none)
//   qa.yt(op, args)            YouTube's own player, shown by this page above the app (in the
//                              isolated page it can't start: no cookies there). op "load" with
//                              {v: video id} or {list: playlist id} (and {v, list}: that video of the
//                              list), "play", "pause", "next", "prev", "stop", "vol" {v: 0-100};
//                              qa.onyt = function(s): {st: -1 not started, 0 ended, 1 playing,
//                              2 paused, 3 buffering, 5 cued; title, author, v, t, d (seconds), idx}.
//                              No YouTube script runs in this page: only YouTube's iframe, driven
//                              by messages (its documented embed API), and only video / list ids.
//   qa.record(op)              the microphone of this phone / PC, through this page: "start", then
//                              "stop" -> the audio (a Blob, at most a minute), "cancel". Only where
//                              qa.canRecord: browsers give the mic only to https pages (or with
//                              Chrome's flag "Insecure origins treated as secure" for the QuasiPC).
//   qa.boardMic(seconds)       the board's own microphone (Settings > Board audio), 1-10 s: -> a WAV
//                              (Blob, 16 kHz mono). Only with the "microphone" permission, and only
//                              if sys.info().mic says there is one.
// The page can use the same look as QuasiOS: <link rel="stylesheet" href="/os/app.css">.
#pragma once

static const char FRAME[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>App</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
#fr{display:block;width:100%;height:70vh;border:0;border-radius:14px;background:var(--bg)}
.ebox{background:#2a0d0d;border:1px solid var(--red);border-radius:14px;padding:14px;margin:10px 0}.ebox b{color:var(--red)}
.ebox pre{white-space:pre-wrap;word-break:break-word;font:.85em ui-monospace,Menlo,monospace;margin:8px 0 0}
details{background:var(--card);border-radius:14px;padding:10px 14px;margin:14px 0}summary{cursor:pointer;color:var(--mut)}
#log{font:.8em ui-monospace,Menlo,monospace;white-space:pre-wrap;word-break:break-word;max-height:40vh;overflow:auto;margin-top:8px}
.by{font-size:.8em;color:var(--mut);margin:8px 2px}
#ytp{position:sticky;top:0;z-index:5;background:#000;border-radius:14px;overflow:hidden;margin:0 0 10px}#ytp iframe{display:block;width:100%;aspect-ratio:16/9;max-height:42vh;border:0}
#ytp .yb{display:flex;justify-content:space-between;align-items:center;padding:4px 10px;font-size:.8em;color:#aaa}#ytp button{background:none;border:0;color:#ddd;font-size:1.1em;cursor:pointer}
</style></head>
<body><div class="wrap">
<div id="err" class="ebox hide"><b>The app stopped</b><pre id="emsg"></pre><div class="btns" id="rl"><button class="btn" onclick="reload()">&#8635; Reload the app</button></div></div>
<div id="ytp" class="hide"><div class="yb"><span>&#9654;&#65039; YouTube</span><button onclick="ytStop()" title="Close the player">&#10005;</button></div><div id="ytw"></div></div>
<div id="fload" class="card"><p>&#8987; Loading the app...</p></div>
<iframe id="fr" class="hide" sandbox="allow-scripts allow-forms" allow="fullscreen; clipboard-write" allowfullscreen title="App"></iframe>
<div id="nopage" class="card hide"><p>This app has no page for the phone: it works on the board's screen.</p></div>
<div class="by" id="by"></div>
<details id="dbg"><summary>Log and memory</summary><div class="mut" id="mem" style="font-size:.85em;margin-top:6px"></div><div id="log"></div>
 <div class="btns hide" id="rl2"><button class="btn" onclick="reload()">&#8635; Reload the app</button></div></details>
</div>
<script src="/os/app.js?1"></script><script>
let INFO={},TOK='',ARG='';
const fr=$('fr');
function send(){try{fr.contentWindow.postMessage({qa:TOK,arg:ARG,dir:!!window.showDirectoryPicker,rec:!!(window.isSecureContext&&navigator.mediaDevices&&window.MediaRecorder)},'*')}catch(e){}}
// qa.download / qa.pickFolder: files saved on this device, one at a time
let DIR=null,dlQ=Promise.resolve();
const reply=m=>{try{fr.contentWindow.postMessage(m,'*')}catch(e){}};
const MIME={jpg:'image/jpeg',jpeg:'image/jpeg',png:'image/png',webp:'image/webp',gif:'image/gif',txt:'text/plain',csv:'text/csv',json:'application/json',pdf:'application/pdf',zip:'application/zip',svg:'image/svg+xml'};
function fname(n){n=String(n||'file').replace(/[\\/:*?"<>|\x00-\x1f]/g,'_').replace(/^[.\s]+|[.\s]+$/g,'').slice(0,150);return n||'file'}
async function dlOne(d){const name=fname(d.name),ext=(name.match(/\.([^.]+)$/)||[,''])[1].toLowerCase();
 const b=d.data instanceof Blob?d.data:new Blob([d.data],{type:MIME[ext]||'application/octet-stream'});
 if(DIR){let n=name;for(let i=2;;i++){try{await DIR.getFileHandle(n);n=name.replace(/(\.[^.]+)?$/,' ('+i+')$1');if(i>99)throw Error('too many files with this name')}catch(e){if(e.name!='NotFoundError')throw e;break}}
  const h=await DIR.getFileHandle(n,{create:true}),w=await h.createWritable();await w.write(b);await w.close();return{name:n,where:DIR.name}}
 const a=document.createElement('a');a.href=URL.createObjectURL(b);a.download=name;document.body.appendChild(a);a.click();
 setTimeout(()=>{URL.revokeObjectURL(a.href);a.remove()},60000);await new Promise(r=>setTimeout(r,400));   // the browser drops downloads too close together
 return{name,where:''}}
async function token(){try{TOK=(await getj('/app/token')).t}catch(e){TOK=''}send()}
async function info(){try{INFO=await(await fetch('/app/info',{cache:'no-store'})).json()}catch(e){return}
 $('err').classList.toggle('hide',!INFO.err);$('emsg').textContent=INFO.err||'';$('rl').classList.toggle('hide',!INFO.admin);$('rl2').classList.toggle('hide',!INFO.admin);
 if(INFO.log){$('log').textContent=INFO.log.join('\n')||'(nothing yet: the script writes here with log())';
  $('mem').textContent='RAM used by the app: '+Math.round(INFO.mem/1024)+' KB of '+Math.round(INFO.limit/1024)+' KB (peak '+Math.round(INFO.peak/1024)+' KB)'}}
async function reload(){if(await post('/app/reload')!=null){await info();if(INFO.page){fr.src='/app/page?'+Date.now()}}}
addEventListener('message',e=>{if(e.source!==fr.contentWindow||!e.data||typeof e.data!='object')return;
 const id=e.data.id;
 if(e.data.dl&&typeof e.data.dl=='object'){const d=e.data.dl;dlQ=dlQ.then(()=>dlOne(d)).then(r=>reply({dlR:id,r}),x=>reply({dlR:id,err:String(x&&x.message||x)}))}
 if('pick' in e.data){if(!e.data.pick){DIR=null;reply({pickR:id,r:''})}
  else if(!window.showDirectoryPicker)reply({pickR:id,err:'This browser can\'t choose a folder: it saves in Downloads'});
  else showDirectoryPicker({id:'qa',mode:'readwrite',startIn:'downloads'}).then(h=>{DIR=h;reply({pickR:id,r:h.name})},x=>reply({pickR:id,err:x.name=='AbortError'?'':String(x.message||x)}))}
 if(typeof e.data.toast=='string')toast(e.data.toast.slice(0,200),!!e.data.err);
 if(typeof e.data.height=='number'){shown();fr.style.height=Math.min(5000,Math.max(160,e.data.height|0))+'px'}
 if(typeof e.data.open=='string'&&e.data.open[0]=='/')openFolder(e.data.open.slice(0,300));
 if(typeof e.data.page=='string'&&PAGES.includes(e.data.page))leave(e.data.page);
 if(typeof e.data.app=='string'&&/^[a-z0-9][a-z0-9_-]{0,31}$/.test(e.data.app))openApp(e.data.app,String(e.data.arg==null?'':e.data.arg).slice(0,300));
 if(e.data.yt&&typeof e.data.yt=='object')yt(e.data.yt);
 if(typeof e.data.rec=='string')rec(e.data.rec).then(r=>reply({recR:id,r}),x=>reply({recR:id,err:String(x&&x.message||x)}));
 if(e.data.tap&&typeof tap=='function')tap()});   // a tap inside the app's page: the board's screen stays on (tap.js)
// qa.openFolder(path) / qa.openPage(path): the app closes and the NAS opens that folder, or that page
const PAGES=['/','/music','/weather','/btc','/traffic','/notify','/gallery'];
async function leave(url){if(await post('/os/exit',1)==null)return;ytStop();recOff();$('bye').classList.remove('hide');
 setTimeout(function poll(){fetch('/os/ping',{cache:'no-store',signal:AbortSignal.timeout?AbortSignal.timeout(2500):null}).then(r=>r.json()).then(j=>j.proc=='nas'?location.replace(url):setTimeout(poll,700)).catch(()=>setTimeout(poll,1200))},1500)}
function openFolder(p){leave('/?open='+encodeURIComponent(p)+'#files')}
// qa.openApp(id, arg): this app closes and that one opens (with the request); this page follows
async function openApp(id,arg){if(await post('/os/launch?id=@'+id+'&arg='+encodeURIComponent(arg))==null)return;ytStop();recOff();
 const b=$('bye');b.classList.remove('hide');const p=b.querySelector('p');if(p)p.textContent='Opening...';
 setTimeout(function poll(){fetch('/os/ping',{cache:'no-store',signal:AbortSignal.timeout?AbortSignal.timeout(2500):null}).then(r=>r.json()).then(j=>j.proc=='@'+id?location.replace('/'):j.err?(b.classList.add('hide'),toast(j.err,1)):setTimeout(poll,700)).catch(()=>setTimeout(poll,1200))},1000)}
// qa.record: the microphone of this phone / PC. Browsers give it only to a secure page (https, or
// http with Chrome's flag "Insecure origins treated as secure"): never to the app's isolated page.
let MR=null,MC=[];
function recOff(){try{MR&&MR.stream.getTracks().forEach(t=>t.stop())}catch(e){}MR=null}
async function rec(op){
 if(op=='start'){if(!(window.isSecureContext&&navigator.mediaDevices))throw Error('This browser gives the microphone only to https pages');
  recOff();const st=await navigator.mediaDevices.getUserMedia({audio:{channelCount:1,echoCancellation:true,noiseSuppression:true}});
  MC=[];MR=new MediaRecorder(st);MR.ondataavailable=e=>{if(e.data.size)MC.push(e.data)};MR.start();
  setTimeout(()=>{if(MR&&MR.state=='recording')MR.stop()},600000);return true}   // at most 10 minutes (a voice note)
 if(op=='stop'){if(!MR)throw Error('Not recording');const m=MR;
  const b=await new Promise(y=>{m.onstop=()=>y(new Blob(MC,{type:m.mimeType||'audio/webm'}));m.state=='inactive'?m.onstop():m.stop()});recOff();return b}
 if(op=='cancel'){recOff();return true}
 throw Error('?')}
// qa.yt: YouTube's player here (the app's isolated page can't host it). Only its iframe, no script of
// YouTube in this page; commands and news by postMessage (the embed API's own protocol).
let YF=null,YS={},ytAt=0;
const ytOk=(x,re)=>typeof x=='string'&&re.test(x);
function ytCmd(func,args){try{YF&&YF.contentWindow.postMessage(JSON.stringify({event:'command',func,args:args||[]}),'https://www.youtube.com')}catch(e){}}
function ytStop(){if(YF){YF.remove();YF=null}$('ytp').classList.add('hide');YS={st:-1};reply({yt:YS})}
function yt(m){const V=/^[\w-]{11}$/,L=/^[\w-]{10,64}$/;
 if(m.op=='load'){const v=ytOk(m.v,V)?m.v:'',l=ytOk(m.list,L)?m.list:'';if(!v&&!l)return;
  const q='enablejsapi=1&playsinline=1&autoplay=1&rel=0&origin='+encodeURIComponent(location.origin)+(l?'&list='+l:'')+(l&&!v&&m.idx>0?'&index='+(m.idx|0):'');
  if(YF)YF.remove();YF=document.createElement('iframe');YF.allow='autoplay; encrypted-media; picture-in-picture; fullscreen';YF.allowFullscreen=true;YF.referrerPolicy='strict-origin-when-cross-origin';
  YF.src='https://www.youtube.com/embed/'+(v||'videoseries')+'?'+q;YF.title='YouTube';YF.onload=()=>{try{YF.contentWindow.postMessage(JSON.stringify({event:'listening',id:1,channel:'widget'}),'https://www.youtube.com')}catch(e){}};
  $('ytw').appendChild(YF);$('ytp').classList.remove('hide');YS={st:-1};return}
 if(!YF)return;
 const F={play:'playVideo',pause:'pauseVideo',next:'nextVideo',prev:'previousVideo'};
 if(F[m.op])ytCmd(F[m.op]);if(m.op=='stop')ytStop();if(m.op=='vol')ytCmd('setVolume',[Math.max(0,Math.min(100,+m.v||0))])}
addEventListener('message',e=>{if(!YF||e.source!==YF.contentWindow||e.origin!='https://www.youtube.com'||typeof e.data!='string')return;
 let d;try{d=JSON.parse(e.data)}catch(x){return}
 const i=d&&d.info;if(!i||typeof i!='object')return;
 if(typeof i.playerState=='number')YS.st=i.playerState;if(i.videoData){YS.title=String(i.videoData.title||'').slice(0,150);YS.author=String(i.videoData.author||'').slice(0,80);YS.v=String(i.videoData.video_id||'').slice(0,11)}
 if(typeof i.currentTime=='number')YS.t=Math.round(i.currentTime);if(typeof i.duration=='number')YS.d=Math.round(i.duration);if(typeof i.playlistIndex=='number')YS.idx=i.playlistIndex;
 if(Date.now()-ytAt>900||'playerState' in i||i.videoData){ytAt=Date.now();reply({yt:YS})}});
fr.onload=()=>{send();setTimeout(shown,400)};
// the page shows when it is ready (its first message, or a moment after it loaded): until then "Loading"
function shown(){if(!$('fload').classList.contains('hide')){$('fload').classList.add('hide');fr.style.visibility=''}}
(async()=>{await info();ARG=INFO.arg||'';document.title=INFO.name||'App';document.body.style.setProperty('--acc',INFO.color||'#ccc');
 $('by').textContent=[INFO.version?'version '+INFO.version:'',INFO.author?'by '+INFO.author:''].filter(x=>x).join(' · ')+(INFO.version||INFO.author?' · ':'')+'an app made by others: it runs isolated';
 // the page loads at once; its token comes with a message when token() has it (qa.ready waits for it)
 if(INFO.page){fr.style.visibility='hidden';fr.classList.remove('hide');fr.src='/app/page';setTimeout(shown,15000)}else{$('fload').classList.add('hide');$('nopage').classList.remove('hide')}
 await Promise.all([shell(INFO.name||'App'),token()]);
 setInterval(()=>{if($('dbg').open||!INFO.err)info()},3000)})();
window.onLogin=async()=>{await info();await token()};
</script></body></html>)HTML";

static const char QA_JS[] PROGMEM = R"JS(// QuasiOS helper for the pages of script apps (they run isolated: see the app guide)
(function(){const q={token:null};let ok;q.ready=new Promise(r=>ok=r);
let rid=0;const wait={};q.canPickFolder=false;
addEventListener('message',e=>{if(e.source!==parent||!e.data)return;const m=e.data;
 if(typeof m.qa=='string'){q.token=m.qa;q.arg=typeof m.arg=='string'?m.arg:'';q.canPickFolder=!!m.dir;q.canRecord=!!m.rec;ok()}
 if(m.yt&&typeof q.onyt=='function')try{q.onyt(m.yt)}catch(x){}
 const k=m.dlR!==undefined?m.dlR:m.pickR!==undefined?m.pickR:m.recR,w=k!==undefined&&wait[k];if(w){delete wait[k];m.err!==undefined?w[1](new Error(m.err)):w[0](m.r)}});
const ask=m=>new Promise((y,n)=>{const id=++rid;wait[id]=[y,n];m.id=id;parent.postMessage(m,'*')});
function url(p,a){let u='/app/api'+p+'?t='+encodeURIComponent(q.token||'');if(a)for(const k in a)u+='&'+encodeURIComponent(k)+'='+encodeURIComponent(a[k]);return u}
async function res(r){const t=r.headers.get('content-type')||'',b=await r.text();if(!r.ok)throw new Error(b||('error '+r.status));return /json/.test(t)?JSON.parse(b):b}
q.get=async(p,a)=>{await q.ready;return res(await fetch(url(p,a),{cache:'no-store'}))};
q.post=async(p,body,a)=>{await q.ready;return res(await fetch(url(p,a),{method:'POST',body:typeof body=='string'?body:JSON.stringify(body===undefined?'':body)}))};
q.toast=(t,err)=>parent.postMessage({toast:String(t),err:!!err},'*');
q.openFolder=p=>parent.postMessage({open:String(p)},'*');   // the app closes, the NAS shows that folder
q.openPage=p=>parent.postMessage({page:String(p)},'*');
q.arg='';q.openApp=(id,arg)=>parent.postMessage({app:String(id),arg:arg==null?'':String(arg)},'*');   // another app opens, with arg (its qa.arg)     // the app closes, the NAS shows that page (/music, /weather...)
q.yt=(op,a)=>parent.postMessage({yt:Object.assign({},a||{},{op:String(op)})},'*');   // YouTube's player, shown by the page around
q.onyt=null;
q.canRecord=false;q.record=op=>ask({rec:String(op)});   // 'start', then 'stop' -> the audio (Blob), or 'cancel'
q.boardMic=async s=>{await q.ready;return (await ck(await fetch('/app/mic?t='+encodeURIComponent(q.token||'')+'&s='+(s||5),{cache:'no-store'}))).blob()};   // the board's microphone: a WAV
// The sound of this page on the board's output, if one is chosen in Settings > Sound (Bluetooth
// speaker, the board's speaker): await qa.sound.check() -> true when the board plays; then
// el.src=qa.sound.url(radioUrl) (the stream through the board) and qa.sound.attach(el): what el
// plays goes to the board (this device stays quiet). false: play here as always, the board does nothing.
const SN={o:{out:'phone'},el:null,pend:[],pn:0,busy:false};const tk=()=>encodeURIComponent(q.token||'');
q.sound={check:async()=>{await q.ready;try{SN.o=await(await fetch('/app/snd?t='+tk(),{cache:'no-store'})).json()}catch(e){SN.o={out:'phone'}}return SN.o.out!='phone'},
 board:()=>SN.o.out!='phone',name:()=>SN.o.name||'This phone',attached:el=>SN.el===el,
 url:u=>SN.o.out!='phone'?'/app/snd/radio?t='+tk()+'&u='+encodeURIComponent(u):u,
 vol:v=>{if(SN.o.out!='phone')fetch('/app/snd/vol?t='+tk()+'&v='+(v|0),{method:'POST'}).catch(()=>{})},
 off:()=>fetch('/app/snd/off?t='+tk(),{method:'POST'}).catch(()=>{}),
 // the board plays the radio itself (MP3, boards with radio:true): -> '' (tuning: then state()) or why not
 // ('format:...' = not MP3: play it with url()+attach() instead)
 decodes:()=>!!SN.o.radio,
 radio:async(u,v)=>{const r=await fetch('/app/snd/play?t='+tk()+'&u='+encodeURIComponent(u)+(v!=null?'&v='+(v|0):''),{method:'POST'}).catch(()=>null);return r&&r.ok?'':(r?await r.text():'Board not reachable')},
 state:async()=>{try{return await(await fetch('/app/snd/state?t='+tk(),{cache:'no-store'})).json()}catch(e){return {st:'error',err:'Board not reachable'}}},
 prepare:()=>{if(SN.o.out!='phone')fetch('/app/snd/on?t='+tk(),{method:'POST'}).catch(()=>{})},   // the output ready now (a Bluetooth speaker: woken, connected) while the stream tunes
 attach:el=>{if(SN.el===el)return;SN.el=el;el.crossOrigin='anonymous';const R=SN.o.rate||32000,C=new(window.AudioContext||window.webkitAudioContext)({sampleRate:R});
  const src=C.createMediaElementSource(el),sp=C.createScriptProcessor(4096,2,2),z=C.createGain();z.gain.value=0;src.connect(sp).connect(z).connect(C.destination);   // nothing here: the board plays
  const on=()=>fetch('/app/snd/on?t='+tk(),{method:'POST'}).catch(()=>{});
  el.addEventListener('play',()=>{C.resume();on()});
  sp.onaudioprocess=e=>{if(el.paused)return;const ib=e.inputBuffer,l=ib.getChannelData(0),r=ib.numberOfChannels>1?ib.getChannelData(1):l,n=l.length,o=new Int16Array(n*2);
   for(let i=0;i<n;i++){o[2*i]=Math.max(-1,Math.min(1,l[i]))*32767;o[2*i+1]=Math.max(-1,Math.min(1,r[i]))*32767}SN.pend.push(o);SN.pn+=n;if(SN.pn>=R/4)send()};
  async function send(){if(SN.busy)return;SN.busy=true;
   while(SN.pn>=R/8){const n=SN.pend.reduce((s,x)=>s+x.length,0),b=new Int16Array(n);let i=0;for(const x of SN.pend){b.set(x,i);i+=x.length}SN.pend=[];SN.pn=0;
    const r=await fetch('/app/snd/pcm/'+tk(),{method:'POST',body:b.buffer}).catch(()=>null);if(r&&r.status==409)await on()}
   SN.busy=false}}};
q.download=(name,data)=>ask({dl:{name:String(name),data}});   // on this device: Downloads, or the folder picked
q.pickFolder=(on)=>ask({pick:on===null?0:1});                 // -> the folder's name ('' : Downloads again)
// taps here don't reach the page around (isolated): tell it, so the board's screen counts them
let tapT=0;['pointerdown','keydown'].forEach(t=>addEventListener(t,()=>{const n=Date.now();if(n-tapT>3000){tapT=n;parent.postMessage({tap:1},'*')}},true));
function fu(op,a){let u='/app/fs/'+op+'?t='+encodeURIComponent(q.token||'');for(const k in a)u+='&'+k+'='+encodeURIComponent(a[k]);return u}
async function ck(r){if(!r.ok)throw new Error((await r.text())||('error '+r.status));return r}
q.img=async u=>{await q.ready;return (await ck(await fetch('/app/img?t='+encodeURIComponent(q.token||'')+'&u='+encodeURIComponent(u)))).blob()};   // a picture from the internet, readable (CORS)
q.fs={list:async d=>{await q.ready;return (await ck(await fetch(fu('list',{d:d||'/'}),{cache:'no-store'}))).json()},
 get:async p=>{await q.ready;return (await ck(await fetch(fu('get',{p}),{cache:'no-store'}))).blob()},
 rm:async p=>{await q.ready;await ck(await fetch(fu('rm',{p}),{method:'POST'}))},
 put:async(p,data,over)=>{await q.ready;   // bytes as they are (no Blob: Android's Blob space runs out after many big files);
 const b=typeof data=='string'?new TextEncoder().encode(data):data instanceof Blob?data:data instanceof ArrayBuffer?new Uint8Array(data):data;   // no Content-Type, so no CORS preflight
 const n=b instanceof Blob?b.size:b.byteLength;
  await ck(await fetch('/app/fs/put/'+encodeURIComponent(q.token||'')+'/'+n+'/'+(over?1:0)+'/'+encodeURIComponent(p),{method:'POST',body:b}))}};
const h=()=>parent.postMessage({height:document.documentElement.scrollHeight},'*');
addEventListener('load',h);if(window.ResizeObserver)new ResizeObserver(h).observe(document.documentElement);
window.qa=q})();
)JS";
#include "gz/script_html.h"   // the same pages, gzip-compressed (tools/gzpages.py)
