// The page of "Space" (space.h): what fills the card, and freeing it.
// Included by space.h.
#pragma once

static const char SPACE_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Space</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
#xbtn{display:none!important}.top a{color:var(--mut);text-decoration:none;font-size:.9em}
.card2{background:var(--card);border-radius:14px;padding:14px;margin:10px 0}
.meter{height:14px;border-radius:7px;background:var(--line);overflow:hidden;display:flex;margin:8px 0 4px}.meter i{display:block;height:100%}
.row{display:flex;align-items:center;gap:10px;padding:10px 2px;border-bottom:1px solid var(--line);cursor:pointer}.row:last-child{border:0}
.row .n{flex:1;min-width:0;word-break:break-word}.row .n small{display:block;color:var(--mut);font-size:.8em}
.row .z{white-space:nowrap;color:var(--mut);font-size:.9em;text-align:right}.row input{width:20px;height:20px;flex-shrink:0}
.bar{height:5px;border-radius:3px;background:var(--acc);margin-top:5px;min-width:2px}
.crumb{font-size:.9em;color:var(--mut);margin-bottom:6px;word-break:break-all}.crumb a{color:var(--acc);cursor:pointer}
.grp{border:1px solid var(--line);border-radius:10px;padding:4px 10px;margin:8px 0}
.kind{display:flex;justify-content:space-between;font-size:.92em;margin-top:8px}
.stick{position:sticky;bottom:0;background:var(--bg);padding:8px 0}
</style></head>
<body style="--acc:#ff9f1c"><div class="wrap">
<div class="top"><a class="home" href="/"><b>&#8592;</b> Home</a></div>
<div class="tabs" id="stT"><button data-s="0" class="on" onclick="setS(0)">microSD</button><button data-s="1" onclick="setS(1)">Internal memory</button></div>
<div class="card2"><div id="use"></div><div class="meter" id="meter"></div><div id="kinds"></div>
 <div id="tr" class="hide" style="margin-top:10px;font-size:.9em"></div></div>
<div class="btns"><button class="btn pri" id="go" onclick="scan()">Look at the space</button></div>
<p class="mut" id="msg" style="font-size:.85em"></p>
<div id="res" class="hide">
 <h3>&#128193; Folders</h3><div class="card2"><div class="crumb" id="crumb"></div><div id="tree"></div></div>
 <h3>&#128230; The biggest files</h3><div class="card2" id="big"></div>
 <h3>&#9203; Big and not touched for a year</h3><div class="card2" id="old"></div>
 <h3>&#128101; Duplicates</h3><div class="card2"><p class="mut" style="font-size:.85em;margin-top:0">The same file more than once. The phone reads them from the board to compare what is inside: it can take a while for big files.</p>
  <div class="btns"><button class="btn" id="dupB" onclick="dups()">Find duplicates</button></div><div id="dup"></div></div>
 <div class="stick"><label style="display:flex;gap:8px;align-items:center;font-size:.9em;margin-bottom:6px"><input type="checkbox" id="forever"> Delete for good (no Trash: the space is free at once)</label>
 <div class="btns"><button class="btn dan" id="delB" disabled onclick="delSel()">Delete the ticked</button></div></div>
</div>
</div>
<script src="/os/app.js?1"></script><script>
let S=0,ST={},F=[],T=null,CD='/',SEL=new Set(),poll=0,stopD=false;
const KB=n=>n<1024?n+' B':n<1048576?(n/1024).toFixed(0)+' KB':n<1073741824?(n/1048576).toFixed(1)+' MB':(n/1073741824).toFixed(2)+' GB';
const K={Photos:['#4ade80','jpg jpeg png heic heif webp gif bmp tif tiff dng raw cr2 cr3 nef arw orf rw2'],Videos:['#f87171','mp4 mov m4v avi mkv webm 3gp mts m2ts mpg mpeg wmv mjpeg'],
 Music:['#c084fc','mp3 m4a aac flac wav ogg opus wma aiff'],Documents:['#60a5fa','pdf doc docx xls xlsx ppt pptx odt ods odp txt md csv rtf epub pages numbers key'],
 Archives:['#fbbf24','zip rar 7z tar gz tgz bz2 xz iso dmg apk exe msi bin img'],Other:['#9ca3af','']};
const EXT={};for(const k in K)for(const e of K[k][1].split(' '))if(e)EXT[e]=k;
const kindOf=p=>{const d=p.lastIndexOf('.');return d>p.lastIndexOf('/')&&EXT[p.slice(d+1).toLowerCase()]||'Other'};
const E=p=>enc(p).replace(/'/g,'%27');   // inside onclick='...': no quote may survive
const day=t=>t?new Date(t*1000).toLocaleDateString():'';
function setS(s){S=s;document.querySelectorAll('#stT button').forEach(b=>b.classList.toggle('on',+b.dataset.s==S));F=[];T=null;$('res').classList.add('hide');SEL.clear();state(1)}
async function state(fetchList){try{ST=await getj('/api/space/state?s='+S)}catch(e){$('use').innerHTML='Log in (top right) to look at the space';return}
 $('use').innerHTML=ST.tot?`<b>${KB(ST.used)}</b> used of ${KB(ST.tot)} &middot; <b style="color:var(--acc)">${KB(ST.tot-ST.used)} free</b>`:'This memory is not there';
 if(!F.length)$('meter').innerHTML=ST.tot?`<i style="width:${100*ST.used/ST.tot}%;background:var(--acc)"></i>`:'';
 $('tr').classList.toggle('hide',!ST.trash);$('tr').innerHTML=`&#128465; The Trash holds <b>${KB(ST.trash)}</b>: deleted things free the space only when it is emptied. <button class="btn" style="width:auto;padding:4px 12px" onclick="emptyTrash()">Empty it</button>`;
 $('go').disabled=!!ST.run||!ST.tot;$('go').textContent=ST.run?'Looking...':F.length?'Look again':'Look at the space';
 $('msg').textContent=ST.busy?'Someone else is looking at the space now.':ST.run?`${ST.files} files, ${KB(ST.bytes)}... ${ST.cur}`:ST.ready&&ST.at?'Looked at '+new Date(ST.at*1000).toLocaleString():'';
 clearTimeout(poll);if(ST.run)poll=setTimeout(()=>state(1),1000);else if(ST.ready&&fetchList&&!F.length)list()}
async function scan(){if(await post('/api/space/scan?s='+S,1)!=null){F=[];T=null;$('res').classList.add('hide');state(1)}}
async function emptyTrash(){if(!await dlg('Empty the Trash?','<p class="mut">What is inside is deleted for good, for everyone.</p>','Empty'))return;await post('/api/trash/empty?s='+S);state()}
async function list(){$('msg').textContent='Reading the list...';let t;try{const r=await fetch('/api/space/list?s='+S,{cache:'no-store'});if(!r.ok)throw await r.text();t=await r.text()}catch(e){$('msg').textContent=String(e);return}
 F=[];for(const l of t.split('\n')){if(!l)continue;const a=l.split('\t');if(a.length<4)continue;F.push({s:+a[0],t:+a[1],w:a[2]=='1',p:a.slice(3).join('\t')})}
 state();build();CD='/';draw()}
// the folders' totals, from the files
function build(){T={'/':{s:0,n:0,d:new Set(),f:[]}};const node=p=>T[p]||(T[p]={s:0,n:0,d:new Set(),f:[]});
 for(const x of F){let p=x.p;const i=p.lastIndexOf('/'),dir=i>0?p.slice(0,i):'/';node(dir).f.push(x);
  let d=dir;for(;;){const n=node(d);n.s+=x.s;n.n++;if(d=='/')break;const j=d.lastIndexOf('/'),up=j>0?d.slice(0,j):'/';node(up).d.add(d);d=up}}}
function rowF(x,max,sub){return `<div class="row"><input type="checkbox" ${x.w?'':'disabled'} ${SEL.has(x.p)?'checked':''} onclick="tick(event,'${E(x.p)}')"><div class="n" onclick="openF('${E(x.p)}')">${esc(x.p.split('/').pop())}<small>${esc(sub||'')}</small>${max?`<div class="bar" style="width:${100*x.s/max}%"></div>`:''}</div><div class="z">${KB(x.s)}</div></div>`}
function draw(){$('res').classList.remove('hide');
 const tot=F.reduce((a,x)=>a+x.s,0),ks={};for(const x of F){const k=kindOf(x.p);(ks[k]=ks[k]||{s:0,n:0}).s+=x.s;ks[k].n++}
 const ord=Object.keys(K).filter(k=>ks[k]);
 if(ST.tot)$('meter').innerHTML=ord.map(k=>`<i style="width:${100*ks[k].s/ST.tot}%;background:${K[k][0]}"></i>`).join('');
 $('kinds').innerHTML=ord.sort((a,b)=>ks[b].s-ks[a].s).map(k=>`<div class="kind"><span><span style="color:${K[k][0]}">&#9632;</span> ${k} <span class="mut">(${ks[k].n})</span></span><b>${KB(ks[k].s)}</b></div>`).join('')+
  (ST.tot&&ST.used>tot+1048576?`<div class="kind mut"><span>&#9632; Not yours to see, the system, the Trash</span><span>${KB(ST.used-tot)}</span></div>`:'');
 drawTree();
 const big=[...F].sort((a,b)=>b.s-a.s).slice(0,40);$('big').innerHTML=big.map(x=>rowF(x,big[0].s,x.p)).join('')||'<p class="mut">No files</p>';
 const yr=Date.now()/1000-365*86400,old=F.filter(x=>x.t&&x.t<yr&&x.s>=5242880).sort((a,b)=>b.s-a.s).slice(0,30);
 $('old').innerHTML=old.map(x=>rowF(x,old[0].s,x.p+' · '+day(x.t))).join('')||'<p class="mut">Nothing big and old</p>';
 selCount()}
function drawTree(){const n=T[CD];if(!n){CD='/';return drawTree()}
 const parts=CD=='/'?[]:CD.slice(1).split('/');
 $('crumb').innerHTML=`<a onclick="cd('/')">${S?'Internal':'microSD'}</a>`+parts.map((p,i)=>` / <a onclick="cd('${E('/'+parts.slice(0,i+1).join('/'))}')">${esc(p)}</a>`).join('')+` &middot; ${KB(n.s)}, ${n.n} files`;
 const ds=[...n.d].map(d=>({d,s:T[d].s,n:T[d].n})),fs=n.f,max=Math.max(1,...ds.map(x=>x.s),...fs.map(x=>x.s));
 const rows=[...ds.map(x=>({dir:1,...x})),...fs.map(x=>({dir:0,x,s:x.s}))].sort((a,b)=>b.s-a.s).slice(0,120);
 $('tree').innerHTML=rows.map(r=>r.dir?`<div class="row" onclick="cd('${E(r.d)}')"><span>&#128193;</span><div class="n">${esc(r.d.split('/').pop())}<small>${r.n} files</small><div class="bar" style="width:${100*r.s/max}%"></div></div><div class="z">${KB(r.s)} &rsaquo;</div></div>`:rowF(r.x,max,day(r.x.t))).join('')||'<p class="mut">Empty</p>'}
function cd(p){CD=decodeURIComponent(p);drawTree()}
function openF(p){p=decodeURIComponent(p);window.open('/raw?s='+S+'&p='+enc(p),'_blank')}
function tick(e,p){e.stopPropagation();p=decodeURIComponent(p);e.target.checked?SEL.add(p):SEL.delete(p);selCount();
 document.querySelectorAll('input[type=checkbox]').forEach(c=>{const m=(c.getAttribute('onclick')||'').match(/'([^']*)'\)$/);if(m&&decodeURIComponent(m[1])==p)c.checked=e.target.checked})}
function selCount(){const b=F.filter(x=>SEL.has(x.p)).reduce((a,x)=>a+x.s,0);$('delB').disabled=!SEL.size;$('delB').textContent=SEL.size?`Delete the ticked (${SEL.size}, ${KB(b)})`:'Delete the ticked'}
async function delSel(){const l=F.filter(x=>SEL.has(x.p)),b=l.reduce((a,x)=>a+x.s,0),fv=$('forever').checked;
 if(!await dlg(`Delete ${l.length} files (${KB(b)})?`,`<p class="mut">${fv?'They are deleted for good: there is no way back.':'They go to the Trash: the space is free when the Trash is emptied.'}</p>`,'Delete'))return;
 let ok=0,bad=0;$('delB').disabled=true;
 for(const x of l){$('delB').textContent=`Deleting ${ok+bad+1} of ${l.length}...`;const r=await fetch(`/api/del?s=${S}&p=${enc(x.p)}${fv?'&forever=1':''}`,{method:'POST'}).catch(()=>null);
  if(r&&r.ok){ok++;SEL.delete(x.p);F=F.filter(y=>y!==x)}else bad++}
 toast(`${ok} deleted${bad?', '+bad+' not (no permission, or in use)':''}`,!!bad);build();draw();if(DG)drawDup();state()}
// ---- duplicates: same size, then the same beginning, then the same content (two checksums)
let DG=null;
const CT=(()=>{const t=new Uint32Array(256);for(let n=0;n<256;n++){let c=n;for(let k=0;k<8;k++)c=c&1?0xEDB88320^(c>>>1):c>>>1;t[n]=c>>>0}return t})();
function H(){let c=0xFFFFFFFF,f=0x811c9dc5;return{add(b){for(let i=0;i<b.length;i++){const v=b[i];c=CT[(c^v)&255]^(c>>>8);f=Math.imul(f^v,16777619)}},end(){return((c^0xFFFFFFFF)>>>0).toString(16)+':'+(f>>>0).toString(16)}}}
async function hashOf(p,n){const h=H(),r=await fetch('/raw?s='+S+'&p='+enc(p),{headers:n?{Range:'bytes=0-'+(n-1)}:{},cache:'no-store'});if(!r.ok&&r.status!=206)throw r.status;
 const rd=r.body.getReader();let got=0;for(;;){if(stopD){rd.cancel();throw'stop'}const {done,value}=await rd.read();if(done)break;h.add(value);got+=value.length;if(n&&got>=n){rd.cancel();break}}return h.end()}
function regroup(groups,key){const out=[];for(const g of groups){const m={};for(const x of g)(m[x[key]]=m[x[key]]||[]).push(x);for(const k in m)if(m[k].length>1)out.push(m[k])}return out}
async function dups(){if($('dupB').textContent=='Stop'){stopD=true;return}
 const bySize={};for(const x of F)if(x.s>=16384)(bySize[x.s]=bySize[x.s]||[]).push(x);
 let g=Object.values(bySize).filter(a=>a.length>1);
 if(!g.length){$('dup').innerHTML='<p class="mut">No duplicates</p>';return}
 const first=g.reduce((a,l)=>a+l.length*Math.min(65536,l[0].s),0);
 stopD=false;$('dupB').textContent='Stop';
 try{let n=0,all=g.reduce((a,l)=>a+l.length,0);
  for(const l of g)for(const x of l){$('dup').innerHTML=`<p class="mut">Comparing the beginnings: ${++n} of ${all}...</p>`;try{x.q=await hashOf(x.p,Math.min(65536,x.s))}catch(e){if(e=='stop')throw e;x.q='?'+x.p}}
  g=regroup(g,'q');const rest=g.reduce((a,l)=>a+l.reduce((b,x)=>b+(x.s>65536?x.s:0),0),0);n=0;all=g.reduce((a,l)=>a+l.length,0);let read=0;
  for(const l of g)for(const x of l){n++;if(x.s<=65536){x.h=x.q;continue}$('dup').innerHTML=`<p class="mut">Comparing the content: ${n} of ${all} (${KB(read)} of ${KB(rest)})...</p>`;
   try{x.h=await hashOf(x.p,0)}catch(e){if(e=='stop')throw e;x.h='?'+x.p}read+=x.s}
  DG=regroup(g,'h').map(l=>l.sort((a,b)=>(a.t||9e9)-(b.t||9e9)));
  for(const l of DG)l.slice(1).forEach(x=>{if(x.w)SEL.add(x.p)});   // keep the oldest of each group
  drawDup();draw()}
 catch(e){$('dup').innerHTML='<p class="mut">Stopped</p>'}
 $('dupB').textContent='Find duplicates'}
function drawDup(){DG=DG.map(l=>l.filter(x=>F.includes(x))).filter(l=>l.length>1);
 const waste=DG.reduce((a,l)=>a+l[0].s*(l.length-1),0);
 $('dup').innerHTML=DG.length?`<p style="font-size:.9em">${DG.length} groups, <b>${KB(waste)}</b> to gain. Ticked: all but the oldest of each.</p>`+
  DG.slice(0,100).map(l=>`<div class="grp">${l.map(x=>rowF(x,0,x.p+' · '+day(x.t))).join('')}</div>`).join(''):'<p class="mut">No duplicates</p>'}
window.onLogin=()=>setS(S);shell('Space').then(()=>state(1));
</script></body></html>)HTML";
#include "gz/space_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
