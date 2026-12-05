// "Gallery", part of the NAS (it runs together with it, like Share and Space):
// the photos and videos of the microSD by month, with thumbnails, and albums.
//
//  - The board walks the card a little at every loop (the NAS keeps answering) and
//    lists the pictures and videos the account may see (its folder rules; never the
//    hidden /.sys) in /.sys/gallery/<account>.tsv: kept, so the gallery opens at once
//    next time while a new walk runs behind.
//  - The thumbnails are made by the phone, once, for everybody: most photos carry a
//    small one in their EXIF (the phone reads only their first 64 KB), otherwise it
//    decodes the picture (or a frame of the video). It sends it back with the date the
//    photo was taken; the board keeps it in /.sys/thumbs/<xx>/<key>.qt
//    (4 bytes: that date, big-endian; then the JPEG). key = FNV-1a 64 of
//    "path|size|mtime": a changed file gets a new thumbnail.
//  - Albums: each account its own, in /.sys/gallery/<account>.alb, lines
//    "A\t<id>\t<name>" and "P\t<path>" under them. Given back without what the
//    account may not read any more.
// Included by proc_nas.h, before the NAS process.
#pragma once

namespace gal {

static const char *DIR = "/.sys/gallery", *THUMBS = "/.sys/thumbs";
static const uint32_t THUMBMAX = 120 * 1024, ALBMAX = 128 * 1024;

static uint64_t fnv64(const String &s) {
  uint64_t h = 0xcbf29ce484222325ULL;
  for (uint8_t c : s) { h ^= c; h *= 0x100000001b3ULL; }
  return h;
}
static String hex64(uint64_t v) { char b[17]; snprintf(b, sizeof b, "%016llx", (unsigned long long)v); return b; }
static String me() { return authAcc ? authAcc->name : String("*"); }
static String userFile(const String &u, const char *ext) { return String(DIR) + "/" + hex64(fnv64("u:" + u)).substring(0, 12) + ext; }
static String keyOf(const String &p, uint32_t size, uint32_t mt) { return hex64(fnv64(p + "|" + String(size) + "|" + String(mt))); }
static String thumbPath(const String &key) { return String(THUMBS) + "/" + key.substring(0, 2) + "/" + key + ".qt"; }
static bool media(const String &p) {
  static const char *E[] = {"jpg", "jpeg", "png", "webp", "gif", "heic", "heif", "bmp", "mp4", "mov", "m4v", "webm", "3gp", "mkv", "avi"};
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
  if (!run) return;
  if (millis() - lastAsk > 600000) { finish(false); return; }   // nobody looks any more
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
    if (!media(p) || !size) continue;
    uint8_t lv = permOf(a, 0, p);
    if (lv < P_READ) continue;
    uint32_t shot = 0;                                   // the date in its thumbnail, if there is one
    File t = SD.open(thumbPath(keyOf(p, size, mt)), "r");
    if (t) { uint8_t b[4]; if (t.read(b, 4) == 4) shot = ((uint32_t)b[0] << 24) | (b[1] << 16) | (b[2] << 8) | b[3]; t.close(); }
    out.printf("%lu\t%lu\t%lu\t%d\t", (unsigned long)size, (unsigned long)mt, (unsigned long)shot, lv >= P_WRITE ? 1 : 0);
    out.print(p);
    out.print('\n');
    nFiles++;
  }
}

// ------------------------------------------------------------------ thumbnails
// POST /api/gal/thumb?p=<photo>&d=<date taken>, the JPEG as the body
class ThumbPut : public RequestHandler {
  int code = 0;
  String msg, path;
  uint8_t *buf = nullptr;
  uint32_t size = 0, got = 0, shot = 0;
  bool started = false;
  void fail(int c, const String &m) { code = c; msg = m; free(buf); buf = nullptr; }
 public:
  bool canHandle(WebServer &, HTTPMethod m, const String &uri) override { return m == HTTP_POST && uri == "/api/gal/thumb"; }
  bool canRaw(WebServer &s, const String &uri) override { return s.method() == HTTP_POST && uri == "/api/gal/thumb"; }
  void raw(WebServer &s, const String &, HTTPRaw &r) override {
    if (r.status == RAW_START) {
      started = true; code = 0; msg = ""; got = 0; free(buf); buf = nullptr;
      checkAuth();
      path = rawArg("p");
      size = strtoul(rawArg("size").c_str(), nullptr, 10);
      shot = strtoul(rawArg("d").c_str(), nullptr, 10);
      if (!sdOk || !safePath(path) || sysPath(path) || !media(path)) return fail(400, "Bad path");
      if (permFor(0, path) < P_READ) return fail(authAcc ? 403 : 401, "Not yours to see");
      if (size < 100 || size > THUMBMAX) return fail(413, "Bad thumbnail");
      buf = (uint8_t *)malloc(size);
      if (!buf) return fail(503, "Busy: try again");
    } else if (r.status == RAW_WRITE) {
      if (code) return;
      if (got + r.currentSize > size) return fail(400, "More data than announced");
      memcpy(buf + got, r.buf, r.currentSize);
      got += r.currentSize;
    } else if (r.status == RAW_END) {
      if (code) return;
      if (got != size || buf[0] != 0xFF || buf[1] != 0xD8) return fail(400, "Not a JPEG");
      File f = SD.open(path, "r");
      if (!f || f.isDirectory()) { if (f) f.close(); return fail(404, "Not found"); }
      String key = keyOf(path, f.size(), (uint32_t)f.getLastWrite());
      f.close();
      String tp = thumbPath(key), tmp = tp + ".new";
      mkdirs(SD, tp.substring(0, tp.lastIndexOf('/')));
      File o = SD.open(tmp, "w");
      uint8_t h[4] = {(uint8_t)(shot >> 24), (uint8_t)(shot >> 16), (uint8_t)(shot >> 8), (uint8_t)shot};
      bool ok = o && o.write(h, 4) == 4 && o.write(buf, size) == size;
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
static void sendThumb() {
  String p = server.arg("p");
  if (!sdOk || !safePath(p) || sysPath(p)) { server.send(400, "text/plain", "Bad path"); return; }
  if (!needPath(0, p, P_READ)) return;
  File f = SD.open(p, "r");
  if (!f || f.isDirectory()) { if (f) f.close(); server.send(404, "text/plain", "Not found"); return; }
  String key = keyOf(p, f.size(), (uint32_t)f.getLastWrite());
  f.close();
  File t = SD.open(thumbPath(key), "r");
  if (!t || t.size() <= 4) { if (t) t.close(); server.send(404, "text/plain", "No thumbnail yet"); return; }
  uint32_t n = t.size() - 4;
  t.seek(4);
  server.sendHeader("Cache-Control", "private, max-age=2592000");   // the URL has the file's size and date: a new file, a new URL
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

// ------------------------------------------------------------------ albums
static void sendAlbums() {   // without the photos this account may not read any more
  File f = SD.open(userFile(me(), ".alb"), "r");
  String o;
  while (f && f.available() && o.length() < ALBMAX) {
    String l = f.readStringUntil('\n');
    if (l.startsWith("P\t")) { String p = l.substring(2); if (!safePath(p) || sysPath(p) || permFor(0, p) < P_READ) continue; }
    else if (!l.startsWith("A\t")) continue;
    o += l + "\n";
  }
  if (f) f.close();
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/plain; charset=utf-8", o);
}
static void saveAlbums() {
  const String &b = server.arg("plain");
  if (b.length() > ALBMAX) { server.send(413, "text/plain", "Too many albums"); return; }
  // only "A\t<id>\t<name>" and "P\t<path>" lines
  int st = 0;
  while (st < (int)b.length()) {
    int e = b.indexOf('\n', st);
    if (e < 0) e = b.length();
    String l = b.substring(st, e);
    st = e + 1;
    if (!l.length()) continue;
    if (!(l.startsWith("A\t") && l.indexOf('\t', 2) > 2) && !(l.startsWith("P\t") && safePath(l.substring(2)))) {
      server.send(400, "text/plain", "Bad album list"); return;
    }
  }
  mkdirs(SD, DIR);
  String fp = userFile(me(), ".alb"), tmp = fp + ".new";
  File f = SD.open(tmp, "w");
  size_t w = f ? f.print(b) : 0;
  if (f) f.close();
  if (w != b.length()) { SD.remove(tmp); server.send(507, "text/plain", "Can't write on the microSD"); return; }
  SD.remove(fp);
  if (!SD.rename(tmp, fp)) { server.send(507, "text/plain", "Can't write on the microSD"); return; }
  server.send(200, "text/plain", "Saved");
}

#include "gallery_html.h"

static void routes() {
  server.addHandler(new ThumbPut());
  server.on("/gallery", [] { trackClient(); sendGz("text/html", GALLERY_PAGE_GZ, GALLERY_PAGE_GZ_LEN); });
  server.on("/api/gal/scan", HTTP_POST, [] {
    if (!need(P_READ)) return;
    if (!sdOk) { server.send(409, "text/plain", "No microSD in the board"); return; }
    if (run && user != me() && millis() - lastAsk < 60000) { server.send(409, "text/plain", "Busy with someone else's gallery: a minute"); return; }
    if (run && user == me()) { lastAsk = millis(); server.send(200, "text/plain", "Looking..."); return; }
    start();
    server.send(run ? 200 : 507, "text/plain", run ? "Looking..." : "Can't write on the card");
  });
  server.on("/api/gal/state", HTTP_GET, [] {
    if (!need(P_READ)) return;
    bool mine = run && user == me();
    if (mine) lastAsk = millis();
    File f = sdOk ? SD.open(userFile(me(), ".tsv"), "r") : File();
    uint32_t at = f ? (uint32_t)f.getLastWrite() : 0;
    bool has = !!f;
    if (f) f.close();
    server.send(200, "application/json", "{\"run\":" + String(mine ? 1 : 0) + ",\"busy\":" + String(run && !mine ? 1 : 0) + ",\"files\":" +
                String(mine ? nFiles : 0) + ",\"has\":" + String(has ? 1 : 0) + ",\"at\":" + String(at) + ",\"lcd\":" + String(hasScreen ? 1 : 0) + "}");
  });
  server.on("/api/gal/list", HTTP_GET, [] {
    if (!need(P_READ)) return;
    File f = sdOk ? SD.open(userFile(me(), ".tsv"), "r") : File();
    if (!f) { server.send(404, "text/plain", "Not looked yet"); return; }
    server.sendHeader("Cache-Control", "no-store");
    server.streamFile(f, "text/plain; charset=utf-8");
    f.close();
  });
  server.on("/api/gal/thumb", HTTP_GET, [] { if (!need(P_READ)) return; sendThumb(); });
  server.on("/api/gal/albums", HTTP_GET, [] { if (!need(P_READ)) return; sendAlbums(); });
  server.on("/api/gal/albums", HTTP_POST, [] { if (!need(P_READ)) return; saveAlbums(); });
}

}  // namespace gal
