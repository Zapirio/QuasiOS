// The page of "Firmware Update" (fwupdate.h): choose the update, the board checks it,
// Install, the board restarts with the new version. Included by fwupdate.h.
#pragma once

static const char UPDATE_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Firmware Update</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
#xbtn{display:none!important}.top{display:flex;justify-content:space-between;align-items:center}.top a{color:var(--mut);text-decoration:none;font-size:.9em}
.wrap{max-width:640px}.card{background:var(--card);border-radius:14px;padding:14px 16px;margin:10px 0}
.kv{display:flex;justify-content:space-between;gap:10px;padding:4px 0}.kv span:first-child{color:var(--mut)}.kv b{text-align:right;word-break:break-word}
.bar{height:8px;background:var(--line);border-radius:4px;overflow:hidden;margin:10px 0 4px}.bar i{display:block;height:100%;width:0;background:var(--acc);transition:width .2s}
.msg{padding:10px 14px;border-radius:12px;margin:10px 0}.msg.ok{background:#16351f;color:#7ee2a0}.msg.bad{background:#3a1717;color:#ff9b9b}.msg.inf{background:var(--card)}
.big{font-size:1.1em;font-weight:600;margin:0 0 6px}
</style></head>
<body style="--acc:#38bdf8"><div class="wrap">
<div class="top"><a class="home" href="/"><b>&#8592;</b> Home</a></div>
<div id="m"></div>
<div class="card"><div class="big">This board</div><div id="cur"></div></div>
<div class="card hide" id="gh"></div>
<div class="card" id="pick"><div class="big">Install from a file</div>
 <p class="mut">Choose the update's <b>.zip</b> (quasios-update-&lt;board&gt;.zip: on the release page, or in the project's <code>release</code> folder), or the two files
 quasios.bin and quasios-bt.bin. The board checks them before anything changes: made for this board, whole.</p>
 <input type="file" id="f" accept=".zip,.bin,application/zip,application/octet-stream" multiple>
 <div id="prog" class="hide"><div class="bar"><i id="bi"></i></div><div class="mut" id="pt"></div></div>
</div>
<div class="card hide" id="ready"></div>
<div class="card hide" id="backc"></div>
<p class="mut" style="font-size:.85em">How it works: the update goes to the microSD, then the board restarts into its loader, which copies it
 (about a minute: don't unplug it). The version you have now stays on the card: you can go back to it here, and the board goes back by
 itself if the new one can't start 3 times in a row. Settings, accounts and files are not touched.</p>
</div>
<script src="/os/app.js?1"></script><script>
let ST={},BUSY=false;
const MON=['Jan','Feb','Mar','Apr','May','Jun','Jul','Aug','Sep','Oct','Nov','Dec'];
function bld(s){const m=String(s||'').match(/(\w{3})\s+(\d+)\s+(\d{4})\s+(\d+):(\d+)/);if(!m)return s||'?';return `${+m[2]} ${m[1]} ${m[3]}, ${m[4]}:${m[5]}`}
const bkey=s=>{const m=String(s||'').match(/(\w{3})\s+(\d+)\s+(\d{4})\s+(\d+):(\d+):(\d+)/);return m?Date.UTC(+m[3],MON.indexOf(m[1]),+m[2],+m[4],+m[5],+m[6]):0};
const MB=n=>(n/1048576).toFixed(2)+' MB';
const tagTxt=t=>{const m=String(t||'').match(/^b(\d{4})(\d\d)(\d\d)-(\d\d)(\d\d)/);return m?`${+m[3]} ${MON[m[2]-1]} ${m[1]}, ${m[4]}:${m[5]}`:(t||'?')};
let POLL=0;
function drawGh(){const s=ST,g=$('gh');if(!s.repo){g.classList.add('hide');return}g.classList.remove('hide');
 const r=s.rel||{},d=s.dl||{},rp=esc(s.repo),page=r.page||`https://github.com/${s.repo}/releases/latest`;let h='<div class="big">Updates from GitHub</div>';
 if(d.st==1||d.st==2){const p=d.tot?d.got/d.tot:0;h+=`<p>Downloading ${d.st==1?'QuasiOS':'its Bluetooth part'}: ${MB(d.got)} of ${MB(d.tot)}</p><div class="bar"><i style="width:${100*p}%"></i></div><p class="mut">The board downloads it by itself: you can close this page.</p>`;
  clearTimeout(POLL);POLL=setTimeout(load,1000)}
 else{if(d.st==-1&&d.err)h+=`<div class="msg bad">${esc(d.err)}</div>`;
  if(!s.online)h+=`<p>The board is on its own hotspot, without internet: connect it to your home Wi-Fi (Settings &gt; Wi-Fi) to look for updates. Or open <a href="${esc(page)}" target="_blank" rel="noopener">the release page</a> on a phone with internet, download the zip for <b>${esc(s.board)}</b>, and choose it below.</p>`;
  else if(r.err)h+=`<p class="mut">${esc(r.err)}</p>`;
  else if(r.done&&r.newer)h+=`<p>&#127881; <b>A new version is out</b>: built ${esc(tagTxt(r.tag))}.</p><div class="btns"><button class="btn pri" onclick="fetchUp()">&#11015;&#65039; Download it</button><a class="btn" href="${esc(page)}" target="_blank" rel="noopener">What's new</a></div>`;
  else if(r.done)h+=`<p>&#9989; This is the latest version.</p>`;
  if(s.online)h+=`<div class="btns"><button class="btn" onclick="checkUp()">&#128260; Check now</button></div>`}
 h+=`<div class="field" style="margin-top:10px">Look for new versions by itself<select id="am" onchange="setAuto(this.value)"><option value="0">No</option><option value="1">Once a day, and tell me here</option><option value="2">Once a day, and install them at night (3-5)</option></select></div>
  <p class="mut" style="font-size:.85em">From <a href="https://github.com/${rp}/releases" target="_blank" rel="noopener">github.com/${rp}</a>, only when the board is on a Wi-Fi with internet. A version that couldn't start is not installed again by itself.</p>`;
 g.innerHTML=h;$('am').value=s.auto}
async function checkUp(){const r=await fetch('/api/fw/check',{method:'POST'}).catch(()=>null);if(r&&r.ok){ST=await r.json();draw()}else toast('The board is not reachable',1)}
async function fetchUp(){const r=await fetch('/api/fw/fetch',{method:'POST'}).catch(()=>null);const t=r?await r.text():'The board is not reachable';if(!r||!r.ok)return toast(t,1);load()}
async function setAuto(m){await post('/api/fw/auto?m='+m)}
async function load(){try{ST=await getj('/api/fw/state')}catch(e){$('cur').innerHTML='<p class="mut">Only the master can update the board: log in (top right).</p>';$('pick').classList.add('hide');return}draw()}
function draw(){const s=ST;drawGh();
 $('cur').innerHTML=`<div class="kv"><span>Board</span><b>${esc(s.board)}</b></div><div class="kv"><span>Version</span><b>${esc(s.os)}</b></div><div class="kv"><span>Built</span><b>${esc(bld(s.build))}</b></div>`+
  (s.prev?`<div class="kv"><span>Previous version kept</span><b>${esc(bld(s.prev))}</b></div>`:'');
 const [k,v]=String(s.msg||'').split(/:(.*)/);
 $('m').innerHTML=k=='ok'&&v==s.build?`<div class="msg ok">&#9989; Updated: the board runs the new version (built ${esc(bld(v))}).</div>`:
  k=='rolled'?`<div class="msg bad">&#9888;&#65039; The update couldn't start: the board went back to this version by itself. The other one was removed.</div>`:
  k=='back'?`<div class="msg inf">&#8617;&#65039; Back to the previous version.</div>`:s.pending?`<div class="msg inf">Just updated: checking that it works (a few seconds)...</div>`:'';
 if(k&&!s.pending)$('m').insertAdjacentHTML('beforeend','<div style="text-align:right"><a href="#" class="mut" style="font-size:.85em" onclick="okMsg();return false">OK, hide this</a></div>');
 if(!s.loader){$('pick').innerHTML='<div class="big">Install an update</div><p>This board was set up before updates from the browser: it needs its <b>loader</b>, flashed once from a PC over USB (see the docs, "Updating QuasiOS"). After that, every update goes from here.</p>';return}
 if(!s.sd){$('pick').innerHTML='<div class="big">Install an update</div><p>Put a microSD in the board: the update goes through it.</p>';return}
 const r=$('ready');if(s.up){r.classList.remove('hide');const newer=bkey(s.up.build)>bkey(s.build),same=s.up.build==s.build;
  r.innerHTML=`<div class="big">Ready to install</div><div class="kv"><span>QuasiOS</span><b>built ${esc(bld(s.up.build))}</b></div>`+
   `<div class="kv"><span>Bluetooth part (QuasiOS-BT)</span><b>${s.bt?'built '+esc(bld(s.bt.build)):'not included'}</b></div>`+
   (same?'<p class="mut">This is the version the board already runs.</p>':newer?'':'<p class="mut" style="color:#fbbf24">&#9888;&#65039; Older than the version the board runs.</p>')+
   (s.bt?'':'<p class="mut">Without its Bluetooth part, Blue Radar and the Bluetooth apps won\'t open until quasios-bt.bin is installed (Apps &gt; Blue Radar).</p>')+
   `<div class="btns"><button class="btn" onclick="discard()">Remove</button><button class="btn pri" style="flex:2" onclick="install(0)">Install and restart</button></div>`}
 else r.classList.add('hide');
 const b=$('backc');if(s.prev){b.classList.remove('hide');b.innerHTML=`<div class="big">Go back</div><p class="mut">To the version built ${esc(bld(s.prev))}, the one before the last update.</p><div class="btns"><button class="btn" onclick="install(1)">&#8617; Go back to it</button></div>`}else b.classList.add('hide')}
// ---- the zip (stored or deflated), opened here
async function unzip(file){const b=new Uint8Array(await file.arrayBuffer()),dv=new DataView(b.buffer);let e=-1;
 for(let i=b.length-22;i>=Math.max(0,b.length-65557);i--)if(dv.getUint32(i,true)==0x06054b50){e=i;break}if(e<0)throw'this is not a zip file';
 const n=dv.getUint16(e+10,true);let o=dv.getUint32(e+16,true);const out={};
 for(let k=0;k<n;k++){if(dv.getUint32(o,true)!=0x02014b50)throw'damaged zip';const meth=dv.getUint16(o+10,true),cs=dv.getUint32(o+20,true),nl=dv.getUint16(o+28,true),xl=dv.getUint16(o+30,true),cl=dv.getUint16(o+32,true),lo=dv.getUint32(o+42,true);
  const name=new TextDecoder().decode(b.subarray(o+46,o+46+nl)).split('/').pop();o+=46+nl+xl+cl;
  if(!/\.bin$/i.test(name))continue;const d0=lo+30+dv.getUint16(lo+26,true)+dv.getUint16(lo+28,true),raw=b.subarray(d0,d0+cs);
  if(meth==0)out[name]=new Blob([raw]);else if(meth==8){if(!window.DecompressionStream)throw"this browser can't open this zip: choose the two .bin files";
   out[name]=await new Response(new Blob([raw]).stream().pipeThrough(new DecompressionStream('deflate-raw'))).blob()}else throw'unsupported zip'}
 return out}
$('f').onchange=async()=>{if(BUSY)return;const fs=[...$('f').files];$('f').value='';if(!fs.length)return;
 let files={};try{for(const f of fs){if(/\.zip$/i.test(f.name))Object.assign(files,await unzip(f));else files[f.name]=f}}catch(e){return toast(String(e),1)}
 const names=Object.keys(files),bt=names.find(n=>/bt/i.test(n)),os=names.find(n=>n!==bt);
 if(!os)return toast(bt?'Only the Bluetooth part: choose quasios.bin too (or the zip)':'No firmware in it',1);
 BUSY=true;$('prog').classList.remove('hide');
 try{const list=[['os',files[os]],...(bt?[['bt',files[bt]]]:[])],tot=list.reduce((s,x)=>s+x[1].size,0);let done=0;
  if(!bt)await post('/api/fw/discard',1);   // no stale Bluetooth part from an earlier try
  for(const [k,blob] of list){await send(k,blob,p=>{$('bi').style.width=(100*(done+p)/tot)+'%';$('pt').textContent=`Sending ${MB(done+p)} of ${MB(tot)}...`});done+=blob.size}
  $('pt').textContent='Checked by the board.';await load()}
 catch(e){toast(String(e),1);$('pt').textContent=String(e)}
 BUSY=false}
function send(k,blob,prog){return new Promise((ok,no)=>{const x=new XMLHttpRequest(),q=`k=${k}&size=${blob.size}`;
 x.open('POST','/api/fw/put?'+q);x.setRequestHeader('X-Args',q);x.setRequestHeader('Content-Type','application/octet-stream');
 x.upload.onprogress=e=>prog(e.loaded);x.onload=()=>x.status==200?(prog(blob.size),ok()):no(x.responseText||'Error '+x.status);x.onerror=()=>no('The board is not reachable');
 x.send(blob)})}
async function okMsg(){await post('/api/fw/discard?msg=1',1);ST.msg='';draw()}
async function discard(){await post('/api/fw/discard');load()}
async function install(back){const s=ST,txt=back?`Go back to the version built ${esc(bld(s.prev))}?`:`Install QuasiOS built ${esc(bld(s.up.build))}?`;
 if(!await dlg(back?'Go back':'Install the update',`<p>${txt}</p><p class="mut">The board restarts and copies it: about a minute. Don't unplug it. Other phones and apps lose the board for that time.</p>`,back?'Go back':'Install'))return;
 const r=await fetch('/api/fw/apply'+(back?'?back=1':''),{method:'POST'}).catch(()=>null);const t=r?await r.text():'The board is not reachable';
 if(!r||!r.ok)return toast(t,1);
 const old=s.build;$('ready').classList.add('hide');$('backc').classList.add('hide');$('pick').classList.add('hide');
 $('m').innerHTML='<div class="msg inf">&#9203; <b>Updating...</b> the board is restarting and copying the new version. This page waits for it.<div class="bar"><i id="wi"></i></div></div>';
 const t0=Date.now();await new Promise(r=>setTimeout(r,8000));
 for(;;){const p=Math.min(95,(Date.now()-t0)/1200);$('wi').style.width=p+'%';
  try{const n=await getj('/api/fw/state');if(n.build!=old||Date.now()-t0>240000){ST=n;$('pick').classList.remove('hide');draw();if(n.build==old)$('m').innerHTML='<div class="msg bad">The board came back with the same version: the update did not happen. Try again, or look at the board\'s screen.</div>';return}}catch(e){}
  await new Promise(r=>setTimeout(r,3000))}}
window.onLogin=load;shell('Firmware Update').then(load);
</script></body></html>)HTML";
#include "gz/update_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
