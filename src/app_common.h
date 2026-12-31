// Shared pieces for the apps of QuasiOS (built in, the apps inside the NAS, script apps):
//   - the web "shell": one stylesheet and one script for every app page
//     (title bar, log in, close app, toasts, in-page dialogs), served from
//     flash at /os/app.css and /os/app.js, so each app page stays small
//   - /os/tap.js, loaded by every page: taps keep the screen on, and set the board clock
//   - LCD text helpers: UTF-8 to the screen font, word wrap, colours,
//     big text that repaints only the characters that changed
// Included by main.cpp after kernel.h, before the apps.
#pragma once
#include <sys/time.h>
#include <esp_rom_crc.h>

// CRC-32 like zlib's crc32(crc, buf, len) (chainable: pass the previous result), from the chip's ROM: fast.
static uint32_t crc32Fast(uint32_t crc, const uint8_t *p, size_t n) { return esp_rom_crc32_le(crc, p, n); }
// The web pages are kept gzip-compressed (tools/gzpages.py, src/gz/): the board
// sends the bytes as they are and the phone's browser unpacks them.
static void sendGz(const char *type, const uint8_t *gz, size_t len) {
  server.sendHeader("Content-Encoding", "gzip");
  server.send_P(200, type, (PGM_P)gz, len);
}
// Raw uploads (a RequestHandler with canRaw/raw): the web server does NOT read
// the URL's ?arguments for them, so server.arg() is empty there. The pages send
// the same arguments in an "X-Args" header instead (a=1&b=2, URL-encoded).
static String rawArg(const char *name) {
  String q = "&" + server.header("X-Args") + "&", k = String("&") + name + "=";
  int i = q.indexOf(k);
  if (i < 0) return "";
  i += k.length();
  return WebServer::urlDecode(q.substring(i, q.indexOf('&', i)));
}

// ---------- clock from the phone ----------
static bool clockValid() { return time(nullptr) > 1609459200; }   // after 1 Jan 2021 = set

// ---------- file dates without a clock ----------
// Until a phone (or the internet, or a paired board) gives the time, the board's clock is at
// 1970 and every file written on the microSD would get the same wrong date: a photo replaced
// by another of the same size would then look unchanged (same size, same date) and keep its
// old thumbnail. So, like Raspberry Pi's "fake-hwclock", the board remembers the last time it
// knew (NVS "os"/"clk", saved every 10 minutes) and, without a clock, dates the files from
// there: that time + 10 minutes (it may have stayed off) + the time since the power-on.
// Dates near the truth, always growing. Only the files' dates: clockValid() stays false, so
// nothing that needs the real time (links that expire, the Trash's 30 days) is fooled.
// The FAT library asks the date through get_fattime(): -Wl,--wrap=get_fattime in
// platformio.ini sends it here.
static uint32_t fakeBase = 0;
static void fakeClockBegin() {
  prefs.begin("os", true);
  uint32_t t = prefs.getULong("clk", 0);
  prefs.end();
  fakeBase = t ? t + 600 : 0;
}
static uint32_t fakeNow() { return clockValid() ? (uint32_t)time(nullptr) : fakeBase ? fakeBase + millis() / 1000 : 0; }
static void fakeClockTick(bool now = false) {   // keeps the last time known
  static uint32_t at = 0;
  if (!now && at && millis() - at < 600000) return;
  uint32_t t = fakeNow();
  if (!t) return;
  at = millis() | 1;
  prefs.begin("os", false);
  prefs.putULong("clk", t);
  prefs.end();
}
extern "C" uint32_t __real_get_fattime(void);
extern "C" uint32_t __wrap_get_fattime(void) {
  if (clockValid() || !fakeBase) return __real_get_fattime();
  time_t t = fakeNow();
  struct tm l;
  localtime_r(&t, &l);
  return ((uint32_t)(l.tm_year - 80) << 25) | ((uint32_t)(l.tm_mon + 1) << 21) | ((uint32_t)l.tm_mday << 16) |
         ((uint32_t)l.tm_hour << 11) | ((uint32_t)l.tm_min << 5) | ((uint32_t)l.tm_sec >> 1);
}
// "14:05" or "Wed 11 Nov 26" (English names whatever the locale); "" while the clock isn't set.
static String clockText(bool time) {
  struct tm t;
  if (!clockValid() || !getLocalTime(&t, 0)) return "";
  static const char D[] = "SunMonTueWedThuFriSat", M[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  char b[16];
  if (time) snprintf(b, sizeof b, "%02d:%02d", t.tm_hour, t.tm_min);
  else snprintf(b, sizeof b, "%.3s %d %.3s %02d", D + t.tm_wday * 3, t.tm_mday, M + t.tm_mon * 3, t.tm_year % 100);
  return b;
}

// The time zone, kept in NVS (os/tz): the chip keeps the time over a restart, the zone
// would be lost. Italy's rule (summer time included) until a phone says otherwise.
static const char *TZ_IT = "CET-1CEST,M3.5.0,M10.5.0/3";
static String tzSaved() {
  prefs.begin("os", true);
  String z = prefs.getString("tz", TZ_IT);
  prefs.end();
  return z;
}
static void useTz(const String &z) { setenv("TZ", z.c_str(), 1); tzset(); }
// ms = phone's Date.now(), tzMin = its getTimezoneOffset() (minutes, UTC - local)
static void setClockFromPhone(uint64_t ms, int tzMin) {
  struct timeval now;
  gettimeofday(&now, nullptr);
  int64_t drift = (int64_t)ms - ((int64_t)now.tv_sec * 1000 + now.tv_usec / 1000);
  if (!clockValid() || drift > 2000 || drift < -2000) {    // only when it is off: no needless jumps
    struct timeval tv = {(time_t)(ms / 1000), (suseconds_t)((ms % 1000) * 1000)};
    settimeofday(&tv, nullptr);
    fakeClockTick(true);
  }
  // the phone's offset: if Italy's rule gives the same now, keep the rule (it knows summer time)
  static String cur;
  if (!cur.length()) cur = tzSaved();
  String z = TZ_IT;
  useTz(z);
  time_t t = ms / 1000;
  struct tm l, g;
  localtime_r(&t, &l);
  gmtime_r(&t, &g);
  int off = (l.tm_hour - g.tm_hour) * 60 + l.tm_min - g.tm_min;
  if (off > 720) off -= 1440;
  if (off < -720) off += 1440;
  if (off != -tzMin) {
    char tz[20];
    int a = abs(tzMin);
    snprintf(tz, sizeof tz, "LOC%c%d:%02d", tzMin >= 0 ? '+' : '-', a / 60, a % 60);   // POSIX sign = JS sign
    z = tz;
  }
  useTz(z);
  if (z != cur) {
    cur = z;
    prefs.begin("os", false);
    prefs.putString("tz", z);
    prefs.end();
  }
}

// ---------- LCD text ----------
// The built-in screen font is code page 437: it has the Italian accented
// letters (lower case) at their own codes. Everything else becomes plain ASCII.
static String lcdStr(const String &u) {
  String o;
  o.reserve(u.length());
  for (size_t i = 0; i < u.length();) {
    uint8_t c = u[i];
    uint32_t cp = c;
    int n = 1;
    if (c >= 0xF0) { cp = c & 7; n = 4; } else if (c >= 0xE0) { cp = c & 15; n = 3; } else if (c >= 0xC0) { cp = c & 31; n = 2; }
    for (int k = 1; k < n && i + k < u.length(); k++) cp = (cp << 6) | (u[i + k] & 0x3F);
    i += n;
    if (cp == '\n') { o += '\n'; continue; }
    if (cp < 0x20) continue;
    if (cp < 0x7F) { o += (char)cp; continue; }
    if (cp == 0xA0 || cp == 0x202F) { o += ' '; continue; }   // non-breaking spaces (numbers formatted by the phone)
    char m;
    switch (cp) {
      case 0xE0: m = 0x85; break; case 0xE1: m = 0xA0; break; case 0xE2: m = 0x83; break; case 0xE4: m = 0x84; break;
      case 0xE8: m = 0x8A; break; case 0xE9: m = 0x82; break; case 0xEA: m = 0x88; break; case 0xEB: m = 0x89; break;
      case 0xEC: m = 0x8D; break; case 0xED: m = 0xA1; break; case 0xEE: m = 0x8C; break; case 0xEF: m = 0x8B; break;
      case 0xF2: m = 0x95; break; case 0xF3: m = 0xA2; break; case 0xF4: m = 0x93; break; case 0xF6: m = 0x94; break;
      case 0xF9: m = 0x97; break; case 0xFA: m = 0xA3; break; case 0xFB: m = 0x96; break; case 0xFC: m = 0x81; break;
      case 0xF1: m = 0xA4; break; case 0xE7: m = 0x87; break; case 0xC7: m = 0x80; break; case 0xC9: m = 0x90; break;
      case 0xC4: m = 0x8E; break; case 0xD6: m = 0x99; break; case 0xDC: m = 0x9A; break; case 0xD1: m = 0xA5; break;
      case 0xC0: case 0xC1: case 0xC2: m = 'A'; break; case 0xC8: case 0xCA: m = 'E'; break;
      case 0xCC: case 0xCD: m = 'I'; break; case 0xD2: case 0xD3: m = 'O'; break; case 0xD9: case 0xDA: m = 'U'; break;
      case 0xB0: m = 0xF8; break;                       // degree
      case 0xA3: m = 0x9C; break; case 0xA5: m = 0x9D; break;   // pound, yen
      case 0x2018: case 0x2019: m = '\''; break;
      case 0x201C: case 0x201D: m = '"'; break;
      case 0x2013: case 0x2014: m = '-'; break;
      case 0x20AC: m = 'E'; break;
      case 0x2665: case 0x2764: m = 3; break;           // heart
      default: m = '?';
    }
    o += m;
  }
  return o;
}

// Splits into lines of at most `cols` characters, breaking at spaces and at '\n'.
static void wrapWords(const String &s, int cols, std::vector<String> &out) {
  out.clear();
  if (cols < 1) cols = 1;
  String line;
  int i = 0, n = s.length();
  while (i <= n) {
    int j = i;
    while (j < n && s[j] != ' ' && s[j] != '\n') j++;
    String word = s.substring(i, j);
    while ((int)word.length() > cols) {               // a word longer than a line: cut it
      if (line.length()) { out.push_back(line); line = ""; }
      out.push_back(word.substring(0, cols));
      word = word.substring(cols);
    }
    if (line.length() && (int)(line.length() + 1 + word.length()) > cols) { out.push_back(line); line = ""; }
    if (word.length()) line += (line.length() ? " " : "") + word;
    if (j >= n) break;
    if (s[j] == '\n') { out.push_back(line); line = ""; }
    i = j + 1;
  }
  if (line.length() || out.empty()) out.push_back(line);
}

// JSON string content that keeps the line breaks (jsonEsc turns them into spaces)
static String jsonText(const String &s) {
  String o;
  o.reserve(s.length() + 8);
  for (char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if (c == '\n') o += "\\n";
    else if ((uint8_t)c < 0x20) o += ' ';
    else o += c;
  }
  return o;
}

// "#rrggbb" -> 0xRRGGBB
static uint32_t hexRGB(const String &h) { return strtoul(h.c_str() + (h[0] == '#'), nullptr, 16) & 0xFFFFFF; }
// LCD colour with the board brightness (software dimming) and blue-light filter applied
static uint16_t lcdRGB(uint32_t rgb) {
  int f = swDim(), r = (rgb >> 16) & 255, g = (rgb >> 8) & 255, b = rgb & 255;
  if (filterMode == 1) { b = b * 35 / 100; g = g * 75 / 100; }
  return RGB565(r * f / 100, g * f / 100, b * f / 100);
}
static uint32_t hueRGB(int h) {                     // h 0..359, full saturation
  h = ((h % 360) + 360) % 360;
  int x = (h % 60) * 255 / 60, r, g, b;
  switch (h / 60) {
    case 0: r = 255; g = x; b = 0; break;
    case 1: r = 255 - x; g = 255; b = 0; break;
    case 2: r = 0; g = 255; b = x; break;
    case 3: r = 0; g = 255 - x; b = 255; break;
    case 4: r = x; g = 0; b = 255; break;
    default: r = 255; g = 0; b = 255 - x;
  }
  return (r << 16) | (g << 8) | b;
}

// Text drawn with its background (no flicker), char by char: only the visible ones.
static void lcdText(const String &s, int x, int y, int sx, int sy, uint16_t fg, uint16_t bg) {
  gfx->setTextSize(sx, sy);
  int cw = 6 * sx;
  for (int i = max(0, -x / cw); i < (int)s.length(); i++) {
    int cx = x + i * cw;
    if (cx >= W) break;
    gfx->drawChar(cx, y, s[i], fg, bg);
  }
}

// Big text that repaints only the characters that changed (clock digits).
struct BigText { String last; int x = 0, y = 0, sx = 1, sy = 1; uint16_t fg = 0; };
static void bigText(BigText &b, const String &s, int x, int y, int sx, int sy, uint16_t fg, bool force) {
  if (force || s.length() != b.last.length() || x != b.x || y != b.y || sx != b.sx || sy != b.sy || fg != b.fg) {
    if (b.last.length()) gfx->fillRect(b.x, b.y, b.last.length() * 6 * b.sx, 8 * b.sy, RGB565_BLACK);
    b.last = "";
  }
  gfx->setTextSize(sx, sy);
  for (int i = 0; i < (int)s.length(); i++)
    if (i >= (int)b.last.length() || b.last[i] != s[i]) gfx->drawChar(x + i * 6 * sx, y, s[i], fg, RGB565_BLACK);
  b.last = s; b.x = x; b.y = y; b.sx = sx; b.sy = sy; b.fg = fg;
}

// Sends an 8-bit indexed frame buffer (full screen) to the LCD. The library's
// own flush writes it pixel by pixel (~41 ms for 160x80, more than a frame at
// 30 fps); this converts 320 pixels at a time into a small buffer on the stack
// and sends each block in one SPI transfer.
static void flushIndexed(Arduino_Canvas_Indexed *cv) {
  if (!hasScreen || !cv) return;
  uint8_t *fb = cv->getFramebuffer();
  uint16_t *pal = cv->getColorIndex();
  if (!fb) return;
  uint8_t buf[640];
  int n = W * H;
  Arduino_TFT *tft = (Arduino_TFT *)gfx;
  tft->startWrite();
  tft->writeAddrWindow(0, 0, W, H);
  for (int i = 0; i < n;) {
    int m = min(320, n - i);
    for (int k = 0; k < m; k++) { uint16_t c = pal[fb[i + k]]; buf[2 * k] = c >> 8; buf[2 * k + 1] = c; }
    bus->writeBytes(buf, 2 * m);
    i += m;
  }
  tft->endWrite();
}

// Centred single line of small text (size k), cleared across the whole width.
static void lcdLine(const String &s, int y, uint16_t fg) {
  int k = K();
  gfx->fillRect(0, y, W, 8 * k, RGB565_BLACK);
  String t = s.length() > (unsigned)(W / (6 * k)) ? s.substring(0, W / (6 * k)) : s;
  lcdText(t, (W - (int)t.length() * 6 * k) / 2, y, k, k, fg, RGB565_BLACK);
}

// ---------- web shell shared by the app pages ----------
// Each page sets its colour with  <body style="--acc:#rrggbb">  and calls shell('Name').
static const char APP_CSS[] PROGMEM = R"CSS(
:root{--acc:#fff}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{--fg:color-mix(in srgb,var(--acc) 18%,#eee);--bg:color-mix(in srgb,var(--acc) 3%,#000);--card:color-mix(in srgb,var(--acc) 7%,#060606);--line:color-mix(in srgb,var(--acc) 22%,#111);--mut:color-mix(in srgb,var(--acc) 40%,#777);--red:#ff5a5a;
 margin:0;background:var(--bg);color:var(--fg);font:16px/1.4 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
button,input,select,textarea{font:inherit;color:inherit}
.wrap{max-width:640px;margin:0 auto;padding:0 14px 60px}
.hide{display:none!important}.mut{color:var(--mut)}
header{position:sticky;top:0;z-index:5;background:var(--bg);display:flex;align-items:center;gap:6px;padding:12px 0 10px}
.brand{flex:1;font-family:ui-monospace,Menlo,monospace;font-weight:700;font-size:1.15em;color:var(--acc);letter-spacing:.5px}
.ib{background:none;border:1px solid var(--line);border-radius:12px;height:42px;min-width:42px;padding:0 12px;cursor:pointer;display:inline-flex;align-items:center;justify-content:center;gap:6px}
.ib:hover{border-color:var(--acc)}.ib.x{color:var(--red)}
.close{background:var(--red);color:#000;border:0;border-radius:14px;height:48px;padding:0 18px;font-weight:700;font-size:1.05em;cursor:pointer;display:inline-flex;align-items:center;gap:8px;white-space:nowrap}
.close:active{filter:brightness(1.15)}
a.home,.top a.home{display:inline-flex;align-items:center;gap:8px;height:46px;padding:0 18px;border:2px solid var(--acc);border-radius:14px;background:color-mix(in srgb,var(--acc) 14%,transparent);color:var(--acc);font-weight:700;font-size:1.05em;text-decoration:none}
a.home b{font-size:1.35em;line-height:1}a.home:active{filter:brightness(1.2)}.hbot{margin-top:-40px}
.card{background:var(--card);border-radius:14px;padding:14px;margin:10px 0}
.btn{background:var(--line);border:0;border-radius:10px;padding:11px 14px;cursor:pointer;text-decoration:none;display:inline-block;text-align:center}
.btn.pri{background:var(--acc);color:#000;font-weight:600}.btn.dan{background:var(--red);color:#000;font-weight:600}.btn:disabled{opacity:.4}
.btns{display:flex;gap:8px;flex-wrap:wrap;margin-top:10px}.btns .btn{flex:1}
.field{display:flex;flex-direction:column;gap:5px;margin:10px 0;font-size:.85em;color:var(--mut)}
input,select,textarea{background:var(--bg);border:1px solid var(--line);border-radius:10px;padding:11px;width:100%;min-width:0}
input:focus,select:focus,textarea:focus{outline:none;border-color:var(--acc)}
input[type=range]{padding:0;accent-color:var(--acc);border:0;background:none}input[type=checkbox]{width:auto;accent-color:var(--acc)}
.two{display:grid;grid-template-columns:1fr 1fr;gap:8px}
.tabs{display:flex;background:var(--card);border-radius:12px;padding:4px;gap:4px;margin:4px 0 6px}
.tabs button{flex:1;border:0;background:none;padding:10px;border-radius:9px;cursor:pointer;color:var(--mut)}.tabs button.on{background:var(--line);color:var(--acc);font-weight:600}
.chips{display:flex;gap:8px;flex-wrap:wrap}.chips button{border:1px solid var(--line);background:none;border-radius:20px;padding:8px 14px;cursor:pointer;color:var(--mut)}
.chips button.on{border-color:var(--acc);color:var(--acc)}
.sw{display:flex;gap:10px;flex-wrap:wrap;align-items:center}.sw button{width:38px;height:38px;border-radius:19px;border:3px solid var(--card);outline:2px solid transparent;cursor:pointer}
.sw button.on{outline-color:var(--fg)}.sw input[type=color]{width:42px;height:42px;padding:0;border-radius:21px;overflow:hidden}
h3{font-size:.78em;text-transform:uppercase;letter-spacing:1px;color:var(--mut);margin:18px 0 8px}
.toast{position:fixed;left:50%;transform:translateX(-50%);top:14px;width:max-content;max-width:calc(100% - 28px);background:#000;border:1px solid var(--acc);border-radius:12px;padding:10px 16px;z-index:30;font-size:.92em;box-shadow:0 6px 20px #000a}
.toast.err{border-color:var(--red);color:#ffb0b0}
.back{position:fixed;inset:0;background:#000b;z-index:20;display:flex;align-items:flex-end;justify-content:center}
.sheet{background:var(--card);width:100%;max-width:520px;max-height:88vh;overflow:auto;border-radius:20px 20px 0 0;padding:16px 16px calc(18px + env(safe-area-inset-bottom));border:1px solid var(--line);border-bottom:0}
@media(min-width:700px){.back{align-items:center}.sheet{border-radius:18px;border-bottom:1px solid var(--line)}}
.sheet h2{font-size:1.05em;margin:0 0 8px}
#bye{position:fixed;inset:0;background:#000;z-index:50;overflow:hidden}
#bye div{position:absolute;left:0;top:42%;white-space:nowrap;font:700 3em ui-monospace,Menlo,monospace;color:#00ff41;animation:mq 2.2s linear infinite}
#bye p{position:absolute;width:100%;text-align:center;top:60%;color:#5f9a6c}@keyframes mq{from{transform:translateX(100vw)}to{transform:translateX(-100%)}}
)CSS";

static const char APP_JS[] PROGMEM = R"JS(
const $=id=>document.getElementById(id),enc=encodeURIComponent,esc=s=>String(s).replace(/[&<>"']/g,c=>'&#'+c.charCodeAt(0)+';');
let ME={},APPNAME='';
function toast(m,err){const t=$('toast');t.textContent=m;t.className='toast'+(err?' err':'');clearTimeout(toast.h);toast.h=setTimeout(()=>t.className='toast hide',2600)}
// POST; shows the board's answer (quiet = only errors). Returns the text, or null on error.
async function post(u,quiet){try{const r=await fetch(u,{method:'POST'});const t=await r.text();
 if(!r.ok){toast(r.status==401||r.status==403?'Log in to do this':t,1);return null}if(!quiet&&t)toast(t);return t}catch(e){toast('Board not reachable',1);return null}}
async function getj(u){const r=await fetch(u,{cache:'no-store'});if(r.status==401||r.status==403)throw'auth';return r.json()}
// In-page dialog: body = HTML with inputs (their ids are the keys of the result). null = cancelled.
function dlg(title,body,ok){return new Promise(res=>{const b=$('dlg');
 b.innerHTML=`<div class="sheet"><h2>${esc(title)}</h2>${body}<div class="btns"><button class="btn" id="dno">Cancel</button><button class="btn pri" id="dok">${ok||'OK'}</button></div></div>`;
 b.classList.remove('hide');const f=b.querySelector('input,textarea');if(f)f.focus();
 const done=v=>{b.classList.add('hide');b.innerHTML='';res(v)};
 $('dno').onclick=()=>done(null);b.onclick=e=>{if(e.target==b)done(null)};
 $('dok').onclick=()=>{const o={};b.querySelectorAll('input,select,textarea').forEach(i=>o[i.id]=i.type=='checkbox'?i.checked:i.value);done(o)};
 b.onkeydown=e=>{if(e.key=='Enter'&&e.target.tagName!='TEXTAREA')$('dok').click();if(e.key=='Escape')done(null)}})}
async function who(){try{ME=await getj('/os/me')}catch(e){ME={}}
 $('ubtn').textContent=ME.logged?ME.u:'Log in';$('xbtn').classList.toggle('hide',!ME.admin)}
async function login(){if(ME.logged){if(await dlg('Log out?','<p class="mut">You are logged in as '+esc(ME.u)+'.</p>','Log out'))await post('/os/logout');return who()}
 const v=await dlg('Log in','<div class="field">Name<input id="n" autocomplete="username"></div><div class="field">Password<input id="p" type="password" autocomplete="current-password"></div>','Log in');
 if(v&&await post('/os/login?n='+enc(v.n)+'&pw='+enc(v.p))!=null){await who();if(window.onLogin)onLogin()}}
// After a restart the phone may join another known Wi-Fi instead of the board's: say how to come back.
function backHint(m){return m.sta?'Not back yet? Check that this phone is on the same Wi-Fi as the board, then reload this page.':
 'Not back yet? The phone may have joined another Wi-Fi. Open its Wi-Fi settings, connect to \u201c'+(m.ap||'QuasiPC')+'\u201d, then open http://'+location.host+' again.'}
async function closeApp(){if(!await dlg('Close '+APPNAME+'?','<p class="mut">The board goes back to the home; this page follows by itself.</p>','Close'))return;
 if(await post('/os/exit',1)==null)return;$('bye').classList.remove('hide');
 setTimeout(()=>{const p=$('bye').querySelector('p');if(p)p.innerHTML=esc('Closing '+APPNAME+'...')+'<br><br>'+esc(backHint(ME))},15000);
 setTimeout(function poll(){fetch('/os/ping',{cache:'no-store',signal:AbortSignal.timeout?AbortSignal.timeout(2500):null}).then(r=>r.json()).then(j=>j.proc=='nas'?location.replace('/'):setTimeout(poll,700)).catch(()=>setTimeout(poll,1200))},1500)}
// Title bar, dialogs, toast; also gives the board the phone's clock.
function shell(name){APPNAME=name;document.body.insertAdjacentHTML('afterbegin',`<div class="wrap" style="padding-bottom:0"><header><div class="brand">${esc(name)}</div>
 <button class="ib" id="ubtn" onclick="login()">Log in</button><button class="close hide" id="xbtn" onclick="closeApp()"><span style="font-size:1.3em">&#10005;</span> Close app</button></header></div>`);
 if(document.querySelector('a.home'))document.body.insertAdjacentHTML('beforeend','<div class="wrap hbot"><a class="home" href="/"><b>&#8592;</b> Home</a></div>');   // back home also at the bottom
 document.body.insertAdjacentHTML('beforeend','<div id="toast" class="toast hide"></div><div class="back hide" id="dlg"></div><div id="bye" class="hide"><div>QuasiOS</div><p>Closing '+esc(name)+'...</p></div>');
 document.head.appendChild(Object.assign(document.createElement('script'),{src:'/os/tap.js'}));
 return who()}
)JS";

// Loaded by every page (the app pages through app.js). Every tap or key says "someone is
// here" (the screen saver restarts, a dark screen wakes up) and brings the phone's clock;
// at most every 4 s, and once when the page opens.
static const char TAP_JS[] PROGMEM = R"JS(
let tapT=0;function tap(){const n=Date.now();if(n-tapT>4000){tapT=n;fetch('/os/tap?t='+n+'&tz='+new Date().getTimezoneOffset(),{method:'POST'}).catch(()=>{})}}
['pointerdown','keydown'].forEach(e=>addEventListener(e,tap,true));tap();
)JS";
#include "gz/app_common.h"
#include "release.h"    // UPDATE_REPO: where the developer guide is
#include "gz/icons.h"   // the browser's icons (tools/gzpages.py, from assets/icons/)

static void appShellRoutes() {
  // the browser's icons (assets/icons/ -> gz/icons.h): asked by every browser by itself, kept a week
  server.on("/favicon.ico", [] { server.sendHeader("Cache-Control", "max-age=604800"); server.send_P(200, "image/x-icon", (PGM_P)FAVICON_ICO, FAVICON_ICO_LEN); });
  for (const char *p : {"/apple-touch-icon.png", "/apple-touch-icon-precomposed.png"})   // iPhone and iPad home screen
    server.on(p, [] { server.sendHeader("Cache-Control", "max-age=604800"); server.send_P(200, "image/png", (PGM_P)APPLE_ICON_PNG, APPLE_ICON_PNG_LEN); });
  // the developer guide lives on GitHub (docs/APP_DEVELOPMENT.txt) and, saved from the NAS page, on the
  // microSD (/docs/app-development.txt): not in the firmware. Old links go to GitHub.
  server.on("/os/docs/apps", [] { server.sendHeader("Location", String("https://github.com/") + UPDATE_REPO + "/blob/main/docs/APP_DEVELOPMENT.txt"); server.send(302); });
  server.on("/os/app.css", [] { server.sendHeader("Cache-Control", "max-age=600"); sendGz("text/css", APP_CSS_GZ, APP_CSS_GZ_LEN); });
  server.on("/os/app.js", [] { server.sendHeader("Cache-Control", "max-age=600"); sendGz("application/javascript", APP_JS_GZ, APP_JS_GZ_LEN); });
  server.on("/os/tap.js", [] { server.sendHeader("Cache-Control", "max-age=600"); sendGz("application/javascript", TAP_JS_GZ, TAP_JS_GZ_LEN); });
  server.on("/os/tap", HTTP_POST, [] {
    if (hasScreen) setScreen(true);
    if (einkMode) eink::phoneTapAt = millis();   // the home's pages wait (eink.h)
    uint64_t t = strtoull(server.arg("t").c_str(), nullptr, 10);
    if (t > 1609459200000ULL) {   // a board without a clock takes it from anybody, then only from users who can read
      checkAuth();
      if (!clockValid() || baseLevel() >= P_READ) setClockFromPhone(t, server.arg("tz").toInt());
    }
    server.send(204);
  });
}
