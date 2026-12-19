// The page of "Gallery" (gallery.h): photos and videos by month, thumbnails made on
// the phone, the viewer, albums. Included by gallery.h.
#pragma once

static const char GALLERY_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Gallery</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
#xbtn{display:none!important}.top{display:flex;justify-content:space-between;align-items:center}.top a{color:var(--mut);text-decoration:none;font-size:.9em}
.wrap{max-width:1100px}.bar2{display:flex;gap:8px;align-items:center;margin:6px 0}.bar2 select{flex:1}
.mon{font-weight:600;margin:16px 2px 6px;color:var(--fg)}.mon small{color:var(--mut);font-weight:400}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(104px,1fr));gap:3px}
.c{position:relative;aspect-ratio:1;background:var(--card);overflow:hidden;cursor:pointer;border-radius:4px}
.c img{width:100%;height:100%;object-fit:cover;display:block}.c .ic{position:absolute;inset:0;display:flex;align-items:center;justify-content:center;font-size:1.8em;color:var(--mut)}
.c .v{position:absolute;right:4px;bottom:3px;font-size:.8em;color:#fff;text-shadow:0 0 3px #000}
.c.sel{outline:3px solid var(--acc);outline-offset:-3px}.c.sel:after{content:'\2713';position:absolute;top:4px;left:6px;color:#000;background:var(--acc);border-radius:50%;width:22px;height:22px;text-align:center;line-height:22px;font-size:.8em}
.albs{display:grid;grid-template-columns:repeat(auto-fill,minmax(150px,1fr));gap:10px}.alb{cursor:pointer}.alb .c{border-radius:10px}.alb b{display:block;margin-top:4px;word-break:break-word}.alb small{color:var(--mut)}
#vw{position:fixed;inset:0;background:#000;z-index:40;display:flex;flex-direction:column}#vw.hide{display:none}
#vm{flex:1;display:flex;align-items:center;justify-content:center;overflow:hidden;touch-action:pan-y}#vm img,#vm video{max-width:100%;max-height:100%;object-fit:contain}
#vt{color:#ddd;padding:8px 12px;font-size:.85em;display:flex;justify-content:space-between;gap:8px}#vt span{word-break:break-all}
#vb{display:flex;gap:4px;padding:6px;flex-wrap:wrap}#vb button{flex:1;min-width:60px;height:42px;border:0;border-radius:10px;background:#222;color:#eee;font-size:.85em;cursor:pointer}
.nav{position:absolute;top:45%;background:rgba(0,0,0,.4);color:#fff;border:0;font-size:2em;width:46px;height:64px;cursor:pointer}
.selb{position:sticky;bottom:0;background:var(--bg);padding:8px 0;display:flex;gap:6px}.selb button{flex:1}
.empty{padding:30px;text-align:center;color:var(--mut)}
</style></head>
<body style="--acc:#f472b6"><div class="wrap">
<div class="top"><a class="home" href="/"><b>&#8592;</b> Home</a><span class="mut" id="st" style="font-size:.8em"></span></div>
<div class="tabs"><button id="tP" class="on" onclick="tab(0)">Photos</button><button id="tA" onclick="tab(1)">Albums</button></div>
<div id="pv">
 <div class="bar2"><select id="fd" onchange="FD=this.value;render()"></select><button class="btn selT" style="width:auto;padding:8px 14px" onclick="selMode(!SM)">Select</button></div>
 <div id="grid"></div>
</div>
<div id="av" class="hide"></div>
<div id="selb" class="selb hide"><button class="btn" onclick="selMode(0)">Cancel</button><button class="btn pri" id="sAdd" onclick="addSel()">Add to album</button><button class="btn" id="sRm" onclick="rmFromAlbum()">Remove from album</button><button class="btn dan" id="sDel" onclick="delSel()">Delete</button></div>
</div>
<div id="vw" class="hide"><div id="vt"><span id="vn"></span><span id="vd"></span></div><div id="vm"></div>
 <button class="nav" style="left:0" onclick="step(-1)">&#8249;</button><button class="nav" style="right:0" onclick="step(1)">&#8250;</button>
 <div id="vb"><button onclick="closeV()">&#10005; Close</button><button onclick="dlV()">&#11015; Save</button><button id="vS" onclick="showV()">&#128421; Board</button><button onclick="addOne()">&#10133; Album</button><button id="vD" onclick="delV()" style="color:#f66">&#128465;</button></div></div>
<script src="/os/app.js?1"></script><script>
let L=[],LIST=[],FD='',SM=false,SEL=new Set(),ALB=[],CA=null,TAB=0,VI=-1,STATE={},GQ=[],gBusy=false,TRIED=new Set(),SHOWN=0,OBS=null;
const VID=/\.(mp4|mov|m4v|webm|3gp|mkv|avi)$/i,MON=['January','February','March','April','May','June','July','August','September','October','November','December'];
const KB=n=>n<1048576?(n/1024).toFixed(0)+' KB':(n/1048576).toFixed(1)+' MB';
const when=x=>x.d||x.m,tURL=x=>`/api/gal/thumb?p=${enc(x.p)}&k=${x.s}-${x.m}`,raw=x=>'/raw?s=0&p='+enc(x.p);
// ---- the list (kept on the board), refreshed behind
async function boot(){try{STATE=await getj('/api/gal/state')}catch(e){$('grid').innerHTML='<div class="empty">Log in (top right) to see the photos</div>';return}
 if(STATE.has)await loadList();else $('grid').innerHTML='<div class="empty">Looking for photos and videos on the microSD...</div>';
 loadAlbums();await post('/api/gal/scan',1);watch()}
async function watch(){try{STATE=await getj('/api/gal/state')}catch(e){return}
 $('st').textContent=STATE.run?`looking... ${STATE.files} found`:STATE.busy?'busy with someone else':'';
 if(STATE.run||STATE.busy)return setTimeout(watch,1500);await loadList()}
async function loadList(){let t;try{const r=await fetch('/api/gal/list',{cache:'no-store'});if(!r.ok)return;t=await r.text()}catch(e){return}
 const n=[];for(const l of t.split('\n')){const a=l.split('\t');if(a.length<5)continue;n.push({s:+a[0],m:+a[1],d:+a[2],w:a[3]=='1',p:a.slice(4).join('\t')})}
 n.sort((a,b)=>when(b)-when(a)||(a.p<b.p?-1:1));L=n;
 const tops=[...new Set(L.map(x=>x.p.split('/')[1]).filter((x,i,a)=>x&&L.some(y=>y.p.split('/').length>2&&y.p.split('/')[1]==x)))].sort();
 $('fd').innerHTML='<option value="">All the folders ('+L.length+')</option>'+tops.map(t=>`<option${t==FD?' selected':''} value="${esc(t)}">${esc(t)}</option>`).join('');
 render();if(TAB)drawAlbums()}
// ---- the grid, by month, a few hundred at a time
function listNow(){if(CA)return L.filter(x=>CA.items.includes(x.p));return FD?L.filter(x=>x.p.split('/')[1]==FD&&x.p.split('/').length>2):L}
function render(){LIST=listNow();SHOWN=0;CNT={};for(const x of LIST){const k=mk(x);CNT[k]=(CNT[k]||0)+1}const g=box();if(!g)return;g.innerHTML='';
 if(!LIST.length){g.innerHTML=`<div class="empty">${CA?'This album is empty: add photos from Photos (Select, or the viewer)':STATE.run?'Looking...':'No photos or videos'}</div>`;return}more()}
const box=()=>CA?$('agrid'):$('grid');
let CNT={};
function more(){const g=box();const m=g.querySelector('.more');if(m)m.remove();const end=Math.min(LIST.length,SHOWN+300);
 let grid=g.lastElementChild&&g.lastElementChild.classList.contains('grid')?g.lastElementChild:null,lastK=SHOWN?mk(LIST[SHOWN-1]):null;
 for(let i=SHOWN;i<end;i++){const x=LIST[i],k=mk(x),v=VID.test(x.p);
  if(k!==lastK||!grid){const dt=new Date(when(x)*1000);g.insertAdjacentHTML('beforeend',`<div class="mon">${MON[dt.getMonth()]} ${dt.getFullYear()} <small>${CNT[k]}</small></div><div class="grid"></div>`);grid=g.lastElementChild;lastK=k}
  grid.insertAdjacentHTML('beforeend',`<div class="c${SEL.has(x.p)?' sel':''}" data-i="${i}" onclick="tap(${i})"><span class="ic">${v?'&#127916;':'&#128247;'}</span><img data-i="${i}" alt="">${v?'<span class="v">&#9654;</span>':''}</div>`)}
 SHOWN=end;if(SHOWN<LIST.length){g.insertAdjacentHTML('beforeend','<div class="more empty">...</div>');OBS.observe(g.querySelector('.more'))}
 g.querySelectorAll('img[data-i]:not([data-o])').forEach(im=>{im.dataset.o=1;OBS.observe(im)})}
const mk=x=>{const d=new Date(when(x)*1000);return d.getFullYear()*12+d.getMonth()};
OBS=new IntersectionObserver(es=>{for(const e of es){if(!e.isIntersecting)continue;const t=e.target;OBS.unobserve(t);
 if(t.classList.contains('more')){more();continue}const x=LIST[+t.dataset.i];if(!x)continue;thumb(t,x)}},{rootMargin:'400px'});
function thumb(im,x){im.onload=()=>{im.previousElementSibling.style.display='none'};im.onerror=()=>{if(!TRIED.has(x.p)){TRIED.add(x.p);GQ.push([im,x]);gen()}};im.src=tURL(x)}
// ---- thumbnails, made here, one at a time (the board answers one request at a time)
async function gen(){if(gBusy)return;gBusy=true;
 while(GQ.length){const [im,x]=GQ.pop();if(!im.isConnected)continue;
  try{const r=await makeThumb(x);if(r){const q=`p=${enc(x.p)}&d=${r.d||0}&size=${r.b.size}`;
   const p=await fetch('/api/gal/thumb?'+q,{method:'POST',headers:{'Content-Type':'application/octet-stream','X-Args':q},body:r.b});
   if(p.ok){if(r.d)x.d=r.d;im.src=tURL(x)+'&n=1'}}}catch(e){}}
 gBusy=false}
async function makeThumb(x){
 if(VID.test(x.p))return vidThumb(x);
 let ex=null;if(/\.jpe?g$/i.test(x.p)){try{const r=await fetch(raw(x),{headers:{Range:'bytes=0-65535'}});ex=exif(new Uint8Array(await r.arrayBuffer()))}catch(e){}}
 let bm=null,o=ex?ex.o:1;
 if(ex&&ex.t){try{bm=await createImageBitmap(new Blob([ex.t],{type:'image/jpeg'}))}catch(e){bm=null}}   // the one inside the photo: no rotation in it
 if(!bm||bm.width<120){o=1;const b=await(await fetch(raw(x))).blob();
  try{bm=await createImageBitmap(b,{imageOrientation:'from-image',resizeWidth:360,resizeQuality:'medium'})}catch(e){bm=await createImageBitmap(b)}}
 return {b:await toJpeg(bm,o),d:ex?ex.d:0}}
function toJpeg(bm,o){const sw=o>=5,w0=bm.width,h0=bm.height,k=Math.min(1,360/Math.max(w0,h0)),w=Math.round(w0*k),h=Math.round(h0*k);
 const c=document.createElement('canvas');c.width=sw?h:w;c.height=sw?w:h;const g=c.getContext('2d');
 const T={2:[-1,0,0,1,w,0],3:[-1,0,0,-1,w,h],4:[1,0,0,-1,0,h],5:[0,1,1,0,0,0],6:[0,1,-1,0,h,0],7:[0,-1,-1,0,h,w],8:[0,-1,1,0,0,w]}[o];if(T)g.setTransform(...T);
 g.drawImage(bm,0,0,w,h);if(bm.close)bm.close();return new Promise(r=>c.toBlob(r,'image/jpeg',.78))}
function vidThumb(x){return new Promise((ok,no)=>{const v=document.createElement('video');v.muted=true;v.preload='metadata';v.playsInline=true;
 const to=setTimeout(()=>{v.src='';no('slow')},20000);
 v.onloadedmetadata=()=>{v.currentTime=Math.min(1,(v.duration||2)/2)};
 v.onseeked=async()=>{clearTimeout(to);try{const c=document.createElement('canvas'),k=Math.min(1,360/Math.max(v.videoWidth,v.videoHeight));c.width=v.videoWidth*k;c.height=v.videoHeight*k;
  c.getContext('2d').drawImage(v,0,0,c.width,c.height);v.src='';c.toBlob(b=>b?ok({b,d:0}):no('x'),'image/jpeg',.78)}catch(e){no(e)}};
 v.onerror=()=>{clearTimeout(to);no('v')};v.src=raw(x)})}
// EXIF: orientation, date taken, the small picture inside (IFD1)
function exif(b){let i=2;if(b[0]!=0xFF||b[1]!=0xD8)return null;
 while(i+4<b.length&&b[i]==0xFF){const m=b[i+1],n=b[i+2]<<8|b[i+3];if(m==0xE1&&b[i+4]==0x45&&b[i+5]==0x78&&b[i+6]==0x69&&b[i+7]==0x66)return tiff(b,i+10);i+=2+n}return null}
function tiff(b,t){const le=b[t]==0x49,u16=o=>le?b[o]|b[o+1]<<8:b[o]<<8|b[o+1],u32=o=>(le?b[o]|b[o+1]<<8|b[o+2]<<16|b[o+3]<<24:b[o]<<24|b[o+1]<<16|b[o+2]<<8|b[o+3])>>>0;
 const r={o:1,d:0,t:null};const ifd=(o,f)=>{if(t+o+2>b.length)return 0;const n=u16(t+o);for(let k=0;k<n;k++){const e=t+o+2+k*12;if(e+12>b.length)return 0;f(u16(e),e)}return u32(t+o+2+n*12)};
 let exo=0;const i1=ifd(u32(t+4),(g,e)=>{if(g==0x112)r.o=u16(e+8);if(g==0x8769)exo=u32(e+8)});
 if(exo)ifd(exo,(g,e)=>{if(g==0x9003||(g==0x9004&&!r.d)){const s=String.fromCharCode(...b.slice(t+u32(e+8),t+u32(e+8)+19));const m=s.match(/(\d{4}):(\d\d):(\d\d) (\d\d):(\d\d):(\d\d)/);
  if(m){const d=new Date(+m[1],m[2]-1,+m[3],+m[4],+m[5],+m[6]).getTime()/1000;if(d>0)r.d=Math.round(d)}}});
 if(i1){let off=0,len=0;ifd(i1,(g,e)=>{if(g==0x201)off=u32(e+8);if(g==0x202)len=u32(e+8)});if(off&&len&&t+off+len<=b.length)r.t=b.slice(t+off,t+off+len)}
 if(r.o<1||r.o>8)r.o=1;return r}
// ---- tapping, selecting
function tap(i){if(SM){const x=LIST[i];SEL.has(x.p)?SEL.delete(x.p):SEL.add(x.p);document.querySelectorAll(`.c[data-i="${i}"]`).forEach(c=>c.classList.toggle('sel',SEL.has(x.p)));selBar();return}openV(i)}
function selMode(on){SM=!!on;SEL.clear();document.querySelectorAll('.c.sel').forEach(c=>c.classList.remove('sel'));document.querySelectorAll('.selT').forEach(b=>b.textContent=SM?'Done':'Select');selBar()}
function selBar(){$('selb').classList.toggle('hide',!SM);$('sAdd').textContent=`Add to album (${SEL.size})`;$('sRm').classList.toggle('hide',!CA);$('sAdd').classList.toggle('hide',!!CA);
 const w=L.filter(x=>SEL.has(x.p)&&x.w).length;$('sDel').textContent=`Delete (${w})`;$('sDel').disabled=!w}
// ---- the viewer
function openV(i){VI=i;const x=LIST[i];if(!x)return;$('vw').classList.remove('hide');
 $('vm').innerHTML=VID.test(x.p)?`<video src="${raw(x)}" controls autoplay playsinline></video>`:`<img src="${raw(x)}" alt="">`;
 $('vn').textContent=x.p;$('vd').textContent=new Date(when(x)*1000).toLocaleString()+' · '+KB(x.s);$('vD').classList.toggle('hide',!x.w);$('vS').classList.toggle('hide',!STATE.lcd)}
function closeV(){$('vw').classList.add('hide');$('vm').innerHTML='';VI=-1}
function step(d){const n=VI+d;if(n>=0&&n<LIST.length)openV(n)}
function dlV(){location.href='/dl?s=0&p='+enc(LIST[VI].p)}
async function showV(){const r=await fetch('/api/show?s=0&p='+enc(LIST[VI].p),{method:'POST'});toast(await r.text(),!r.ok&&r.status!=409)}
async function delV(){const x=LIST[VI];if(!await dlg('Delete this?','<p class="mut">'+esc(x.p.split('/').pop())+' goes to the Trash.</p>','Delete'))return;
 if(await del([x])){const i=VI;closeV();if(LIST[i])openV(i)}}
let sx=0;$('vm').addEventListener('touchstart',e=>sx=e.touches[0].clientX,{passive:true});
$('vm').addEventListener('touchend',e=>{const d=e.changedTouches[0].clientX-sx;if(Math.abs(d)>60)step(d<0?1:-1)});
document.addEventListener('keydown',e=>{if(VI<0)return;if(e.key=='ArrowLeft')step(-1);if(e.key=='ArrowRight')step(1);if(e.key=='Escape')closeV()});
async function del(list){let ok=0,bad=0;for(const x of list){const r=await fetch('/api/del?s=0&p='+enc(x.p),{method:'POST'}).catch(()=>null);if(r&&r.ok){ok++;L=L.filter(y=>y!==x)}else bad++}
 toast(`${ok} in the Trash${bad?', '+bad+' not (no permission)':''}`,!!bad);const keep=CA;render();if(TAB&&!keep)drawAlbums();return ok>0}
async function delSel(){const l=L.filter(x=>SEL.has(x.p)&&x.w);if(!l.length||!await dlg(`Delete ${l.length}?`,'<p class="mut">They go to the Trash (from there they can come back).</p>','Delete'))return;await del(l);selMode(0)}
// ---- albums: "A\tid\tname" / "P\tpath" lines on the board, one list per account
async function loadAlbums(){try{const t=await(await fetch('/api/gal/albums',{cache:'no-store'})).text();ALB=[];let a=null;
 for(const l of t.split('\n')){const f=l.split('\t');if(f[0]=='A'){a={id:f[1],name:f.slice(2).join(' '),items:[]};ALB.push(a)}else if(f[0]=='P'&&a)a.items.push(f.slice(1).join('\t'))}}catch(e){}}
async function saveAlbums(){const t=ALB.map(a=>'A\t'+a.id+'\t'+a.name.replace(/[\t\n]/g,' ')+'\n'+a.items.map(p=>'P\t'+p+'\n').join('')).join('');
 const r=await fetch('/api/gal/albums',{method:'POST',headers:{'Content-Type':'text/plain'},body:t}).catch(()=>null);if(!r||!r.ok)toast(r?await r.text():'Board not reachable',1);return r&&r.ok}
function tab(t){TAB=t;CA=null;selMode(0);$('tP').classList.toggle('on',!t);$('tA').classList.toggle('on',!!t);$('pv').classList.toggle('hide',!!t);$('av').classList.toggle('hide',!t);if(t)drawAlbums();else render()}
function drawAlbums(){CA=null;const has=p=>L.find(x=>x.p==p);
 $('av').innerHTML=`<div class="btns"><button class="btn pri" onclick="newAlbum()">+ New album</button></div><div class="albs">`+ALB.map((a,i)=>{const c=a.items.map(has).find(x=>x);
  return `<div class="alb" onclick="openAlbum(${i})"><div class="c">${c&&!VID.test(c.p)?`<img src="${tURL(c)}" alt="" onerror="this.remove()">`:'<span class="ic">&#128444;</span>'}</div><b>${esc(a.name)}</b><small>${a.items.filter(has).length} items</small></div>`}).join('')+'</div>'+
  (ALB.length?'':'<div class="empty">No albums yet. Make one, then add photos: Photos &rarr; Select, or &#10133; Album in the viewer.</div>')}
async function newAlbum(name){const v=await dlg('New album','<div class="field">Name<input id="n" maxlength="60" placeholder="Holidays 2026"></div>','Create');if(!v||!v.n.trim())return null;
 const a={id:Date.now().toString(36),name:v.n.trim(),items:[]};ALB.push(a);if(!await saveAlbums())return null;if(TAB&&!CA)drawAlbums();return a}
function openAlbum(i){CA=ALB[i];selMode(0);$('av').innerHTML=`<div class="bar2"><button class="btn" style="width:auto;padding:8px 12px" onclick="drawAlbums()">&#8592;</button><b style="flex:1;word-break:break-word">${esc(CA.name)}</b>
 <button class="btn selT" style="width:auto;padding:8px 12px" onclick="selMode(!SM)">Select</button><button class="btn" style="width:auto;padding:8px 12px" onclick="albumMenu()">&#8943;</button></div><div id="agrid"></div>`;render()}
async function albumMenu(){const v=await dlg(CA.name,`<div class="field">What to do<select id="a"><option value="ren">Rename the album</option><option value="del">Delete the album (the photos stay)</option></select></div><div class="field">New name<input id="n" maxlength="60" value="${esc(CA.name)}"></div>`,'Do it');
 if(!v)return;if(v.a=='del'){ALB=ALB.filter(a=>a!==CA);await saveAlbums();drawAlbums();return}if(v.n.trim()){CA.name=v.n.trim();await saveAlbums();openAlbum(ALB.indexOf(CA))}}
async function pickAlbum(){const v=await dlg('Add to which album?',`<div class="field">Album<select id="a">${ALB.map((a,i)=>`<option value="${i}">${esc(a.name)}</option>`).join('')}<option value="new">+ A new album...</option></select></div>`,'Add');
 if(!v)return null;return v.a=='new'?await newAlbum():ALB[+v.a]}
async function addTo(paths){const a=await pickAlbum();if(!a)return;let n=0;for(const p of paths)if(!a.items.includes(p)){a.items.push(p);n++}if(await saveAlbums())toast(`${n} added to ${a.name}`)}
async function addSel(){if(!SEL.size)return;await addTo([...SEL]);selMode(0)}
function addOne(){addTo([LIST[VI].p])}
async function rmFromAlbum(){if(!CA||!SEL.size)return;CA.items=CA.items.filter(p=>!SEL.has(p));if(await saveAlbums())toast('Removed from the album (the photos stay)');selMode(0);render()}
window.onLogin=()=>{L=[];ALB=[];boot()};shell('Gallery').then(boot);
</script></body></html>)HTML";
#include "gz/gallery_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
