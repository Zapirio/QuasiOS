// The page of "Music" (music.h): songs, albums, artists, folders, playlists, the
// player, and where the sound comes out (this phone or an output of the board,
// audio.h). The tags and covers are read here and kept on the board. Included by music.h.
#pragma once

static const char MUSIC_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Music</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
#xbtn{display:none!important}.top{display:flex;justify-content:space-between;align-items:center}.top a{color:var(--mut);text-decoration:none;font-size:.9em}
.wrap{max-width:900px;padding-bottom:90px}.tabs button{padding:9px 4px;font-size:.88em}
#q{width:100%;margin:4px 0 8px}
.row{display:flex;align-items:center;gap:10px;padding:7px 4px;border-bottom:1px solid var(--line);cursor:pointer}
.row.on b{color:var(--acc)}.row .tx{flex:1;min-width:0}.row b,.row small{display:block;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}.row b{font-weight:500}
.row small{color:var(--mut);font-size:.8em}.row .du{color:var(--mut);font-size:.8em}.row .mn{border:0;background:none;color:var(--mut);font-size:1.3em;padding:4px 8px;cursor:pointer}
.cv{width:44px;height:44px;border-radius:6px;background:var(--card);flex:none;display:flex;align-items:center;justify-content:center;overflow:hidden;color:var(--mut)}
.cv img{width:100%;height:100%;object-fit:cover}
.albs{display:grid;grid-template-columns:repeat(auto-fill,minmax(140px,1fr));gap:12px}.alb{cursor:pointer;min-width:0}
.alb .cv{width:100%;height:auto;aspect-ratio:1;border-radius:10px;font-size:2.2em}.alb b{display:block;margin-top:5px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}.alb small{color:var(--mut);display:block;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.hd{display:flex;gap:8px;align-items:center;margin:6px 0 10px}.hd b{flex:1;word-break:break-word;font-size:1.1em}.hd .btn{width:auto;padding:8px 12px}
.empty{padding:30px;text-align:center;color:var(--mut)}
#mini{position:fixed;left:0;right:0;bottom:0;background:var(--card);border-top:1px solid var(--line);display:flex;align-items:center;gap:10px;padding:8px 12px;z-index:20;cursor:pointer}
#mini.hide{display:none}#mini .tx{flex:1;min-width:0}#mini b,#mini small{display:block;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}#mini small{color:var(--mut);font-size:.8em}
.pb{border:0;background:none;color:var(--fg);font-size:1.6em;width:46px;height:46px;cursor:pointer;border-radius:50%}.pb.big{background:var(--acc);color:#000;width:64px;height:64px;font-size:1.9em}
.pb.off{color:var(--mut);opacity:.6}
#mprog{position:absolute;left:0;top:-2px;height:2px;background:var(--acc)}
#full{position:fixed;inset:0;background:var(--bg);z-index:30;overflow:auto}#full.hide{display:none}
#full .in{max-width:480px;margin:0 auto;padding:12px 18px 30px;display:flex;flex-direction:column;gap:10px}
#fcv{width:100%;aspect-ratio:1;border-radius:14px;font-size:5em}#ftt{font-size:1.25em;font-weight:600;word-break:break-word}#far{color:var(--mut);word-break:break-word}
#seek,#vol{width:100%}.tm{display:flex;justify-content:space-between;color:var(--mut);font-size:.8em;margin-top:-6px}
.ctl{display:flex;justify-content:space-around;align-items:center}
.outb{display:flex;gap:8px;align-items:center}.outb select{flex:1}
#qv .row{padding:5px 2px}
</style></head>
<body style="--acc:#a78bfa"><div class="wrap">
<div class="top"><a class="home" href="/"><b>&#8592;</b> Home</a><span class="mut" id="st" style="font-size:.8em"></span><button class="btn hide" id="voc" onclick="toVocalino()" style="padding:5px 12px;font-size:.85em">&#127897;&#65039; Vocalino</button></div>
<div class="tabs"><button id="t0" class="on" onclick="tab(0)">Songs</button><button id="t1" onclick="tab(1)">Albums</button><button id="t2" onclick="tab(2)">Artists</button><button id="t3" onclick="tab(3)">Folders</button><button id="t4" onclick="tab(4)">Playlists</button></div>
<input id="q" type="search" placeholder="Search title, artist, album" oninput="QS=this.value.trim().toLowerCase();draw()">
<div id="v"></div>
</div>
<div id="mini" class="hide" onclick="openFull()"><div id="mprog"></div><div class="cv" id="mcv">&#127925;</div><div class="tx"><b id="mt"></b><small id="ma"></small></div>
 <button class="pb" id="mpp" onclick="event.stopPropagation();pp()">&#9654;</button><button class="pb" onclick="event.stopPropagation();next(1)">&#9197;</button></div>
<div id="full" class="hide"><div class="in">
 <div class="hd"><button class="btn" onclick="$('full').classList.add('hide')">&#8964;</button><b></b><button class="btn" onclick="trackMenu(CUR)">&#8943;</button></div>
 <div class="cv" id="fcv">&#127925;</div><div><div id="ftt"></div><div id="far"></div></div>
 <input id="seek" type="range" min="0" max="1000" value="0"><div class="tm"><span id="tc">0:00</span><span id="td">0:00</span></div>
 <div class="ctl"><button class="pb off" id="bsh" onclick="shuf()" title="Shuffle">&#128256;</button><button class="pb" onclick="next(-1)">&#9198;</button>
  <button class="pb big" id="fpp" onclick="pp()">&#9654;</button><button class="pb" onclick="next(1)">&#9197;</button><button class="pb off" id="brp" onclick="rep()" title="Repeat">&#128257;</button></div>
 <div class="outb"><span>&#128264;</span><input id="vol" type="range" min="0" max="100" value="100"></div>
 <div class="outb"><span title="Where the sound comes out">&#127911;</span><select id="out" onchange="setOut(this.value)"></select><button class="btn hide" id="hwb" style="width:auto;padding:8px 12px" onclick="hwSetup()">Board audio</button></div>
 <small class="mut" id="outn"></small>
 <b style="margin-top:8px">Up next</b><div id="qv"></div>
</div></div>
<audio id="au" preload="auto"></audio>
<script src="/os/app.js?1"></script><script>
let L=[],TAB=0,QS='',VIEW=null,PL=[],STATE={},Q=[],QI=-1,CUR=null,SH=false,RP=0,OUT='phone',OUTS={},SHOWN=0,ROWS=[],TQ=[],tBusy=false,TRIED=new Set();
const au=$('au'),UNK='Unknown',raw=x=>'/raw?s=0&p='+enc(x.p),cURL=x=>`/api/mus/cover?p=${enc(x.p)}&k=${x.s}-${x.m}`;
const fname=p=>p.split('/').pop().replace(/\.[^.]+$/,''),T=x=>x.ti||fname(x.p),A=x=>x.ar||UNK,AL=x=>x.al||UNK,folder=p=>p.slice(0,p.lastIndexOf('/'))||'/';
const mmss=s=>{s=Math.max(0,Math.floor(s||0));return Math.floor(s/60)+':'+String(s%60).padStart(2,'0')};
const cmp=(a,b)=>a.localeCompare(b,undefined,{sensitivity:'base',numeric:true});
// ---- the list (kept on the board), refreshed behind
// Vocalino (a script app, if installed): radio and YouTube; opening it closes the NAS (and this music)
async function vocCheck(){try{const me=await getj('/os/me');if(!me.admin)return;const l=await getj('/os/procs');$('voc').classList.toggle('hide',!l.some(x=>x.id=='@vocalino'))}catch(e){}}
async function toVocalino(){if(!confirm('Open Vocalino? The music here stops and the NAS closes while it runs.'))return;
 const r=await fetch('/os/launch?id=@vocalino',{method:'POST'});if(!r.ok)return toast(await r.text(),1);toast('Opening Vocalino...');
 setTimeout(function poll(){fetch('/os/ping',{cache:'no-store'}).then(r=>r.json()).then(j=>j.proc=='@vocalino'?location.replace('/'):setTimeout(poll,700)).catch(()=>setTimeout(poll,1200))},1500)}
vocCheck();
async function boot(){try{STATE=await getj('/api/mus/state')}catch(e){$('v').innerHTML='<div class="empty">Log in (top right) to hear the music</div>';return}
 if(STATE.has)await loadList();else $('v').innerHTML='<div class="empty">Looking for music on the microSD...</div>';
 loadLists();outputs();await post('/api/mus/scan',1);watch()}
async function watch(){try{STATE=await getj('/api/mus/state')}catch(e){return}
 $('st').textContent=STATE.run?`looking... ${STATE.files} found`:STATE.busy?'busy with someone else':'';
 if(STATE.run||STATE.busy)return setTimeout(watch,1500);await loadList()}
async function loadList(){let t;try{const r=await fetch('/api/mus/list',{cache:'no-store'});if(!r.ok)return;t=await r.text()}catch(e){return}
 const n=[];for(const l of t.split('\n')){const a=l.split('\t');if(a.length<12)continue;
  n.push({s:+a[0],m:+a[1],w:a[2]=='1',t:a[3]=='1',c:a[4]=='1',ti:a[5],ar:a[6],al:a[7],tr:+a[8]||0,yr:a[9],du:+a[10]||0,p:a.slice(11).join('\t')})}
 L=n;AAC=null;draw();for(const x of L)if(!x.t&&!TRIED.has(x.p)){TRIED.add(x.p);TQ.push(x)}tags()}
// ---- the views
function tab(t){TAB=t;VIEW=null;for(let i=0;i<5;i++)$('t'+i).classList.toggle('on',i==t);draw()}
const hit=x=>!QS||(T(x)+' '+x.ar+' '+x.al+' '+x.p).toLowerCase().includes(QS);
function draw(){const v=$('v');if(VIEW)return songs(VIEW.title,VIEW.list(),VIEW.menu);
 if(!L.length){v.innerHTML=`<div class="empty">${STATE.run?'Looking...':'No music on the microSD yet: copy mp3, m4a, flac, ogg, opus or wav files there'}</div>`;return}
 if(TAB==0)return songs('',L.filter(hit).sort((a,b)=>cmp(T(a),T(b))));
 if(TAB==1){const g=group(x=>AL(x)+'\n'+(x.al?albArt(x):''));v.innerHTML='<div class="albs">'+g.map(([k,l],i)=>`<div class="alb" onclick="openGroup(1,${i})">${cov(l)}<b>${esc(AL(l[0]))}</b><small>${esc(albArt(l[0])||'')} &middot; ${l.length}</small></div>`).join('')+'</div>';GR=g;return}
 if(TAB==2){const g=group(x=>A(x));v.innerHTML=g.map(([k,l],i)=>`<div class="row" onclick="openGroup(2,${i})">${cov(l)}<div class="tx"><b>${esc(k)}</b><small>${new Set(l.map(AL)).size} albums &middot; ${l.length} songs</small></div></div>`).join('');GR=g;return}
 if(TAB==3){const g=group(x=>folder(x.p));v.innerHTML=g.map(([k,l],i)=>`<div class="row" onclick="openGroup(3,${i})"><div class="cv">&#128193;</div><div class="tx"><b>${esc(k.split('/').pop()||'/')}</b><small>${esc(k)} &middot; ${l.length}</small></div></div>`).join('');GR=g;return}
 v.innerHTML=`<div class="btns"><button class="btn pri" onclick="newList()">+ New playlist</button></div>`+PL.map((a,i)=>{const l=a.items.map(byP).filter(Boolean);
  return `<div class="row" onclick="openList(${i})">${cov(l)}<div class="tx"><b>${esc(a.name)}</b><small>${l.length} songs &middot; ${mmss(l.reduce((s,x)=>s+x.du,0))}</small></div></div>`}).join('')+
  (PL.length?'':'<div class="empty">No playlists yet. Make one, then add songs with &#8943; on a song.</div>')}
let GR=[];
let AAC=null;const albArt=x=>{if(!AAC){AAC=new Map();for(const y of L)if(y.al&&y.ar&&!AAC.has(y.al))AAC.set(y.al,y.ar)}return x.al?AAC.get(x.al)||'':''};
function group(key){const m=new Map();for(const x of L){if(!hit(x))continue;const k=key(x);if(!m.has(k))m.set(k,[]);m.get(k).push(x)}return [...m].sort((a,b)=>cmp(a[0],b[0]))}
const byP=p=>L.find(x=>x.p==p);
function cov(l){const x=(l||[]).find(y=>y&&y.c);return `<div class="cv">${x?`<img src="${cURL(x)}" alt="" loading="lazy" onerror="this.remove()">`:'&#127925;'}</div>`}
function openGroup(t,i){const [k,l]=GR[i];const sort=t==1?(a,b)=>(a.tr||999)-(b.tr||999)||cmp(T(a),T(b)):t==2?(a,b)=>cmp(AL(a),AL(b))||(a.tr-b.tr)||cmp(T(a),T(b)):(a,b)=>cmp(a.p,b.p);
 const key=t==1?x=>AL(x)+'\n'+(x.al?albArt(x):''):t==2?A:x=>folder(x.p);
 VIEW={title:t==1?AL(l[0]):k,list:()=>L.filter(x=>key(x)==k&&hit(x)).sort(sort)};draw();scrollTo(0,0)}
function songs(title,list,menu){ROWS=list;SHOWN=0;
 $('v').innerHTML=(title?`<div class="hd"><button class="btn" onclick="VIEW=null;draw()">&#8592;</button><b>${esc(title)}</b>${menu?`<button class="btn" onclick="${menu}">&#8943;</button>`:''}</div>`:'')+
  (list.length?`<div class="btns"><button class="btn pri" onclick="playList(0)">&#9654; Play</button><button class="btn" onclick="playList(-1)">&#128256; Shuffle</button></div>`:'<div class="empty">Nothing here</div>')+'<div id="rows"></div>';more()}
function more(){const r=$('rows');if(!r)return;const m=r.querySelector('.more');if(m)m.remove();const end=Math.min(ROWS.length,SHOWN+200);let h='';
 for(let i=SHOWN;i<end;i++){const x=ROWS[i];h+=`<div class="row${CUR===x?' on':''}" onclick="playList(${i})">${cov([x])}<div class="tx"><b>${esc(T(x))}</b><small>${esc(A(x))} &middot; ${esc(AL(x))}</small></div><span class="du">${x.du?mmss(x.du):''}</span><button class="mn" onclick="event.stopPropagation();trackMenu(ROWS[${i}])">&#8942;</button></div>`}
 r.insertAdjacentHTML('beforeend',h);SHOWN=end;if(SHOWN<ROWS.length){r.insertAdjacentHTML('beforeend','<div class="more empty">...</div>');OBS.observe(r.querySelector('.more'))}}
const OBS=new IntersectionObserver(es=>{for(const e of es)if(e.isIntersecting){OBS.unobserve(e.target);more()}},{rootMargin:'600px'});
// ---- playlists: "A\tid\tname" / "P\tpath" lines on the board, one list per account
async function loadLists(){try{const t=await(await fetch('/api/mus/lists',{cache:'no-store'})).text();PL=[];let a=null;
 for(const l of t.split('\n')){const f=l.split('\t');if(f[0]=='A'){a={id:f[1],name:f.slice(2).join(' '),items:[]};PL.push(a)}else if(f[0]=='P'&&a)a.items.push(f.slice(1).join('\t'))}}catch(e){}if(TAB==4&&!VIEW)draw()}
async function saveLists(){const t=PL.map(a=>'A\t'+a.id+'\t'+a.name.replace(/[\t\n]/g,' ')+'\n'+a.items.map(p=>'P\t'+p+'\n').join('')).join('');
 const r=await fetch('/api/mus/lists',{method:'POST',headers:{'Content-Type':'text/plain'},body:t}).catch(()=>null);if(!r||!r.ok)toast(r?await r.text():'Board not reachable',1);return r&&r.ok}
async function newList(){const v=await dlg('New playlist','<div class="field">Name<input id="n" maxlength="60" placeholder="Road trip"></div>','Create');if(!v||!v.n.trim())return null;
 const a={id:Date.now().toString(36),name:v.n.trim(),items:[]};PL.push(a);if(!await saveLists())return null;if(TAB==4&&!VIEW)draw();return a}
let CL=null;
function openList(i){CL=PL[i];VIEW={title:CL.name,list:()=>CL.items.map(byP).filter(x=>x&&hit(x)),menu:'listMenu()'};draw();scrollTo(0,0)}
async function listMenu(){const v=await dlg(CL.name,`<div class="field">What to do<select id="a"><option value="ren">Rename the playlist</option><option value="del">Delete the playlist (the songs stay)</option></select></div><div class="field">New name<input id="n" maxlength="60" value="${esc(CL.name)}"></div>`,'Do it');
 if(!v)return;if(v.a=='del'){PL=PL.filter(a=>a!==CL);await saveLists();VIEW=null;draw();return}if(v.n.trim()){CL.name=v.n.trim();VIEW.title=CL.name;await saveLists();draw()}}
async function trackMenu(x){if(!x)return;const inL=VIEW&&VIEW.menu&&CL&&CL.items.includes(x.p);
 const v=await dlg(T(x),`<p class="mut" style="word-break:break-all">${esc(A(x))} &middot; ${esc(AL(x))}${x.yr?' &middot; '+esc(x.yr):''}<br>${esc(x.p)}</p><div class="field">What to do<select id="a">
  <option value="nx">Play next</option><option value="q">Add to the queue</option><option value="pl">Add to a playlist...</option>${inL?'<option value="rm">Remove from this playlist</option>':''}
  <option value="ar">Go to the artist</option><option value="al">Go to the album</option><option value="dl">Save to this phone</option><option value="rt">Read the tags again</option></select></div>`,'Do it');
 if(!v)return;$('full').classList.add('hide');
 if(v.a=='nx'){if(!CUR)return playQ([x],0);Q.splice(QI+1,0,x);toast('Plays next');drawQ()}
 else if(v.a=='q'){if(!CUR)return playQ([x],0);Q.push(x);toast('Added to the queue');drawQ()}
 else if(v.a=='pl'){const s=await dlg('Add to which playlist?',`<div class="field">Playlist<select id="a">${PL.map((a,i)=>`<option value="${i}">${esc(a.name)}</option>`).join('')}<option value="new">+ A new playlist...</option></select></div>`,'Add');
  if(!s)return;const a=s.a=='new'?await newList():PL[+s.a];if(!a)return;if(!a.items.includes(x.p)){a.items.push(x.p);if(await saveLists())toast('Added to '+a.name)}else toast('Already there')}
 else if(v.a=='rm'){CL.items=CL.items.filter(p=>p!=x.p);if(await saveLists())draw()}
 else if(v.a=='ar'){tab(2);GR=group(A);const i=GR.findIndex(g=>g[0]==A(x));if(i>=0)openGroup(2,i)}
 else if(v.a=='al'){tab(1);const k=AL(x)+'\n'+(x.al?albArt(x):'');GR=group(y=>AL(y)+'\n'+(y.al?albArt(y):''));const i=GR.findIndex(g=>g[0]==k);if(i>=0)openGroup(1,i)}
 else if(v.a=='dl')location.href='/dl?s=0&p='+enc(x.p);
 else{TQ.unshift(x);tags()}}
// ---- the tags: read here from the first KBs of the file, kept on the board for everybody
async function tags(){if(tBusy)return;tBusy=true;
 while(TQ.length){if(OUT!='phone'&&!au.paused){await new Promise(r=>setTimeout(r,3000));continue}   // the board's output needs the Wi-Fi
  const x=TQ.shift();let r=null;try{r=await readTags(x)}catch(e){}r=r||{};
  const line=[r.ti,r.ar,r.al,r.tr,r.yr,r.du?Math.round(r.du):''].map(s=>String(s||'').replace(/[\t\n\r\x00-\x1f]/g,' ').trim().slice(0,200)).join('\t');
  let jpg=null;if(r.pic){try{jpg=await toJpeg(r.pic)}catch(e){}}
  const body=new Blob([line+'\n',...(jpg?[jpg]:[])]),q=`p=${enc(x.p)}&size=${body.size}`;
  const p=await fetch('/api/mus/tag?'+q,{method:'POST',headers:{'Content-Type':'application/octet-stream','X-Args':q},body}).catch(()=>null);
  if(p&&p.ok){Object.assign(x,{t:true,c:!!jpg,ti:line.split('\t')[0],ar:r.ar||'',al:r.al||'',tr:+r.tr||0,yr:r.yr||'',du:Math.round(r.du||0)});upd(x)}}
 tBusy=false;AAC=null;const y=scrollY;draw();scrollTo(0,y)}
let updT=0;function upd(x){if(x===CUR)nowUI();clearTimeout(updT);updT=setTimeout(()=>{AAC=null;const y=scrollY;draw();scrollTo(0,y)},4000)}
async function rng(x,a,n){const r=await fetch(raw(x),{headers:{Range:`bytes=${a}-${a+n-1}`}});if(!r.ok)throw r.status;return new Uint8Array(await r.arrayBuffer())}
async function toJpeg(b){const bm=await createImageBitmap(new Blob([b]));const k=Math.min(1,300/Math.max(bm.width,bm.height)),c=document.createElement('canvas');
 c.width=Math.round(bm.width*k);c.height=Math.round(bm.height*k);c.getContext('2d').drawImage(bm,0,0,c.width,c.height);if(bm.close)bm.close();return new Promise(r=>c.toBlob(r,'image/jpeg',.8))}
const u8s=(b,a,n)=>String.fromCharCode(...b.subarray(a,a+n));
const be=(b,o,n)=>{let v=0;for(let i=0;i<n;i++)v=v*256+b[o+i];return v},le=(b,o,n)=>{let v=0;for(let i=n-1;i>=0;i--)v=v*256+b[o+i];return v};
const utf8=b=>new TextDecoder('utf-8').decode(b);
async function readTags(x){const b=await rng(x,0,262144),h=u8s(b,0,4);
 if(h.startsWith('ID3')||/\.(mp3|aac)$/i.test(x.p))return id3(x,b);
 if(h=='fLaC')return flac(b);
 if(h=='OggS')return ogg(b);
 if(u8s(b,4,4)=='ftyp')return mp4(x,b);
 if(h=='RIFF')return wav(b);
 return null}
function id3(x,b){const r={};let o=0;
 if(u8s(b,0,3)=='ID3'){const v=b[3],sz=(b[6]&127)<<21|(b[7]&127)<<14|(b[8]&127)<<7|(b[9]&127);let i=10;const end=Math.min(b.length,10+sz);
  if(b[5]&64)i+=v==4?((b[10]&127)<<21|(b[11]&127)<<14|(b[12]&127)<<7|(b[13]&127)):4+be(b,10,4);
  const n=v==2?3:4;
  while(i+n*2<end){const id=u8s(b,i,n);if(!/^[A-Z0-9]+$/.test(id))break;
   const fs=v==2?be(b,i+3,3):v==4?((b[i+4]&127)<<21|(b[i+5]&127)<<14|(b[i+6]&127)<<7|(b[i+7]&127)):be(b,i+4,4);const d=i+(v==2?6:10);if(fs<=0||d+fs>b.length)break;
   const f=b.subarray(d,d+fs),txt=()=>dec(f[0],f.subarray(1));
   if(id=='TIT2'||id=='TT2')r.ti=txt();else if(id=='TPE1'||id=='TP1')r.ar=r.ar||txt();else if(id=='TPE2'||id=='TP2')r.ar=r.ar||txt();
   else if(id=='TALB'||id=='TAL')r.al=txt();else if(id=='TRCK'||id=='TRK')r.tr=parseInt(txt())||'';else if(id=='TYER'||id=='TDRC'||id=='TYE')r.yr=(txt().match(/\d{4}/)||[''])[0];
   else if((id=='APIC'||id=='PIC')&&!r.pic){let k=1;if(v==2)k+=3;else{while(k<f.length&&f[k])k++;k++}const ptype=f[k];k++;k=skipStr(f,k,f[0]);if(ptype==3||!r.pic)r.pic=f.slice(k)}
   i=d+fs}
  o=end}
 r.du=mp3Dur(x,b,o);return r}
function skipStr(f,k,e){if(e==1||e==2){while(k+1<f.length&&(f[k]||f[k+1]))k+=2;return k+2}while(k<f.length&&f[k])k++;return k+1}
function dec(e,s){let t;try{t=e==0?String.fromCharCode(...s):e==3?utf8(s):new TextDecoder(e==2?'utf-16be':(s[0]==0xFE?'utf-16be':'utf-16le')).decode(s)}catch(_){t=''}return t.replace(/^﻿/,'').replace(/\0.*$/s,'').trim()}
function mp3Dur(x,b,o){for(let i=o;i+4<b.length&&i<o+65536;i++){if(b[i]!=255||(b[i+1]&0xE0)!=0xE0)continue;
  const ver=(b[i+1]>>3)&3,lay=(b[i+1]>>1)&3,bi=b[i+2]>>4,si=(b[i+2]>>2)&3,mono=(b[i+3]>>6)==3;if(lay!=1||bi==0||bi==15||si==3||ver==1)continue;   // layer III
  const v1=ver==3,br=(v1?[0,32,40,48,56,64,80,96,112,128,160,192,224,256,320]:[0,8,16,24,32,40,48,56,64,80,96,112,128,144,160])[bi]*1000;
  const sr=[44100,48000,32000][si]/(v1?1:ver==2?2:4),spf=v1?1152:576,side=v1?(mono?17:32):(mono?9:17),xi=i+4+side,tag=u8s(b,xi,4);
  if((tag=='Xing'||tag=='Info')&&(b[xi+7]&1))return be(b,xi+8,4)*spf/sr;
  if(u8s(b,i+36,4)=='VBRI')return be(b,i+36+14,4)*spf/sr;
  return (x.s-i)*8/br}return 0}
function vorbis(b,o,r){const vl=le(b,o,4);o+=4+vl;const n=le(b,o,4);o+=4;
 for(let k=0;k<n&&o+4<=b.length;k++){const l=le(b,o,4);o+=4;if(o+l>b.length)break;const s=utf8(b.subarray(o,o+l)),e=s.indexOf('='),key=s.slice(0,e).toUpperCase(),val=s.slice(e+1);o+=l;
  if(key=='TITLE')r.ti=val;else if(key=='ARTIST')r.ar=r.ar||val;else if(key=='ALBUMARTIST'&&!r.ar)r.ar=val;else if(key=='ALBUM')r.al=val;else if(key=='TRACKNUMBER')r.tr=parseInt(val)||'';
  else if(key=='DATE'||key=='YEAR')r.yr=(val.match(/\d{4}/)||[''])[0];
  else if(key=='METADATA_BLOCK_PICTURE'&&!r.pic){try{const p=Uint8Array.from(atob(val),c=>c.charCodeAt(0));r.pic=flacPic(p,0)}catch(e){}}}
 return r}
function flacPic(b,o){o+=4;const ml=be(b,o,4);o+=4+ml;const dl=be(b,o,4);o+=4+dl+16;const n=be(b,o,4);o+=4;return b.slice(o,o+n)}
function flac(b){const r={};let o=4;
 for(;;){if(o+4>b.length)break;const last=b[o]&128,t=b[o]&127,n=be(b,o+1,3);o+=4;
  if(t==0){const sr=(b[o+10]<<12|b[o+11]<<4|b[o+12]>>4),tot=(b[o+13]&15)*4294967296+be(b,o+14,4);if(sr)r.du=tot/sr}
  if(t==4&&o+n<=b.length)vorbis(b,o,r);if(t==6&&o+n<=b.length&&!r.pic)r.pic=flacPic(b,o);
  o+=n;if(last)break}return r}
function ogg(b){const r={};let pk=[],o=0,got=0,sr=0;   // join the pages' data into the packets 1 and 2 (enough for the tags)
 while(o+27<b.length&&got<3){if(u8s(b,o,4)!='OggS')break;const ns=b[o+26];let d=o+27+ns;
  for(let k=0;k<ns;k++){const l=b[o+27+k];pk.push(b.subarray(d,d+l));d+=l;if(l<255){const p=cat(pk);pk=[];got++;
   if(got==1){if(u8s(p,0,8)=='OpusHead')sr=48000;else if(u8s(p,1,6)=='vorbis')sr=le(p,12,4)}
   if(got==2){if(u8s(p,0,8)=='OpusTags')vorbis(p,8,r);else if(u8s(p,1,6)=='vorbis')vorbis(p,7,r)}}}
  o=d}
 return r}   // the length: left to the player (it needs the end of the file)
const cat=a=>{const n=a.reduce((s,x)=>s+x.length,0),o=new Uint8Array(n);let i=0;for(const x of a){o.set(x,i);i+=x.length}return o};
async function mp4(x,b){let o=0,moov=null;   // top boxes: moov may be at the end
 while(o+8<=x.s){let n=o+8<=b.length?be(b,o,4):-1,t=o+8<=b.length?u8s(b,o+4,4):'';
  if(n<0){const h=await rng(x,o,16);n=be(h,0,4);t=u8s(h,4,4);if(n==1)n=be(h,8,8)}else if(n==1)n=be(b,o+8,8);
  if(n<8)break;if(t=='moov'){moov=o+n<=b.length?b.subarray(o,o+n):n<4194304?await rng(x,o,n):null;break}o+=n}
 if(!moov)return null;const r={},m=moov;
 const kids=(a,e,f)=>{while(a+8<=e){const n=be(m,a,4),t=u8s(m,a+4,4);if(n<8||a+n>e)break;f(t,a+8,a+n);a+=n}};
 kids(8,m.length,(t,a,e)=>{if(t=='mvhd'){const v=m[a];const ts=be(m,a+(v?20:12),4),d=v?be(m,a+24,8):be(m,a+16,4);if(ts)r.du=d/ts}
  if(t=='udta')kids(a,e,(t,a,e)=>{if(t=='meta')kids(a+4,e,(t,a,e)=>{if(t=='ilst')kids(a,e,(t,a,e)=>{kids(a,e,(d,a2,e2)=>{if(d!='data')return;const v=m.subarray(a2+8,e2);
   if(t=='\xa9nam')r.ti=utf8(v);else if(t=='\xa9ART')r.ar=r.ar||utf8(v);else if(t=='aART'&&!r.ar)r.ar=utf8(v);else if(t=='\xa9alb')r.al=utf8(v);
   else if(t=='trkn')r.tr=be(v,2,2)||'';else if(t=='\xa9day')r.yr=(utf8(v).match(/\d{4}/)||[''])[0];else if(t=='covr'&&!r.pic)r.pic=v.slice()})})})})});
 return r}
function wav(b){const r={};let o=12,br=0;while(o+8<=b.length){const t=u8s(b,o,4),n=le(b,o+4,4);
  if(t=='fmt ')br=le(b,o+16,4);if(t=='data'){if(br)r.du=n/br;break}
  if(t=='LIST'&&u8s(b,o+8,4)=='INFO'){let a=o+12;while(a+8<=o+8+n&&a+8<=b.length){const k=u8s(b,a,4),l=le(b,a+4,4),v=utf8(b.subarray(a+8,a+8+l)).replace(/\0+$/,'');
   if(k=='INAM')r.ti=v;else if(k=='IART')r.ar=v;else if(k=='IPRD')r.al=v;else if(k=='ICRD')r.yr=(v.match(/\d{4}/)||[''])[0];a+=8+l+(l&1)}}
  o+=8+n+(n&1)}return r}
// ---- the player
function playList(i){const l=ROWS.slice();if(i<0){SH=true;i=Math.floor(Math.random()*l.length)}playQ(l,i)}
function playQ(l,i){ORIG=l.slice();Q=l.slice();QI=i;if(SH){const c=Q[i];Q.splice(i,1);mix(Q);Q.unshift(c);QI=0}$('bsh').classList.toggle('off',!SH);load(Q[QI],true)}
let ORIG=[];const mix=a=>{for(let i=a.length-1;i>0;i--){const j=Math.floor(Math.random()*(i+1));[a[i],a[j]]=[a[j],a[i]]}};
function shuf(){SH=!SH;$('bsh').classList.toggle('off',!SH);if(!CUR)return;if(SH){const r=Q.slice(QI+1);mix(r);Q=Q.slice(0,QI+1).concat(r)}else{Q=ORIG.slice();QI=Math.max(0,Q.indexOf(CUR))}drawQ()}
function rep(){RP=(RP+1)%3;$('brp').classList.toggle('off',!RP);$('brp').innerHTML=RP==2?'&#128258;':'&#128257;'}
let LOADING=0;
async function load(x,play){if(!x)return;CUR=x;const my=++LOADING;nowUI();drawQ();hl();
 if(OUT=='phone')au.src=raw(x);else{$('outn').textContent='Loading the song for the board...';const u=await blobOf(x);if(my!=LOADING)return;if(!u){toast('Could not read the song',1);return}au.src=u;pre()}
 if(play){try{await go()}catch(e){}}}
function go(){if(CTX)CTX.resume();return au.play()}
function pp(){if(!CUR)return;au.paused?go():au.pause()}
function next(d){if(!Q.length)return;if(d<0&&au.currentTime>4){au.currentTime=0;return}let i=QI+d;
 if(i>=Q.length){if(RP==1)i=0;else{au.pause();return}}if(i<0)i=RP==1?Q.length-1:0;QI=i;load(Q[i],true)}
au.onended=()=>{if(RP==2){au.currentTime=0;go();return}next(1)};
au.onplay=au.onpause=()=>{const p=!au.paused;$('mpp').innerHTML=$('fpp').innerHTML=p?'&#10074;&#10074;':'&#9654;';report(true);if('mediaSession'in navigator)navigator.mediaSession.playbackState=p?'playing':'paused'};
au.ontimeupdate=()=>{const d=au.duration||CUR&&CUR.du||0;$('tc').textContent=mmss(au.currentTime);$('td').textContent=mmss(d);if(!SEEK)$('seek').value=d?au.currentTime/d*1000:0;$('mprog').style.width=(d?au.currentTime/d*100:0)+'%'};
au.onloadedmetadata=()=>{if(CUR&&!CUR.du&&isFinite(au.duration))CUR.du=Math.round(au.duration)};
au.onerror=()=>{if(CUR&&au.src)toast('This phone can\'t play '+fname(CUR.p),1)};
let SEEK=false;$('seek').oninput=()=>SEEK=true;$('seek').onchange=()=>{SEEK=false;const d=au.duration;if(d)au.currentTime=$('seek').value/1000*d};
function nowUI(){const x=CUR;if(!x)return;$('mini').classList.remove('hide');$('mt').textContent=$('ftt').textContent=T(x);$('ma').textContent=$('far').textContent=A(x)+(x.al?' · '+x.al:'');
 const im=x.c?`<img src="${cURL(x)}" alt="" onerror="this.remove()">`:'&#127925;';$('mcv').innerHTML=im;$('fcv').innerHTML=im;document.title=T(x)+' · Music';
 if('mediaSession'in navigator){navigator.mediaSession.metadata=new MediaMetadata({title:T(x),artist:x.ar||'',album:x.al||'',artwork:x.c?[{src:cURL(x),sizes:'300x300',type:'image/jpeg'}]:[]})}}
function hl(){document.querySelectorAll('#rows .row').forEach((r,i)=>r.classList.toggle('on',ROWS[i]===CUR))}
function openFull(){$('full').classList.remove('hide');drawQ()}
function drawQ(){if($('full').classList.contains('hide'))return;const l=Q.slice(QI+1,QI+31);
 $('qv').innerHTML=l.map((x,k)=>`<div class="row" onclick="QI=${QI+1+k};load(Q[QI],true)">${cov([x])}<div class="tx"><b>${esc(T(x))}</b><small>${esc(A(x))}</small></div><span class="du">${x.du?mmss(x.du):''}</span></div>`).join('')||'<div class="mut">The end of the queue</div>'}
if('mediaSession'in navigator){const ms=navigator.mediaSession;ms.setActionHandler('play',go);ms.setActionHandler('pause',()=>au.pause());
 ms.setActionHandler('previoustrack',()=>next(-1));ms.setActionHandler('nexttrack',()=>next(1));try{ms.setActionHandler('seekto',e=>au.currentTime=e.seekTime)}catch(e){}}
// ---- the board's screen shows what plays; its BOOT button: short = pause/play, long = next
let repAt=0,pauseAt=0;
async function report(now){if(!CUR)return;if(!au.paused)pauseAt=0;else if(!pauseAt)pauseAt=Date.now();if(pauseAt&&Date.now()-pauseAt>120000)return;
 if(!now&&Date.now()-repAt<1800)return;repAt=Date.now();
 const b=new URLSearchParams({n:T(CUR)+(CUR.ar?' - '+CUR.ar:''),k:'audio',t:Math.floor(au.currentTime),d:Math.floor(au.duration||CUR.du||0),pl:au.paused?0:1});
 const r=await fetch('/api/phone',{method:'POST',body:b}).catch(()=>null);const c=r&&r.ok?(await r.text()).trim():'';if(c=='toggle')pp();else if(c=='next')next(1)}
setInterval(()=>report(false),2000);
addEventListener('pagehide',()=>{if(CUR)navigator.sendBeacon('/api/phone',new URLSearchParams({off:1}));if(OUT!='phone')navigator.sendBeacon('/api/mus/out',new URLSearchParams({k:'phone'}))});
// ---- where the sound comes out: this phone, or an output of the board (speaker, jack; BT and USB on the boards that have them)
let CTX=null,SRC=null,SP=null,PG=null,PEND=[],PN=0,SENDING=false,RATE=32000;
async function outputs(){try{OUTS=await getj('/api/mus/outputs')}catch(e){return}RATE=OUTS.rate||32000;
 $('out').innerHTML=OUTS.outs.map(o=>`<option value="${o.id}"${o.id==OUT?' selected':''}>${esc(o.name)}</option>`).join('');$('hwb').classList.toggle('hide',!ME.admin);
 $('outn').textContent=OUTS.outs.length>1?'':'This board has no speaker or headphone jack'+(ME.admin?': wire an I2S module and set it up with "Board audio"':'')}
async function setOut(id){const t=au.currentTime,was=!au.paused;
 const r=await fetch('/api/mus/out',{method:'POST',body:new URLSearchParams({k:id})}).catch(()=>null);const m=r?await r.text():'Board not reachable';
 if(!r||!r.ok){toast(m,1);$('out').value=OUT;return}OUT=id;$('outn').textContent=id=='phone'?'':m+' · the phone sends it the sound';
 if(id!='phone'){graph();PG.gain.value=0;fetch('/api/mus/vol',{method:'POST',body:new URLSearchParams({v:$('vol').value})})}else if(PG){PG.gain.value=1;PEND=[];PN=0}
 au.volume=id=='phone'?$('vol').value/100:1;
 if(CUR){au.pause();await load(CUR,false);const s=()=>{au.currentTime=t;if(was)go()};au.readyState>=1?s():au.addEventListener('loadedmetadata',s,{once:true})}}
function graph(){if(CTX)return;CTX=new(window.AudioContext||window.webkitAudioContext)({sampleRate:RATE});SRC=CTX.createMediaElementSource(au);
 PG=CTX.createGain();SRC.connect(PG).connect(CTX.destination);   // to the phone's speaker (muted while the board plays)
 SP=CTX.createScriptProcessor(4096,2,2);const z=CTX.createGain();z.gain.value=0;SRC.connect(SP).connect(z).connect(CTX.destination);
 SP.onaudioprocess=e=>{if(OUT=='phone'||au.paused)return;const ib=e.inputBuffer,l=ib.getChannelData(0),r=ib.numberOfChannels>1?ib.getChannelData(1):l,n=l.length,o=new Int16Array(n*2);
  for(let i=0;i<n;i++){o[2*i]=Math.max(-1,Math.min(1,l[i]))*32767;o[2*i+1]=Math.max(-1,Math.min(1,r[i]))*32767}PEND.push(o);PN+=n;if(PN>=RATE/4)send()}}
async function send(){if(SENDING)return;SENDING=true;
 while(PN>=RATE/8&&OUT!='phone'){const b=cat8(PEND);PEND=[];PN=0;
  let r=await net(()=>fetch('/api/mus/pcm',{method:'POST',headers:{'Content-Type':'application/octet-stream'},body:b})).catch(()=>null);
  if(r&&r.status==409){await fetch('/api/mus/out',{method:'POST',body:new URLSearchParams({k:OUT})}).catch(()=>{});}   // the board stopped it (a long pause): again
  if(!r)$('outn').textContent='The board doesn\'t answer'}
 SENDING=false}
const cat8=a=>{const n=a.reduce((s,x)=>s+x.length,0),o=new Int16Array(n);let i=0;for(const x of a){o.set(x,i);i+=x.length}return o.buffer};
// One request at a time to the board while it plays: the music's PCM first, the song files in small pieces between.
let NET=Promise.resolve();const net=f=>{const p=NET.then(f,f);NET=p.catch(()=>{});return p};
const BL=new Map();   // path -> blob URL (the song playing and the next one)
async function blobOf(x){if(BL.has(x.p))return BL.get(x.p);const parts=[];
 for(let a=0;a<x.s;a+=65536){const c=await net(()=>rng(x,a,Math.min(65536,x.s-a))).catch(()=>null);if(!c)return null;parts.push(c);if(OUT=='phone')return null}
 const u=URL.createObjectURL(new Blob(parts,{type:/\.mp3$/i.test(x.p)?'audio/mpeg':''}));BL.set(x.p,u);
 for(const [k,v] of BL)if(k!=x.p&&k!=(CUR&&CUR.p)&&k!=(Q[QI+1]&&Q[QI+1].p)){URL.revokeObjectURL(v);BL.delete(k)}return u}
function pre(){const n=Q[QI+1];if(n&&OUT!='phone')blobOf(n)}
let VT=0;$('vol').oninput=()=>{const v=$('vol').value;if(OUT=='phone')au.volume=v/100;else{clearTimeout(VT);VT=setTimeout(()=>fetch('/api/mus/vol',{method:'POST',body:new URLSearchParams({v})}),250)}};
async function hwSetup(){const o=await getj('/api/mus/outputs').catch(()=>null);if(!o)return;const c=o.i2s,pins=(id,v)=>`<select id="${id}"><option value="-1">-</option>${o.free.map(p=>`<option${p==v?' selected':''}>${p}</option>`).join('')}</select>`;
 const v=await dlg('Board audio',`<p class="mut">An I2S module on three free pins of the board: a MAX98357A with a small speaker, or a PCM5102 with a headphone jack (3.3 V, GND and these three wires).
  Bluetooth speakers need a board with Bluetooth Classic (the original ESP32); USB headphones a board with USB host (ESP32-S3): this one has neither.</p>
  <div class="field">What it is<select id="k"><option value="0">A speaker (MAX98357A...)</option><option value="1"${c.k?' selected':''}>A headphone jack (PCM5102...)</option></select></div>
  <div class="field">BCLK pin${pins('b',c.b)}</div><div class="field">LRC / WS pin${pins('w',c.w)}</div><div class="field">DIN / DATA pin${pins('d',c.d)}</div>
  <p class="mut">"-" on a pin: no module.</p>`,'Save');
 if(!v)return;const r=await fetch('/api/mus/hw',{method:'POST',body:new URLSearchParams(v)}).catch(()=>null);toast(r?await r.text():'Board not reachable',!r||!r.ok);OUT='phone';outputs()}
window.onLogin=()=>{L=[];PL=[];boot()};shell('Music').then(boot);
</script></body></html>)HTML";
#include "gz/music_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
