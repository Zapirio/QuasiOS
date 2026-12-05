// App "Clock" of QuasiOS: date and time (taken from the phone), timer and
// stopwatch, big on the board's screen. The phone page switches between the
// three and drives them; the BOOT button works too:
//   short press = start / pause (timer, stopwatch), stop the alarm; on the clock: next mode
//   long press  = next mode
// Timing runs on the board (millis), the page only shows it. With no screen on the
// board the clock face (the time, big on the screen) has no point: it is left out,
// and the timer and the stopwatch work from the page (the timer rings on the phone).
// Included by main.cpp after app_common.h.
#pragma once

namespace clk {

enum Mode : uint8_t { CLOCK, TIMER, WATCH };
static uint8_t mode = CLOCK;
static bool h24 = true;

// timer
static const uint32_t TMAX = (99 * 3600 + 59 * 60 + 59) * 1000UL;   // 99:59:59
static uint32_t tDur = 5 * 60000, tLeft = 5 * 60000, tEnd = 0;   // tEnd: millis() when it rings (running)
static bool tRun = false, tRing = false;
static uint32_t ringSince = 0;
// stopwatch
static uint32_t sAcc = 0, sFrom = 0;   // time counted before the last start; millis() at the last start
static bool sRun = false;
static std::vector<uint32_t> laps;     // total time at each lap

static uint32_t timerLeft() { return tRun ? (int32_t)(tEnd - millis()) > 0 ? tEnd - millis() : 0 : tLeft; }
static uint32_t watchNow() { return sAcc + (sRun ? millis() - sFrom : 0); }

static void savePrefs() {
  prefs.begin("clk", false);
  prefs.putUChar("m", mode);
  prefs.putBool("h24", h24);
  prefs.putULong("dur", tDur);
  prefs.end();
}

// ---------- actions (web and BOOT button) ----------
static void timerStart() { if (tRun || tRing) return; if (!tLeft) tLeft = tDur; tEnd = millis() + tLeft; tRun = true; }
static void timerPause() { if (!tRun) return; tLeft = timerLeft(); tRun = false; }
static void timerReset() { tRun = tRing = false; tLeft = tDur; }
static void watchStart() { if (!sRun) { sFrom = millis(); sRun = true; } }
static void watchStop() { if (sRun) { sAcc = watchNow(); sRun = false; } }
static void setMode(uint8_t m);

// ---------- screen ----------
static BigText big;
static String lastLine;
static int lastBar = -1;
static bool full = true;      // repaint everything
static uint32_t drawAt = 0;

static String two(int v) { char b[4]; snprintf(b, sizeof b, "%02d", v); return b; }
static String fmtDur(uint32_t ms, bool tenths) {
  uint32_t s = ms / 1000, h = s / 3600, m = (s / 60) % 60;
  s %= 60;
  String o = h ? String(h) + ":" + two(m) + ":" + two(s) : String(m) + ":" + two(s);
  if (tenths && !h) o += "." + String((ms / 100) % 10);
  return o;
}

static void bottomLine(const String &s, uint16_t c) {
  if (!full && s == lastLine) return;
  lastLine = s;
  lcdLine(s, H - 8 * K() - 1, c);
}
static void bar(int pct) {
  int k = K(), h = 4 * k, y = H - h, w = (W - 2) * pct / 100;
  if (!full && w == lastBar) return;
  lastBar = w;
  gfx->fillRect(1, y, w, h, C_FG);
  gfx->fillRect(1 + w, y, W - 2 - w, h, C_DIM);
}
// The big line, as wide as the screen allows, in the space above the bottom line.
static void bigLine(const String &s, uint16_t c) {
  int k = K(), area = H - 8 * k - 4;
  int sx = max(1, min(W / ((int)s.length() * 6), area / 8));
  int sy = max(sx, area / 8);
  int x = (W - (int)s.length() * 6 * sx) / 2, y = max(0, (area - 7 * sy) / 2);
  bigText(big, s, x, y, sx, sy, c, full);
}

static const char *DAYS[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char *MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

static void draw() {
  if (!hasScreen || !screenOn) return;
  if (full) { gfx->fillScreen(RGB565_BLACK); big.last = ""; lastLine = ""; lastBar = -1; }
  if (tRing) {                                          // alarm: the whole screen flashes
    bool on = (millis() / 350) % 2;
    static int was = -1;
    if (full || on != was) {
      was = on;
      gfx->fillScreen(on ? C_FG : RGB565_BLACK);
      String t = "TIME!";
      int sx = min(W / 30, (H - 4) / 8);
      lcdText(t, (W - 30 * sx) / 2, (H - 7 * sx) / 2, sx, sx, on ? RGB565_BLACK : C_HI, on ? C_FG : RGB565_BLACK);
      big.last = "";
    }
    full = false;
    return;
  }
  if (mode == CLOCK) {
    struct tm t;
    if (!clockValid() || !getLocalTime(&t, 0)) {
      bigLine("--:--", C_DIM);
      bottomLine("open the app to set it", C_MID);
    } else {
      int hh = h24 ? t.tm_hour : (t.tm_hour % 12 ? t.tm_hour % 12 : 12);
      String s = (h24 ? two(hh) : String(hh)) + (t.tm_sec % 2 ? " " : ":") + two(t.tm_min);
      bigLine(s, C_HI);
      String d = String(DAYS[t.tm_wday]) + " " + t.tm_mday + " " + MONTHS[t.tm_mon] + " " + (t.tm_year + 1900);
      if (!h24) d += t.tm_hour < 12 ? " AM" : " PM";
      bottomLine(d, C_FG);
    }
  } else if (mode == TIMER) {
    uint32_t left = timerLeft();
    bigLine(fmtDur(left + (tRun ? 999 : 0), false), tRun ? C_HI : C_MID);   // round up while counting down
    bar(tDur ? (int)((uint64_t)(tDur - min(left, tDur)) * 100 / tDur) : 0);
  } else {
    uint32_t e = watchNow();
    bigLine(fmtDur(e, true), sRun ? C_HI : C_MID);
    String l = laps.empty() ? String(sRun ? "running" : e ? "stopped" : "stopwatch")
                            : "lap " + String(laps.size()) + "  " + fmtDur(laps.back() - (laps.size() > 1 ? laps[laps.size() - 2] : 0), true);
    bottomLine(l, C_FG);
  }
  full = false;
}

static void setMode(uint8_t m) {
  mode = m % 3;
  if (!hasScreen && mode == CLOCK) mode = TIMER;   // no screen: no clock face
  savePrefs();
  full = true;
}

// ---------- phone page ----------
static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Clock</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
.big{font:700 3.6em ui-monospace,Menlo,monospace;text-align:center;color:var(--acc);margin:18px 0 4px;letter-spacing:2px}
.sm{text-align:center;color:var(--mut)}.laps{font-family:ui-monospace,Menlo,monospace;margin-top:14px}.laps div{display:flex;justify-content:space-between;padding:6px 2px;border-bottom:1px solid var(--line)}
.ring{background:var(--acc);color:#000;border-radius:14px;padding:18px;text-align:center;font-weight:700;font-size:1.3em;margin:10px 0;cursor:pointer}
.dial{display:flex;justify-content:center;align-items:center;gap:2px;margin:14px 0 4px;user-select:none;-webkit-user-select:none}
.dial .g{display:flex;flex-direction:column;align-items:center;gap:4px}
.dial .d{font:700 3.3em ui-monospace,Menlo,monospace;color:var(--acc);line-height:1.1}.dial .run{color:var(--fg)}
.dial .c{font:700 2.6em ui-monospace,Menlo,monospace;color:var(--mut);padding-bottom:22px}
.dial button{width:74px;height:46px;border:1px solid var(--line);background:var(--card);border-radius:12px;font-size:1.2em;color:var(--acc);cursor:pointer;touch-action:manipulation}
.dial button:active{background:var(--line)}.dial small{color:var(--mut);font-size:.75em}
.go{display:block;width:100%;height:76px;margin-top:16px;border:0;border-radius:18px;background:var(--acc);color:#000;font-size:1.6em;font-weight:700;cursor:pointer}
.go:active{filter:brightness(1.15)}.go.pause{background:var(--line);color:var(--acc)}
</style></head>
<body style="--acc:#f08c1e"><div class="wrap">
<div class="tabs"><button id="m0" onclick="mode(0)">Clock</button><button id="m1" onclick="mode(1)">Timer</button><button id="m2" onclick="mode(2)">Stopwatch</button></div>
<div id="ring" class="ring hide" onclick="op('tstop')">Time's up! &mdash; tap to stop</div>
<div id="p0"><div class="big" id="now">--:--</div><div class="sm" id="date"></div>
 <h3>Format</h3><div class="chips"><button id="f24" onclick="op('h24&v=1')">24 hours</button><button id="f12" onclick="op('h24&v=0')">12 hours (AM/PM)</button></div>
 <p class="mut" style="font-size:.85em">The board takes the date and time from this phone every time you open the page.</p></div>
<div id="p1" class="hide">
 <div class="dial" id="dial"></div>
 <button class="go" id="tgo" onclick="op(D.t.run?'tpause':'tstart')">Start</button>
 <div class="btns"><button class="btn" onclick="op('treset')">Reset</button></div>
 <p class="mut" style="font-size:.82em;text-align:center">Tap the arrows to change hours, minutes and seconds (hold to go faster). They work while it runs too.</p></div>
<div id="p2" class="hide"><div class="big" id="sw">0:00.0</div>
 <button class="go" id="sgo" onclick="op(D.s.run?'sstop':'sstart')">Start</button>
 <div class="btns"><button class="btn" onclick="op('slap')">Lap</button><button class="btn" onclick="op('sreset')">Reset</button></div>
 <div class="laps" id="laps"></div></div>
<p class="mut" style="font-size:.8em;margin-top:24px" id="bt">Board button: short press = start / pause, long press = next mode.</p>
</div>
<script src="/os/app.js?1"></script><script>
let D=null,at=0,beepAt=0,pend=0,pendT=0,busy=0;const two=v=>String(v).padStart(2,'0'),MAX=(99*3600+59*60+59)*1000;
function fmt(ms,ten){const s=Math.floor(ms/1000),h=Math.floor(s/3600),m=Math.floor(s/60)%60;let o=h?h+':'+two(m)+':'+two(s%60):m+':'+two(s%60);if(ten&&!h)o+='.'+Math.floor(ms/100)%10;return o}
async function op(o){busy++;await post('/api/clk?op='+o,1);busy--;poll()}
function mode(m){op('mode&m='+m)}
async function poll(){if(pend||busy)return;try{const d=await getj('/api/clk');if(pend||busy)return;D=d;at=performance.now();draw()}catch(e){}}
function beep(){try{const a=new(window.AudioContext||webkitAudioContext)(),o=a.createOscillator(),g=a.createGain();o.frequency.value=880;o.connect(g);g.connect(a.destination);g.gain.value=.2;o.start();o.stop(a.currentTime+.25)}catch(e){}if(navigator.vibrate)navigator.vibrate(200)}
// the timer dial: hours : minutes : seconds, an arrow above and below each
const U=[[3600000,'hours','dh'],[60000,'min','dm'],[1000,'sec','ds']];
$('dial').innerHTML=U.map((u,i)=>(i?'<span class="c">:</span>':'')+`<div class="g"><button data-ms="${u[0]}" aria-label="${u[1]} up">&#9650;</button><span class="d" id="${u[2]}">00</span><button data-ms="-${u[0]}" aria-label="${u[1]} down">&#9660;</button><small>${u[1]}</small></div>`).join('');
const tLeft=()=>!D?0:Math.max(0,D.t.left-(D.t.run?performance.now()-at:0));
function adj(ms){if(!D)return;const l=tLeft(),base=D.t.run?l:Math.round(l/1000)*1000,n=Math.min(MAX,Math.max(1000,base+ms));
 if(n==base)return;pend+=n-base;D.t.left=D.t.run?D.t.left+(n-base):n;if(D.t.ring){D.t.ring=0}draw();
 clearTimeout(pendT);pendT=setTimeout(flush,400)}
async function flush(){const a=pend;pend=0;if(a)await op('tadj&ms='+a)}
let rep=0,repT=0;
$('dial').addEventListener('pointerdown',e=>{const b=e.target.closest('button');if(!b)return;e.preventDefault();const ms=+b.dataset.ms;adj(ms);
 clearTimeout(repT);clearInterval(rep);repT=setTimeout(()=>rep=setInterval(()=>adj(ms),110),450)});
['pointerup','pointerleave','pointercancel'].forEach(t=>$('dial').addEventListener(t,()=>{clearTimeout(repT);clearInterval(rep)}));
$('dial').addEventListener('contextmenu',e=>e.preventDefault());
function draw(){if(!D)return;const dt=performance.now()-at;
 if(D.scr===0){$('m0').classList.add('hide');$('bt').textContent='This board has no screen: the clock face is left out, the timer and the stopwatch work here (the timer rings on this phone).'}
 for(let i=0;i<3;i++){$('m'+i).classList.toggle('on',D.m==i);$('p'+i).classList.toggle('hide',D.m!=i)}
 const n=new Date();$('now').textContent=D.h24?two(n.getHours())+':'+two(n.getMinutes())+':'+two(n.getSeconds()):n.toLocaleTimeString('en-US');
 $('date').textContent=n.toLocaleDateString('en-GB',{weekday:'long',day:'numeric',month:'long',year:'numeric'});
 $('f24').classList.toggle('on',!!D.h24);$('f12').classList.toggle('on',!D.h24);
 const s=Math.floor((tLeft()+(D.t.run?999:0))/1000);[Math.floor(s/3600),Math.floor(s/60)%60,s%60].forEach((v,i)=>{const e=$(U[i][2]);e.textContent=two(v);e.classList.toggle('run',!!D.t.run)});
 const g=$('tgo');g.textContent=D.t.run?'Pause':D.t.left<D.t.dur?'Resume':'Start';g.classList.toggle('pause',!!D.t.run);
 $('sw').textContent=fmt(D.s.el+(D.s.run?dt:0),1);const h=$('sgo');h.textContent=D.s.run?'Stop':D.s.el?'Resume':'Start';h.classList.toggle('pause',!!D.s.run);
 $('laps').innerHTML=D.s.laps.map((t,i)=>`<div><span>Lap ${i+1}</span><span>${fmt(t-(i?D.s.laps[i-1]:0),1)}</span><span class="mut">${fmt(t,1)}</span></div>`).reverse().join('');
 $('ring').classList.toggle('hide',!D.t.ring);if(D.t.ring&&performance.now()-beepAt>1000){beepAt=performance.now();beep()}}
shell('Clock').then(poll);setInterval(poll,1000);setInterval(draw,100);
</script></body></html>)HTML";
#include "gz/proc_clock.h"   // the same pages, gzip-compressed (tools/gzpages.py)

static void start() {
  prefs.begin("clk", true);
  mode = prefs.getUChar("m", CLOCK) % 3;
  h24 = prefs.getBool("h24", true);
  tDur = tLeft = constrain(prefs.getULong("dur", tDur), 1000UL, TMAX);
  prefs.end();
  if (!hasScreen && mode == CLOCK) mode = TIMER;
  server.on("/", [] { sendGz("text/html", PAGE_GZ, PAGE_GZ_LEN); });
  server.on("/api/clk", HTTP_GET, [] {
    if (!need(P_READ)) return;
    String j = "{\"m\":" + String(mode) + ",\"scr\":" + (hasScreen ? "1" : "0") + ",\"h24\":" + (h24 ? "1" : "0") + ",\"set\":" + (clockValid() ? "1" : "0") +
               ",\"t\":{\"dur\":" + String(tDur) + ",\"left\":" + String(timerLeft()) + ",\"run\":" + (tRun ? "1" : "0") +
               ",\"ring\":" + (tRing ? "1" : "0") + "},\"s\":{\"el\":" + String(watchNow()) + ",\"run\":" + (sRun ? "1" : "0") + ",\"laps\":[";
    for (size_t i = 0; i < laps.size(); i++) j += (i ? "," : "") + String(laps[i]);
    server.send(200, "application/json", j + "]}}");
  });
  server.on("/api/clk", HTTP_POST, [] {
    if (!need(P_WRITE)) return;
    String op = server.arg("op");
    if (op == "mode") setMode(server.arg("m").toInt());
    else if (op == "h24") { h24 = server.arg("v") == "1"; savePrefs(); full = true; }
    else if (op == "tset") {
      uint32_t ms = constrain(server.arg("ms").toInt(), 1000L, (long)TMAX);
      tDur = tLeft = ms; tRun = tRing = false;
      savePrefs();
      if (mode != TIMER) setMode(TIMER);
    }
    else if (op == "tstart") { timerStart(); if (mode != TIMER) setMode(TIMER); }
    else if (op == "tpause") timerPause();
    else if (op == "treset") timerReset();
    else if (op == "tadj") {   // the arrows: + or - some time; before the start it changes the timer itself
      int32_t a = server.arg("ms").toInt();
      if (tRing) { tRing = false; tLeft = tDur; full = true; }
      bool fresh = !tRun && tLeft == tDur;
      int64_t l = constrain((int64_t)timerLeft() + a, (int64_t)1000, (int64_t)TMAX);
      if (tRun) tEnd = millis() + (uint32_t)l; else tLeft = l;
      if (fresh) { tDur = l; savePrefs(); } else tDur = max(tDur, (uint32_t)l);
    }
    else if (op == "tstop") { tRing = false; tLeft = tDur; full = true; }
    else if (op == "sstart") { watchStart(); if (mode != WATCH) setMode(WATCH); }
    else if (op == "sstop") watchStop();
    else if (op == "slap") { if (sRun && laps.size() < 99) laps.push_back(watchNow()); }
    else if (op == "sreset") { sRun = false; sAcc = 0; laps.clear(); }
    else { server.send(400, "text/plain", "Unknown"); return; }
    server.send(200, "text/plain", "");
  });
}

static void tick() {
  if (tRun && (int32_t)(millis() - tEnd) >= 0) {   // time's up
    tRun = false; tLeft = 0; tRing = true; ringSince = millis(); full = true;
    if (hasScreen && !screenOn) setScreen(true);
  }
  if (tRing && millis() - ringSince > 60000) { tRing = false; tLeft = tDur; full = true; }   // stops by itself after a minute
  uint32_t every = mode == WATCH && sRun ? 50 : 100;
  if (millis() - drawAt >= every) { drawAt = millis(); draw(); }
}
static void stop() {}
static void redraw() { full = true; }
static void button(BtnEvent e) {
  if (e == BTN_LONG) { if (!tRing) setMode(mode + 1); return; }
  if (tRing) { tRing = false; tLeft = tDur; full = true; return; }
  if (mode == CLOCK) setMode(TIMER);
  else if (mode == TIMER) tRun ? timerPause() : timerStart();
  else sRun ? watchStop() : watchStart();
}

}  // namespace clk
