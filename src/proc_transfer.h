// App "Phone to SD" of QuasiOS: copies photos and videos from the phone
// to the microSD, chosen by month and year, into /Phone/<year>/<month>/.
//
// Safe by design (it can take hours, and anything can happen meanwhile):
//   - the phone sends each file in 128 KB pieces, each with its CRC-32; the
//     board writes a piece only if it arrived intact (else: sent again);
//   - a file is built as a hidden ".name.part" with a small ".name.part.crc"
//     next to it (bytes saved so far + their CRC). After a crash, a reboot or
//     a dropped connection, the transfer goes on from that exact byte;
//   - the last piece carries the CRC of the whole file: only if it matches is
//     the file renamed to its real name;
//   - then the board reads the file back from the card and checks the CRC
//     again (in the background, while the next files arrive): a file counts as
//     copied only after this check. A file already on the card (same name and
//     size) is skipped.
// Nothing is deleted from the phone: a web page can't do it. At the end the
// page tells the user the files are on the card and the phone's copies can go.
// Only one process runs: while this app works the NAS is off.
// Included by main.cpp after app_common.h.
#pragma once
#include <deque>
#include <unistd.h>

namespace xf {

static const char *ROOT = "/Phone";
static uint8_t *buf = nullptr;          // one piece; also used to read files back while idle
static size_t CHUNK = 0;

// progress (for the screen)
static uint32_t planFiles = 0, filesDone = 0, filesSkipped = 0, filesBad = 0;
static uint64_t planBytes = 0, bytesDone = 0, bytesSent = 0;
static String curName;
static uint32_t lastPutAt = 0;
static bool planned = false, finished = false;
static float speed = 0;                 // bytes / s

// read-back check
struct Check { String path; uint32_t size, crc; int id; };
static std::deque<Check> vq;
static File vf;
static uint32_t vcrc = 0, vgot = 0, vOk = 0;
static std::vector<int> bad;

static bool okRel(const String &p) {
  if (!p.length() || p.length() > 200 || p[0] == '/' || p.indexOf("..") >= 0 || p.indexOf("//") >= 0) return false;
  for (char c : p) if ((uint8_t)c < 0x20 || strchr("\\:*?\"<>|", c)) return false;
  int s = p.lastIndexOf('/');
  return p[s + 1] != '.';               // no hidden names (the partial files are hidden)
}
static String fullOf(const String &rel) { return String(ROOT) + "/" + rel; }
static String tmpOf(const String &full) { int s = full.lastIndexOf('/'); return full.substring(0, s + 1) + "." + full.substring(s + 1) + ".part"; }

static bool readSide(const String &tmp, uint32_t &off, uint32_t &crc) {
  File f = SD.open(tmp + ".crc", "r");
  if (!f) return false;
  String s = f.readString();
  f.close();
  int sp = s.indexOf(' ');
  if (sp < 0) return false;
  off = strtoul(s.c_str(), nullptr, 10);
  crc = strtoul(s.c_str() + sp + 1, nullptr, 16);
  return true;
}
static void writeSide(const String &tmp, uint32_t off, uint32_t crc) {
  File f = SD.open(tmp + ".crc", "w");
  if (f) { f.printf("%lu %08lx", (unsigned long)off, (unsigned long)crc); f.close(); }
}
static void dropPartial(const String &tmp) { SD.remove(tmp); SD.remove(tmp + ".crc"); }
static size_t sizeOf(const String &p) { File f = SD.open(p, "r"); size_t s = f ? f.size() : 0; if (f) f.close(); return s; }

// ---------- receiving one piece (raw body: the data are binary) ----------
class PutHandler : public RequestHandler {
  int code = 0;
  String msg, rel, path, tmp;
  uint32_t off = 0, n = 0, want = 0, size = 0, fcrc = 0, prev = 0;
  size_t got = 0;
  bool last = false, started = false;
  int id = -1;

  void fail(int c, const String &m) { code = c; msg = m; }

  void begin(WebServer &s) {
    code = 0; got = 0; started = true; msg = "";
    checkAuth();
    trackClient(true);
    if (baseLevel() < P_WRITE) return fail(authAcc ? 403 : 401, "Log in to copy files");
    if (!buf || !sdOk) return fail(507, "No microSD in the board");
    rel = rawArg("p");
    off = strtoul(rawArg("off").c_str(), nullptr, 10);
    n = strtoul(rawArg("n").c_str(), nullptr, 10);
    size = strtoul(rawArg("size").c_str(), nullptr, 10);
    want = strtoul(rawArg("crc").c_str(), nullptr, 16);
    fcrc = strtoul(rawArg("fcrc").c_str(), nullptr, 16);
    last = rawArg("last") == "1";
    id = rawArg("id").length() ? rawArg("id").toInt() : -1;
    if (!okRel(rel)) return fail(400, "Bad file name");
    if (permFor(0, fullOf(rel)) < P_WRITE) return fail(authAcc ? 403 : 401, "You may not write in " + String(ROOT));   // the folder's own rules
    if (n == 0 || n > CHUNK || (uint64_t)off + n > size) return fail(400, "Bad piece");
    path = fullOf(rel);
    tmp = tmpOf(path);
    uint32_t have = 0, crc = 0;
    if (!readSide(tmp, have, crc)) have = crc = 0;
    if (off != have) return fail(409, "{\"off\":" + String(have) + "}");   // the phone goes on from here
    prev = crc;
    curName = baseName(rel);
  }

  void end() {
    if (got != n) return fail(400, "Piece incomplete");
    if (crc32Fast(0, buf, n) != want) return fail(422, "Damaged in transit");   // the phone sends it again
    if (off == 0) { mkdirs(SD, path.substring(0, path.lastIndexOf('/'))); SD.remove(tmp + ".crc"); }
    File f = SD.open(tmp, off == 0 ? "w" : "a");
    if (!f) return fail(507, "Can't write on the microSD");
    if (off && f.size() != off) {                       // a crash left extra bytes: cut them
      f.close();
      if (truncate(("/sd" + tmp).c_str(), off) != 0) { dropPartial(tmp); return fail(409, "{\"off\":0}"); }
      f = SD.open(tmp, "a");
      if (!f) return fail(507, "Can't write on the microSD");
    }
    size_t w = f.write(buf, n);
    f.close();
    if (w != n) { truncate(("/sd" + tmp).c_str(), off); return fail(507, "The microSD is full"); }
    uint32_t crc = crc32Fast(prev, buf, n), noff = off + n;
    bytesDone += n;
    bytesSent += n;
    lastPutAt = millis();
    if (last) {
      if (noff != size || crc != fcrc) { dropPartial(tmp); return fail(410, "The file arrived damaged: sending it again"); }
      SD.remove(path);
      if (!SD.rename(tmp, path)) return fail(507, "Can't rename the file on the microSD");
      SD.remove(tmp + ".crc");
      vq.push_back({path, size, crc, id});
      filesDone++;
    } else {
      writeSide(tmp, noff, crc);
    }
    msg = "{\"off\":" + String(noff) + "}";
  }

 public:
  bool canHandle(WebServer &, HTTPMethod m, const String &uri) override { return m == HTTP_POST && uri == "/api/xf/put"; }
  bool canRaw(WebServer &s, const String &uri) override { return s.method() == HTTP_POST && uri == "/api/xf/put"; }
  void raw(WebServer &s, const String &, HTTPRaw &r) override {
    if (r.status == RAW_START) begin(s);
    else if (r.status == RAW_WRITE) {
      if (code) return;
      if (got + r.currentSize > n) return fail(400, "Piece too long");
      memcpy(buf + got, r.buf, r.currentSize);
      got += r.currentSize;
    } else if (r.status == RAW_END) { if (!code) end(); }
    else fail(400, "Connection dropped");
  }
  bool handle(WebServer &s, HTTPMethod, const String &) override {
    if (!started) s.send(400, "text/plain", "No data");
    else s.send(code ? code : 200, code ? "text/plain" : "application/json", msg);
    started = false;
    return true;
  }
};

// ---------- read-back check, a little at a time ----------
static void checkTick() {
  if (!vf && !vq.empty()) {
    vf = SD.open(vq.front().path, "r");
    vcrc = vgot = 0;
    if (!vf) { bad.push_back(vq.front().id); filesBad++; vq.pop_front(); return; }
  }
  if (!vf) return;
  int r = vf.read(buf, min((size_t)32768, CHUNK));
  if (r > 0) { vcrc = crc32Fast(vcrc, buf, r); vgot += r; }
  Check &c = vq.front();
  if (r <= 0 || vgot >= c.size) {
    vf.close();
    if (vgot == c.size && vcrc == c.crc) vOk++;
    else {                                              // the card gave back something else: the phone sends it again
      Serial.printf("transfer: read-back check failed %s\n", c.path.c_str());
      SD.remove(c.path);
      bad.push_back(c.id);
      filesBad++;
    }
    vq.pop_front();
  }
}

// ---------- screen ----------
static bool full = true;
static uint32_t drawAt = 0, spAt = 0;
static uint64_t spBytes = 0;
static BigText bigPct;
static String fmtEta(uint32_t s) {
  char b[16];
  if (s >= 3600) snprintf(b, sizeof b, "%luh%02lum", (unsigned long)s / 3600, (unsigned long)(s / 60) % 60);
  else snprintf(b, sizeof b, "%lum%02lus", (unsigned long)s / 60, (unsigned long)s % 60);
  return b;
}
static void draw() {
  if (!hasScreen || !screenOn) return;
  int k = K();
  if (full) { full = false; gfx->fillScreen(RGB565_BLACK); bigPct.last = ""; }
  String count = planned ? String(filesDone) + "/" + String(planFiles) : String("");
  gfx->fillRect(0, 0, W, 9 * k, RGB565_BLACK);
  lcdText("PHONE TO SD", 1, 1, k, k, C_MID, RGB565_BLACK);
  lcdText(count, W - count.length() * 6 * k - 1, 1, k, k, C_FG, RGB565_BLACK);
  int pct = planBytes ? (int)min((uint64_t)100, bytesDone * 100 / planBytes) : 0;
  if (finished && vq.empty()) {
    bigText(bigPct, "DONE", (W - 4 * 6 * 4 * k) / 2, 13 * k, 4 * k, 4 * k, C_HI, false);
  } else {
    String p = planned ? String(pct) + "%" : String("--");
    int sx = 4 * k;
    bigText(bigPct, p, (W - p.length() * 6 * sx) / 2, 13 * k, sx, sx, planned ? C_HI : C_DIM, false);
  }
  int by = 47 * k, bw = (W - 4) * (finished ? 100 : pct) / 100;
  gfx->fillRect(2, by, bw, 5 * k, C_FG);
  gfx->fillRect(2 + bw, by, W - 4 - bw, 5 * k, C_DIM);
  String a, b;
  if (finished && vq.empty()) {
    a = String(vOk) + " copied, " + String(filesSkipped) + " already there";
    b = filesBad ? String(filesBad) + " failed: see the phone" : String("all checked");
  } else if (!planned || millis() - lastPutAt > 8000) {
    a = planned ? lcdStr(curName) : String("open the app on the phone");
    b = !vq.empty() ? "checking " + String(vq.size()) + " files..." : planned ? String("waiting for the phone...") : String("and choose the months");
  } else {
    a = lcdStr(curName);
    uint32_t eta = speed > 1 ? (uint32_t)((planBytes - min(planBytes, bytesDone)) / speed) : 0;
    char s[32];
    snprintf(s, sizeof s, "%.2f MB/s  %s", speed / 1048576.0f, eta ? ("ETA " + fmtEta(eta)).c_str() : "");
    b = s;
  }
  lcdLine(a, 56 * k, C_FG);
  lcdLine(b, 68 * k, C_HI);
}

#include "transfer_html.h"

static void start() {
  if (Serial) {                                         // the ROM CRC must be the same as the phone's (zlib) CRC-32
    const uint8_t t[] = "123456789";
    Serial.printf("transfer: crc check %08lx (want cbf43926)\n", (unsigned long)crc32Fast(0, t, 9));
  }
  planned = finished = false; planFiles = filesDone = filesSkipped = filesBad = vOk = 0; bytesDone = bytesSent = planBytes = 0; curName = "";
  for (size_t c : {(size_t)131072, (size_t)65536, (size_t)32768}) {
    buf = (uint8_t *)malloc(c);
    if (buf) { CHUNK = c; break; }
  }
  if (sdOk) mkdirs(SD, ROOT);
  server.addHandler(new PutHandler());
  server.on("/", [] { sdp::send("transfer"); });   // the page is on the microSD (sdpages.h)
  server.on("/api/xf/info", HTTP_GET, [] {
    if (!need(P_READ)) return;
    uint64_t tot = 0, used = 0;
    storeUsage(0, tot, used);
    server.send(200, "application/json", "{\"sd\":" + String(sdOk ? "true" : "false") + ",\"free\":" + String((double)(tot - used), 0) +
                ",\"chunk\":" + String(CHUNK) + ",\"root\":\"" + ROOT + "\"}");
  });
  server.on("/api/xf/plan", HTTP_POST, [] {
    if (!need(P_WRITE)) return;
    planFiles = server.arg("files").toInt();
    planBytes = strtoull(server.arg("bytes").c_str(), nullptr, 10);
    filesDone = filesSkipped = filesBad = vOk = 0;
    bytesDone = bytesSent = 0;
    bad.clear();
    planned = true; finished = false; full = true;
    lastPutAt = millis();
    server.send(200, "text/plain", "");
  });
  server.on("/api/xf/begin", HTTP_POST, [] {   // where a file goes, and from which byte (resume)
    if (!need(P_WRITE)) return;
    if (!sdOk || !buf) { server.send(507, "text/plain", "No microSD in the board"); return; }
    String rel = server.arg("p");
    uint64_t size = strtoull(server.arg("size").c_str(), nullptr, 10);
    if (!okRel(rel)) { server.send(400, "text/plain", "Bad file name"); return; }
    if (!needPath(0, fullOf(rel), P_WRITE)) return;   // the rules of /Phone, not only the account's best level
    if (size >= 0xFFFFFFFFULL) { server.send(413, "text/plain", "Bigger than 4 GB: the card (FAT32) can't hold it"); return; }
    int dot = rel.lastIndexOf('.'), sl = rel.lastIndexOf('/');
    String stem = dot > sl ? rel.substring(0, dot) : rel, ex = dot > sl ? rel.substring(dot) : String("");
    for (int k = 1; k < 100; k++) {
      String r = k == 1 ? rel : stem + "_" + k + ex, p = fullOf(r);
      if (SD.exists(p)) {
        if (sizeOf(p) == size) {                          // already copied
          filesDone++; filesSkipped++; bytesDone += size; curName = baseName(r); lastPutAt = millis();
          server.send(200, "application/json", "{\"st\":\"exists\",\"p\":\"" + jsonEsc(r) + "\"}");
          return;
        }
        continue;                                         // same name, another file: next name
      }
      uint32_t off = 0, crc = 0;
      String tmp = tmpOf(p);
      if (!readSide(tmp, off, crc) || sizeOf(tmp) < off) off = 0;
      mkdirs(SD, p.substring(0, p.lastIndexOf('/')));
      curName = baseName(r);
      server.send(200, "application/json", "{\"p\":\"" + jsonEsc(r) + "\",\"off\":" + String(off) + "}");
      return;
    }
    server.send(409, "text/plain", "Too many files with this name");
  });
  server.on("/api/xf/status", HTTP_GET, [] {
    if (!need(P_READ)) return;
    String j = "{\"vq\":" + String(vq.size()) + ",\"vok\":" + String(vOk) + ",\"bad\":[";
    for (size_t i = 0; i < bad.size(); i++) j += (i ? "," : "") + String(bad[i]);
    server.send(200, "application/json", j + "]}");
  });
  server.on("/api/xf/retry", HTTP_POST, [] {   // the phone is sending the failed ones again
    if (!need(P_WRITE)) return;
    filesDone -= min(filesDone, (uint32_t)bad.size());
    filesBad = 0;
    bad.clear();
    finished = false; full = true;
    server.send(200, "text/plain", "");
  });
  server.on("/api/xf/end", HTTP_POST, [] {
    if (!need(P_WRITE)) return;
    finished = true; full = true;
    storeChanged();
    server.send(200, "text/plain", "");
  });
  full = true;
}

static void tick() {
  if (buf) checkTick();
  uint32_t now = millis();
  if (now - spAt >= 2000) {                             // speed over the last 2 s, smoothed
    float s = (bytesSent - spBytes) * 1000.0f / (now - spAt);
    speed = speed ? speed * 0.7f + s * 0.3f : s;
    if (now - lastPutAt > 8000) speed = 0;
    spBytes = bytesSent;
    spAt = now;
  }
  if (now - drawAt >= 250) { drawAt = now; draw(); }
}
static void stop() {
  if (vf) vf.close();
  free(buf); buf = nullptr; CHUNK = 0;
  vq.clear(); bad.clear(); bad.shrink_to_fit();
  planned = finished = false;
}
static void redraw() { full = true; }

}  // namespace xf
