// The page of "Notifications" (notify.h), for the master: the last notifications, the sources
// (each one its secret link, and how to set up a phone, a computer, a board), the screen.
// Included by notify.h.
#pragma once

static const char NTF_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Notifications</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
#xbtn{display:none!important}.top a{color:var(--mut);text-decoration:none;font-size:.9em}
.st{padding:10px 14px;border-radius:12px;background:var(--card);margin:8px 0;font-size:.92em}
.nt{background:var(--card);border-radius:14px;padding:10px 14px;margin:8px 0;border-left:4px solid var(--c)}.nt.new{box-shadow:0 0 0 1px var(--acc)}
.nt small{color:var(--mut);display:block}.nt p{margin:4px 0 0;white-space:pre-wrap;word-break:break-word}
.ri{padding:10px 0;border-bottom:1px solid var(--line)}.ri:last-child{border:0}.ri code{display:block;word-break:break-all;font-size:.8em;background:var(--bg);padding:6px 8px;border-radius:8px;margin:6px 0}
.row{display:flex;gap:6px;align-items:center;flex-wrap:wrap}.opt{display:flex;gap:10px;align-items:flex-start;padding:6px 0;cursor:pointer}.opt small{display:block;color:var(--mut)}
details{margin:6px 0}summary{cursor:pointer;font-weight:600;padding:4px 0}ol{padding-left:20px;margin:6px 0}li{margin:3px 0}
</style></head>
<body style="--acc:#a855f7"><div class="wrap">
<div class="top"><a class="home" href="/"><b>&#8592;</b> Home</a></div>
<div id="lo" class="hide st">Only the master sees the notifications: log in as the master.</div>
<div id="all" class="hide">
<div class="row" style="justify-content:space-between"><h3 style="margin:8px 0">&#128276; Last notifications</h3><button class="btn" style="background:var(--line)" onclick="clr()">Clear</button></div>
<div id="nl"></div>
<h3>&#128279; Who sends them</h3><div class="card">
 <p class="mut" style="font-size:.88em;margin-top:0">Each phone or app gets its own secret link: whoever has it can put notifications on the board, so keep it to yourself. Remove it, or make a new one, and the old link stops working.</p>
 <div id="sl"></div>
 <div class="row" id="addr" style="margin-top:8px"><input id="sn" maxlength="24" placeholder="A name: My phone, Work PC..." style="flex:1"><button class="btn pri" onclick="add()">Add</button></div>
</div>
<h3>&#10067; How to set it up</h3><div class="card">
 <details><summary>Android phone (MacroDroid)</summary><ol>
  <li>Add a source above and copy its link.</li>
  <li>Install <b>MacroDroid</b> (Play Store, free) and make a new macro.</li>
  <li>Trigger: <b>Notification &gt; Notification received</b>, choose the apps (or all of them), and give MacroDroid access to the notifications when it asks.</li>
  <li>Action: <b>Connectivity &gt; HTTP request</b>, method <b>POST</b>, the link as the address. In the body (or as query parameters) put <code>app</code>, <code>title</code> and <code>text</code>, filled with the "..." button (magic text): the app's name, the notification's title, its text.</li>
  <li>The phone must be on the same Wi-Fi as the board (or on the board's hotspot). Tasker, Automate and other apps that can call an address work the same way.</li>
 </ol></details>
 <details><summary>iPhone (Shortcuts)</summary><p class="mut" style="font-size:.9em">iOS doesn't let apps read the other apps' notifications. Shortcuts' automations can still send some news: e.g. <b>Message</b> (when a message arrives from someone), <b>Email</b>, <b>Battery level</b>, <b>Arrive / leave</b>. As their action choose <b>Get contents of URL</b> with the link and <code>?title=...&amp;text=...</code></p></details>
 <details><summary>Computer, script, any app</summary><p class="mut" style="font-size:.9em">A call to the link, GET or POST, with <code>app</code>, <code>title</code>, <code>text</code>:</p><code id="ex"></code><p class="mut" style="font-size:.9em">Or POST the text as the body: the first line is the title. Paired boards and computers (ESP Server) send with their key: <code>POST /dev/notify?app=..&amp;title=..&amp;text=..</code> (they need the Send permission), no link needed.</p></details>
</div>
<div id="scrc" class="hide"><h3>&#128250; On the board's screen</h3><div class="card">
 <label class="opt"><input type="checkbox" id="scr" onchange="setv('scr',this.checked?1:0)"><div><b>Show them on the screen</b><small>A card for some seconds while the NAS shows its pages (not over a video). They are kept on this page anyway.</small></div></label>
 <div class="field">For<select id="sec" onchange="setv('sec',this.value)"><option value="0">5 seconds</option><option value="1">10 seconds</option><option value="2">20 seconds</option><option value="3">1 minute</option></select></div>
 <div class="field">What it shows<select id="priv" onchange="setv('priv',this.value)"><option value="0">Everything: who, app, title, text</option><option value="1">Who, app and title (no text)</option><option value="2">Only "new notification" and who</option></select></div>
 <label class="opt"><input type="checkbox" id="qon" onchange="setv('qon',this.checked?1:0)"><div><b>Quiet hours</b><small>Not on the screen in these hours (they are kept here).</small></div></label>
 <div class="row" id="qr">From <input type="time" id="q0" style="width:auto"> to <input type="time" id="q1" style="width:auto"> <button class="btn" onclick="saveQ()">Save</button></div>
</div></div>
<p class="mut" style="font-size:.8em;margin-top:18px">The board keeps the last 12, in its memory only: they are gone when it restarts or when Notifications is turned off. Nothing goes to the internet.</p>
</div></div>
<script src="/os/app.js?1"></script><script>
let S={},POLL=0;
const ago=s=>s<60?'just now':s<3600?Math.round(s/60)+' min ago':s<86400?Math.round(s/3600)+' h ago':Math.round(s/86400)+' d ago';
const mins=v=>{const[a,b]=(v||'0:0').split(':');return(+a)*60+(+b)};
function hue(s){let h=0;for(const c of s)h=(h*31+c.charCodeAt(0))>>>0;return['#3b82f6','#22c55e','#f97316','#ec4899','#a78bfa','#06b6d4'][h%6]}
const link=k=>location.protocol+'//'+S.ip+'/n/'+k;
function draw(){const s=S;
 $('nl').innerHTML=s.notes.length?s.notes.map(n=>`<div class="nt${n.s>s.read?' new':''}" style="--c:${hue(n.f+n.a)}"><small><b>${esc(n.f)}</b>${n.a?' &middot; '+esc(n.a):''} &middot; ${n.t?new Date(n.t*1000).toLocaleTimeString([], {hour:'2-digit',minute:'2-digit'})+' &middot; ':''}${ago(n.ago)}</small>${n.ti?'<b>'+esc(n.ti)+'</b>':''}${n.tx?'<p>'+esc(n.tx)+'</p>':''}</div>`).join(''):'<div class="st">None yet.'+(s.src.length?'':' Add who sends them below.')+'</div>';
 $('sl').innerHTML=s.src.map((x,i)=>`<div class="ri"><b>${esc(x.n)}</b><code>${esc(link(x.k))}</code><div class="row"><button class="btn" onclick="cp(${i})">Copy</button><button class="btn" onclick="test(${i})">Send a test</button><button class="btn" style="background:var(--line)" onclick="renew(${i})">New link</button><button class="btn" style="background:var(--line)" onclick="del(${i})">Remove</button></div></div>`).join('')||'<p class="mut">No source yet.</p>';
 $('addr').classList.toggle('hide',s.src.length>=s.max);
 $('ex').textContent='curl -d "app=PC" -d "title=Backup" -d "text=Done" '+(s.src.length?link(s.src[0].k):'http://'+s.ip+'/n/<key>');
 $('scrc').classList.toggle('hide',!s.lcd);$('scr').checked=!!s.scr;$('sec').value=s.sec;$('priv').value=s.priv;$('qon').checked=!!s.qon;$('qr').classList.toggle('hide',!s.qon);
 if(document.activeElement!=$('q0'))$('q0').value=s.q0;if(document.activeElement!=$('q1'))$('q1').value=s.q1}
async function load(){let r;try{r=await fetch('/api/ntf')}catch(e){return}
 if(!r.ok){$('lo').classList.remove('hide');$('all').classList.add('hide');return}
 S=await r.json();$('lo').classList.add('hide');$('all').classList.remove('hide');draw();clearTimeout(POLL);POLL=setTimeout(load,5000)}
async function add(){const n=$('sn').value.trim();if(!n)return toast('Give it a name');if(await post('/api/ntf/src?n='+enc(n))!=null){$('sn').value='';load()}}
async function del(i){if(confirm('Remove "'+S.src[i].n+'"? Its link stops working.')&&await post('/api/ntf/src?del='+i)!=null)load()}
async function renew(i){if(confirm('A new link for "'+S.src[i].n+'"? The old one stops working: you will have to paste the new one where you used it.')&&await post('/api/ntf/src?renew='+i)!=null)load()}
function cp(i){const t=link(S.src[i].k);(navigator.clipboard?navigator.clipboard.writeText(t):Promise.reject()).then(()=>toast('Copied')).catch(()=>prompt('Copy the link:',t))}
async function test(i){const r=await fetch('/n/'+S.src[i].k+'?app=QuasiOS&title='+enc('Test')+'&text='+enc('It works: this is how a notification of "'+S.src[i].n+'" looks.'));toast(r.ok?'Sent: look at the board':'Not sent ('+r.status+')',!r.ok);load()}
async function clr(){if(await post('/api/ntf/clear',1)!=null)load()}
async function setv(k,v){if(await post(`/api/ntf/set?${k}=${v}`,1)!=null)load()}
async function saveQ(){if(await post(`/api/ntf/set?q0=${mins($('q0').value)}&q1=${mins($('q1').value)}`)!=null)load()}
$('sn').addEventListener('keydown',e=>{if(e.key=='Enter')add()});
window.onLogin=load;shell('Notifications').then(load);
</script></body></html>)HTML";

#include "gz/notify_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
