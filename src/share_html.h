// The page of "Share" (share.h): the board, the links for guests, the Wi-Fi QR.
// Included by share.h.
#pragma once

static const char SHARE_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Share</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
#xbtn{display:none!important}.top a{color:var(--mut);text-decoration:none;font-size:.9em}
textarea{width:100%;min-height:80px;resize:vertical;font-size:1.05em}
.list{background:var(--card);border-radius:14px;overflow:hidden;margin-top:10px}
.it{padding:12px 14px;border-bottom:1px solid var(--line)}.it:last-child{border:0}
.it .x{white-space:pre-wrap;word-break:break-word;max-height:9.5em;overflow:hidden}.it .x a{color:var(--acc)}
.it small{color:var(--mut);display:block;margin:4px 0 8px}.it .b{display:flex;gap:6px;flex-wrap:wrap}
.it .b button,.it .b a{flex:1;min-width:70px;height:38px;border-radius:10px;border:1px solid var(--line);background:var(--bg);color:var(--fg);cursor:pointer;font-size:.9em;text-align:center;line-height:36px;text-decoration:none}
.it .b .dan{color:var(--red)}.empty{padding:22px;text-align:center;color:var(--mut)}
.qr{display:block;width:min(78vw,300px);margin:8px auto;background:#fff;border-radius:8px;image-rendering:pixelated}
.url{word-break:break-all;text-align:center;font-family:ui-monospace,Menlo,monospace;font-size:.9em}
</style></head>
<body style="--acc:#22d3ee"><div class="wrap">
<div class="top"><a class="home" href="/"><b>&#8592;</b> Home</a></div>
<h3>&#128203; The board</h3>
<p class="mut" style="font-size:.85em;margin-top:-6px">Pin a text, a link or a file here, take it on another device. Everyone who can edit files on the QuasiPC sees it; things go away by themselves after 7 days.</p>
<textarea id="t" maxlength="65536" placeholder="Paste or write here..."></textarea>
<div class="btns"><button class="btn pri" style="flex:2" onclick="pin()">Pin it</button><button class="btn" onclick="$('f').click()">Add a file</button></div>
<input type="file" id="f" multiple hidden onchange="files(this.files)"><div class="mut" id="up" style="font-size:.85em"></div>
<div class="list" id="items"></div>
<h3>&#128279; Links for guests</h3>
<p class="mut" style="font-size:.85em;margin-top:-6px">To make one: in the Files, open the menu of a file or a folder and choose <b>Share link</b>. Whoever has the link can see it (read only), without an account, until it expires.</p>
<div class="list" id="links"></div>
<div id="wifi" class="hide"><h3>&#128246; Wi-Fi</h3>
<p class="mut" style="font-size:.85em;margin-top:-6px">A guest points the camera at the board and joins the QuasiPC's Wi-Fi without typing the password.</p>
<div class="btns"><button class="btn pri" onclick="wifi()">Show the Wi-Fi QR</button></div></div>
</div>
<script src="/os/app.js?1"></script><script>
let D={items:[]},L=[];
const KB=n=>n<1024?n+' B':n<1048576?(n/1024).toFixed(0)+' KB':(n/1048576).toFixed(1)+' MB';
const ago=t=>{if(!t)return'';const s=Date.now()/1000-t;return s<90?'just now':s<5400?Math.round(s/60)+' min ago':s<129600?Math.round(s/3600)+' h ago':Math.round(s/86400)+' days ago'};
const link=s=>esc(s).replace(/https?:\/\/[^\s<"']+/g,u=>`<a href="${u}" target="_blank" rel="noopener">${u}</a>`);
async function load(){try{D=await getj('/api/clip')}catch(e){$('items').innerHTML='<div class="empty">Log in (top right) with an account that can edit files</div>';$('links').innerHTML='';return}
 $('items').innerHTML=D.items.map((x,i)=>`<div class="it">${x.k=='t'?`<div class="x">${link(x.x)}</div>`:`<div class="x">&#128196; <b>${esc(x.n)}</b></div>`}
  <small>${x.k=='f'?KB(x.s)+' &middot; ':''}${esc(x.u=='*'?'someone':x.u)} &middot; ${ago(x.t)}</small><div class="b">
  ${x.k=='t'?`<button onclick="copy(${i})">Copy</button>${x.x.trim().length<=300?`<button onclick="qr('/api/clip',${i})">QR</button>`:''}`:
   `<a href="/api/clip/get?id=${x.id}" target="_blank" rel="noopener">Open</a><a href="/api/clip/get?id=${x.id}&dl=1">Download</a>`}
  <button class="dan" onclick="del(${i})">Remove</button></div></div>`).join('')||'<div class="empty">Nothing pinned yet</div>';
 try{L=await getj('/api/share/list')}catch(e){L=[]}
 $('links').innerHTML=L.map((x,i)=>`<div class="it"><div class="x">${x.d?'&#128193;':'&#128196;'} <b>${esc(x.p.split('/').pop()||x.p)}</b></div>
  <small>${esc(x.p)} &middot; until ${esc(x.until)}${ME.admin&&x.u!=ME.u?' &middot; by '+esc(x.u=='*'?'someone':x.u):''}</small><div class="b">
  <button onclick="qr('/api/share',${i})">QR</button><button onclick="copyLink(${i})">Copy link</button><button class="dan" onclick="stopL(${i})">Stop</button></div></div>`).join('')||'<div class="empty">No links</div>';
 $('wifi').classList.toggle('hide',!ME.admin)}
async function pin(){const t=$('t').value;if(!t.trim())return;
 const r=await fetch('/api/clip/text',{method:'POST',headers:{'Content-Type':'text/plain'},body:t}).catch(()=>null);
 if(!r)return toast('Board not reachable',1);const m=await r.text();if(!r.ok)return toast(m,1);$('t').value='';toast(m);load()}
async function files(fl){for(const f of fl){$('up').textContent='Sending '+f.name+'...';const q=`n=${enc(f.name)}&size=${f.size}`;
 const r=await fetch('/api/clip/put?'+q,{method:'POST',headers:{'Content-Type':'application/octet-stream','X-Args':q},body:f}).catch(()=>null);
 if(!r||!r.ok){$('up').textContent='';toast(r?await r.text():'Board not reachable',1);break}}$('up').textContent='';$('f').value='';load()}
async function copyText(t){try{await navigator.clipboard.writeText(t);toast('Copied')}catch(e){
 const a=document.createElement('textarea');a.value=t;document.body.appendChild(a);a.select();try{document.execCommand('copy');toast('Copied')}catch(e2){toast('Select it and copy it by hand',1)}a.remove()}}
async function copy(i){const x=D.items[i];let t=x.x;if(x.s>t.length){try{t=await(await fetch('/api/clip/get?id='+x.id,{cache:'no-store'})).text()}catch(e){}}copyText(t)}
function copyLink(i){copyText(L[i].url)}
async function del(i){if(await post('/api/clip/del?id='+D.items[i].id,1)!=null)load()}
async function stopL(i){if(!await dlg('Stop this link?','<p class="mut">Whoever has it can\'t open it any more.</p>','Stop'))return;if(await post('/api/share/del?t='+L[i].t)!=null)load()}
// a QR: on the board's screen (if it has one) and here
async function qr(kind,i){const clip=kind=='/api/clip',key=clip?'id='+D.items[i].id:'t='+L[i].t;
 const r=await post(kind+(clip?'/show?':'/show?')+key,1);
 await dlg(r!=null?'On the board\'s screen too':'Show it to whoever scans it',`<img class="qr" src="${kind}/qr.svg?${key}&${Date.now()}" alt="QR code">${clip?'':`<div class="url">${esc(L[i].url)}</div>`}`,'Done')}
async function wifi(){const r=await post('/api/share/wifi',1);
 await dlg(r!=null?'On the board\'s screen too':'The Wi-Fi QR',`<img class="qr" src="/api/share/wifi.svg?${Date.now()}" alt="QR code"><p class="mut" style="font-size:.85em;text-align:center">The password is inside: show it only to whom may join.</p>`,'Done')}
window.onLogin=load;shell('Share').then(load);setInterval(()=>{if(document.visibilityState=='visible'&&document.activeElement!=$('t'))load()},6000);
</script></body></html>)HTML";
#include "gz/share_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
