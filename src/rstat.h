// "Remote Stats", part of the NAS (it runs together with it, like QuasiPets):
// the board's screen shows the CPU, RAM, GPU, battery and disks of another device
// instead of QuasiPC's own, while that device sends them.
//
// Where they come from (a text of name=value pairs, "cpu=12 ram=40 gpu=5 bat=80
// disk.C=61 disk.SSD=30 every=5", values in percent):
//   * a paired board (ESP Server): ESP-NOW frame STATS (QuasiLink q.stats()) or
//     HTTP POST /dev/stats?t=... (NasLogger nas.stats(); the computers' script,
//     quasi_stats.py, served by this page): kept in devs::Dev, RAM only;
//   * a phone, tablet or browser with this page open ("Send this device's
//     stats"): what the browser tells (the battery), here in `webs`.
// The master (or anyone who can edit) picks one source; the screen goes back to
// QuasiPC's own figures by itself when it stops sending (2.5 times its "every",
// 5 s if it doesn't say, so 16 s) and comes back when it sends again.
// On the screen the remote pages are drawn upside down (the bar on top, the text
// at the bottom), so they can't be taken for QuasiPC's (drawDash, proc_nas.h).
// NVS "rstat"/"src": the source picked ("" = QuasiPC itself).
// Included by proc_nas.h after feats.h and nas_devices.h.
#pragma once

namespace rst {

struct Web { String name, text; uint32_t at; };
static std::vector<Web> webs;      // browsers sending from the page (at most 6)
static String pick;                // the source on the screen ("" = QuasiPC)
static bool loaded = false;
static int idx = 0;                // the figure on the screen (dashboard page 9)

struct Met { char lab[4]; int8_t pct; };
static const int MET_MAX = 8;      // CPU RAM GPU BAT + 4 disks
static Met cur[MET_MAX];
static int curN = 0;
static uint32_t curAt = 0;
static const uint32_t WEB_KEEP = 600000;   // a browser silent for 10 minutes leaves the list

static void load() {
  if (loaded) return;
  prefs.begin("rstat", true);
  pick = prefs.isKey("src") ? prefs.getString("src", "") : String("");
  prefs.end();
  loaded = true;
}

// The figures of a text, in a fixed order: CPU, RAM, GPU, BAT, then the disks as sent.
static int parse(const String &t, Met *m, int max, int *every = nullptr) {
  static const char *KEYS[] = {"cpu", "ram", "gpu", "bat"}, *LABS[] = {"CPU", "RAM", "GPU", "BAT"};
  int fixed[4] = {-1, -1, -1, -1}, n = 0;
  Met disks[4];
  int nd = 0;
  if (every) *every = 0;
  int i = 0, L = t.length();
  while (i < L) {
    while (i < L && (t[i] == ' ' || t[i] == ',' || t[i] == ';')) i++;
    int s = i;
    while (i < L && t[i] != ' ' && t[i] != ',' && t[i] != ';') i++;
    String tok = t.substring(s, i);
    int eq = tok.indexOf('=');
    if (eq <= 0) continue;
    String k = tok.substring(0, eq);
    k.toLowerCase();
    int v = (int)lroundf(tok.substring(eq + 1).toFloat());
    if (k == "every") { if (every) *every = v; continue; }
    int pct = constrain(v, 0, 100);
    bool known = false;
    for (int j = 0; j < 4; j++) if (k == KEYS[j]) { fixed[j] = pct; known = true; }
    if (known || !k.startsWith("disk.") || nd >= 4) continue;
    String lab;
    for (unsigned j = 5; j < k.length() && lab.length() < 3; j++) if (isalnum((unsigned char)k[j])) lab += (char)toupper((unsigned char)k[j]);
    if (!lab.length()) continue;
    strlcpy(disks[nd].lab, lab.c_str(), sizeof disks[nd].lab);
    disks[nd++].pct = pct;
  }
  for (int j = 0; j < 4 && n < max; j++) if (fixed[j] >= 0) { strlcpy(m[n].lab, LABS[j], sizeof m[n].lab); m[n++].pct = fixed[j]; }
  for (int j = 0; j < nd && n < max; j++) m[n++] = disks[j];
  return n;
}

// How long the figures of a text stay good: 2.5 times its "every", 16 s if it doesn't say.
static uint32_t ttl(const String &t) {
  Met m[MET_MAX];
  int every;
  parse(t, m, MET_MAX, &every);
  if (every <= 0) every = 5;
  return (uint32_t)(constrain(every, 1, 120) * 5 / 2 + 4) * 1000;
}

static bool findSrc(const String &n, String &text, uint32_t &at, bool *board = nullptr) {
  for (auto &d : devs::list) if (d.name == n && d.statsAt) { text = d.stats; at = d.statsAt; if (board) *board = true; return true; }
  for (auto &w : webs) if (w.name == n) { text = w.text; at = w.at; if (board) *board = false; return true; }
  return false;
}

// True while the picked source sends: the screen shows its figures (cur[0..curN)).
static bool active() {
  if (!feat::on(feat::RSTAT)) return false;
  load();
  if (!pick.length()) return false;
  String t;
  uint32_t at;
  if (!findSrc(pick, t, at) || millis() - at >= ttl(t)) return false;
  if (at != curAt) { curN = parse(t, cur, MET_MAX); curAt = at; }
  return curN > 0;
}
static void first() { idx = 0; }
static bool next() { if (idx + 1 < curN) { idx++; return true; } return false; }
static bool metric(String &lab, int &pct) {
  if (!curN) return false;
  if (idx >= curN) idx = curN - 1;
  lab = cur[idx].lab;
  pct = cur[idx].pct;
  return true;
}

static String metJson(const String &t) {
  Met m[MET_MAX];
  int n = parse(t, m, MET_MAX), j = 0;
  String s = "[";
  for (int i = 0; i < n; i++) s += String(j++ ? "," : "") + "[\"" + m[i].lab + "\"," + String(m[i].pct) + "]";
  return s + "]";
}
static String cleanText(const String &in) {
  String t = in.substring(0, nlp::STATS_MAX);
  for (auto &c : t) if ((uint8_t)c < 0x20 || (uint8_t)c > 0x7e) c = ' ';
  t.trim();
  return t;
}

#include "rstat_html.h"

static void routes() {
  server.on("/rstat", [] { trackClient(); sendGz("text/html", RSTAT_PAGE_GZ, RSTAT_PAGE_GZ_LEN); });
  server.on("/rstat/quasi_stats.py", [] {   // the computers' sender, to download
    server.sendHeader("Content-Disposition", "attachment; filename=\"quasi_stats.py\"");
    sendGz("text/x-python", RSTAT_AGENT_GZ, RSTAT_AGENT_GZ_LEN);
  });
  server.on("/api/rstat", [] {
    if (!need(P_READ)) return;
    load();
    uint32_t now = millis();
    for (size_t i = 0; i < webs.size();) { if (now - webs[i].at >= WEB_KEEP) webs.erase(webs.begin() + i); else i++; }
    uint64_t tot, used;
    uint32_t heap = ESP.getHeapSize();
    String j = "{\"pick\":\"" + jsonEsc(pick) + "\",\"on\":" + (active() ? "true" : "false") + ",\"scr\":" + (hasScreen ? "true" : "false") +
               ",\"srv\":" + (devs::on ? "true" : "false") +
               ",\"me\":[[\"CPU\"," + String(cpuPct) + "],[\"RAM\"," + String((uint32_t)((heap - ESP.getFreeHeap()) * 100ULL / heap)) + "]";
    for (int s = 1; s >= 0; s--) {
      if (s == 1 && sdOk) continue;   // as on the screen: the internal memory only without a card
      if (s == 0 && !sdOk) continue;
      storeUsage(s, tot, used);
      if (tot) j += String(",[\"") + (s ? "INT" : "SD") + "\"," + String((uint32_t)(used * 100 / tot)) + "]";
    }
    j += "],\"src\":[";
    int n = 0;
    for (auto &d : devs::list) {
      if (!d.statsAt) continue;
      j += String(n++ ? "," : "") + "{\"n\":\"" + jsonEsc(d.name) + "\",\"k\":\"" + (d.en ? "espnow" : "http") + "\",\"ago\":" + String((now - d.statsAt) / 1000) +
           ",\"live\":" + (now - d.statsAt < ttl(d.stats) ? "true" : "false") + ",\"m\":" + metJson(d.stats) + "}";
    }
    for (auto &w : webs)
      j += String(n++ ? "," : "") + "{\"n\":\"" + jsonEsc(w.name) + "\",\"k\":\"web\",\"ago\":" + String((now - w.at) / 1000) +
           ",\"live\":" + (now - w.at < ttl(w.text) ? "true" : "false") + ",\"m\":" + metJson(w.text) + "}";
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", j + "]}");
  });
  server.on("/api/rstat/pick", HTTP_POST, [] {
    if (!need(P_WRITE)) return;
    String n = server.arg("n").substring(0, 24);
    if (n.length() && !devs::byName(n)) {
      bool web = false;
      for (auto &w : webs) if (w.name == n) web = true;
      if (!web) { server.send(404, "text/plain", "That device sends no statistics"); return; }
    }
    load();
    pick = n;
    prefs.begin("rstat", false); prefs.putString("src", pick); prefs.end();
    idx = 0; curAt = 0;
    server.send(200, "text/plain", n.length() ? "The screen shows " + n + " while it sends" : String("The screen shows QuasiPC"));
  });
  server.on("/api/rstat/push", HTTP_POST, [] {   // a browser sends its own figures
    if (!need(P_WRITE)) return;
    String n = server.arg("n").substring(0, 24), t = cleanText(server.arg("t"));
    if (!devs::nameOk(n)) { server.send(400, "text/plain", "Name: letters, digits, . _ - (at most 24)"); return; }
    if (devs::byName(n)) { server.send(409, "text/plain", "A paired board has that name: choose another"); return; }
    Web *w = nullptr;
    for (auto &x : webs) if (x.name == n) w = &x;
    if (!w) {
      uint32_t now = millis();
      for (size_t i = 0; i < webs.size();) { if (now - webs[i].at >= WEB_KEEP) webs.erase(webs.begin() + i); else i++; }
      if (webs.size() >= 6) { server.send(507, "text/plain", "Already 6 devices sending from the page"); return; }
      webs.push_back({n, "", 0});
      w = &webs.back();
    }
    w->text = t;
    w->at = millis() | 1;
    server.send(200, "text/plain", "ok");
  });
  server.on("/api/rstat/forget", HTTP_POST, [] {   // a browser stopped sending
    if (!need(P_WRITE)) return;
    String n = server.arg("n");
    for (size_t i = 0; i < webs.size(); i++) if (webs[i].name == n) { webs.erase(webs.begin() + i); break; }
    server.send(200, "text/plain", "ok");
  });
}

// The app was turned off: nothing left in memory but the choice (NVS).
static void stop() { webs.clear(); webs.shrink_to_fit(); curN = 0; curAt = 0; }

}  // namespace rst
