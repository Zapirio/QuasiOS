// "Notifications", part of the NAS: the notifications of your phones, computers and boards on
// the board's screen (a card for some seconds: who, which app, the title, the text) and on the
// page /notify (the last ones, for the master only: they are private).
// Off until the master turns it on (feats.h). Made to cost little: the last 12 in RAM only
// (cut to 24 + 60 + 140 characters: ~3 KB at most, nothing on the card), nothing when off.
//
// Who sends them:
//   - a phone or any app that can call an address ("sources", made on the page: each one has
//     its own secret link, removed = cut off):
//       GET or POST http://<board>/n/<key>?app=WhatsApp&title=Anna&text=See you at 8
//     (or POST with the body: the first line the title, the rest the text). On Android with
//     MacroDroid or Tasker: "a notification arrives" -> "HTTP request" to that address. On an
//     iPhone only what Shortcuts' automations see (messages, e-mail...);
//   - a paired board or computer (ESP Server, nas_devices.h, with the Send permission):
//       POST /dev/notify?app=..&title=..&text=..   with its key ("Authorization: Bearer ...").
// The same notification again within 30 s is dropped (Android posts some twice); at most 5 a
// second come in.
// On the screen (proc_nas.h, while the NAS shows its pages, not over a video): shows all, or
// only who and the app (privacy), or nothing; not in the quiet hours.
// NVS "ntf": src (one a line: name\tkey), scr (0 off, 1 card), sec, priv (0 all, 1 no text,
// 2 only "new"), qon, q0, q1 (the quiet hours, minutes of the day).
// Included by proc_nas.h after nas_devices.h and feats.h.
#pragma once

namespace ntf {

static const int KEEP = 12, MAXSRC = 6;
static const uint8_t SECS[] = {5, 10, 20, 60};
struct Note { uint32_t seq, t, ms; String from, app, title, text; };
static std::vector<Note> notes;               // the oldest first
static uint32_t seq = 0, popSeq = 0, readSeq = 0;
struct Src { String name, key; };
static std::vector<Src> srcs;
static uint8_t scr = 1, sec = 1, priv = 0, qon = 0;
static uint16_t q0 = 23 * 60, q1 = 7 * 60;
static bool loaded = false;

static void load() {
  if (loaded) return;
  prefs.begin("ntf", true);
  String s = prefs.getString("src", "");
  scr = prefs.getUChar("scr", 1); sec = prefs.getUChar("sec", 1); priv = prefs.getUChar("priv", 0);
  qon = prefs.getUChar("qon", 0); q0 = prefs.getUShort("q0", 23 * 60); q1 = prefs.getUShort("q1", 7 * 60);
  prefs.end();
  if (scr > 1) scr = 1;
  if (sec > 3) sec = 1;
  if (priv > 2) priv = 0;
  if (q0 >= 1440) q0 = 0;
  if (q1 >= 1440) q1 = 0;
  srcs.clear();
  for (int a = 0; a < (int)s.length();) {
    int b = s.indexOf('\n', a);
    if (b < 0) b = s.length();
    int t = s.indexOf('\t', a);
    if (t > a && t < b && b - t - 1 == 24 && (int)srcs.size() < MAXSRC) srcs.push_back({s.substring(a, t), s.substring(t + 1, b)});
    a = b + 1;
  }
  loaded = true;
}
static void saveSrcs() {
  String s;
  for (auto &x : srcs) s += x.name + "\t" + x.key + "\n";
  prefs.begin("ntf", false); prefs.putString("src", s); prefs.end();
}
static void saveSet() {
  prefs.begin("ntf", false);
  prefs.putUChar("scr", scr); prefs.putUChar("sec", sec); prefs.putUChar("priv", priv);
  prefs.putUChar("qon", qon); prefs.putUShort("q0", q0); prefs.putUShort("q1", q1);
  prefs.end();
}

static bool quiet() {
  if (!qon || !clockValid()) return false;
  struct tm t;
  if (!getLocalTime(&t, 0)) return false;
  int m = t.tm_hour * 60 + t.tm_min;
  return q0 == q1 || (q0 < q1 ? m >= q0 && m < q1 : m >= q0 || m < q1);
}
static String cut(String s, int n) {
  for (auto &c : s) if ((uint8_t)c < 0x20) c = ' ';
  s.trim();
  if ((int)s.length() <= n) return s;
  int k = n;
  while (k > 0 && ((uint8_t)s[k] & 0xC0) == 0x80) k--;   // not in the middle of a UTF-8 letter
  return s.substring(0, k) + "...";
}

// A notification comes in. False: off, empty, or too many.
static bool push(const String &from, const String &app, const String &title, const String &text) {
  if (!feat::on(feat::NTF)) return false;
  load();
  static uint32_t secAt = 0;
  static uint8_t inSec = 0;
  if (millis() - secAt >= 1000) { secAt = millis(); inSec = 0; }
  if (++inSec > 5) return false;
  Note n{0, clockValid() ? (uint32_t)time(nullptr) : 0, millis(), cut(from, 24), cut(app, 24), cut(title, 60), cut(text, 140)};
  if (!n.title.length() && !n.text.length()) return false;
  for (auto &o : notes)                        // the same again (Android posts some twice): dropped
    if (millis() - o.ms < 30000 && o.from == n.from && o.app == n.app && o.title == n.title && o.text == n.text) return true;
  n.seq = ++seq;
  notes.push_back(n);
  if ((int)notes.size() > KEEP) notes.erase(notes.begin());
  if (scr && !quiet()) popSeq = n.seq;
  return true;
}
// The one to show on the screen now (once), or nullptr.
static const Note *takePop() {
  if (!popSeq) return nullptr;
  uint32_t s = popSeq;
  popSeq = 0;
  for (auto &n : notes) if (n.seq == s) return &n;
  return nullptr;
}
static uint32_t popMs() { return SECS[sec] * 1000UL; }

// ---------------------------------------------------------------- the card on the screen
static uint16_t tint(const String &s) {        // a colour for each sender
  static const uint16_t P[] = {0x2E9F, 0x3FE6, 0xFD20, 0xF8B2, 0xA51F, 0x07FF};
  uint32_t h = 0;
  for (char c : s) h = h * 31 + (uint8_t)c;
  return P[h % 6];
}
// Prints s from (x, y) in lines of `cols` letters (breaking at spaces), at most `rows`; the
// last one ends in "..." if more was left. Returns the y under it.
static int wrap(const String &s, int x, int y, int size, int cols, int rows, uint16_t c) {
  gfx->setTextSize(size);
  gfx->setTextColor(c);
  int a = 0, n = s.length();
  for (int r = 0; r < rows && a < n; r++) {
    while (a < n && s[a] == ' ') a++;
    int b = min(n, a + cols);
    if (b < n) { int sp = s.lastIndexOf(' ', b); if (sp > a) b = sp; }
    String l = s.substring(a, b);
    if (r == rows - 1 && b < n) l = l.substring(0, max(0, cols - 3)) + "...";
    gfx->setCursor(x, y);
    gfx->print(l);
    y += 9 * size;
    a = b;
  }
  return y;
}
static void draw(const Note &n) {
  int k = K(), cols = (W - 4) / (6 * k);
  uint16_t c = tint(n.from + n.app);
  gfx->fillScreen(RGB565_BLACK);
  int bh = 10 * k;
  gfx->fillRect(0, 0, W, bh, c);
  String head = lcdStr(n.app.length() ? n.from + " - " + n.app : n.from);
  head.toUpperCase();
  String tm;
  struct tm t;
  if (n.t && getLocalTime(&t, 0)) { time_t x = n.t; localtime_r(&x, &t); char b[8]; snprintf(b, sizeof b, "%02d:%02d", t.tm_hour, t.tm_min); tm = b; }
  int room = cols - (tm.length() ? tm.length() + 1 : 0);
  gfx->setTextSize(k);
  gfx->setTextColor(RGB565_BLACK);
  gfx->setCursor(2, k);
  gfx->print(head.length() > (unsigned)room ? head.substring(0, room - 1) + "~" : head);
  if (tm.length()) { gfx->setCursor(W - 2 - tm.length() * 6 * k, k); gfx->print(tm); }
  int y = bh + 3 * k, rows = (H - y) / (9 * k);
  if (priv == 2) { wrap("NEW NOTIFICATION", 2, y + 2 * k, 2 * k, (W - 4) / (12 * k), 2, C_FG); return; }
  String ti = lcdStr(n.title), tx = lcdStr(n.text);
  if (ti.length()) {
    bool big = (int)ti.length() <= (W - 4) / (12 * k) && rows >= 4 && (priv == 1 || !tx.length() || rows >= 5);   // short: twice as big
    y = big ? wrap(ti, 2, y, 2 * k, (W - 4) / (12 * k), 1, C_HI) : wrap(ti, 2, y, k, cols, priv == 1 ? rows : min(2, rows), C_HI);
    y += k;
  }
  if (priv == 0 && tx.length()) wrap(tx, 2, y, k, cols, (H - y) / (9 * k), C_FG);
}

// ---------------------------------------------------------------- calls in
static String argOr(WebServer &s, const char *a) { return s.hasArg(a) ? s.arg(a) : String(""); }
static void fromRequest(WebServer &s, String &app, String &title, String &text) {
  app = argOr(s, "app"); title = argOr(s, "title"); text = argOr(s, "text");
  if (!title.length() && !text.length() && s.hasArg("plain")) {   // the body: the title, then the text
    String b = s.arg("plain").substring(0, 600);
    int nl = b.indexOf('\n');
    title = nl < 0 ? b : b.substring(0, nl);
    text = nl < 0 ? String("") : b.substring(nl + 1);
  }
}
// /n/<key>: from a source made on the page. Wrong or removed key: 404, as if it didn't exist.
class In : public RequestHandler {
 public:
  bool canHandle(WebServer &, HTTPMethod m, const String &uri) override { return (m == HTTP_GET || m == HTTP_POST) && uri.startsWith("/n/"); }
  bool handle(WebServer &s, HTTPMethod, const String &uri) override {
    load();
    String k = uri.substring(3);
    const Src *src = nullptr;
    if (k.length() == 24)
      for (auto &x : srcs) if (nlp::sameBytes((const uint8_t *)k.c_str(), (const uint8_t *)x.key.c_str(), 24)) src = &x;
    if (!src) { s.send(404, "text/plain", "Not found"); return true; }
    String app, title, text;
    fromRequest(s, app, title, text);
    s.send(push(src->name, app, title, text) ? 200 : 429, "text/plain", "ok");
    return true;
  }
};

// ---------------------------------------------------------------- the page and its API
#include "notify_html.h"

static String hm(uint16_t m) { char b[6]; snprintf(b, sizeof b, "%02d:%02d", m / 60, m % 60); return b; }
static void routes() {
  server.addHandler(new In());
  server.on("/notify", [] { trackClient(); sendGz("text/html", NTF_PAGE_GZ, NTF_PAGE_GZ_LEN); });
  server.on("/api/ntf", HTTP_GET, [] {        // the master only: the notifications are private
    if (!need(P_ADMIN)) return;
    load();
    String j = "{\"lcd\":" + String(hasScreen ? "true" : "false") + ",\"scr\":" + String(scr) + ",\"sec\":" + String(sec) + ",\"priv\":" + String(priv) +
               ",\"qon\":" + String(qon) + ",\"q0\":\"" + hm(q0) + "\",\"q1\":\"" + hm(q1) + "\",\"read\":" + String(readSeq) +
               ",\"ip\":\"" + (netState == NET_STA && WiFi.isConnected() ? WiFi.localIP().toString() : WiFi.softAPIP().toString()) + "\",\"max\":" + String(MAXSRC) + ",\"src\":[";
    for (size_t i = 0; i < srcs.size(); i++) j += String(i ? "," : "") + "{\"n\":\"" + jsonEsc(srcs[i].name) + "\",\"k\":\"" + srcs[i].key + "\"}";
    j += "],\"notes\":[";
    for (int i = notes.size() - 1; i >= 0; i--) {
      const Note &n = notes[i];
      j += String(i == (int)notes.size() - 1 ? "" : ",") + "{\"s\":" + String(n.seq) + ",\"t\":" + String(n.t) + ",\"ago\":" + String((millis() - n.ms) / 1000) +
           ",\"f\":\"" + jsonEsc(n.from) + "\",\"a\":\"" + jsonEsc(n.app) + "\",\"ti\":\"" + jsonEsc(n.title) + "\",\"tx\":\"" + jsonEsc(n.text) + "\"}";
    }
    if (notes.size()) readSeq = notes.back().seq;
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", j + "]}");
  });
  server.on("/api/ntf/set", HTTP_POST, [] {   // scr, sec, priv, qon, q0, q1 (minutes)
    if (!need(P_ADMIN)) return;
    load();
    if (server.hasArg("scr")) scr = server.arg("scr") == "1";
    if (server.hasArg("sec")) sec = constrain(server.arg("sec").toInt(), 0, 3);
    if (server.hasArg("priv")) priv = constrain(server.arg("priv").toInt(), 0, 2);
    if (server.hasArg("qon")) qon = server.arg("qon") == "1";
    if (server.hasArg("q0")) q0 = constrain(server.arg("q0").toInt(), 0, 1439);
    if (server.hasArg("q1")) q1 = constrain(server.arg("q1").toInt(), 0, 1439);
    saveSet();
    server.send(200, "text/plain", "Saved");
  });
  server.on("/api/ntf/src", HTTP_POST, [] {   // n (a new source: its name) | del=<index> | renew=<index>
    if (!need(P_ADMIN)) return;
    load();
    auto newKey = [] { String b; for (int i = 0; i < 24; i++) b += "abcdefghijkmnpqrstuvwxyz23456789"[esp_random() % 32]; return b; };
    if (server.hasArg("del") || server.hasArg("renew")) {
      int i = server.arg(server.hasArg("del") ? "del" : "renew").toInt();
      if (i < 0 || i >= (int)srcs.size()) { server.send(404, "text/plain", "No such source"); return; }
      if (server.hasArg("del")) srcs.erase(srcs.begin() + i);
      else srcs[i].key = newKey();
    } else {
      String n = server.arg("n");
      n.replace("\t", " "); n.replace("\n", " "); n.trim();
      n = n.substring(0, 24);
      if (!n.length()) { server.send(400, "text/plain", "Give it a name (e.g. My phone)"); return; }
      if ((int)srcs.size() >= MAXSRC) { server.send(409, "text/plain", "At most " + String(MAXSRC) + ": remove one first"); return; }
      srcs.push_back({n, newKey()});
    }
    saveSrcs();
    server.send(200, "text/plain", "Saved");
  });
  server.on("/api/ntf/clear", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    notes.clear();
    notes.shrink_to_fit();
    popSeq = 0;
    server.send(200, "text/plain", "Cleared");
  });
}

// Turned off: nothing left in memory but the settings (NVS).
static void stop() {
  notes.clear(); notes.shrink_to_fit();
  srcs.clear(); srcs.shrink_to_fit();
  popSeq = 0;
  loaded = false;
}

}  // namespace ntf
