// The page of Q Automate (autom.h): the rules, one editor, the history. Master only.
// Included by autom.h.
#pragma once

static const char AUTO_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Q Automate</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
#xbtn{display:none!important}.top{display:flex;justify-content:space-between;align-items:center}.top a{color:var(--mut);text-decoration:none;font-size:.9em}
.wrap{max-width:680px}.card{background:var(--card);border-radius:14px;padding:14px 16px;margin:10px 0}
.rule{display:flex;gap:12px;align-items:flex-start;background:var(--card);border-radius:14px;padding:12px 14px;margin:8px 0}
.rule.off{opacity:.55}.rule .tx{flex:1;min-width:0}.rule b{display:block;word-break:break-word}.rule small{color:var(--mut);font-size:.8em;display:block;margin-top:3px}
.rule .bt{display:flex;flex-direction:column;gap:6px}.rule .btn{width:auto;padding:6px 12px;font-size:.85em}
.sw{width:42px;height:24px;flex:none;margin-top:2px}
.field{margin:8px 0}.field input,.field select{width:100%;box-sizing:border-box}
.days{display:flex;gap:4px;flex-wrap:wrap}.days label{background:var(--bg);border-radius:8px;padding:6px 8px;font-size:.85em}
.act{border:1px solid var(--line);border-radius:12px;padding:8px 10px;margin:8px 0}
.warn{background:#3a2a0f;color:#fbbf24;border-radius:12px;padding:10px 14px;margin:10px 0}
#hist{font:.8em ui-monospace,Menlo,monospace;white-space:pre-wrap;word-break:break-word;max-height:45vh;overflow:auto}
h3{margin:14px 0 4px}
</style></head>
<body style="--acc:#34d399"><div class="wrap">
<div class="top"><a class="home" href="/"><b>&#8592;</b> Home</a></div>
<div id="v"></div>
</div>
<script src="/os/app.js?1"></script><script>
let S=null,ED=null,APPS=[];
const WL={'time':'At a time of day','every':'Every few minutes','boot':'When the board starts','space':'When the free space gets low',
 'dev-status':'A device changes its state','dev-value':"A device's value crosses a limit",'dev-log':"A device's log says something",
 'dev-file':'A device sends a file','dev-silent':'A device goes silent','dev-back':'A device comes back',
 'dev-reply':'A device answers a question','hook-in':'A call from outside'};
const DL={'notify':'Notify (NAS page and screen)','trash':'Empty the trash','clean':'Delete old files in a folder','open':'Open an app',
 'home':'Back to the home','screen':'Screen on / off','wake':'Wake a PC (Wake-on-LAN)','log':'Write in the history',
 'dev-cmd':'Send a command to a device','dev-ask':'Ask a device','hook-out':'Call outside'};
const DAYS=['Mon','Tue','Wed','Thu','Fri','Sat','Sun'];
async function load(){try{S=await getj('/api/auto')}catch(e){$('v').innerHTML='<div class="card">Only the master uses Q Automate: log in (top right).</div>';return}
 if(!APPS.length)try{APPS=(await getj('/os/procs')).filter(p=>!p.default)}catch(e){}
 if(ED===null)draw()}
function dev(a){return a?esc(a):'any device'}
function sumWhen(r){const a=r.a,b=r.b,c=r.c;switch(r.w){
 case'time':return 'at '+esc(a)+(b&&b.length==7&&b!='1111111'?' on '+DAYS.filter((d,i)=>b[i]=='1').join(' '):' every day');
 case'every':return 'every '+esc(a)+' min';case'boot':return 'when the board starts';
 case'space':return 'free space on the '+(a=='int'?'internal memory':'microSD')+' under '+esc(b)+'%';
 case'dev-status':return dev(a)+' becomes '+(b?'"'+esc(b)+'"':'anything new');
 case'dev-value':return dev(a)+': '+esc(b)+' '+esc(c);case'dev-log':return dev(a)+' logs "'+esc(b)+'"';
 case'dev-file':return dev(a)+' sends '+(b?'a file with "'+esc(b)+'"':'a file');
 case'dev-silent':return esc(a)+' silent for '+esc(b)+' min';case'dev-back':return esc(a)+' back after '+esc(b)+' min of silence';
 case'dev-reply':return dev(a)+' answers '+(b?'"'+esc(b)+'"':'a question')+(c?' with '+esc(c):'');
 case'hook-in':return 'a call from outside'+(a?' named "'+esc(a)+'"':'')+(b?' saying "'+esc(b)+'"':'')}
 return WL[r.w]||r.w}
function sumDo(x){switch(x.d){case'notify':return 'notify "'+esc(x.a)+'"';case'log':return 'note "'+esc(x.a)+'"';case'trash':return 'empty the trash';
 case'clean':return 'delete files older than '+esc(x.b)+' days in '+esc(x.a);case'open':{const p=APPS.find(p=>p.id==x.a);return 'open '+esc(p?p.name:x.a)}
 case'home':return 'back to the home';case'screen':return 'screen '+esc(x.a||'on');case'wake':return 'wake '+esc(x.a);
 case'dev-cmd':return 'tell '+esc(x.a)+' "'+esc(x.b)+'"'+(x.c?' ('+esc(x.c)+')':'');case'dev-ask':return 'ask '+esc(x.a)+' "'+esc(x.b)+'"';
 case'hook-out':return (x.b=='POST'?'POST ':'call ')+esc(x.a.length>40?x.a.slice(0,40)+'...':x.a)}return DL[x.d]||x.d}
function ago(s){return s<0?'':s<90?s+' s ago':s<5400?Math.round(s/60)+' min ago':Math.round(s/3600)+' h ago'}
function draw(){const v=$('v');let h='<h2 style="margin:6px 0">&#9881;&#65039; Q Automate</h2>';
 if(!S.clock)h+='<div class="warn">&#9888;&#65039; The board doesn\'t know the time yet: the rules "at a time of day" wait for it (it comes from the home Wi-Fi, or from a phone that opens the NAS page).</div>';
 if(!S.store)h+='<div class="warn">No storage: the rules can\'t be saved.</div>';
 h+=S.rules.map(r=>`<div class="rule${r.on?'':' off'}"><input type="checkbox" class="sw" ${r.on?'checked':''} onchange="toggle(${r.i},this.checked)" title="On / off">
  <div class="tx"><b>${esc(r.name)}</b><small>When ${sumWhen(r)} &rarr; ${r.acts.map(sumDo).join(', then ')}</small>
  ${r.ago>=0?`<small>Last: ${esc(r.last)} &middot; ${ago(r.ago)}</small>`:''}</div>
  <div class="bt"><button class="btn" onclick="edit(${r.i})">Change</button><button class="btn" onclick="run(${r.i})">Try</button></div></div>`).join('');
 if(!S.rules.length)h+='<div class="card"><p>No rules yet. A rule is: <b>when</b> something happens (a time, low space, a device...), <b>do</b> up to three things (notify, empty the trash, open an app, wake a PC...).</p></div>';
 h+=`<div class="btns"><button class="btn pri" onclick="edit(-1)">+ New rule</button></div>
 <details class="card" ontoggle="if(this.open)hist()"><summary>History</summary><div id="hist">...</div></details>
 <details class="card" id="cxd" ${CXO?'open':''} ontoggle="CXO=this.open"><summary>Connections (all off unless you turn them on)</summary>
 ${cxRow('dev',1,'Commands and questions to devices','Tell a paired board to do something, or ask it a value; its answer can start other rules. Over ESP-NOW (or HTTP). Each board also needs the Commands permission (ESP Server).'+(S.esp?'':' <b>The ESP Server is off.</b>'))}
 ${cxRow('out',2,'Calls out (HTTP / HTTPS)','The board calls an address: a web service, a home automation server, a phone notification service. HTTPS certificates are checked.')}
 ${cxRow('in',3,'Calls in','A secret address on the board starts rules when something calls it.'+(S.cx[3]&&S.key?' <button class="btn" style="width:auto;padding:4px 10px;font-size:.85em" onclick="newKey()">New secret address</button>':''))}
 ${S.cx[3]&&S.key?hookHelp(''):''}</details>
 <p class="mut" style="font-size:.8em">${S.cx[1]||S.cx[2]||S.cx[3]?'Connections on: '+[S.cx[1]?'devices':'',S.cx[2]?'calls out':'',S.cx[3]?'calls in':''].filter(x=>x).join(', ')+'.':'Everything happens inside the board: nothing goes out, nothing comes in.'}</p>`;
 v.innerHTML=h}
let CXO=false;
function cxRow(k,i,t,d){return `<div style="display:flex;gap:10px;align-items:flex-start;margin:10px 0"><input type="checkbox" class="sw" ${S.cx[i]?'checked':''} onchange="cxSet('${k}',this.checked)"><div><b>${t}</b><div class="mut" style="font-size:.85em">${d}</div></div></div>`}
async function cxSet(k,v){const r=await fetch('/api/auto/cx?k='+k+'&v='+(v?1:0),{method:'POST'}).catch(()=>null);if(!r||!r.ok)return toast(r?await r.text():'The board is not reachable',1);S=await r.json();CXO=true;draw()}
async function newKey(){if(!confirm('Make a new secret address? The old one stops working.'))return;const r=await fetch('/api/auto/cx?newkey=1',{method:'POST'});if(r.ok){S=await r.json();CXO=true;draw()}}
async function hist(){try{const t=await(await fetch('/api/auto/history',{cache:'no-store'})).text();
 $('hist').textContent=t.trim().split('\n').reverse().map(l=>{const f=l.split('\t');if(f.length<3)return'';const d=+f[0]?new Date(f[0]*1000).toLocaleString():'(no clock)';return d+'  '+f[1]+': '+f.slice(2).join(' ')}).join('\n')||'Nothing yet.'}catch(e){}}
async function send(q){const r=await fetch('/api/auto/set?'+new URLSearchParams(q),{method:'POST'}).catch(()=>null);
 if(!r)return toast('The board is not reachable',1),false;if(!r.ok)return toast(await r.text(),1),false;S=await r.json();return true}
async function toggle(i,on){if(await send({i,on:on?1:0}))draw()}
async function run(i){const r=await fetch('/api/auto/run?i='+i,{method:'POST'}).catch(()=>null);toast(r?await r.text():'The board is not reachable',!r||!r.ok);setTimeout(load,600)}
// ---------------------------------------------------------------- the editor
const CXN=['','Commands to devices','Calls out','Calls in'];
function opt(list,labels,sel){return list.map(k=>{const off=k.cx&&!S.cx[k.cx];return `<option value="${k.id}" ${k.id==sel?'selected':''} ${off?'disabled':''}>${labels[k.id]||k.id}${off?' (turn on '+CXN[k.cx]+' below)':''}</option>`}).join('')}
function devSel(id,v,any){return `<select id="${id}">${any?`<option value="">Any device</option>`:''}${S.devices.map(d=>`<option ${d==v?'selected':''}>${esc(d)}</option>`).join('')}</select>`+(S.devices.length?'':'<small class="mut">No paired devices yet (Apps &gt; ESP Server).</small>')}
function F(label,html){return `<div class="field">${label}${html}</div>`}
function inp(id,v,ph,extra){return `<input id="${id}" value="${esc(v||'')}" placeholder="${ph||''}" ${extra||''}>`}
function whenFields(r){const a=r.a,b=r.b,c=r.c;switch(r.w){
 case'time':return F('Time',inp('wa',a||'08:00','','type="time"'))+F('Days','<div class="days">'+DAYS.map((d,i)=>`<label><input type="checkbox" id="wd${i}" ${!b||b.length!=7||b[i]=='1'?'checked':''}> ${d}</label>`).join('')+'</div>');
 case'every':return F('Minutes',inp('wa',a||'60','','type="number" min="1" max="10080"'));
 case'space':return F('Where',`<select id="wa"><option value="sd">microSD</option><option value="int" ${a=='int'?'selected':''}>internal memory</option></select>`)+F('Free space under (%)',inp('wb',b||'10','','type="number" min="1" max="99"'));
 case'dev-status':return F('Device',devSel('wa',a,1))+F('State (empty: any change)',inp('wb',b,'guarding'));
 case'dev-value':return F('Device',devSel('wa',a,1))+F('Value name (in its state, like temp=31.5)',inp('wb',b,'temp'))+F('Condition',inp('wc',c,'>30   <5   =1'));
 case'dev-log':return F('Device',devSel('wa',a,1))+F('Words to look for',inp('wb',b,'ERROR'));
 case'dev-file':return F('Device',devSel('wa',a,1))+F('Name contains (empty: any file)',inp('wb',b,'.jpg'));
 case'dev-silent':case'dev-back':return F('Device',devSel('wa',a,0))+F('Minutes of silence',inp('wb',b||'30','','type="number" min="1"'));
 case'dev-reply':return F('Device',devSel('wa',a,1))+F('Question (empty: any)',inp('wb',b,'temp'))+F('Answer (empty: any; >30 &lt;5 =1, or words)',inp('wc',c,'>30'));
 case'hook-in':return F('Name in the address (empty: any)',inp('wa',a,'doorbell'))+F('Text contains (empty: anything)',inp('wb',b,''))+hookHelp(a)}return''}
function hookHelp(n){if(!S.key)return '';const u='http://'+S.ip+'/hook/'+S.key+'/'+(n||'doorbell')+'?text=...';
 return `<p class="mut" style="font-size:.85em;word-break:break-all">The address to call (GET or POST, text in ?text= or as the body):<br><code>${esc(u)}</code><br>From outside your home it needs a port forwarded on the router to the board: only if you know what you're doing.</p>`}
function actFields(k,x){switch(x.d){
 case'notify':case'log':return F('Message ({device} and {text}: who and what)',inp('a'+k,x.a,x.d=='notify'?'Space is low on {device}: {text}':'Checked'));
 case'clean':return F('Folder',inp('a'+k,x.a,'/Downloads'))+F('Older than (days)',inp('b'+k,x.b||'30','','type="number" min="1"'));
 case'open':return F('App',`<select id="a${k}">${APPS.map(p=>`<option value="${esc(p.id)}" ${p.id==x.a?'selected':''}>${esc(p.name)}</option>`).join('')}</select>`);
 case'screen':return F('Screen',`<select id="a${k}"><option value="on">on</option><option value="off" ${x.a=='off'?'selected':''}>off</option></select>`);
 case'wake':return F('MAC address of the PC',inp('a'+k,x.a,'1A:2B:3C:4D:5E:6F'));
 case'dev-cmd':case'dev-ask':return F('Device (with the Commands permission)',`<select id="a${k}">${S.cmdDevs.map(d=>`<option ${d==x.a?'selected':''}>${esc(d)}</option>`).join('')}</select>`+(S.cmdDevs.length?'':'<small class="mut">No device has the Commands permission yet: ESP Server &gt; Pair and manage boards.</small>'))+
  F(x.d=='dev-cmd'?'Command (its name: a-z 0-9 - _)':'Question (its name: a-z 0-9 - _)',inp('b'+k,x.b,x.d=='dev-cmd'?'light-on':'temp'))+(x.d=='dev-cmd'?F('Text for it (optional; {device} {text})',inp('c'+k,x.c,'')):'')+
  '<p class="mut" style="font-size:.8em">The board takes it when it is on (a board that sleeps: when it wakes), within 30 minutes. How it went is in the History'+(x.d=='dev-ask'?'; the answer starts the rules "A device answers".':'.')+'</p>';
 case'hook-out':return F('Address (http:// or https://; {device} {text} allowed)',inp('a'+k,x.a,'https://example.com/notify?msg={text}'))+F('Method',`<select id="b${k}"><option>GET</option><option ${x.b=='POST'?'selected':''}>POST</option></select>`)+F('Body for POST (optional)',inp('c'+k,x.c,''))}return''}
function edit(i){ED=i>=0?JSON.parse(JSON.stringify(S.rules.find(r=>r.i==i))):{i:-1,on:1,name:'',w:'time',a:'',b:'',c:'',acts:[{d:'notify',a:'',b:'',c:''}]};drawEd()}
function grab(){const r=ED,g=id=>{const e=$(id);return e?e.value.trim():''};r.name=g('nm');r.a=g('wa');r.b=g('wb');r.c=g('wc');
 if(r.w=='time')r.b=DAYS.map((d,i)=>$('wd'+i)&&$('wd'+i).checked?'1':'0').join('');
 r.acts.forEach((x,k)=>{x.a=g('a'+k);x.b=g('b'+k);x.c=g('c'+k)})}
function setW(w){grab();ED.w=w;ED.a=ED.b=ED.c='';drawEd()}
function setD(k,d){grab();ED.acts[k]={d,a:'',b:'',c:''};drawEd()}
function addA(){grab();if(ED.acts.length<3)ED.acts.push({d:'notify',a:'',b:'',c:''});drawEd()}
function delA(k){grab();ED.acts.splice(k,1);drawEd()}
function drawEd(){const r=ED;
 $('v').innerHTML=`<div class="card"><h3 style="margin-top:0">${r.i>=0?'Change the rule':'New rule'}</h3>${F('Name',inp('nm',r.name,'Empty the trash at night','maxlength="40"'))}
 <h3>When</h3>${F('',`<select onchange="setW(this.value)">${opt(S.when,WL,r.w)}</select>`)}${whenFields(r)}
 <h3>Do</h3>${r.acts.map((x,k)=>`<div class="act">${F('',`<div style="display:flex;gap:6px"><select style="flex:1" onchange="setD(${k},this.value)">${opt(S.do,DL,x.d)}</select>${r.acts.length>1?`<button class="btn" style="width:auto" onclick="delA(${k})">&#10005;</button>`:''}</div>`)}${actFields(k,x)}</div>`).join('')}
 ${r.acts.length<3?'<div class="btns"><button class="btn" onclick="addA()">+ Another action</button></div>':''}
 <div class="btns" style="margin-top:14px">${r.i>=0?'<button class="btn dan" onclick="del()">Remove</button>':''}<button class="btn" onclick="ED=null;draw()">Cancel</button><button class="btn pri" onclick="save()">Save</button></div></div>`}
async function save(){grab();const r=ED,q={name:r.name,on:r.on?1:0,w:r.w,a:r.a,b:r.b,c:r.c};if(r.i>=0)q.i=r.i;
 r.acts.forEach((x,k)=>{q['d'+k]=x.d;q['a'+k]=x.a;q['b'+k]=x.b;q['c'+k]=x.c});if(await send(q)){ED=null;draw();toast('Saved')}}
async function del(){if(!confirm('Remove "'+ED.name+'"?'))return;if(await send({i:ED.i,del:1})){ED=null;draw()}}
window.onLogin=load;shell('Q Automate').then(load);setInterval(()=>{if(ED===null&&S)load()},15000);
</script></body></html>)HTML";
#include "gz/autom_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
