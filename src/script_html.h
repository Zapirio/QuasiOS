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
</style></head>
<body><div class="wrap">
<div id="err" class="ebox hide"><b>The app stopped</b><pre id="emsg"></pre><div class="btns" id="rl"><button class="btn" onclick="reload()">&#8635; Reload the app</button></div></div>
<iframe id="fr" class="hide" sandbox="allow-scripts allow-forms" allow="fullscreen" allowfullscreen title="App"></iframe>
<div id="nopage" class="card hide"><p>This app has no page for the phone: it works on the board's screen.</p></div>
<div class="by" id="by"></div>
<details id="dbg"><summary>Log and memory</summary><div class="mut" id="mem" style="font-size:.85em;margin-top:6px"></div><div id="log"></div>
 <div class="btns hide" id="rl2"><button class="btn" onclick="reload()">&#8635; Reload the app</button></div></details>
</div>
<script src="/os/app.js?1"></script><script>
let INFO={},TOK='';
const fr=$('fr');
function send(){try{fr.contentWindow.postMessage({qa:TOK},'*')}catch(e){}}
async function token(){try{TOK=(await getj('/app/token')).t}catch(e){TOK=''}send()}
async function info(){try{INFO=await(await fetch('/app/info',{cache:'no-store'})).json()}catch(e){return}
 $('err').classList.toggle('hide',!INFO.err);$('emsg').textContent=INFO.err||'';$('rl').classList.toggle('hide',!INFO.admin);$('rl2').classList.toggle('hide',!INFO.admin);
 if(INFO.log){$('log').textContent=INFO.log.join('\n')||'(nothing yet: the script writes here with log())';
  $('mem').textContent='RAM used by the app: '+Math.round(INFO.mem/1024)+' KB of '+Math.round(INFO.limit/1024)+' KB (peak '+Math.round(INFO.peak/1024)+' KB)'}}
async function reload(){if(await post('/app/reload')!=null){await info();if(INFO.page){fr.src='/app/page?'+Date.now()}}}
addEventListener('message',e=>{if(e.source!==fr.contentWindow||!e.data||typeof e.data!='object')return;
 if(typeof e.data.toast=='string')toast(e.data.toast.slice(0,200),!!e.data.err);
 if(typeof e.data.height=='number')fr.style.height=Math.min(5000,Math.max(160,e.data.height|0))+'px';
 if(typeof e.data.open=='string'&&e.data.open[0]=='/')openFolder(e.data.open.slice(0,300));
 if(e.data.tap&&typeof tap=='function')tap()});   // a tap inside the app's page: the board's screen stays on (tap.js)
// qa.openFolder(path): the app closes and the NAS opens that folder
async function openFolder(p){if(await post('/os/exit',1)==null)return;$('bye').classList.remove('hide');
 setTimeout(function poll(){fetch('/os/ping',{cache:'no-store'}).then(r=>r.json()).then(j=>j.proc=='nas'?location.replace('/?open='+encodeURIComponent(p)+'#files'):setTimeout(poll,700)).catch(()=>setTimeout(poll,1200))},1500)}
fr.onload=send;
(async()=>{await info();document.title=INFO.name||'App';document.body.style.setProperty('--acc',INFO.color||'#ccc');
 $('by').textContent=[INFO.version?'version '+INFO.version:'',INFO.author?'by '+INFO.author:''].filter(x=>x).join(' · ')+(INFO.version||INFO.author?' · ':'')+'an app made by others: it runs isolated';
 await shell(INFO.name||'App');await token();
 if(INFO.page){fr.classList.remove('hide');fr.src='/app/page'}else $('nopage').classList.remove('hide');
 setInterval(()=>{if($('dbg').open||!INFO.err)info()},3000)})();
window.onLogin=async()=>{await info();await token()};
</script></body></html>)HTML";

static const char QA_JS[] PROGMEM = R"JS(// QuasiOS helper for the pages of script apps (they run isolated: see the app guide)
(function(){const q={token:null};let ok;q.ready=new Promise(r=>ok=r);
addEventListener('message',e=>{if(e.source===parent&&e.data&&typeof e.data.qa=='string'){q.token=e.data.qa;ok()}});
function url(p,a){let u='/app/api'+p+'?t='+encodeURIComponent(q.token||'');if(a)for(const k in a)u+='&'+encodeURIComponent(k)+'='+encodeURIComponent(a[k]);return u}
async function res(r){const t=r.headers.get('content-type')||'',b=await r.text();if(!r.ok)throw new Error(b||('error '+r.status));return /json/.test(t)?JSON.parse(b):b}
q.get=async(p,a)=>{await q.ready;return res(await fetch(url(p,a),{cache:'no-store'}))};
q.post=async(p,body,a)=>{await q.ready;return res(await fetch(url(p,a),{method:'POST',body:typeof body=='string'?body:JSON.stringify(body===undefined?'':body)}))};
q.toast=(t,err)=>parent.postMessage({toast:String(t),err:!!err},'*');
q.openFolder=p=>parent.postMessage({open:String(p)},'*');   // the app closes, the NAS shows that folder
// taps here don't reach the page around (isolated): tell it, so the board's screen counts them
let tapT=0;['pointerdown','keydown'].forEach(t=>addEventListener(t,()=>{const n=Date.now();if(n-tapT>3000){tapT=n;parent.postMessage({tap:1},'*')}},true));
function fu(op,a){let u='/app/fs/'+op+'?t='+encodeURIComponent(q.token||'');for(const k in a)u+='&'+k+'='+encodeURIComponent(a[k]);return u}
async function ck(r){if(!r.ok)throw new Error((await r.text())||('error '+r.status));return r}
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
