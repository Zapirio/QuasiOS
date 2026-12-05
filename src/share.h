// "Share", part of the NAS (it runs together with it, like QuasiPets):
//
//  1. The board: a clipboard shared by the devices on the QuasiPC. Paste a text, a
//     link or a small file on the phone, take it on the computer (or the other way).
//     Everyone who can edit files sees it. In /.sys/clip/ (index.txt + one file per
//     item); an item goes away by itself after 7 days, at most 60 items.
//  2. Links for guests: from the NAS (an item's menu > Share link) a file or a folder
//     gets a link that needs no account, read only, that stops working after 1 hour,
//     1 day or 7 days. Its QR code appears on the board's screen: whoever stands
//     next to it scans it. The link reads with the rights of who made it, as they
//     are now (a removed account or permission stops it). In /.sys/shares.txt.
//  3. The Wi-Fi QR (master only): the network the board is on, on its screen, so a
//     guest joins with the camera, without typing the password.
// QR codes: ESP-IDF's qrcode component; also as SVG for the phone (no screen, or to
// show it on the phone). The share URLs are upper case (HTTP://IP/S/TOKEN) so the
// QR uses the alphanumeric mode: fewer, bigger squares on the small screen.
// Included by proc_nas.h, before the NAS process (it uses its file helpers).
#pragma once
#include <qrcode.h>

namespace shr {

static const char *CLIP = "/.sys/clip", *CLIPIX = "/.sys/clip/index.txt", *SHARES = "/.sys/shares.txt";
static const int CLIPMAX = 60, SHAREMAX = 30;
static const uint32_t TEXTMAX = 65536, FILEMAX = 25u << 20, KEEP_S = 7 * 86400;

static fs::FS &cfs() { return appFS(); }   // the microSD if there is one
static String clean(String s, int max) {   // one field of an index line
  s.replace("\t", " "); s.replace("\n", " "); s.replace("\r", " ");
  return s.substring(0, max);
}
static String htmlEsc(const String &s) {
  String o;
  for (char c : s) {
    if (c == '&') o += "&amp;"; else if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;"; else if (c == '\'') o += "&#39;"; else o += c;
  }
  return o;
}
static String asciiName(const String &n) {   // for filename="..."
  String o;
  for (uint8_t c : n) o += (c >= 32 && c < 127 && c != '"' && c != '\\') ? (char)c : '_';
  return o;
}
static String rnd(int n, const char *abc, int len) {
  String s;
  for (int i = 0; i < n; i++) s += abc[esp_random() % len];
  return s;
}
static String field(const String &l, int i) {   // the i-th tab-separated field
  int a = 0;
  for (int k = 0; k < i; k++) { a = l.indexOf('\t', a); if (a < 0) return ""; a++; }
  int b = l.indexOf('\t', a);
  return l.substring(a, b < 0 ? l.length() : b);
}
static std::vector<String> readLines(const char *path) {
  std::vector<String> v;
  File f = appCanSave() ? cfs().open(path, "r") : File();
  while (f && f.available() && v.size() < 200) { String l = f.readStringUntil('\n'); if (l.length()) v.push_back(l); }
  if (f) f.close();
  return v;
}
static bool writeLines(const char *path, const std::vector<String> &v) {
  String tmp = String(path) + ".new";
  File f = cfs().open(tmp, "w");
  if (!f) return false;
  for (auto &l : v) f.print(l + "\n");
  f.close();
  cfs().remove(path);
  return cfs().rename(tmp, path);
}
static uint32_t nowS() { return clockValid() ? (uint32_t)time(nullptr) : 0; }
static String who() { return authAcc ? authAcc->name : String("*"); }

// ------------------------------------------------------------------ QR codes
static String qrSvgOut;
static int qrScale = 0;
static String qrL[3];
static void qrToSvg(esp_qrcode_handle_t q) {
  int n = esp_qrcode_get_size(q), m = n + 8;
  String &o = qrSvgOut;
  o = "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 " + String(m) + " " + String(m) +
      "\" shape-rendering=\"crispEdges\"><rect width=\"100%\" height=\"100%\" fill=\"#fff\"/><path d=\"";
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++)
      if (esp_qrcode_get_module(q, x, y)) o += "M" + String(x + 4) + " " + String(y + 4) + "h1v1h-1z";
  o += "\"/></svg>";
}
static bool qrRun(void (*fn)(esp_qrcode_handle_t), const String &text) {
  esp_qrcode_config_t c = ESP_QRCODE_CONFIG_DEFAULT();
  c.display_func = fn;
  c.max_qrcode_version = 12;
  c.qrcode_ecc_level = ESP_QRCODE_ECC_LOW;
  return esp_qrcode_generate(&c, text.c_str()) == ESP_OK;
}
static void sendSvg(const String &text) {
  qrSvgOut = "";
  if (!qrRun(qrToSvg, text) || !qrSvgOut.length()) { server.send(500, "text/plain", "Can't make the QR code"); return; }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "image/svg+xml", qrSvgOut);
  qrSvgOut = "";
}
// On the board: the QR on a white square at the left (or on top of a tall screen), three
// lines of text beside it. Drawn inside the encoder's callback (its buffer lives only there).
static void qrToLcd(esp_qrcode_handle_t q) {
  int n = esp_qrcode_get_size(q), k = K();
  bool side = W >= H + 40;
  int room = side ? H : min(W, H - 30 * k);
  int s = (room - 2) / (n + 2);
  qrScale = s;
  if (s < 2) return;                                 // squares of 1 pixel: no phone reads that
  int sq = (n + 2) * s, x0 = side ? 1 : (W - sq) / 2, y0 = side ? (H - sq) / 2 : 1;
  gfx->fillScreen(RGB565_BLACK);
  gfx->fillRect(x0, y0, sq, sq, RGB565_WHITE);
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++)
      if (esp_qrcode_get_module(q, x, y)) gfx->fillRect(x0 + (x + 1) * s, y0 + (y + 1) * s, s, s, RGB565_BLACK);
  int tx = side ? x0 + sq + 4 : 2, ty = side ? 2 : y0 + sq + 3, tw = W - tx - 1;
  for (int i = 0; i < 3; i++) {
    String t = lcdStr(qrL[i]);
    int sz = i == 0 ? fitSize(t, tw, 2 * k) : k;
    if ((int)t.length() * 6 * sz > tw) t = t.substring(0, max(1, tw / (6 * sz)));
    lcdText(t, tx, ty, sz, sz, i == 0 ? C_HI : i == 1 ? C_FG : C_MID, RGB565_BLACK);
    ty += 8 * sz + 3 * k;
    if (!side && ty > H - 8 * k) break;
  }
}
static String lcdQr;              // what the screen shows ("" = nothing)
static uint32_t lcdUntil = 0;
static bool onScreen() { return lcdQr.length() && mode == M_INFO && !curPath.length(); }
static void redraw() { if (onScreen()) qrRun(qrToLcd, lcdQr); }
// Shows `text` as a QR on the board for `secs`. "" if done, else why not.
static String showQr(const String &text, const String &l1, const String &l2, const String &l3, uint32_t secs) {
  if (!hasScreen) return "this board has no screen";
  if (einkMode) return "the e-paper screen can't show it";
  qrL[0] = l1; qrL[1] = l2; qrL[2] = l3;
  stopVideo();
  if (animCv) { animEnd(); dashPage = 0; }
  mode = M_INFO;
  curPath = "";
  setScreen(true);
  qrScale = 0;
  if (!qrRun(qrToLcd, text) || qrScale < 2) { lcdQr = ""; goHome(); return "too long for the board's screen"; }
  lcdQr = text;
  lcdUntil = millis() + secs * 1000;
  return "";
}
static void tick() {
  if (!lcdQr.length()) return;
  if (!onScreen()) { lcdQr = ""; return; }           // something else took the screen (BOOT, a file...)
  screenKeep();                                       // a QR stays readable
  if ((int32_t)(millis() - lcdUntil) > 0) { lcdQr = ""; goHome(); }
}

// ------------------------------------------------------------------ 1. the board (clipboard)
// index line: id \t time \t user \t kind (t|f) \t size \t name
static bool clipUser() { return need(P_WRITE); }
static void clipPurge(std::vector<String> &v) {
  uint32_t now = nowS();
  bool cut = false;
  for (size_t i = 0; i < v.size();) {
    uint32_t t = strtoul(field(v[i], 1).c_str(), nullptr, 10);
    if (v.size() > (size_t)CLIPMAX || (now && t && now - t > KEEP_S)) { cfs().remove(String(CLIP) + "/" + field(v[i], 0)); v.erase(v.begin() + i); cut = true; }
    else i++;
  }
  if (cut) writeLines(CLIPIX, v);
}
static int clipFind(const std::vector<String> &v, const String &id) {
  for (size_t i = 0; i < v.size(); i++) if (field(v[i], 0) == id) return i;
  return -1;
}
static bool okId(const String &id) {
  if (id.length() != 8) return false;
  for (char c : id) if (!isxdigit((unsigned char)c)) return false;
  return true;
}
static String clipAdd(char kind, uint32_t size, const String &name, const String &id) {   // the newest first
  std::vector<String> v = readLines(CLIPIX);
  v.insert(v.begin(), id + "\t" + String(nowS()) + "\t" + clean(who(), 32) + "\t" + kind + "\t" + String(size) + "\t" + clean(name, 120));
  clipPurge(v);
  return writeLines(CLIPIX, v) ? "" : "Can't write on the microSD";
}
// A file onto the board: the raw body, straight to the card.
class ClipPut : public RequestHandler {
  int code = 0;
  String msg, id, tmp, name;
  File out;
  uint32_t size = 0, got = 0;
  bool started = false;
  void fail(int c, const String &m) { code = c; msg = m; if (out) out.close(); if (tmp.length()) cfs().remove(tmp); tmp = ""; }
 public:
  bool canHandle(WebServer &, HTTPMethod m, const String &uri) override { return m == HTTP_POST && uri == "/api/clip/put"; }
  bool canRaw(WebServer &s, const String &uri) override { return s.method() == HTTP_POST && uri == "/api/clip/put"; }
  void raw(WebServer &s, const String &, HTTPRaw &r) override {
    if (r.status == RAW_START) {
      started = true; code = 0; msg = ""; tmp = ""; got = 0;
      checkAuth();
      trackClient(true);
      if (baseLevel() < P_WRITE) return fail(authAcc ? 403 : 401, "Log in to use the board");
      if (!sdOk) return fail(507, "No microSD in the board");
      name = rawArg("n");
      size = strtoul(rawArg("size").c_str(), nullptr, 10);
      if (!name.length() || name.length() > 120) return fail(400, "Bad file name");
      if (size > FILEMAX) return fail(413, "Too big for the board: at most 25 MB (use the Files for big ones)");
      if (!storeRoom(0, size)) return fail(507, roomMsg(size));
      mkdirs(cfs(), CLIP);
      id = rnd(8, "0123456789abcdef", 16);
      tmp = String(CLIP) + "/.up-" + id;
      out = cfs().open(tmp, "w");
      if (!out) return fail(507, "Can't write on the microSD");
    } else if (r.status == RAW_WRITE) {
      if (code) return;
      if (got + r.currentSize > size) return fail(400, "More data than announced");
      if (out.write(r.buf, r.currentSize) != r.currentSize) return fail(507, "The microSD is full");
      got += r.currentSize;
    } else if (r.status == RAW_END) {
      if (code) return;
      out.close();
      if (got != size) return fail(400, "The file arrived incomplete");
      if (!cfs().rename(tmp, String(CLIP) + "/" + id)) return fail(507, "Can't save the file");
      tmp = "";
      String e = clipAdd('f', size, name, id);
      if (e.length()) { cfs().remove(String(CLIP) + "/" + id); return fail(507, e); }
      storeChanged();
      msg = "On the board";
    } else fail(400, "Connection dropped");
  }
  bool handle(WebServer &s, HTTPMethod, const String &) override {
    s.send(!started ? 400 : code ? code : 200, "text/plain", !started ? String("No data") : msg);
    started = false;
    return true;
  }
};

// ------------------------------------------------------------------ 2. links for guests
// line: token \t expires (unix s) \t store \t user \t path
struct Share { String t, user, path; uint32_t exp; int s; };
static std::vector<Share> loadShares() {
  std::vector<Share> v;
  uint32_t now = nowS();
  bool cut = false;
  for (auto &l : readLines(SHARES)) {
    Share x{field(l, 0), field(l, 3), field(l, 4), (uint32_t)strtoul(field(l, 1).c_str(), nullptr, 10), (int)field(l, 2).toInt()};
    if (now && x.exp <= now) { cut = true; continue; }   // expired: gone
    v.push_back(x);
  }
  if (cut) {
    std::vector<String> o;
    for (auto &x : v) o.push_back(x.t + "\t" + String(x.exp) + "\t" + String(x.s) + "\t" + x.user + "\t" + x.path);
    writeLines(SHARES, o);
  }
  return v;
}
static bool saveShares(const std::vector<Share> &v) {
  std::vector<String> o;
  for (auto &x : v) o.push_back(x.t + "\t" + String(x.exp) + "\t" + String(x.s) + "\t" + x.user + "\t" + x.path);
  return writeLines(SHARES, o);
}
static String baseUrl() { return "HTTP://" + server.client().localIP().toString(); }   // where this phone reached the board
static String shareUrl(const Share &x) { return baseUrl() + "/S/" + x.t; }
static bool mine(const Share &x) { return isMasterReq() || x.user == who(); }
static String until(uint32_t exp) {
  time_t t = exp;
  struct tm tmv;
  localtime_r(&t, &tmv);
  char b[24];
  strftime(b, sizeof b, "%d %b %H:%M", &tmv);
  return b;
}
static bool showShare(const Share &x) {
  String n = x.path == "/" ? String("/") : baseName(x.path);
  return showQr(shareUrl(x), "SCAN ME", n, "until " + until(x.exp), 300) == "";
}
static String pathUrl(const String &rel) {   // each part of a path, %-encoded
  String o;
  int a = 0;
  while (a <= (int)rel.length()) {
    int b = rel.indexOf('/', a);
    if (b < 0) b = rel.length();
    if (b > a) o += "/" + urlEnc(rel.substring(a, b));
    a = b + 1;
  }
  return o;
}
static String pctDecode(const String &s) {   // %xx only ("+" stays a "+" in a path)
  String o;
  for (int i = 0; i < (int)s.length(); i++) {
    if (s[i] == '%' && i + 2 < (int)s.length() && isxdigit((unsigned char)s[i + 1]) && isxdigit((unsigned char)s[i + 2])) {
      o += (char)strtol(s.substring(i + 1, i + 3).c_str(), nullptr, 16);
      i += 2;
    } else o += s[i];
  }
  return o;
}
static const char *GUEST_CSS =
    "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><style>"
    "body{font:16px system-ui,sans-serif;background:#0d0d0d;color:#eee;margin:0;padding:16px;max-width:720px;margin:auto}"
    "h1{font-size:1.2em;color:#00ff41;word-break:break-word}a{color:#eee;text-decoration:none}.r{display:flex;justify-content:space-between;gap:10px;"
    "padding:13px 6px;border-bottom:1px solid #2a2a2a}.r:hover{background:#1a1a1a}.s{color:#888;white-space:nowrap}"
    ".b{display:inline-block;background:#00ff41;color:#000;padding:10px 16px;border-radius:10px;font-weight:600;margin:6px 0 14px}"
    ".m{color:#888;font-size:.85em}</style>";
// The guests' side: /S/<token>[/a folder or file inside]
class GuestHandler : public RequestHandler {
  static bool mineUri(const String &uri) { return uri.startsWith("/S/") || uri.startsWith("/s/"); }
  static void page(int code, const String &title, const String &body) {
    server.sendHeader("Cache-Control", "no-store");
    server.sendHeader("Content-Security-Policy", "default-src 'none'; style-src 'unsafe-inline'");
    server.send(code, "text/html; charset=utf-8", "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\"><title>" + htmlEsc(title) +
                "</title>" + GUEST_CSS + "</head><body>" + body + "</body></html>");
  }
 public:
  bool canHandle(WebServer &, HTTPMethod m, const String &uri) override { return (m == HTTP_GET || m == HTTP_HEAD) && mineUri(uri); }
  bool handle(WebServer &s, HTTPMethod m, const String &uri) override {
    trackClient();
    String rest = uri.substring(3);
    int sl = rest.indexOf('/');
    String tok = sl < 0 ? rest : rest.substring(0, sl), rel = sl < 0 ? String("") : pctDecode(rest.substring(sl + 1));
    tok.toUpperCase();
    while (rel.endsWith("/")) rel.remove(rel.length() - 1);
    const char *gone = "<h1>This link doesn't work</h1><p>It has expired or it was stopped. Ask whoever gave it to you for a new one.</p>";
    if (tok.length() != 10 || !appCanSave()) { page(404, "QuasiPC", gone); return true; }
    if (!clockValid()) { page(503, "QuasiPC", "<h1>One moment</h1><p>The QuasiPC has just restarted and doesn't know the time yet: try again shortly.</p>"); return true; }
    Share x;
    bool found = false;
    for (auto &y : loadShares()) if (y.t == tok) { x = y; found = true; break; }
    Account *a = !found ? nullptr : x.user == "*" ? &guest : findAccount(x.user);
    fs::FS *fsys = found ? store(x.s) : nullptr;
    if (!found || !a || !fsys) { page(404, "QuasiPC", gone); return true; }
    if (rel.indexOf("..") >= 0 || rel.indexOf("//") >= 0 || rel.startsWith(".") || rel.indexOf("/.") >= 0) { page(400, "QuasiPC", "<h1>Not here</h1>"); return true; }
    String full = rel.length() ? (x.path == "/" ? "" : x.path) + "/" + rel : x.path;
    // the rights of whoever made the link, as they are now
    authAcc = a == &guest ? nullptr : a;
    isolatedReq = false;
    if (sysPath(full) || !safePath(full) || permFor(x.s, full) < P_READ) { authAcc = nullptr; page(404, "QuasiPC", gone); return true; }
    File f = fsys->open(full);
    if (!f) { authAcc = nullptr; page(404, "QuasiPC", "<h1>Not found</h1>"); return true; }
    bool dir = f.isDirectory();
    f.close();
    String self = "/S/" + tok + pathUrl(rel);
    if (!dir) {                                       // a file: shown (never run: sandbox) or downloaded
      if (s.arg("dl") == "1") s.sendHeader("Content-Disposition", "attachment; filename=\"" + asciiName(baseName(full)) + "\"; filename*=UTF-8''" + urlEnc(baseName(full)));
      s.sendHeader("Content-Security-Policy", "sandbox");
      s.sendHeader("X-Content-Type-Options", "nosniff");
      s.sendHeader("Cache-Control", "no-store");
      streamPath(fsys, full, m == HTTP_HEAD);
      authAcc = nullptr;
      return true;
    }
    if (s.arg("zip") == "1") {                         // the whole folder
      std::vector<String> names{baseName(full)};
      String d = parentOf(full), zn = (full == "/" ? String("QuasiPC") : baseName(full)) + ".zip", ascii;
      for (uint8_t c : zn) ascii += (c >= 32 && c < 127 && c != '"' && c != '\\') ? (char)c : '_';
      if (full == "/") { authAcc = nullptr; page(400, "QuasiPC", "<h1>Too big</h1>"); return true; }
      zipSend(fsys, x.s, d, names, [&] {
        s.sendHeader("Content-Disposition", "attachment; filename=\"" + ascii + "\"");
        s.setContentLength(CONTENT_LENGTH_UNKNOWN);
        s.send(200, "application/zip", "");
      });
      authAcc = nullptr;
      return true;
    }
    // a folder: the list (folders first), each name a link
    std::vector<String> dirs, files;
    std::vector<uint32_t> sizes;
    File d = fsys->open(full);
    for (File c = d.openNextFile(); c && dirs.size() + files.size() < 500; c = d.openNextFile()) {
      String n = baseName(c.name()), cp = (full == "/" ? "" : full) + "/" + n;
      bool isDir = c.isDirectory();
      uint32_t sz = isDir ? 0 : c.size();
      c.close();
      if (n[0] == '.' || !canSee(x.s, cp)) continue;
      if (isDir) dirs.push_back(n);
      else if (permFor(x.s, cp) >= P_READ) { files.push_back(n); sizes.push_back(sz); }
    }
    d.close();
    authAcc = nullptr;
    String title = full == "/" ? String("QuasiPC") : baseName(full);
    String h = "<h1>&#128194; " + htmlEsc(title) + "</h1>";
    if (rel.length()) { int p = rel.lastIndexOf('/'); h += "<p><a href=\"/S/" + tok + pathUrl(p < 0 ? String("") : rel.substring(0, p)) + "\">&larr; back</a></p>"; }
    if (dirs.size() + files.size()) h += "<a class=\"b\" href=\"" + self + "?zip=1\">&#11015; Download everything (ZIP)</a>";
    for (auto &n : dirs) h += "<a class=\"r\" href=\"" + self + "/" + urlEnc(n) + "\"><span>&#128193; " + htmlEsc(n) + "</span><span class=\"s\">&rsaquo;</span></a>";
    for (size_t i = 0; i < files.size(); i++)
      h += "<div class=\"r\"><a href=\"" + self + "/" + urlEnc(files[i]) + "\">" + htmlEsc(files[i]) + "</a><span class=\"s\">" + fmtSize(sizes[i]) +
           " &middot; <a href=\"" + self + "/" + urlEnc(files[i]) + "?dl=1\">&#11015;</a></span></div>";
    if (!dirs.size() && !files.size()) h += "<p class=\"m\">Empty folder.</p>";
    h += "<p class=\"m\">Shared from a QuasiPC, read only, until " + htmlEsc(until(x.exp)) + ".</p>";
    page(200, title, h);
    return true;
  }
};

// ------------------------------------------------------------------ 3. the Wi-Fi QR
static String wifiEsc(const String &s) {   // \ ; , : " get a backslash in a Wi-Fi QR
  String o;
  for (char c : s) { if (strchr("\\;,:\"", c)) o += '\\'; o += c; }
  return o;
}
static String wifiNet(String &ssid) {   // the network the board is on, as a Wi-Fi QR
  String pass;
  if (netState == NET_STA) { ssid = staSsid; pass = staPass; } else { ssid = apSsid; pass = apPass; }
  return "WIFI:T:" + String(pass.length() ? "WPA" : "nopass") + ";S:" + wifiEsc(ssid) + ";P:" + wifiEsc(pass) + ";;";
}

// ------------------------------------------------------------------ the page and the API
#include "share_html.h"

static void routes() {
  server.addHandler(new ClipPut());
  server.addHandler(new GuestHandler());
  server.on("/share", [] { trackClient(); sendGz("text/html", SHARE_PAGE_GZ, SHARE_PAGE_GZ_LEN); });
  server.on("/api/clip", HTTP_GET, [] {
    if (!clipUser()) return;
    std::vector<String> v = readLines(CLIPIX);
    clipPurge(v);
    String j = "{\"scr\":" + String(hasScreen && !einkMode ? 1 : 0) + ",\"items\":[";
    for (size_t i = 0; i < v.size(); i++) {
      String id = field(v[i], 0), k = field(v[i], 3);
      uint32_t sz = strtoul(field(v[i], 4).c_str(), nullptr, 10);
      j += String(i ? "," : "") + "{\"id\":\"" + id + "\",\"t\":" + field(v[i], 1) + ",\"u\":\"" + jsonEsc(field(v[i], 2)) + "\",\"k\":\"" + k +
           "\",\"s\":" + String(sz) + ",\"n\":\"" + jsonEsc(field(v[i], 5)) + "\"";
      if (k == "t") {                                  // the text itself (up to 4 KB here; all of it with get)
        File f = cfs().open(String(CLIP) + "/" + id, "r");
        String t = f ? f.readString().substring(0, 4096) : String("");
        if (f) f.close();
        j += ",\"x\":\"" + jsonEsc(t) + "\"";
      }
      j += "}";
    }
    server.send(200, "application/json", j + "]}");
  });
  server.on("/api/clip/text", HTTP_POST, [] {
    if (!clipUser()) return;
    if (!appCanSave()) { server.send(507, "text/plain", "No microSD in the board"); return; }
    const String &t = server.arg("plain");
    if (!t.length()) { server.send(400, "text/plain", "Nothing to pin"); return; }
    if (t.length() > TEXTMAX) { server.send(413, "text/plain", "Too long: at most 64 KB of text"); return; }
    mkdirs(cfs(), CLIP);
    String id = rnd(8, "0123456789abcdef", 16);
    File f = cfs().open(String(CLIP) + "/" + id, "w");
    size_t w = f ? f.print(t) : 0;
    if (f) f.close();
    if (w != t.length()) { cfs().remove(String(CLIP) + "/" + id); server.send(507, "text/plain", "Can't write on the microSD"); return; }
    String first = t.substring(0, 60);
    String e = clipAdd('t', t.length(), first, id);
    if (e.length()) { server.send(507, "text/plain", e); return; }
    server.send(200, "text/plain", "On the board");
  });
  server.on("/api/clip/get", HTTP_GET, [] {
    if (!clipUser()) return;
    String id = server.arg("id");
    std::vector<String> v = readLines(CLIPIX);
    int i = okId(id) ? clipFind(v, id) : -1;
    if (i < 0) { server.send(404, "text/plain", "Not on the board any more"); return; }
    String p = String(CLIP) + "/" + id, n = field(v[i], 5);
    server.sendHeader("Content-Security-Policy", "sandbox");
    server.sendHeader("X-Content-Type-Options", "nosniff");
    server.sendHeader("Cache-Control", "no-store");
    if (field(v[i], 3) == "t") {
      File f = cfs().open(p, "r");
      if (!f) { server.send(404, "text/plain", "Not found"); return; }
      server.streamFile(f, "text/plain; charset=utf-8");
      f.close();
      return;
    }
    String ascii;
    for (uint8_t c : n) ascii += (c >= 32 && c < 127 && c != '"' && c != '\\') ? (char)c : '_';
    server.sendHeader("Content-Disposition", String(server.arg("dl") == "1" ? "attachment" : "inline") + "; filename=\"" + ascii + "\"; filename*=UTF-8''" + urlEnc(n));
    File f = cfs().open(p, "r");
    if (!f) { server.send(404, "text/plain", "Not found"); return; }
    server.streamFile(f, mimeFor(ext(n)));
    f.close();
  });
  server.on("/api/clip/del", HTTP_POST, [] {
    if (!clipUser()) return;
    String id = server.arg("id");
    std::vector<String> v = readLines(CLIPIX);
    if (id == "*") {                                   // everything
      for (auto &l : v) cfs().remove(String(CLIP) + "/" + field(l, 0));
      v.clear();
    } else {
      int i = okId(id) ? clipFind(v, id) : -1;
      if (i < 0) { server.send(404, "text/plain", "Not on the board any more"); return; }
      cfs().remove(String(CLIP) + "/" + id);
      v.erase(v.begin() + i);
    }
    writeLines(CLIPIX, v);
    storeChanged();
    server.send(200, "text/plain", "Removed");
  });
  // the QR of a short text (a link, a code...): on the board's screen / as a picture
  auto clipText = [](String &t) -> bool {
    String id = server.arg("id");
    std::vector<String> v = readLines(CLIPIX);
    int i = okId(id) ? clipFind(v, id) : -1;
    if (i < 0 || field(v[i], 3) != "t") { server.send(404, "text/plain", "Not on the board any more"); return false; }
    File f = cfs().open(String(CLIP) + "/" + id, "r");
    t = f ? f.readString() : String("");
    if (f) f.close();
    t.trim();
    if (!t.length() || t.length() > 300) { server.send(413, "text/plain", "Too long for a QR code: at most 300 characters"); return false; }
    return true;
  };
  server.on("/api/clip/show", HTTP_POST, [clipText] {
    if (!clipUser()) return;
    String t;
    if (!clipText(t)) return;
    bool url = t.startsWith("http://") || t.startsWith("https://");
    String e = showQr(t, url ? "SCAN ME" : "QR", t.substring(0, 40), "", 300);
    server.send(e.length() ? 409 : 200, "text/plain", e.length() ? "Not on the board: " + e : String("On the board's screen"));
  });
  server.on("/api/clip/qr.svg", HTTP_GET, [clipText] {
    if (!clipUser()) return;
    String t;
    if (clipText(t)) sendSvg(t);
  });
  // links for guests
  server.on("/api/share", HTTP_POST, [] {
    if (!need(P_WRITE)) return;
    int s = server.arg("s").toInt() == 1 ? 1 : 0;
    String p = server.arg("p");
    while (p.length() > 1 && p.endsWith("/")) p.remove(p.length() - 1);
    uint32_t h = server.arg("h").toInt();
    if (h != 1 && h != 24 && h != 168) h = 24;
    fs::FS *fsys = store(s);
    if (!fsys || !safePath(p) || sysPath(p)) { server.send(400, "text/plain", "Invalid path"); return; }
    if (p == "/") { server.send(400, "text/plain", "Share a folder or a file, not the whole card"); return; }
    if (permFor(s, p) < P_READ) { deny(); return; }
    if (!fsys->exists(p)) { server.send(404, "text/plain", "Not found"); return; }
    if (!clockValid()) { server.send(409, "text/plain", "The board doesn't know the time yet: reload the page and try again"); return; }
    if (!appCanSave()) { server.send(507, "text/plain", "No microSD in the board"); return; }
    std::vector<Share> v = loadShares();
    if ((int)v.size() >= SHAREMAX) { server.send(409, "text/plain", "Too many links: stop some (Apps > Share)"); return; }
    Share x{rnd(10, "ABCDEFGHJKLMNPQRSTUVWXYZ23456789", 32), clean(who(), 32), p, nowS() + h * 3600, s};
    v.push_back(x);
    if (!saveShares(v)) { server.send(507, "text/plain", "Can't write on the microSD"); return; }
    bool lcd = showShare(x);
    server.send(200, "application/json", "{\"t\":\"" + x.t + "\",\"url\":\"" + jsonEsc(shareUrl(x)) + "\",\"until\":\"" + jsonEsc(until(x.exp)) +
                "\",\"lcd\":" + (lcd ? "true" : "false") + "}");
  });
  server.on("/api/share/list", HTTP_GET, [] {
    if (!need(P_WRITE)) return;
    String j = "[";
    int n = 0;
    for (auto &x : loadShares()) {
      if (!mine(x)) continue;
      fs::FS *fsys = store(x.s);
      File f = fsys ? fsys->open(x.path) : File();
      bool dir = f && f.isDirectory();
      if (f) f.close();
      j += String(n++ ? "," : "") + "{\"t\":\"" + x.t + "\",\"p\":\"" + jsonEsc(x.path) + "\",\"s\":" + String(x.s) + ",\"u\":\"" + jsonEsc(x.user) +
           "\",\"until\":\"" + jsonEsc(until(x.exp)) + "\",\"d\":" + (dir ? "1" : "0") + ",\"url\":\"" + jsonEsc(shareUrl(x)) + "\"}";
    }
    server.send(200, "application/json", j + "]");
  });
  auto findMine = [](Share &out) -> bool {
    String t = server.arg("t");
    t.toUpperCase();
    for (auto &x : loadShares()) if (x.t == t && mine(x)) { out = x; return true; }
    server.send(404, "text/plain", "This link has expired or was stopped");
    return false;
  };
  server.on("/api/share/del", HTTP_POST, [findMine] {
    if (!need(P_WRITE)) return;
    Share x;
    if (!findMine(x)) return;
    std::vector<Share> v = loadShares();
    for (size_t i = 0; i < v.size(); i++) if (v[i].t == x.t) { v.erase(v.begin() + i); break; }
    saveShares(v);
    if (lcdQr.indexOf("/S/" + x.t) >= 0 && onScreen()) { lcdQr = ""; goHome(); }
    server.send(200, "text/plain", "The link doesn't work any more");
  });
  server.on("/api/share/show", HTTP_POST, [findMine] {
    if (!need(P_WRITE)) return;
    Share x;
    if (!findMine(x)) return;
    bool ok = showShare(x);
    server.send(ok ? 200 : 409, "text/plain", ok ? "On the board's screen" : "This board can't show it: show the QR on the phone");
  });
  server.on("/api/share/qr.svg", HTTP_GET, [findMine] {
    if (!need(P_WRITE)) return;
    Share x;
    if (findMine(x)) sendSvg(shareUrl(x));
  });
  // the Wi-Fi: its password is inside, so only the master
  server.on("/api/share/wifi", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    String ssid, q = wifiNet(ssid);
    String e = showQr(q, "WI-FI", ssid, "scan to join", 300);
    server.send(e.length() ? 409 : 200, "text/plain", e.length() ? "Not on the board: " + e : String("On the board's screen"));
  });
  server.on("/api/share/wifi.svg", HTTP_GET, [] {
    if (!need(P_ADMIN)) return;
    String ssid;
    sendSvg(wifiNet(ssid));
  });
}

}  // namespace shr
