// The page of "System" (os.h, /system and /api/sys): the board's statistics, like a task manager.
// The chip and QuasiOS, CPU and RAM (with the last minutes), storage, network (and a speed test),
// people and devices, what runs now and what starts at the boot, the time each job of the loop and
// each FreeRTOS task takes. Read only: nothing here turns things on or off (each app does that).
// Included by os.h.
#pragma once

static const char SYS_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>System</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
#xbtn{display:none!important}.top a{color:var(--mut);text-decoration:none;font-size:.9em}
.card2{background:var(--card);border-radius:14px;padding:14px;margin:10px 0}
h3{margin:18px 2px 4px;font-size:1em;color:var(--mut);font-weight:600}
.big{display:grid;grid-template-columns:repeat(auto-fit,minmax(130px,1fr));gap:10px}
.big>div{background:var(--card);border-radius:14px;padding:12px}.big small{color:var(--mut);display:block;font-size:.8em}
.big b{font-size:1.6em;display:block;margin:2px 0}.big svg{width:100%;height:34px;display:block}
.meter{height:12px;border-radius:6px;background:var(--line);overflow:hidden;margin:6px 0 2px}.meter i{display:block;height:100%;background:var(--acc)}
.kv{display:grid;grid-template-columns:auto 1fr;gap:5px 14px;font-size:.92em}.kv>span:nth-child(odd){color:var(--mut)}.kv>span:nth-child(even){text-align:right;word-break:break-word}
table{width:100%;border-collapse:collapse;font-size:.9em}td,th{padding:7px 4px;border-bottom:1px solid var(--line);text-align:left}
th{color:var(--mut);font-weight:500;font-size:.85em}td.n,th.n{text-align:right;white-space:nowrap}tr:last-child td{border:0}
.dot{display:inline-block;width:8px;height:8px;border-radius:4px;margin-right:6px;background:var(--mut)}.dot.on{background:#3c3}
.cpub{height:4px;border-radius:2px;background:var(--acc);margin-top:3px;min-width:1px}
.note2{font-size:.82em;color:var(--mut);margin:6px 2px}
a.btn{color:inherit;text-decoration:none;text-align:center}
</style></head>
<body style="--acc:#2ec4b6"><div class="wrap">
<div class="top"><a class="home" href="/"><b>&#8592;</b> Home</a></div>
<div class="big">
 <div><small>CPU</small><b id="cpu">-</b><svg id="gc" viewBox="0 0 60 34" preserveAspectRatio="none"></svg></div>
 <div><small>RAM in use</small><b id="ram">-</b><svg id="gr" viewBox="0 0 60 34" preserveAspectRatio="none"></svg></div>
 <div><small>Chip temperature</small><b id="tmp">-</b><small id="tmpw"></small></div>
 <div><small>On for</small><b id="up">-</b><small id="crash"></small></div>
</div>
<h3>&#9881;&#65039; What runs now</h3>
<div class="card2"><table><thead><tr><th>Process</th><th class="n">CPU</th><th class="n">State</th></tr></thead><tbody id="procs"></tbody></table>
 <p class="note2">The share of the board's time in the last seconds. The web server's share includes the pages, the files and the requests of every app (Remote Stats, Notifications... work only when asked).</p></div>
<h3>&#128640; At the boot</h3><div class="card2"><div class="kv" id="boot"></div></div>
<h3>&#129504; Memory (RAM)</h3>
<div class="card2"><div class="meter"><i id="rmm"></i></div><div class="kv" id="mem" style="margin-top:8px"></div>
 <p class="note2">Taken at the boot by:</p><div class="kv" id="marks"></div></div>
<h3>&#128190; Storage</h3>
<div class="card2"><div id="sto"></div><div class="btns"><a class="btn" href="/space">What fills it (Space) &#8594;</a></div></div>
<h3>&#128246; Network</h3>
<div class="card2"><div class="kv" id="net"></div>
 <div class="btns"><button class="btn pri" id="spb" onclick="speed()">Test the speed</button></div><p class="note2" id="spr">From the board to this device, over Wi-Fi: about 1 MB.</p></div>
<h3>&#128101; People and devices</h3><div class="card2"><div class="kv" id="ppl"></div></div>
<h3>&#128187; The board</h3><div class="card2"><div class="kv" id="spec"></div></div>
<h3>&#129520; Tasks (FreeRTOS)</h3>
<div class="card2"><table><thead><tr><th>Task</th><th class="n">CPU</th><th class="n">Free stack</th></tr></thead><tbody id="tasks"></tbody></table>
 <p class="note2">The system's threads: everything above runs inside "QuasiOS".</p></div>
</div>
<script src="/os/app.js?1"></script><script>
const KB=b=>b<1024?b+' B':b<1048576?(b/1024).toFixed(1)+' KB':b<1073741824?(b/1048576).toFixed(1)+' MB':(b/1073741824).toFixed(2)+' GB';
const kv=l=>l.filter(x=>x&&x[1]!==''&&x[1]!=null).map(([k,v])=>`<span>${esc(k)}</span><span>${v}</span>`).join('');
const dur=s=>{const d=s/86400|0,h=s/3600%24|0,m=s/60%60|0;return d?d+'d '+h+'h':h?h+'h '+m+'m':m+'m '+(s%60)+'s'};
const JOB={web:'Web server',app:'',devices:'ESP Server (boards)',screencap:'Screen Recorder',dns:'Captive portal (DNS)',net:'Wi-Fi manager',auto:'Q Automate',
 pets:'QuasiPets',share:'Share',space:'Space (looking at the card)',gallery:'Gallery',music:'Music',btc:'BTC etc.',weather:'Weather',traffic:'Traffic',notify:'Notifications'};
const FEATJOB={pets:'pets',share:'share',space:'space',gallery:'gallery',music:'music',btc:'btc',weather:'weather',traffic:'traffic',notify:'notify',auto:'auto'};
const TASK={loopTask:'QuasiOS (the loop: all of the above)',IDLE:'Idle (free time)',IDLE0:'Idle (free time)',tiT:'Network (TCP/IP)',wifi:'Wi-Fi driver',sys_evt:'System events',
 esp_timer:'Timers','Tmr Svc':'Software timers',arduino_events:'Network events',ipc0:'IPC',main:'Start-up',btController:'Bluetooth',nimble_host:'Bluetooth host'};
const ST=['Own hotspot','Joining the home Wi-Fi','Home Wi-Fi','Hotspot (the home Wi-Fi is not reachable)'];
let P=null,HC=[],HR=[],busy=0;
function spark(id,h,max){const n=h.length;if(n<2)return;$(id).innerHTML=`<polyline fill="none" stroke="var(--acc)" stroke-width="1.5" vector-effect="non-scaling-stroke" points="${h.map((v,i)=>((60-n+1+i)*(60/59)).toFixed(1)+','+(33-v/max*31).toFixed(1)).join(' ')}"/>`}
function sig(r){return r>=-55?'excellent':r>=-67?'good':r>=-75?'fair':r>=-85?'weak':'very weak'}
async function load(){if(busy)return;busy=1;try{const r=await fetch('/api/sys',{cache:'no-store'});
 if(r.status==401||r.status==403){$('procs').innerHTML='<tr><td colspan=3>Only the master sees the statistics: log in.</td></tr>';return}
 if(!r.ok)throw 0;const j=await r.json();draw(j,P);P=j}catch(e){toast('Board not reachable',1)}finally{busy=0}}
function draw(j,p){const used=j.htot-j.heap,dt=p?j.now-p.now:0;
 HC.push(j.cpu);HR.push(used/j.htot*100);if(HC.length>60){HC.shift();HR.shift()}
 $('cpu').textContent=j.cpu+'%';$('ram').textContent=Math.round(used/j.htot*100)+'%';spark('gc',HC,100);spark('gr',HR,100);
 $('tmp').textContent=j.temp==null?'-':j.temp.toFixed(0)+' °C';$('tmpw').textContent=j.temp==null?'':j.temp<60?'fine':j.temp<75?'warm':'hot';
 $('up').textContent=dur(j.uptime);$('crash').textContent=j.crash?'Last problem: '+j.crash:'';
 // the processes: the app in front, the jobs of the loop (own time), the apps that are on
 const jp=p?Object.fromEntries(p.jobs.map(x=>[x[0],x[1]])):{},pc=id=>{const x=j.jobs.find(y=>y[0]==id);return x&&dt>0&&jp[id]!=null?(x[1]-jp[id])/dt*100:null};
 const on=Object.fromEntries(j.feats.map(f=>[f[0],!!f[2]])),rows=[];
 rows.push({n:j.proc.name+(j.proc.id=='nas'?' (files, screen, dashboard)':''),c:pc('app'),s:'in front'});
 rows.push({n:JOB.web,c:pc('web'),s:'always'});rows.push({n:JOB.net,c:pc('net'),s:'always'});
 for(const x of j.jobs){if(['app','web','net'].includes(x[0]))continue;const f=Object.keys(FEATJOB).find(k=>FEATJOB[k]==x[0]);
  if(f&&!on[f]&&!(pc(x[0])>0.05))continue;rows.push({n:JOB[x[0]]||x[0],c:pc(x[0]),s:f?'on':'running'})}
 for(const f of j.feats)if(f[2]&&!FEATJOB[f[0]]&&!rows.some(r=>r.n==f[1]))rows.push({n:f[1],c:null,s:'on, when asked'});
 rows.sort((a,b)=>(b.c||0)-(a.c||0));
 $('procs').innerHTML=rows.map(r=>`<tr><td><span class="dot on"></span>${esc(r.n)}${r.c!=null?`<div class="cpub" style="width:${Math.min(100,r.c).toFixed(1)}%"></div>`:''}</td><td class="n">${r.c==null?'-':r.c<0.1?'0%':r.c.toFixed(1)+'%'}</td><td class="n mut">${r.s}</td></tr>`).join('');
 const offs=j.feats.filter(f=>!f[2]).map(f=>f[1]);
 $('boot').innerHTML=kv([['The app at the boot',esc(j.boot)],['Network drive','always (with the NAS)'+(j.bgfiles?', and behind the app now':'')],
  ['NAS apps that start',esc(j.feats.filter(f=>f[2]).map(f=>f[1]).join(', ')||'none')],['Q Automate rules on',on.auto?String(j.auto):'off'],
  ['Off (no memory, no time)',esc(offs.join(', ')||'none')]]);
 // memory
 $('rmm').style.width=(used/j.htot*100).toFixed(1)+'%';
 $('mem').innerHTML=kv([['Total',KB(j.htot)],['In use',KB(used)],['Free',KB(j.heap)],['Lowest free since the boot',KB(j.hmin)],['Biggest free block',KB(j.block)],j.psram?['PSRAM',KB(j.psram)]:0]);
 $('marks').innerHTML=kv(j.marks.map(m=>[m[0],KB(Math.max(0,m[1]))]));
 // storage
 $('sto').innerHTML=[['microSD',j.st[0]],['Internal memory',j.st[1]]].map(([n,[t,u]])=>t?`<div style="margin:6px 0 12px"><div class="kv"><span>${n}</span><span>${KB(u)} of ${KB(t)} (${(u/t*100).toFixed(0)}%) &middot; free ${KB(t-u)}</span></div><div class="meter"><i style="width:${(u/t*100).toFixed(1)}%"></i></div></div>`:`<p class="mut">${n}: not there</p>`).join('');
 // network
 const n=j.net;$('net').innerHTML=kv([['Mode',esc(ST[n.state]||'')],n.ssid?['Home Wi-Fi',esc(n.ssid)]:0,n.ssid?['Signal',`${n.rssi} dBm (${sig(n.rssi)})`]:0,n.phy?['Standard',esc(n.phy)]:0,
  ['Channel',n.ch],n.ip?['Address',esc(n.ip)]:0,n.ap?['Hotspot',esc(n.ap)+' ('+esc(n.apip)+')']:0,n.ap?['On the hotspot',n.apn+' device'+(n.apn==1?'':'s')]:0,['Name',esc(n.host)],['Transmit power',n.tx+' dBm']]);
 const q=j.people;$('ppl').innerHTML=kv([['Accounts',q.accounts],['Logged in (devices)',q.sessions],['Devices that used the NAS (10 min)',q.clients],
  ['ESP boards',q.esps?q.devon+' active of '+q.devices:'ESP Server off']]);
 // the board
 $('spec').innerHTML=kv([['QuasiOS',esc(j.os)],['Build',esc(j.build)],['Board',esc(j.board)],['Chip',esc(j.chip)+' v'+(j.rev/100|0)+'.'+(j.rev%100)],['CPU',j.cores+' core'+(j.cores>1?'s':'')+', '+j.mhz+' MHz'],
  ['Flash',KB(j.flash)+', '+j.fmhz+' MHz'],['RAM',KB(j.htot)+' for the programs'],['Firmware',KB(j.sketch)+' (room: '+KB(j.slot)+')'],['ESP-IDF',esc(j.idf)],['MAC',esc(j.mac)]]);
 // tasks
 const tp=p?Object.fromEntries(p.tasks.map(x=>[x[0],x[1]])):{};
 const tl=j.tasks.map(t=>({n:TASK[t[0]]||t[0],raw:t[0],c:dt>0&&tp[t[0]]!=null?((t[1]-tp[t[0]]+4294967296)%4294967296)/dt*100:null,s:t[2]})).sort((a,b)=>(b.c||0)-(a.c||0)||a.n.localeCompare(b.n));
 $('tasks').innerHTML=tl.map(t=>`<tr><td title="${esc(t.raw)}">${esc(t.n)}${t.c!=null?`<div class="cpub" style="width:${Math.min(100,t.c).toFixed(1)}%"></div>`:''}</td><td class="n">${t.c==null?'-':t.c.toFixed(1)+'%'}</td><td class="n">${KB(t.s)}</td></tr>`).join('')}
async function speed(){const b=$('spb');b.disabled=true;$('spr').textContent='Testing...';
 try{const t0=performance.now(),r=await fetch('/api/sys/speed?kb=1024&t='+Date.now(),{cache:'no-store'});if(!r.ok)throw await r.text();const n=(await r.arrayBuffer()).byteLength,s=(performance.now()-t0)/1000;
  $('spr').innerHTML=`<b>${(n*8/s/1e6).toFixed(1)} Mbit/s</b> (${KB(n/s)}/s) from the board to this device`}catch(e){$('spr').textContent='The test did not finish: '+e}
 b.disabled=false}
let T=0;function run(){load();clearInterval(T);T=setInterval(()=>{if(!document.hidden)load()},3000)}
window.onLogin=run;shell('System').then(run);
</script></body></html>)HTML";
#include "gz/sys_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
