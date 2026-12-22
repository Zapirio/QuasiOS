// Q Automate: "when this happens, do that", made by the master on the page /auto.
// OFF until the master turns it on (feats.h); then the rules are read from the card and
// checked once a second, whatever app runs (the NAS or another one).
//
// Rules: /.sys/auto/rules.txt (the internal memory without a card), one per block:
//   R \t on(0|1) \t name \t when \t a \t b \t c
//   A \t do \t a \t b \t c              (up to 3 actions, in order)
// History: /.sys/auto/history.txt ("unix time \t rule \t result", the last ~16 KB).
// Notifications (the action "notify"): the last ones in RAM, for the NAS page
// (/api/auto/alerts) and the board's screen (while the NAS shows its pages).
//
// Connections with the outside, each OFF by default (Q Automate > Connections, master):
//   - dev: commands and questions to the paired boards (ESP-NOW or HTTP, nas_devices.h:
//          the board fetches them; it also needs the Commands permission). A question's
//          answer starts the rules "A device answers";
//   - out: calls to an address, http:// or https:// (certificates checked), GET or POST,
//          one at a time in a task of its own (its memory only while it runs);
//   - in:  a call from outside starts the rules "A call from outside":
//          GET or POST http://<board>/hook/<key>/<name>?text=...  (the key is made when
//          this is turned on; a new key cuts the old address off).
// While a connection is off its kinds are greyed out on the page and can't be saved,
// and nothing of it takes memory. Every piece of news comes through autom::event().
// Included by os.h (it opens apps, so it comes after osSwitch).
#pragma once
#ifndef QUASIOS_BT
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include "netgate.h"   // HTTPS calls: one at a time in all of QuasiOS, and only with memory to spare

namespace autom {

// ---------------------------------------------------------------- the kinds
enum When : uint8_t { W_TIME, W_EVERY, W_BOOT, W_SPACE, W_DEV_STATUS, W_DEV_VALUE, W_DEV_LOG, W_DEV_FILE, W_DEV_SILENT, W_DEV_BACK,
                      W_DEV_REPLY, W_HOOK_IN, W_HOME, W_N };
enum Do : uint8_t { D_NOTIFY, D_TRASH, D_CLEAN, D_OPEN, D_HOME, D_SCREEN, D_WAKE, D_LOG,
                    D_DEV_CMD, D_DEV_ASK, D_HOOK_OUT, D_HOME_SET, D_N };
enum : uint8_t { CX_NONE, CX_DEV, CX_OUT, CX_IN, CX_HOME, CX_N };   // which connection a kind needs
struct Kind { const char *id; uint8_t cx; };
static const Kind WHEN[W_N] = {{"time", 0}, {"every", 0}, {"boot", 0}, {"space", 0}, {"dev-status", 0}, {"dev-value", 0}, {"dev-log", 0},
                               {"dev-file", 0}, {"dev-silent", 0}, {"dev-back", 0}, {"dev-reply", CX_DEV}, {"hook-in", CX_IN}, {"home-state", CX_HOME}};
static const Kind DO[D_N] = {{"notify", 0}, {"trash", 0}, {"clean", 0}, {"open", 0}, {"home", 0}, {"screen", 0}, {"wake", 0}, {"log", 0},
                             {"dev-cmd", CX_DEV}, {"dev-ask", CX_DEV}, {"hook-out", CX_OUT}, {"home-set", CX_HOME}};
static int whenOf(const String &s) { for (int i = 0; i < W_N; i++) if (s == WHEN[i].id) return i; return -1; }
static int doOf(const String &s) { for (int i = 0; i < D_N; i++) if (s == DO[i].id) return i; return -1; }

static const int MAXRULES = 24, MAXACT = 3;
static const char *DIR_ = "/.sys/auto";
struct Act { uint8_t d = D_NOTIFY; String a, b, c; };
struct Rule {
  String name;
  bool on = true;
  uint8_t w = W_TIME;
  String a, b, c;
  Act act[MAXACT];
  uint8_t nact = 0;
  // state (RAM only)
  uint32_t firedAt = 0;      // millis() of the last run (0 = not since boot)
  bool armed = true;         // thresholds: fires once when crossed, again after going back
  uint32_t everyAt = 0;
  String last;               // result of the last run
  String lastSrc;            // who started it last (a rule for any home device: each one counts)
};
static std::vector<Rule> rules;
static bool loaded = false;

// The connections (all off until the master turns them on): NVS "auto" dev / out / in / home,
// and the key of the incoming address.
static bool cx[CX_N] = {true, false, false, false, false};
static String hookKey;
static void cxLoad() {
  prefs.begin("auto", true);
  cx[CX_DEV] = prefs.getBool("dev", false);
  cx[CX_OUT] = prefs.getBool("out", false);
  cx[CX_IN] = prefs.getBool("in", false);
  cx[CX_HOME] = prefs.getBool("home", false);
  hookKey = prefs.getString("key", "");
  prefs.end();
}
static bool usable(uint8_t need) { return need == CX_NONE || cx[need]; }

// ---------------------------------------------------------------- notifications
struct Note { uint32_t seq, t; String text; };
static std::vector<Note> notes;
static uint32_t noteSeq = 0;
static String lcdNote;       // for the NAS: shown on the board's screen once
static void notify(const String &text) {
  notes.push_back({++noteSeq, clockValid() ? (uint32_t)time(nullptr) : 0, text.substring(0, 200)});
  if (notes.size() > 10) notes.erase(notes.begin());
  lcdNote = text.substring(0, 120);
}
static String takeLcd() { String s = lcdNote; lcdNote = ""; return s; }

// ---------------------------------------------------------------- files
static fs::FS *afs() { return sdOk ? (fs::FS *)&SD : intOk ? (fs::FS *)&LittleFS : nullptr; }
static String clean(String s, size_t max) { s.replace("\t", " "); s.replace("\r", " "); s.replace("\n", " "); s.trim(); return s.substring(0, max); }
static String fld(const String &l, int n) {
  int a = 0;
  for (int i = 0; i < n; i++) { a = l.indexOf('\t', a); if (a < 0) return ""; a++; }
  int b = l.indexOf('\t', a);
  return b < 0 ? l.substring(a) : l.substring(a, b);
}
static void load() {
  loaded = true;
  rules.clear();
  fs::FS *f = afs();
  if (!f) return;
  File in = f->open(String(DIR_) + "/rules.txt", "r");
  while (in && in.available()) {
    String l = in.readStringUntil('\n');
    l.replace("\r", "");
    if (l.startsWith("R\t") && (int)rules.size() < MAXRULES) {
      int w = whenOf(fld(l, 3));
      if (w < 0) { rules.push_back(Rule()); rules.back().on = false; rules.back().name = fld(l, 2) + " (unknown kind)"; continue; }
      Rule r;
      r.on = fld(l, 1) == "1"; r.name = fld(l, 2); r.w = w; r.a = fld(l, 4); r.b = fld(l, 5); r.c = fld(l, 6);
      r.everyAt = millis();
      rules.push_back(r);
    } else if (l.startsWith("A\t") && rules.size() && rules.back().nact < MAXACT) {
      int d = doOf(fld(l, 1));
      if (d < 0) continue;
      Act &a = rules.back().act[rules.back().nact++];
      a.d = d; a.a = fld(l, 2); a.b = fld(l, 3); a.c = fld(l, 4);
    }
  }
  if (in) in.close();
}
static bool save() {
  fs::FS *f = afs();
  if (!f) return false;
  mkdirs(*f, DIR_);
  String p = String(DIR_) + "/rules.txt", tmp = p + ".new";
  File o = f->open(tmp, "w");
  if (!o) return false;
  for (auto &r : rules) {
    o.print("R\t" + String(r.on ? 1 : 0) + "\t" + r.name + "\t" + WHEN[r.w].id + "\t" + r.a + "\t" + r.b + "\t" + r.c + "\n");
    for (int i = 0; i < r.nact; i++) o.print(String("A\t") + DO[r.act[i].d].id + "\t" + r.act[i].a + "\t" + r.act[i].b + "\t" + r.act[i].c + "\n");
  }
  o.close();
  f->remove(p);
  bool ok = f->rename(tmp, p);
  storeChanged();
  return ok;
}
static void history(const String &rule, const String &res) {
  fs::FS *f = afs();
  if (!f) return;
  mkdirs(*f, DIR_);
  String p = String(DIR_) + "/history.txt";
  File x = f->open(p, "r");
  bool big = x && x.size() > 16384;
  if (x) x.close();
  if (big) { f->remove(p + ".old"); f->rename(p, p + ".old"); }
  File o = f->open(p, FILE_APPEND);
  if (!o) return;
  o.print(String(clockValid() ? (uint32_t)time(nullptr) : 0) + "\t" + rule + "\t" + res + "\n");
  o.close();
}

// ---------------------------------------------------------------- the actions
static String fill(String s, const String &src, const String &text) { s.replace("{device}", src); s.replace("{text}", text); return s; }
static String emptyTrash() {
  int n = 0;
  for (int s = 0; s < 2; s++) {
    fs::FS *f = store(s);
    if (!f || !f->exists(TRASH)) continue;
    rmrf(f, TRASH);
    mkdirs(*f, TRASH);
    n++;
  }
  storeChanged();
  return n ? "" : "no trash to empty";
}
static String cleanFolder(const String &dir, uint32_t days) {   // files older than `days`, in that folder only
  if (!clockValid()) return "the board doesn't know the date yet";
  if (!dir.startsWith("/") || dir.startsWith("/.") || dir.indexOf("/.") >= 0 || dir.indexOf("..") >= 0 || dir == "/") return "not a folder that can be cleaned";
  if (!sdOk) return "no microSD";
  File d = SD.open(dir);
  if (!d || !d.isDirectory()) { if (d) d.close(); return "no such folder"; }
  uint32_t limit = (uint32_t)time(nullptr) - days * 86400UL;
  std::vector<String> gone;
  for (File e = d.openNextFile(); e && gone.size() < 200; e = d.openNextFile()) {
    bool old = !e.isDirectory() && e.name()[0] != '.' && e.getLastWrite() > 0 && (uint32_t)e.getLastWrite() < limit;
    if (old) gone.push_back(dir + "/" + baseName(e.name()));
    e.close();
  }
  d.close();
  for (auto &p : gone) SD.remove(p);
  if (gone.size()) storeChanged();
  return gone.size() ? "" : "nothing old enough";
}
// ---------------------------------------------------------------- calls out (http / https)
// One at a time, in a task of its own (TLS needs ~45 KB of heap and a big stack: only
// while the call runs). The result goes to the history when it comes.
struct Call { String rule, url, method, body; bool again = false; };   // again: already tried a second time
static std::vector<Call> calls;            // waiting
static Call callNow;
static String callRes;
static volatile uint8_t callSt = 0;        // 0 idle, 1 running, 2 done
static volatile bool callFail = false;     // no answer (the connection, or the site's certificate)
static uint32_t callFrom = 0;              // millis() when it started
static String pctEnc(const String &s) {
  String o;
  for (char c : s) { if (isalnum((unsigned char)c) || strchr("-_.~", c)) o += c; else { char b[4]; snprintf(b, sizeof b, "%%%02X", (uint8_t)c); o += b; } }
  return o;
}
static bool okUrl(const String &u) {
  if (!(u.startsWith("http://") || u.startsWith("https://")) || u.length() < 10 || u.length() > 200) return false;
  for (char c : u) if ((uint8_t)c <= ' ' || c == '"' || c == '<' || c == '>') return false;
  return true;
}
static String callAdd(const Rule &r, const Act &a, const String &src, const String &text) {
  if (calls.size() >= 4) return "too many calls waiting";
  String u = a.a;
  u.replace("{device}", pctEnc(src));
  u.replace("{text}", pctEnc(text));
  if (!okUrl(u)) return "bad address";
  calls.push_back({r.name, u, a.b == "POST" ? "POST" : "GET", fill(a.c, src, text)});
  return "";
}
static void callTask(void *) {
  String res;
  {
    HTTPClient h;
    h.setConnectTimeout(5000);
    h.setTimeout(8000);
    h.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    NetworkClientSecure *sc = nullptr;
    WiFiClient *pc = nullptr;
    bool ok;
    if (callNow.url.startsWith("https://")) { sc = new (std::nothrow) NetworkClientSecure(); if (sc) sc->useBuiltinCACertBundle(); ok = sc && h.begin(*sc, callNow.url); }
    else { pc = new (std::nothrow) WiFiClient(); ok = pc && h.begin(*pc, callNow.url); }
    if (!ok) { res = "can't start the call"; callFail = true; }
    else {
      int code;
      if (callNow.method == "POST") { h.addHeader("Content-Type", "text/plain; charset=utf-8"); code = h.POST(callNow.body); }
      else code = h.GET();
      if (code <= 0) { res = HTTPClient::errorToString(code); callFail = true; }
      else {
        res = "answered " + String(code);
        int sz = h.getSize();
        if (sz > 0 && sz <= 512) { String b = h.getString(); b.replace("\n", " "); b.replace("\r", " "); b.replace("\t", " "); res += ": " + b.substring(0, 80); }
      }
      h.end();
    }
    delete sc;
    delete pc;
  }
  if (callNow.url.startsWith("https://")) netgate::give(netgate::AUTO);   // its memory is back
  callRes = res;
  callSt = 2;
  vTaskDelete(nullptr);
}
static void callTick() {
  if (callSt == 2) {
    // the site's certificate was not among the board's: looked for on the microSD now (certs.h); found: once more
    bool looked = callFail && callNow.url.startsWith("https://") && (certs::want.load() || (certs::lookedAt && (int32_t)(certs::lookedAt - callFrom) >= 0));
    bool got = looked && (certs::want.load() ? certs::lookup() : !certs::lastMiss.length());
    if (got && !callNow.again) { callNow.again = true; calls.insert(calls.begin(), callNow); }
    else history(callNow.rule, "call " + callNow.url.substring(0, 60) + ": " + (looked && !got ? certs::why() : callRes));
    callNow = Call(); callRes = ""; callFail = false; callSt = 0;
  }
  if (callSt || calls.empty()) return;
  if (!cx[CX_OUT]) { calls.clear(); calls.shrink_to_fit(); return; }
  bool tls = calls.front().url.startsWith("https://");
  if (tls && netState != NET_STA) {
    history(calls.front().rule, "call: the board is not on a Wi-Fi with internet");
    calls.erase(calls.begin());
    return;
  }
  // HTTPS: it waits its turn (BTC etc., Weather, the update) and memory to spare, up to a minute
  static uint32_t waitFrom = 0;
  if (tls && !netgate::take(netgate::AUTO)) {
    if (!waitFrom) waitFrom = millis() | 1;
    if (millis() - waitFrom < 60000) return;
    waitFrom = 0;
    history(calls.front().rule, "call: not made, " + netgate::why());
    calls.erase(calls.begin());
    return;
  }
  waitFrom = 0;
  callNow = calls.front();
  calls.erase(calls.begin());
  if (calls.empty()) calls.shrink_to_fit();
  callSt = 1;
  callFail = false;
  callFrom = millis();
  if (xTaskCreate(callTask, "autocall", 10240, nullptr, 1, nullptr) != pdPASS) {
    callSt = 0;
    if (tls) netgate::give(netgate::AUTO);
    history(callNow.rule, "call: no memory for it");
  }
}

#include "autom_home.h"   // the connection "Home": Shelly, Tasmota, WLED on the home network

static String runAct(const Rule &r, const Act &a, const String &src, const String &text) {
  if (!usable(DO[a.d].cx)) return "its connection is off (Connections)";
  switch (a.d) {
    case D_NOTIFY: notify(fill(a.a, src, text)); return "";
    case D_LOG: return "";                                   // the history line is the log
    case D_TRASH: return emptyTrash();
    case D_CLEAN: return cleanFolder(a.a, max(1L, a.b.toInt()));
    case D_HOME:
      if (osProc == DEFAULT_PROC) return "";
      osSwitch(DEFAULT_PROC, 500);
      return "";
    case D_OPEN: {
      if (a.a == osProc->id) return "";
      String err;
      const Proc *p = findAnyProc(a.a, err);
      if (!p) return err;
      osSwitch(p, 500);
      return "";
    }
    case D_SCREEN:
      if (!hasScreen) return "no screen";
      setScreen(a.a != "off");
      return "";
    case D_DEV_CMD:
    case D_DEV_ASK: {
      String e = devs::mailAdd(a.a, a.d == D_DEV_ASK ? nlp::K_ASK : nlp::K_CMD, a.b, fill(a.c, src, text), 1800, r.name);
      return e.length() ? e : String("");
    }
    case D_HOOK_OUT: return callAdd(r, a, src, text);
    case D_HOME_SET: return home::act(a.a, a.b, a.c, r.name);
    case D_WAKE: {
      uint8_t m[6];
      if (!lan::parseMac(a.a.c_str(), m)) return "bad MAC address";
      return lan::wake(m) ? "" : "couldn't send on the network";
    }
  }
  return "unknown action";
}
static void fire(Rule &r, const String &src = "", const String &text = "") {
  r.firedAt = millis() | 1;
  String res, said;
  for (int i = 0; i < r.nact; i++) {
    if (r.act[i].d == D_LOG) said += String(said.length() ? " " : "") + fill(r.act[i].a, src, text);
    String e = runAct(r, r.act[i], src, text);
    if (e.length()) res += String(res.length() ? "; " : "") + DO[r.act[i].d].id + ": " + e;
  }
  r.last = res.length() ? res : "done";
  if (said.length()) r.last = said + (res.length() ? " (" + res + ")" : "");
  history(r.name, r.last + (src.length() ? " [" + src + "]" : ""));
}

// ---------------------------------------------------------------- the events
// The one door for news: kind is a When (W_DEV_STATUS...), source who sent it (a
// device's name), text what it says. Kept in a short queue, looked at by tick().
struct Ev { uint8_t kind; String src, text; };
static std::vector<Ev> queue;
static void event(uint8_t kind, const String &src, const String &text) {
  if (!loaded || rules.empty() || queue.size() >= 8) return;
  queue.push_back({kind, src.substring(0, 32), text.substring(0, 200)});
}
// A board answered a command or a question (or didn't: res 255). Into the history; a
// question's answer is also news for the rules "A device answers".
static void devAnswer(const String &dev, uint8_t kind, const String &name, uint8_t res, const String &text, const String &rule) {
  const char *how = res == nlp::RES_OK ? (kind == nlp::K_ASK ? "answered" : "done") : res == nlp::RES_UNKNOWN ? "doesn't know it" : res == nlp::RES_FAIL ? "failed" : "no answer";
  history(rule, dev + " " + (kind == nlp::K_ASK ? "asked " : "command ") + name + ": " + how + (text.length() ? ": " + text : String("")));
  if (kind == nlp::K_ASK && res == nlp::RES_OK) event(W_DEV_REPLY, dev, name + " " + text);
}
// What the device code calls (nas_devices.h, nas_espnow.h)
static void devStatus(const String &dev, const String &text, bool changed) {
  if (changed) event(W_DEV_STATUS, dev, text);
  event(W_DEV_VALUE, dev, text);
}
static void devLog(const String &dev, const String &text) { event(W_DEV_LOG, dev, text); }
static void devFile(const String &dev, const String &name) { event(W_DEV_FILE, dev, name); }
static bool numCmp(const String &text, const String &key, const String &cond, bool &known) {   // "temp=31.5" against ">30"
  known = false;
  int at = -1;
  for (int from = 0; (at = text.indexOf(key + "=", from)) >= 0; from = at + 1)
    if (at == 0 || text[at - 1] == ' ' || text[at - 1] == ',' || text[at - 1] == ';') break;
  if (at < 0 || !cond.length()) return false;
  known = true;
  float v = text.substring(at + key.length() + 1).toFloat(), t = cond.substring(1).toFloat();
  char op = cond[0];
  return op == '>' ? v > t : op == '<' ? v < t : fabsf(v - t) < 0.001f;
}
static bool contains(String hay, String needle) { hay.toLowerCase(); needle.toLowerCase(); return needle.length() && hay.indexOf(needle) >= 0; }
static void onEvent(const Ev &e) {
  for (auto &r : rules) {
    if (!r.on || r.w != e.kind || (r.a.length() && r.a != e.src)) continue;
    bool hit = false;
    switch (r.w) {
      case W_DEV_STATUS: hit = !r.b.length() || e.text == r.b || e.text.startsWith(r.b + " "); break;
      case W_DEV_LOG: hit = contains(e.text, r.b); break;
      case W_DEV_FILE: hit = !r.b.length() || contains(e.text, r.b); break;
      case W_DEV_VALUE: {
        bool known;
        bool now = numCmp(e.text, r.b, r.c, known);
        if (!known) continue;
        hit = now && r.armed;
        r.armed = !now;
        break;
      }
      case W_DEV_REPLY: {                                    // text: "<question> <answer>"
        if (r.b.length() && !e.text.startsWith(r.b + " ")) continue;
        String ans = e.text.substring(e.text.indexOf(' ') + 1);
        if (!r.c.length()) hit = true;
        else if (strchr("<>=", r.c[0])) { bool k; hit = numCmp("v=" + ans, "v", r.c, k); }
        else hit = contains(ans, r.c);
        break;
      }
      case W_HOOK_IN: hit = !r.b.length() || contains(e.text, r.b); break;
      case W_HOME:                                           // "for at least N minutes": minute() looks at it
        if (r.c.toInt() > 0) continue;
        hit = !r.b.length() || e.text == r.b;
        break;
      default: hit = true;
    }
    // a chatty device: at most once in 5 s (home devices: each one, so "all off" is seen for all of them)
    if (hit && (!r.firedAt || millis() - r.firedAt > 5000 || (r.w == W_HOME && r.lastSrc != e.src))) { r.lastSrc = e.src; fire(r, e.src, e.text); }
  }
}

// ---------------------------------------------------------------- once a second
static int lastMin = -1;
static bool booted = false;
static void minute(const struct tm *t) {
  for (auto &r : rules) {
    if (!r.on) continue;
    if (r.w == W_TIME && t) {
      int h = r.a.substring(0, 2).toInt(), m = r.a.substring(3, 5).toInt();
      int wd = (t->tm_wday + 6) % 7;                         // 0 = Monday
      bool day = r.b.length() != 7 || r.b[wd] == '1';
      if (day && t->tm_hour == h && t->tm_min == m) fire(r);
    } else if (r.w == W_SPACE) {
      int s = r.a == "int" ? 1 : 0;
      uint64_t tot, used;
      storeUsage(s, tot, used);
      if (!tot) continue;
      float freePct = 100.0f * (tot - used) / tot, thr = r.b.toFloat();
      if (freePct < thr && r.armed) { r.armed = false; fire(r, s ? "internal memory" : "microSD", String((int)freePct) + "% free"); }
      else if (freePct > thr + 2) r.armed = true;
    } else if (r.w == W_DEV_SILENT || r.w == W_DEV_BACK) {
      devs::Dev *d = devs::byName(r.a);
      if (!d) continue;
      uint32_t mins = max(1L, r.b.toInt());
      uint32_t quiet = d->seen ? (millis() - d->seen) / 60000 : millis() / 60000;
      bool silent = quiet >= mins;
      if (r.w == W_DEV_SILENT) { if (silent && r.armed) { r.armed = false; fire(r, r.a, "silent for " + String(quiet) + " min"); } else if (!silent) r.armed = true; }
      else { if (silent) r.armed = true; else if (r.armed && d->seen) { r.armed = false; fire(r, r.a, "back"); } }
    }
  }
}
static void tick() {
  if (!feat::on(feat::AUTO)) {
    if (loaded) { rules.clear(); rules.shrink_to_fit(); queue.clear(); notes.clear(); notes.shrink_to_fit(); lcdNote = ""; loaded = false; }
    if (devs::mailOn) { devs::mailOn = false; devs::mail.clear(); devs::mail.shrink_to_fit(); }
    calls.clear();
    if (home::loaded) home::clear();
    return;
  }
  if (!loaded) { if (!afs()) return; load(); cxLoad(); for (auto &r : rules) if (r.w == W_DEV_BACK) r.armed = false; }
  devs::mailOn = cx[CX_DEV];
  if (callSt || calls.size()) callTick();
  if (cx[CX_HOME]) home::tick();
  else if (home::loaded) home::clear();
  if (!booted) {                                             // "when the board starts": once, at the first look
    booted = true;
    if (millis() < 300000) for (auto &r : rules) if (r.on && r.w == W_BOOT) fire(r);
  }
  while (queue.size()) { Ev e = queue.front(); queue.erase(queue.begin()); onEvent(e); }
  if (cx[CX_HOME])                                           // a home device on (or off) for at least N minutes
    for (auto &r : rules) {
      if (!r.on || r.w != W_HOME || r.c.toInt() <= 0) continue;
      home::Dev *d = home::byName(r.a);
      if (!d || d->on < 0) continue;                         // not known: nothing changes
      bool now = d->on == (r.b == "off" ? 0 : 1) && d->since && millis() - d->since >= (uint32_t)r.c.toInt() * 60000UL;
      if (now && r.armed) { r.armed = false; fire(r, d->name, String(d->on ? "on" : "off") + " for " + String((millis() - d->since) / 60000) + " min"); }
      else if (!now) r.armed = true;
    }
  for (auto &r : rules)
    if (r.on && r.w == W_EVERY) {
      uint32_t ms = constrain(r.a.toInt(), 1L, 10080L) * 60000UL;
      if (millis() - r.everyAt >= ms) { r.everyAt = millis(); fire(r); }
    }
  int m = millis() / 60000;
  if (m == lastMin) return;
  lastMin = m;
  struct tm t;
  bool ok = clockValid() && getLocalTime(&t, 0);
  minute(ok ? &t : nullptr);
}

// ---------------------------------------------------------------- the page
static String js(const String &s) { return "\"" + jsonEsc(s) + "\""; }
static String ruleJson(size_t i) {
  Rule &r = rules[i];
  String j = "{\"i\":" + String(i) + ",\"on\":" + (r.on ? "1" : "0") + ",\"name\":" + js(r.name) + ",\"w\":\"" + WHEN[r.w].id + "\",\"a\":" + js(r.a) +
             ",\"b\":" + js(r.b) + ",\"c\":" + js(r.c) + ",\"last\":" + js(r.last) + ",\"ago\":" + String(r.firedAt ? (millis() - r.firedAt) / 1000 : -1) + ",\"acts\":[";
  for (int k = 0; k < r.nact; k++)
    j += String(k ? "," : "") + "{\"d\":\"" + DO[r.act[k].d].id + "\",\"a\":" + js(r.act[k].a) + ",\"b\":" + js(r.act[k].b) + ",\"c\":" + js(r.act[k].c) + "}";
  return j + "]}";
}
static String stateJson() {
  String j = "{\"clock\":" + String(clockValid() ? 1 : 0) + ",\"store\":" + (afs() ? "1" : "0") + ",\"rules\":[";
  for (size_t i = 0; i < rules.size(); i++) j += String(i ? "," : "") + ruleJson(i);
  j += "],\"when\":[";
  for (int i = 0; i < W_N; i++) j += String(i ? "," : "") + "{\"id\":\"" + WHEN[i].id + "\",\"cx\":" + WHEN[i].cx + "}";
  j += "],\"do\":[";
  for (int i = 0; i < D_N; i++) j += String(i ? "," : "") + "{\"id\":\"" + DO[i].id + "\",\"cx\":" + DO[i].cx + "}";
  j += "],\"cx\":[1," + String(cx[1]) + "," + String(cx[2]) + "," + String(cx[3]) + "," + String(cx[4]) + "],\"key\":" + js(cx[CX_IN] ? hookKey : String("")) +
       ",\"ip\":" + js((netState == NET_STA ? WiFi.localIP() : WiFi.softAPIP()).toString()) + ",\"esp\":" + (devs::on ? "1" : "0") + ",\"cmdDevs\":[";
  { bool f = true; for (auto &d : devs::list) if (d.perm & devs::PERM_CMD) { j += String(f ? "" : ",") + js(d.name); f = false; } }
  j += "],\"devices\":[";
  for (size_t i = 0; i < devs::list.size(); i++) j += String(i ? "," : "") + js(devs::list[i].name);
  j += "],\"home\":[";
  if (cx[CX_HOME]) { if (!home::loaded) home::load(); for (size_t i = 0; i < home::list.size(); i++) j += String(i ? "," : "") + "{\"n\":" + js(home::list[i].name) + ",\"t\":\"" + home::TYPE[home::list[i].type] + "\"}"; }
  return j + "]}";
}
static bool okTime(const String &s) { return s.length() == 5 && s[2] == ':' && s.substring(0, 2).toInt() < 24 && s.substring(3).toInt() < 60 && isdigit(s[0]) && isdigit(s[4]); }
static String check(const Rule &r) {   // "" = fine, else what's wrong
  if (!r.name.length()) return "Give the rule a name";
  if (!usable(WHEN[r.w].cx)) return "Turn its connection on first (Connections, below)";
  if (r.w == W_DEV_REPLY && r.c.length() > 1 && strchr("<>", r.c[0]) && !isdigit((unsigned char)r.c[1]) && r.c[1] != '-') return "The condition is like >30, <5, =1 (or words)";
  if (r.w == W_TIME && !okTime(r.a)) return "The time is like 07:45";
  if (r.w == W_EVERY && (r.a.toInt() < 1 || r.a.toInt() > 10080)) return "Every 1 to 10080 minutes";
  if (r.w == W_SPACE && (r.b.toFloat() <= 0 || r.b.toFloat() >= 100)) return "The free space is a percentage, 1 to 99";
  if ((r.w == W_DEV_SILENT || r.w == W_DEV_BACK) && !r.a.length()) return "Choose the device";
  if ((r.w == W_DEV_SILENT || r.w == W_DEV_BACK) && r.b.toInt() < 1) return "How many minutes of silence";
  if (r.w == W_DEV_LOG && !r.b.length()) return "Which words to look for in the log";
  if (r.w == W_DEV_VALUE && (!r.b.length() || r.c.length() < 2 || !strchr("<>=", r.c[0]))) return "The value is a name (temp) and a condition (>30, <5, =1)";
  if (r.w == W_HOME) {
    if (r.a.length() && !home::byName(r.a)) return "No home device with that name";
    if (r.b.length() && r.b != "on" && r.b != "off") return "The state is on or off";
    if (r.c.length() && (r.c.toInt() < 1 || r.c.toInt() > 10080)) return "For 1 to 10080 minutes (or empty: at once)";
    if (r.c.toInt() > 0 && (!r.a.length() || !r.b.length())) return "For a time: choose the device, and on or off";
  }
  if (!r.nact) return "Add at least one action";
  for (int i = 0; i < r.nact; i++) {
    const Act &a = r.act[i];
    if (!usable(DO[a.d].cx)) return "Turn its connection on first (Connections, below)";
    if ((a.d == D_DEV_CMD || a.d == D_DEV_ASK) && (!a.a.length() || !devs::mailNameOk(a.b))) return "Choose the device, and the name of the command or question (a-z 0-9 - _)";
    if (a.d == D_HOOK_OUT && !okUrl(a.a)) return "The address starts with http:// or https:// (max 200 characters, no spaces)";
    if (a.d == D_HOME_SET) {
      if (a.a != "*" && !home::byName(a.a)) return "Choose the home device (or all of them)";
      if (home::opOf(a.b) == 255) return "Choose what to do: on, off, toggle, brightness, preset";
      if (a.b == "bri" && (a.c.toInt() < 1 || a.c.toInt() > 100)) return "The brightness is 1 to 100 (%)";
      if (a.b == "preset" && (a.c.toInt() < 1 || a.c.toInt() > 250)) return "The WLED preset is a number, 1 to 250";
    }
    if ((a.d == D_NOTIFY || a.d == D_LOG) && !a.a.length()) return "Write the message";
    if (a.d == D_CLEAN && (!a.a.startsWith("/") || a.a.startsWith("/.") || a.b.toInt() < 1)) return "The folder (like /Downloads) and the days";
    if (a.d == D_OPEN && !a.a.length()) return "Choose the app";
    uint8_t m[6];
    if (a.d == D_WAKE && !lan::parseMac(a.a.c_str(), m)) return "The MAC address is like 1A:2B:3C:4D:5E:6F";
  }
  return "";
}

#include "autom_html.h"

// ---------------------------------------------------------------- the page: the home devices
static String homeJson() {
  String j = "{\"devs\":[";
  for (size_t i = 0; i < home::list.size(); i++) {
    const home::Dev &d = home::list[i];
    j += String(i ? "," : "") + "{\"n\":" + js(d.name) + ",\"t\":\"" + home::TYPE[d.type] + "\",\"ip\":\"" + home::ipStr(d.ip, d.port) + "\",\"ch\":" + d.ch +
         ",\"light\":" + (d.light ? 1 : 0) + ",\"on\":" + d.on + ",\"bri\":" + d.bri + ",\"err\":" + js(home::ERR[d.err]) +
         ",\"since\":" + String(d.since && d.on >= 0 ? (millis() - d.since) / 1000 : 0) + "}";
  }
  j += "],\"found\":[";
  for (size_t i = 0; i < home::found.size(); i++)
    j += String(i ? "," : "") + "{\"n\":" + js(home::found[i].name) + ",\"t\":\"" + home::TYPE[home::found[i].type] + "\",\"ip\":\"" + home::ipStr(home::found[i].ip, home::found[i].port) + "\"}";
  return j + "],\"finding\":" + (home::finding ? "1" : "0") + ",\"ident\":" + js(home::identMsg) + ",\"max\":" + home::MAXDEV + "}";
}
static bool homeReady() {
  if (!need(P_ADMIN)) return false;
  if (!loaded) { load(); cxLoad(); }
  if (!feat::on(feat::AUTO) || !cx[CX_HOME]) { server.send(403, "text/plain", "Turn on the connection Home first (Q Automate > Connections)"); return false; }
  home::tick();
  return true;
}
#ifdef HOME_SELFTEST
// A test build only: the board pretends to be a Shelly Gen2 (2 switches), a Shelly Gen1 dimmer,
// a Tasmota and a WLED, on its own web server: home devices at its own address call it.
static bool ftS2[2] = {false, true}, ftS1 = false, ftTa = false, ftWl = true;
static int ftS1b = 40, ftWlb = 128;
static void fakeRoutes() {
  auto J = [](const String &j) { server.send(200, "application/json", j); };
  auto B = [](bool b) { return b ? "true" : "false"; };
  server.on("/shelly", [=] { J("{\"name\":\"Fake\",\"gen\":2,\"app\":\"Plus2PM\"}"); });
  server.on("/rpc/Shelly.GetStatus", [=] { J("{\"switch:0\":{},\"switch:1\":{}}"); });
  server.on("/rpc/Switch.Set", [=] { int i = server.arg("id").toInt() & 1; ftS2[i] = server.arg("on") == "true"; J("{\"was_on\":false}"); });
  server.on("/rpc/Switch.Toggle", [=] { int i = server.arg("id").toInt() & 1; ftS2[i] = !ftS2[i]; J("{\"was_on\":false}"); });
  server.on("/rpc/Switch.GetStatus", [=] { int i = server.arg("id").toInt() & 1; J(String("{\"id\":") + i + ",\"output\":" + B(ftS2[i]) + ",\"apower\":0}"); });
  server.on("/light/0", [=] {
    String t = server.arg("turn");
    if (t == "on") ftS1 = true; else if (t == "off") ftS1 = false; else if (t == "toggle") ftS1 = !ftS1;
    if (server.hasArg("brightness")) ftS1b = server.arg("brightness").toInt();
    J(String("{\"ison\":") + B(ftS1) + ",\"brightness\":" + ftS1b + "}");
  });
  server.on("/cm", [=] {
    String c = server.arg("cmnd"); c.toLowerCase();
    if (c == "power1 on") ftTa = true; else if (c == "power1 off") ftTa = false; else if (c == "power1 toggle") ftTa = !ftTa;
    J(String("{\"POWER\":\"") + (ftTa ? "ON" : "OFF") + "\"}");
  });
  server.on("/json/state", [=] {
    String b = server.arg("plain");
    if (b.indexOf("\"on\":true") >= 0) ftWl = true; else if (b.indexOf("\"on\":false") >= 0) ftWl = false; else if (b.indexOf("\"on\":\"t\"") >= 0) ftWl = !ftWl;
    int k = b.indexOf("\"bri\":"); if (k >= 0) ftWlb = b.substring(k + 6).toInt();
    J(String("{\"on\":") + B(ftWl) + ",\"bri\":" + ftWlb + ",\"ps\":-1}");
  });
}
#endif
static void homeRoutes() {
#ifdef HOME_SELFTEST
  fakeRoutes();
#endif
  server.on("/api/auto/home", HTTP_GET, [] {
    if (!homeReady()) return;
    home::pageAt = millis() | 1;
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", homeJson());
  });
  server.on("/api/auto/home/do", HTTP_POST, [] {   // i, op = on | off | toggle | bri | preset, v
    if (!homeReady()) return;
    int i = server.arg("i").toInt();
    if (i < 0 || i >= (int)home::list.size()) { server.send(404, "text/plain", "No such device"); return; }
    String e = home::act(home::list[i].name, server.arg("op"), server.arg("v"), "");
    if (e.length()) { server.send(400, "text/plain", e); return; }
    home::pageAt = millis() | 1;
    home::pollAt = millis();                        // its answer says the new state: no need to ask at once
    server.send(200, "application/json", homeJson());
  });
  server.on("/api/auto/home/add", HTTP_POST, [] {  // a new device (i = -1) or a change: name, type, ip, ch
    if (!homeReady()) return;
    int i = server.hasArg("i") ? server.arg("i").toInt() : -1;
    bool has = i >= 0 && i < (int)home::list.size();
    home::Dev d = has ? home::list[i] : home::Dev();
    String name = clean(server.arg("name"), 24);
    int t = home::typeOf(server.arg("type"));
    uint32_t ip;
    uint16_t port;
    if (!home::nameOk(name)) { server.send(400, "text/plain", "Give it a name (up to 24 characters)"); return; }
    home::Dev *other = home::byName(name);
    if (other && (!has || other != &home::list[i])) { server.send(409, "text/plain", "Another device has this name"); return; }
    if (t < 0) { server.send(400, "text/plain", "Choose the kind: Shelly, Tasmota or WLED"); return; }
    if (!home::parseIp(server.arg("ip"), ip, port)) { server.send(400, "text/plain", "The address is one of the home network, like 192.168.1.50"); return; }
    if (!has && (int)home::list.size() >= home::MAXDEV) { server.send(409, "text/plain", "At most 16 home devices"); return; }
    String old = d.name;
    uint8_t ch = constrain(server.arg("ch").toInt(), 0L, 7L);
    if (!has || d.ip != ip || d.port != port || d.type != t || d.ch != ch) { d.on = -1; d.bri = -1; d.err = 0; d.fails = 0; d.since = 0; d.light = server.arg("light") == "1"; }
    d.name = name; d.type = t; d.ip = ip; d.port = port; d.ch = ch;
    if (has) home::list[i] = d; else home::list.push_back(d);
    for (size_t k = 0; k < home::found.size(); k++) if (home::found[k].ip == ip && home::found[k].port == port) { home::found.erase(home::found.begin() + k); break; }
    home::gen++;
    if (!home::save()) { server.send(507, "text/plain", "Can't save the devices"); return; }
    if (has && old != name) {                       // the rules follow the new name
      bool ch2 = false;
      for (auto &r : rules) {
        if (r.w == W_HOME && r.a == old) { r.a = name; ch2 = true; }
        for (int k = 0; k < r.nact; k++) if (r.act[k].d == D_HOME_SET && r.act[k].a == old) { r.act[k].a = name; ch2 = true; }
      }
      if (ch2) save();
    }
    server.send(200, "application/json", homeJson());
  });
  server.on("/api/auto/home/del", HTTP_POST, [] {
    if (!homeReady()) return;
    int i = server.arg("i").toInt();
    if (i < 0 || i >= (int)home::list.size()) { server.send(404, "text/plain", "No such device"); return; }
    for (auto &r : rules) {
      bool used = r.w == W_HOME && r.a == home::list[i].name;
      for (int k = 0; k < r.nact; k++) used |= r.act[k].d == D_HOME_SET && r.act[k].a == home::list[i].name;
      if (used) { server.send(409, "text/plain", "The rule \"" + r.name + "\" uses it: change or remove the rule first"); return; }
    }
    home::list.erase(home::list.begin() + i);
    home::gen++;
    home::save();
    server.send(200, "application/json", homeJson());
  });
  server.on("/api/auto/home/find", HTTP_POST, [] { // the devices that announce themselves on the network
    if (!homeReady()) return;
    if (!home::finding) {
      home::found.clear();
      home::finding = home::push(home::OP_FIND, -1);
      if (!home::finding) { server.send(503, "text/plain", "Busy: try again in a moment"); return; }
    }
    server.send(200, "application/json", homeJson());
  });
  server.on("/api/auto/home/ident", HTTP_POST, [] { // what answers at this address
    if (!homeReady()) return;
    uint32_t ip;
    uint16_t port;
    if (!home::parseIp(server.arg("ip"), ip, port)) { server.send(400, "text/plain", "The address is one of the home network, like 192.168.1.50"); return; }
    if (!home::push(home::OP_IDENT, -1, 0, "", ip, port)) { server.send(503, "text/plain", "Busy: try again in a moment"); return; }
    home::identMsg = "checking " + home::ipStr(ip, port) + "...";
    server.send(200, "application/json", homeJson());
  });
}

static void routes() {
  server.on("/auto", [] { trackClient(); sendGz("text/html", AUTO_PAGE_GZ, AUTO_PAGE_GZ_LEN); });
  server.on("/api/auto", HTTP_GET, [] {
    if (!need(P_ADMIN)) return;
    if (!loaded) load();
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", stateJson());
  });
  server.on("/api/auto/set", HTTP_POST, [] {       // add (i=-1) / change / remove (del=1) a rule
    if (!need(P_ADMIN)) return;
    if (!loaded) load();
    int i = server.hasArg("i") ? server.arg("i").toInt() : -1;
    bool has = i >= 0 && i < (int)rules.size();
    if (server.arg("del") == "1") {
      if (!has) { server.send(404, "text/plain", "No such rule"); return; }
      rules.erase(rules.begin() + i);
    } else if (server.hasArg("on") && !server.hasArg("w")) {   // just on / off
      if (!has) { server.send(404, "text/plain", "No such rule"); return; }
      rules[i].on = server.arg("on") == "1";
    } else {
      Rule r;
      r.name = clean(server.arg("name"), 40);
      r.on = server.arg("on") != "0";
      int w = whenOf(server.arg("w"));
      if (w < 0) { server.send(400, "text/plain", "Choose when"); return; }
      r.w = w;
      r.a = clean(server.arg("a"), 40); r.b = clean(server.arg("b"), 40); r.c = clean(server.arg("c"), 40);
      for (int k = 0; k < MAXACT; k++) {
        int d = doOf(server.arg("d" + String(k)));
        if (d < 0) continue;
        Act &a = r.act[r.nact++];
        a.d = d;
        a.a = clean(server.arg("a" + String(k)), d == D_HOOK_OUT ? 200 : d == D_NOTIFY || d == D_LOG ? 120 : 64);
        a.b = clean(server.arg("b" + String(k)), 40); a.c = clean(server.arg("c" + String(k)), d == D_HOOK_OUT || d == D_DEV_CMD ? 160 : 40);
      }
      String why = check(r);
      if (why.length()) { server.send(400, "text/plain", why); return; }
      r.everyAt = millis();
      if (r.w == W_DEV_BACK) r.armed = false;
      if (has) rules[i] = r;
      else if ((int)rules.size() >= MAXRULES) { server.send(409, "text/plain", "At most 24 rules"); return; }
      else rules.push_back(r);
    }
    if (!save()) { server.send(507, "text/plain", "Can't save the rules"); return; }
    server.send(200, "application/json", stateJson());
  });
  server.on("/api/auto/cx", HTTP_POST, [] {        // the connections: k = dev | out | in, v = 0 | 1; newkey=1
    if (!need(P_ADMIN)) return;
    if (!loaded) { load(); cxLoad(); }
    String k = server.arg("k");
    prefs.begin("auto", false);
    if (k == "dev" || k == "out" || k == "in" || k == "home") {
      bool v = server.arg("v") == "1";
      prefs.putBool(k.c_str(), v);
      cx[k == "dev" ? CX_DEV : k == "out" ? CX_OUT : k == "in" ? CX_IN : CX_HOME] = v;
    }
    if (server.arg("newkey") == "1" || (k == "in" && cx[CX_IN] && !hookKey.length())) {
      char b[25];
      for (int i = 0; i < 24; i++) b[i] = "abcdefghijkmnpqrstuvwxyz23456789"[esp_random() % 32];
      b[24] = 0;
      hookKey = b;
      prefs.putString("key", hookKey);
    }
    prefs.end();
    devs::mailOn = cx[CX_DEV];
    if (!cx[CX_DEV]) { devs::mail.clear(); devs::mail.shrink_to_fit(); }
    if (!cx[CX_OUT]) { calls.clear(); calls.shrink_to_fit(); }
    if (!cx[CX_HOME] && home::loaded) home::clear();
    server.send(200, "application/json", stateJson());
  });
  homeRoutes();
  server.on("/api/auto/run", HTTP_POST, [] {       // try a rule now
    if (!need(P_ADMIN)) return;
    int i = server.arg("i").toInt();
    if (i < 0 || i >= (int)rules.size()) { server.send(404, "text/plain", "No such rule"); return; }
    fire(rules[i], "test", "");
    server.send(200, "text/plain", rules[i].last == "done" ? "Done: " + rules[i].name : rules[i].last);
  });
  server.on("/api/auto/history", HTTP_GET, [] {
    if (!need(P_ADMIN)) return;
    fs::FS *f = afs();
    File x = f ? f->open(String(DIR_) + "/history.txt", "r") : File();
    if (x && x.size() > 6000) x.seek(x.size() - 6000);
    String t = x ? x.readString() : String("");
    if (x) x.close();
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain; charset=utf-8", t);
  });
  server.on("/api/auto/alerts", HTTP_GET, [] {     // the NAS page shows the new notifications
    if (!need(P_READ)) return;
    uint32_t since = server.arg("since").toInt();
    String j = "{\"seq\":" + String(noteSeq) + ",\"items\":[";
    bool first = true;
    for (auto &n : notes) if (n.seq > since) { j += String(first ? "" : ",") + "{\"s\":" + n.seq + ",\"t\":" + n.t + ",\"text\":" + js(n.text) + "}"; first = false; }
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", j + "]}");
  });
}

// ---------------------------------------------------------------- calls in
// GET or POST /hook/<key>/<name>[?text=...] (or the text as the body): news for the rules
// "A call from outside". Registered by osRoutes, so it answers whatever app runs.
// Off (or Q Automate off): 404, as if it didn't exist. One call a second at most.
class HookIn : public RequestHandler {
 public:
  bool canHandle(WebServer &, HTTPMethod m, const String &uri) override { return (m == HTTP_GET || m == HTTP_POST) && uri.startsWith("/hook/"); }
  bool handle(WebServer &s, HTTPMethod, const String &uri) override {
    static uint32_t lastAt = 0;
    if (!feat::on(feat::AUTO) || !loaded || !cx[CX_IN] || hookKey.length() != 24) { s.send(404, "text/plain", "Not found"); return true; }
    String rest = uri.substring(6);
    int sl = rest.indexOf('/');
    String key = sl < 0 ? rest : rest.substring(0, sl), name = sl < 0 ? "" : rest.substring(sl + 1);
    if (key.length() != 24 || !nlp::sameBytes((const uint8_t *)key.c_str(), (const uint8_t *)hookKey.c_str(), 24)) { s.send(404, "text/plain", "Not found"); return true; }
    if (lastAt && millis() - lastAt < 1000) { s.send(429, "text/plain", "One call a second"); return true; }
    lastAt = millis() | 1;
    if (name.length() > 32 || !devs::mailNameOk(name.length() ? name : String("x"))) { s.send(400, "text/plain", "The name is up to 24 of a-z 0-9 - _"); return true; }
    String text = s.hasArg("text") ? s.arg("text") : s.arg("plain");
    text = clean(text, 200);
    event(W_HOOK_IN, name, text);
    s.send(200, "text/plain", "ok");
    return true;
  }
};
static void hookRoute() { server.addHandler(new HookIn()); }

}  // namespace autom
#endif
