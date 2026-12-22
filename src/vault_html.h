// Phone page of the "Vault" app (proc_vault.h): create / unlock, the encrypted
// files (open, download, decrypted copy, rename, delete), add files from the
// phone, encrypt files already on the microSD, settings.
#pragma once

static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Vault</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
.lockic{font-size:3.4em;text-align:center;margin:18px 0 6px}.center{text-align:center}
.warn{background:#2a0d0d;border:1px solid #6a1a1a;color:#ffb0b0;border-radius:12px;padding:10px 12px;margin:10px 0;font-size:.86em;line-height:1.45}
.bar{display:flex;gap:8px;align-items:center;margin:4px 0 10px}.bar span{flex:1;color:var(--mut);font-size:.85em}
.list{background:var(--card);border-radius:14px;overflow:hidden}.row{display:flex;align-items:center;gap:12px;padding:12px 14px;border-bottom:1px solid var(--line);cursor:pointer}
.row:last-child{border:0}.row .ic{font-size:1.3em;width:1.5em;text-align:center}.row .nm{flex:1;min-width:0;word-break:break-word}.row small{color:var(--mut);font-size:.8em;white-space:nowrap}
.empty{padding:30px;text-align:center;color:var(--mut)}
.act{display:flex;align-items:center;gap:14px;width:100%;background:none;border:0;border-radius:12px;padding:13px 10px;cursor:pointer;text-align:left;font-size:1em}
.act:hover{background:var(--line)}.act.dan{color:var(--red)}
.meter{height:8px;background:var(--bg);border-radius:4px;overflow:hidden;margin:8px 0}.meter i{display:block;height:100%;background:var(--acc)}
#view{position:fixed;inset:0;background:#000;z-index:25;display:flex;flex-direction:column}#view .vb{display:flex;gap:8px;align-items:center;padding:10px;background:var(--card)}
#view .vb b{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap;font-weight:500}#vbody{flex:1;display:flex;align-items:center;justify-content:center;overflow:auto}
#vbody img,#vbody video{max-width:100%;max-height:100%}#vbody iframe{width:100%;height:100%;border:0;background:#fff}
.crumb{font-size:.85em;color:var(--mut);margin:4px 0 8px;word-break:break-all}.ck{display:flex;gap:10px;align-items:center;padding:10px 4px;border-bottom:1px solid var(--line)}
.ck span{flex:1;word-break:break-word;cursor:pointer}.ck input{width:22px;height:22px}
</style></head>
<body style="--acc:#ff2020"><div class="wrap">
<div id="v0" class="hide"><div class="lockic">&#128190;</div><p class="center mut">Put a microSD in the board: the vault lives on it.</p></div>
<div id="v1" class="hide"><div class="lockic">&#128272;</div><h3 class="center">Create your vault</h3>
 <p class="mut" style="font-size:.9em">Files in the vault are encrypted (AES-256) on the microSD: without the password nobody can read them, not even their names, not even by taking the card out.</p>
 <div class="field">Password (8+ characters, a long sentence is best)<input id="c1" type="password" autocomplete="new-password"></div>
 <div class="field">Again<input id="c2" type="password" autocomplete="new-password"></div>
 <div class="warn"><b>There is no way to recover a forgotten password.</b> Not even for whoever made this board: the files would be lost forever. Write it down somewhere safe.</div>
 <div class="btns"><button class="btn pri" onclick="create()">Create the vault</button></div></div>
<div id="v2" class="hide"><div class="lockic">&#128274;</div><h3 class="center">The vault is locked</h3>
 <div class="field">Password<input id="pw" type="password" autocomplete="current-password"></div>
 <div class="btns"><button class="btn pri" id="ub" onclick="unlock()">Unlock</button></div><p class="mut center" id="uwait" style="font-size:.85em"></p></div>
<div id="v3" class="hide">
 <div class="bar"><span id="left"></span><button class="btn" onclick="lockNow()">&#128274; Lock</button></div>
 <div class="btns" style="margin-top:0"><button class="btn pri" onclick="$('fi').click()">+ Add from the phone</button><button class="btn" onclick="browse('/')">Encrypt files on the microSD</button></div>
 <input type="file" id="fi" multiple hidden onchange="upload(this.files)">
 <div class="card hide" id="job"></div>
 <input id="q" placeholder="Search" style="margin:12px 0 8px" oninput="draw()">
 <div class="list" id="list"></div>
 <h3>Settings</h3><div class="card">
  <div class="field">Lock by itself after<select id="al" onchange="post('/api/vault/autolock?m='+this.value)"><option value="2">2 minutes without use</option><option value="5">5 minutes</option><option value="10">10 minutes</option><option value="30">30 minutes</option><option value="60">1 hour</option></select></div>
  <div class="btns"><button class="btn" onclick="chpw()">Change password</button><button class="btn dan" onclick="wipe()">Delete the vault</button></div></div>
 <p class="mut" style="font-size:.8em">Decrypted copies go to <b>/Unlocked</b> on the microSD (not encrypted: delete them when done). The vault locks at every restart of the board.</p>
</div></div>
<div id="view" class="hide"><div class="vb"><b id="vname"></b><a class="btn" id="vdl">Download</a><button class="btn" onclick="closeV()">&#10005;</button></div><div id="vbody"></div></div>
<script src="/os/app.js?1"></script><script>
let S={},L=[],SH=null,BR={p:'/',sel:new Set()};
// passwords go in the body, not in the address
async function postf(u,o,quiet){try{const r=await fetch(u,{method:'POST',body:new URLSearchParams(o)});const t=await r.text();
 if(!r.ok){toast(r.status==401||r.status==403&&!/password/i.test(t)?'Log in to do this':t,1);return null}if(!quiet)toast(t);return t}catch(e){toast('Board not reachable',1);return null}}
const gb=b=>b>=1073741824?(b/1073741824).toFixed(2)+' GB':b>=1048576?(b/1048576).toFixed(1)+' MB':Math.ceil(b/1024)+' KB';
const icon=m=>/^image/.test(m)?'&#128444;':/^video/.test(m)?'&#127916;':/^audio/.test(m)?'&#127925;':/pdf/.test(m)?'&#128196;':/^text/.test(m)?'&#128221;':'&#128230;';
function view(n){for(let i=0;i<4;i++)$('v'+i).classList.toggle('hide',i!=n)}
async function state(){try{S=await getj('/api/vault/state')}catch(e){return}
 view(!S.sd?0:!S.exists?1:S.open?3:2);
 $('uwait').textContent=S.wait?'Too many wrong passwords: wait '+S.wait+' s':'';$('ub').disabled=!!S.wait;
 if(S.open){$('left').textContent='Open · locks in '+Math.ceil(S.left/60)+' min without use';$('al').value=S.lock;
  const j=S.job;$('job').classList.toggle('hide',!j.n);
  if(j.n)$('job').innerHTML=j.q?`<b>${j.q?'Working':'Done'}: ${j.done+j.fail+1} of ${j.n}</b> <span class="mut">${esc(j.cur)}${j.chk?' (checking)':''}</span><div class="meter"><i style="width:${j.pct}%"></i></div>`+
   `<div class="btns"><button class="btn" onclick="post('/api/vault/stop').then(state)">Stop</button></div>`:
   `<b>&#9989; ${j.done} done</b>${j.fail?` &middot; <span style="color:var(--red)">${j.fail} failed: ${esc(j.err)}</span>`:''}<div class="btns"><button class="btn" onclick="$('job').classList.add('hide')">OK</button></div>`;
  if(j.q!=state.q){state.q=j.q;if(!L.length||j.q==0)list()}}}
async function create(){const a=$('c1').value;if(a.length<8)return toast('At least 8 characters',1);if(a!=$('c2').value)return toast('The two passwords are different',1);
 toast('Creating... (a few seconds)');if(await postf('/api/vault/create',{pw:a})!=null){$('c1').value=$('c2').value='';await state();list()}}
async function unlock(){const p=$('pw').value;if(!p)return;$('ub').disabled=true;$('ub').textContent='Checking...';
 const r=await postf('/api/vault/unlock',{pw:p},1);$('ub').disabled=false;$('ub').textContent='Unlock';
 if(r!=null){$('pw').value='';await state();list()}}
$('pw').onkeydown=e=>{if(e.key=='Enter')unlock()};
async function lockNow(){await post('/api/vault/lock',1);L=[];state()}
async function list(){try{L=await getj('/api/vault/list')}catch(e){return state()}L.sort((a,b)=>b.t-a.t);draw()}
function draw(){const q=$('q').value.toLowerCase(),l=L.filter(x=>!q||x.n.toLowerCase().includes(q));
 $('list').innerHTML=l.length?l.map(x=>`<div class="row" onclick="sheet('${x.id}')"><span class="ic">${icon(x.m)}</span><span class="nm">${esc(x.n)}</span><small>${gb(x.s)}</small></div>`).join(''):
  `<div class="empty">${L.length?'Nothing matches':'The vault is empty: add some files'}</div>`}
const byId=id=>L.find(x=>x.id==id),url=(id,dl)=>'/api/vault/get?id='+id+(dl?'&dl=1':'');
function sheet(id){const x=byId(id),b=$('dlg');
 b.innerHTML=`<div class="sheet"><h2>${esc(x.n)}</h2><div class="mut" style="font-size:.85em;margin-bottom:6px">${gb(x.s)}${x.t?' &middot; '+new Date(x.t*1000).toLocaleDateString():''}</div>
 <button class="act" onclick="openV('${id}')">&#128065; Open</button><a class="act" href="${url(id,1)}" style="color:inherit;text-decoration:none">&#11015; Download to this phone</a>
 <button class="act" onclick="exp('${id}')">&#128275; Save a decrypted copy on the microSD</button><button class="act" onclick="ren('${id}')">&#9998; Rename</button>
 <button class="act dan" onclick="del('${id}')">&#128465; Delete</button><div class="btns"><button class="btn" onclick="closeSh()">Close</button></div></div>`;
 b.classList.remove('hide');b.onclick=e=>{if(e.target==b)closeSh()}}
function closeSh(){$('dlg').classList.add('hide');$('dlg').innerHTML=''}
function openV(id){closeSh();const x=byId(id),u=url(id),m=x.m;$('vname').textContent=x.n;$('vdl').href=url(id,1);
 $('vbody').innerHTML=/^image/.test(m)?`<img src="${u}">`:/^video/.test(m)?`<video src="${u}" controls autoplay playsinline></video>`:/^audio/.test(m)?`<audio src="${u}" controls autoplay></audio>`:
  /pdf|^text/.test(m)?`<iframe src="${u}" sandbox="allow-same-origin"></iframe>`:'<p class="mut" style="padding:20px">This type can\'t be shown here: use Download.</p>';
 $('view').classList.remove('hide')}
function closeV(){$('vbody').innerHTML='';$('view').classList.add('hide')}
async function exp(id){closeSh();if(await post('/api/vault/export?id='+id)!=null)state()}
async function ren(id){const x=byId(id);closeSh();const v=await dlg('Rename',`<div class="field">Name<input id="n" value="${esc(x.n)}"></div>`,'Rename');
 if(v&&v.n.trim()&&await post('/api/vault/ren?id='+id+'&n='+enc(v.n.trim()))!=null)list()}
async function del(id){const x=byId(id);closeSh();if(await dlg('Delete "'+x.n+'"?','<p class="mut">It is deleted for good.</p>','Delete')&&await post('/api/vault/del?id='+id)!=null)list()}
// ---- add from the phone: one file at a time, encrypted by the board while it arrives ----
async function upload(fs){const a=[...fs];$('fi').value='';
 for(let i=0;i<a.length;i++){const f=a[i];
  const ok=await new Promise(res=>{const x=new XMLHttpRequest();const q=`n=${enc(f.name)}&size=${f.size}&t=${Math.floor(f.lastModified/1000)}`;x.open('POST','/api/vault/put?'+q);
   x.setRequestHeader('Content-Type','application/octet-stream');x.setRequestHeader('X-Args',q);
   x.upload.onprogress=e=>{$('job').classList.remove('hide');$('job').innerHTML=`<b>Adding ${i+1} of ${a.length}</b> <span class="mut">${esc(f.name)}</span><div class="meter"><i style="width:${e.total?e.loaded*100/e.total:0}%"></i></div>`};
   x.onload=()=>{if(x.status!=200)toast(f.name+': '+x.responseText,1);res(x.status==200)};x.onerror=()=>{toast('Board not reachable',1);res(false)};x.send(f)});
  if(!ok&&i<a.length-1&&!await dlg('Go on with the others?','','Go on'))break}
 $('job').classList.add('hide');toast(a.length+' files done: the originals are still on the phone');list()}
// ---- encrypt files already on the microSD ----
async function browse(p){BR.p=p;BR.sel=new Set();let l;try{l=await getj('/api/vault/ls?p='+enc(p))}catch(e){return toast('Can\'t read the card',1)}
 l.sort((a,b)=>b.d-a.d||a.n.localeCompare(b.n));const j=(a,b)=>(a=='/'?'':a)+'/'+b,up=p.slice(0,p.lastIndexOf('/'))||'/';
 const b=$('dlg');b.innerHTML=`<div class="sheet"><h2>Encrypt files on the microSD</h2><div class="crumb">${esc(p)}</div>
 ${p!='/'?'<div class="ck"><span onclick="browse(BRUP)">&#11168; Back</span></div>':''}
 ${l.map((x,i)=>`<div class="ck"><input type="checkbox" onchange="this.checked?BR.sel.add(${i}):BR.sel.delete(${i})"><span ${x.d?`onclick="browse(BRL[${i}])"`:''}>${x.d?'&#128193; ':''}${esc(x.n)}${x.d?'':' <small class="mut">'+gb(x.s)+'</small>'}</span></div>`).join('')||'<div class="empty">Empty folder</div>'}
 <label class="ck"><input type="checkbox" id="dl0" checked><span>Shred the originals once they are safely encrypted (read back and checked): written over with random data, then deleted, so recovery programs can't bring them back</span></label>
 <div class="btns"><button class="btn" onclick="closeSh()">Cancel</button><button class="btn pri" onclick="imp()">Encrypt the ticked ones</button></div></div>`;
 window.BRL=l.map(x=>j(p,x.n));window.BRUP=up;b.classList.remove('hide');b.onclick=e=>{if(e.target==b)closeSh()}}
async function imp(){if(!BR.sel.size)return toast('Tick some files or folders',1);const q=[...BR.sel].map(i=>'p='+enc(BRL[i])).join('&');
 const d=$('dl0').checked;closeSh();if(await post('/api/vault/import?'+q+(d?'&del=1':''))!=null)state()}
async function chpw(){const v=await dlg('Change password','<div class="field">Current password<input id="o" type="password"></div><div class="field">New password (8+)<input id="n" type="password" autocomplete="new-password"></div><div class="field">Again<input id="m" type="password"></div>','Change');
 if(!v)return;if(v.n!=v.m)return toast('The two new passwords are different',1);toast('Changing... (a few seconds)');postf('/api/vault/pw',{old:v.o,pw:v.n})}
async function wipe(){const v=await dlg('Delete the vault?','<div class="warn">All the encrypted files are deleted for good. Type DELETE to confirm.</div><div class="field"><input id="c" autocomplete="off"></div>','Delete everything');
 if(v&&await post('/api/vault/wipe?confirm='+enc(v.c))!=null){L=[];state()}}
window.onLogin=state;shell('Vault').then(()=>{state().then(()=>{if(S.open)list()})});setInterval(state,2500);
</script></body></html>)HTML";
#include "gz/vault_html.h"   // the same pages, gzip-compressed (tools/gzpages.py)
