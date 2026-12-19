// Phone page of QuasiPets (pets.h), served by the NAS at /pets.
// It shows only what a player sees: the bars and the pet's mood. The effects
// of food, drinks and actions are on the board (and in the species files).
#pragma once

static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>QuasiPets</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
#xbtn{display:none!important}
.top{display:flex;gap:8px;align-items:center;margin:2px 0 8px}.top a{color:var(--acc);text-decoration:none;font-weight:600}
.slots{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;margin:8px 0}
.slot{background:var(--card);border:2px solid var(--line);border-radius:14px;padding:8px 4px;text-align:center;cursor:pointer;min-width:0}
.slot.on{border-color:var(--acc)}.slot canvas{width:48px;height:48px;image-rendering:pixelated}.slot b{display:block;font-size:.85em;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.slot small{color:var(--mut);font-size:.72em;display:block;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}.slot .dot{color:var(--red)}
.view{text-align:center}.view canvas{width:192px;height:192px;image-rendering:pixelated;max-width:60vw;max-height:60vw}
.nm{font-size:1.4em;font-weight:700;margin:4px 0}.nm button{background:none;border:0;color:var(--mut);cursor:pointer;font-size:.7em}
.pill{display:inline-block;border-radius:20px;padding:4px 12px;background:var(--line);font-size:.9em;margin-bottom:6px}.pill.bad{background:#5a1d1d;color:#ffb0b0}
.bars{margin:10px 0}.br{display:flex;align-items:center;gap:8px;margin:6px 0;font-size:.85em}.br span{width:84px;text-align:left;color:var(--mut)}
.br .m{flex:1;height:12px;background:var(--bg);border:1px solid var(--line);border-radius:7px;overflow:hidden}.br i{display:block;height:100%;transition:width .5s}
h3{margin:14px 0 6px}.acts{display:flex;flex-wrap:wrap;gap:8px}
.acts button{border:1px solid var(--line);background:var(--bg);border-radius:12px;padding:10px 12px;cursor:pointer;font-size:.95em}
.acts button:disabled{opacity:.35}.acts button:active{border-color:var(--acc)}
.eggs{display:grid;grid-template-columns:repeat(auto-fill,minmax(88px,1fr));gap:8px;margin:10px 0}
.egg{background:var(--bg);border:2px solid var(--line);border-radius:12px;padding:8px;text-align:center;cursor:pointer}.egg.on{border-color:var(--acc)}
.egg canvas{width:48px;height:48px;image-rendering:pixelated}.egg.tk{opacity:.35;cursor:default}.egg b{display:block;font-size:.82em}
.diary div{font-size:.85em;padding:5px 0;border-bottom:1px solid var(--line)}.diary div:last-child{border:0}
.lnk{color:var(--acc)}
</style></head>
<body style="--acc:#ff9f1c"><div class="wrap">
<div class="top"><a class="home" href="/"><b>&#8592;</b> Home</a></div>
<div class="slots" id="slots"></div>
<div class="card" id="main"></div>
<div class="card diary"><b>Diary</b><div id="diary"></div></div>
</div>
<script src="/os/app.js?1"></script><script>
let D=null,CUR=1,SPR={},T0=performance.now(),EGG='';
const BARS=[['food','Food','#ff9f1c'],['happy','Happiness','#ff5fa2'],['energy','Energy','#ffd400'],['clean','Cleanliness','#3ec8ff'],['health','Health','#4cd964']];
const GROUPS=[[0,'Drink'],[1,'Food'],[2,'Care'],[3,'Other']];
const BADST=['unreachable','sick','starving','hungry','dirty','tired','sad','made a mess','rusty','lonely ghost'];
// ---- drawings: the same text format as on the board (sprite.txt)
function parseSprite(t){const S={w:0,h:0,col:{},eyes:{},fr:[]};let f=null;
 for(let l of t.split('\n')){l=l.trim();if(!l||l[0]=='#')continue;
  if(l.startsWith('size ')){const a=l.split(' ');S.w=+a[1];S.h=+a[2]}
  else if(l.startsWith('color ')){const a=l.split(' ');S.col[a[1]]='#'+a[2];if(a[3]=='eye')S.eyes[a[1]]=1}
  else if(l=='frame'){f=[];S.fr.push(f)}else if(f&&f.length<S.h)f.push(l)}
 return S}
async function sprite(k){if(SPR[k])return SPR[k];SPR[k]='loading';try{const r=await fetch('/api/pets/sprite?sp='+enc(k));SPR[k]=r.ok?parseSprite(await r.text()):null}catch(e){SPR[k]=null}return SPR[k]}
function paint(cv,k,frame,shut,dy){const S=SPR[k];const g=cv.getContext('2d');g.clearRect(0,0,cv.width,cv.height);if(!S||S=='loading'||!S.fr.length)return;
 const sc=Math.floor(Math.min(cv.width/S.w,cv.height/S.h)),ox=Math.floor((cv.width-S.w*sc)/2),oy=Math.floor((cv.height-S.h*sc)/2)+(dy||0),F=S.fr[frame%S.fr.length];
 for(let y=0;y<S.h;y++)for(let x=0;x<S.w;x++){const c=(F[y]||'')[x];if(!c||c=='.'||!S.col[c])continue;let col=S.col[c];
  if(shut&&S.eyes[c]){const below=(F[y+1]||'')[x];if(!below||!S.eyes[below])col='#101010';else{const up=(F[y-1]||'')[x];col=up&&!S.eyes[up]&&S.col[up]?S.col[up]:'#404040'}}
  g.fillStyle=col;g.fillRect(ox+x*sc,oy+y*sc,sc,sc)}}
const keyOf=s=>s.slot==0?(s.linked?'dogc':'egg'):!s.used?'egg':s.ghost?'ghost':s.stage==0?'egg':s.sp;
// ---- the page
async function load(){try{D=await getj('/api/pets')}catch(e){$('main').innerHTML='<p>Log in to see your pets.</p>';return}
 if(!D.sd){$('main').innerHTML='<p>QuasiPets needs a <b>microSD card</b> in the board: the pets live there.</p>';return}
 for(const s of D.slots)await sprite(keyOf(s));draw()}
function draw(){if(!D)return;
 $('slots').innerHTML=D.slots.map(s=>`<div class="slot${s.slot==CUR?' on':''}" onclick="pick(${s.slot})"><canvas width="48" height="48" id="sc${s.slot}"></canvas>
  <b>${esc(s.slot==0?'DogC':s.used?s.name:'Empty')}</b><small class="${BADST.includes(s.status)?'dot':''}">${esc(s.slot==0?s.status:s.used?s.status:'tap to choose an egg')}</small></div>`).join('');
 const s=D.slots[CUR];let h='';
 if(CUR==0)h=dogcView(s);else if(!s.used)h=eggView(s);else h=petView(s);
 $('main').innerHTML=h;
 $('diary').innerHTML=D.diary.length?D.diary.map(x=>'<div>'+esc(x)+'</div>').join(''):'<div class="mut">Nothing yet.</div>';
 if(!s.used&&CUR)for(const e of D.species)sprite(e.id).then(()=>{const c=$('eg_'+e.id);if(c)paint(c,e.id,0)});
 anim()}
function screenBtn(slot){if(!D.screen)return'';const on=D.lcd==slot;
 return`<div class="btns"><button class="btn${on?' pri':''}" onclick="lcd(${on?-1:slot})">${on?'&#10003; On the board\'s screen':'Show on the board\'s screen'}</button></div>`}
function petView(s){const bars=BARS.filter(b=>s.bars[b[0]]!=null).map(b=>{const v=s.bars[b[0]];return`<div class="br"><span>${b[1]}</span><div class="m"><i style="width:${v}%;background:${v<25?'var(--red)':b[2]}"></i></div></div>`}).join('');
 const can=it=>s.stage==0?false:s.ghost?['play','belly-rub','talk'].includes(it.id):s.asleep?it.id=='wake':it.id!='wake';
 const acts=GROUPS.map(([k,t])=>{const l=D.items.filter(i=>i.kind==k&&(i.id!='litter'||s.mess));return l.length?`<h3>${t}</h3><div class="acts">${l.map(i=>`<button onclick="act('${i.id}')"${can(i)?'':' disabled'}>${esc(i.label)}</button>`).join('')}</div>`:''}).join('');
 return`<div class="view"><canvas id="big" width="192" height="192"></canvas>
  <div class="nm">${esc(s.name)} <button onclick="ren()" title="Rename">&#9998;</button></div>
  <div class="pill${BADST.includes(s.status)?' bad':''}">${esc(s.status)}${s.ghost&&s.cause?' &middot; '+esc(s.cause):''}</div>
  <div class="mut" style="font-size:.8em">${esc(s.spName)}${s.stage==1?' &middot; baby':''}</div></div>
  <div class="bars">${bars}</div>${acts}
  ${s.release?`<div class="btns"><button class="btn dan" onclick="rel()">${s.ghost?'Set the ghost free':'Let it go'}</button></div>`:''}${screenBtn(s.slot)}`}
function eggView(){const free=D.species.filter(e=>!e.taken);
 return`<b>Choose an egg</b><p class="mut" style="font-size:.88em">One of each kind. Every animal has its own character: you'll find out by taking care of it.</p>
 <div class="eggs">${D.species.map(e=>`<div class="egg${e.taken?' tk':''}${EGG==e.id?' on':''}" onclick="${e.taken?'':`EGG='${e.id}';draw()`}"><canvas width="48" height="48" id="eg_${e.id}"></canvas><b>${esc(e.name)}</b></div>`).join('')}</div>
 <div class="field">Name (optional)<input id="pn" maxlength="16" placeholder="e.g. Pixel"></div>
 <div class="btns"><button class="btn pri" onclick="hatch()"${EGG&&free.some(e=>e.id==EGG)?'':' disabled'}>Hatch</button></div>`}
function dogcView(s){
 if(!s.linked)return`<div class="view"><canvas id="big" width="192" height="192"></canvas><div class="nm">DogC</div></div>
  <p>DogC is a little security device that sniffs your network. Pair one with QuasiPC and it comes alive here: guarding, sniffing, checking.</p>
  <div class="btns"><a class="btn pri" href="${esc(D.shop)}" target="_blank" rel="noopener">Get a DogC</a></div>
  ${D.admin&&s.devices.length?`<h3>Already have one?</h3><div class="field">Paired devices<select id="dv">${s.devices.map(d=>`<option>${esc(d)}</option>`).join('')}</select></div>
   <div class="btns"><button class="btn" onclick="dogc($('dv').value)">Make it my DogC</button></div>`:D.admin?'<p class="mut" style="font-size:.85em">Already have one? Pair it first: Settings &gt; Devices on the NAS page.</p>':''}${screenBtn(0)}`;
 return`<div class="view"><canvas id="big" width="192" height="192"></canvas><div class="nm">DogC</div>
  <div class="pill">${esc(s.status)}</div><div class="mut" style="font-size:.85em">${esc(s.linked)}${s.act?' &middot; '+esc(s.act):''}${s.text?' &middot; '+esc(s.text):''}${s.ago>=0?' &middot; '+ago(s.ago):''}</div></div>
  ${screenBtn(0)}${D.admin?`<div class="btns"><button class="btn" onclick="dogc('')">Unlink (another device)</button></div>`:''}`}
const ago=n=>n<60?'just now':n<3600?Math.floor(n/60)+' min ago':Math.floor(n/3600)+' h ago';
// animation: frames, a little bob, closed eyes while sleeping
function anim(){const t=performance.now()-T0;
 for(const s of D.slots){const c=$('sc'+s.slot);if(c)paint(c,keyOf(s),Math.floor(t/600),s.asleep,0)}
 const s=D.slots[CUR],c=$('big');
 if(c&&(CUR==0||s.used))paint(c,keyOf(s),s.stage==0&&CUR?Math.floor(t/400):Math.floor(t/(s.sp=='horse'?200:600)),s.asleep,s.ghost?Math.round(Math.sin(t/400)*6):s.asleep?0:Math.round(Math.abs(Math.sin(t/500))*-4))}
setInterval(()=>{if(D)anim()},150);
function pick(n){CUR=n;EGG='';draw()}
async function act(id){const r=await post('/api/pets/do?slot='+CUR+'&item='+id);if(r!=null)load()}
async function hatch(){if(await post(`/api/pets/hatch?slot=${CUR}&sp=${enc(EGG)}&name=${enc($('pn').value.trim())}`)!=null){EGG='';load()}}
async function ren(){const v=await dlg('Rename','<div class="field">Name<input id="n" maxlength="16" value="'+esc(D.slots[CUR].name)+'"></div>','Save');if(v&&await post('/api/pets/rename?slot='+CUR+'&name='+enc(v.n.trim()))!=null)load()}
async function rel(){const s=D.slots[CUR];if(!await dlg(s.ghost?'Set '+s.name+' free?':'Let '+s.name+' go?','<p class="mut">The place becomes free for a new egg. This can\'t be undone.</p>','Yes'))return;if(await post('/api/pets/release?slot='+CUR)!=null)load()}
async function lcd(n){if(await post('/api/pets/lcd?slot='+n)!=null)load()}
async function dogc(d){if(await post('/api/pets/dogc?dev='+enc(d))!=null)load()}
window.onLogin=load;
shell('QuasiPets').then(load);setInterval(()=>{if(document.visibilityState=='visible')load()},10000);
</script></body></html>)HTML";
#include "gz/pets_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
