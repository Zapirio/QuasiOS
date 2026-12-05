// "USB Transfer": a page for Chrome / Edge on a computer that moves files
// between the computer and QuasiPC over the USB cable (Web Serial), with no
// Wi-Fi. The board hands it out as a file to save and open (NAS > Apps >
// USB Transfer): Web Serial works only on pages opened from a file or from an
// https:// address, never on http://quasipc.local. The protocol is in usbxfer.h.
// tools/gzpages.py also writes it to tools/usb-transfer/QuasiPC-USB-Transfer.html.
#pragma once

static const char USB_HTML[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#000800"><title>QuasiPC - USB Transfer</title><style>
:root{--acc:#00ff41;--fg:#d6ffe0;--bg:#000800;--card:#041204;--line:#0c3014;--mut:#5f9a6c;--red:#ff5a5a}
*{box-sizing:border-box}
html,body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.4 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
button,input{font:inherit;color:inherit}
.wrap{max-width:900px;margin:0 auto;padding:0 16px 40px}
header{display:flex;align-items:center;gap:10px;padding:14px 0;border-bottom:1px solid var(--line)}
.brand{flex:1;font:700 1.25em ui-monospace,Menlo,monospace}.brand b{color:var(--acc)}
.pill{font-size:.85em;padding:4px 10px;border-radius:20px;border:1px solid var(--line);color:var(--mut)}
.pill.on{border-color:var(--acc);color:var(--acc)}
.btn{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:9px 14px;cursor:pointer}
.btn:hover{border-color:var(--acc)}.btn.pri{background:var(--acc);color:#000;font-weight:700;border-color:var(--acc)}
.btn.dan{color:var(--red)}.btn:disabled{opacity:.4;cursor:default}
.hide{display:none!important}.mut{color:var(--mut)}
.intro{margin:40px auto;max-width:560px;text-align:center}.intro .btn{font-size:1.15em;padding:14px 26px;margin-top:10px}
.warn{border:1px solid #806000;background:#1a1400;color:#ffd060;border-radius:12px;padding:12px 14px;margin:18px 0}
.stores{display:flex;gap:10px;margin:16px 0 6px}
.store{flex:1;background:var(--card);border:1px solid var(--line);border-radius:12px;padding:10px 12px;cursor:pointer;text-align:left}
.store.on{border-color:var(--acc)}.store small{display:block;color:var(--mut);font-size:.82em;margin-top:2px}
.meter{height:5px;background:var(--line);border-radius:3px;margin-top:6px;overflow:hidden}.meter i{display:block;height:100%;background:var(--acc)}
.bar{display:flex;flex-wrap:wrap;align-items:center;gap:8px;margin:12px 0}
.crumb{flex:1;min-width:200px;font-family:ui-monospace,monospace;word-break:break-all}.crumb a{color:var(--acc);cursor:pointer}
.list{border:1px solid var(--line);border-radius:12px;overflow:hidden}
.row{display:flex;align-items:center;gap:10px;padding:9px 12px;border-top:1px solid var(--line)}.row:first-child{border-top:0}
.row:hover{background:var(--card)}.row .nm{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;cursor:pointer}
.row .sz{color:var(--mut);font-size:.85em;white-space:nowrap}.row.dot .nm{opacity:.55}
.row .ib{background:none;border:0;cursor:pointer;font-size:1.05em;padding:4px 6px;opacity:.75}.row .ib:hover{opacity:1}
.empty{padding:26px;text-align:center;color:var(--mut)}
.drop{outline:2px dashed var(--acc);outline-offset:4px}
#prog{position:sticky;bottom:12px;margin-top:14px;background:var(--card);border:1px solid var(--acc);border-radius:12px;padding:12px 14px}
#prog progress{width:100%;height:10px;accent-color:var(--acc)}
#prog .line{display:flex;gap:10px;align-items:center;margin-bottom:6px}#prog .line b{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
#toast{position:fixed;left:50%;bottom:20px;transform:translateX(-50%);background:var(--card);border:1px solid var(--acc);border-radius:10px;padding:10px 16px;max-width:90vw}
#toast.err{border-color:var(--red);color:var(--red)}
</style></head><body><div class="wrap">
<header><div class="brand">Quasi<b>PC</b> &middot; USB Transfer</div><span class="pill" id="st">not connected</span>
<button class="btn hide" id="bye" onclick="disconnect()">Disconnect</button></header>

<div class="intro" id="intro">
<h2>Files over the USB cable</h2>
<p class="mut">Connect QuasiPC to this computer with a USB cable, then press Connect and choose its port
(<i>USB JTAG/serial debug unit</i> or <i>Espressif</i>). No Wi-Fi needed.</p>
<div class="warn hide" id="nows">This browser can't talk to USB serial ports. Open this page in <b>Chrome</b> or <b>Edge</b> on a computer
(Windows, macOS, Linux). Firefox, Safari and iPhones can't do it.</div>
<button class="btn pri" id="go" onclick="connect()">Connect</button>
<p class="mut" style="font-size:.85em;margin-top:22px">Close any serial monitor that is using the port first (PlatformIO, Arduino IDE).
Speed: about 250 KB/s to the board, 430 KB/s from the board.</p>
</div>

<div id="ui" class="hide">
<div class="stores" id="stores"></div>
<div class="bar"><button class="btn" onclick="up()" title="Up one folder">&#8593; Up</button><div class="crumb" id="crumb"></div>
<label class="btn"><input type="checkbox" id="hid" onchange="render()"> hidden</label>
<button class="btn" onclick="newFolder()">+ Folder</button>
<label class="btn pri">&#11014; Upload<input type="file" multiple class="hide" onchange="uploadFiles(this.files);this.value=''"></label></div>
<div class="list" id="list"></div>
<p class="mut" style="font-size:.85em">Drag files from the computer onto this page to upload them into the folder shown.</p>
</div>
<div id="prog" class="hide"><div class="line"><b id="pname"></b><span id="pinfo" class="mut"></span><button class="btn dan" onclick="cancel=true">Cancel</button></div><progress id="pbar" max="100" value="0"></progress></div>
</div>
<div id="toast" class="hide"></div>
<script src="/os/tap.js"></script>
<script>
const $=id=>document.getElementById(id);
const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'})[c]);
const fmt=b=>b<1024?b+' B':b<1048576?(b/1024).toFixed(1)+' KB':b<1073741824?(b/1048576).toFixed(1)+' MB':(b/1073741824).toFixed(2)+' GB';
let tT;function toast(t,err){const e=$('toast');e.textContent=t;e.className=err?'err':'';clearTimeout(tT);tT=setTimeout(()=>e.classList.add('hide'),err?6000:2500)}
if(!('serial' in navigator)){$('nows').classList.remove('hide');$('go').disabled=true}

// ---------- frames: A5 5A | type | id | len u32 | payload | crc32 ----------
const CRC=new Uint32Array(256);for(let n=0;n<256;n++){let c=n;for(let k=0;k<8;k++)c=c&1?0xEDB88320^(c>>>1):c>>>1;CRC[n]=c>>>0}
function crc32(u,c=0){c=~c>>>0;for(let i=0;i<u.length;i++)c=CRC[(c^u[i])&255]^(c>>>8);return ~c>>>0}
const enc=new TextEncoder(),dec=new TextDecoder();
function frame(type,id,payload=new Uint8Array(0)){
 const f=new Uint8Array(12+payload.length),v=new DataView(f.buffer);
 f[0]=0xA5;f[1]=0x5A;f[2]=type.charCodeAt(0);f[3]=id;v.setUint32(4,payload.length,true);f.set(payload,8);
 v.setUint32(8+payload.length,crc32(f.subarray(2,8+payload.length)),true);return f}
function cat(...a){let n=0;a.forEach(x=>n+=x.length);const o=new Uint8Array(n);let k=0;a.forEach(x=>{o.set(x,k);k+=x.length});return o}
const u32=n=>{const b=new Uint8Array(4);new DataView(b.buffer).setUint32(0,n,true);return b};
const z=new Uint8Array([0]);

let port,reader,writer,rx=new Uint8Array(0),listener=null,nextId=1,cancel=false,busy=false;
async function readLoop(){
 try{while(true){const {value,done}=await reader.read();if(done)break;rx=rx.length?cat(rx,value):value;parse()}}
 catch(e){}
 lost()}
function parse(){
 for(;;){
  let k=-1;for(let i=0;i+1<rx.length;i++)if(rx[i]==0xA5&&rx[i+1]==0x5A){k=i;break}
  if(k<0){rx=rx.length?rx.subarray(rx.length-1):rx;return}
  if(k)rx=rx.subarray(k);
  if(rx.length<8)return;
  const v=new DataView(rx.buffer,rx.byteOffset,rx.length),n=v.getUint32(4,true);
  if(n>4194304){rx=rx.subarray(2);continue}
  if(rx.length<12+n)return;
  const crc=v.getUint32(8+n,true);
  if(crc32(rx.subarray(2,8+n))!=crc){rx=rx.subarray(2);continue}
  const t=String.fromCharCode(rx[2]),id=rx[3],p=rx.slice(8,8+n);rx=rx.subarray(12+n);
  if(listener)listener(t,id,p)}}
async function send(f){await writer.write(f)}
// one request, one answer (or a stream handled by onFrame)
function request(type,payload,onFrame,tmo=15000){
 const id=nextId=(nextId%250)+1;
 return new Promise((res,rej)=>{
  let tm;const arm=()=>{clearTimeout(tm);tm=setTimeout(()=>{listener=null;rej(new Error('the board does not answer'))},tmo)};
  listener=(t,i,p)=>{if(i!=id&&!(t=='H'&&type=='H'))return;arm();
   if(t=='!'){clearTimeout(tm);listener=null;rej(new Error(JSON.parse(dec.decode(p)).err));return}
   if(onFrame){let r;try{r=onFrame(t,p)}catch(e){clearTimeout(tm);listener=null;if(type=='G')send(frame('C',id)).catch(()=>{});rej(e);return}
    if(r!==undefined){clearTimeout(tm);listener=null;res(r)}return}
   clearTimeout(tm);listener=null;res(p.length?JSON.parse(dec.decode(p)):{})};
  arm();send(frame(type,id,payload)).catch(rej)})}

async function connect(){
 try{port=await navigator.serial.requestPort({filters:[{usbVendorId:0x303a}]})}catch(e){return}
 try{await port.open({baudRate:115200,bufferSize:65536})}catch(e){return toast('Can\'t open the port: is a serial monitor using it? ('+e.message+')',1)}
 writer=port.writable.getWriter();reader=port.readable.getReader();readLoop();
 $('st').textContent='connecting...';
 const hello=new Promise((res,rej)=>{const tm=setTimeout(()=>{listener=null;rej(new Error('QuasiPC does not answer. Is it running QuasiOS (not Blue Radar)?'))},6000);
  listener=(t,i,p)=>{if(t=='H'){clearTimeout(tm);listener=null;res(JSON.parse(dec.decode(p)))}}});
 await send(enc.encode('\nQUSB1\n'));
 try{INFO=await hello}catch(e){toast(e.message,1);return disconnect()}
 $('st').textContent='connected: '+INFO.name;$('st').classList.add('on');$('bye').classList.remove('hide');
 $('intro').classList.add('hide');$('ui').classList.remove('hide');
 keep=setInterval(()=>{if(!busy&&!listener)request('H',new Uint8Array(0)).catch(()=>{})},15000);
 await cd(INFO.sd?'/sd':INFO.int?'/int':'/')}
let INFO={},keep,DIR='/',FILES=[],ROOT={};
function lost(){clearInterval(keep);$('st').textContent='not connected';$('st').classList.remove('on');$('bye').classList.add('hide');
 $('ui').classList.add('hide');$('intro').classList.remove('hide');listener=null}
async function disconnect(){
 try{await request('Q',new Uint8Array(0),null,2000)}catch(e){}
 try{reader.cancel()}catch(e){}try{writer.releaseLock()}catch(e){}try{await port.close()}catch(e){}lost()}

// ---------- browsing ----------
async function stores(){const r=await request('L',enc.encode('/'));ROOT=r;
 $('stores').innerHTML=[['sd','microSD'],['int','Internal memory']].map(([k,n])=>{const u=r[k]||[0,0],ok=r.files.find(f=>f.n==k&&f.ok);
  return `<button class="store ${DIR.split('/')[1]==k?'on':''}" ${ok?'':'disabled'} onclick="cd('/${k}')"><b>${n}</b><small>${ok?fmt(u[0]-u[1])+' free of '+fmt(u[0]):'not available'}</small>
  <div class="meter"><i style="width:${u[0]?Math.max(1,Math.round(u[1]*100/u[0])):0}%"></i></div></button>`}).join('')}
async function cd(d){try{const r=await request('L',enc.encode(d));DIR=r.d;FILES=r.files.sort((a,b)=>(b.dir-a.dir)||a.n.localeCompare(b.n,undefined,{numeric:true}));
 render();stores()}catch(e){toast(e.message,1)}}
const join=n=>(DIR=='/'?'':DIR)+'/'+n;
function up(){if(DIR.split('/').length>2)cd(DIR.replace(/\/[^/]+$/,''))}
function render(){
 const parts=DIR.split('/').filter(x=>x);let acc='',c='';
 parts.forEach((p,i)=>{acc+='/'+p;c+=`${i?' / ':''}<a onclick="cd('${esc(acc)}')">${esc(i==0?(p=='sd'?'microSD':p=='int'?'Internal':p):p)}</a>`});
 $('crumb').innerHTML=c||'/';
 const hid=$('hid').checked,L=FILES.map((f,i)=>[f,i]).filter(([f])=>hid||!f.n.startsWith('.'));
 $('list').innerHTML=L.map(([f,i])=>`<div class="row ${f.n.startsWith('.')?'dot':''}"><span>${f.dir?'&#128193;':'&#128196;'}</span>
  <span class="nm" onclick="${f.dir?`cd(join(FILES[${i}].n))`:`download(${i})`}">${esc(f.n)}</span><span class="sz">${f.dir?'':fmt(f.s)}</span>
  ${f.dir?'':`<button class="ib" title="Download" onclick="download(${i})">&#11015;</button>`}<button class="ib" title="Rename" onclick="ren(${i})">&#9998;</button>
  <button class="ib" title="Delete" onclick="del(${i})">&#128465;</button></div>`).join('')||'<div class="empty">This folder is empty. Drop files here or press Upload.</div>'}
async function newFolder(){const n=prompt('New folder name');if(!n)return;try{await request('M',enc.encode(join(n)));cd(DIR)}catch(e){toast(e.message,1)}}
async function ren(i){const f=FILES[i],n=prompt('New name',f.n);if(!n||n==f.n)return;
 try{await request('R',cat(enc.encode(join(f.n)),z,enc.encode(join(n))));cd(DIR)}catch(e){toast(e.message,1)}}
async function del(i){const f=FILES[i];if(!confirm(`Delete ${f.n}${f.dir?' and everything inside it':''}?`))return;
 try{await request('X',enc.encode(join(f.n)),null,120000);toast('Deleted');cd(DIR)}catch(e){toast(e.message,1)}}

// ---------- progress ----------
let pT0=0;function progress(name,done,total){$('prog').classList.remove('hide');$('pname').textContent=name;
 const s=(performance.now()-pT0)/1000,sp=done/Math.max(.001,s);$('pbar').value=total?done*100/total:0;
 $('pinfo').textContent=`${fmt(done)} of ${fmt(total)} · ${fmt(sp)}/s${done<total&&sp>0?' · '+Math.ceil((total-done)/sp)+' s left':''}`}
function progressEnd(){$('prog').classList.add('hide')}

// ---------- download: streamed to disk when the browser allows it ----------
async function download(i){if(busy)return;const f=FILES[i];busy=true;cancel=false;let out=null,parts=[],wq=Promise.resolve();
 try{
  if(window.showSaveFilePicker){try{const h=await showSaveFilePicker({suggestedName:f.n});out=await h.createWritable()}catch(e){busy=false;return}}
  pT0=performance.now();let got=0,want=0;progress(f.n,0,f.s);
  await request('G',cat(enc.encode(join(f.n)),z,u32(0)),(t,p)=>{
   if(t=='D'){const off=new DataView(p.buffer,p.byteOffset,4).getUint32(0,true),d=p.subarray(4);
    if(off!=got)throw new Error('pieces out of order');got+=d.length;if(out){const c=d.slice();wq=wq.then(()=>out.write(c))}else parts.push(d);progress(f.n,got,f.s);
    if(cancel)throw new Error('cancelled');return}
   if(t=='E')return JSON.parse(dec.decode(p))},20000);
  if(out){await wq;await out.close()}
  else{const a=document.createElement('a');a.href=URL.createObjectURL(new Blob(parts));a.download=f.n;a.click();setTimeout(()=>URL.revokeObjectURL(a.href),60000)}
  toast('Downloaded '+f.n)}
 catch(e){toast(e.message,1);if(out)try{await out.abort()}catch(x){}}
 busy=false;progressEnd()}

// ---------- upload: at most 36 KB not yet confirmed (the board can't hold back the PC) ----------
const WIN=36864,CH=8192;
async function uploadFiles(list){if(busy||DIR=='/')return toast(DIR=='/'?'Open the microSD or the internal memory first':'Wait for the transfer in progress',1);
 busy=true;cancel=false;let ok=0;const files=[...list];
 for(const f of files){
  try{await uploadOne(f);ok++}catch(e){toast(f.name+': '+e.message,1);if(cancel)break}}
 busy=false;progressEnd();if(ok)toast(`${ok} of ${files.length} uploaded`);cd(DIR)}
async function uploadOne(f){
 const path=join(f.name);pT0=performance.now();progress(f.name,0,f.size);
 await request('P',cat(enc.encode(path),z,u32(f.size)));
 let sent=0,acked=0,crc=0,err=null;
 const done=new Promise((res,rej)=>{
  const id=nextId=(nextId%250)+1;let tm;const arm=()=>{clearTimeout(tm);tm=setTimeout(()=>rej(new Error('the board does not answer')),15000)};
  listener=(t,i,p)=>{if(i!=id)return;arm();
   if(t=='!'){clearTimeout(tm);rej(new Error(JSON.parse(dec.decode(p)).err));return}
   const r=JSON.parse(dec.decode(p));if(r.off<acked){clearTimeout(tm);rej(new Error('out of step: try again'));return}
   acked=r.off;progress(f.name,acked,f.size);pump()};
  let pumping=false;
  async function pump(){if(pumping)return;pumping=true;
   try{while(sent<f.size&&sent-acked<WIN){if(cancel)throw new Error('cancelled');
     const d=new Uint8Array(await f.slice(sent,sent+CH).arrayBuffer());crc=crc32(d,crc);
     await send(frame('W',id,cat(u32(sent),d)));sent+=d.length}}
   catch(e){clearTimeout(tm);rej(e);return}finally{pumping=false}
   if(acked>=f.size){clearTimeout(tm);res()}}
  arm();if(f.size==0){clearTimeout(tm);res()}else pump()});
 try{await done}catch(e){listener=null;throw e}
 listener=null;
 await request('F',u32(crc>>>0),null,30000)}
// drag and drop
document.addEventListener('dragover',e=>{if(!$('ui').classList.contains('hide')){e.preventDefault();document.body.classList.add('drop')}});
document.addEventListener('dragleave',e=>{if(!e.relatedTarget)document.body.classList.remove('drop')});
document.addEventListener('drop',e=>{e.preventDefault();document.body.classList.remove('drop');if(e.dataTransfer.files.length)uploadFiles(e.dataTransfer.files)});
</script></body></html>)HTML";
#include "gz/usb_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
