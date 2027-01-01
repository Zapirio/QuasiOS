// Script apps of QuasiOS: apps made by others, kept on the microSD and run by
// a Lua 5.4 interpreter (lib/lua). Design: docs/SCRIPT_APPS_DESIGN.md.
//
//   /.sys/apps/<id>/app.json   description (name, icon, permissions...)
//                  /main.lua   the script
//                  /page.html  its phone page (optional), other files
//                  /data/      the ONLY folder the script can write to
//                  /.ok        written by the system when the master approves
//                              the permissions (the script can't touch it)
//
// One process here ("qs::proc") runs whichever script app was chosen: its id
// is "@<app id>". The script lives in a cage:
//   - no io / os / debug / package modules, no dofile / loadfile, load() of
//     text only (no bytecode), string.dump removed;
//   - RAM limit (MEM_LIMIT): past it the script gets an error, never the board;
//   - time limit per call (50 ms, 500 ms for start/stop): an instruction hook
//     stops scripts that would freeze the Wi-Fi and the web server;
//   - each system module exists only if app.json asks for its permission.
// Its web page runs in an isolated frame (iframe sandbox + CSP sandbox): it
// has no access to the login and can only call /app/api/*, with a token the
// frame (a system page) hands to it. Requests marked "Origin: null" (isolated
// pages) get no rights anywhere else (accounts.h).
// Included by main.cpp after app_common.h, before os.h.
#pragma once
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "lan.h"         // lan.*: wake a PC, is a device on, its MAC
#include "nasdata.h"     // nas.*: the place of Weather, the symbols of BTC etc., prices
#ifndef QUASIOS_BT
#include "audio.h"       // the board's microphone (/app/mic) and speaker, if set up
#else
namespace aud {          // QuasiOS-BT: no audio (its IRAM is full with Bluetooth; apps with the mic run in QuasiOS)
static bool micPresent() { return false; }
static bool speakerPresent() { return false; }
static void sendMicWav(WebServer &s, int) { s.send(409, "text/plain", "No microphone in QuasiOS-BT"); }
}
#endif
#include <hal/gpio_ll.h>   // pins.spiwrite: straight to the GPIO registers (the driver call is ~10x slower)
#ifdef QUASIOS_BT
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <BLEAdvertising.h>
#endif

namespace qs {

static const char *ROOT = "/.sys/apps";
static String launchArg;                         // qa.openApp(id, arg): handed to that app's page once (/app/info)
static const int API = 1;                        // version of the functions offered to scripts
static const size_t MEM_LIMIT = 96 * 1024;
static const uint32_t DATA_QUOTA = 8UL << 20;    // the app's data/ folder
static const size_t APP_FILE_MAX = 16 * 1024 * 1024, APP_TOTAL_MAX = 32 * 1024 * 1024;   // apps live on the microSD only (written and read in pieces: no RAM)
static const int APP_FILES_MAX = 64;

// ---------- permissions ----------
enum : uint16_t { PM_SCREEN = 1, PM_BUTTON = 2, PM_WEB = 4, PM_STORAGE = 8, PM_WIFISCAN = 16, PM_BLUETOOTH = 32, PM_PINS = 64, PM_FILES = 128, PM_LAN = 256, PM_NAS = 512, PM_MIC = 1024 };
static const char *const PERM_ID[] = {"screen", "button", "web", "storage", "wifi-scan", "bluetooth", "pins", "files", "lan", "nas", "microphone"};
static const char *const PERM_WORDS[] = {"draw on the board's screen", "use the board's button", "have a page on your phone",
                                         "keep its own files on the microSD", "scan the Wi-Fi networks nearby", "use Bluetooth: see the devices nearby and act as a beacon (it opens in about 20 seconds)",
                                         "use the board's free pins: buttons, sensors, motors, touch screens (I2C)",
                                         "read and change your files on the microSD from its page (not the system's, nor the Vault)",
                                         "wake the computers of your home network and see which devices are on",
                                         "read the place of Weather and the symbols of BTC etc., and ask their prices (no keys or passwords)",
                                         "listen with the board's microphone, when you ask it from its page"};
static const int NPERM = 11;

// ---------- a small JSON reader (app.json here, json.decode for scripts below) ----------
struct JReader {
  const char *p, *end;
  String err;
  int depth = 0;
  JReader(const char *s, size_t n) : p(s), end(s + n) {}
  void ws() { while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++; }
  bool fail(const char *m) { if (!err.length()) err = m; return false; }
  bool lit(const char *w) { size_t n = strlen(w); if ((size_t)(end - p) < n || strncmp(p, w, n)) return false; p += n; return true; }
  static void utf8(String &o, uint32_t c) {
    if (c < 0x80) o += (char)c;
    else if (c < 0x800) { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); }
    else if (c < 0x10000) { o += (char)(0xE0 | c >> 12); o += (char)(0x80 | ((c >> 6) & 63)); o += (char)(0x80 | (c & 63)); }
    else { o += (char)(0xF0 | c >> 18); o += (char)(0x80 | ((c >> 12) & 63)); o += (char)(0x80 | ((c >> 6) & 63)); o += (char)(0x80 | (c & 63)); }
  }
  bool hex4(uint32_t &v) {
    if (end - p < 4) return false;
    v = 0;
    for (int i = 0; i < 4; i++) { char c = *p++; v <<= 4; if (isdigit((unsigned char)c)) v |= c - '0'; else if (isxdigit((unsigned char)c)) v |= (tolower(c) - 'a' + 10); else return false; }
    return true;
  }
  bool str(String &o) {               // at the opening quote
    if (p >= end || *p != '"') return fail("a text was expected");
    p++;
    o = "";
    while (p < end && *p != '"') {
      char c = *p++;
      if ((uint8_t)c < 0x20) return fail("control character in a text");
      if (c != '\\') { o += c; continue; }
      if (p >= end) break;
      c = *p++;
      switch (c) {
        case '"': o += '"'; break; case '\\': o += '\\'; break; case '/': o += '/'; break;
        case 'b': o += '\b'; break; case 'f': o += '\f'; break; case 'n': o += '\n'; break;
        case 'r': o += '\r'; break; case 't': o += '\t'; break;
        case 'u': {
          uint32_t v, lo;
          if (!hex4(v)) return fail("bad \\u escape");
          if (v >= 0xD800 && v < 0xDC00 && end - p >= 6 && p[0] == '\\' && p[1] == 'u') { p += 2; if (!hex4(lo)) return fail("bad \\u escape"); v = 0x10000 + ((v - 0xD800) << 10) + (lo - 0xDC00); }
          utf8(o, v);
          break;
        }
        default: return fail("bad escape in a text");
      }
    }
    if (p >= end) return fail("a text is not closed");
    p++;
    return true;
  }
  bool num(double &v) {
    const char *s = p;
    if (p < end && *p == '-') p++;
    while (p < end && (isdigit((unsigned char)*p) || *p == '.' || *p == 'e' || *p == 'E' || *p == '+' || *p == '-')) p++;
    if (p == s) return fail("a value was expected");
    char b[32];
    size_t n = min((size_t)(p - s), sizeof b - 1);
    memcpy(b, s, n); b[n] = 0;
    char *e;
    v = strtod(b, &e);
    return *e == 0 || fail("bad number");
  }
  bool skip() {                       // any value
    ws();
    if (p >= end) return fail("unexpected end");
    if (++depth > 32) return fail("nested too deep");
    bool ok = true;
    if (*p == '"') { String s; ok = str(s); }
    else if (*p == '{' || *p == '[') {
      char close = *p == '{' ? '}' : ']';
      p++; ws();
      if (p < end && *p == close) p++;
      else for (;;) {
        if (close == '}') { String k; ws(); if (!str(k)) { ok = false; break; } ws(); if (p >= end || *p++ != ':') { ok = fail("':' expected"); break; } }
        if (!skip()) { ok = false; break; }
        ws();
        if (p < end && *p == ',') { p++; continue; }
        if (p < end && *p == close) { p++; break; }
        ok = fail("',' expected"); break;
      }
    } else if (lit("true") || lit("false") || lit("null")) {}
    else { double d; ok = num(d); }
    depth--;
    return ok;
  }
};

// ---------- app.json ----------
struct Manifest {
  String id, name, version, author, icon, color, cat, desc;
  String img;                         // "icon": "icon.png" = a picture of the app (PNG, JPEG, WebP, max 32 KB)
  int api = 0;
  uint8_t hw = 0;
  uint16_t perms = 0;
  String err;                         // "" = can run
};

static int cps(const String &s) { int n = 0; for (char c : s) n += ((uint8_t)c & 0xC0) != 0x80; return n; }
static bool plainText(const String &s, int maxChars) {
  if (cps(s) > maxChars) return false;
  for (char c : s) if ((uint8_t)c < 0x20) return false;
  return true;
}
static bool validId(const String &id) {
  if (id.length() < 2 || id.length() > 24) return false;
  for (char c : id) if (!(islower((unsigned char)c) || isdigit((unsigned char)c) || c == '-')) return false;
  return id[0] != '-';
}
// Icon: 1-4 characters, given to the page as numeric HTML entities (never raw text).
static String iconHtml(const String &s) {
  String o;
  int n = 0;
  for (size_t i = 0; i < s.length() && n < 4;) {
    uint8_t c = s[i];
    uint32_t cp; int len;
    if (c < 0x80) { cp = c; len = 1; } else if ((c & 0xE0) == 0xC0) { cp = c & 31; len = 2; } else if ((c & 0xF0) == 0xE0) { cp = c & 15; len = 3; } else { cp = c & 7; len = 4; }
    if (i + len > s.length()) break;
    for (int k = 1; k < len; k++) cp = cp << 6 | (s[i + k] & 63);
    i += len;
    if (cp < 0x20 || cp == 0x7F) continue;
    o += "&#" + String(cp) + ";";
    n++;
  }
  return o.length() ? o : String("&#129513;");   // a puzzle piece
}
static String appPath(const String &id) { return String(ROOT) + "/" + id; }
static bool isBuiltin(const String &id);         // os.h knows the table

static bool parseManifest(const String &json, const String &folder, Manifest &m) {
  m = Manifest();
  JReader r(json.c_str(), json.length());
  r.ws();
  if (r.p >= r.end || *r.p != '{') { m.err = "app.json is not a JSON object"; return false; }
  r.p++;
  String key, s;
  for (;;) {
    r.ws();
    if (r.p < r.end && *r.p == '}') { r.p++; break; }
    if (!r.str(key)) break;
    r.ws();
    if (r.p >= r.end || *r.p++ != ':') { r.fail("':' expected"); break; }
    r.ws();
    if (r.p < r.end && *r.p == '"') {
      if (!r.str(s)) break;
      if (key == "id") m.id = s; else if (key == "name") m.name = s; else if (key == "version") m.version = s;
      else if (key == "author") m.author = s; else if (key == "icon") m.icon = s; else if (key == "color") m.color = s;
      else if (key == "category") m.cat = s; else if (key == "description") m.desc = s;
    } else if (r.p < r.end && *r.p == '[' && (key == "hardware" || key == "permissions")) {
      r.p++;
      for (;;) {
        r.ws();
        if (r.p < r.end && *r.p == ']') { r.p++; break; }
        if (!r.str(s)) break;
        if (key == "hardware") {
          // "screen": a screen it can draw on, which for a script app is an LCD (on an e-ink it
          // would show only its name); without it the app must work on its page alone.
          if (s == "screen" || s == "lcd") m.hw |= HW_SCREEN; else if (s == "sdcard") m.hw |= HW_SDCARD;
          else if (s == "microphone") m.hw |= HW_MIC; else if (s == "speaker") m.hw |= HW_SPEAKER;
          else if (s == "rgb-led") m.hw |= HW_RGBLED; else if (s == "light") m.hw |= HW_LIGHT;
          else if (!m.err.length()) m.err = "it needs hardware QuasiOS doesn't know: " + s;
        } else {
          int k = 0;
          while (k < NPERM && s != PERM_ID[k]) k++;
          if (k < NPERM) m.perms |= 1 << k;
          else if (!m.err.length()) m.err = "it asks for a permission QuasiOS doesn't know: " + s;
        }
        r.ws();
        if (r.p < r.end && *r.p == ',') r.p++;
      }
    } else if (key == "api") {
      double d;
      if (!r.num(d)) break;
      m.api = (int)d;
    } else if (!r.skip()) break;
    r.ws();
    if (r.p < r.end && *r.p == ',') r.p++;
  }
  if (r.err.length()) { m.err = "app.json: " + r.err; return false; }
  m.name.trim();
  if (!validId(m.id)) m.err = "the id in app.json must be 2-24 lowercase letters, digits and -";
  else if (folder.length() && m.id != folder) m.err = "the id in app.json (" + m.id + ") is not the folder's name";
  else if (isBuiltin(m.id)) m.err = "its id is the same as a built-in app's";
  else if (!m.name.length() || !plainText(m.name, 24)) m.err = "the name must be 1-24 characters";
  else if (!plainText(m.desc, 300)) m.err = "the description must be at most 300 characters, on one line";
  else if (!plainText(m.author, 40)) m.err = "the author must be at most 40 characters";
  else if (!plainText(m.version, 12)) m.err = "the version must be at most 12 characters";
  else if (!plainText(m.cat, 20)) m.err = "the category must be at most 20 characters";
  else if (m.api < 1) m.err = "app.json has no \"api\" number";
  else if (m.api > API) m.err = "it needs a newer QuasiOS (api " + String(m.api) + ")";
  bool hexOk = m.color.length() == 7 && m.color[0] == '#';
  for (int i = 1; hexOk && i < 7; i++) hexOk = isxdigit((unsigned char)m.color[i]);
  if (!hexOk) m.color = "#cccccc";
  {                                    // "icon" is an emoji, or the name of a picture of the app
    String lo = m.icon;
    lo.toLowerCase();
    bool pic = (lo.endsWith(".png") || lo.endsWith(".jpg") || lo.endsWith(".jpeg") || lo.endsWith(".webp")) && m.icon.length() <= 40;
    for (char c : m.icon) if (!(isalnum((unsigned char)c) || c == '.' || c == '_' || c == '-')) pic = false;
    if (pic && m.icon[0] != '.') { m.img = m.icon; m.icon = ""; }
  }
  m.icon = iconHtml(m.icon);
  if (!m.cat.length()) m.cat = "More apps";
  m.hw |= HW_SDCARD;                   // script apps live on the card
  return !m.err.length();
}
static String readSmall(const String &path, size_t max) {
  File f = SD.open(path, "r");
  if (!f) return "";
  String s;
  if (f.size() <= max) s = f.readString();
  f.close();
  return s;
}
static bool loadManifest(const String &id, Manifest &m) {
  if (!validId(id)) { m = Manifest(); m.err = "bad app id"; return false; }
  String j = readSmall(appPath(id) + "/app.json", 4096);
  if (!j.length()) { m = Manifest(); m.id = id; m.err = "app.json is missing (or bigger than 4 KB)"; return false; }
  bool ok = parseManifest(j, id, m);
  if (ok && !SD.exists(appPath(id) + "/main.lua")) { m.err = "main.lua is missing"; ok = false; }
  return ok;
}
static bool approved(const Manifest &m) {
  String s = readSmall(appPath(m.id) + "/.ok", 16);
  return s.length() && (uint16_t)s.toInt() == m.perms;
}
static void approve(const Manifest &m) {
  File f = SD.open(appPath(m.id) + "/.ok", "w");
  if (f) { f.print(m.perms); f.close(); }
}
static String permWords(uint16_t perms) {
  String j = "[";
  for (int k = 0; k < NPERM; k++) if (perms & (1 << k)) j += String(j.length() > 1 ? "," : "") + "\"" + PERM_WORDS[k] + "\"";
  return j + "]";
}

// ---------- the process "running script app" ----------
static char pId[28] = "@", pName[48] = "Script app", pIcon[48] = "&#129513;", pColor[8] = "#cccccc";
static Manifest man;
static void start(); static void tick(); static void stop(); static void redraw(); static void button(BtnEvent e);
static Proc proc = {pId, pName, pIcon, "", -1, pColor, SVC_SD | SVC_MDNS | SVC_NTP, 4,
                    start, tick, stop, redraw, nullptr, button, "", HW_SDCARD};
static bool isMine(const Proc *p) { return p == &proc; }
// Point the process at app `id`. Before the card is mounted (at boot) only the
// name kept in NVS is known: start() reads app.json.
static void choose(const String &id, const String &name) {
  snprintf(pId, sizeof pId, "@%s", id.c_str());
  snprintf(pName, sizeof pName, "%s", name.length() ? name.c_str() : id.c_str());
}
static bool chooseChecked(const String &id, Manifest &m) {
  bool ok = loadManifest(id, m);
  choose(id, m.name);
  snprintf(pIcon, sizeof pIcon, "%s", m.icon.c_str());
  snprintf(pColor, sizeof pColor, "%s", m.color.c_str());
  proc.hw = m.hw;
  return ok;
}

// ---------- runtime state ----------
static lua_State *L = nullptr;
static String appId, err;               // err: why the app stopped ("" = running)
static size_t memUsed = 0, memPeak = 0;
static uint32_t callStart = 0, callLimit = 50, tickAt = 0;
static std::vector<String> logLines;
static bool drew = false, full = true;
static int scanState = 0;                // wifi.scan(): 0 idle, 1 running, 2 done

static String dataDir() { return appPath(appId) + "/data"; }
static void logLine(const String &s) {
  Serial.printf("app %s: %s\n", appId.c_str(), s.c_str());
  logLines.push_back(s.substring(0, 300));
  if (logLines.size() > 30) logLines.erase(logLines.begin());
}
static void logFile(const String &s) {
  String p = "/.sys/logs/" + appId + ".log";
  mkdirs(SD, "/.sys/logs");
  File f = SD.open(p, "r");
  bool big = f && f.size() > 16384;
  if (f) f.close();
  if (big) SD.remove(p);
  f = SD.open(p, "a");
  if (f) { struct tm t; if (getLocalTime(&t, 0)) f.printf("%04d-%02d-%02d %02d:%02d ", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min); f.println(s); f.close(); }
}

static void *alloc(void *, void *ptr, size_t osize, size_t nsize) {
  if (!ptr) osize = 0;                  // then osize only tells the kind of object
  if (nsize == 0) { free(ptr); memUsed -= osize; return nullptr; }
  if (nsize > osize && memUsed - osize + nsize > MEM_LIMIT) return nullptr;   // Lua turns this into "not enough memory"
  void *q = realloc(ptr, nsize);
  if (q) { memUsed = memUsed - osize + nsize; if (memUsed > memPeak) memPeak = memUsed; }
  return q;
}
static void hook(lua_State *l, lua_Debug *) {
  if (millis() - callStart > callLimit) luaL_error(l, "took longer than %d ms: split the work into smaller steps", (int)callLimit);
}

static void drawError() {
  if (!hasScreen || !screenOn) return;
  int k = K();
  gfx->fillScreen(RGB565_BLACK);
  lcdText("APP ERROR", 1, 1, k, k, RGB565_RED, RGB565_BLACK);
  std::vector<String> lines;
  wrapWords(lcdStr(err), W / (6 * k), lines);
  for (size_t i = 0; i < lines.size() && (int)(11 + i * 9) * k < H; i++) lcdText(lines[i], 1, (11 + i * 9) * k, k, k, C_FG, RGB565_BLACK);
}
static void drawIdle() {             // the app didn't draw anything (or has no screen permission)
  if (!hasScreen || !screenOn) return;
  int k = K();
  gfx->fillScreen(RGB565_BLACK);
  lcdLine(lcdStr(man.name.length() ? man.name : appId), H / 2 - 10 * k, C_HI);
  lcdLine(man.perms & PM_WEB ? "open it on your phone" : "running", H / 2 + 4 * k, C_MID);
}
static void closeState();
static void fail(const String &m) {
  err = m;
  logLine("ERROR " + m);
  logFile("error: " + m);
  closeState();
  memUsed = 0;
  if (scanState) { WiFi.scanDelete(); scanState = 0; }
  drawError();
}

// Every contact with the interpreter goes through lua_pcall: an error outside
// a protected call would abort() the whole board. `fn` runs protected, with
// the time limit; false = it failed (the app is stopped) or did nothing.
static bool protect(lua_CFunction fn, uint32_t limit) {
  if (!L) return false;
  lua_settop(L, 0);
  lua_pushcfunction(L, fn);              // a light C function: allocates nothing
  callStart = millis(); callLimit = limit;
  if (lua_pcall(L, 0, 1, 0) != LUA_OK) {
    String m = lua_tostring(L, -1) ? lua_tostring(L, -1) : "error";
    lua_settop(L, 0);
    fail(m);
    return false;
  }
  bool r = lua_toboolean(L, -1);
  lua_settop(L, 0);
  return r;
}
// Calls the script's global function `name` (if it has one), with one argument.
static const char *trName = "";
static int trKind = 0;                   // 0 no argument, 1 integer, 2 text
static lua_Integer trInt = 0;
static const char *trStr = "";
static int trampoline(lua_State *l) {
  if (lua_getglobal(l, trName) != LUA_TFUNCTION) { lua_pushboolean(l, 0); return 1; }
  if (trKind == 1) lua_pushinteger(l, trInt); else if (trKind == 2) lua_pushstring(l, trStr);
  lua_call(l, trKind ? 1 : 0, 0);
  lua_pushboolean(l, 1);
  return 1;
}
static bool callGlobal(const char *name, uint32_t limit) { trName = name; trKind = 0; return protect(trampoline, limit); }
static bool callGlobal(const char *name, lua_Integer v, uint32_t limit) { trName = name; trKind = 1; trInt = v; return protect(trampoline, limit); }
static bool callGlobal(const char *name, const char *v, uint32_t limit) { trName = name; trKind = 2; trStr = v; return protect(trampoline, limit); }
static void pinsRelease();
static void frameFree();
static void lampOff();
static void closeState() {               // __gc functions of the script may run here: give them a time limit too
  if (!L) return;
  callStart = millis(); callLimit = 200;
  lua_close(L);
  L = nullptr;
  frameFree();
  lampOff();
  pinsRelease();                         // stopped, or stopped by an error: the pins go back to rest
}

// ---------- system functions for scripts ----------
static bool canDraw() { return hasScreen && screenOn; }
// screen.frame(true): drawing goes to a picture in RAM (W*H*2 bytes, 25 KB on QuasiPC) and
// screen.show() puts it on the screen in one go: moving pictures without flicker (games).
static Arduino_GFX *frameCv = nullptr;
static Arduino_GFX *G() { return frameCv ? frameCv : gfx; }
static void frameFree() { delete frameCv; frameCv = nullptr; }
static int sFrame(lua_State *l) {
  bool on = lua_toboolean(l, 1);
  if (!on) { frameFree(); lua_pushboolean(l, 1); return 1; }
  if (!frameCv && hasScreen && !einkMode) {
    if ((uint32_t)W * H * 2 <= 80 * 1024) {
      auto *c = new (std::nothrow) Arduino_Canvas(W, H, gfx);
      if (c && !c->begin(GFX_SKIP_OUTPUT_BEGIN)) { delete c; c = nullptr; }
      frameCv = c;
    } else {
      auto *c = new (std::nothrow) Arduino_Canvas_Indexed(W, H, gfx);
      if (c && !c->begin(GFX_SKIP_OUTPUT_BEGIN)) { delete c; c = nullptr; }
      frameCv = c;
    }
  }
  lua_pushboolean(l, frameCv != nullptr);
  return 1;
}
static int sShow(lua_State *l) {
  if (frameCv && canDraw()) { frameCv->flush(); screenKeep(); }
  return 0;
}
static uint16_t colorArg(lua_State *l, int i, uint16_t def) { return lua_isnoneornil(l, i) ? def : (uint16_t)luaL_checkinteger(l, i); }
// screen.paper(title, line [, bits, w, h]): on an e-ink screen, what the app shows instead of its
// name (a picture of 1 bit a pixel, rows of (w+7)/8 bytes, set = black; then the title and the line).
// -> true if shown (an e-ink), false elsewhere (an LCD: draw as usual).
static int sPaper(lua_State *l) {
  String t = String(luaL_optstring(l, 1, "")).substring(0, 40), s = String(luaL_optstring(l, 2, "")).substring(0, 60);
  size_t n = 0;
  const char *b = luaL_optlstring(l, 3, nullptr, &n);
  int w = (int)luaL_optinteger(l, 4, 0), h = (int)luaL_optinteger(l, 5, 0);
  if (b && (w <= 0 || h <= 0 || w > 400 || h > 400 || n < (size_t)((w + 7) / 8) * h)) luaL_error(l, "screen.paper: the picture needs (w+7)/8*h bytes");
  bool ok = einkMode && isMine(osProc);
  if (ok) eink::paper(t, s, (const uint8_t *)b, w, h);
  lua_pushboolean(l, ok);
  return 1;
}
static int sClear(lua_State *l) { uint16_t c = colorArg(l, 1, RGB565_BLACK); if (canDraw()) G()->fillScreen(c); drew = true; return 0; }
static int sText(lua_State *l) {
  size_t n;
  const char *s = luaL_checklstring(l, 1, &n);
  int x = luaL_checkinteger(l, 2), y = luaL_checkinteger(l, 3), sz = constrain((int)luaL_optinteger(l, 4, 1), 1, 32);
  uint16_t fg = colorArg(l, 5, C_FG), bg = colorArg(l, 6, RGB565_BLACK);
  int tall = constrain((int)luaL_optinteger(l, 7, sz), 1, 32);   // taller than wide, like the dashboard's figures
  String t = lcdStr(String(s).substring(0, 120));
  if (canDraw()) { Arduino_GFX *g = gfx; gfx = G(); lcdText(t, x, y, sz, tall, fg, bg); gfx = g; }   // bg == fg: no background
  drew = true;
  lua_pushinteger(l, (lua_Integer)t.length() * 6 * sz);   // its width in pixels
  return 1;
}
static int sTextWidth(lua_State *l) { size_t n; const char *s = luaL_checklstring(l, 1, &n); int sz = constrain((int)luaL_optinteger(l, 2, 1), 1, 32); lua_pushinteger(l, (lua_Integer)lcdStr(String(s)).length() * 6 * sz); return 1; }
static int sFill(lua_State *l) {
  int x = luaL_checkinteger(l, 1), y = luaL_checkinteger(l, 2), w = luaL_checkinteger(l, 3), h = luaL_checkinteger(l, 4);
  uint16_t c = colorArg(l, 5, C_FG);
  if (canDraw() && w > 0 && h > 0) G()->fillRect(x, y, min(w, 2 * W), min(h, 2 * H), c);
  drew = true; return 0;
}
static int sRect(lua_State *l) {
  int x = luaL_checkinteger(l, 1), y = luaL_checkinteger(l, 2), w = luaL_checkinteger(l, 3), h = luaL_checkinteger(l, 4);
  uint16_t c = colorArg(l, 5, C_FG);
  if (canDraw() && w > 0 && h > 0) G()->drawRect(x, y, min(w, 2 * W), min(h, 2 * H), c);
  drew = true; return 0;
}
static int sLine(lua_State *l) {
  int x1 = luaL_checkinteger(l, 1), y1 = luaL_checkinteger(l, 2), x2 = luaL_checkinteger(l, 3), y2 = luaL_checkinteger(l, 4);
  uint16_t c = colorArg(l, 5, C_FG);
  if (canDraw()) G()->drawLine(constrain(x1, -W, 2 * W), constrain(y1, -H, 2 * H), constrain(x2, -W, 2 * W), constrain(y2, -H, 2 * H), c);
  drew = true; return 0;
}
static int sPixel(lua_State *l) { int x = luaL_checkinteger(l, 1), y = luaL_checkinteger(l, 2); uint16_t c = colorArg(l, 3, C_FG); if (canDraw()) G()->drawPixel(x, y, c); drew = true; return 0; }
static int sCircle(lua_State *l) {
  int x = luaL_checkinteger(l, 1), y = luaL_checkinteger(l, 2), r = constrain((int)luaL_checkinteger(l, 3), 0, 2 * W);
  uint16_t c = colorArg(l, 4, C_FG);
  bool f = lua_toboolean(l, 5);
  if (canDraw()) { if (f) G()->fillCircle(x, y, r, c); else G()->drawCircle(x, y, r, c); }
  drew = true; return 0;
}
static int sTri(lua_State *l) {   // a filled triangle
  int v[6];
  for (int i = 0; i < 6; i++) v[i] = constrain((int)luaL_checkinteger(l, i + 1), -2 * W, 3 * W);
  uint16_t c = colorArg(l, 7, C_FG);
  if (canDraw()) G()->fillTriangle(v[0], v[1], v[2], v[3], v[4], v[5], c);
  drew = true; return 0;
}
// screen.sprite(pixels, w, x, y, palette [, scale [, flip]]): pixel art. `pixels` has one
// character per pixel, w per row; palette = {a = colour, ...}: other characters are see-through.
static int sSprite(lua_State *l) {
  size_t n;
  const char *px = luaL_checklstring(l, 1, &n);
  int w = constrain((int)luaL_checkinteger(l, 2), 1, 256), x = luaL_checkinteger(l, 3), y = luaL_checkinteger(l, 4);
  luaL_checktype(l, 5, LUA_TTABLE);
  int sc = constrain((int)luaL_optinteger(l, 6, 1), 1, 8);
  bool flip = lua_toboolean(l, 7);
  uint16_t col[128];
  uint8_t has[128] = {0};
  lua_pushnil(l);
  while (lua_next(l, 5)) {
    size_t kl;
    if (lua_type(l, -2) == LUA_TSTRING && lua_isinteger(l, -1)) {
      const char *k = lua_tolstring(l, -2, &kl);
      if (kl == 1 && (uint8_t)k[0] < 128) { col[(uint8_t)k[0]] = (uint16_t)lua_tointeger(l, -1); has[(uint8_t)k[0]] = 1; }
    }
    lua_pop(l, 1);
  }
  drew = true;
  if (!canDraw()) return 0;
  Arduino_GFX *g = G();
  int h = n / w;
  for (int r = 0; r < h; r++) {
    int yy = y + r * sc;
    if (yy >= H || yy + sc <= 0) continue;
    for (int c = 0; c < w; c++) {
      uint8_t ch = (uint8_t)px[r * w + c];
      if (ch >= 128 || !has[ch]) continue;
      int xx = x + (flip ? w - 1 - c : c) * sc;
      if (xx >= W || xx + sc <= 0) continue;
      if (sc == 1) g->drawPixel(xx, yy, col[ch]); else g->fillRect(xx, yy, sc, sc, col[ch]);
    }
  }
  return 0;
}
static int sRgb(lua_State *l) {
  uint32_t r = constrain((int)luaL_checkinteger(l, 1), 0, 255), g = constrain((int)luaL_checkinteger(l, 2), 0, 255), b = constrain((int)luaL_checkinteger(l, 3), 0, 255);
  lua_pushinteger(l, lcdRGB(r << 16 | g << 8 | b));
  return 1;
}
static int sOn(lua_State *l) { lua_pushboolean(l, canDraw()); return 1; }
static int screenColors(lua_State *l);
// screen.light(percent): the backlight while the app runs (the user's setting comes back
// when it closes). Without a backlight pin the colours are dimmed instead: draw again.
static int sLight(lua_State *l) {
  brightness = constrain((int)luaL_checkinteger(l, 1), 1, 100);
  applyBacklight();
  if (blPin < 0) { applyTheme(); screenColors(l); }
  return 0;
}
// screen.lamp(r, g, b [, percent]): the whole screen as a light, in that exact colour: without the
// blue-light filter, and with its own brightness (100 % if not given, 0 = dark) instead of the
// user's. Those settings are not touched: screen.lamp(false), or the end of the app, brings them
// back (then draw again). The screen doesn't switch itself off meanwhile. LCD only -> true if lit.
static int32_t lampCol = -1;             // the colour on the screen now, -1 = paint it
static void lampOff() {
  if (lampPct < 0) return;
  lampPct = -1; lampCol = -1;
  screenKeep();
  applyBacklight();
}
static int sLamp(lua_State *l) {
  if (!lua_toboolean(l, 1)) { lampOff(); lua_pushboolean(l, 0); return 1; }
  uint32_t c[3];
  for (int i = 0; i < 3; i++) c[i] = constrain((int)luaL_checkinteger(l, i + 1), 0, 255);
  int pct = constrain((int)luaL_optinteger(l, 4, 100), 0, 100);
  drew = true;
  if (!hasScreen || einkMode) { lua_pushboolean(l, 0); return 1; }
  if (!screenOn) { screenOn = true; gfx->displayOn(); lampCol = -1; }
  if (blPin < 0) for (uint32_t &v : c) v = v * pct / 100;   // no backlight control: in the pixels
  int32_t col = RGB565(c[0], c[1], c[2]);
  bool first = lampPct < 0;
  if (col != lampCol || first) { gfx->fillScreen(col); lampCol = col; }
  if (first || lampPct != pct) { lampPct = pct; applyBacklight(); }
  lua_pushboolean(l, 1);
  return 1;
}
// screen.power(on): the screen off (dark, the picture kept) or on again. E-ink: nothing to do.
static int sPower(lua_State *l) {
  bool on = lua_toboolean(l, 1);
  if (!hasScreen || einkMode || on == screenOn) return 0;
  screenOn = on;
  if (on) { gfx->displayOn(); applyBacklight(); screenKeep(); }
  else { applyBacklight(); gfx->displayOff(); }
  return 0;
}
static int screenColors(lua_State *l) {   // the theme's colours (they change with the theme)
  if (lua_getglobal(l, "screen") != LUA_TTABLE) return 0;
  const char *names[] = {"HI", "FG", "MID", "DIM", "BLACK", "WHITE"};
  uint16_t v[] = {C_HI, C_FG, C_MID, C_DIM, RGB565_BLACK, lcdRGB(0xFFFFFF)};
  for (int i = 0; i < 6; i++) { lua_pushinteger(l, v[i]); lua_setfield(l, -2, names[i]); }
  lua_pushinteger(l, W); lua_setfield(l, -2, "width");
  lua_pushinteger(l, H); lua_setfield(l, -2, "height");
  // present: the app can draw on the board's screen. False with no screen, and with an e-ink one
  // (script apps show only their name there): the page is the screen then. kind says which.
  lua_pushboolean(l, hasScreen && !einkMode); lua_setfield(l, -2, "present");
  lua_pushstring(l, !hasScreen ? "none" : einkMode ? "eink" : "lcd"); lua_setfield(l, -2, "kind");
  return 0;
}

// files: only names inside data/, never a path
static bool okName(const String &n) {
  if (!n.length() || n.length() > 48 || n[0] == '.' || n[0] == ' ') return false;
  for (char c : n) if (!(isalnum((unsigned char)c) || strchr("._- ", c))) return false;
  return true;
}
static String fileArg(lua_State *l, int i) {
  size_t n;
  const char *s = luaL_checklstring(l, i, &n);
  String name(s);
  if (!okName(name)) luaL_error(l, "bad file name '%s': letters, digits, spaces, . _ - (max 48)", s);
  return dataDir() + "/" + name;
}
static uint32_t dataUsed(const String &except) {
  uint32_t t = 0;
  File d = SD.open(dataDir());
  for (File f = d ? d.openNextFile() : File(); f; f = d.openNextFile()) {
    if (!f.isDirectory() && baseName(f.name()) != baseName(except)) t += f.size();
    f.close();
  }
  if (d) d.close();
  return t;
}
static int fRead(lua_State *l) {
  String p = fileArg(l, 1);
  File f = SD.open(p, "r");
  if (!f) { lua_pushnil(l); return 1; }
  if (f.size() > 48 * 1024) { f.close(); return luaL_error(l, "file too big to read at once (max 48 KB)"); }
  luaL_Buffer b;
  size_t n = f.size();
  char *dst = luaL_buffinitsize(l, &b, n);
  size_t got = f.read((uint8_t *)dst, n);
  f.close();
  luaL_pushresultsize(&b, got);
  return 1;
}
static int fWriteMode(lua_State *l, const char *mode) {
  String p = fileArg(l, 1);
  size_t n;
  const char *s = luaL_checklstring(l, 2, &n);
  File old = SD.open(p, "r");
  uint32_t had = old ? old.size() : 0;
  if (old) old.close();
  uint32_t after = dataUsed(p) + (mode[0] == 'a' ? had : 0) + n;
  if (after > DATA_QUOTA) { lua_pushnil(l); lua_pushstring(l, "no space left for this app (8 MB)"); return 2; }
  mkdirs(SD, dataDir());
  File f = SD.open(p, mode);
  size_t w = f ? f.write((const uint8_t *)s, n) : 0;
  if (f) f.close();
  if (w != n) { lua_pushnil(l); lua_pushstring(l, "can't write on the microSD"); return 2; }
  storeChanged();
  lua_pushboolean(l, 1);
  return 1;
}
static int fWrite(lua_State *l) { return fWriteMode(l, "w"); }
static int fAppend(lua_State *l) { return fWriteMode(l, "a"); }
static int fRemove(lua_State *l) { String p = fileArg(l, 1); lua_pushboolean(l, SD.remove(p)); storeChanged(); return 1; }
static int fExists(lua_State *l) { String p = fileArg(l, 1); lua_pushboolean(l, SD.exists(p)); return 1; }
static int fList(lua_State *l) {
  lua_newtable(l);
  File d = SD.open(dataDir());
  int i = 0;
  for (File f = d ? d.openNextFile() : File(); f && i < 200; f = d.openNextFile()) {
    if (!f.isDirectory()) {
      lua_newtable(l);
      lua_pushstring(l, baseName(f.name()).c_str()); lua_setfield(l, -2, "name");
      lua_pushinteger(l, f.size()); lua_setfield(l, -2, "size");
      lua_rawseti(l, -2, ++i);
    }
    f.close();
  }
  if (d) d.close();
  return 1;
}

// json
static void jsonOut(lua_State *l, int idx, String &o, int depth) {
  if (depth > 32) luaL_error(l, "json.encode: nested too deep");
  idx = lua_absindex(l, idx);
  switch (lua_type(l, idx)) {
    case LUA_TNIL: o += "null"; break;
    case LUA_TBOOLEAN: o += lua_toboolean(l, idx) ? "true" : "false"; break;
    case LUA_TNUMBER:
      if (lua_isinteger(l, idx)) o += String((long)lua_tointeger(l, idx));
      else { double d = lua_tonumber(l, idx); if (!isfinite(d)) luaL_error(l, "json.encode: number is not finite"); char b[24]; snprintf(b, sizeof b, "%.7g", d); o += b; }
      break;
    case LUA_TSTRING: { size_t n; const char *s = lua_tolstring(l, idx, &n); o += '"'; o += jsonEsc(String(s)); o += '"'; break; }
    case LUA_TTABLE: {
      lua_Integer len = luaL_len(l, idx);
      bool arr = len > 0;
      if (!arr) { lua_pushnil(l); if (lua_next(l, idx)) { lua_pop(l, 2); } else { o += "[]"; break; } }   // {} -> []
      if (arr) {
        o += '[';
        for (lua_Integer i = 1; i <= len; i++) { if (i > 1) o += ','; lua_rawgeti(l, idx, i); jsonOut(l, -1, o, depth + 1); lua_pop(l, 1); }
        o += ']';
      } else {
        o += '{';
        bool first = true;
        lua_pushnil(l);
        while (lua_next(l, idx)) {
          if (lua_type(l, -2) != LUA_TSTRING && lua_type(l, -2) != LUA_TNUMBER) luaL_error(l, "json.encode: keys must be texts or numbers");
          lua_pushvalue(l, -2);
          String k = lua_tostring(l, -1);
          lua_pop(l, 1);
          if (!first) o += ',';
          first = false;
          o += '"'; o += jsonEsc(k); o += "\":";
          jsonOut(l, -1, o, depth + 1);
          lua_pop(l, 1);
        }
        o += '}';
      }
      break;
    }
    default: luaL_error(l, "json.encode: can't encode a %s", luaL_typename(l, idx));
  }
  if (o.length() > 32768) luaL_error(l, "json.encode: result too big (max 32 KB)");
}
static int jEncode(lua_State *l) { luaL_checkany(l, 1); String o; jsonOut(l, 1, o, 0); lua_pushlstring(l, o.c_str(), o.length()); return 1; }
static bool jsonIn(lua_State *l, JReader &r) {
  r.ws();
  if (r.p >= r.end) return r.fail("unexpected end");
  if (++r.depth > 32) return r.fail("nested too deep");
  luaL_checkstack(l, 4, "json");
  char c = *r.p;
  bool ok = true;
  if (c == '"') { String s; ok = r.str(s); if (ok) lua_pushlstring(l, s.c_str(), s.length()); }
  else if (c == '{' || c == '[') {
    bool obj = c == '{';
    r.p++;
    lua_newtable(l);
    int i = 0;
    r.ws();
    if (r.p < r.end && *r.p == (obj ? '}' : ']')) r.p++;
    else for (;;) {
      if (obj) { String k; r.ws(); if (!r.str(k)) { ok = false; break; } r.ws(); if (r.p >= r.end || *r.p++ != ':') { ok = r.fail("':' expected"); break; } lua_pushlstring(l, k.c_str(), k.length()); }
      if (!jsonIn(l, r)) { ok = false; break; }
      if (obj) lua_rawset(l, -3); else lua_rawseti(l, -2, ++i);
      r.ws();
      if (r.p < r.end && *r.p == ',') { r.p++; continue; }
      if (r.p < r.end && *r.p == (obj ? '}' : ']')) { r.p++; break; }
      ok = r.fail("',' expected"); break;
    }
  } else if (r.lit("true")) lua_pushboolean(l, 1);
  else if (r.lit("false")) lua_pushboolean(l, 0);
  else if (r.lit("null")) lua_pushnil(l);
  else { double d; ok = r.num(d); if (ok) { if (fabs(d) < 2e9 && d == (double)(lua_Integer)d) lua_pushinteger(l, (lua_Integer)d); else lua_pushnumber(l, d); } }
  r.depth--;
  return ok;
}
static int jDecode(lua_State *l) {
  size_t n;
  const char *s = luaL_checklstring(l, 1, &n);
  JReader r(s, n);
  int top = lua_gettop(l);
  if (!jsonIn(l, r)) { lua_settop(l, top); lua_pushnil(l); lua_pushstring(l, ("json: " + r.err).c_str()); return 2; }
  return 1;
}

// companion: a piece of Lua run on the QuasiOS Companion (another ESP32 wired to this board,
// companion.h), while the app goes on. No permission: it runs in the same cage over there.
//   id = companion.run(code, input, secs)   code: a Lua chunk, its input arrives as ... and what it
//                                            returns is the result; input/result: JSON-able values
//   done, value, ms = companion.result(id)   nil while it runs; true + the result, or false + the error
//   companion.cancel(id), companion.available()
#if defined(COMPANION_TX) && !defined(QUASIOS_BT)
static int cAvailable(lua_State *l) { lua_pushboolean(l, cmp::present()); return 1; }
static int cRun(lua_State *l) {
  size_t n;
  const char *code = luaL_checklstring(l, 1, &n);
  String in;
  if (!lua_isnoneornil(l, 2)) jsonOut(l, 2, in, 0);
  int secs = constrain((int)luaL_optinteger(l, 3, 10), 1, 300);
  String e;
  uint16_t id = cmp::run(String(code, n), in, secs, e);
  if (!id) { lua_pushnil(l); lua_pushstring(l, e.c_str()); return 2; }
  lua_pushinteger(l, id);
  return 1;
}
static int cResult(lua_State *l) {
  bool ok; String o; uint32_t ms = 0;
  int r = cmp::result((uint16_t)luaL_checkinteger(l, 1), ok, o, ms);
  if (r == 0) { lua_pushnil(l); return 1; }
  if (r < 0) { lua_pushboolean(l, 0); lua_pushstring(l, "no such job (its result was taken already?)"); return 2; }
  lua_pushboolean(l, ok);
  if (!ok) lua_pushlstring(l, o.c_str(), o.length());
  else {
    int top = lua_gettop(l);
    JReader jr(o.c_str(), o.length());
    if (!jsonIn(l, jr)) { lua_settop(l, top - 1); lua_pushboolean(l, 0); lua_pushstring(l, "the result could not be read"); }
  }
  lua_pushinteger(l, ms);
  return 3;
}
static int cCancel(lua_State *l) { cmp::cancel((uint16_t)luaL_checkinteger(l, 1)); return 0; }
#else
static int cAvailable(lua_State *l) { lua_pushboolean(l, 0); return 1; }
static int cRun(lua_State *l) { lua_pushnil(l); lua_pushstring(l, "no QuasiOS Companion on this board"); return 2; }
static int cResult(lua_State *l) { lua_pushboolean(l, 0); lua_pushstring(l, "no QuasiOS Companion on this board"); return 2; }
static int cCancel(lua_State *) { return 0; }
#endif

// time, log, include
static int tNow(lua_State *l) { if (clockValid()) lua_pushinteger(l, (lua_Integer)time(nullptr)); else lua_pushnil(l); return 1; }
static int tMillis(lua_State *l) { lua_pushinteger(l, (lua_Integer)(millis() & 0x7FFFFFFF)); return 1; }
static int tValid(lua_State *l) { lua_pushboolean(l, clockValid()); return 1; }
static int tDate(lua_State *l) {
  time_t t = lua_isnoneornil(l, 1) ? time(nullptr) : (time_t)luaL_checkinteger(l, 1);
  struct tm tm;
  localtime_r(&t, &tm);
  lua_createtable(l, 0, 7);
  lua_pushinteger(l, tm.tm_year + 1900); lua_setfield(l, -2, "year");
  lua_pushinteger(l, tm.tm_mon + 1); lua_setfield(l, -2, "month");
  lua_pushinteger(l, tm.tm_mday); lua_setfield(l, -2, "day");
  lua_pushinteger(l, tm.tm_hour); lua_setfield(l, -2, "hour");
  lua_pushinteger(l, tm.tm_min); lua_setfield(l, -2, "min");
  lua_pushinteger(l, tm.tm_sec); lua_setfield(l, -2, "sec");
  lua_pushinteger(l, tm.tm_wday + 1); lua_setfield(l, -2, "wday");   // 1 = Sunday, like Lua's os.date
  return 1;
}
static int lLog(lua_State *l) {
  String s;
  int n = lua_gettop(l);
  for (int i = 1; i <= n; i++) { if (i > 1) s += "  "; s += luaL_tolstring(l, i, nullptr); lua_pop(l, 1); }
  logLine(s);
  return 0;
}
struct FileReader { File f; char buf[256]; };
static const char *readChunk(lua_State *, void *ud, size_t *size) {
  FileReader *r = (FileReader *)ud;
  *size = r->f.read((uint8_t *)r->buf, sizeof r->buf);
  return *size ? r->buf : nullptr;
}
// Loads <app folder>/<name>.lua (text only) and leaves the function on the stack.
static int loadScript(lua_State *l, const String &name) {
  FileReader *r = new FileReader();
  r->f = SD.open(appPath(appId) + "/" + name, "r");
  if (!r->f) { delete r; lua_pushfstring(l, "%s not found", name.c_str()); return LUA_ERRFILE; }
  String chunk = "@" + name;
  int st;
  try { st = lua_load(l, readChunk, r, chunk.c_str(), "t"); } catch (...) { r->f.close(); delete r; throw; }
  r->f.close();
  delete r;
  return st;
}
static int lInclude(lua_State *l) {
  size_t n;
  const char *s = luaL_checklstring(l, 1, &n);
  String name(s);
  if (!okName(name) || name.indexOf(' ') >= 0) return luaL_error(l, "include: bad name '%s'", s);
  if (!name.endsWith(".lua")) name += ".lua";
  if (loadScript(l, name) != LUA_OK) return lua_error(l);
  lua_call(l, 0, 1);
  return 1;
}
// load(): text only, never precompiled bytecode
static int lLoad(lua_State *l) {
  lua_settop(l, 4);
  lua_pushstring(l, "t");
  lua_replace(l, 3);
  lua_pushvalue(l, lua_upvalueindex(1));
  lua_insert(l, 1);
  lua_call(l, 4, LUA_MULTRET);
  return lua_gettop(l);
}

// web.on(path, level, fn)
static int wOn(lua_State *l) {
  size_t n;
  const char *path = luaL_checklstring(l, 1, &n);
  const char *lv = luaL_checkstring(l, 2);
  luaL_checktype(l, 3, LUA_TFUNCTION);
  bool okp = n >= 1 && n <= 40 && path[0] == '/';
  for (size_t i = 0; okp && i < n; i++) okp = isalnum((unsigned char)path[i]) || strchr("/_.-", path[i]);
  if (!okp) return luaL_error(l, "web.on: bad path '%s' (start with /, letters, digits, / _ . -)", path);
  int level = !strcmp(lv, "read") ? P_READ : !strcmp(lv, "write") ? P_WRITE : !strcmp(lv, "master") ? P_ADMIN : -1;
  if (level < 0) return luaL_error(l, "web.on: level must be \"read\", \"write\" or \"master\"");
  lua_getfield(l, LUA_REGISTRYINDEX, "qs_routes");
  lua_createtable(l, 2, 0);
  lua_pushinteger(l, level); lua_rawseti(l, -2, 1);
  lua_pushvalue(l, 3); lua_rawseti(l, -2, 2);
  lua_setfield(l, -2, path);
  lua_pop(l, 1);
  return 0;
}

// wifi.scan() starts a scan in the background, wifi.results() gives the list when ready
static int wfScan(lua_State *l) {
  if (scanState == 1) { lua_pushboolean(l, 0); return 1; }
  WiFi.scanDelete();
  if (WiFi.getMode() == WIFI_AP) WiFi.mode(WIFI_AP_STA);
  scanState = WiFi.scanNetworks(true) == WIFI_SCAN_FAILED ? 0 : 1;
  lua_pushboolean(l, scanState == 1);
  return 1;
}
static int wfResults(lua_State *l) {
  if (scanState != 1) { lua_pushnil(l); return 1; }
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) { lua_pushnil(l); return 1; }
  lua_newtable(l);
  for (int i = 0; i < n && i < 40; i++) {
    lua_createtable(l, 0, 3);
    lua_pushstring(l, WiFi.SSID(i).c_str()); lua_setfield(l, -2, "ssid");
    lua_pushinteger(l, WiFi.RSSI(i)); lua_setfield(l, -2, "rssi");
    lua_pushinteger(l, WiFi.channel(i)); lua_setfield(l, -2, "channel");
    lua_rawseti(l, -2, i + 1);
  }
  WiFi.scanDelete();
  scanState = 0;
  if (netState == NET_AP) WiFi.mode(WIFI_AP);
  return 1;
}

// lan.*: the home network (lan.h). Nothing here waits: the checks happen in tick().
static int nWake(lua_State *l) {
  uint8_t m[6];
  if (!lan::parseMac(luaL_checkstring(l, 1), m)) { lua_pushnil(l); lua_pushstring(l, "the MAC address is like 1A:2B:3C:4D:5E:6F"); return 2; }
  if (!lan::wake(m)) { lua_pushnil(l); lua_pushstring(l, "couldn't send on the network"); return 2; }
  lua_pushboolean(l, 1);
  return 1;
}
static int nUp(lua_State *l) {
  uint32_t ip;
  if (!lan::parseIp(luaL_checkstring(l, 1), ip)) return luaL_error(l, "lan.up: not an IP address");
  int u = lan::up(ip);
  if (u < 0) lua_pushnil(l); else lua_pushboolean(l, u);
  return 1;
}
static int nMac(lua_State *l) {
  uint32_t ip;
  if (!lan::parseIp(luaL_checkstring(l, 1), ip)) return luaL_error(l, "lan.mac: not an IP address");
  String m = lan::mac(ip);
  if (m.length()) lua_pushstring(l, m.c_str()); else lua_pushnil(l);
  return 1;
}
static int nMacOk(lua_State *l) {
  uint8_t m[6];
  if (lan::parseMac(luaL_checkstring(l, 1), m)) lua_pushstring(l, lan::macStr(m).c_str()); else lua_pushnil(l);
  return 1;
}
// sys.info(): how the QuasiPC is (always there: nothing private). The microSD's numbers are the
// last ones the dashboard counted (maybe minutes old, 0 if never): counting them again can take
// seconds after a write (the card's whole table is read), and the board would stop meanwhile.
static int sysInfo(lua_State *l) {
  lua_createtable(l, 0, 10);
  lua_pushstring(l, OS_VERSION); lua_setfield(l, -2, "os");
  lua_pushinteger(l, millis() / 1000); lua_setfield(l, -2, "uptime");
  lua_pushinteger(l, cpuPct); lua_setfield(l, -2, "cpu");
  lua_pushinteger(l, ESP.getFreeHeap()); lua_setfield(l, -2, "heap");
  lua_pushinteger(l, ESP.getHeapSize()); lua_setfield(l, -2, "heaptotal");
  bool home = netState == NET_STA;
  lua_pushinteger(l, home ? WiFi.RSSI() : 0); lua_setfield(l, -2, "rssi");
  lua_pushnumber(l, sdOk ? (double)usageTot[0] : 0); lua_setfield(l, -2, "sdtotal");
  lua_pushnumber(l, sdOk ? (double)usageUsed[0] : 0); lua_setfield(l, -2, "sdused");
  lua_pushboolean(l, aud::micPresent() && (man.perms & PM_MIC)); lua_setfield(l, -2, "mic");   // a microphone this app may use (its page: qa.boardMic)
  return 1;
}
static int nInfo(lua_State *l) {
  lua_createtable(l, 0, 3);
  bool home = netState == NET_STA;
  lua_pushboolean(l, home); lua_setfield(l, -2, "home");
  lua_pushstring(l, (home ? WiFi.localIP() : WiFi.softAPIP()).toString().c_str()); lua_setfield(l, -2, "ip");
  lua_pushstring(l, (home ? WiFi.subnetMask() : IPAddress(255, 255, 255, 0)).toString().c_str()); lua_setfield(l, -2, "mask");
  return 1;
}

#ifdef QUASIOS_BT
// ble.*: Bluetooth Low Energy. Only in QuasiOS-BT: apps with the "bluetooth"
// permission are started there (runtime.h), QuasiOS itself has no Bluetooth.
//   ble.scan([seconds 1-30, default 5], [active])  starts a scan in the background
//   ble.scanning()                                  true while it runs
//   ble.results()                                   nil while scanning, then the list (once)
//   ble.advertise(name, [manufacturer data, hex])   this board becomes a beacon
//   ble.stop()                                      stops scanning and advertising
static bool bleUp = false, bleAdv = false;
static volatile bool bleDone = false;
static int bleState = 0;                 // 0 idle, 1 scanning (or done, not read yet)
static BLEScan *bleScanner = nullptr;
static void bleInit() {
  if (bleUp) return;
  BLEDevice::init("QuasiPC");
  bleScanner = BLEDevice::getScan();
  bleUp = true;
}
static void bleOnDone(BLEScanResults) { bleDone = true; }   // runs in the Bluetooth task
static String hexStr(const String &s) {
  static const char *H = "0123456789abcdef";
  String o;
  for (size_t i = 0; i < s.length(); i++) { o += H[(uint8_t)s[i] >> 4]; o += H[(uint8_t)s[i] & 15]; }
  return o;
}
static int bScan(lua_State *l) {
  int sec = constrain((int)luaL_optinteger(l, 1, 5), 1, 30);
  bool active = lua_toboolean(l, 2);
  if (bleState == 1 && !bleDone) { lua_pushboolean(l, 0); return 1; }
  bleInit();
  bleScanner->clearResults();
  bleScanner->setActiveScan(active);
  bleScanner->setInterval(100);
  bleScanner->setWindow(90);
  bleDone = false;
  bool ok = bleScanner->start(sec, bleOnDone, false);
  bleState = ok ? 1 : 0;
  lua_pushboolean(l, ok);
  return 1;
}
static int bScanning(lua_State *l) { lua_pushboolean(l, bleState == 1 && !bleDone); return 1; }
static int bResults(lua_State *l) {
  if (bleState != 1 || !bleDone) { lua_pushnil(l); return 1; }
  BLEScanResults *res = bleScanner->getResults();
  int n = res ? res->getCount() : 0;
  lua_newtable(l);
  for (int i = 0; i < n && i < 60; i++) {
    BLEAdvertisedDevice d = res->getDevice(i);
    lua_createtable(l, 0, 6);
    lua_pushstring(l, d.getAddress().toString().c_str()); lua_setfield(l, -2, "address");
    lua_pushinteger(l, d.getRSSI()); lua_setfield(l, -2, "rssi");
    if (d.haveName()) { lua_pushstring(l, d.getName().c_str()); lua_setfield(l, -2, "name"); }
    if (d.haveTXPower()) { lua_pushinteger(l, d.getTXPower()); lua_setfield(l, -2, "txpower"); }
    if (d.haveManufacturerData()) { lua_pushstring(l, hexStr(d.getManufacturerData()).c_str()); lua_setfield(l, -2, "manufacturer"); }
    if (d.haveServiceUUID()) { lua_pushstring(l, d.getServiceUUID().toString().c_str()); lua_setfield(l, -2, "uuid"); }
    lua_rawseti(l, -2, i + 1);
  }
  bleScanner->clearResults();
  bleState = 0;
  return 1;
}
static int bAdvertise(lua_State *l) {
  String name = String(luaL_optstring(l, 1, "QuasiPC")).substring(0, 20);
  const char *hx = luaL_optstring(l, 2, "");
  String data;
  for (size_t i = 0; hx[i] && hx[i + 1] && data.length() < 24; i += 2) {
    char b[3] = {hx[i], hx[i + 1], 0};
    if (!isxdigit((unsigned char)b[0]) || !isxdigit((unsigned char)b[1])) return luaL_error(l, "ble.advertise: manufacturer data must be hex");
    data += (char)strtoul(b, nullptr, 16);
  }
  bleInit();
  BLEAdvertising *a = BLEDevice::getAdvertising();
  a->stop();
  BLEAdvertisementData ad;
  ad.setFlags(0x06);
  ad.setName(name);
  if (data.length()) ad.setManufacturerData(data);
  a->setAdvertisementData(ad);
  a->start();
  bleAdv = true;
  lua_pushboolean(l, 1);
  return 1;
}
static void bleStopAll() {
  if (bleState == 1 && !bleDone && bleScanner) bleScanner->stop();
  if (bleScanner) bleScanner->clearResults();
  bleState = 0;
  if (bleAdv) { BLEDevice::getAdvertising()->stop(); bleAdv = false; }
}
static int bStop(lua_State *) { bleStopAll(); return 0; }
#endif

// ---------- pins.*: the board's free pins (permission "pins") ----------
// For control apps: buttons, LEDs, relays, sensors, motors (PWM), touch screens and
// sensors on I2C. Only the pins the board profile leaves free (board.h FREE_PINS),
// and not the screen's backlight or the e-ink BUSY pin when they are in use. When the
// app stops (or fails), every pin it touched goes back to a plain input, PWM and I2C off.
static uint32_t pinsUsed = 0, pinsPwm = 0;
static bool i2cOn = false;
static bool pinFree(int p) {
  bool ok = false;
  for (uint8_t f : FREE_PINS) if (f == p) ok = true;
  if (ok && hasScreen && !einkMode && p == blPin) ok = false;   // the backlight of the screen
  if (ok && einkMode && p == eink::busyPin) ok = false;           // the e-ink panel
  return ok;
}
static int pinArg(lua_State *l, int i) {
  int p = luaL_checkinteger(l, i);
  if (!pinFree(p)) luaL_error(l, "pin %d is not free on this board (see pins.list())", p);
  pinsUsed |= 1UL << p;
  return p;
}
static void pwmOff(int p) { if (pinsPwm & (1UL << p)) { ledcDetach(p); pinsPwm &= ~(1UL << p); } }
static int pList(lua_State *l) {
  lua_newtable(l);
  int n = 0;
  for (uint8_t f : FREE_PINS) if (pinFree(f)) { lua_pushinteger(l, f); lua_rawseti(l, -2, ++n); }
  return 1;
}
static int pMode(lua_State *l) {
  int p = pinArg(l, 1);
  String m = luaL_checkstring(l, 2);
  pwmOff(p);
  if (m == "in") pinMode(p, INPUT);
  else if (m == "pullup") pinMode(p, INPUT_PULLUP);
  else if (m == "pulldown") pinMode(p, INPUT_PULLDOWN);
  else if (m == "out") pinMode(p, OUTPUT);
  else luaL_error(l, "pins.mode: \"in\", \"pullup\", \"pulldown\" or \"out\"");
  return 0;
}
static int pWrite(lua_State *l) {
  int p = pinArg(l, 1);
  bool v = lua_isboolean(l, 2) ? lua_toboolean(l, 2) : luaL_checkinteger(l, 2) != 0;
  pwmOff(p);
  digitalWrite(p, v ? HIGH : LOW);
  return 0;
}
static int pRead(lua_State *l) { int p = pinArg(l, 1); lua_pushinteger(l, digitalRead(p)); return 1; }
static int pAdc(lua_State *l) {
  int p = pinArg(l, 1);
  if (digitalPinToAnalogChannel(p) < 0) luaL_error(l, "pin %d has no analog input", p);
  lua_pushinteger(l, analogReadMilliVolts(p));
  return 1;
}
static int pPwm(lua_State *l) {
  int p = pinArg(l, 1);
  if (lua_isnoneornil(l, 2)) { pwmOff(p); pinMode(p, INPUT); return 0; }   // pins.pwm(p): off
  int duty = constrain((int)luaL_checkinteger(l, 2), 0, 255);
  uint32_t freq = constrain((int)luaL_optinteger(l, 3, 1000), 1, 40000);
  if (!(pinsPwm & (1UL << p))) {
    if (!ledcAttach(p, freq, 8)) luaL_error(l, "pins.pwm: no free PWM channel");
    pinsPwm |= 1UL << p;
  } else {
    ledcChangeFrequency(p, freq, 8);
  }
  ledcWrite(p, duty);
  return 0;
}
// I2C in software (the hardware driver would cost ~27 KB of flash): two pins in
// open-drain with pull-ups, up to ~300 kHz, clock stretching, 20 ms timeout.
// Plenty for touch controllers and sensors.
namespace si2c {
static int sda = -1, scl = -1, half = 5;   // half a clock period, us
static inline void lo(int p) { gpio_set_level((gpio_num_t)p, 0); }
static inline void hi(int p) { gpio_set_level((gpio_num_t)p, 1); }
static inline int rd(int p) { return gpio_get_level((gpio_num_t)p); }
static inline void dly() { delayMicroseconds(half); }
static bool sclUp() {                             // a slow device may hold the clock low (stretching)
  hi(scl);
  uint32_t t = micros();
  while (!rd(scl)) if (micros() - t > 20000) return false;
  return true;
}
static bool start() { hi(sda); if (!sclUp()) return false; dly(); lo(sda); dly(); lo(scl); return true; }
static bool stop() { lo(sda); dly(); if (!sclUp()) return false; dly(); hi(sda); dly(); return true; }
static bool put(uint8_t b, bool &ack) {
  for (int i = 7; i >= 0; i--) {
    (b >> i) & 1 ? hi(sda) : lo(sda);
    dly();
    if (!sclUp()) return false;
    dly();
    lo(scl);
  }
  hi(sda);
  dly();
  if (!sclUp()) return false;
  ack = !rd(sda);
  dly();
  lo(scl);
  return true;
}
static bool get(uint8_t &b, bool more) {
  hi(sda);
  b = 0;
  for (int i = 0; i < 8; i++) {
    dly();
    if (!sclUp()) return false;
    b = (b << 1) | rd(sda);
    dly();
    lo(scl);
  }
  more ? lo(sda) : hi(sda);                       // ACK all but the last byte
  dly();
  if (!sclUp()) return false;
  dly();
  lo(scl);
  hi(sda);
  return true;
}
static bool begin(int d, int c, int khz) {
  sda = d; scl = c; half = max(1, 500 / khz);
  pinMode(sda, OUTPUT_OPEN_DRAIN | PULLUP);
  pinMode(scl, OUTPUT_OPEN_DRAIN | PULLUP);
  hi(sda); hi(scl);
  delayMicroseconds(10);
  for (int i = 0; i < 9 && !rd(sda); i++) { lo(scl); dly(); hi(scl); dly(); }   // a device stuck mid-byte: clock it free
  stop();
  return rd(sda) && rd(scl);                      // both lines high: pull-ups there, nothing shorted
}
// address + write bytes (+ read n bytes after a repeated start, into out)
static bool xfer(int a, const uint8_t *w, size_t nw, uint8_t *out, size_t nr) {
  bool ack = false, ok = start() && put(a << 1, ack) && ack;
  for (size_t i = 0; ok && i < nw; i++) ok = put(w[i], ack) && ack;
  if (ok && nr) {
    ok = start() && put((a << 1) | 1, ack) && ack;
    for (size_t i = 0; ok && i < nr; i++) ok = get(out[i], i + 1 < nr);
  }
  stop();
  return ok;
}
}  // namespace si2c

static int pI2c(lua_State *l) {
  int sda = pinArg(l, 1), scl = pinArg(l, 2), khz = constrain((int)luaL_optinteger(l, 3, 100), 10, 400);
  pwmOff(sda); pwmOff(scl);
  i2cOn = si2c::begin(sda, scl, khz);
  lua_pushboolean(l, i2cOn);
  return 1;
}
static void needI2c(lua_State *l) { if (!i2cOn) luaL_error(l, "call pins.i2c(sda, scl) first"); }
static int pI2cWrite(lua_State *l) {
  needI2c(l);
  size_t n;
  const char *s = luaL_checklstring(l, 2, &n);
  lua_pushboolean(l, si2c::xfer(luaL_checkinteger(l, 1) & 0x7F, (const uint8_t *)s, n, nullptr, 0));
  return 1;
}
static int pI2cRead(lua_State *l) {   // pins.i2cread(addr, n [, bytes to write first, e.g. the register])
  needI2c(l);
  int a = luaL_checkinteger(l, 1) & 0x7F, n = constrain((int)luaL_checkinteger(l, 2), 1, 128);
  size_t k = 0;
  const char *w = lua_isnoneornil(l, 3) ? nullptr : luaL_checklstring(l, 3, &k);
  uint8_t b[128];
  if (si2c::xfer(a, (const uint8_t *)w, k, b, n)) lua_pushlstring(l, (const char *)b, n);
  else lua_pushnil(l);
  return 1;
}
// SPI in software, write only (mode 0, MSB first): displays, LED matrices, shift
// registers. The app drives CS (and DC) itself with pins.write.
static int spiSck = -1, spiMosi = -1;
static int pSpi(lua_State *l) {
  spiSck = pinArg(l, 1); spiMosi = pinArg(l, 2);
  for (int p : {spiSck, spiMosi}) { pwmOff(p); pinMode(p, OUTPUT); gpio_set_level((gpio_num_t)p, 0); }
  return 0;
}
static int pSpiWrite(lua_State *l) {   // pins.spiwrite(bytes [, times]): the bytes, repeated `times` (a fill)
  if (spiSck < 0) luaL_error(l, "call pins.spi(sck, mosi) first");
  size_t n;
  const uint8_t *b = (const uint8_t *)luaL_checklstring(l, 1, &n);
  int times = constrain((int)luaL_optinteger(l, 2, 1), 1, 65535);
  gpio_num_t c = (gpio_num_t)spiSck, d = (gpio_num_t)spiMosi;
  for (int t = 0; t < times; t++)
    for (size_t i = 0; i < n; i++)
      for (uint8_t m = 0x80; m; m >>= 1) { gpio_ll_set_level(&GPIO, d, (b[i] & m) != 0); gpio_ll_set_level(&GPIO, c, 1); gpio_ll_set_level(&GPIO, c, 0); }
  return 0;
}
static int pI2cScan(lua_State *l) {   // the addresses that answer (~15 ms at 100 kHz)
  needI2c(l);
  lua_newtable(l);
  int n = 0;
  for (int a = 1; a < 127; a++) if (si2c::xfer(a, nullptr, 0, nullptr, 0)) { lua_pushinteger(l, a); lua_rawseti(l, -2, ++n); }
  return 1;
}
static void pinsRelease() {
  i2cOn = false;
  spiSck = spiMosi = -1;
  for (int p = 0; p < 32; p++) {
    if (pinsPwm & (1UL << p)) ledcDetach(p);
    if (pinsUsed & (1UL << p)) pinMode(p, INPUT);
  }
  pinsUsed = pinsPwm = 0;
}

// ---------- led: the board's RGB LED (RGB_LED_PINS in board.h), if it has one ----------
// led.available()  led.set(r, g, b)  led.fade(r, g, b, ms)  led.get() -> r, g, b  led.off()
// A fade runs here, at 50 Hz, whatever the script does meanwhile. Off when the app stops.
static uint8_t ledNow[3] = {0, 0, 0}, ledFrom[3], ledTo[3];
static uint32_t ledFadeAt = 0, ledFadeMs = 0;
static void ledWrite(const uint8_t *c) {
#ifdef RGB_LED_PINS
  for (int p : std::initializer_list<int> RGB_LED_PINS) rgbLedWrite(p, c[0], c[1], c[2]);
#endif
  memcpy(ledNow, c, 3);
}
static void ledTick() {
  if (!ledFadeMs) return;
  static uint32_t at = 0;
  uint32_t now = millis();
  if (now - at < 20) return;
  at = now;
  uint32_t t = now - ledFadeAt;
  uint8_t c[3];
  if (t >= ledFadeMs) { memcpy(c, ledTo, 3); ledFadeMs = 0; }
  else for (int i = 0; i < 3; i++) c[i] = ledFrom[i] + ((int)ledTo[i] - ledFrom[i]) * (int32_t)t / (int32_t)ledFadeMs;
  if (memcmp(c, ledNow, 3)) ledWrite(c);
}
static int ledArg(lua_State *L, int i) { return constrain((int)luaL_checkinteger(L, i), 0, 255); }
static int ledAvailable(lua_State *L) {
#ifdef RGB_LED_PINS
  lua_pushboolean(L, 1);
#else
  lua_pushboolean(L, 0);
#endif
  return 1;
}
static int ledSet(lua_State *L) { uint8_t c[3] = {(uint8_t)ledArg(L, 1), (uint8_t)ledArg(L, 2), (uint8_t)ledArg(L, 3)}; ledFadeMs = 0; ledWrite(c); return 0; }
static int ledFade(lua_State *L) {
  uint8_t c[3] = {(uint8_t)ledArg(L, 1), (uint8_t)ledArg(L, 2), (uint8_t)ledArg(L, 3)};
  uint32_t ms = constrain((int)luaL_optinteger(L, 4, 500), 0, 600000);
  if (!ms) { ledFadeMs = 0; ledWrite(c); return 0; }
  memcpy(ledFrom, ledNow, 3); memcpy(ledTo, c, 3); ledFadeAt = millis(); ledFadeMs = ms;
  return 0;
}
static int ledGet(lua_State *L) { for (int i = 0; i < 3; i++) lua_pushinteger(L, ledNow[i]); return 3; }
static int ledOff(lua_State *L) { uint8_t c[3] = {0, 0, 0}; ledFadeMs = 0; ledWrite(c); return 0; }
// ---------- sound: what the board plays now, for the sound waves on the screen ----------
// sound.style() -> "bars" | "line" | "off" (Settings > Screen > Sound waves)
// sound.level() -> 0-100, or nil when the board plays nothing (the phone plays: draw your own)
// sound.wave([n 8-128, default 64]) -> n samples -100..100 (the last 16-32 ms), or nil
// sound.bars([n 4-32, default 12]) -> n peaks 0-100 over the last 64 ms, oldest first, or nil
static int sndStyle(lua_State *L) { static const char *S[] = {"bars", "line", "off"}; lua_pushstring(L, S[audioViz % 3]); return 1; }
#ifdef QUASIOS_BT                                  // QuasiOS-BT: no output for the sound
static int sndLevel(lua_State *L) { lua_pushnil(L); return 1; }
static int sndWave(lua_State *L) { lua_pushnil(L); return 1; }
static int sndBars(lua_State *L) { lua_pushnil(L); return 1; }
#else
static int sndLevel(lua_State *L) {
  if (!aud::scopeLive()) { lua_pushnil(L); return 1; }
  uint32_t at = aud::scopeAt; int64_t sum = 0;
  for (int i = 1; i <= 64; i++) { int32_t v = aud::scope[(at - i) & 255]; sum += v * v; }
  int rms = (int)sqrtf((float)(sum / 64));
  lua_pushinteger(L, constrain(rms * 300 / 32768, 0, 100));   // speech and music: ~10-30% of full scale
  return 1;
}
static int sndWave(lua_State *L) {
  int n = constrain((int)luaL_optinteger(L, 1, 64), 8, 128);
  if (!aud::scopeLive()) { lua_pushnil(L); return 1; }
  uint32_t at = aud::scopeAt;
  lua_createtable(L, n, 0);
  for (int i = 0; i < n; i++) {
    int32_t v = aud::scope[(at - n + i) & 255];
    lua_pushinteger(L, constrain(v * 300 / 32768, -100, 100));
    lua_rawseti(L, -2, i + 1);
  }
  return 1;
}
static int sndBars(lua_State *L) {
  int n = constrain((int)luaL_optinteger(L, 1, 12), 4, 32);
  if (!aud::scopeLive()) { lua_pushnil(L); return 1; }
  uint32_t at = aud::scopeAt;
  int per = 256 / n;
  lua_createtable(L, n, 0);
  for (int b = 0; b < n; b++) {
    int pk = 0;
    for (int i = 0; i < per; i++) { int v = abs((int)aud::scope[(at - 256 + b * per + i) & 255]); if (v > pk) pk = v; }
    lua_pushinteger(L, constrain(pk * 150 / 32768, 0, 100));
    lua_rawseti(L, -2, b + 1);
  }
  return 1;
}
#endif
static void ledStop() { uint8_t c[3] = {0, 0, 0}; ledFadeMs = 0; if (ledNow[0] || ledNow[1] || ledNow[2]) ledWrite(c); }

static void lib(lua_State *L, const char *name, const luaL_Reg *fns) { luaL_newlib(L, fns); lua_setglobal(L, name); }
static int openLibs(lua_State *L) {
  static const struct { const char *n; lua_CFunction f; } LIBS[] = {
    {LUA_GNAME, luaopen_base}, {LUA_STRLIBNAME, luaopen_string}, {LUA_TABLIBNAME, luaopen_table},
    {LUA_MATHLIBNAME, luaopen_math}, {LUA_UTF8LIBNAME, luaopen_utf8}, {LUA_COLIBNAME, luaopen_coroutine}};
  for (auto &x : LIBS) { luaL_requiref(L, x.n, x.f, 1); lua_pop(L, 1); }
  // out of the cage
  for (const char *g : {"dofile", "loadfile"}) { lua_pushnil(L); lua_setglobal(L, g); }
  lua_getglobal(L, "string"); lua_pushnil(L); lua_setfield(L, -2, "dump"); lua_pop(L, 1);
  lua_getglobal(L, "load"); lua_pushcclosure(L, lLoad, 1); lua_setglobal(L, "load");
  lua_pushcfunction(L, lLog); lua_setglobal(L, "log");
  lua_pushcfunction(L, lLog); lua_setglobal(L, "print");
  lua_pushcfunction(L, lInclude); lua_setglobal(L, "include");
  static const luaL_Reg JSON[] = {{"encode", jEncode}, {"decode", jDecode}, {nullptr, nullptr}};
  static const luaL_Reg TIME[] = {{"now", tNow}, {"millis", tMillis}, {"valid", tValid}, {"date", tDate}, {nullptr, nullptr}};
  lib(L, "json", JSON);
  lib(L, "time", TIME);
  static const luaL_Reg SYS[] = {{"info", sysInfo}, {nullptr, nullptr}};
  lib(L, "sys", SYS);
  static const luaL_Reg CMP[] = {{"available", cAvailable}, {"run", cRun}, {"result", cResult}, {"cancel", cCancel}, {nullptr, nullptr}};
  lib(L, "companion", CMP);
  static const luaL_Reg LED[] = {{"available", ledAvailable}, {"set", ledSet}, {"fade", ledFade}, {"get", ledGet}, {"off", ledOff}, {nullptr, nullptr}};
  lib(L, "led", LED);
  static const luaL_Reg SND[] = {{"style", sndStyle}, {"level", sndLevel}, {"wave", sndWave}, {"bars", sndBars}, {nullptr, nullptr}};
  lib(L, "sound", SND);
  if (man.perms & PM_SCREEN) {
    static const luaL_Reg S[] = {{"clear", sClear}, {"text", sText}, {"textwidth", sTextWidth}, {"fill", sFill}, {"rect", sRect},
                                 {"line", sLine}, {"pixel", sPixel}, {"circle", sCircle}, {"rgb", sRgb}, {"on", sOn},
                                 {"light", sLight}, {"lamp", sLamp}, {"power", sPower}, {"frame", sFrame}, {"show", sShow},
                                 {"tri", sTri}, {"sprite", sSprite}, {"paper", sPaper}, {nullptr, nullptr}};
    lib(L, "screen", S);
    screenColors(L);
  }
  if (man.perms & PM_STORAGE) {
    static const luaL_Reg F[] = {{"read", fRead}, {"write", fWrite}, {"append", fAppend}, {"remove", fRemove},
                                 {"exists", fExists}, {"list", fList}, {nullptr, nullptr}};
    lib(L, "files", F);
  }
  if (man.perms & PM_WEB) {
    static const luaL_Reg WB[] = {{"on", wOn}, {nullptr, nullptr}};
    lib(L, "web", WB);
  }
  if (man.perms & PM_WIFISCAN) {
    static const luaL_Reg WF[] = {{"scan", wfScan}, {"results", wfResults}, {nullptr, nullptr}};
    lib(L, "wifi", WF);
  }
  if (man.perms & PM_PINS) {
    static const luaL_Reg PN[] = {{"list", pList}, {"mode", pMode}, {"write", pWrite}, {"read", pRead}, {"adc", pAdc},
                                  {"pwm", pPwm}, {"i2c", pI2c}, {"i2cwrite", pI2cWrite}, {"i2cread", pI2cRead},
                                  {"i2cscan", pI2cScan}, {"spi", pSpi}, {"spiwrite", pSpiWrite}, {nullptr, nullptr}};
    lib(L, "pins", PN);
  }
  if (man.perms & PM_LAN) {
    static const luaL_Reg N[] = {{"wake", nWake}, {"up", nUp}, {"mac", nMac}, {"macok", nMacOk}, {"info", nInfo}, {nullptr, nullptr}};
    lib(L, "lan", N);
  }
  if (man.perms & PM_NAS) {
    static const luaL_Reg NS[] = {{"place", nasd::lPlace}, {"symbols", nasd::lSymbols}, {"quote", nasd::lQuote}, {nullptr, nullptr}};
    lib(L, "nas", NS);
  }
#ifdef QUASIOS_BT
  if (man.perms & PM_BLUETOOTH) {
    static const luaL_Reg B[] = {{"scan", bScan}, {"scanning", bScanning}, {"results", bResults},
                                 {"advertise", bAdvertise}, {"stop", bStop}, {nullptr, nullptr}};
    lib(L, "ble", B);
  }
#endif
  lua_newtable(L); lua_setfield(L, LUA_REGISTRYINDEX, "qs_routes");
  return 0;
}
static int runMain(lua_State *l) {
  if (loadScript(l, "main.lua") != LUA_OK) return lua_error(l);
  lua_call(l, 0, 0);
  return 0;
}
// Runs main.lua, then its start(). False = the app stopped (err says why).
static bool boot() {
  err = "";
  drew = false;
  memUsed = memPeak = 0;
  L = lua_newstate(alloc, nullptr);
  if (!L) { fail("not enough memory to start the interpreter"); return false; }
  lua_sethook(L, hook, LUA_MASKCOUNT, 2000);
  protect(openLibs, 1000);
  if (L) protect(runMain, 1000);
  if (L) callGlobal("start", 500);
  if (!L) return false;
  if (!drew) drawIdle();
  logLine("started, RAM " + String(memUsed / 1024) + " KB");
  return true;
}

// ---------- web: the frame page, the app's page and files, its API ----------
#include "script_html.h"

struct Token { String t; String user; uint32_t used; };   // a key for the app's page: whose ("" = not logged in), last used
static const size_t MAX_TOKENS = 40;   // one per open page: a quiz party has a phone each
static std::vector<Token> tokens;
static int tokenLevel(const String &t, const Account **acc = nullptr);
static void secureHeaders(bool store = false) {   // everything under /app/ runs isolated, wherever it is opened
  server.sendHeader("Content-Security-Policy", "sandbox allow-scripts allow-forms");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.sendHeader("Access-Control-Allow-Origin", "*");
  if (!store) server.sendHeader("Cache-Control", "no-store");
}
static const char *typeOf(const String &n) {
  String e = n.substring(n.lastIndexOf('.') + 1);
  e.toLowerCase();
  if (e == "html") return "text/html; charset=utf-8";
  if (e == "css") return "text/css";
  if (e == "js" || e == "mjs") return "application/javascript";
  if (e == "wasm") return "application/wasm";
  if (e == "webp") return "image/webp";
  if (e == "json") return "application/json";
  if (e == "png") return "image/png";
  if (e == "jpg" || e == "jpeg") return "image/jpeg";
  if (e == "svg") return "image/svg+xml";
  if (e == "lua" || e == "txt") return "text/plain; charset=utf-8";
  if (e == "ttf") return "font/ttf";
  if (e == "otf") return "font/otf";
  if (e == "woff2") return "font/woff2";
  return "application/octet-stream";
}
static void sendAppFile(const String &name) {
  if (!okName(name) || name.indexOf(' ') >= 0 || !appId.length()) { server.send(404, "text/plain", "Not found"); return; }
  File f = SD.open(appPath(appId) + "/" + name, "r");
  if (!f || f.isDirectory()) { if (f) f.close(); server.send(404, "text/plain", "Not found"); return; }
  secureHeaders(true);                   // kept by the browser, but checked (no-cache + ETag, below)
  // Asked again each time (a reinstalled app shows its new files at once), but a file that hasn't
  // changed is not sent again: workers started anew reload their code in a moment.
  String tag = "\"" + String((uint32_t)f.size(), 16) + "-" + String((uint32_t)f.getLastWrite(), 16) + "\"";
  server.sendHeader("Cache-Control", "no-cache");
  server.sendHeader("ETag", tag);
  if (server.header("If-None-Match") == tag) { f.close(); server.send(304, "text/plain", ""); return; }
  server.streamFile(f, typeOf(name));
  f.close();
}
// A request from the app's page, run by the script (all inside lua_pcall).
static String apPath;
static int apLevel = 0, apCode = 200;
static String apType, apOut;
static int apiRun(lua_State *l) {
  lua_getfield(l, LUA_REGISTRYINDEX, "qs_routes");
  if (lua_getfield(l, -1, apPath.c_str()) != LUA_TTABLE) { apCode = 404; apOut = "No such function in this app: " + apPath; return 0; }
  lua_rawgeti(l, -1, 1);
  if (apLevel < lua_tointeger(l, -1)) { apCode = 403; apOut = "You don't have permission for this"; return 0; }
  lua_pop(l, 1);
  lua_rawgeti(l, -1, 2);                 // the function
  lua_createtable(l, 0, 5);              // req
  lua_pushstring(l, apPath.c_str()); lua_setfield(l, -2, "path");
  lua_pushstring(l, server.method() == HTTP_POST ? "POST" : "GET"); lua_setfield(l, -2, "method");
  lua_pushstring(l, apLevel >= P_ADMIN ? "master" : apLevel >= P_WRITE ? "write" : "read"); lua_setfield(l, -2, "level");
  lua_newtable(l);
  for (int i = 0; i < server.args() && i < 20; i++) {
    if (server.argName(i) == "t" || server.argName(i) == "plain") continue;
    lua_pushstring(l, server.arg(i).substring(0, 1024).c_str());
    lua_setfield(l, -2, server.argName(i).substring(0, 32).c_str());
  }
  lua_setfield(l, -2, "args");
  const String &body = server.arg("plain");
  lua_pushlstring(l, body.c_str(), min((size_t)body.length(), (size_t)16384)); lua_setfield(l, -2, "body");
  int base = lua_gettop(l) - 2;          // the function's slot
  lua_call(l, 1, 3);
  // return status, type, body  -- or a table (sent as JSON)  -- or a text
  apCode = 200;
  apType = "text/plain; charset=utf-8";
  apOut = "";
  int r1 = base + 1, r2 = base + 2, r3 = base + 3;
  if (lua_type(l, r1) == LUA_TTABLE) { jsonOut(l, r1, apOut, 0); apType = "application/json"; }
  else if (lua_type(l, r1) == LUA_TSTRING) apOut = lua_tostring(l, r1);
  else {
    if (lua_isinteger(l, r1)) apCode = constrain((int)lua_tointeger(l, r1), 100, 599);
    if (lua_type(l, r2) == LUA_TSTRING) apType = String(lua_tostring(l, r2)).substring(0, 60);
    if (lua_type(l, r3) == LUA_TTABLE) { jsonOut(l, r3, apOut, 0); if (lua_type(l, r2) != LUA_TSTRING) apType = "application/json"; }
    else if (lua_type(l, r3) == LUA_TSTRING || lua_type(l, r3) == LUA_TNUMBER) apOut = lua_tostring(l, r3);
  }
  return 0;
}
static void apiCall(const String &path) {
  secureHeaders();
  int lvl = tokenLevel(server.arg("t"));
  if (lvl == -2) { server.send(403, "text/plain", "You may not use this app: ask the master"); return; }
  if (lvl < 0) { server.send(401, "text/plain", "Log in on the board's page first"); return; }
  if (!L) { server.send(503, "text/plain", err.length() ? "The app stopped: " + err : String("The app is not running")); return; }
  apPath = path; apLevel = lvl; apCode = 500; apOut = ""; apType = "text/plain; charset=utf-8";
  protect(apiRun, 50);
  if (!L) { server.send(500, "text/plain", "The app stopped: " + err); return; }
  if (apOut.length() > 32768) { server.send(500, "text/plain", "The app's answer is too big (max 32 KB)"); return; }
  server.send(apCode, apType, apOut);
  apOut = "";
}
// ---------- the user's files, for the page of an app with the "files" permission ----------
// The bytes go straight between the microSD and the page (not through the script and
// its 96 KB): /app/fs/list?d=, /app/fs/get?p=, /app/fs/rm?p= (POST), and
// POST /app/fs/put/<token>/<size>/<overwrite 0|1>/<path, URL-encoded> with the file as
// the body (the arguments are in the address: a raw upload has no ?arguments, and an
// X-Args header would make the isolated page ask the board first, CORS).
// Never /.sys (the system, the apps, the Vault); writing needs "can edit".
// The level of the page's key, from its account as it is now (a change of permissions counts
// at once): -1 no such key (or the account is gone), -2 the account may not use this app.
static int tokenLevel(const String &t, const Account **acc) {
  for (auto &k : tokens) if (t.length() && k.t == t) {
    k.used = millis();
    const Account *a = findAccount(k.user);
    if (!a) return -1;
    if (!appAllowed(a, "@" + appId)) return -2;
    if (acc) *acc = a;
    return levelOf(a);
  }
  return -1;
}
static bool userPath(String &p) {               // a path of the user's files, cleaned; false if not allowed
  if (!p.startsWith("/") || p.length() > 240 || p.indexOf("..") >= 0 || p.indexOf('\\') >= 0 || p.indexOf("//") >= 0) return false;
  for (char c : p) if ((uint8_t)c < 0x20) return false;
  while (p.length() > 1 && p.endsWith("/")) p.remove(p.length() - 1);
  return !sysPath(p);
}
static String fsCheck(int &lvl, int need) {     // "" or why not
  if (lvl == -2) return "You may not use this app: ask the master";
  if (lvl < 0) return "Log in on the board's page first";
  if (!L || !(man.perms & PM_FILES)) return "This app may not use your files";
  if (!sdOk) return "No microSD in the board";
  if (lvl < need) return "You don't have permission for this";
  return "";
}
static void fsCall(const String &op) {
  secureHeaders();
  const Account *acc = nullptr;
  int lvl = tokenLevel(server.arg("t"), &acc);
  String why = fsCheck(lvl, op == "rm" ? P_WRITE : P_READ);
  if (why.length()) { server.send(lvl == -1 ? 401 : 403, "text/plain", why); return; }
  // each folder as in the NAS: what this user can't see there, the app doesn't get either
  if (op == "list") {
    String d = server.arg("d");
    if (!d.length()) d = "/";
    if (!userPath(d)) { server.send(400, "text/plain", "Not allowed"); return; }
    if (!seesOf(acc, 0, d)) { server.send(403, "text/plain", "You don't have permission for this folder"); return; }
    File dir = SD.open(d);
    if (!dir || !dir.isDirectory()) { if (dir) dir.close(); server.send(404, "text/plain", "No such folder"); return; }
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, "application/json", "");
    server.sendContent("[");
    int n = 0;
    for (File f = dir.openNextFile(); f && n < 3000; f = dir.openNextFile()) {
      String nm = baseName(f.name()), full = (d == "/" ? "" : d) + "/" + nm;
      if (userPath(full) && seesOf(acc, 0, full)) {
        server.sendContent(String(n++ ? "," : "") + "{\"n\":\"" + jsonEsc(nm) + "\",\"d\":" + (f.isDirectory() ? "1" : "0") +
                           ",\"s\":" + String((uint32_t)f.size()) + ",\"t\":" + String((uint32_t)f.getLastWrite()) + "}");
      }
      f.close();
    }
    dir.close();
    server.sendContent("]");
    server.sendContent("");
    return;
  }
  String p = server.arg("p");
  if (!userPath(p) || p == "/") { server.send(400, "text/plain", "Not allowed"); return; }
  if (permOf(acc, 0, p) < (op == "get" ? P_READ : P_WRITE)) { server.send(403, "text/plain", "You don't have permission for this file"); return; }
  if (op == "get") {
    File f = SD.open(p, "r");
    if (!f || f.isDirectory()) { if (f) f.close(); server.send(404, "text/plain", "No such file"); return; }
    server.streamFile(f, "application/octet-stream");
    f.close();
  } else if (op == "rm" && server.method() == HTTP_POST) {
    File f = SD.open(p, "r");
    bool file = f && !f.isDirectory();
    if (f) f.close();
    if (!file) { server.send(404, "text/plain", "No such file"); return; }
    server.send(SD.remove(p) ? 200 : 500, "text/plain", "");
  } else server.send(404, "text/plain", "Unknown");
}
#ifndef QUASIOS_BT
// The sound of the app's page on the board's output (Settings > Sound): PCM from the page,
// POST /app/snd/pcm/<token>, as Music does (no Content-Type: no CORS preflight).
class SndPut : public RequestHandler {
  size_t took = 0;
  bool ok = false, started = false;
  uint8_t carry[4];
  size_t nc = 0;
 public:
  bool canHandle(WebServer &, HTTPMethod m, const String &uri) override { return m == HTTP_POST && uri.startsWith("/app/snd/pcm/"); }
  bool canRaw(WebServer &s, const String &uri) override { return s.method() == HTTP_POST && uri.startsWith("/app/snd/pcm/"); }
  void raw(WebServer &, const String &uri, HTTPRaw &r) override {
    if (r.status == RAW_START) { started = true; took = 0; nc = 0; ok = tokenLevel(uri.substring(13)) >= P_READ && aud::cur; }
    else if (r.status == RAW_WRITE && ok) {
      const uint8_t *p = r.buf;
      size_t n = r.currentSize;
      while (nc && n) { carry[nc++] = *p++; n--; if (nc == 4) { took += aud::feed(carry, 4); nc = 0; } }
      size_t whole = n & ~(size_t)3;
      took += aud::feed(p, whole);
      for (size_t i = whole; i < n; i++) carry[nc++] = p[i];
      aud::tick();
    }
  }
  bool handle(WebServer &s, HTTPMethod, const String &) override {
    secureHeaders();
    if (!started) { s.send(400, "text/plain", "No data"); return true; }
    started = false;
    if (!ok) { s.send(409, "text/plain", "The board's output is off"); return true; }
    s.send(200, "application/json", "{\"took\":" + String(took) + ",\"fill\":" + String(aud::fill) + ",\"size\":" + String(aud::ringN) + "}");
    return true;
  }
};
#endif
class FsPutHandler : public RequestHandler {    // POST /app/fs/put/<token>/<size>/<overwrite>/<path>
  int code = 0;
  String msg, path, part;
  bool over = false, started = false;
  File out;
  size_t size = 0, got = 0;
  void failUp(int c, const String &m) { code = c; msg = m; if (out) out.close(); if (part.length()) SD.remove(part); part = ""; }
 public:
  bool canHandle(WebServer &, HTTPMethod m, const String &uri) override { return m == HTTP_POST && uri.startsWith("/app/fs/put/"); }
  bool canRaw(WebServer &s, const String &uri) override { return s.method() == HTTP_POST && uri.startsWith("/app/fs/put/"); }
  void raw(WebServer &s, const String &uri, HTTPRaw &r) override {
    if (r.status == RAW_START) {
      started = true; code = 0; msg = ""; part = ""; got = 0;
      String a = uri.substring(12);              // token/size/over/path
      int i1 = a.indexOf('/'), i2 = i1 < 0 ? -1 : a.indexOf('/', i1 + 1), i3 = i2 < 0 ? -1 : a.indexOf('/', i2 + 1);
      if (i3 < 0) return failUp(400, "Bad request");
      const Account *acc = nullptr;
      int lvl = tokenLevel(a.substring(0, i1), &acc);
      String why = fsCheck(lvl, P_WRITE);
      if (why.length()) return failUp(lvl == -1 ? 401 : 403, why);
      size = strtoul(a.substring(i1 + 1, i2).c_str(), nullptr, 10);
      over = a.substring(i2 + 1, i3) == "1";
      path = WebServer::urlDecode(a.substring(i3 + 1));
      if (!userPath(path) || path == "/" || path.endsWith(".part")) return failUp(400, "Not allowed: " + path);
      if (permOf(acc, 0, path) < P_WRITE) return failUp(403, "You don't have permission to write in " + path.substring(0, path.lastIndexOf('/') + 1));
      if (!over && SD.exists(path)) return failUp(409, "It exists already: " + path);
      if (!storeRoom(0, size)) return failUp(507, roomMsg(size));
      String dir = path.substring(0, path.lastIndexOf('/'));
      if (dir.length()) mkdirs(SD, dir);
      part = dir + "/.part-" + path.substring(path.lastIndexOf('/') + 1);   // hidden: a broken upload leaves nothing in sight
      out = SD.open(part, "w");
      if (!out) return failUp(507, "Can't write on the microSD");
    } else if (r.status == RAW_WRITE) {
      if (code) return;
      if (got + r.currentSize > size) return failUp(400, "More data than announced");
      if (out.write(r.buf, r.currentSize) != r.currentSize) return failUp(507, "The microSD is full");
      got += r.currentSize;
    } else if (r.status == RAW_END) {
      if (code) return;
      out.close();
      if (got != size) return failUp(400, "File incomplete");
      if (SD.exists(path)) SD.remove(path);    // (overwrite: checked at the start)
      if (!SD.rename(part, path)) return failUp(500, "Can't save " + path);
      part = "";
      storeChanged();
    } else failUp(400, "Connection dropped");
  }
  bool handle(WebServer &s, HTTPMethod, const String &) override {
    secureHeaders();
    if (!started) s.send(400, "text/plain", "No data");
    else s.send(code ? code : 200, "text/plain", code ? msg : String("ok"));
    started = false;
    return true;
  }
};

class AppHandler : public RequestHandler {
 public:
  bool canHandle(WebServer &, HTTPMethod m, const String &uri) override {
    return (m == HTTP_GET || m == HTTP_POST) && (uri.startsWith("/app/api/") || uri.startsWith("/app/f/") ||
                                                 (uri.startsWith("/app/fs/") && !uri.startsWith("/app/fs/put/")));
  }
  bool handle(WebServer &s, HTTPMethod, const String &uri) override {
    if (uri.startsWith("/app/f/")) sendAppFile(uri.substring(7));
    else if (uri.startsWith("/app/fs/")) fsCall(uri.substring(8));
    else apiCall(uri.substring(8));
    return true;
  }
};

static void routes() {
  server.addHandler(new FsPutHandler());
  server.addHandler(new AppHandler());
  server.on("/", [] { sendGz("text/html", FRAME_GZ, FRAME_GZ_LEN); });
  server.on("/app/qa.js", [] { secureHeaders(); sendGz("application/javascript", QA_JS_GZ, QA_JS_GZ_LEN); });
  server.on("/app/page", [] {
    if (!(man.perms & PM_WEB)) { server.send(404, "text/plain", "This app has no page"); return; }
    sendAppFile("page.html");
  });
  server.on("/app/info", HTTP_GET, [] {   // for the frame page (same origin, with the login)
    checkAuth();
    bool see = baseLevel() >= P_READ;
    String j = "{\"id\":\"" + jsonEsc(appId) + "\",\"name\":\"" + jsonEsc(man.name.length() ? man.name : appId) + "\",\"icon\":\"" + man.icon +
               "\",\"color\":\"" + man.color + "\",\"page\":" + ((man.perms & PM_WEB) && SD.exists(appPath(appId) + "/page.html") ? "true" : "false") +
               ",\"author\":\"" + jsonEsc(man.author) + "\",\"version\":\"" + jsonEsc(man.version) + "\",\"err\":\"" + jsonEsc(err) +
               "\",\"admin\":" + (isMasterReq() ? "true" : "false");
    if (see && launchArg.length()) { j += ",\"arg\":\"" + jsonEsc(launchArg) + "\""; launchArg = ""; }   // once: a reload doesn't do it again
    if (see) {
      j += ",\"mem\":" + String(memUsed) + ",\"peak\":" + String(memPeak) + ",\"limit\":" + String(MEM_LIMIT) + ",\"log\":[";
      for (size_t i = 0; i < logLines.size(); i++) j += String(i ? "," : "") + "\"" + jsonEsc(logLines[i]) + "\"";
      j += "]";
    }
    server.send(200, "application/json", j + "}");
  });
  server.on("/app/token", HTTP_GET, [] {   // a key for the isolated page, with this user's level
    if (!need(P_READ)) return;
    if (!isMasterReq() && !appAllowed(authAcc ? authAcc : &guest, "@" + appId)) { server.send(403, "text/plain", "You may not use this app: ask the master"); return; }
    if (tokens.size() >= MAX_TOKENS) {   // full: the key unused for the longest goes (a page closed long ago)
      size_t old = 0;
      for (size_t i = 1; i < tokens.size(); i++) if (millis() - tokens[i].used > millis() - tokens[old].used) old = i;
      tokens.erase(tokens.begin() + old);
    }
    tokens.push_back({randHex(12), authAcc ? authAcc->name : String(""), millis()});
    server.send(200, "application/json", "{\"t\":\"" + tokens.back().t + "\"}");
  });
  // The board's microphone, for the page of an app with the "microphone" permission: a WAV of
  // s seconds (1-10, 16 kHz mono), recorded while it is sent. qa.boardMic(s) in the page.
  server.on("/app/mic", HTTP_GET, [] {
    secureHeaders();
    int lvl = tokenLevel(server.arg("t"), nullptr);
    if (lvl == -2) { server.send(403, "text/plain", "You may not use this app: ask the master"); return; }
    if (lvl < P_READ) { server.send(401, "text/plain", "Log in on the board's page first"); return; }
    if (!L || !(man.perms & PM_MIC)) { server.send(403, "text/plain", "This app may not use the microphone"); return; }
    aud::sendMicWav(server, constrain((int)server.arg("s").toInt(), 1, 10));
  });
#ifndef QUASIOS_BT
  // The board's output for the sound of the page (Settings > Sound): qa.sound in the page.
  // "phone" while the phone plays: then the page plays as it always did, the board does nothing.
  server.addHandler(new SndPut());
  // qa.img(url): a picture from the internet through the board (at most 64 KB), with CORS: the page
  // can read its pixels (e.g. Radio turns the station's logo into black and white for the e-ink)
  server.on("/app/img", HTTP_GET, [] {
    secureHeaders();
    if (tokenLevel(server.arg("t")) < P_READ) { server.send(401, "text/plain", "Log in on the board's page first"); return; }
    String u = server.arg("u");
    if (!(u.startsWith("http://") || u.startsWith("https://")) || u.length() > 400 || !aud::publicHost(u)) { server.send(400, "text/plain", "Not a picture on the internet"); return; }
    if (ESP.getFreeHeap() < 70000) { server.send(503, "text/plain", "Not enough memory on the board"); return; }
    HTTPClient h;
    NetworkClient plain;
    NetworkClientSecure sec;
    bool ok;
    if (u.startsWith("https://")) { sec.useBuiltinCACertBundle(); ok = h.begin(sec, u); } else ok = h.begin(plain, u);
    if (!ok) { server.send(400, "text/plain", "Bad address"); return; }
    h.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    h.setRedirectLimit(4);
    h.setUserAgent("QuasiOS");
    h.setTimeout(5000);
    const char *keys[] = {"Content-Type"};
    h.collectHeaders(keys, 1);
    int code = h.GET();
    String ct = h.header("Content-Type");
    int len = h.getSize();
    if (code != 200 || !(ct.startsWith("image/") || ct.startsWith("application/octet-stream"))) { h.end(); server.send(502, "text/plain", "Not a picture"); return; }
    if (len > 65536) { h.end(); server.send(413, "text/plain", "The picture is too big"); return; }
    const size_t MAXB = 65536;
    uint8_t *buf = (uint8_t *)(psramFound() ? heap_caps_malloc(MAXB, MALLOC_CAP_SPIRAM) : malloc(MAXB));
    if (!buf) { h.end(); server.send(503, "text/plain", "Not enough memory on the board"); return; }
    NetworkClient *st = h.getStreamPtr();
    size_t got = 0;
    uint32_t last = millis();
    while (st && got < MAXB && (len < 0 || got < (size_t)len) && millis() - last < 5000) {
      int a = st->available();
      if (a <= 0) { if (!st->connected()) break; delay(2); continue; }
      int r = st->read(buf + got, min((size_t)a, MAXB - got));
      if (r > 0) { got += r; last = millis(); }
    }
    h.end();
    if (got >= MAXB && len < 0) { free(buf); server.send(413, "text/plain", "The picture is too big"); return; }
    server.sendHeader("Cache-Control", "max-age=3600");
    server.send_P(200, ct.length() ? ct.c_str() : "application/octet-stream", (const char *)buf, got);
    free(buf);
  });
  server.on("/app/snd", HTTP_GET, [] {
    secureHeaders();
    aud::Sink *k = tokenLevel(server.arg("t")) >= P_READ ? aud::defSink() : nullptr;
    server.send(200, "application/json", "{\"out\":\"" + String(k ? k->id : "phone") + "\",\"name\":\"" + jsonEsc(k ? k->name() : String("This phone")) +
                "\",\"rate\":" + String(aud::RATE) + ",\"on\":" + (aud::cur ? "true" : "false") +
#ifdef BOARD_RADIO
                ",\"radio\":true" +
#endif
                "}");
  });
  server.on("/app/snd/on", HTTP_POST, [] {
    secureHeaders();
    if (tokenLevel(server.arg("t")) < P_READ) { server.send(401, "text/plain", "Log in on the board's page first"); return; }
    aud::Sink *k = aud::defSink();
    if (!k) { server.send(409, "text/plain", "The phone plays"); return; }
    if (aud::cur != k) { String e = aud::start(k->id); if (e.length()) { server.send(409, "text/plain", "The board's output: " + e); return; } }
    if (server.hasArg("v")) aud::vol = constrain(server.arg("v").toInt(), 0, 100);
    server.send(200, "text/plain", k->name());
  });
  server.on("/app/snd/vol", HTTP_POST, [] {
    secureHeaders();
    if (tokenLevel(server.arg("t")) < P_READ) { server.send(401, "text/plain", ""); return; }
    aud::vol = constrain(server.arg("v").toInt(), 0, 100);
    server.send(200, "text/plain", "");
  });
  server.on("/app/snd/off", HTTP_POST, [] {
    secureHeaders();
    if (tokenLevel(server.arg("t")) < P_READ) { server.send(401, "text/plain", ""); return; }
    aud::relayStop();
    aud::radioStop();
    aud::stop();
    server.send(200, "text/plain", "");
  });
#ifdef BOARD_RADIO
  // The board plays the radio itself (MP3): the page only says which. Then /app/snd/state.
  server.on("/app/snd/play", HTTP_POST, [] {
    secureHeaders();
    if (tokenLevel(server.arg("t")) < P_READ) { server.send(401, "text/plain", "Log in on the board's page first"); return; }
    aud::relayStop();
    if (server.hasArg("v")) aud::vol = constrain(server.arg("v").toInt(), 0, 100);
    String e = aud::radioPlay(server.arg("u"));
    server.send(e.length() ? 409 : 200, "text/plain", e.length() ? e : String("tuning"));
  });
  server.on("/app/snd/state", HTTP_GET, [] { secureHeaders(); server.send(200, "application/json", aud::radioState()); });
#endif
  server.on("/app/snd/radio", HTTP_GET, [] {   // the stream through the board, only while a board output is chosen
    if (tokenLevel(server.arg("t")) < P_READ) { secureHeaders(); server.send(401, "text/plain", "Log in on the board's page first"); return; }
    aud::radioStop();
    if (!aud::defSink()) { secureHeaders(); server.send(409, "text/plain", "The phone plays"); return; }
    aud::relayStart(server, server.arg("u"));
  });
#endif
  server.on("/app/reload", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    if (L) { callGlobal("stop", 500); closeState(); }
    logLines.clear();
    full = true;
    bool ok = loadManifest(appId, man) && boot();
    server.send(ok ? 200 : 500, "text/plain", ok ? String("Reloaded") : "The app stopped: " + (man.err.length() ? man.err : err));
  });
}

// ---------- the process ----------
static void start() {
  appId = String(pId).substring(1);
  tokens.clear();
  logLines.clear();
  err = "";
  scanState = 0;
  if (!loadManifest(appId, man)) {
    if (!man.id.length()) man.id = appId;
    routes();
    fail("can't open: " + man.err);
    return;
  }
  if (!approved(man)) { routes(); fail("its permissions were never approved: open it from the NAS"); return; }
#ifndef QUASIOS_BT
  if (man.perms & PM_BLUETOOTH) { routes(); fail("it uses Bluetooth: open it from the NAS (it runs on QuasiOS-BT)"); return; }
#endif
  snprintf(pName, sizeof pName, "%s", man.name.c_str());
  routes();
  if (man.perms & PM_STORAGE) mkdirs(SD, dataDir());
  boot();
}
static void tick() {
#ifndef QUASIOS_BT
  aud::tick();                           // the page's sound on the board's output, if it plays there
#endif
  ledTick();
  if (!L) return;
  uint32_t now = millis();
  if (now - tickAt < 20) return;
  uint32_t dt = now - tickAt;
  tickAt = now;
  callGlobal("tick", (lua_Integer)(dt > 100000 ? 0 : dt), 50);
  if (man.perms & PM_LAN) lan::tick();
  if (man.perms & PM_NAS) nasd::tick();
}
static void stop() {
  if (L) { callGlobal("stop", 500); closeState(); }
  if (scanState) { WiFi.scanDelete(); scanState = 0; if (netState == NET_AP) WiFi.mode(WIFI_AP); }
  lan::stop();
  nasd::stop();
  ledStop();                             // the RGB LED off
#ifndef QUASIOS_BT
  aud::relayStop();                      // the page's sound on the board
  aud::radioStop();
  aud::stop();
#endif
#if defined(COMPANION_TX) && !defined(QUASIOS_BT)
  cmp::cancelAll();                      // its jobs on the Companion
#endif
#ifdef QUASIOS_BT
  bleStopAll();
#endif
  tokens.clear(); tokens.shrink_to_fit();
  logLines.clear(); logLines.shrink_to_fit();
  err = ""; appId = "";
  memUsed = memPeak = 0;
}
static void redraw() {
  lampCol = -1;                          // something else was on the screen: the lamp paints again
  if (!L) { if (err.length()) drawError(); return; }
  if (man.perms & PM_SCREEN) protect(screenColors, 50);
  if (L && !callGlobal("redraw", 200) && L && !drew) drawIdle();
}
static void button(BtnEvent e) {
  if (!L || !(man.perms & PM_BUTTON)) return;
  callGlobal("button", e == BTN_LONG ? "long" : "short", 50);
}

// ---------- installing and removing (used by the NAS page, master only) ----------
static String instDir(const String &id) { return String(ROOT) + "/.inst-" + id; }
static bool okAppFile(const String &n) {
  if (!okName(n) || n.indexOf(' ') >= 0 || n == "data") return false;
  String e = n.substring(n.lastIndexOf('.') + 1);
  e.toLowerCase();
  for (const char *x : {"json", "lua", "html", "css", "js", "mjs", "wasm", "png", "jpg", "jpeg", "webp", "svg", "txt", "ttf", "otf", "woff2", "bin"}) if (e == x) return true;
  return false;
}
class InstallHandler : public RequestHandler {
  int code = 0;
  String msg, path;
  File out;
  size_t size = 0, got = 0;
  bool started = false;
  void failUp(int c, const String &m) { code = c; msg = m; if (out) out.close(); if (path.length()) SD.remove(path); }
 public:
  bool canHandle(WebServer &, HTTPMethod m, const String &uri) override { return m == HTTP_POST && uri == "/os/apps/put"; }
  bool canRaw(WebServer &s, const String &uri) override { return s.method() == HTTP_POST && uri == "/os/apps/put"; }
  void raw(WebServer &s, const String &, HTTPRaw &r) override {
    if (r.status == RAW_START) {
      started = true; code = 0; msg = ""; path = ""; got = 0;
      checkAuth();
      if (!isMasterReq()) return failUp(authAcc ? 403 : 401, "Only the master can install apps");
      if (!sdOk) return failUp(507, "No microSD in the board");
      String id = rawArg("id"), f = rawArg("f");
      size = strtoul(rawArg("size").c_str(), nullptr, 10);
      if (!validId(id)) return failUp(400, "Bad app id");
      if (!okAppFile(f)) return failUp(400, "This file can't be part of an app: " + f);
      if (size > APP_FILE_MAX) return failUp(413, f + " is too big (max 16 MB per file)");
      uint64_t total = strtoull(rawArg("total").c_str(), nullptr, 10);   // the whole app, sent with its first file
      if (!storeRoom(0, rawArg("first") == "1" && total > size ? total : size)) return failUp(507, roomMsg(max((uint64_t)size, total)));
      String d = instDir(id);
      if (rawArg("first") == "1") rmrf(&SD, d);
      mkdirs(SD, d);
      path = d + "/" + f;
      out = SD.open(path, "w");
      if (!out) return failUp(507, "Can't write on the microSD");
    } else if (r.status == RAW_WRITE) {
      if (code) return;
      if (got + r.currentSize > size) return failUp(400, "More data than announced");
      if (out.write(r.buf, r.currentSize) != r.currentSize) return failUp(507, "The microSD is full");
      got += r.currentSize;
    } else if (r.status == RAW_END) {
      if (code) return;
      out.close();
      if (got != size) failUp(400, "File incomplete");
      storeChanged();
    } else failUp(400, "Connection dropped");
  }
  bool handle(WebServer &s, HTTPMethod, const String &) override {
    if (!started) s.send(400, "text/plain", "No data");
    else s.send(code ? code : 200, "text/plain", code ? msg : String("ok"));
    started = false;
    return true;
  }
};
// The picture of an app (app.json "icon": "icon.png"): only PNG, JPEG or WebP
// (an SVG can carry scripts), at most 32 KB, recognised by its first bytes.
static const size_t ICON_MAX = 32768;
static const char *iconType(File &f) {
  uint8_t h[12] = {0};
  if (f.read(h, 12) != 12) return nullptr;
  f.seek(0);
  if (h[0] == 0x89 && h[1] == 'P' && h[2] == 'N' && h[3] == 'G') return "image/png";
  if (h[0] == 0xFF && h[1] == 0xD8 && h[2] == 0xFF) return "image/jpeg";
  if (!memcmp(h, "RIFF", 4) && !memcmp(h + 8, "WEBP", 4)) return "image/webp";
  return nullptr;
}
// "" or the address of the app's picture (v = its size: a new picture gets a new address)
static String imgUrl(const Manifest &m) {
  if (!m.img.length()) return "";
  File f = SD.open(appPath(m.id) + "/" + m.img, "r");
  String u;
  if (f && f.size() <= ICON_MAX && iconType(f)) u = "/os/apps/icon?id=" + m.id + "&v=" + String((uint32_t)f.size());
  if (f) f.close();
  return u;
}
// The uploaded files (in instDir(id), on the microSD) become the app: checked,
// the old files out (its data/ stays), the permissions approved. The App
// Installer of the NAS page ends with it (/os/apps/commit), and so does the
// USB console ("appinst commit <id>"): one way to install, whatever the road.
static int installStaged(const String &id, String &msg) {
  String src = instDir(id);
  if (!sdOk) { msg = "No microSD in the board"; return 507; }
  if (!validId(id) || !SD.exists(src)) { msg = "Nothing was uploaded"; return 400; }
  Manifest m;
  String j = readSmall(src + "/app.json", 4096);
  size_t total = 0;
  int nfiles = 0;
  File d = SD.open(src);
  for (File f = d ? d.openNextFile() : File(); f; f = d.openNextFile()) { total += f.size(); nfiles++; f.close(); }
  if (d) d.close();
  String bad = !j.length() ? String("app.json is missing") : !parseManifest(j, id, m) ? m.err
             : !SD.exists(src + "/main.lua") ? String("main.lua is missing")
             : total > APP_TOTAL_MAX ? String("the app is bigger than 32 MB") : nfiles > APP_FILES_MAX ? String("more than 64 files") : String("");
  if (bad.length()) { rmrf(&SD, src); msg = "Not installed: " + bad; return 400; }
  String dst = appPath(id);
  mkdirs(SD, dst);
  File o = SD.open(dst);                       // an update: old files out, data/ stays
  std::vector<String> old;
  for (File f = o ? o.openNextFile() : File(); f; f = o.openNextFile()) { if (!f.isDirectory()) old.push_back(dst + "/" + baseName(f.name())); f.close(); }
  if (o) o.close();
  for (auto &p : old) SD.remove(p);
  d = SD.open(src);
  std::vector<String> fresh;
  for (File f = d ? d.openNextFile() : File(); f; f = d.openNextFile()) { fresh.push_back(baseName(f.name())); f.close(); }
  if (d) d.close();
  for (auto &n : fresh) SD.rename(src + "/" + n, dst + "/" + n);
  rmrf(&SD, src);
  approve(m);                                  // the master saw the permissions before uploading
  storeChanged();
  msg = m.name + " installed";
  return 200;
}
// The App Installer over the USB cable (the console, master or physical access):
//   appinst begin <id>    empties the folder the files go to (microSD only)
//   rx /.sys/apps/.inst-<id>/<file> ...   each file (tools/sd_send.py)
//   appinst commit <id>   checks every file as /os/apps/put does, then installStaged()
static String usbInstall(const String &op, const String &id) {
  if (!sdOk) return "appinst failed: no microSD in the board";
  if (!validId(id)) return "appinst failed: bad app id";
  String d = instDir(id);
  if (op == "begin") { rmrf(&SD, d); mkdirs(SD, d); return "appinst ready " + d; }
  if (op != "commit") return "appinst begin <id> | appinst commit <id>";
  String bad;
  File dir = SD.open(d);
  for (File f = dir ? dir.openNextFile() : File(); f && !bad.length(); f = dir.openNextFile()) {
    String n = baseName(f.name());
    if (f.isDirectory() || !okAppFile(n)) bad = "this file can't be part of an app: " + n;
    else if (f.size() > APP_FILE_MAX) bad = n + " is too big (max 16 MB per file)";
    f.close();
  }
  if (dir) dir.close();
  if (bad.length()) { rmrf(&SD, d); return "appinst failed: " + bad; }
  String msg;
  return (installStaged(id, msg) == 200 ? "appinst ok: " : "appinst failed: ") + msg;
}
static void adminRoutes() {
  server.addHandler(new InstallHandler());
  server.on("/os/apps/icon", HTTP_GET, [] {
    if (!need(P_READ)) return;
    Manifest m;
    String id = server.arg("id");
    if (!validId(id) || !loadManifest(id, m) || !m.img.length()) { server.send(404, "text/plain", "No picture"); return; }
    File f = SD.open(appPath(id) + "/" + m.img, "r");
    const char *type = f && f.size() <= ICON_MAX ? iconType(f) : nullptr;
    if (!type) { if (f) f.close(); server.send(404, "text/plain", "No valid picture (PNG, JPEG or WebP, max 32 KB)"); return; }
    server.sendHeader("Cache-Control", "max-age=86400");
    server.sendHeader("X-Content-Type-Options", "nosniff");
    server.sendHeader("Content-Security-Policy", "sandbox; default-src 'none'");
    server.streamFile(f, type);
    f.close();
  });
  server.on("/os/apps/commit", HTTP_POST, [] {   // the uploaded files become the app (its data/ is kept)
    if (!need(P_ADMIN)) return;
    String msg;
    int code = installStaged(server.arg("id"), msg);
    server.send(code, "text/plain", msg);
  });
  server.on("/os/apps/approve", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    Manifest m;
    if (!loadManifest(server.arg("id"), m)) { server.send(400, "text/plain", "Can't use this app: " + m.err); return; }
    approve(m);
    server.send(200, "text/plain", "Permissions approved");
  });
  server.on("/os/apps/remove", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    String id = server.arg("id");
    if (!validId(id) || !SD.exists(appPath(id))) { server.send(404, "text/plain", "App not found"); return; }
    if (server.arg("data") == "1") rmrf(&SD, appPath(id));
    else {                                       // keep data/: remove everything else
      File o = SD.open(appPath(id));
      std::vector<String> old;
      for (File f = o ? o.openNextFile() : File(); f; f = o.openNextFile()) { if (!f.isDirectory()) old.push_back(appPath(id) + "/" + baseName(f.name())); f.close(); }
      if (o) o.close();
      for (auto &p : old) SD.remove(p);
    }
    storeChanged();
    server.send(200, "text/plain", "App removed");
  });
}

// Hardware an app needs and the board doesn't have ("" = all there); as os.h missingHw, for
// a script app (no PF_EINK: an e-ink screen doesn't count).
static String hwMiss(uint8_t hw) {
  if ((hw & HW_SCREEN) && !hasScreen) return "it needs the board's screen, and no screen is connected";
  if ((hw & HW_SCREEN) && einkMode) return "it needs a colour screen (LCD): it can't draw on this board's e-ink";
  if ((hw & HW_MIC) && !aud::micPresent()) return "it needs a microphone on the board (Settings > Advanced settings > Board audio)";
  if ((hw & HW_SPEAKER) && !aud::speakerPresent()) return "it needs a speaker on the board (Settings > Advanced settings > Board audio)";
#ifndef RGB_LED_PINS
  if (hw & HW_RGBLED) return "it needs an RGB LED on the board (a WS2812, as on the ESP32-S3 DevKit): this board has none";
  if ((hw & HW_LIGHT) && (!hasScreen || einkMode)) return "it needs a light: this board has no RGB LED, and no LCD screen to use instead";
#endif
  return "";
}
// The installed script apps, for /os/procs (same fields as the built-in ones).
static String listJson(bool masterView) {
  String j;
  File d = sdOk ? SD.open(ROOT) : File();
  int n = 0;
  for (File f = d ? d.openNextFile() : File(); f && n < 30; f = d.openNextFile()) {
    String id = baseName(f.name());
    bool dir = f.isDirectory();
    f.close();
    if (!dir || id[0] == '.' || !SD.exists(appPath(id) + "/app.json")) continue;
    Manifest m;
    bool ok = loadManifest(id, m);
    if (!m.id.length()) m.id = id;
    j += String(",{\"id\":\"@") + jsonEsc(id) + "\",\"name\":\"" + jsonEsc(m.name.length() ? m.name : id) + "\",\"icon\":\"" + m.icon +
         "\",\"desc\":\"" + jsonEsc(m.desc) + "\",\"color\":\"" + m.color + "\",\"default\":false,\"dir\":\"" + (m.perms & PM_STORAGE ? appPath(id) + "/data" : String("")) +
         "\",\"cat\":\"" + jsonEsc(m.cat) + "\",\"boot\":" + ((m.perms & PM_BLUETOOTH) ? "true,\"bt\":true" : "false") + ",\"miss\":\"" + jsonEsc(ok ? hwMiss(m.hw) : m.err) +
         "\",\"s\":0,\"script\":true,\"author\":\"" + jsonEsc(m.author) + "\",\"ver\":\"" + jsonEsc(m.version) +
         "\",\"perm\":" + permWords(m.perms) + ",\"img\":\"" + imgUrl(m) + "\",\"ok\":" + (ok && approved(m) ? "true" : "false") + "}";
    n++;
  }
  if (d) d.close();
  (void)masterView;
  return j;
}

}  // namespace qs
