// The page of "Traffic" (traffic.h): how long the routes take now, and for the master the TomTom
// key, the routes (the places are searched by this phone or computer on OpenStreetMap's
// Nominatim, or pasted as coordinates: the board stores only names and coordinates), the hours,
// the screen. When the board can't ask by itself (its own hotspot), the master's page asks TomTom
// with the phone's internet and gives the answer to the board.
// Included by traffic.h.
#pragma once

static const char TRF_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Traffic</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
#xbtn{display:none!important}.top a{color:var(--mut);text-decoration:none;font-size:.9em}
.st{padding:10px 14px;border-radius:12px;background:var(--card);margin:8px 0;font-size:.92em}.st.bad{background:#3a1717;color:#ffb4b4}
.rt{background:var(--card);border-radius:16px;padding:14px 16px;margin:10px 0}.rt .m{font-size:2.6em;font-weight:700;line-height:1.1}
.rt small{color:var(--mut);display:block}.g{color:#28d26e}.o{color:#faaa28}.r{color:#f04646}
.res{background:var(--card);border-radius:12px;overflow:hidden;margin-top:6px}.ri{display:flex;justify-content:space-between;align-items:center;gap:10px;padding:8px 12px;border-bottom:1px solid var(--line)}
.ri:last-child{border:0}.ri small{color:var(--mut);display:block}.ri .btn{padding:5px 12px}
.opt{display:flex;gap:10px;align-items:flex-start;padding:6px 0;cursor:pointer}.opt small{display:block;color:var(--mut)}
.days label{display:inline-flex;gap:4px;align-items:center;margin:0 10px 6px 0}.row{display:flex;gap:6px;align-items:center}
.ed{border-top:1px solid var(--line);padding-top:10px;margin-top:10px}
</style></head>
<body style="--acc:#f59e0b"><div class="wrap">
<div class="top"><a class="home" href="/"><b>&#8592;</b> Home</a></div>
<div id="st"></div>
<div id="rts"></div>
<div id="adm" class="hide">
<h3>&#128273; TomTom key</h3><div class="card">
 <p class="mut" style="font-size:.88em;margin-top:0">The times with the traffic come from TomTom. You need a free key: make an account on <a href="https://developer.tomtom.com/" target="_blank" rel="noopener">developer.tomtom.com</a>, then in your Dashboard copy the key under "Keys" (2,500 calls a day free, no card).</p>
 <div class="mut" id="kcur" style="margin-bottom:6px"></div>
 <div class="row"><input id="key" placeholder="Paste the key here" autocomplete="off" style="flex:1"><button class="btn" onclick="saveKey()">Save</button></div>
</div>
<h3>&#128739;&#65039; Routes</h3><div class="card">
 <div id="rl"></div>
 <button class="btn" id="addb" onclick="edit(-1)">+ Add a route</button>
 <div id="ed" class="ed hide">
  <div class="field">Name<input id="en" maxlength="24" placeholder="Home > Work"></div>
  <div id="pf"></div><div id="pt"></div>
  <div class="row" style="margin-top:8px"><button class="btn" onclick="saveRoute()">Save the route</button><button class="btn" style="background:var(--line)" onclick="$('ed').classList.add('hide')">Cancel</button></div>
 </div>
</div>
<h3>&#128336; When</h3><div class="card">
 <p class="mut" style="font-size:.88em;margin-top:0">Only in these days and hours the board asks and shows the times: outside them it does nothing.</p>
 <div class="days" id="days"></div>
 <div class="row">From <input type="time" id="t0" style="width:auto"> to <input type="time" id="t1" style="width:auto"> <button class="btn" onclick="saveWin()">Save</button></div>
 <div class="field">Every<select id="ev" onchange="setv('ev',this.value)"><option value="0">5 minutes</option><option value="1">10 minutes</option><option value="2">15 minutes</option></select></div>
 <p class="mut" id="calls" style="font-size:.85em;margin:4px 0 0"></p>
</div>
<div id="scrc" class="hide"><h3>&#128250; On the board's screen</h3><div class="card">
 <label class="opt"><input type="radio" name="scr" value="0" onchange="setv('scr',0)"><div><b>Not on the screen</b><small>Only on this page.</small></div></label>
 <label class="opt"><input type="radio" name="scr" value="1" onchange="setv('scr',1)"><div><b>Among the pages</b><small>One more page in the round of the screen, in the hours chosen.</small></div></label>
 <label class="opt"><input type="radio" name="scr" value="2" onchange="setv('scr',2)"><div><b>Always</b><small>In the hours chosen the screen shows only the routes (with BTC etc. or Weather also "always": one after the other).</small></div></label>
 <label class="opt" id="keepl"><input type="checkbox" id="keep" onchange="setv('keep',this.checked?1:0)"><div>Keep the screen on<small>In the hours chosen. Otherwise it turns off as set in Settings &gt; Screen &amp; board.</small></div></label>
</div></div>
</div>
<p class="mut" style="font-size:.8em;margin-top:18px">How it works: on your home Wi-Fi (Network) the board asks by itself, one call to the internet at a time with the other apps, and only when it has memory to spare. On its own hotspot it has no internet: the master's phone or computer with this page open and internet of its own (mobile data) asks for it. The places are searched by this device on OpenStreetMap (&copy; OpenStreetMap contributors). Traffic data by TomTom.</p>
</div>
<script src="/os/app.js?1"></script><script>
let S={},POLL=0,E={i:-1,f:null,t:null},RES={};
const WD=['Sun','Mon','Tue','Wed','Thu','Fri','Sat'],EV=[5,10,15];
const hm=m=>String(m/60|0).padStart(2,'0')+':'+String(m%60).padStart(2,'0'),mins=v=>{const[a,b]=(v||'0:0').split(':');return(+a)*60+(+b)};
const ago=s=>s<60?'just now':s<3600?Math.round(s/60)+' min ago':Math.round(s/3600)+' h ago';
function card(r){if(r.min==null)return`<div class="rt"><b>${esc(r.n)}</b><small>${esc(r.f)} &#8594; ${esc(r.t)}</small>${r.err?'<div class="st bad">&#9888;&#65039; '+esc(r.err)+'</div>':S.win?'<small>Loading...</small>':''}</div>`;
 const lost=r.min-r.norm,q=r.norm?lost/r.norm:0,c=lost<=2||q<.1?'g':q<.3?'o':'r',at=new Date(Date.now()+r.min*60000);
 return`<div class="rt"><b>${esc(r.n)}</b><div class="m ${c}">${r.min} min</div>
  <div class="${lost>0?c:'g'}">${lost>0?'+'+lost+' min of traffic':'No traffic'}</div>
  <small>Arrive at ${at.toTimeString().slice(0,5)} &middot; ${r.km} km &middot; ${esc(r.f)} &#8594; ${esc(r.t)}</small>
  <small>updated ${ago(r.ago)}${r.err?' &middot; &#9888;&#65039; '+esc(r.err):''}</small></div>`}
function draw(){const s=S;let st='';
 if(!s.routes.length)st=s.admin?'<div class="st">Add a route below (and the TomTom key).</div>':'<div class="st">The master hasn\'t added routes yet.</div>';
 else if(s.admin&&!s.hasKey)st='<div class="st">Paste the TomTom key below.</div>';
 else if(!s.clock)st='<div class="st">The board doesn\'t know the time yet: it asks only in the hours chosen.</div>';
 else if(!s.win)st='<div class="st">&#128564; Outside the hours chosen ('+esc(dayText(s.days))+', '+(s.t0==s.t1?'all day':hm(s.t0)+'-'+hm(s.t1))+'): nothing is asked now.</div>';
 else if(!s.online)st='<div class="st">&#128225; The board is on its own hotspot, with no internet: '+(s.admin?'this device asks for it while this page is open (it needs internet of its own, e.g. mobile data).':'the master\'s phone with the Traffic page open gives it.')+'</div>';
 if(s.wait&&s.win&&s.online)st+='<div class="st">&#9203; '+esc(s.wait)+'</div>';
 $('st').innerHTML=st;$('rts').innerHTML=s.routes.map(card).join('');
 $('adm').classList.toggle('hide',!s.admin);$('scrc').classList.toggle('hide',!s.lcd);if(!s.admin)return;
 $('kcur').innerHTML=s.key?'Now: <b>'+esc(s.key)+'</b> (paste a new one to change it)':'No key yet.';
 $('rl').innerHTML=s.routes.map((r,i)=>`<div class="ri"><div><b>${esc(r.n)}</b><small>${esc(r.f)} &#8594; ${esc(r.t)}</small></div><div class="row"><button class="btn" onclick="edit(${i})">Edit</button><button class="btn" style="background:var(--line)" onclick="del(${i})">&#10005;</button></div></div>`).join('');
 $('addb').classList.toggle('hide',s.routes.length>=s.max);
 if(!$('days').children.length)$('days').innerHTML=[1,2,3,4,5,6,0].map(d=>`<label><input type="checkbox" value="${d}" onchange="saveWin()">${WD[d]}</label>`).join('');
 $('days').querySelectorAll('input').forEach(c=>c.checked=!!(s.days&1<<c.value));
 if(document.activeElement!=$('t0'))$('t0').value=hm(s.t0);if(document.activeElement!=$('t1'))$('t1').value=hm(s.t1);$('ev').value=s.ev;
 const w=s.t0==s.t1?1440:(s.t1-s.t0+1440)%1440,n=Math.max(1,s.routes.length)*Math.ceil(w/EV[s.ev]);
 $('calls').textContent='About '+n+' calls to TomTom on each day chosen (free up to 2,500 a day).';
 document.querySelectorAll('input[name=scr]').forEach(r=>r.checked=r.value==s.scr);$('keep').checked=!!s.keep;$('keepl').classList.toggle('hide',s.scr!=2)}
function dayText(m){const a=[1,2,3,4,5,6,0].filter(d=>m&1<<d);return a.length==7?'every day':m==62?'Mon-Fri':a.map(d=>WD[d]).join(' ')||'no day'}
function picker(w,lab){const p=E[w];$('p'+w).innerHTML=`<div class="field">${lab}<div class="row"><input id="q${w}" placeholder="An address, a place, or lat, lon" style="flex:1" value="${p?esc(p.n):''}"><button class="btn" onclick="find('${w}')">Search</button></div></div>
 <div class="mut" id="h${w}" style="font-size:.85em">${p?'&#10003; '+esc(p.n)+' ('+p.la+', '+p.lo+')':''}</div><div class="res hide" id="r${w}"></div>`;
 $('q'+w).onkeydown=e=>{if(e.key=='Enter')find(w)}}
function edit(i){const r=S.routes[i];E={i,f:r?{n:r.f,la:r.a1,lo:r.o1}:null,t:r?{n:r.t,la:r.a2,lo:r.o2}:null};$('en').value=r?r.n:'';
 picker('f','From');picker('t','To');$('ed').classList.remove('hide');$('en').focus()}
async function find(w){const q=$('q'+w).value.trim(),h=$('h'+w),rs=$('r'+w);if(!q)return;
 const c=q.match(/^\s*(-?\d{1,2}(?:\.\d+)?)\s*[,;\s]\s*(-?\d{1,3}(?:\.\d+)?)\s*$/);
 if(c){E[w]={n:q,la:(+c[1]).toFixed(5),lo:(+c[2]).toFixed(5)};h.innerHTML='&#10003; Coordinates';rs.classList.add('hide');return}
 h.textContent='Searching...';rs.classList.add('hide');
 try{const r=await fetch('https://nominatim.openstreetmap.org/search?format=jsonv2&limit=5&accept-language='+enc((navigator.language||'en').slice(0,2))+'&q='+enc(q));RES[w]=await r.json();
  h.textContent=RES[w].length?'Choose one:':'Nothing found: try with the town (e.g. "Via Roma 1, Milano") or paste "lat, lon".';
  rs.innerHTML=RES[w].map((x,i)=>{const p=x.display_name.split(', ');return`<div class="ri"><div><b>${esc(p.slice(0,2).join(', '))}</b><small>${esc(p.slice(2,5).join(', '))}</small></div><button class="btn" onclick="choose('${w}',${i})">Choose</button></div>`}).join('');
  rs.classList.toggle('hide',!RES[w].length)}
 catch(e){h.textContent='This device can\'t reach OpenStreetMap: the search needs internet here. You can paste "lat, lon" (from a map app).'}}
function choose(w,i){const x=RES[w][i],n=x.display_name.split(', ').slice(0,2).join(', ');E[w]={n,la:(+x.lat).toFixed(5),lo:(+x.lon).toFixed(5)};
 $('q'+w).value=n;$('h'+w).innerHTML='&#10003; '+esc(n);$('r'+w).classList.add('hide')}
async function saveRoute(){const n=$('en').value.trim();if(!n)return toast('Give the route a name');if(!E.f||!E.t)return toast('Search and choose where it starts and where it ends');
 const q=`i=${E.i}&n=${enc(n)}&a1=${E.f.la}&o1=${E.f.lo}&f=${enc(E.f.n.slice(0,60))}&a2=${E.t.la}&o2=${E.t.lo}&t=${enc(E.t.n.slice(0,60))}`;
 if(await post('/api/trf/route?'+q)!=null){$('ed').classList.add('hide');load()}}
async function del(i){if(confirm('Remove "'+S.routes[i].n+'"?')&&await post('/api/trf/route?del=1&i='+i)!=null)load()}
async function saveKey(){const k=$('key').value.trim();if(!k)return;if(await post('/api/trf/set?k='+enc(k))!=null){$('key').value='';load()}}
async function saveWin(){let d=0;$('days').querySelectorAll('input').forEach(c=>{if(c.checked)d|=1<<c.value});
 if(await post(`/api/trf/set?days=${d}&t0=${mins($('t0').value)}&t1=${mins($('t1').value)}`,1)!=null)load()}
async function setv(k,v){if(await post(`/api/trf/set?${k}=${v}`,1)!=null)load()}
async function feed(){try{const w=await getj('/api/trf/need');if(!w.url)return;
 const r=await fetch(w.url);const t=await r.text();if(!r.ok)return;
 await fetch('/api/trf/feed?i='+w.i,{method:'POST',body:t});load()}catch(e){}}
async function load(){try{S=await getj('/api/trf')}catch(e){$('rts').innerHTML='<div class="st">Log in to see the routes.</div>';return}
 draw();if(S.need)feed();clearTimeout(POLL);POLL=setTimeout(load,S.win?30000:60000)}
window.onLogin=load;shell('Traffic').then(load);
</script></body></html>)HTML";

#include "gz/traffic_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
