// The page of the Screen Recorder (/os/screen; the board side is screencap.h): the board's
// screen, live and big, on a phone, tablet or computer, a screenshot (PNG) and a recording
// (a video made by the browser: WebM, or MP4 on Safari). It works whatever app runs (the
// address is under /os/). Master only. Included by os.h.
#pragma once

static const char SCREEN_HTML[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Screen Recorder</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
#xbtn{display:none!important}.top a{color:var(--mut);text-decoration:none;font-size:.9em}
.view{background:#000;border-radius:14px;padding:10px;text-align:center;margin:10px 0;position:relative}
#cv{max-width:100%;image-rendering:pixelated;image-rendering:crisp-edges;display:block;margin:0 auto;background:#000}
.rec{position:absolute;top:14px;left:16px;color:#fff;font:600 .85em ui-monospace,Menlo,monospace;background:#c0182acc;border-radius:8px;padding:3px 8px}
.rec i{display:inline-block;width:9px;height:9px;border-radius:50%;background:#fff;margin-right:6px;animation:bl 1s steps(2) infinite}
@keyframes bl{50%{opacity:0}}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin:8px 0}.row .btn{flex:1;min-width:9em}
.row label{display:flex;gap:6px;align-items:center;font-size:.9em;color:var(--mut)}
.st{padding:10px 14px;border-radius:12px;background:var(--card);margin:8px 0;font-size:.9em}
.card p{margin:6px 0}.sh.on{background:#16a34a;color:#fff;border-color:#16a34a}
.url{display:block;word-break:break-all;background:var(--bg);padding:6px 8px;border-radius:8px;margin:4px 0;user-select:all}code{font-family:ui-monospace,Menlo,monospace;font-size:.88em}
</style></head>
<body style="--acc:#ef4444"><div class="wrap">
<div class="top"><a class="home" href="/"><b>&#8592;</b> Home</a></div>
<div class="view"><canvas id="cv" width="160" height="80"></canvas><span class="rec hide" id="rec"><i></i><span id="rt">0:00</span></span></div>
<div class="st" id="st">Connecting...</div>
<div class="row">
 <button class="btn pri" id="bRec" onclick="rec()">&#9210;&#65039; Record</button>
 <button class="btn" id="bShot" onclick="shot()">&#128247; Screenshot</button>
</div>
<div class="row">
 <label>Frames a second <select id="fps" onchange="FPS=+this.value"><option>2</option><option selected>5</option><option>10</option><option>15</option></select></label>
 <label>Zoom <select id="zm" onchange="ZOOM=+this.value;size()"><option value="0" selected>fit</option><option>2</option><option>4</option><option>6</option><option>8</option></select></label>
</div>
<div class="card"><div class="row"><button class="btn sh" id="bSh" onclick="share()">&#128225; Share screen: off</button></div>
<div id="shInfo" class="hide"><p>Other devices on this network can now take the screen, <b>with no password</b>:</p>
<code class="url" id="uBmp"></code>
<p>A video from a computer without a screen (Linux, Raspberry Pi; it needs Python 3 and ffmpeg), with <a href="https://github.com/Zapirio/QuasiOS/blob/main/tools/screen_record.py" target="_blank">screen_record.py</a>:</p>
<code class="url" id="uCmd"></code>
<p class="mut" style="font-size:.85em">Stays on also after a restart, until you turn it off here.</p></div></div>
<div class="card"><p><b>What it shows:</b> what the board's screen shows, whatever app is open, also while you use the board from another phone. Nothing changes on the board.</p>
<p><b>Record</b> makes the video in this browser (WebM; MP4 on iPhone and Mac) and saves it here when you stop. <b>Screenshot</b> saves a PNG, zoomed and sharp.</p>
<p class="mut" style="font-size:.85em">While this page is open the board keeps a copy of its screen in memory (<span id="kb">25</span> KB), freed 20 s after you close it. More frames a second keep the board busier: 5 is plenty for most apps, 10-15 for the games. Programs can take the picture too: <code>/os/screen.bmp</code> (BMP; with the master's login, or with no login while the screen is shared).</p></div>
</div>
<script src="/os/app.js?1"></script>
<script>
// $, esc, toast and shell come from /os/app.js
let FPS=5,ZOOM=0,VER=-1,W=160,H=80,IMG=null,REC=null,CHUNKS=[],T0=0,RUN=false,FAILS=0,shown=false;
const cv=$('cv'),g=cv.getContext('2d'),small=document.createElement('canvas'),sg=small.getContext('2d');
small.width=W;small.height=H;
function size(){const z=ZOOM||Math.max(1,Math.floor(Math.min(innerWidth-60,1200)/W));cv.width=W*z;cv.height=H*z;g.imageSmoothingEnabled=false;draw()}
addEventListener('resize',()=>{if(!ZOOM)size()});
function draw(){if(!IMG)return;g.imageSmoothingEnabled=false;g.drawImage(small,0,0,cv.width,cv.height)}
// the board's BMP (16-bit 5-6-5, top-down) into pixels
function bmp(buf){const d=new DataView(buf),off=d.getUint32(10,true),w=d.getInt32(18,true),h=Math.abs(d.getInt32(22,true)),row=(w*2+3)&~3;
 if(w!=W||h!=H){W=w;H=h;small.width=W;small.height=H;$('kb').textContent=Math.round(W*H*2/1024);size()}
 const im=sg.createImageData(W,H),p=im.data;
 for(let y=0;y<H;y++){let o=off+y*row,q=y*W*4;for(let x=0;x<W;x++,o+=2,q+=4){const c=d.getUint16(o,true);
  p[q]=(c>>11)*255/31|0;p[q+1]=(c>>5&63)*255/63|0;p[q+2]=(c&31)*255/31|0;p[q+3]=255}}
 sg.putImageData(im,0,0);IMG=1;draw()}
async function loop(){
 if(RUN)return;RUN=true;
 for(;;){const t=Date.now();
  if(!document.hidden||REC){
   try{const r=await fetch('/os/screen.bmp?v='+VER,{cache:'no-store'});
    if(r.status==401||r.status==403){$('st').textContent=r.status==401?'Log in as the master to see the screen.':'Only the master can see the board\'s screen.';RUN=false;return}
    if(r.status==200){VER=+(r.headers.get('X-Frame')||0);bmp(await r.arrayBuffer());FAILS=0;status(r)}
    else if(r.status==204){FAILS=0;status(r)}
    else{$('st').textContent=await r.text();FAILS++}
   }catch(e){FAILS++;$('st').textContent='The board doesn\'t answer: trying again...'}}
  await new Promise(ok=>setTimeout(ok,Math.max(20,1000/FPS-(Date.now()-t))+(FAILS?2000:0)))}}
function status(r){const app=r.headers.get('X-App')||'',on=r.headers.get('X-Screen')!='0';
 $('st').innerHTML='&#128994; Live: <b>'+esc(app)+'</b> on the screen ('+W+'×'+H+')'+(on?'':' &middot; the board\'s screen is off now (screen saver): this is the last picture')}
function stamp(){const d=new Date(),p=n=>String(n).padStart(2,'0');return d.getFullYear()+p(d.getMonth()+1)+p(d.getDate())+'-'+p(d.getHours())+p(d.getMinutes())+p(d.getSeconds())}
function save(blob,name){const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download=name;document.body.appendChild(a);a.click();setTimeout(()=>{URL.revokeObjectURL(a.href);a.remove()},4000)}
function shot(){if(!IMG)return toast('No picture yet',true);cv.toBlob(b=>{save(b,'QuasiPC-screen-'+stamp()+'.png');toast('Screenshot saved')},'image/png')}
function rec(){
 if(REC){REC.stop();return}
 if(!cv.captureStream||!window.MediaRecorder)return toast('This browser can\'t record video: try Chrome, Edge, Firefox or Safari',true);
 const types=['video/mp4;codecs=avc1','video/webm;codecs=vp9','video/webm;codecs=vp8','video/webm','video/mp4'],type=types.find(t=>MediaRecorder.isTypeSupported(t))||'';
 const ext=/mp4/.test(type)?'mp4':'webm';
 try{REC=new MediaRecorder(cv.captureStream(Math.max(FPS,10)),type?{mimeType:type,videoBitsPerSecond:4e6}:{})}catch(e){return toast('Can\'t record: '+e.message,true)}
 CHUNKS=[];REC.ondataavailable=e=>{if(e.data.size)CHUNKS.push(e.data)};
 REC.onstop=()=>{const b=new Blob(CHUNKS,{type:REC.mimeType||type||'video/webm'});REC=null;$('rec').classList.add('hide');$('bRec').innerHTML='&#9210;&#65039; Record';
  if(b.size){save(b,'QuasiPC-screen-'+stamp()+'.'+ext);toast('Video saved ('+Math.round(b.size/1024)+' KB)')}};
 REC.start(1000);T0=Date.now();$('rec').classList.remove('hide');$('bRec').innerHTML='&#9209;&#65039; Stop and save';tick()}
function tick(){if(!REC)return;const s=Math.floor((Date.now()-T0)/1000);$('rt').textContent=Math.floor(s/60)+':'+String(s%60).padStart(2,'0');
 draw();setTimeout(tick,1000/Math.max(FPS,10))}   // the stream needs the canvas painted now and then, also when the screen doesn't change
document.addEventListener('visibilitychange',()=>{if(!document.hidden)loop()});
let SH=0;
function shShow(){const b=$('bSh');b.classList.toggle('on',!!SH);b.innerHTML='&#128225; Share screen: '+(SH?'on':'off');$('shInfo').classList.toggle('hide',!SH);
 const u=location.origin+'/os/screen.bmp';$('uBmp').textContent=u;$('uCmd').textContent='python3 screen_record.py '+location.origin+' --fps 10 --out video.mp4'}
async function share(){try{const r=await fetch('/os/screen/share?on='+(SH?0:1),{cache:'no-store'});if(!r.ok)throw Error(await r.text());SH=(await r.json()).on;shShow();toast(SH?'Screen shared':'Screen no longer shared')}catch(e){toast('Can\'t change it: '+e.message,true)}}
async function shLoad(){try{const r=await fetch('/os/screen/share',{cache:'no-store'});if(r.ok){SH=(await r.json()).on;shShow()}}catch(e){}}
window.onLogin=()=>{RUN=false;loop();shLoad()};
shell('Screen Recorder').then(()=>{size();loop();shLoad()});
</script></body></html>)HTML";

#include "gz/screen_html.h"   // the same page, gzip-compressed (tools/gzpages.py)
