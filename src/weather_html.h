// The page of "Weather" (weather.h): the weather now and the next days, the place (searched by
// this phone or computer on Open-Meteo: the board stores only its name and coordinates), what
// the board's screen shows. When the board can't ask by itself (its own hotspot), this page
// asks Open-Meteo with the phone's internet and gives the answer to the board.
// Included by weather.h.
#pragma once

static const char WX_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Weather</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
#xbtn{display:none!important}.top a{color:var(--mut);text-decoration:none;font-size:.9em}
.st{padding:10px 14px;border-radius:12px;background:var(--card);margin:8px 0;font-size:.92em}.st.bad{background:#3a1717;color:#ffb4b4}
.now{background:var(--card);border-radius:16px;padding:16px;margin:10px 0;display:flex;gap:14px;align-items:center}
.now .ic{font-size:3.4em;line-height:1}.now .t{font-size:2.6em;font-weight:700;line-height:1}.now small{color:var(--mut);display:block}
.days{display:grid;grid-template-columns:repeat(4,1fr);gap:6px}.day{background:var(--card);border-radius:12px;padding:10px 4px;text-align:center;font-size:.9em}
.day .ic{font-size:1.7em}.day small{color:var(--mut);display:block}
.res{background:var(--card);border-radius:12px;overflow:hidden;margin-top:8px}.ri{display:flex;justify-content:space-between;align-items:center;gap:10px;padding:9px 12px;border-bottom:1px solid var(--line)}
.ri:last-child{border:0}.ri small{color:var(--mut);display:block}.ri .btn{padding:5px 12px}
.opt{display:flex;gap:10px;align-items:flex-start;padding:6px 0;cursor:pointer}.opt small{display:block;color:var(--mut)}
</style></head>
<body style="--acc:#38bdf8"><div class="wrap">
<div class="top"><a class="home" href="/"><b>&#8592;</b> Home</a></div>
<div id="st"></div>
<div id="now"></div>
<div id="days" class="days"></div>
<div id="plc" class="hide"><h3>&#128205; Place</h3><div class="card">
 <div class="mut" id="cur" style="margin-bottom:8px"></div>
 <div style="display:flex;gap:6px"><input id="q" placeholder="A town or a city (Roma, Milano, London...)" style="flex:1"><button class="btn" onclick="search()">Search</button></div>
 <p class="mut" id="sh" style="font-size:.85em;margin:6px 0">The search is made by this device, on Open-Meteo: it needs internet here.</p>
 <div class="res hide" id="res"></div>
</div></div>
<div id="scrc" class="hide"><h3>&#128250; On the board's screen</h3><div class="card">
 <label class="opt"><input type="radio" name="scr" value="0" onchange="setv('scr',0)"><div><b>Not on the screen</b><small>Only on this page.</small></div></label>
 <label class="opt"><input type="radio" name="scr" value="1" onchange="setv('scr',1)"><div><b>Among the pages</b><small>In the round of the screen (CPU, RAM, the time...): today, tomorrow and the day after, 5 seconds each.</small></div></label>
 <label class="opt"><input type="radio" name="scr" value="2" onchange="setv('scr',2)"><div><b>Always</b><small>The screen shows only the weather, one day after the other (with BTC etc. also "always": one after the other).</small></div></label>
 <label class="opt" id="keepl"><input type="checkbox" id="keep" onchange="setv('keep',this.checked?1:0)"><div>Keep the screen on<small>Otherwise it turns off as set in Settings &gt; Screen &amp; board.</small></div></label>
</div></div>
<div id="setc" class="hide"><h3>&#9881;&#65039; Settings</h3><div class="card">
 <div class="field">Asked every<select id="ev" onchange="setv('ev',this.value)"><option value="0">15 minutes</option><option value="1">30 minutes</option><option value="2">1 hour</option></select></div>
 <div class="field">Temperature in<select id="unit" onchange="setv('unit',this.value)"><option value="0">Celsius (&deg;C)</option><option value="1">Fahrenheit (&deg;F)</option></select></div>
</div></div>
<p class="mut" style="font-size:.8em;margin-top:18px">How it works: on your home Wi-Fi (Network) the board asks by itself, one call to the internet at a time with BTC etc. and the others, and only when it has memory to spare. On its own hotspot the board has no internet: a phone or computer that has the NAS open and internet of its own (mobile data) asks for it and gives it to the board.<br>Weather data by <a href="https://open-meteo.com/" target="_blank" rel="noopener">Open-Meteo.com</a> (CC BY 4.0).</p>
</div>
<script src="/os/app.js?1"></script><script>
let S={},POLL=0,RES=[];
const WD=['Sun','Mon','Tue','Wed','Thu','Fri','Sat'];
function kind(c){return c<0?'c':c==0?'s':c<=2?'p':c==3?'c':c==45||c==48?'f':c>=51&&c<=57?'d':(c>=61&&c<=67)||(c>=80&&c<=82)?'r':(c>=71&&c<=77)||c==85||c==86?'n':c>=95?'t':'c'}
function ic(c,day){return{s:day?'&#9728;&#65039;':'&#127769;',p:day?'&#9925;':'&#9729;&#65039;',c:'&#9729;&#65039;',f:'&#127787;&#65039;',d:'&#127782;&#65039;',r:'&#127783;&#65039;',n:'&#10052;&#65039;',t:'&#9928;&#65039;'}[kind(c)]}
const LB={0:'Clear',1:'Mostly clear',2:'Partly cloudy',3:'Cloudy',45:'Fog',48:'Fog',51:'Drizzle',53:'Drizzle',55:'Drizzle',56:'Freezing drizzle',57:'Freezing drizzle',61:'Light rain',63:'Rain',65:'Heavy rain',66:'Freezing rain',67:'Freezing rain',71:'Light snow',73:'Snow',75:'Heavy snow',77:'Snow grains',80:'Showers',81:'Showers',82:'Heavy showers',85:'Snow showers',86:'Snow showers',95:'Thunderstorm',96:'Storm, hail',99:'Storm, hail'};
const ago=s=>s<60?'just now':s<3600?Math.round(s/60)+' min ago':Math.round(s/3600)+' h ago';
const r0=v=>v==null?'--':Math.round(v);
function draw(){const s=S,u=s.unit?'&deg;F':'&deg;C',n=s.now;
 let st='';
 if(!s.place)st=s.admin?'<div class="st">Choose a place below.</div>':'<div class="st">The master hasn\'t chosen a place yet.</div>';
 else if(!s.online)st='<div class="st">&#128225; The board is on its own hotspot, with no internet: this device gives it the weather while the NAS is open here (it needs internet of its own, e.g. mobile data).</div>';
 if(s.err&&!n)st+='<div class="st bad">&#9888;&#65039; '+esc(s.err)+'</div>';
 if(s.wait)st+='<div class="st">&#9203; '+esc(s.wait)+'</div>';
 $('st').innerHTML=st;
 $('now').innerHTML=n?`<div class="now"><div class="ic">${ic(n.code,n.day)}</div><div style="flex:1"><div class="t">${r0(n.t)}${u}</div><b>${esc(LB[n.code]||'')}</b>
  <small>${esc(s.place)} &middot; feels ${r0(n.feel)}${u}${n.hum>=0?' &middot; humidity '+n.hum+'%':''}${n.wind!=null?' &middot; wind '+r0(n.wind)+' km/h':''}</small>
  <small>updated ${ago(n.ago)}${n.src?' (by a phone)':''}${s.err?' &middot; &#9888;&#65039; '+esc(s.err):''}</small></div></div>`:s.place?'<div class="st">Loading...</div>':'';
 $('days').innerHTML=n?n.d.map((d,i)=>`<div class="day"><b>${i?WD[d.wd]:'Today'}</b><div class="ic">${ic(d.c,1)}</div>${r0(d.hi)}&deg; <small>${r0(d.lo)}&deg;${d.r>=0?' &middot; &#128167;'+d.r+'%':''}</small></div>`).join(''):'';
 ['plc','setc'].forEach(id=>$(id).classList.toggle('hide',!s.admin));$('scrc').classList.toggle('hide',!s.admin||!s.lcd);
 if(s.admin){$('cur').innerHTML=s.place?'Now: <b>'+esc(s.place)+'</b> <span style="font-size:.85em">('+esc(s.la)+', '+esc(s.lo)+')</span>':'No place yet.';
  document.querySelectorAll('input[name=scr]').forEach(r=>r.checked=r.value==s.scr);$('keep').checked=!!s.keep;$('keepl').classList.toggle('hide',s.scr!=2);
  $('ev').value=s.ev;$('unit').value=s.unit}}
async function feed(){try{const w=await getj('/api/wx/need');if(!w.url)return;
 const r=await fetch(w.url);if(!r.ok)return;const t=await r.text();
 await fetch('/api/wx/feed',{method:'POST',body:t});load()}catch(e){}}
async function load(){try{S=await getj('/api/wx')}catch(e){$('now').innerHTML='<div class="st">Log in to see the weather.</div>';return}
 draw();if(S.need)feed();clearTimeout(POLL);POLL=setTimeout(load,S.now?60000:5000)}
async function search(){const q=$('q').value.trim();if(!q)return;$('sh').textContent='Searching...';$('res').classList.add('hide');
 try{const l=(navigator.language||'en').slice(0,2),r=await fetch('https://geocoding-api.open-meteo.com/v1/search?count=8&format=json&language='+enc(l)+'&name='+enc(q));
  const j=await r.json();RES=j.results||[];
  $('sh').textContent=RES.length?'Choose one:':'Nothing found for "'+q+'": try another name.';
  $('res').innerHTML=RES.map((x,i)=>`<div class="ri"><div><b>${esc(x.name)}</b><small>${esc([x.admin1,x.country].filter(Boolean).join(', '))}</small></div><button class="btn" onclick="pick(${i})">Choose</button></div>`).join('');
  $('res').classList.toggle('hide',!RES.length)}
 catch(e){$('sh').textContent='This device can\'t reach Open-Meteo: the search needs internet here (mobile data or a Wi-Fi with internet).'}}
async function pick(i){const x=RES[i],n=x.name+(x.admin1&&x.admin1!=x.name?', '+x.admin1:'');
 if(await post(`/api/wx/set?n=${enc(n.slice(0,60))}&la=${x.latitude.toFixed(4)}&lo=${x.longitude.toFixed(4)}`)!=null){$('res').classList.add('hide');$('q').value='';$('sh').textContent='Saved: the weather comes in a moment.';load()}}
async function setv(k,v){if(await post(`/api/wx/set?${k}=${v}`,1)!=null)load()}
$('q').addEventListener('keydown',e=>{if(e.key=='Enter')search()});
window.onLogin=load;shell('Weather').then(load);
</script></body></html>)HTML";

#include "gz/weather_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
