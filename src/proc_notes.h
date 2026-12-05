// App "Noticine" (notes) of QuasiOS: write notes on the phone, saved straight to the
// microSD as Markdown files in /.sys/notes/<title>.md (readable from the NAS and
// from any computer). Basic formatting, kept as plain Markdown:
//   **bold**   *italic*   <u>underline</u>   ~~strikethrough~~
// The page saves by itself a moment after you stop typing.
// The board's screen shows which note is open and how long it is.
// Included by main.cpp after app_common.h.
#pragma once
#include <algorithm>

namespace notes {

static const char *DIR = "/.sys/notes";
static const size_t MAXNOTE = 32 * 1024;

static String pathOf(const String &n) { return String(DIR) + "/" + n + ".md"; }
static bool validNote(const String &n) {
  if (!n.length() || n.length() > 48 || n[0] == '.' || n[0] == ' ') return false;
  for (char c : n) if (strchr("/\\:*?\"<>|", c) || (uint8_t)c < 0x20) return false;
  return true;
}

// what the screen shows
static String cur;            // note being edited
static uint32_t words = 0, bytes = 0;
static String savedAt;
static bool full = true;

static uint32_t countWords(const String &s) {
  uint32_t n = 0;
  bool in = false;
  for (char c : s) {
    bool w = !isspace((unsigned char)c) && c != '*' && c != '~';
    if (w && !in) n++;
    in = w;
  }
  return n;
}

static void draw() {
  if (!hasScreen || !screenOn) return;
  static uint32_t at = 0;
  int k = K();
  static int mx = 0;
  if (full) {
    full = false;
    gfx->fillScreen(RGB565_BLACK);
    lcdText("NOTICINE", 2, 2, k, k, C_MID, RGB565_BLACK);
    gfx->drawFastHLine(0, 11 * k, W, C_DIM);
    mx = -9999;   // forces the title to be drawn
    String b = cur.length() ? String(words) + " words  " + fmtSize(bytes) : String("no note open");
    lcdLine(b, H - 20 * k, C_FG);
    lcdLine(savedAt.length() ? "saved " + savedAt : String(""), H - 10 * k, C_MID);
  }
  // the title, big; scrolls if it doesn't fit
  if (millis() - at < 40) return;
  at = millis();
  String t = lcdStr(cur.length() ? cur : String("open the app"));
  int sx = constrain(W / max(1, (int)t.length() * 6), 2 * k, 3 * k), tw = t.length() * 6 * sx, y = 14 * k + (H - 34 * k - 8 * sx) / 2;
  if (tw <= W) { if (mx != (W - tw) / 2) { mx = (W - tw) / 2; gfx->fillRect(0, y, W, 8 * sx, RGB565_BLACK); lcdText(t, mx, y, sx, sx, C_HI, RGB565_BLACK); } }
  else {
    mx -= 2;
    if (mx < -tw) mx = W;
    lcdText(t, mx, y, sx, sx, C_HI, RGB565_BLACK);
    if (mx + tw < W) gfx->fillRect(max(0, mx + tw), y, 3, 8 * sx, RGB565_BLACK);
  }
  // a blinking caret in the corner: "someone is writing"
  gfx->fillRect(W - 4 * k, 2, 2 * k, 8 * k, (millis() / 500) % 2 ? C_FG : RGB565_BLACK);
}

static void stamp() {
  struct tm t;
  char b[8] = "";
  if (clockValid() && getLocalTime(&t, 0)) strftime(b, sizeof b, "%H:%M", &t);
  savedAt = b;
}

// ---------- phone page ----------
static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Noticine</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
.list{background:var(--card);border-radius:14px;overflow:hidden}.n{display:flex;gap:10px;align-items:center;padding:14px;border-bottom:1px solid var(--line);cursor:pointer}
.n:last-child{border:0}.n b{flex:1;font-weight:500;word-break:break-word}.n small{color:var(--mut);white-space:nowrap}
.bar{display:flex;gap:8px;align-items:center}.bar input{flex:1;font-weight:600}
.tool{display:flex;gap:6px;margin:10px 0;position:sticky;top:64px;z-index:3;background:var(--bg);padding:4px 0}
.tool button{flex:1;height:44px;border-radius:10px;border:1px solid var(--line);background:var(--card);cursor:pointer;font-size:1.1em}
.tool button.on{border-color:var(--acc);color:var(--acc)}
#ed{min-height:55vh;background:var(--card);border-radius:14px;padding:14px;outline:none;font-size:1.05em;line-height:1.55;word-break:break-word}
#ed:empty:before{content:'Start writing...';color:var(--mut)}#st{font-size:.8em;color:var(--mut);white-space:nowrap}
.empty{padding:30px;text-align:center;color:var(--mut)}
</style></head>
<body style="--acc:#b26bff"><div class="wrap">
<div id="lv"><div class="btns" style="margin:4px 0 12px"><button class="btn pri" onclick="newNote()">+ New note</button></div><div class="list" id="list"></div></div>
<div id="ev" class="hide">
 <div class="bar"><button class="ib" onclick="back()" title="All notes">&larr;</button><input id="ti" maxlength="48" placeholder="Title"><span id="st"></span></div>
 <div class="tool"><button data-c="bold" title="Bold"><b>B</b></button><button data-c="italic" title="Italic"><i>I</i></button>
 <button data-c="underline" title="Underline"><u>U</u></button><button data-c="strikeThrough" title="Strikethrough"><s>S</s></button>
 <button onclick="zoom(-1)" title="Smaller text">A&minus;</button><button onclick="zoom(1)" title="Bigger text" style="font-size:1.3em">A+</button>
 <button onclick="delNote()" title="Delete this note" style="flex:.7;color:var(--red)">&#128465;</button></div>
 <div id="ed" contenteditable="true"></div>
</div></div>
<script src="/os/app.js?1"></script><script>
let CUR=null,T=0,dirty=false;
// ---- Markdown <-> editor ----
function inl(s){const k=[];s=s.replace(/\\([\\*~<_])/g,(m,c)=>{k.push(c);return '\u0001'+(k.length-1)+'\u0002'});s=esc(s)
 .replace(/&#60;u&#62;(.+?)&#60;\/u&#62;/g,'<u>$1</u>').replace(/\*\*\*(.+?)\*\*\*/g,'<b><i>$1</i></b>').replace(/\*\*(.+?)\*\*/g,'<b>$1</b>').replace(/~~(.+?)~~/g,'<s>$1</s>').replace(/\*(.+?)\*/g,'<i>$1</i>');
 return s.replace(/\u0001(\d+)\u0002/g,(m,i)=>esc(k[i]))}
const toHtml=md=>md.replace(/\r/g,'').split('\n').map(l=>'<div>'+(l?inl(l):'<br>')+'</div>').join('');
function toMd(n){let o='';for(const c of n.childNodes){
 if(c.nodeType==3){o+=c.nodeValue.replace(/\u00a0/g,' ').replace(/[\\*~<]/g,'\\$&');continue}if(c.nodeType!=1)continue;
 const t=c.tagName,s=c.style||{};if(t=='BR'){o+='\n';continue}
 let a='',z='';const add=(x,y)=>{a=x+a;z+=y||x};
 if(t=='B'||t=='STRONG'||+s.fontWeight>=600||s.fontWeight=='bold')add('**');if(t=='I'||t=='EM'||s.fontStyle=='italic')add('*');
 if(t=='U'||(s.textDecoration||'').includes('underline'))add('<u>','</u>');if(t=='S'||t=='STRIKE'||t=='DEL'||(s.textDecoration||'').includes('line-through'))add('~~');
 const blk=t=='DIV'||t=='P'||t=='LI'||/^H\d$/.test(t);if(blk&&o&&!o.endsWith('\n'))o+='\n';
 const inner=toMd(c);o+=inner.trim()?a+inner+z:inner}
 return o}
// ---- list ----
let L=[];
async function list(){try{L=await getj('/api/notes')}catch(e){$('list').innerHTML='<div class="empty">Log in to see the notes</div>';return}
 L.sort((a,b)=>b.t-a.t);$('list').innerHTML=L.length?L.map((x,i)=>`<div class="n" onclick="openNote(L[${i}].n)"><b>${esc(x.n)}</b><small>${x.t?new Date(x.t*1000).toLocaleDateString():''}</small></div>`).join(''):'<div class="empty">No notes yet</div>'}
async function openNote(n){const r=await fetch('/api/note?n='+enc(n),{cache:'no-store'});if(!r.ok)return toast(await r.text(),1);
 CUR=n;$('ti').value=n;$('ed').innerHTML=toHtml(await r.text());show(1);$('st').textContent='';post('/api/note/open?n='+enc(n),1)}
function show(e){$('lv').classList.toggle('hide',!!e);$('ev').classList.toggle('hide',!e)}
async function back(){await saveNow();CUR=null;show(0);list();post('/api/note/open?n=',1)}
async function newNote(){const d=new Date(),p=v=>String(v).padStart(2,'0'),b='Note '+d.getFullYear()+'-'+p(d.getMonth()+1)+'-'+p(d.getDate())+' '+p(d.getHours())+'.'+p(d.getMinutes());
 const has=t=>L.some(x=>x.n.toLowerCase()==t.toLowerCase());let t=b;for(let i=2;has(t);i++)t=b+' ('+i+')';   // never the title of another note
 CUR=null;$('ti').value=t;$('ed').innerHTML='';show(1);dirty=true;await saveNow();$('ed').focus()}
async function delNote(){if(!CUR||!await dlg('Delete "'+CUR+'"?','<p class="mut">The file is deleted from the board.</p>','Delete'))return;
 if(await post('/api/note/del?n='+enc(CUR))!=null){CUR=null;dirty=false;show(0);list()}}
// ---- saving ----
function changed(){dirty=true;$('st').textContent='...';clearTimeout(T);T=setTimeout(saveNow,1500)}
async function saveNow(leaving){clearTimeout(T);if(!dirty)return;const ti=$('ti').value.trim();if(!ti){$('st').textContent='needs a title';return}
 dirty=false;$('st').textContent='saving';
 try{const r=await fetch('/api/note?n='+enc(ti)+(CUR?(CUR!=ti?'&old='+enc(CUR):''):'&new=1'),{method:'POST',keepalive:!!leaving,headers:{'Content-Type':'text/plain'},body:toMd($('ed'))});
  const t=await r.text();if(!r.ok){dirty=true;$('st').textContent='not saved';return toast(r.status==401||r.status==403?'Log in to save':t,1)}CUR=ti;$('st').textContent='saved'}
 catch(e){dirty=true;$('st').textContent='not saved';toast('Board not reachable',1)}}
// text zoom (this phone only), also with two fingers on the note
let Z=+localStorage.nz||1.05;function zoom(d,abs){Z=Math.min(2.6,Math.max(.8,abs?d:Z+d*.15));$('ed').style.fontSize=Z+'em';localStorage.nz=Z}zoom(Z,1);
let pinch=0;$('ed').addEventListener('touchstart',e=>{if(e.touches.length==2)pinch=[Math.hypot(e.touches[0].clientX-e.touches[1].clientX,e.touches[0].clientY-e.touches[1].clientY),Z]},{passive:true});
$('ed').addEventListener('touchmove',e=>{if(pinch&&e.touches.length==2){e.preventDefault();const d=Math.hypot(e.touches[0].clientX-e.touches[1].clientX,e.touches[0].clientY-e.touches[1].clientY);zoom(pinch[1]*d/pinch[0],1)}},{passive:false});
$('ed').addEventListener('touchend',()=>pinch=0);
$('ed').oninput=changed;$('ti').oninput=changed;
document.querySelectorAll('.tool button[data-c]').forEach(b=>{b.onmousedown=e=>e.preventDefault();b.onclick=()=>{document.execCommand(b.dataset.c);changed();marks()}});
function marks(){document.querySelectorAll('.tool button[data-c]').forEach(b=>b.classList.toggle('on',document.queryCommandState(b.dataset.c)))}
document.addEventListener('selectionchange',marks);
window.addEventListener('pagehide',()=>saveNow(1));document.addEventListener('visibilitychange',()=>{if(document.hidden)saveNow(1)});   // keepalive: it gets there even if the page closes
window.onLogin=list;shell('Noticine').then(list);
</script></body></html>)HTML";
#include "gz/proc_notes.h"   // the same pages, gzip-compressed (tools/gzpages.py)

static void start() {
  if (appCanSave()) mkdirs(appFS(), DIR);
  server.on("/", [] { sendGz("text/html", PAGE_GZ, PAGE_GZ_LEN); });
  server.on("/api/notes", HTTP_GET, [] {
    if (!need(P_READ)) return;
    String j = "[";
    File d = appCanSave() ? appFS().open(DIR) : File();
    int n = 0;
    for (File f = d ? d.openNextFile() : File(); f && n < 200; f = d.openNextFile()) {
      String nm = baseName(f.name());
      if (!f.isDirectory() && nm.endsWith(".md")) {
        j += String(n++ ? "," : "") + "{\"n\":\"" + jsonEsc(nm.substring(0, nm.length() - 3)) + "\",\"s\":" + String(f.size()) +
             ",\"t\":" + String((uint32_t)f.getLastWrite()) + "}";
      }
      f.close();
    }
    if (d) d.close();
    server.send(200, "application/json", j + "]");
  });
  server.on("/api/note", HTTP_GET, [] {
    if (!need(P_READ)) return;
    String n = server.arg("n");
    File f = validNote(n) && appCanSave() ? appFS().open(pathOf(n), "r") : File();
    if (!f) { server.send(404, "text/plain", "Note not found"); return; }
    server.streamFile(f, "text/plain; charset=utf-8");
    f.close();
  });
  server.on("/api/note", HTTP_POST, [] {
    if (!need(P_WRITE)) return;
    if (!appCanSave()) { server.send(409, "text/plain", "No microSD and no internal memory: nowhere to save"); return; }
    String n = server.arg("n"), old = server.arg("old");
    n.trim();
    const String &body = server.arg("plain");
    if (!validNote(n)) { server.send(400, "text/plain", "Title: up to 48 characters, no / \\ : * ? \" < > |"); return; }
    if (body.length() > MAXNOTE) { server.send(413, "text/plain", "Note too long (max 32 KB)"); return; }
    fs::FS &fs = appFS();
    bool renamed = old.length() && old != n;
    bool caseOnly = renamed && old.equalsIgnoreCase(n);   // the card doesn't tell "Note" from "note": the same file
    if ((renamed && !caseOnly || (!old.length() && server.hasArg("new"))) && fs.exists(pathOf(n))) {
      server.send(409, "text/plain", "Another note has this title"); return;
    }
    if (caseOnly && validNote(old) && fs.exists(pathOf(old))) {   // write the new name, not over the old file's
      String tmp = String(DIR) + "/.ren.tmp";
      fs.remove(tmp);
      if (!fs.rename(pathOf(old), tmp) || !fs.rename(tmp, pathOf(n))) { server.send(500, "text/plain", "Can't rename the note"); return; }
      renamed = false;
    }
    File f = fs.open(pathOf(n), "w");
    if (!f) { server.send(500, "text/plain", "Can't write the file"); return; }
    size_t w = f.print(body);
    f.close();
    storeChanged();
    if (w != body.length()) { server.send(507, "text/plain", "Card full? Only part of the note was saved"); return; }
    if (renamed && validNote(old)) fs.remove(pathOf(old));   // only once the new file is safely written
    cur = n; words = countWords(body); bytes = body.length();
    stamp();
    full = true;
    server.send(200, "text/plain", "Saved");
  });
  server.on("/api/note/open", HTTP_POST, [] {   // which note the screen shows ("" = none)
    if (!need(P_READ)) return;
    String n = server.arg("n");
    cur = validNote(n) ? n : String("");
    words = bytes = 0;
    savedAt = "";
    File f = cur.length() && appCanSave() ? appFS().open(pathOf(cur), "r") : File();
    if (f) { bytes = f.size(); String s = f.readString(); words = countWords(s); f.close(); }
    full = true;
    server.send(200, "text/plain", "");
  });
  server.on("/api/note/del", HTTP_POST, [] {
    if (!need(P_WRITE)) return;
    String n = server.arg("n");
    if (!validNote(n) || !appCanSave() || !appFS().remove(pathOf(n))) { server.send(404, "text/plain", "Note not found"); return; }
    storeChanged();
    if (cur == n) { cur = ""; savedAt = ""; full = true; }
    server.send(200, "text/plain", "Note deleted");
  });
}

static void tick() { draw(); }
static void stop() { cur = ""; savedAt = ""; }
static void redraw() { full = true; }

}  // namespace notes
