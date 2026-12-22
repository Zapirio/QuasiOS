// Phone page of the "Backup" app (proc_backup.h, which includes it inside its namespace).
#pragma once

static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Backup</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
.box{background:var(--card);border-radius:14px;padding:14px 16px;margin:12px 0}.box h2{margin:0 0 6px;font-size:1.1em}
.mode{display:flex;gap:12px;align-items:center;width:100%;text-align:left;background:var(--card);border:2px solid var(--line);border-radius:14px;padding:13px;margin:8px 0;cursor:pointer}
.mode.on{border-color:var(--acc)}.mode:disabled{opacity:.45;cursor:default}.mode .ic{font-size:1.8em}.mode b{display:block;color:var(--acc)}.mode span{font-size:.86em;color:var(--mut)}
.opt{display:flex;gap:10px;align-items:flex-start;padding:7px 0;cursor:pointer}.opt input{width:20px;height:20px;flex-shrink:0}.opt small{display:block;color:var(--mut)}
.big{font:700 3em ui-monospace,Menlo,monospace;color:var(--acc);text-align:center;margin:6px 0 0}
.meter{height:10px;background:var(--line);border-radius:5px;overflow:hidden;margin:10px 0}.meter i{display:block;height:100%;background:var(--acc);width:0;transition:width .4s}
.cur{font-size:.85em;color:var(--mut);word-break:break-all;min-height:1.3em;text-align:center}
.warn{background:#2a1d08;border:1px solid #6a4a10;color:#ffd27a;border-radius:12px;padding:10px 12px;margin:10px 0;font-size:.88em}
.go{display:block;width:100%;text-align:center;text-decoration:none;padding:14px;font-size:1.08em;margin-top:12px;box-sizing:border-box}
details{margin:12px 0}summary{cursor:pointer;color:var(--acc)}details p,details li{font-size:.9em;color:var(--mut)}details ol{padding-left:20px}
</style></head>
<body style="--acc:#00e5ff"><div class="wrap">
<div id="login" class="box hide">Only the master can make a backup: log in above.</div>
<div id="all" class="hide">
<div class="box"><h2 id="lastT"></h2><div class="mut" id="lastD" style="font-size:.9em"></div></div>
<div id="note" class="warn hide"></div>

<div id="v0">
 <button class="mode" id="mAll" onclick="mode('all')"><span class="ic">&#128190;</span><div><b>Everything</b><span>The whole microSD in one ZIP file.</span></div></button>
 <button class="mode" id="mNew" onclick="mode('new')"><span class="ic">&#10024;</span><div><b>Only new and changed</b><span id="mNewT">What you added or changed since the last backup: a smaller ZIP, to keep next to the others.</span></div></button>
 <div class="box"><label class="opt"><input type="checkbox" id="apps" checked><div>Also what the apps keep<small>To Do, Noticine, Vault (still encrypted), the installed apps and their data: a hidden folder, .sys</small></div></label>
  <details id="fd" class="hide"><summary>Leave out some folders</summary><p>Ticked: not in the backup.</p><div id="fl"></div></details></div>
 <button class="btn pri go" onclick="look()">Prepare the backup</button>
 <p class="mut" style="font-size:.85em">First the board reads the card (the first time takes a while), then you download the ZIP. While Backup is open the NAS is off.</p>
</div>

<div id="v1" class="hide box"><div class="big" id="p1"></div><div class="meter"><i id="b1"></i></div><div class="cur" id="n1"></div>
 <p class="mut" style="font-size:.86em;text-align:center" id="t1"></p><div class="btns"><button class="btn" onclick="stop()">Cancel</button></div></div>

<div id="v2" class="hide box"><h2 id="rT"></h2><p class="mut" id="rD" style="margin:4px 0;font-size:.92em"></p>
 <div id="rW" class="warn hide"></div>
 <a class="btn pri go" id="dl">&#11015;&#65039; Download the ZIP</a>
 <p class="mut" style="font-size:.85em">It is saved where this phone or computer keeps its downloads. If it breaks, tap Resume in the browser's downloads: it goes on from where it was.</p>
 <div class="btns"><button class="btn" onclick="stop()">Prepare another one</button></div></div>

<div id="v3" class="hide box"><div class="big" id="p3"></div><div class="meter"><i id="b3"></i></div><div class="cur" id="n3"></div>
 <p class="mut" style="font-size:.86em;text-align:center" id="t3"></p>
 <p class="mut" style="font-size:.85em">You can close this page, but leave Backup open on the board and this device awake and near it, until the download ends.</p>
 <div class="btns"><button class="btn" onclick="stop()">Stop</button></div></div>

<div id="v4" class="hide box" style="text-align:center"><div style="font-size:3em" id="dI">&#9989;</div><h2 id="dT"></h2><p class="mut" id="dD" style="font-size:.92em"></p>
 <div class="btns"><button class="btn pri" onclick="stop()">OK</button></div></div>

<div class="box"><div class="field" style="margin:0">Remind me when the last backup is older than<select id="ev" onchange="post('/api/backup/every?d='+this.value)"><option value="0">Never remind me</option><option value="7">1 week</option><option value="14">2 weeks</option><option value="30">1 month</option><option value="60">2 months</option><option value="90">3 months</option></select></div>
 <p class="mut" style="font-size:.82em;margin:6px 0 0">On the home and on the board's screen, among the To Do reminders.</p></div>
<details><summary>How do I put the files back?</summary><ol>
 <li>Open the ZIP on a computer: Windows, macOS and Linux do it by themselves.</li>
 <li>One file or a folder: copy it to the QuasiPC from Files, or from the network drive.</li>
 <li>A new microSD: format it as FAT32, put it in the computer and copy everything inside the ZIP to it, with the hidden folder .sys too. Then update QuasiOS from the web installer, which adds the system's own files.</li>
 <li>If you also saved "only new" ZIPs, copy the full one first, then the others from the oldest to the newest.</li></ol></details>
</div></div>
<script src="/os/app.js?1"></script><script>
let S={},M='all',T=null,first=true;
const sz=b=>b<1048576?Math.max(1,Math.round(b/1024))+' KB':b<1073741824?(b/1048576).toFixed(b<1e7?1:0)+' MB':(b/1073741824).toFixed(2)+' GB';
const num=(n,w)=>n.toLocaleString()+' '+w+(n==1?'':'s');
const span=s=>s<90?Math.round(s)+' s':s<5400?Math.round(s/60)+' min':Math.floor(s/3600)+' h '+Math.round(s%3600/60)+' min';
function mode(m){M=m;$('mAll').classList.toggle('on',m=='all');$('mNew').classList.toggle('on',m=='new')}
async function look(){const b=new URLSearchParams();b.append('mode',M);b.append('apps',$('apps').checked?1:0);
 $('fl').querySelectorAll('input:checked').forEach(x=>b.append('x',x.dataset.n));
 const r=await fetch('/api/backup/look',{method:'POST',body:b}).catch(()=>null);if(!r||!r.ok)toast(r?await r.text():'Board not reachable',1);poll()}
async function stop(){await post('/api/backup/stop',1);poll()}
async function folders(){const l=await getj('/api/backup/folders').catch(()=>[]);$('fd').classList.toggle('hide',!l.length);
 $('fl').innerHTML=l.map((n,i)=>`<label class="opt"><input type="checkbox"><div>${esc(n)}</div></label>`).join('');
 $('fl').querySelectorAll('input').forEach((x,i)=>x.dataset.n=l[i])}
function show(){const days=S.last?Math.floor((Date.now()/1000-S.last)/86400):0;
 $('lastT').textContent=!S.last?'No backup yet':days<1?'Last backup: less than a day ago':'Last backup: '+num(days,'day')+' ago';
 $('lastD').textContent=S.last?new Date(S.last*1000).toLocaleString(undefined,{dateStyle:'medium',timeStyle:'short'})+' · '+num(S.lf,'file')+', '+sz(S.lb)+(S.lm?' (only new and changed)':''):'If the microSD breaks, everything on it is lost. A copy on this phone or on a computer is all it takes.';
 $('mNew').disabled=!S.can;if(!S.can&&M=='new')mode('all');
 const note=!S.sd?'There is no microSD in the board.':S.note;$('note').textContent=note;$('note').classList.toggle('hide',!note);
 const v={idle:0,look:1,ready:2,send:3,done:4}[S.st];for(let i=0;i<5;i++)$('v'+i).classList.toggle('hide',i!=v);
 if(v==1){$('p1').textContent=S.cnt?'...':S.pct+'%';$('b1').style.width=(S.cnt?0:S.pct)+'%';$('n1').textContent=S.cnt?'':S.name;
  $('t1').textContent=S.cnt?'Counting: '+num(S.files,'file')+', '+sz(S.bytes):`Reading the card: ${S.df.toLocaleString()} of ${num(S.files,'file')}. The next time only the new ones.`}
 if(v==2){$('rT').textContent=S.top?`Stopped at ${Math.floor(S.top*100/S.bytes)}%`:'Ready: '+num(S.files,'file')+', '+sz(S.bytes);
  $('rD').textContent=(S.mode?'Only new and changed. ':'')+(S.top?num(S.files,'file')+', '+sz(S.bytes)+' in all. ':'')+'It takes about '+span((S.bytes-S.top)/(S.speed||500000))+', depending on the Wi-Fi.';
  $('dl').href='/api/backup/get?id='+S.id;$('dl').innerHTML=S.top?'&#11015;&#65039; Download it from the start':'&#11015;&#65039; Download the ZIP';
  const w=[];if(S.skipped)w.push(num(S.skipped,'file')+' left out, they can\'t be read'+(S.sn?' (the last: '+S.sn+')':'')+'.');
  if(S.big)w.push('This ZIP is bigger than 4 GB: better on a computer, and not on a USB stick formatted as FAT32.');
  else if(S.bytes>1e9)w.push('It is big: a computer is a better place than a phone.');
  $('rW').textContent=w.join(' ');$('rW').classList.toggle('hide',!w.length)}
 if(v==3){$('p3').textContent=S.pct+'%';$('b3').style.width=S.pct+'%';$('n3').textContent=S.name||'Finishing...';
  $('t3').textContent=`${sz(S.top)} of ${sz(S.bytes)}`+(S.speed>1000?` · ${(S.speed/1048576).toFixed(2)} MB/s`:'')+(S.eta?` · about ${span(S.eta)} left`:'')}
 if(v==4){$('dI').innerHTML=S.note?'&#9888;&#65039;':'&#9989;';$('dT').textContent=S.note?'Saved, but look at the note above':'Backup done';
  $('dD').textContent=num(S.files,'file')+', '+sz(S.bytes)+'. The ZIP is in the downloads of the device that asked for it: keep it in a safe place, away from the board.'}}
async function poll(){clearTimeout(T);
 try{S=await getj('/api/backup');$('login').classList.add('hide');$('all').classList.remove('hide');if(first){first=false;$('ev').value=S.every;if($('ev').selectedIndex<0)$('ev').value=30;folders()}show()}
 catch(e){if(e=='auth'||e&&e.message=='auth'){$('login').classList.remove('hide');$('all').classList.add('hide');first=true}}
 T=setTimeout(poll,S.st=='look'||S.st=='send'?1200:4000)}
$('dl').onclick=()=>setTimeout(poll,1200);
window.onLogin=poll;mode('all');shell('Backup').then(poll);
</script></body></html>)HTML";
#include "gz/backup_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
