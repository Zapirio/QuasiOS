// "Firmware Update", part of the NAS (master only): a new QuasiOS without the USB cable.
// Two roads to the same files (/.sys/runtime/update.bin + update-bt.bin):
//  - from GitHub: the developer publishes each version as a release of the repository
//    in release.h (tools/release.py); the board, on a Wi-Fi with internet, asks GitHub
//    for the latest one (HTTPS, the server checked with the certificates of the
//    framework), says if it is newer, and downloads it a piece at every loop (the
//    NAS keeps answering). Once a day it checks by itself; if the master chose so,
//    it also installs it by itself at night (3-5);
//  - by hand: the page opens the update's zip (release/quasios-update-<board>.zip, made by
//    every build; also on the release page) and sends the two files here.
// The board checks them
// (rt::verifyFw: this chip, this board, whole), shows what it is, and installs it at
// "Install": through the loader, with the previous version kept to go back to (by
// hand, or by itself if the new one doesn't start). The how: src/runtime.h.
// Included by proc_nas.h, before the NAS process.
#pragma once
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include "netgate.h"   // one HTTPS call at a time in all of QuasiOS, and only with memory to spare
#include "release.h"

namespace fwu {

static rt::FwInfo up[2];                     // what was uploaded and checked: [0] QuasiOS, [1] QuasiOS-BT
static bool upOk[2] = {false, false};
static uint32_t goAt = 0;                    // restart into the loader then (after the answer went out)

static const char *pathOf(int k) { return k ? rt::UPBT : rt::UPOS; }
static void check(int k) {                   // what is uploaded, checked again (after a restart: from the card)
  upOk[k] = false;
  if (!sdOk || !SD.exists(pathOf(k))) return;
  upOk[k] = rt::verifyFw(pathOf(k), k ? "bt" : "os", up[k]).length() == 0;
}

// POST /api/fw/put (X-Args k=os|bt, size): the file, written to /.sys/runtime/update(-bt).bin
class FwPut : public RequestHandler {
  int code = 0, kind = 0;
  String msg, part;
  File out;
  uint32_t size = 0, got = 0;
  bool started = false;
  void fail(int c, const String &m) { code = c; msg = m; if (out) out.close(); if (part.length()) SD.remove(part); part = ""; }
 public:
  bool canHandle(WebServer &, HTTPMethod m, const String &uri) override { return m == HTTP_POST && uri == "/api/fw/put"; }
  bool canRaw(WebServer &s, const String &uri) override { return s.method() == HTTP_POST && uri == "/api/fw/put"; }
  void raw(WebServer &, const String &, HTTPRaw &r) override {
    if (r.status == RAW_START) {
      started = true; code = 0; msg = ""; part = ""; got = 0;
      checkAuth();
      if (!isMasterReq()) return fail(authAcc ? 403 : 401, "Only the master can update the board");
      if (!sdOk) return fail(507, "The update goes through the microSD: put one in the board");
      if (!rt::loaderThere()) return fail(409, "This board needs the loader first: flash it once from a PC (see the docs)");
      kind = rawArg("k") == "bt" ? 1 : 0;
      size = strtoul(rawArg("size").c_str(), nullptr, 10);
      if (size < 65536 || size > 4u * 1024 * 1024) return fail(400, "This is not a firmware");
      // room for it, and (QuasiOS) for the copy of the running version that is kept to go back to
      uint64_t need = size + (kind ? 0 : 2600000ULL);
      if (!storeRoom(0, need)) return fail(507, roomMsg(need));
      mkdirs(SD, rt::DIR);
      part = String(pathOf(kind)) + ".part";
      SD.remove(part);
      out = SD.open(part, "w");
      if (!out) return fail(507, "Can't write on the microSD");
      upOk[kind] = false;
    } else if (r.status == RAW_WRITE) {
      if (code) return;
      if (got + r.currentSize > size) return fail(400, "More data than announced");
      if (out.write(r.buf, r.currentSize) != r.currentSize) return fail(507, "The microSD is full");
      got += r.currentSize;
    } else if (r.status == RAW_END) {
      if (code) return;
      out.close();
      if (got != size) return fail(400, "The file arrived incomplete: try again");
      SD.remove(pathOf(kind));
      if (!SD.rename(part, pathOf(kind))) return fail(507, "Can't write on the microSD");
      part = "";
      storeChanged();
      String e = rt::verifyFw(pathOf(kind), kind ? "bt" : "os", up[kind]);
      if (e.length()) { SD.remove(pathOf(kind)); return fail(400, String(kind ? "quasios-bt.bin: " : "") + e); }
      upOk[kind] = true;
      msg = "ok";
    } else fail(400, "Connection dropped");
  }
  bool handle(WebServer &s, HTTPMethod, const String &) override {
    s.send(!started ? 400 : code ? code : 200, "text/plain", !started ? String("No data") : msg);
    started = false;
    return true;
  }
};

// ---------------------------------------------------------------- updates from GitHub
static String tagOf(const char *build) {         // "Dec  4 2026 18:04:41" -> "b20261204-180441": the release's tag
  static const char *M = "JanFebMarAprMayJunJulAugSepOctNovDec";
  char mon[4] = {0};
  int d, y, hh, mm, ss;
  if (sscanf(build, "%3s %d %d %d:%d:%d", mon, &d, &y, &hh, &mm, &ss) != 6) return "";
  const char *p = strstr(M, mon);
  if (!p) return "";
  char b[20];
  snprintf(b, sizeof b, "b%04d%02d%02d-%02d%02d%02d", y, (int)(p - M) / 3 + 1, d, hh, mm, ss);
  return b;
}
static bool online() { return netState == NET_STA && WiFi.isConnected(); }
static struct { String tag, urlOs, urlBt, page, err; bool newer = false, done = false; } rel;   // the last answer of GitHub
static uint8_t autoMode = 1;                    // 0 off, 1 check once a day and tell, 2 also install by itself at night
static uint32_t lastCheck = 0;
static bool checkedOnce = false;
static String jStr(const String &j, int from, const char *key, int *after = nullptr) {   // "key":"value" (no escapes needed here)
  String k = String("\"") + key + "\":\"";
  int i = j.indexOf(k, from);
  if (i < 0) return "";
  i += k.length();
  int e = j.indexOf('"', i);
  if (e < 0) return "";
  if (after) *after = e;
  return j.substring(i, e);
}
static bool checkNow() {                        // asks GitHub for the latest release (a few seconds)
  rel.err = "";
  lastCheck = millis(); checkedOnce = true;
  if (!strlen(UPDATE_REPO)) { rel.err = "This QuasiOS has no address for updates (release.h)"; return false; }
  if (!online()) { rel.err = "The board is not on a Wi-Fi with internet"; return false; }
  // its turn: a call of BTC etc. or Weather ends in a few seconds (in its own task)
  if (!netgate::takeWait(netgate::FW, 15000)) { rel.err = "Not now (" + netgate::why() + "): try again in a minute"; return false; }
  struct Give { ~Give() { netgate::give(netgate::FW); } } give;   // whatever way it ends (after c and h below: declared first, freed last)
  NetworkClientSecure c;
  c.useBuiltinCACertBundle();                   // GitHub's certificate checked: nobody in the middle
  HTTPClient h;
  h.setTimeout(10000);
  h.setUserAgent("QuasiOS");
  if (!h.begin(c, String("https://api.github.com/repos/") + UPDATE_REPO + "/releases/latest")) { rel.err = "Can't reach GitHub"; return false; }
  h.addHeader("Accept", "application/vnd.github+json");
  int code = h.GET();
  String j = code == 200 ? h.getString() : String("");
  h.end();
  if (code == 404) { rel.err = "No version published yet"; return false; }
  if (code != 200) { rel.err = code < 0 ? "GitHub can't be reached: " + HTTPClient::errorToString(code) : "GitHub answered " + String(code); return false; }
  rel.tag = jStr(j, 0, "tag_name");
  rel.page = jStr(j, 0, "html_url");
  rel.urlOs = rel.urlBt = "";
  String os = String("/quasios-") + BOARD_ID + ".bin", bt = String("/quasios-bt-") + BOARD_ID + ".bin";
  for (int at = 0;;) {
    String u = jStr(j, at, "browser_download_url", &at);
    if (!u.length()) break;
    if (u.endsWith(os)) rel.urlOs = u;
    else if (u.endsWith(bt)) rel.urlBt = u;
  }
  String mine = tagOf(FW_BUILD);
  rel.newer = rel.tag.length() == 16 && rel.tag[0] == 'b' && mine.length() && rel.tag > mine && rel.urlOs.length();
  rel.done = true;
  if (!rel.urlOs.length()) rel.err = String("The latest version has nothing for this board (") + BOARD_ID + ")";
  return true;
}

// The download, a piece at every loop (the NAS keeps answering): QuasiOS, then QuasiOS-BT.
static NetworkClientSecure *dc = nullptr;
static HTTPClient *dh = nullptr;
static File df;
static bool dGate = false;                      // holding netgate's turn for the whole download
static int dl = 0;                              // 0 nothing, 1 QuasiOS, 2 QuasiOS-BT, 3 ready, -1 failed
static uint32_t dGot = 0, dTot = 0, dLast = 0;
static String dErr;
static bool dInstall = false;                   // install when ready (the night's automatic update)
static bool heal = false;                       // this download is QuasiOS-BT of THIS version (healTick)
static void dlClose() {
  if (df) df.close();
  if (dh) { dh->end(); delete dh; dh = nullptr; }
  if (dc) { delete dc; dc = nullptr; }
  if (dGate) { dGate = false; netgate::give(netgate::FW); }
}
static void dlFail(const String &e) {
  dlClose();
  SD.remove(String(pathOf(dl == 2 ? 1 : 0)) + ".part");
  Serial.printf("update: download of %s failed: %s (heap %u, largest %u)\n", dl == 2 ? "quasios-bt.bin" : "quasios.bin", e.c_str(),
                (unsigned)ESP.getFreeHeap(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  if (dl == 2 && !heal && upOk[0]) {             // only the Bluetooth part: QuasiOS is ready all the same, and after the
    dl = 3;                                      // restart the board downloads its Bluetooth part by itself (healTick)
    if (dInstall) {
      dInstall = false;
      String r = rt::applyUpdate();
      if (r.length()) { dErr = r; dl = -1; return; }
      goAt = millis() + 1000;
    }
    return;
  }
  dErr = e;
  dl = -1;
  dInstall = false;
  if (heal) { heal = false; dl = 0; Serial.printf("update: quasios-bt.bin not downloaded: %s\n", e.c_str()); }   // by itself: no error on the update page
}
static bool dlOpen(int k, const String &url) {  // the connection for file k (a few seconds: TLS)
  if (!netgate::takeWait(netgate::FW, 15000)) { dlFail("Not now (" + netgate::why() + "): try again in a minute"); return false; }
  dGate = true;
  dc = new (std::nothrow) NetworkClientSecure();
  dh = new (std::nothrow) HTTPClient();
  if (!dc || !dh) { dlFail("Not enough memory for the download now: try again"); return false; }
  dc->useBuiltinCACertBundle();
  dh->setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);   // GitHub sends the files from another server
  dh->setTimeout(15000);
  dh->setUserAgent("QuasiOS");
  if (!dh->begin(*dc, url)) { dlFail("Can't reach GitHub"); return false; }
  int code = dh->GET();
  if (code != 200) { dlFail(code < 0 ? "Download failed: " + HTTPClient::errorToString(code) : "GitHub answered " + String(code)); return false; }
  int n = dh->getSize();
  if (n < 65536 || n > 4 * 1024 * 1024) { dlFail("This is not a firmware"); return false; }
  dTot = n; dGot = 0; dLast = millis();
  uint64_t need = n + (k ? 0 : 2600000ULL + 2000000ULL);   // and the copy of the running version, and QuasiOS-BT
  if (!storeRoom(0, need)) { dlFail(roomMsg(need)); return false; }
  mkdirs(SD, rt::DIR);
  df = SD.open(String(pathOf(k)) + ".part", "w");
  if (!df) { dlFail("Can't write on the microSD"); return false; }
  return true;
}
static String dlStart(bool install) {
  if (dl == 1 || dl == 2) return "Downloading already";
  if (!sdOk) return "The update goes through the microSD: put one in the board";
  if (!rt::loaderThere()) return "This board needs the loader first: flash it once from a PC (see the docs)";
  if (!rel.done && !checkNow()) return rel.err;
  if (!rel.urlOs.length()) return rel.err.length() ? rel.err : String("Nothing to download");
  SD.remove(rt::UPOS); SD.remove(rt::UPBT);
  upOk[0] = upOk[1] = false;
  dErr = "";
  dInstall = install;
  dl = 1;
  dlOpen(0, rel.urlOs);
  return dl == 1 ? "" : dErr;
}
static void dlTick() {
  if (dl != 1 && dl != 2) return;
  if (!online()) return dlFail("The board left the Wi-Fi with internet");
  NetworkClient *st = dh->getStreamPtr();
  uint8_t b[2048];
  uint32_t t0 = millis();
  while (dGot < dTot && millis() - t0 < 20) {
    int a = st->available();
    if (a <= 0) {
      if (!st->connected() || millis() - dLast > 30000) return dlFail("The download stopped: try again");
      break;
    }
    int k = st->read(b, min((uint32_t)min(a, (int)sizeof b), dTot - dGot));
    if (k <= 0) break;
    size_t w = df.write(b, k);
    if (w != (size_t)k) {                       // once more, for what didn't go (a busy card, a buffer it couldn't get)
      delay(20);
      w += df.write(b + w, k - w);
      if (w != (size_t)k) return dlFail(storeRoom(0, dTot - dGot) ? "Can't write on the microSD: try again" : "The microSD is full");
    }
    dGot += k; dLast = millis();
  }
  if (dGot < dTot) return;
  int k = dl - 1;
  df.close();
  dlClose();
  if (heal) {                                   // QuasiOS-BT of this version: checked with its fingerprint, then in its place
    heal = false;
    dl = 0;
    String part = String(pathOf(1)) + ".part";
    uint8_t h[32];
    File f = SD.open(part, "r");
    bool ok = f && f.size() == BT_SIZE;
    if (f) f.close();
    if (!ok || !rt::fileSha(part.c_str(), h) || memcmp(h, BT_SHA256, 32)) { SD.remove(part); Serial.println("update: the downloaded quasios-bt.bin is not this version's"); return; }
    if (SD.exists(rt::BTF) && !SD.exists(rt::BTPREV)) SD.rename(rt::BTF, rt::BTPREV);   // maybe the previous version's: kept for going back
    else SD.remove(rt::BTF);
    SD.rename(part, rt::BTF);
    storeChanged();
    Serial.println("update: quasios-bt.bin of this version downloaded (Blue Radar, the pages of Music, Gallery, Phone to SD, Vault)");
    return;
  }
  SD.remove(pathOf(k));
  if (!SD.rename(String(pathOf(k)) + ".part", pathOf(k))) return dlFail("Can't write on the microSD");
  storeChanged();
  String e = rt::verifyFw(pathOf(k), k ? "bt" : "os", up[k]);
  if (e.length()) { SD.remove(pathOf(k)); return dlFail(String(k ? "quasios-bt.bin: " : "") + e); }
  upOk[k] = true;
  if (k == 0 && rel.urlBt.length()) { dl = 2; dlOpen(1, rel.urlBt); return; }
  dl = 3;
  if (dInstall) {                               // the automatic update of the night
    dInstall = false;
    String r = rt::applyUpdate();
    if (r.length()) { dErr = r; dl = -1; Serial.printf("update: %s\n", r.c_str()); return; }
    Serial.println("update: installing the new version by itself");
    goAt = millis() + 1000;
  }
}
// Once a day (and 2 minutes after the start); at night, the automatic installation.
static void autoTick() {
  if (!autoMode || !strlen(UPDATE_REPO) || dl == 1 || dl == 2 || goAt || !online()) return;
  if ((!checkedOnce && millis() > 120000) || (checkedOnce && millis() - lastCheck > 86400000UL)) checkNow();
  if (autoMode != 2 || !rel.newer || !clockValid()) return;
  struct tm t;
  if (!getLocalTime(&t, 0) || t.tm_hour < 3 || t.tm_hour >= 5) return;
  prefs.begin("fw", false);
  bool tried = prefs.getString("tried", "") == rel.tag;     // once per version: one that didn't start is not tried again
  if (!tried) prefs.putString("tried", rel.tag);
  prefs.end();
  if (tried) return;
  Serial.printf("update: %s found, installing it by itself\n", rel.tag.c_str());
  dlStart(true);
}

// QuasiOS-BT (Blue Radar, and the pages of Music, Gallery, Phone to SD, Vault: sdpages.h) missing on the
// card, or of another version: the board downloads the one of its own version from GitHub by itself,
// with internet (a card put in later, an install that copied only the firmware). A build that is not
// published (a developer's) has none: tried once per start.
static void healTick() {
  static uint32_t nextAt = 90000;               // 1.5 minutes after the start, then every 6 hours if it failed
  static bool none = false;                     // this version is not on GitHub
  if (none || dl != 0 || goAt || !sdOk || !online() || !strlen(UPDATE_REPO) || (int32_t)(millis() - nextAt) < 0) return;
  nextAt = millis() + 6UL * 3600 * 1000;
  File f = SD.open(rt::BTF, "r");
  uint8_t t[20];
  bool good = f && f.size() == BT_SIZE && f.seek(BT_SIZE - 20) && f.read(t, 20) == 20 && !memcmp(t, "QPAGES1", 8) && sdp::rd32(t + 16) == BT_PAGES_CRC;
  if (f) f.close();
  if (good) { none = true; return; }            // in place: nothing to do until the next start
  String tag = tagOf(FW_BUILD);
  if (!tag.length()) { none = true; return; }
  String url = String("https://github.com/") + UPDATE_REPO + "/releases/download/" + tag + "/quasios-bt-" + BOARD_ID + ".bin";
  Serial.printf("update: quasios-bt.bin of this version is not on the microSD: downloading it (%s)\n", tag.c_str());
  dErr = "";
  heal = true;
  dl = 2;
  if (!dlOpen(1, url)) {
    heal = false;
    if (dErr.indexOf("404") >= 0) none = true;  // not published
    Serial.printf("update: quasios-bt.bin not downloaded: %s\n", dErr.c_str());
    dl = 0; dErr = "";
  }
}

static String stateJson() {
  for (int k = 0; k < 2; k++) if (!upOk[k] && sdOk && SD.exists(pathOf(k))) check(k);   // after a restart
  String j = "{\"os\":\"" + jsonEsc(OS_VERSION) + "\",\"build\":\"" + jsonEsc(FW_BUILD) + "\",\"board\":\"" + jsonEsc(BOARD_NAME) +
             "\",\"loader\":" + (rt::loaderThere() ? "1" : "0") + ",\"sd\":" + (sdOk ? "1" : "0") + ",\"prev\":\"" + jsonEsc(rt::prevBuild()) +
             "\",\"msg\":\"" + jsonEsc(rt::lastMsg()) + "\",\"pending\":" + (rt::updPending ? "1" : "0");
  for (int k = 0; k < 2; k++)
    j += String(k ? ",\"bt\":" : ",\"up\":") + (upOk[k] ? "{\"build\":\"" + jsonEsc(up[k].build) + "\",\"size\":" + String(up[k].size) + "}" : String("null"));
  j += ",\"repo\":\"" + jsonEsc(UPDATE_REPO) + "\",\"online\":" + (online() ? "1" : "0") + ",\"auto\":" + String(autoMode) +
       ",\"rel\":{\"done\":" + (rel.done ? "1" : "0") + ",\"tag\":\"" + jsonEsc(rel.tag) + "\",\"newer\":" + (rel.newer ? "1" : "0") +
       ",\"page\":\"" + jsonEsc(rel.page) + "\",\"err\":\"" + jsonEsc(rel.err) + "\",\"bt\":" + (rel.urlBt.length() ? "1" : "0") + "},\"mine\":\"" + tagOf(FW_BUILD) +
       "\",\"dl\":{\"st\":" + String(dl) + ",\"got\":" + String(dGot) + ",\"tot\":" + String(dTot) + ",\"err\":\"" + jsonEsc(dErr) + "\"}";
  return j + "}";
}

#include "update_html.h"

static void routes() {
  for (bool &b : upOk) b = false;
  prefs.begin("fw", true);
  autoMode = prefs.getUChar("auto", 1);
  prefs.end();
  server.on("/api/fw/check", HTTP_POST, [] {   // asks GitHub now
    if (!need(P_ADMIN)) return;
    checkNow();
    server.send(200, "application/json", stateJson());
  });
  server.on("/api/fw/fetch", HTTP_POST, [] {   // downloads the latest version (then "Install", as for a file chosen by hand)
    if (!need(P_ADMIN)) return;
    String e = dlStart(server.arg("install") == "1");   // install=1: installs it as soon as it is downloaded
    server.send(e.length() ? 409 : 200, "text/plain", e.length() ? e : String("Downloading"));
  });
  server.on("/api/fw/auto", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    autoMode = constrain(server.arg("m").toInt(), 0, 2);
    prefs.begin("fw", false);
    prefs.putUChar("auto", autoMode);
    prefs.end();
    server.send(200, "text/plain", autoMode == 2 ? "It will install new versions by itself, at night" : autoMode ? "It will tell you about new versions" : "No checks");
  });
  server.addHandler(new FwPut());
  server.on("/update", [] { trackClient(); sendGz("text/html", UPDATE_PAGE_GZ, UPDATE_PAGE_GZ_LEN); });
  server.on("/api/fw/state", HTTP_GET, [] {
    if (!need(P_ADMIN)) return;
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", stateJson());
  });
  server.on("/api/fw/discard", HTTP_POST, [] {   // ?msg=1: only the message of the last update (read)
    if (!need(P_ADMIN)) return;
    if (server.arg("msg") == "1") { rt::setMsg(""); server.send(200, "text/plain", ""); return; }
    SD.remove(rt::UPOS); SD.remove(rt::UPBT);
    upOk[0] = upOk[1] = false;
    server.send(200, "text/plain", "Removed");
  });
  server.on("/api/fw/apply", HTTP_POST, [] {   // ?back=1: to the previous version
    if (!need(P_ADMIN)) return;
    if (goAt) { server.send(409, "text/plain", "Already restarting"); return; }
    bool back = server.arg("back") == "1";
    if (!back && !upOk[0]) check(0);
    if (!back && !upOk[0]) { server.send(409, "text/plain", "Send the update first"); return; }
    if (!back && SD.exists(rt::UPBT)) check(1);
    String e = back ? rt::toPrev() : rt::applyUpdate();
    if (e.length()) { server.send(409, "text/plain", e); return; }
    upOk[0] = upOk[1] = false;
    server.send(200, "text/plain", "Restarting: about a minute");
    goAt = millis() + 1500;                    // the answer goes out first
  });
}
static void tick() {
  dlTick();
  autoTick();
  healTick();   // QuasiOS-BT of this version missing on the card: downloaded by itself
  if (goAt && (int32_t)(millis() - goAt) >= 0) {
    goAt = 0;
    if (hasScreen) { gfx->fillScreen(RGB565_BLACK); gfx->setTextColor(C_HI); gfx->setTextSize(K()); gfx->setCursor(4, H / 2 - 4 * K()); gfx->print("UPDATING..."); }
    rt::handOff(rt::QUASIOS, true);
  }
}

}  // namespace fwu
