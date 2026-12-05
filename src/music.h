// "Music", part of the NAS (it runs together with it, like Gallery and Share):
// the songs of the microSD by title, album, artist and folder, playlists, and a
// player in the page.
//
//  - The board walks the card a little at every loop and lists the songs the account
//    may hear (its folder rules; never the hidden /.sys) in /.sys/music/<account>.tsv,
//    kept for next time.
//  - The tags (title, artist, album, track, year, length) and the cover are read by
//    the phone, once, for everybody (it reads only the first KBs of the file) and
//    sent back: /.sys/mtags/<xx>/<key>.qt, a first line
//    "title\tartist\talbum\ttrack\tyear\tseconds" then the cover as a JPEG (or
//    nothing). key = FNV-1a 64 of "path|size|mtime", like the Gallery's thumbnails.
//    The walk copies that line into the list, so the page has everything at once.
//  - Playlists: each account its own, /.sys/music/<account>.pl, lines
//    "A\t<id>\t<name>" and "P\t<path>" under them (like the Gallery's albums).
//  - Where the sound comes out: the phone by default; or an output of the board
//    (audio.h: a speaker / jack on I2S today; Bluetooth and USB where the chip has
//    them): the phone then decodes and sends the board plain PCM.
//  - The BOOT button, while the phone plays music: short = pause / play, long = next
//    (the command goes back in the answer to the page's /api/phone report).
// Included by proc_nas.h, before the NAS process.
#pragma once
#include "audio.h"

namespace mus {

static const char *DIR = "/.sys/music", *TAGS = "/.sys/mtags";
static const uint32_t TAGMAX = 160 * 1024, PLMAX = 128 * 1024;

static String me() { return authAcc ? authAcc->name : String("*"); }
static String userFile(const String &u, const char *ext) { return String(DIR) + "/" + gal::hex64(gal::fnv64("u:" + u)).substring(0, 12) + ext; }
static String tagPath(const String &key) { return String(TAGS) + "/" + key.substring(0, 2) + "/" + key + ".qt"; }
static bool song(const String &p) {
  static const char *E[] = {"mp3", "m4a", "aac", "flac", "ogg", "oga", "opus", "wav", "weba"};
  String e = ext(p);
  for (auto x : E) if (e == x) return true;
  return false;
}

// ------------------------------------------------------------------ the walk
static bool run = false;
static String user;
static std::vector<String> todo;
static File dir, out;
static String cur;
static uint32_t nFiles = 0, lastAsk = 0;
static const Account *acc() { return user == "*" ? &guest : findAccount(user); }
static void finish(bool ok) {
  if (dir) dir.close();
  if (out) out.close();
  todo.clear(); todo.shrink_to_fit();
  run = false;
  cur = "";
  String tmp = userFile(user, ".tmp"), fin = userFile(user, ".tsv");
  if (ok) { SD.remove(fin); SD.rename(tmp, fin); }
  else SD.remove(tmp);
}
static void start() {
  if (run) finish(false);
  user = me();
  mkdirs(SD, DIR);
  out = SD.open(userFile(user, ".tmp"), "w");
  if (!out) return;
  todo.clear();
  todo.push_back("/");
  nFiles = 0;
  run = true;
  lastAsk = millis();
}
static void tick() {
  aud::tick();
  if (!run) return;
  if (millis() - lastAsk > 600000) { finish(false); return; }
  const Account *a = acc();
  if (!sdOk || !a || !out) { finish(false); return; }
  uint32_t t0 = millis();
  while (millis() - t0 < 25) {
    if (!dir) {
      if (todo.empty()) { finish(true); return; }
      cur = todo.back();
      todo.pop_back();
      dir = SD.open(cur);
      if (!dir || !dir.isDirectory()) { if (dir) dir.close(); continue; }
    }
    File c = dir.openNextFile();
    if (!c) { dir.close(); continue; }
    String n = baseName(c.name()), p = (cur == "/" ? "" : cur) + "/" + n;
    bool isDir = c.isDirectory();
    uint32_t size = isDir ? 0 : c.size(), mt = isDir ? 0 : (uint32_t)c.getLastWrite();
    c.close();
    if (!n.length() || n[0] == '.' || n.indexOf('\t') >= 0 || n.indexOf('\n') >= 0) continue;
    if (isDir) { if (todo.size() < 4000 && seesOf(a, 0, p)) todo.push_back(p); continue; }
    if (!song(p) || !size) continue;
    uint8_t lv = permOf(a, 0, p);
    if (lv < P_READ) continue;
    String tags;                                         // what the phone read in it, if it did
    bool cover = false;
    File t = SD.open(tagPath(gal::keyOf(p, size, mt)), "r");
    if (t) {
      tags = t.readStringUntil('\n');
      cover = t.available() > 100;
      t.close();
      if (tags.length() > 1024) tags = "";
    }
    int tabs = 0;
    for (char ch : tags) if (ch == '\t') tabs++;
    if (tabs != 5) tags = "\t\t\t\t\t";
    out.printf("%lu\t%lu\t%d\t%d\t%d\t", (unsigned long)size, (unsigned long)mt, lv >= P_WRITE ? 1 : 0, tabs == 5 ? 1 : 0, cover ? 1 : 0);
    out.print(tags);
    out.print('\t');
    out.print(p);
    out.print('\n');
    nFiles++;
  }
}

// ------------------------------------------------------------------ tags and covers
// POST /api/mus/tag (X-Args p, size): the tag line, '\n', then the cover JPEG or nothing
class TagPut : public RequestHandler {
  int code = 0;
  String msg, path;
  uint8_t *buf = nullptr;
  uint32_t size = 0, got = 0;
  bool started = false;
  void fail(int c, const String &m) { code = c; msg = m; free(buf); buf = nullptr; }
 public:
  bool canHandle(WebServer &, HTTPMethod m, const String &uri) override { return m == HTTP_POST && uri == "/api/mus/tag"; }
  bool canRaw(WebServer &s, const String &uri) override { return s.method() == HTTP_POST && uri == "/api/mus/tag"; }
  void raw(WebServer &, const String &, HTTPRaw &r) override {
    if (r.status == RAW_START) {
      started = true; code = 0; msg = ""; got = 0; free(buf); buf = nullptr;
      checkAuth();
      path = rawArg("p");
      size = strtoul(rawArg("size").c_str(), nullptr, 10);
      if (!sdOk || !safePath(path) || sysPath(path) || !song(path)) return fail(400, "Bad path");
      if (permFor(0, path) < P_READ) return fail(authAcc ? 403 : 401, "Not yours to hear");
      if (size < 6 || size > TAGMAX) return fail(413, "Bad tags");
      buf = (uint8_t *)malloc(size);
      if (!buf) return fail(503, "Busy: try again");
    } else if (r.status == RAW_WRITE) {
      if (code) return;
      if (got + r.currentSize > size) return fail(400, "More data than announced");
      memcpy(buf + got, r.buf, r.currentSize);
      got += r.currentSize;
    } else if (r.status == RAW_END) {
      if (code) return;
      if (got != size) return fail(400, "Less data than announced");
      uint32_t nl = 0, tabs = 0;
      while (nl < size && nl <= 1024 && buf[nl] != '\n') { if (buf[nl] == '\t') tabs++; else if (buf[nl] < 32) break; nl++; }
      if (nl >= size || buf[nl] != '\n' || tabs != 5) return fail(400, "Bad tags");
      uint32_t img = size - nl - 1;
      if (img && (img < 100 || buf[nl + 1] != 0xFF || buf[nl + 2] != 0xD8)) return fail(400, "The cover is not a JPEG");
      File f = SD.open(path, "r");
      if (!f || f.isDirectory()) { if (f) f.close(); return fail(404, "Not found"); }
      String key = gal::keyOf(path, f.size(), (uint32_t)f.getLastWrite());
      f.close();
      String tp = tagPath(key), tmp = tp + ".new";
      mkdirs(SD, tp.substring(0, tp.lastIndexOf('/')));
      File o = SD.open(tmp, "w");
      bool ok = o && o.write(buf, size) == size;
      if (o) o.close();
      free(buf); buf = nullptr;
      if (!ok) { SD.remove(tmp); return fail(507, "Can't write on the microSD"); }
      SD.remove(tp);
      if (!SD.rename(tmp, tp)) { SD.remove(tmp); return fail(507, "Can't write on the microSD"); }
      msg = "ok";
    } else fail(400, "Connection dropped");
  }
  bool handle(WebServer &s, HTTPMethod, const String &) override {
    s.send(!started ? 400 : code ? code : 200, "text/plain", !started ? String("No data") : msg);
    started = false;
    free(buf); buf = nullptr;
    return true;
  }
};
static void sendCover() {
  String p = server.arg("p");
  if (!sdOk || !safePath(p) || sysPath(p)) { server.send(400, "text/plain", "Bad path"); return; }
  if (!needPath(0, p, P_READ)) return;
  File f = SD.open(p, "r");
  if (!f || f.isDirectory()) { if (f) f.close(); server.send(404, "text/plain", "Not found"); return; }
  String key = gal::keyOf(p, f.size(), (uint32_t)f.getLastWrite());
  f.close();
  File t = SD.open(tagPath(key), "r");
  if (t) t.readStringUntil('\n');
  if (!t || t.available() < 100) { if (t) t.close(); server.send(404, "text/plain", "No cover"); return; }
  uint32_t n = t.available();
  server.sendHeader("Cache-Control", "private, max-age=2592000");   // the URL has the file's size and date
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.setContentLength(n);
  server.send(200, "image/jpeg", "");
  uint8_t b[1460];
  auto &cl = server.client();
  while (n && cl.connected()) {
    int k = t.read(b, min((uint32_t)sizeof b, n));
    if (k <= 0) break;
    cl.write(b, k);
    n -= k;
  }
  t.close();
}

// ------------------------------------------------------------------ playlists
static void sendLists() {   // without the songs this account may not hear any more
  File f = SD.open(userFile(me(), ".pl"), "r");
  String o;
  while (f && f.available() && o.length() < PLMAX) {
    String l = f.readStringUntil('\n');
    if (l.startsWith("P\t")) { String p = l.substring(2); if (!safePath(p) || sysPath(p) || permFor(0, p) < P_READ) continue; }
    else if (!l.startsWith("A\t")) continue;
    o += l + "\n";
  }
  if (f) f.close();
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/plain; charset=utf-8", o);
}
static void saveLists() {
  const String &b = server.arg("plain");
  if (b.length() > PLMAX) { server.send(413, "text/plain", "Too many playlists"); return; }
  int st = 0;
  while (st < (int)b.length()) {
    int e = b.indexOf('\n', st);
    if (e < 0) e = b.length();
    String l = b.substring(st, e);
    st = e + 1;
    if (!l.length()) continue;
    if (!(l.startsWith("A\t") && l.indexOf('\t', 2) > 2) && !(l.startsWith("P\t") && safePath(l.substring(2)))) {
      server.send(400, "text/plain", "Bad playlist"); return;
    }
  }
  mkdirs(SD, DIR);
  String fp = userFile(me(), ".pl"), tmp = fp + ".new";
  File f = SD.open(tmp, "w");
  size_t w = f ? f.print(b) : 0;
  if (f) f.close();
  if (w != b.length()) { SD.remove(tmp); server.send(507, "text/plain", "Can't write on the microSD"); return; }
  SD.remove(fp);
  if (!SD.rename(tmp, fp)) { server.send(507, "text/plain", "Can't write on the microSD"); return; }
  server.send(200, "text/plain", "Saved");
}

// ------------------------------------------------------------------ the BOOT button
static String cmd;              // for the page that plays: "toggle", "next"
static uint32_t cmdAt = 0;
static void push(const char *c) { cmd = c; cmdAt = millis(); }
static String takeCmd() {       // given back in the answer to /api/phone
  if (!cmd.length() || millis() - cmdAt > 8000) { cmd = ""; return ""; }
  String c = cmd;
  cmd = "";
  return c;
}

#include "music_html.h"

static void routes() {
  aud::routes();
  server.addHandler(new TagPut());
  server.on("/music", [] { trackClient(); sendGz("text/html", MUSIC_PAGE_GZ, MUSIC_PAGE_GZ_LEN); });
  server.on("/api/mus/scan", HTTP_POST, [] {
    if (!need(P_READ)) return;
    if (!sdOk) { server.send(409, "text/plain", "No microSD in the board"); return; }
    if (run && user != me() && millis() - lastAsk < 60000) { server.send(409, "text/plain", "Busy with someone else's music: a minute"); return; }
    if (run && user == me()) { lastAsk = millis(); server.send(200, "text/plain", "Looking..."); return; }
    start();
    server.send(run ? 200 : 507, "text/plain", run ? "Looking..." : "Can't write on the card");
  });
  server.on("/api/mus/state", HTTP_GET, [] {
    if (!need(P_READ)) return;
    bool mine = run && user == me();
    if (mine) lastAsk = millis();
    File f = sdOk ? SD.open(userFile(me(), ".tsv"), "r") : File();
    uint32_t at = f ? (uint32_t)f.getLastWrite() : 0;
    bool has = !!f;
    if (f) f.close();
    server.send(200, "application/json", "{\"run\":" + String(mine ? 1 : 0) + ",\"busy\":" + String(run && !mine ? 1 : 0) + ",\"files\":" +
                String(mine ? nFiles : 0) + ",\"has\":" + String(has ? 1 : 0) + ",\"at\":" + String(at) + "}");
  });
  server.on("/api/mus/list", HTTP_GET, [] {
    if (!need(P_READ)) return;
    File f = sdOk ? SD.open(userFile(me(), ".tsv"), "r") : File();
    if (!f) { server.send(404, "text/plain", "Not looked yet"); return; }
    server.sendHeader("Cache-Control", "no-store");
    server.streamFile(f, "text/plain; charset=utf-8");
    f.close();
  });
  server.on("/api/mus/cover", HTTP_GET, [] { if (!need(P_READ)) return; sendCover(); });
  server.on("/api/mus/lists", HTTP_GET, [] { if (!need(P_READ)) return; sendLists(); });
  server.on("/api/mus/lists", HTTP_POST, [] { if (!need(P_READ)) return; saveLists(); });
}

}  // namespace mus
