// The web terminal of QuasiOS (/term): the console commands from the phone or
// the PC, for the master only. The commands run in os.h (runCommand), the same
// ones as on the USB serial console.
#pragma once

static const char TERM_HTML[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#000"><title>Terminal - QuasiPC</title><style>
:root{--g:#00ff41;--d:#0a8f2c;--bg:#000}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;height:100%;background:var(--bg);color:var(--g);font:15px/1.35 ui-monospace,Menlo,Consolas,"DejaVu Sans Mono",monospace}
body{display:flex;flex-direction:column;height:100dvh}
header{display:flex;align-items:center;gap:8px;padding:8px 10px;border-bottom:1px solid #0c3014;background:#000a02}
header b{flex:1;font-size:1.05em;letter-spacing:.5px}
header a,header button{font:inherit;color:#000;background:var(--g);border:0;border-radius:10px;padding:8px 12px;text-decoration:none;font-weight:700;cursor:pointer}
header .x{background:#ff4b4b}
#out{flex:1;overflow:auto;padding:10px 12px;white-space:pre-wrap;word-break:break-word}
#out .cmd{color:#d6ffe0}#out .cmd i{color:var(--d);font-style:normal}#out .err{color:#ff6b6b}
.keys{display:flex;gap:6px;overflow-x:auto;padding:6px 10px;border-top:1px solid #0c3014}
.keys button{flex:none;font:inherit;font-size:.9em;color:var(--g);background:#041204;border:1px solid #0c3014;border-radius:9px;padding:7px 11px;cursor:pointer}
form{display:flex;align-items:center;gap:6px;padding:8px 10px calc(8px + env(safe-area-inset-bottom));background:#000a02}
form span{color:var(--d);white-space:nowrap;max-width:40%;overflow:hidden;text-overflow:ellipsis}
input{flex:1;min-width:0;font:inherit;font-size:16px;color:#d6ffe0;background:#041204;border:1px solid #0c3014;border-radius:10px;padding:10px;outline:none}
input:focus{border-color:var(--g)}
form button{font:inherit;font-weight:700;color:#000;background:var(--g);border:0;border-radius:10px;padding:10px 14px;cursor:pointer}
</style></head><body>
<header><b>QuasiOS terminal</b><button class="x" onclick="location.href='/'">&#10005; Close</button></header>
<div id="out"></div>
<div class="keys" id="keys"></div>
<form id="f" autocomplete="off"><span id="ps"></span><input id="in" autocapitalize="none" autocorrect="off" spellcheck="false" enterkeyhint="send" placeholder="help"><button>&#9166;</button></form>
<script src="/os/tap.js"></script>
<script>
const $=id=>document.getElementById(id),out=$('out'),inp=$('in');
let cwd=localStorage.termCwd||'/sd',hist=JSON.parse(localStorage.termHist||'[]'),hi=hist.length,busy=0;
const esc=s=>s.replace(/[&<>]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;'})[c]);
function add(html,cls){const d=document.createElement('div');if(cls)d.className=cls;d.innerHTML=html;out.appendChild(d);
 while(out.childNodes.length>400)out.removeChild(out.firstChild);out.scrollTop=out.scrollHeight}
function prompt(){$('ps').textContent=cwd+' $'}
async function run(c){c=c.trim();if(!c||busy)return;
 if(c!==hist[hist.length-1]){hist.push(c);hist=hist.slice(-60);localStorage.termHist=JSON.stringify(hist)}hi=hist.length;
 add('<i>'+esc(cwd)+' $</i> '+esc(c),'cmd');
 if(c=='clear'){out.innerHTML='';return}
 if(c=='history'){add(esc(hist.map((h,i)=>String(i+1).padStart(3)+'  '+h).join('\n')));return}
 busy=1;
 try{const r=await fetch('/os/term',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({c,cwd})});
  if(r.status==401||r.status==403){add(r.status==401?'Log in as the master on the NAS page first.':'Only the master can use the terminal.','err')}
  else{const j=await r.json();if(j.out)add(esc(j.out.replace(/\n$/,'')));cwd=j.cwd;localStorage.termCwd=cwd;prompt()}}
 catch(e){add('The board does not answer (restarting, or another app is starting). Try again in a few seconds.','err')}
 busy=0}
$('f').onsubmit=e=>{e.preventDefault();const c=inp.value;inp.value='';run(c);inp.focus()};
inp.onkeydown=e=>{if(e.key=='ArrowUp'&&hi>0){inp.value=hist[--hi];e.preventDefault()}
 else if(e.key=='ArrowDown'){hi=Math.min(hist.length,hi+1);inp.value=hist[hi]||'';e.preventDefault()}};
['help','ls','cd ..','df','mem','ps','wifi','devices','clear'].forEach(k=>{const b=document.createElement('button');b.type='button';b.textContent=k;
 b.onclick=()=>{run(k);inp.focus()};$('keys').appendChild(b)});
prompt();add('QuasiOS terminal. Type <b>help</b> for the commands. /sd = microSD, /int = internal memory.');
</script></body></html>)HTML";
#include "gz/term_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
