// "Traffic", part of the NAS (like BTC etc. and Weather): how long a trip takes now with the
// traffic (e.g. Home > Work), on the board's screen and on its page. Off until the master turns
// it on (feats.h). Made to cost as little as possible:
//  - at most 2 routes; in RAM only their name, coordinates and last numbers (~60 bytes each):
//    the names of the places (for the page) stay in NVS;
//  - it works only in the hours and days chosen (e.g. Monday-Friday 7:00-9:00): outside them no
//    call, no page on the screen, nothing done;
//  - the answer asked is the summary only (~1 KB: time, time without traffic, length), through
//    netgate.h like Weather: one HTTPS call at a time in all of QuasiOS, only with memory to
//    spare, in a task (the NAS keeps answering).
// Where it comes from: TomTom's Routing API, with the user's own free key (developer.tomtom.com:
// 2,500 calls a day free; 2 routes every 5 minutes for 2 hours = 48). The places are searched on
// the page by the phone (OpenStreetMap's Nominatim, no key), or pasted as coordinates.
// On the board's own hotspot (no internet) the master's phone with the page open and mobile data
// asks instead and gives the answer (/api/trf/need, /api/trf/feed): only the master, since the
// address of the call holds the key.
// On the screen (proc_nas.h, dashboard page 12): the route, the minutes big (green: as usual,
// orange: some traffic, red: a lot), the minutes lost, the arrival time and the length.
// NVS "trf": k (key), r (routes: one a line, name\tlat\tlon\tlat\tlon\tfrom\tto), days (bit 0 =
// Sunday), t0, t1 (minutes of the day: the window; equal = all day), ev (5/10/15 min), scr, keep.
// Included by proc_nas.h after weather.h.
#pragma once
#include "netgate.h"

namespace trf {

static const int MAXR = 2;
static const uint8_t EVERY[] = {5, 10, 15};    // minutes between two readings of a route

struct Route {
  String name;                                 // "Home > Work"
  float a1 = 0, o1 = 0, a2 = 0, o2 = 0;        // from (lat, lon), to
  uint16_t min = 0, norm = 0, km10 = 0;        // minutes now, minutes without traffic, length in tenths of km
  uint32_t at = 0, tried = 0;                  // millis of the data; of the last call
  String err;
};
static Route R[MAXR];
static uint8_t nR = 0, days = 0x3E, ev = 0, scr = 1, keep = 1;   // Monday-Friday
static uint16_t t0 = 7 * 60, t1 = 9 * 60;
static String key;
static bool loaded = false;
static int idx = 0;                            // the route on the screen
static uint32_t drawnStamp = 1, lastCall = 0, fedAt = 0;
static netgate::Job *job = nullptr;
static int jobIdx = -1;

static bool online() { return netState == NET_STA && WiFi.isConnected(); }
static uint32_t everyMs() { return EVERY[ev] * 60000UL; }

// ---------------------------------------------------------------- settings
static String field(const String &l, int k) {
  int a = 0;
  for (int i = 0; i < k; i++) { a = l.indexOf('\t', a); if (a < 0) return ""; a++; }
  int b = l.indexOf('\t', a);
  return b < 0 ? l.substring(a) : l.substring(a, b);
}
static String routesText() { prefs.begin("trf", true); String s = prefs.getString("r", ""); prefs.end(); return s; }
static void load() {
  if (loaded) return;
  prefs.begin("trf", true);
  key = prefs.getString("k", "");
  String s = prefs.getString("r", "");
  days = prefs.getUChar("days", 0x3E); t0 = prefs.getUShort("t0", 7 * 60); t1 = prefs.getUShort("t1", 9 * 60);
  ev = prefs.getUChar("ev", 0); scr = prefs.getUChar("scr", 1); keep = prefs.getUChar("keep", 1);
  prefs.end();
  if (ev > 2) ev = 0;
  if (scr > 2) scr = 1;
  if (t0 >= 1440) t0 = 0;
  if (t1 >= 1440) t1 = 0;
  nR = 0;
  for (int a = 0; a < (int)s.length() && nR < MAXR;) {
    int b = s.indexOf('\n', a);
    if (b < 0) b = s.length();
    String l = s.substring(a, b);
    a = b + 1;
    Route &r = R[nR];
    r = Route();
    r.name = field(l, 0);
    r.a1 = field(l, 1).toFloat(); r.o1 = field(l, 2).toFloat(); r.a2 = field(l, 3).toFloat(); r.o2 = field(l, 4).toFloat();
    if (r.name.length()) nR++;
  }
  loaded = true;
}
static void saveSet() {
  prefs.begin("trf", false);
  prefs.putString("k", key);
  prefs.putUChar("days", days); prefs.putUShort("t0", t0); prefs.putUShort("t1", t1);
  prefs.putUChar("ev", ev); prefs.putUChar("scr", scr); prefs.putUChar("keep", keep);
  prefs.end();
}

// ---------------------------------------------------------------- when: the chosen days and hours
static uint32_t winAt = 0;                     // the answer is kept for a second (the loop asks often)
static bool winWas = false;
static bool inWindow() {
  if (winAt && millis() - winAt < 1000) return winWas;
  winAt = millis() | 1;
  winWas = false;
  if (!clockValid()) return false;             // no clock (yet): no window
  struct tm t;
  if (!getLocalTime(&t, 0) || !(days & (1 << t.tm_wday))) return false;
  int m = t.tm_hour * 60 + t.tm_min;
  winWas = t0 == t1 || (t0 < t1 ? m >= t0 && m < t1 : m >= t0 || m < t1);   // equal: all day; (over midnight)
  return winWas;
}

// ---------------------------------------------------------------- the call and its answer
static String url(const Route &r) {
  return "https://api.tomtom.com/routing/1/calculateRoute/" + String(r.a1, 5) + "," + String(r.o1, 5) + ":" + String(r.a2, 5) + "," + String(r.o2, 5) +
         "/json?key=" + key + "&traffic=true&routeRepresentation=summaryOnly&computeTravelTimeFor=all";
}
static bool num(const String &j, const char *k, float &v, int from) {
  String s = String("\"") + k + "\":";
  int i = j.indexOf(s, from);
  if (i < 0) return false;
  const char *p = j.c_str() + i + s.length();
  char *e;
  double d = strtod(p, &e);
  if (e == p) return false;
  v = (float)d;
  return true;
}
static void read(Route &r, int code, const String &b) {
  if (code == 200) {
    int s = b.indexOf("\"summary\":{");        // the first route's summary
    float tt, nt, dl, len = 0;
    if (s >= 0 && num(b, "travelTimeInSeconds", tt, s)) {
      num(b, "lengthInMeters", len, s);
      if (!num(b, "noTrafficTravelTimeInSeconds", nt, s)) nt = num(b, "trafficDelayInSeconds", dl, s) ? max(0.0f, tt - dl) : tt;
      r.min = (uint16_t)lroundf(tt / 60); r.norm = (uint16_t)lroundf(nt / 60); r.km10 = (uint16_t)min(65535.0f, len / 100);
      r.at = millis() | 1; r.err = "";
      return;
    }
    r.err = "no route in TomTom's answer";
    return;
  }
  r.err = code == 403 || code == 401 ? String("the key is not right") : code == 400 ? String("no road between the two places")
        : code == 429 ? String("too many calls today: fewer routes or hours") : netgate::errText(code, "TomTom");
}

// ---------------------------------------------------------------- the loop (from the NAS)
static void tick() {
  if (!feat::on(feat::TRF)) return;
  load();
  if (netgate::done(job)) {
    if (jobIdx >= 0 && jobIdx < nR) read(R[jobIdx], job->code, job->body);
    delete job; job = nullptr; jobIdx = -1;
  }
  if (!nR) return;
  bool win = inWindow();
  if (scr == 2 && keep && hasScreen && win) screenKeep();   // "always": the screen stays on (in the window)
  if (job || !win || !key.length() || !online() || millis() - lastCall < 3000) return;
  for (int i = 0; i < nR; i++) {
    Route &r = R[i];
    uint32_t every = r.err.length() ? max(everyMs(), 180000UL) : everyMs();   // after a failure: 3 minutes at least
    if (r.tried && millis() - r.tried < every) continue;
    if ((job = netgate::get(netgate::TRF, url(r), 6000))) { jobIdx = i; r.tried = millis() | 1; lastCall = millis(); }
    return;                                    // (not now: its turn, or memory, at the next tick)
  }
}
// The route a phone could ask for the board (its own hotspot): -1 none.
static int needFeed() {
  if (!feat::on(feat::TRF) || !nR || !key.length() || online() || job || !inWindow() || (fedAt && millis() - fedAt < 30000)) return -1;
  for (int i = 0; i < nR; i++) if (!R[i].at || millis() - R[i].at >= everyMs()) return i;
  return -1;
}

// ---------------------------------------------------------------- on the screen (dashboard page 12)
static bool fresh(const Route &r) { return r.at && millis() - r.at < 3 * everyMs() + 60000; }
static bool pageOn() {                         // "among the pages": in the window, with something to show
  if (!feat::on(feat::TRF) || !hasScreen) return false;
  load();
  if (scr != 1 || !inWindow()) return false;
  for (int i = 0; i < nR; i++) if (fresh(R[i])) return true;
  return false;
}
static bool fixedOn() {                        // "always" (in the window): only this on the screen
  if (!feat::on(feat::TRF) || !hasScreen) return false;
  load();
  return scr == 2 && nR && inWindow();
}
static void first() { idx = 0; }
static bool next() { if (idx + 1 < nR) { idx++; return true; } return false; }   // false after the last
static bool nextWrap() { if (nR < 2) return false; idx = (idx + 1) % nR; return true; }
static uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
static void printAt(const String &s, int x, int y, int size, uint16_t c) { gfx->setTextSize(size); gfx->setTextColor(c); gfx->setCursor(x, y); gfx->print(s); }
static void draw(bool force) {
  if (!nR) return;
  if (idx >= nR) idx = 0;
  Route &r = R[idx];
  int k = K();
  bool ok = fresh(r);
  struct tm t;
  bool clk = getLocalTime(&t, 0) && clockValid();
  uint32_t stamp = (ok ? r.at : (r.err.length() ? 2 : 4) + (online() ? 0 : 8)) ^ (idx * 2654435761u) ^ (clk ? t.tm_min * 7919u : 0);   // the arrival time moves each minute
  if (!force && stamp == drawnStamp) return;
  drawnStamp = stamp;
  gfx->fillScreen(RGB565_BLACK);
  String nm = lcdStr(r.name);
  nm.toUpperCase();
  printAt(nm.substring(0, (W - 2) / (6 * k)), 1, 1, k, C_DIM);
  int top = 10 * k;
  if (!ok) {
    String a = r.err.length() ? "NOT READ" : online() ? "LOADING..." : "NO INTERNET";
    String b = r.err.length() ? lcdStr(r.err) : online() ? String("") : String("OPEN THE PAGE ON A PHONE");
    b.toUpperCase();
    int s = max(1, fitSize(a, W - 4, 2 * k));
    printAt(a, 2, top + 4 * k, s, C_FG);
    printAt(b.substring(0, (W - 4) / (6 * k)), 2, top + 4 * k + 9 * s, k, C_DIM);
    return;
  }
  int lost = (int)r.min - (int)r.norm;
  float ratio = r.norm ? (float)lost / r.norm : 0;
  uint16_t col = lost <= 2 || ratio < 0.1f ? rgb(40, 210, 110) : ratio < 0.3f ? rgb(250, 170, 40) : rgb(240, 70, 70);
  // the minutes, big, with MIN after them (hours past 99 min: "1H40")
  String v = r.min < 100 ? String(r.min) : String(r.min / 60) + "H" + (r.min % 60 < 10 ? "0" : "") + String(r.min % 60);
  String u = r.min < 100 ? " MIN" : "";
  int lines = 2 * 9 * k + 2 * k;               // the two lines under it
  int us = 2 * k;
  int vs = fitSize(v, W - 2 - (int)u.length() * 6 * us, 16 * k);   // as big as the width and the height allow
  vs = max(1, min(vs, (H - top - lines) / 7));
  printAt(v, 1, top, vs, col);
  if (u.length()) printAt(u, 1 + v.length() * 6 * vs, top + 7 * vs - 7 * us, us, col);
  int y = top + 7 * vs + 3 * k;
  String l1 = lost <= 0 ? String("NO TRAFFIC") : "+" + String(lost) + " MIN TRAFFIC";
  printAt(l1.substring(0, (W - 2) / (6 * k)), 1, y, k, lost <= 0 ? rgb(40, 210, 110) : col);
  y += 9 * k;
  String l2;
  if (clk) {
    time_t a = time(nullptr) + r.min * 60;
    struct tm at;
    localtime_r(&a, &at);
    char b[16];
    snprintf(b, sizeof b, "ARRIVE %02d:%02d", at.tm_hour, at.tm_min);
    l2 = b;
  }
  String km = String(r.km10 / 10) + (r.km10 < 1000 ? "." + String(r.km10 % 10) : String("")) + " KM";
  if ((int)(l2.length() + km.length() + 2) * 6 * k <= W - 2) l2 += (l2.length() ? "  " : "") + km;
  printAt(l2, 1, y, k, C_DIM);
}

// ---------------------------------------------------------------- the page and its API
#include "traffic_html.h"

static String stateJson(bool admin) {
  String rs = routesText();
  String j = "{\"online\":" + String(online() ? "true" : "false") + ",\"lcd\":" + (hasScreen ? "true" : "false") + ",\"admin\":" + (admin ? "true" : "false") +
             ",\"clock\":" + (clockValid() ? "true" : "false") + ",\"win\":" + (inWindow() ? "true" : "false") + ",\"hasKey\":" + (key.length() ? "true" : "false") +
             ",\"days\":" + String(days) + ",\"t0\":" + String(t0) + ",\"t1\":" + String(t1) + ",\"ev\":" + String(ev) + ",\"scr\":" + String(scr) + ",\"keep\":" + String(keep) +
             ",\"max\":" + String(MAXR) + ",\"wait\":\"" + jsonEsc(job ? String("") : netgate::why()) + "\",\"need\":" + (admin && needFeed() >= 0 ? "true" : "false");
  if (admin) j += ",\"key\":\"" + jsonEsc(key.length() > 8 ? key.substring(0, 4) + "..." + key.substring(key.length() - 4) : String("")) + "\"";
  j += ",\"routes\":[";
  int a = 0;
  for (int i = 0; i < nR; i++) {
    const Route &r = R[i];
    String l;                                  // this route's line in NVS: the names of the places
    while (a <= (int)rs.length()) { int b = rs.indexOf('\n', a); if (b < 0) b = rs.length(); String x = rs.substring(a, b); a = b + 1; if (x.length()) { l = x; break; } }
    j += String(i ? "," : "") + "{\"n\":\"" + jsonEsc(r.name) + "\",\"f\":\"" + jsonEsc(field(l, 5)) + "\",\"t\":\"" + jsonEsc(field(l, 6)) + "\"";
    if (admin) j += ",\"a1\":" + String(r.a1, 5) + ",\"o1\":" + String(r.o1, 5) + ",\"a2\":" + String(r.a2, 5) + ",\"o2\":" + String(r.o2, 5);
    if (r.at) j += ",\"min\":" + String(r.min) + ",\"norm\":" + String(r.norm) + ",\"km\":" + String(r.km10 / 10.0f, 1) + ",\"ago\":" + String((millis() - r.at) / 1000);
    j += ",\"err\":\"" + jsonEsc(r.err) + "\"}";
  }
  return j + "]}";
}
static bool coordOk(const String &s, float lim) {
  if (!s.length() || s.length() > 12) return false;
  for (char c : s) if (!isdigit((unsigned char)c) && c != '.' && c != '-') return false;
  float v = s.toFloat();
  return v >= -lim && v <= lim;
}
static String clean(String s, int n) { s.replace("\t", " "); s.replace("\n", " "); s.replace("\r", " "); s.trim(); return s.substring(0, n); }
static void routes() {
  server.on("/traffic", [] { trackClient(); sendGz("text/html", TRF_PAGE_GZ, TRF_PAGE_GZ_LEN); });
  server.on("/api/trf", HTTP_GET, [] {
    if (!need(P_READ)) return;
    load();
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", stateJson(isMasterReq()));
  });
  server.on("/api/trf/set", HTTP_POST, [] {     // k (key, "" = keep), days, t0, t1, ev, scr, keep
    if (!need(P_ADMIN)) return;
    load();
    if (server.hasArg("k")) {
      String k = server.arg("k");
      k.trim();
      bool ok = k.length() >= 20 && k.length() <= 64;
      for (char c : k) if (!isalnum((unsigned char)c)) ok = false;
      if (k.length() && !ok) { server.send(400, "text/plain", "That doesn't look like a TomTom key (letters and numbers, about 32)"); return; }
      if (k.length()) { key = k; for (int i = 0; i < nR; i++) { R[i].tried = 0; R[i].err = ""; } }
    }
    if (server.hasArg("days")) days = server.arg("days").toInt() & 0x7F;
    if (server.hasArg("t0")) t0 = constrain(server.arg("t0").toInt(), 0, 1439);
    if (server.hasArg("t1")) t1 = constrain(server.arg("t1").toInt(), 0, 1439);
    if (server.hasArg("ev")) ev = constrain(server.arg("ev").toInt(), 0, 2);
    if (server.hasArg("scr")) scr = constrain(server.arg("scr").toInt(), 0, 2);
    if (server.hasArg("keep")) keep = server.arg("keep") == "1";
    saveSet();
    winAt = 0;
    drawnStamp = 1;
    server.send(200, "text/plain", "Saved");
  });
  server.on("/api/trf/route", HTTP_POST, [] {   // i (-1 = a new one), del=1 | n, a1, o1, f (from's name), a2, o2, t (to's name)
    if (!need(P_ADMIN)) return;
    load();
    int i = server.arg("i").toInt();
    String rs = routesText(), out;
    // the lines as they are, one changed, removed or added
    String L[MAXR];
    int n = 0;
    for (int a = 0; a < (int)rs.length() && n < MAXR;) { int b = rs.indexOf('\n', a); if (b < 0) b = rs.length(); String x = rs.substring(a, b); a = b + 1; if (x.length()) L[n++] = x; }
    if (server.arg("del") == "1") {
      if (i < 0 || i >= n) { server.send(404, "text/plain", "No such route"); return; }
      for (int k = i; k + 1 < n; k++) L[k] = L[k + 1];
      n--;
    } else {
      String nm = clean(server.arg("n"), 24), f = clean(server.arg("f"), 60), t = clean(server.arg("t"), 60);
      String a1 = server.arg("a1"), o1 = server.arg("o1"), a2 = server.arg("a2"), o2 = server.arg("o2");
      if (!nm.length()) { server.send(400, "text/plain", "Give the route a name"); return; }
      if (!coordOk(a1, 90) || !coordOk(o1, 180) || !coordOk(a2, 90) || !coordOk(o2, 180)) { server.send(400, "text/plain", "Choose where it starts and where it ends"); return; }
      String l = nm + "\t" + a1 + "\t" + o1 + "\t" + a2 + "\t" + o2 + "\t" + f + "\t" + t;
      if (i < 0 || i >= n) { if (n >= MAXR) { server.send(409, "text/plain", "At most " + String(MAXR) + " routes: remove one first"); return; } L[n++] = l; }
      else L[i] = l;
    }
    for (int k = 0; k < n; k++) out += L[k] + "\n";
    prefs.begin("trf", false); prefs.putString("r", out); prefs.end();
    netgate::drop(job); jobIdx = -1;
    loaded = false; load();                    // read again: their numbers start over
    idx = 0; drawnStamp = 1;
    server.send(200, "text/plain", "Saved");
  });
  // The board on its own hotspot: the master's phone asks TomTom and gives the answer.
  server.on("/api/trf/need", HTTP_GET, [] {
    if (!need(P_ADMIN)) return;
    load();
    int i = needFeed();
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", i >= 0 ? "{\"i\":" + String(i) + ",\"url\":\"" + jsonEsc(url(R[i])) + "\"}" : String("{}"));
  });
  server.on("/api/trf/feed", HTTP_POST, [] {    // i; the answer as the body
    if (!need(P_ADMIN)) return;
    load();
    int i = server.arg("i").toInt();
    if (needFeed() < 0 || i < 0 || i >= nR) { server.send(409, "text/plain", "Not needed now"); return; }
    const String &b = server.arg("plain");
    if (b.length() < 30 || b.length() > 6000) { server.send(400, "text/plain", "Not an answer of TomTom"); return; }
    fedAt = millis() | 1;
    read(R[i], 200, b);
    R[i].tried = millis() | 1;
    server.send(R[i].err.length() ? 400 : 200, "text/plain", R[i].err.length() ? "Not used: " + R[i].err : String("Thanks"));
  });
}

// The app was turned off, or the NAS stops: nothing left in memory but the settings (NVS).
static void stop() {
  netgate::drop(job); jobIdx = -1;
  for (auto &r : R) r = Route();
  nR = 0; key = "";
  loaded = false;
  idx = 0;
  drawnStamp = 1;
}

}  // namespace trf
