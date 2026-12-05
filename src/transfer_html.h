// Phone page of the "Phone to SD" app (proc_transfer.h).
// 0. the user picks the way: "By month" (photos and videos, steps 1-4) or
//    "Manual" (any files, all copied as they are into /Phone/Files)
// 1. pick photos and videos (or a whole folder, where the browser allows it)
// 2. the page finds each file's date: from the name (IMG_20240512_..., VID_,
//    PXL_, WhatsApp...), else from the EXIF date inside the photo, else from
//    the MP4/MOV header, else the file's own date; groups them by year/month
// 3. choose months (or whole years) and transfer: 128 KB pieces with CRC-32,
//    resume after any interruption, read-back check by the board
// 4. final message: the files are on the card, keep or delete the phone's copies
#pragma once

static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Phone to SD</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
.pick{display:flex;flex-direction:column;gap:10px}.pick .btn{padding:16px;font-size:1.05em}
.yr{background:var(--card);border-radius:14px;margin:10px 0;overflow:hidden}
.yh,.mo{display:flex;align-items:center;gap:12px;padding:13px 14px;cursor:pointer;user-select:none}
.yh{border-bottom:1px solid var(--line)}.yh b{font-size:1.2em;flex:1}.yh span,.mo small{color:var(--mut);font-size:.82em}
.mo{padding-left:22px;border-bottom:1px solid var(--line)}.mo:last-child{border:0}.mo b{flex:1;font-weight:500}
input[type=checkbox]{width:22px;height:22px}
.foot{position:sticky;bottom:0;background:var(--bg);padding:12px 0 14px;border-top:1px solid var(--line);margin-top:10px}
.foot .sum{font-size:.9em;color:var(--mut);margin-bottom:8px}
.big{font:700 3em ui-monospace,Menlo,monospace;color:var(--acc);text-align:center;margin:10px 0 0}
.meter{height:10px;background:var(--card);border-radius:5px;overflow:hidden;margin:10px 0}.meter i{display:block;height:100%;background:var(--acc);width:0;transition:width .4s}
.stat{display:grid;grid-template-columns:1fr 1fr;gap:6px;font-size:.88em;color:var(--mut)}.stat b{color:var(--fg);font-weight:600}
.cur{font-size:.85em;color:var(--mut);word-break:break-all;min-height:1.3em;margin:6px 0}
.warn{background:#2a1d08;border:1px solid #6a4a10;color:#ffd27a;border-radius:12px;padding:10px 12px;margin:10px 0;font-size:.88em}
.done{text-align:center;padding:10px 0}.done .ic{font-size:3.4em}.done h2{margin:6px 0 10px}.done p{line-height:1.5}
.fl{font-size:.8em;color:var(--red);word-break:break-all}
.mode{display:flex;gap:14px;align-items:center;width:100%;text-align:left;background:var(--card);border:2px solid var(--line);border-radius:16px;padding:16px;margin:10px 0;cursor:pointer}
.mode:active{border-color:var(--acc)}.mode .ic{font-size:2.2em}.mode b{display:block;font-size:1.1em;color:var(--acc);margin-bottom:3px}.mode span{font-size:.86em;color:var(--mut)}
.backl{background:none;border:0;color:var(--acc);padding:6px 0;cursor:pointer;font-size:.95em}
.fil{display:flex;align-items:center;gap:12px;padding:11px 14px;border-bottom:1px solid var(--line);cursor:pointer}.fil:last-child{border:0}.fil b{flex:1;font-weight:500;word-break:break-all}.fil small{color:var(--mut);white-space:nowrap}
</style></head>
<body style="--acc:#00e6aa"><div class="wrap">
<div id="v0"><p class="mut">Copy files from this phone to the board's microSD. Every file is checked on the card. Nothing is deleted from the phone.</p>
 <button class="mode" onclick="setMode('month')"><span class="ic">&#128197;</span><div><b>By month</b><span>Photos and videos: they are sorted by year and month and you tick the months to copy. Saved in /Phone/year/month.</span></div></button>
 <button class="mode" onclick="setMode('man')"><span class="ic">&#128193;</span><div><b>Manual</b><span>Any kind of file, chosen by you one by one (documents, music, photos...). Saved as they are in /Phone/Files.</span></div></button>
 <div id="space" class="mut" style="font-size:.85em;margin-top:14px"></div>
 <p class="mut" style="font-size:.8em">If the button to choose files does nothing, this page is open in the small Wi-Fi sign-in window: open <b id="here"></b> in Chrome or Safari instead.</p></div>
<div id="v1" class="hide"><button class="backl" onclick="show(0)">&#8592; Change mode</button><p class="mut" id="v1t"></p>
 <div class="pick"><button class="btn pri" id="pickb" onclick="$(MODE=='man'?'fa':'fi').click()">Choose photos and videos</button>
 <button class="btn hide" id="dirb" onclick="$('di').click()">Choose a whole folder (e.g. DCIM/Camera)</button></div>
 <input type="file" id="fi" multiple accept="image/*,video/*" hidden onchange="got(this.files)">
 <input type="file" id="fa" multiple hidden onchange="got(this.files)">
 <input type="file" id="di" webkitdirectory multiple hidden onchange="got(this.files)"></div>
<div id="v2" class="hide"><button class="backl" onclick="show(0)">&#8592; Change mode</button><div class="cur" id="scan"></div>
 <div class="chips hide" id="kind" style="margin:6px 0"><button data-k="all" onclick="setKind('all')">Photos and videos</button><button data-k="img" onclick="setKind('img')">Only photos</button><button data-k="vid" onclick="setKind('vid')">Only videos</button></div>
 <div id="years"></div><div class="btns hide" id="moreb"><button class="btn" onclick="$('fa').click()">+ Add more files</button></div>
 <div class="foot"><div class="sum" id="sum"></div><div class="btns" style="margin:0"><button class="btn" onclick="selAll(true)">All</button><button class="btn" onclick="selAll(false)">None</button>
 <button class="btn pri" id="go" style="flex:2" onclick="run()">Transfer</button></div></div></div>
<div id="v3" class="hide"><div class="big" id="pct">0%</div><div class="meter"><i id="bar"></i></div>
 <div class="cur" id="now"></div><div class="stat" id="st"></div><div id="msg" class="warn hide"></div>
 <p class="mut" style="font-size:.82em">Keep this page open and the screen on. If something stops it (the phone locks, the board restarts), choose the same months (or files) again: what is already on the card is skipped and a half-copied file goes on where it stopped.</p>
 <div class="btns"><button class="btn" id="stopb" onclick="STOP=true;this.disabled=true;this.textContent='Stopping after this piece...'">Stop</button></div></div>
<div id="v4" class="hide"></div>
</div>
<script src="/os/app.js?1"></script><script>
const MN=['January','February','March','April','May','June','July','August','September','October','November','December'];
const two=v=>String(v).padStart(2,'0'),gb=b=>b>=1073741824?(b/1073741824).toFixed(2)+' GB':(b/1048576).toFixed(1)+' MB';
const dur=s=>s>=3600?Math.floor(s/3600)+' h '+Math.floor(s/60)%60+' min':s>=60?Math.ceil(s/60)+' min':Math.ceil(s)+' s';
let INFO={},F=[],SEL=new Set(),STOP=false,EST=700*1024,MODE='month',KIND='all';   // first guess: 700 KB/s
const canDir='webkitdirectory' in document.createElement('input')&&!/iPhone|iPad/.test(navigator.userAgent);
$('here').textContent='http://'+location.host;
function setMode(m){MODE=m;F=[];SEL.clear();$('dirb').classList.toggle('hide',m=='man'||!canDir);
 $('pickb').textContent=m=='man'?'Choose files':'Choose photos and videos';
 $('v1t').textContent=m=='man'?'Choose the files to copy. You can add more afterwards.':'Choose the photos and videos (all of them is fine): next you pick the months.';show(1)}
function setKind(k){KIND=k;draw()}
const kindOk=x=>MODE=='man'||KIND=='all'||(KIND=='vid')==x.v;
// ---- CRC-32 (same as zlib and the board) ----
const CT=(()=>{const t=new Int32Array(256);for(let n=0;n<256;n++){let c=n;for(let k=0;k<8;k++)c=c&1?0xEDB88320^(c>>>1):c>>>1;t[n]=c}return t})();
function crc32(c,b){c=~c;for(let i=0;i<b.length;i++)c=CT[(c^b[i])&255]^(c>>>8);return ~c>>>0}
const hex=v=>v.toString(16).padStart(8,'0');
async function crcRange(f,a,b){let c=0;for(let o=a;o<b;o+=1048576)c=crc32(c,new Uint8Array(await f.slice(o,Math.min(b,o+1048576)).arrayBuffer()));return c}
// ---- the date of a photo / video ----
function dateFromName(n){let m=n.match(/(?:^|\D)((?:19|20)\d\d)[-_.]?([01]\d)[-_.]?([0-3]\d)(?:\D|$)/);
 if(m&&+m[2]>=1&&+m[2]<=12&&+m[3]>=1&&+m[3]<=31)return new Date(+m[1],+m[2]-1,+m[3]);
 m=n.match(/(?:^|\D)(1[3-9]\d{11})(?:\D|$)/);return m?new Date(+m[1]):null}
const L1=new TextDecoder('latin1');
async function exifDate(f){const s=L1.decode(await f.slice(0,131072).arrayBuffer());
 const m=s.match(/((?:19|20)\d\d):([01]\d):([0-3]\d) [0-2]\d:[0-5]\d:[0-5]\d/);return m?new Date(+m[1],+m[2]-1,+m[3]):null}
async function mp4Date(f){for(const [a,b] of [[0,Math.min(f.size,524288)],[Math.max(0,f.size-1048576),f.size]]){
 const u=new Uint8Array(await f.slice(a,b).arrayBuffer());
 for(let i=0;i+16<u.length;i++)if(u[i]==109&&u[i+1]==118&&u[i+2]==104&&u[i+3]==100){const dv=new DataView(u.buffer,u.byteOffset+i+4,12);
  const t=u[i+4]==1?Number(dv.getBigUint64(4)):dv.getUint32(4);if(t>2082844800+946684800&&t<2082844800+4102444800)return new Date((t-2082844800)*1000)}}return null}
const isVid=f=>/^video\//.test(f.type)||/\.(mp4|mov|3gp|mkv|webm|avi|m4v)$/i.test(f.name);
const isMedia=f=>isVid(f)||/^image\//.test(f.type)||/\.(jpe?g|png|heic|heif|gif|webp|dng|raw|bmp|tiff?)$/i.test(f.name);
async function got(list){
 if(MODE=='man'){const have=new Set(F.map(x=>x.f.name+'|'+x.f.size));let n=0;
  for(const f of list){if(!f.size||have.has(f.name+'|'+f.size))continue;have.add(f.name+'|'+f.size);const k='f'+F.length;F.push({f,k,man:true,v:isVid(f),id:F.length,st:''});SEL.add(k);n++}
  $('fa').value='';if(!F.length)return toast('No files chosen',1);show(2);$('scan').textContent=F.length+' files chosen';draw();return}
 const a=[...list].filter(f=>isMedia(f)&&f.size>0);if(!a.length)return toast('No photos or videos there',1);
 show(2);F=[];SEL.clear();
 for(let i=0;i<a.length;i++){const f=a[i];if(i%10==0)$('scan').textContent=`Reading the dates... ${i}/${a.length}`;
  let d=dateFromName(f.name);try{if(!d)d=isVid(f)?await mp4Date(f):await exifDate(f)}catch(e){}if(!d||isNaN(d))d=new Date(f.lastModified);
  F.push({f,d,y:d.getFullYear(),m:d.getMonth()+1,k:d.getFullYear()+'-'+two(d.getMonth()+1),v:isVid(f),id:i,st:''})}
 F.sort((a,b)=>a.d-b.d);$('scan').textContent=a.length+' photos and videos found';draw()}
function show(n){for(let i=0;i<=4;i++)$('v'+i).classList.toggle('hide',i!=n)}
function draw(){$('kind').classList.toggle('hide',MODE=='man');$('moreb').classList.toggle('hide',MODE!='man');
 document.querySelectorAll('#kind button').forEach(b=>b.classList.toggle('on',b.dataset.k==KIND));
 if(MODE=='man'){$('years').innerHTML='<div class="yr">'+F.map((x,i)=>`<label class="fil"><input type="checkbox" ${SEL.has(x.k)?'checked':''} onchange="selM('${x.k}',this.checked)"><b>${esc(x.f.name)}</b><small>${gb(x.f.size)}</small></label>`).join('')+'</div>';foot();return}
 const Y={};for(const x of F.filter(kindOk)){const y=Y[x.y]??={},m=y[x.m]??={n:0,v:0,b:0};m.n++;m.v+=x.v;m.b+=x.f.size}
 $('years').innerHTML=Object.keys(Y).sort((a,b)=>b-a).map(y=>{const ms=Object.keys(Y[y]).sort((a,b)=>b-a);let n=0,b=0;ms.forEach(m=>{n+=Y[y][m].n;b+=Y[y][m].b});
  const all=ms.every(m=>SEL.has(y+'-'+two(m))),some=ms.some(m=>SEL.has(y+'-'+two(m)));
  return `<div class="yr"><label class="yh"><input type="checkbox" ${all?'checked':''} data-ind="${some&&!all?1:0}" onchange="selY(${y},this.checked)"><b>${y}</b><span>${n} files &middot; ${gb(b)}</span></label>`+
  ms.map(m=>{const x=Y[y][m],k=y+'-'+two(m);return `<label class="mo"><input type="checkbox" ${SEL.has(k)?'checked':''} onchange="selM('${k}',this.checked)"><b>${MN[m-1]}</b><small>${x.n-x.v} photos${x.v?' &middot; '+x.v+' videos':''} &middot; ${gb(x.b)}</small></label>`}).join('')+'</div>'}).join('');
 document.querySelectorAll('[data-ind="1"]').forEach(e=>e.indeterminate=true);foot()}
const chosen=()=>F.filter(x=>SEL.has(x.k)&&kindOk(x));
function foot(){const s=chosen(),b=s.reduce((a,x)=>a+x.f.size,0);
 $('sum').innerHTML=s.length?`Selected <b>${s.length}</b> files &middot; <b>${gb(b)}</b> &middot; about ${dur(b/EST)}`+(INFO.free!=null&&b>INFO.free?`<br><span style="color:var(--red)">Only ${gb(INFO.free)} free on the microSD</span>`:''):(MODE=='man'?'Tick the files to copy':'Choose the months to copy');
 $('go').disabled=!s.length}
function selM(k,v){v?SEL.add(k):SEL.delete(k);draw()}
function selY(y,v){F.filter(x=>x.y==y&&kindOk(x)).forEach(x=>v?SEL.add(x.k):SEL.delete(x.k));draw()}
function selAll(v){F.filter(kindOk).forEach(x=>v?SEL.add(x.k):SEL.delete(x.k));draw()}
// ---- transfer ----
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
function warn(t){$('msg').textContent=t||'';$('msg').classList.toggle('hide',!t)}
// POST with endless retry while the board is unreachable (it may be restarting)
async function req(u,body){for(let k=0;;k++){
 try{const r=await fetch(u,{method:'POST',headers:body?{'Content-Type':'application/octet-stream','X-Args':u.split('?')[1]||''}:{},body});warn('');return r}
 catch(e){warn('The board is not answering (restarting? out of range?): trying again...');await sleep(Math.min(8000,1500+k*1000))}}}
let T={};
async function sendFile(x){if(STOP)throw'stop';const name=x.f.name.replace(/[\\/:*?"<>|\x00-\x1f]/g,'_').replace(/^\.+/,'_');
 let r=await req(`/api/xf/begin?p=${enc(x.man?'Files/'+name:x.y+'/'+two(x.m)+'/'+name)}&size=${x.f.size}`);
 if(!r.ok)throw await r.text();let b=await r.json();
 if(b.st=='exists'){x.st='skip';T.skip++;T.done+=x.f.size;return}
 x.rel=b.p;let off=b.off,fc=off?await crcRange(x.f,0,off):0,tries=0;const size=x.f.size;T.done+=off;
 while(off<size){if(STOP)throw'stop';
  const n=Math.min(INFO.chunk,size-off),ab=new Uint8Array(await x.f.slice(off,off+n).arrayBuffer()),c=crc32(0,ab),fc2=crc32(fc,ab),last=off+n>=size;
  r=await req(`/api/xf/put?p=${enc(x.rel)}&off=${off}&n=${n}&size=${size}&crc=${hex(c)}`+(last?`&last=1&fcrc=${hex(fc2)}&id=${x.id}`:''),ab);
  if(r.ok){off+=n;fc=fc2;T.done+=n;T.sent+=n;tries=0;prog(x);continue}
  const t=await r.text();
  if(r.status==409){const o=JSON.parse(t).off;T.done+=o-off;off=o;fc=off?await crcRange(x.f,0,off):0;continue}
  if((r.status==422||r.status==410)&&++tries<6){if(r.status==410){T.done-=off;off=0;fc=0}continue}
  if(r.status==401||r.status==403){STOP=true;throw'Log in to copy files (the button at the top)'}
  if(r.status==507){STOP=true;throw t}
  x.st='fail';x.why=t;T.fail++;return}
 x.st='sent'}
function prog(x){const p=T.all?Math.min(100,T.done*100/T.all):100,el=(Date.now()-T.t0)/1000,sp=T.sent/Math.max(1,el);
 $('pct').textContent=Math.floor(p)+'%';$('bar').style.width=p+'%';
 if(x)$('now').textContent=`${T.i+1} / ${T.list.length} · ${x.f.name}`;
 $('st').innerHTML=`<div>Copied <b>${gb(T.done)}</b> of ${gb(T.all)}</div><div>Speed <b>${(sp/1048576).toFixed(2)} MB/s</b></div>`+
  `<div>Time left <b>${sp>1000?dur((T.all-T.done)/sp):'...'}</b></div><div>Already on the card <b>${T.skip}</b></div>`}
async function waitChecks(){for(;;){let s;try{s=await getj('/api/xf/status')}catch(e){await sleep(2000);continue}
 $('now').textContent=s.vq?`The board is checking the last ${s.vq} files...`:'';if(!s.vq)return s;await sleep(1000)}}
async function run(){const list=chosen();if(!list.length)return;
 const all=list.reduce((a,x)=>a+x.f.size,0);
 if(!await dlg('Copy '+list.length+' files ('+gb(all)+')?',`<p class="mut">To ${esc(INFO.root||'/Phone')}/${MODE=='man'?'Files':'year/month'} on the microSD, about ${dur(all/EST)}. While it runs the NAS is off. Keep this page open and the screen on.</p>`,'Start'))return;
 show(3);STOP=false;$('stopb').disabled=false;$('stopb').textContent='Stop';
 try{if(navigator.wakeLock)await navigator.wakeLock.request('screen')}catch(e){}
 T={list,all,done:0,sent:0,skip:0,fail:0,t0:Date.now(),i:0};
 await req(`/api/xf/plan?files=${list.length}&bytes=${all}`);
 let err='';
 try{for(T.i=0;T.i<list.length;T.i++){await sendFile(list[T.i]);prog(list[T.i])}
  // the board reads back what it saved: send again what didn't pass the check
  for(let round=0;round<2;round++){const s=await waitChecks();const bad=list.filter(x=>s.bad.includes(x.id));if(!bad.length)break;
   await req('/api/xf/retry');for(const x of bad){x.st='';T.done-=x.f.size;await sendFile(x)}}
  const s=await waitChecks();list.filter(x=>s.bad.includes(x.id)).forEach(x=>{x.st='fail';x.why='failed the check on the card';T.fail++})}
 catch(e){err=e=='stop'?'':String(e)}
 await req('/api/xf/end');finish(list,err)}
function finish(list,err){show(4);const ok=list.filter(x=>x.st=='sent'||x.st=='skip'),fl=list.filter(x=>x.st=='fail'),left=list.filter(x=>!x.st);
 const months=MODE=='man'?[]:[...new Set(ok.map(x=>MN[x.m-1]+' '+x.y))];
 let h;
 if(!fl.length&&!left.length){h=`<div class="done"><div class="ic">&#9989;</div><h2>Done!</h2>
  <p>The files have been transferred to the QuasiPC's SD card. Now you can keep them on your phone or delete them.</p>
  <p class="mut" style="font-size:.88em">${ok.length} files &middot; ${gb(ok.reduce((a,x)=>a+x.f.size,0))}${T.skip?' &middot; '+T.skip+' were already on the card':''}<br>
  ${esc(months.join(', '))}<br>Saved in <b>${esc(INFO.root||'/Phone')}/${MODE=='man'?'Files':'year/month'}</b>: each one was read back from the card and checked.</p></div>`}
 else{h=`<div class="done"><div class="ic">&#9888;&#65039;</div><h2>${left.length?'Stopped':'Almost done'}</h2>
  <p>${ok.length} files have been transferred to the QuasiPC's SD card and checked: you can keep them on your phone or delete them.</p>
  ${fl.length?`<p style="color:var(--red)">${fl.length} files were NOT copied: keep them on the phone.</p><div class="fl">${fl.slice(0,30).map(x=>esc(x.f.name)+' ('+esc(x.why||'')+')').join('<br>')}</div>`:''}
  ${left.length?`<p class="mut">${left.length} files still to copy: choose the same ${MODE=='man'?'files':'months'} again to go on${err?' &mdash; '+esc(err):''}.</p>`:''}</div>`}
 $('v4').innerHTML=h+`<div class="btns"><button class="btn pri" onclick="show(2);draw()">Copy other ${MODE=='man'?'files':'months'}</button><button class="btn" onclick="show(0)">Change mode</button></div>`}
async function info(){try{INFO=await getj('/api/xf/info');$('space').textContent=INFO.sd?gb(INFO.free)+' free on the microSD':'No microSD in the board!'}catch(e){$('space').textContent='Log in to copy files'}}
window.onLogin=info;shell('Phone to SD').then(info);
</script></body></html>)HTML";
#include "gz/transfer_html.h"   // the same pages, gzip-compressed (tools/gzpages.py)
