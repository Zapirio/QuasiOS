// The page of "BTC etc." (market.h): the symbols watched with their candles, the search
// to add more (by category), what the board's screen shows, the alerts and Telegram.
// Included by market.h.
#pragma once

static const char MKT_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>BTC etc.</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
#xbtn{display:none!important}.top a{color:var(--mut);text-decoration:none;font-size:.9em}
.st{padding:10px 14px;border-radius:12px;background:var(--card);margin:8px 0;font-size:.92em}.st.bad{background:#3a1717;color:#ffb4b4}
.sym{background:var(--card);border-radius:14px;padding:12px 14px;margin:10px 0}
.sh{display:flex;justify-content:space-between;align-items:baseline;gap:10px}.sh b{font-size:1.15em}.sh small{color:var(--mut)}
.pr{text-align:right;white-space:nowrap}.pr b{font-size:1.2em;font-variant-numeric:tabular-nums}.up{color:#4ade80}.dn{color:#f87171}
canvas{width:100%;height:80px;display:block;margin-top:8px}
.tools{display:flex;gap:6px;justify-content:flex-end;margin-top:6px}.tools button{padding:4px 10px;font-size:.85em}
.chips{display:flex;gap:6px;flex-wrap:wrap;margin:8px 0}.chip{border:1px solid var(--line);background:none;color:var(--txt);border-radius:16px;padding:5px 12px;font-size:.88em;cursor:pointer}
.chip.on{background:var(--acc);border-color:var(--acc);color:#111}
.res{background:var(--card);border-radius:12px;overflow:hidden}.ri{display:flex;justify-content:space-between;align-items:center;gap:10px;padding:9px 12px;border-bottom:1px solid var(--line)}
.ri:last-child{border:0}.ri small{color:var(--mut);display:block}.ri .btn{padding:5px 12px}
.opt{display:flex;gap:10px;align-items:flex-start;padding:6px 0;cursor:pointer}.opt small{display:block;color:var(--mut)}
.al{font-size:.85em;color:var(--mut)}.al b{color:var(--txt)}
.hist div{padding:6px 0;border-bottom:1px solid var(--line);font-size:.88em}.hist div:last-child{border:0}
ol{padding-left:20px;margin:6px 0}ol li{margin:4px 0}
</style></head>
<body style="--acc:#f7931a"><div class="wrap">
<div class="top"><a class="home" href="/"><b>&#8592;</b> Home</a></div>
<div id="st"></div>
<div id="list"></div>
<div id="add" class="hide"><h3>&#10133; Add</h3>
 <div class="chips" id="cats"></div>
 <div style="display:flex;gap:6px"><input id="q" placeholder="Search: a name or a symbol (Apple, ETH, gold...)" style="flex:1"><button class="btn" onclick="search()">Search</button></div>
 <p class="mut" id="sh" style="font-size:.85em;margin:6px 0"></p>
 <div class="res" id="res"></div>
</div>
<div id="scrc" class="hide"><h3>&#128250; On the board's screen</h3><div class="card">
 <label class="opt"><input type="radio" name="scr" value="0" onchange="setv('scr',0)"><div><b>Not on the screen</b><small>Only on this page (and the alerts).</small></div></label>
 <label class="opt"><input type="radio" name="scr" value="1" onchange="setv('scr',1)"><div><b>Among the pages</b><small>One more page in the round of the screen (CPU, RAM, the time...), one symbol after the other.</small></div></label>
 <label class="opt"><input type="radio" name="scr" value="2" onchange="setv('scr',2)"><div><b>Always</b><small>The screen shows only the prices, one symbol every 5 seconds.</small></div></label>
 <label class="opt" id="keepl"><input type="checkbox" id="keep" onchange="setv('keep',this.checked?1:0)"><div>Keep the screen on<small>Otherwise it turns off as set in Settings &gt; Screen &amp; board.</small></div></label>
</div></div>
<div id="setc" class="hide"><h3>&#9881;&#65039; Chart and refresh</h3><div class="card">
 <div class="field">Candles<select id="iv" onchange="setv('iv',this.value)"><option value="0">15 minutes (the last 6 hours)</option><option value="1">1 hour (the last 24 hours)</option><option value="2">1 day (the last 24 days)</option></select></div>
 <div class="field">Prices asked every<select id="ev" onchange="setv('ev',this.value)"><option value="0">1 minute</option><option value="1">2 minutes</option><option value="2">5 minutes</option><option value="3">15 minutes</option></select></div>
</div></div>
<div id="tgc" class="hide"><h3>&#128276; Alerts on Telegram</h3><div class="card" id="tg"></div></div>
<div id="hc" class="hide"><h3>&#128340; Last alerts</h3><div class="card hist" id="hist"></div></div>
<p class="mut" style="font-size:.8em;margin-top:18px">Prices from Yahoo Finance, asked by the board itself: for information only, not for trading. Stocks and indices can be 15-20 minutes late, and move only while their market is open.</p>
</div>
<script src="/os/app.js?1"></script><script>
let S={},CAT='all',RES=[],POLL=0,BUSY=0;
const CATS=[['all','All'],['CRYPTOCURRENCY','Crypto'],['EQUITY','Stocks'],['ETF','ETF'],['INDEX','Indices'],['CURRENCY','Currencies'],['FUTURE','Commodities']];
const POP={CRYPTOCURRENCY:[['BTC-USD','Bitcoin (USD)'],['BTC-EUR','Bitcoin (EUR)'],['ETH-USD','Ethereum'],['SOL-USD','Solana'],['XRP-USD','XRP'],['DOGE-USD','Dogecoin']],
 EQUITY:[['AAPL','Apple'],['MSFT','Microsoft'],['NVDA','NVIDIA'],['TSLA','Tesla'],['AMZN','Amazon'],['RACE.MI','Ferrari'],['ENI.MI','Eni'],['ISP.MI','Intesa Sanpaolo']],
 ETF:[['SPY','SPDR S&P 500'],['QQQ','Invesco QQQ'],['SWDA.MI','iShares Core MSCI World'],['VWCE.DE','Vanguard FTSE All-World']],
 INDEX:[['^GSPC','S&P 500'],['^IXIC','Nasdaq'],['^DJI','Dow Jones'],['FTSEMIB.MI','FTSE MIB'],['^STOXX50E','Euro Stoxx 50'],['^GDAXI','DAX']],
 CURRENCY:[['EURUSD=X','EUR / USD'],['GBPUSD=X','GBP / USD'],['USDJPY=X','USD / JPY'],['EURCHF=X','EUR / CHF']],
 FUTURE:[['GC=F','Gold'],['SI=F','Silver'],['CL=F','Crude oil'],['NG=F','Natural gas']]};
const TYPE={CRYPTOCURRENCY:'Crypto',EQUITY:'Stock',ETF:'ETF',INDEX:'Index',CURRENCY:'Currency',FUTURE:'Commodity',MUTUALFUND:'Fund'};
const ago=s=>s<0?'':s<60?'just now':s<3600?Math.round(s/60)+' min ago':Math.round(s/3600)+' h ago';
function money(v){const a=Math.abs(v),d=a>=1000?2:a>=1?2:a>=0.01?4:8;return v.toLocaleString('en-US',{minimumFractionDigits:d,maximumFractionDigits:d})}
function alerts(x){const a=[];if(x.a[0]>0)a.push('above <b>'+money(x.a[0])+'</b>');if(x.a[1]>0)a.push('below <b>'+money(x.a[1])+'</b>');if(x.a[2]>0)a.push('moves <b>'+x.a[2]+'%</b>');
 return a.length?'<div class="al">&#128276; Alert when '+a.join(', ')+'</div>':''}
function draw(){const s=S;
 let st='';if(!s.online)st='<div class="st bad">&#128225; The board is not on a Wi-Fi with internet: prices need it. Put it on your home Wi-Fi (NAS &gt; Settings &gt; Wi-Fi).</div>';
 $('st').innerHTML=st;
 $('list').innerHTML=s.list.length?s.list.map((x,i)=>`<div class="sym"><div class="sh"><div><b>${esc(x.l)}</b> <small>${esc(x.s)}${x.t?' &middot; '+esc(TYPE[x.t]||x.t):''}</small><small style="display:block">${esc(x.n)}</small></div>
  <div class="pr">${x.ago>=0?`<b>${money(x.p)}</b> <small>${esc(x.c)}</small><div class="${x.chg>=0?'up':'dn'}">${x.chg>=0?'+':''}${x.chg.toFixed(2)}% <small>${esc(s.win)}</small></div>`:`<small>${x.err?esc(x.err):s.online?'loading...':''}</small>`}</div></div>
  ${x.k.length?`<canvas id="cv${i}"></canvas>`:''}${alerts(x)}${x.ago>=0?`<div class="al" style="text-align:right">${x.err?'&#9888;&#65039; '+esc(x.err)+' &middot; ':''}updated ${ago(x.ago)}</div>`:''}
  ${s.admin?`<div class="tools"><button class="btn" onclick="edit(${i})">&#128276; Alerts, name</button><button class="btn" onclick="mv(${i},-1)" ${i?'':'disabled'}>&#8593;</button><button class="btn" onclick="mv(${i},1)" ${i<s.list.length-1?'':'disabled'}>&#8595;</button><button class="btn" onclick="del(${i})">&#10005;</button></div>`:''}</div>`).join('')
  :'<div class="st">Nothing watched yet'+(s.admin?': add something below.':'.')+'</div>';
 s.list.forEach((x,i)=>{const c=$('cv'+i);if(c)candles(c,x.k)});
 $('add').classList.toggle('hide',!s.admin);
 if(s.admin)drawAdd();
 $('scrc').classList.toggle('hide',!s.admin||!s.lcd);$('setc').classList.toggle('hide',!s.admin);$('tgc').classList.toggle('hide',!s.admin);
 if(s.admin){document.querySelectorAll('input[name=scr]').forEach(r=>r.checked=r.value==s.scr);$('keep').checked=!!s.keep;$('keepl').classList.toggle('hide',s.scr!=2);
  $('iv').value=s.iv;$('ev').value=s.ev;drawTg()}
 $('hc').classList.toggle('hide',!s.hist.length);$('hist').innerHTML=s.hist.map(h=>`<div>${esc(h.t)} <span class="mut">&middot; ${ago(h.ago)}</span></div>`).join('')}
function candles(c,k){const r=window.devicePixelRatio||1,w=c.clientWidth,h=c.clientHeight;c.width=w*r;c.height=h*r;const g=c.getContext('2d');g.scale(r,r);
 let lo=Infinity,hi=-Infinity;k.forEach(x=>{lo=Math.min(lo,x[2]);hi=Math.max(hi,x[1])});if(hi<=lo)hi=lo+1;
 const st=w/k.length,Y=v=>2+(h-4)*(1-(v-lo)/(hi-lo)),bw=Math.max(1,st*.65);
 k.forEach((x,i)=>{const up=x[3]>=x[0],cx=i*st+st/2;g.strokeStyle=g.fillStyle=up?'#4ade80':'#f87171';g.lineWidth=1;
  g.beginPath();g.moveTo(cx,Y(x[1]));g.lineTo(cx,Y(x[2]));g.stroke();const a=Y(Math.max(x[0],x[3])),b=Y(Math.min(x[0],x[3]));g.fillRect(cx-bw/2,a,bw,Math.max(1,b-a))})}
function drawAdd(){const s=S;$('cats').innerHTML=CATS.map(([k,n])=>`<button class="chip ${CAT==k?'on':''}" onclick="cat('${k}')">${n}</button>`).join('');
 const full=s.list.length>=s.max,have=new Set(s.list.map(x=>x.s)),q=s.search||{};
 let rows=[],hint='';
 if(q.st==1)hint='Searching "'+esc(q.q)+'"...';
 else if(q.st==3)hint='&#9888;&#65039; '+esc(q.err);
 else if(q.st==2&&RES.length){rows=RES.filter(x=>CAT=='all'||x.t==CAT||(CAT=='ETF'&&x.t=='MUTUALFUND'));hint=rows.length?'Results for "'+esc(q.q)+'"':'No '+(CATS.find(c=>c[0]==CAT)||[0,''])[1].toLowerCase()+' for "'+esc(q.q)+'": try All, or other words.'}
 else{rows=(CAT=='all'?Object.entries(POP).map(([t,l])=>l.slice(0,2).map(p=>({s:p[0],n:p[1],t}))).flat():(POP[CAT]||[]).map(p=>({s:p[0],n:p[1],t:CAT})));hint='Popular: or search above.'}
 if(full)hint='The list is full ('+s.max+'): remove one to add another.';
 $('sh').innerHTML=hint;
 $('res').innerHTML=rows.map(x=>`<div class="ri"><div><b>${esc(x.s)}</b> <span class="mut" style="font-size:.85em">${esc(TYPE[x.t]||x.t||'')}${x.x?' &middot; '+esc(x.x):''}</span><small>${esc(x.n)}</small></div>
  ${have.has(x.s)?'<span class="mut" style="font-size:.85em">added</span>':`<button class="btn" ${full?'disabled':''} onclick="add(${esc(JSON.stringify(x.s))},${esc(JSON.stringify(x.n||''))},${esc(JSON.stringify(x.t||''))})">Add</button>`}</div>`).join('')}
function drawTg(){const t=S.tg||{},ok=t.tok&&t.chat;
 $('tg').innerHTML=`<p class="mut" style="margin-top:0">The board sends the alerts to you with a Telegram bot of your own (free, 2 minutes):</p><ol>
 <li>In Telegram, open <b>@BotFather</b>, send <code>/newbot</code>, choose a name: it answers with a <b>token</b>. Paste it here:
  <div style="display:flex;gap:6px;margin:6px 0"><input id="tok" placeholder="${t.tok?esc(t.tok)+' (saved: paste a new one to change it)':'123456789:AA...'}" style="flex:1" autocomplete="off"><button class="btn" onclick="saveTok()">Save</button></div></li>
 <li>Open your new bot in Telegram and send it any message (e.g. hello), then <button class="btn" onclick="tgFind()" ${t.tok?'':'disabled'}>Find my chat</button>
  ${t.chat?`<div class="mut" style="font-size:.85em;margin-top:4px">Chat: <b>${esc(t.name||t.chat)}</b></div>`:''}</li>
 <li><button class="btn" onclick="tgTest()" ${ok?'':'disabled'}>Send a test</button></li></ol>
 <label class="opt"><input type="checkbox" ${t.on?'checked':''} ${ok?'':'disabled'} onchange="tgOn(this.checked)"><div><b>Send the alerts to Telegram</b><small>Set the alerts of each symbol with its &#128276; button.</small></div></label>
 ${t.msg?`<div class="st">${esc(t.msg)}</div>`:''}${t.tok?'<div class="btns"><button class="btn" onclick="tgForget()">Forget the bot</button></div>':''}`}
async function load(){try{S=await getj('/api/btc')}catch(e){$('list').innerHTML='<div class="st">Log in to see the prices.</div>';return}
 if(S.search&&S.search.st==2)RES=S.search.res;if(!BUSY)draw();clearTimeout(POLL);
 POLL=setTimeout(load,(S.search&&S.search.st==1)||(S.tg&&S.tg.busy)?700:5000)}
function cat(k){CAT=k;drawAdd()}
async function search(){const q=$('q').value.trim();if(!q)return;RES=[];if(await post('/api/btc/search?q='+enc(q),1)!=null)load()}
async function add(s,n,t){if(await post(`/api/btc/add?s=${enc(s)}&n=${enc(n)}&t=${enc(t)}`)!=null)load()}
async function del(i){const x=S.list[i];if(await dlg('Remove '+x.l+'?','<p class="mut">'+esc(x.s)+' and its alerts leave the list.</p>','Remove')&&await post('/api/btc/del?s='+enc(x.s))!=null)load()}
async function mv(i,d){if(await post(`/api/btc/move?s=${enc(S.list[i].s)}&d=${d}`,1)!=null)load()}
async function edit(i){const x=S.list[i],v=n=>n>0?n:'';BUSY=1;
 const r=await dlg(x.l+' ('+x.s+')',`<div class="field">Name on the screen (up to 7 letters)<input id="l" maxlength="7" value="${esc(x.l)}"></div>
  <p class="mut" style="font-size:.85em">Alerts (empty = none). Each one comes once when crossed, and again only after the price went back.${x.ago>=0?' Now: '+money(x.p)+' '+esc(x.c)+'.':''}</p>
  <div class="field">When the price goes above (${esc(x.c||'')})<input id="above" inputmode="decimal" value="${v(x.a[0])}"></div>
  <div class="field">When the price goes below (${esc(x.c||'')})<input id="below" inputmode="decimal" value="${v(x.a[1])}"></div>
  <div class="field">When it moves up or down by this % in ${esc(S.win)}<input id="pct" inputmode="decimal" value="${v(x.a[2])}"></div>`,'Save');BUSY=0;
 if(!r)return draw();const n=t=>String(t).replace(',','.').trim()||'0';
 if(await post(`/api/btc/edit?s=${enc(x.s)}&l=${enc(r.l)}&above=${enc(n(r.above))}&below=${enc(n(r.below))}&pct=${enc(n(r.pct))}`)!=null)load()}
async function setv(k,v){if(await post(`/api/btc/set?${k}=${v}`,1)!=null)load()}
async function saveTok(){const t=$('tok').value.trim();if(!t)return toast('Paste the token first',1);if(await post('/api/btc/tg?t='+enc(t))!=null){$('tok').value='';load()}}
async function tgFind(){if(await post('/api/btc/tgfind',1)!=null)load()}
async function tgTest(){if(await post('/api/btc/tgtest',1)!=null)load()}
async function tgOn(on){if(await post('/api/btc/tg?on='+(on?1:0))!=null)load()}
async function tgForget(){if(await dlg('Forget the bot?','<p class="mut">The board stops sending alerts to Telegram and forgets the token.</p>','Forget')&&await post('/api/btc/tg?forget=1')!=null)load()}
$('q').addEventListener('keydown',e=>{if(e.key=='Enter')search()});
window.onLogin=load;shell('BTC etc.').then(load);
</script></body></html>)HTML";

#include "gz/market_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
