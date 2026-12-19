// The page of "Remote Stats" (rstat.h): whose figures the board's screen shows, and
// "Send this device's stats" for phones and tablets. Included by rstat.h.
#pragma once

static const char RSTAT_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Remote Stats</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
#xbtn{display:none!important}.top a{color:var(--mut);text-decoration:none;font-size:.9em}
.list{background:var(--card);border-radius:14px;overflow:hidden}
.it{padding:12px 14px;border-bottom:1px solid var(--line);cursor:pointer;display:flex;gap:12px;align-items:flex-start}.it:last-child{border:0}
.it .r{width:20px;height:20px;border-radius:10px;border:2px solid var(--line);flex:none;margin-top:2px}.it.on .r{border-color:var(--acc);background:radial-gradient(var(--acc) 45%,transparent 50%)}
.it .c{flex:1;min-width:0}.it small{color:var(--mut);display:block}.it.off .c{opacity:.55}
.mets{display:grid;grid-template-columns:repeat(auto-fill,minmax(130px,1fr));gap:4px 14px;margin-top:8px}
.met{display:flex;align-items:center;gap:6px;font-size:.82em;font-family:ui-monospace,Menlo,monospace}.met span{width:2.4em;color:var(--mut)}
.met .bar{flex:1;height:7px;background:var(--line);border-radius:4px;overflow:hidden}.met .bar i{display:block;height:100%;background:var(--acc)}.met .bar i.hi{background:var(--red)}
.met b{width:3em;text-align:right;font-weight:600}
.st{padding:10px 14px;border-radius:12px;background:var(--card);margin:8px 0;font-size:.92em}
code,pre{font-family:ui-monospace,Menlo,monospace;font-size:.85em}pre{background:var(--bg);border:1px solid var(--line);border-radius:10px;padding:10px;overflow:auto;white-space:pre-wrap;word-break:break-all}
.card p{margin:6px 0}
</style></head>
<body style="--acc:#4ade80"><div class="wrap">
<div class="top"><a class="home" href="/"><b>&#8592;</b> Home</a></div>
<h3>&#128223; On the board's screen</h3>
<div class="st" id="st">...</div>
<p class="mut" style="font-size:.85em;margin-top:0" id="how"></p>
<div class="list" id="srcs"></div>

<h3>&#128241; Send this device's stats</h3>
<div class="card" id="me"></div>

<h3>&#128187; A computer (Windows, macOS, Linux)</h3>
<div class="card">
<p>A small Python script sends the CPU, RAM, GPU (NVIDIA, AMD on Linux), battery and up to 4 disks every 3 seconds.</p>
<div class="btns"><a class="btn pri" href="/rstat/quasi_stats.py" download>Download quasi_stats.py</a></div>
<p class="mut" style="font-size:.85em">1. <span id="srvst">Turn on the ESP Server (Apps &gt; ESP Server) and</span> press <b>Pair a device</b>: a PIN appears.<br>
2. On the computer, once: <code>python3 quasi_stats.py --pair my-pc PIN</code><br>
3. Then, to send: <code>python3 quasi_stats.py</code> (it keeps going until Ctrl+C).<br>
Windows and macOS also need <code>pip install psutil</code>. If <code>quasipc.local</code> isn't found, add <code>--host</code> and QuasiPC's address.
To start it with the computer: Windows, a shortcut to <code>pythonw quasi_stats.py</code> in <code>shell:startup</code>.</p>
</div>

<h3>&#128268; An ESP32 board</h3>
<div class="card">
<p>A board paired with the ESP Server sends a line of figures (percent), over ESP-NOW or Wi-Fi:</p>
<pre>q.stats("cpu=12 ram=40 disk.SD=61 every=5");    // QuasiLink (ESP-NOW)
nas.stats("cpu=12 ram=40 disk.SD=61 every=5");  // NasLogger (HTTP)</pre>
<p class="mut" style="font-size:.85em">Figures: cpu, ram, gpu, bat, and disk.&lt;name&gt; (up to 4, names of 1-3 letters: C, SSD, SD...). <code>every</code> = seconds between two sends: after 2.5 times that without news, the screen goes back to QuasiPC. DogC sends its own when it is turned on in its dashboard.</p>
</div>
</div>
<script src="/os/app.js?1"></script><script>
let S={src:[],me:[]},ROWS=[],timer=0,batt=null,wl=null;
const enc=encodeURIComponent;
const ago=s=>s<5?'now':s<60?s+' s ago':s<3600?Math.floor(s/60)+' min ago':Math.floor(s/3600)+' h ago';
const KIND={espnow:'ESP-NOW board',http:'Wi-Fi board',web:'Browser'};
function bars(m){if(!m.length)return '<small>No figures</small>';return '<div class="mets">'+m.map(([l,p])=>`<div class="met"><span>${esc(l)}</span><div class="bar"><i class="${p>=90?'hi':''}" style="width:${p}%"></i></div><b>${p}%</b></div>`).join('')+'</div>'}
async function load(){
 try{S=await getj('/api/rstat')}catch(e){return}
 ROWS=[{n:'',name:'QuasiPC',sub:'This board, its own figures',m:S.me,live:1}];
 for(const s of S.src)ROWS.push({n:s.n,name:s.n,sub:(KIND[s.k]||'')+' · '+(s.live?'sending, '+ago(s.ago):'silent since '+ago(s.ago)),m:s.m,live:s.live});
 if(S.pick&&!S.src.some(s=>s.n==S.pick))ROWS.push({n:S.pick,name:S.pick,sub:'Nothing received since QuasiPC started',m:[],live:0});
 $('srcs').innerHTML=ROWS.map((r,i)=>`<div class="it${S.pick==r.n?' on':''}${r.live?'':' off'}" onclick="pk(${i})"><div class="r"></div><div class="c"><b>${esc(r.name)}</b><small>${esc(r.sub)}</small>${bars(r.m)}</div></div>`).join('');
 const p=esc(S.pick);
 $('st').innerHTML=!S.scr?'This board has no screen: the figures are only here.':!S.pick?'The screen shows <b>QuasiPC</b>.':S.on?`The screen shows <b>${p}</b> (bar on top, name at the bottom).`:`<b>${p}</b> sends nothing now: the screen shows QuasiPC until it comes back.`;
 $('how').textContent=S.scr?'Tap the device to show. Another device is drawn upside down (the bar on top, the figure at the bottom), so it isn’t taken for QuasiPC. If it stops sending, the screen goes back to QuasiPC by itself, and back to the device when it sends again.':'';
 $('srvst').textContent=S.srv?'In Apps > ESP Server':'Turn on the ESP Server (Apps > ESP Server) and';
}
async function pk(i){const r=ROWS[i];if(r.n==S.pick)return;if(await post('/api/rstat/pick?n='+enc(r.n)))load()}

// ---- this phone / tablet / browser
function defName(){const u=navigator.userAgent;return /iPad|Macintosh.*Mobile/.test(u)?'iPad':/iPhone/.test(u)?'iPhone':/Android/.test(u)?(/Mobile/.test(u)?'Android':'Tablet'):'Browser'}
const nm=()=>localStorage.getItem('rst_name')||defName(), sending=()=>localStorage.getItem('rst_on')=='1';
function figures(){const t=[];if(batt)t.push('bat='+Math.round(batt.level*100));return t}
function drawMe(){
 const f=figures(),can=f.length>0;
 $('me').innerHTML=can?`<p>While this page stays open, this device sends what its browser tells: <b>${f.map(x=>x.replace('bat=','battery ')+'%').join(', ')}</b>. Browsers don’t tell the CPU, RAM or storage: for those a computer uses the script below.</p>
 <div class="field">Name on QuasiPC<input id="nm" maxlength="24" value="${esc(nm())}" ${sending()?'disabled':''}></div>
 <label style="display:flex;gap:8px;align-items:center;font-size:.9em"><input type="checkbox" id="wk" ${localStorage.getItem('rst_wake')=='1'?'checked':''} onchange="localStorage.setItem('rst_wake',this.checked?1:0);wake()"> Keep this screen on while sending</label>
 <div class="btns">${sending()?'<button class="btn dan" onclick="stopSend()">Stop sending</button>':'<button class="btn pri" onclick="startSend()">Start sending</button>'}</div>`
 :'<p>This browser tells nothing about the device it runs on (iPhone and iPad tell nothing to any web page; Firefox and Safari don’t give the battery either). Chrome, Edge or Samsung Internet on Android give the battery.</p>';
}
async function push(){
 if(!sending()||document.visibilityState!='visible')return;
 const f=figures();if(!f.length)return;f.push('every=5');
 const r=await fetch('/api/rstat/push?n='+enc(nm())+'&t='+enc(f.join(' ')),{method:'POST'}).catch(()=>null);
 if(r&&!r.ok){toast(await r.text(),1);localStorage.setItem('rst_on','0');drawMe();wake()}
}
async function startSend(){const n=$('nm').value.trim();if(!/^[A-Za-z0-9_-][A-Za-z0-9._-]{0,23}$/.test(n)){toast('Name: letters, digits, . _ - (at most 24)',1);return}
 localStorage.setItem('rst_name',n);localStorage.setItem('rst_on','1');drawMe();await push();wake();setTimeout(load,400)}
async function stopSend(){localStorage.setItem('rst_on','0');await post('/api/rstat/forget?n='+enc(nm()),1);drawMe();wake();load()}
async function wake(){const want=sending()&&localStorage.getItem('rst_wake')=='1'&&document.visibilityState=='visible';
 try{if(want&&!wl&&navigator.wakeLock){wl=await navigator.wakeLock.request('screen');wl.addEventListener('release',()=>wl=null)}else if(!want&&wl){wl.release();wl=null}}catch(e){}}
document.addEventListener('visibilitychange',()=>{wake();if(document.visibilityState=='visible'){push();load()}});
async function init(){
 if(navigator.getBattery){try{batt=await navigator.getBattery();batt.addEventListener('levelchange',drawMe)}catch(e){}}
 drawMe();load();push();wake();
 if(!timer)timer=setInterval(()=>{push();if(document.visibilityState=='visible')load()},5000);
}
window.onLogin=load;shell('Remote Stats').then(init);
</script></body></html>)HTML";
#include "gz/rstat_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
#include "rstat_agent.h"      // quasi_stats.py, for /rstat/quasi_stats.py
