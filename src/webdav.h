// Minimal WebDAV server on /dav/ : lets computers and phones mount the
// microSD (or the internal flash if there is no card) as a network drive.
// Implements what Windows, macOS, Linux (gvfs/davfs2) and the common phone
// apps use: OPTIONS PROPFIND GET HEAD PUT DELETE MKCOL MOVE COPY LOCK UNLOCK PROPPATCH.
// Included by main.cpp after accounts.h and streamPath().
#pragma once
#include <time.h>

static int davStore() { return sdOk ? 0 : 1; }
static fs::FS *davFS() { return store(davStore()); }

static String urlDecode(const String &s) {
  String o;
  o.reserve(s.length());
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '%' && i + 2 < s.length() + 0 && isxdigit((unsigned char)s[i + 1]) && isxdigit((unsigned char)s[i + 2])) {
      char hx[3] = {s[i + 1], s[i + 2], 0};
      o += (char)strtol(hx, nullptr, 16);
      i += 2;
    } else {
      o += c;
    }
  }
  return o;
}

static String urlEncodePath(const String &p) {
  static const char *hex = "0123456789ABCDEF";
  String o;
  for (uint8_t c : p) {
    if (isalnum(c) || c == '/' || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
    else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
  }
  return o;
}

static String xmlEsc(const String &s) {
  String o;
  for (char c : s) {
    if (c == '&') o += "&amp;";
    else if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;";
    else o += c;
  }
  return o;
}

// "/dav/foo%20bar/" -> "/foo bar"
static String davPathOf(const String &uri) {
  String p = urlDecode(uri.substring(4));
  if (!p.startsWith("/")) p = "/" + p;
  while (p.length() > 1 && p.endsWith("/")) p.remove(p.length() - 1);
  return p;
}

static String httpDate(time_t t) {
  if (t < 946684800) t = 1767225600;   // no clock yet: 1 Jan 2026
  char b[40];
  struct tm tmv;
  gmtime_r(&t, &tmv);
  strftime(b, sizeof b, "%a, %d %b %Y %H:%M:%S GMT", &tmv);
  return b;
}


// Copies a file or a whole folder, also between microSD and internal flash.
static bool copyTree(fs::FS *sf, const String &src, fs::FS *df, const String &dst) {
  File s = sf->open(src);
  if (!s) return false;
  if (s.isDirectory()) {
    s.close();
    df->mkdir(dst);
    for (size_t done = 0;;) {
      std::vector<String> batch = childBatch(sf, src, done);
      if (batch.empty()) return true;
      for (auto &k : batch) if (!copyTree(sf, src + "/" + k, df, dst + "/" + k)) return false;
      done += batch.size();
    }
  }
  const size_t BUF = 2048;
  uint8_t *buf = (uint8_t *)malloc(BUF);   // only during the copy
  File d = buf ? df->open(dst, "w") : File();
  if (!d) { free(buf); s.close(); return false; }
  int n, chunk = 0;
  bool ok = true;
  while ((n = s.read(buf, BUF)) > 0) {
    if (d.write(buf, n) != (size_t)n) { ok = false; break; }
    if (++chunk % 16 == 0) delay(1);   // keep Wi-Fi and the other tasks alive on big copies
  }
  free(buf);
  s.close();
  d.close();
  storeChanged();
  return ok;
}

static String propEntry(const String &path, File &f, bool root) {
  bool dir = f.isDirectory();
  String href = "/dav" + urlEncodePath(path == "/" ? "" : path) + (dir ? "/" : "");
  String r = "<D:response><D:href>" + href + "</D:href><D:propstat><D:prop>";
  r += "<D:displayname>" + xmlEsc(path == "/" ? String("QuasiPC") : baseName(path)) + "</D:displayname>";
  if (dir) {
    r += "<D:resourcetype><D:collection/></D:resourcetype>";
  } else {
    r += "<D:resourcetype/><D:getcontentlength>" + String((uint32_t)f.size()) + "</D:getcontentlength>";
    r += "<D:getcontenttype>" + String(mimeFor(ext(path))) + "</D:getcontenttype>";
  }
  r += "<D:getlastmodified>" + httpDate(f.getLastWrite()) + "</D:getlastmodified>";
  if (root) {
    uint64_t t, u;
    storeUsage(sdOk ? 0 : 1, t, u);
    r += "<D:quota-available-bytes>" + String((double)(t - u), 0) + "</D:quota-available-bytes>";
    r += "<D:quota-used-bytes>" + String((double)u, 0) + "</D:quota-used-bytes>";
  }
  r += "</D:prop><D:status>HTTP/1.1 200 OK</D:status></D:propstat></D:response>";
  return r;
}

// "<folder>/<folder>.zip", when there is no real file of that name: the folder as a ZIP (proc_nas.h).
static bool davZipPath(fs::FS *fsys, const String &path, String &dir) {
  if (!davZip) return false;
  int i = path.lastIndexOf('/');
  if (i <= 0) return false;
  dir = path.substring(0, i);
  if (path.substring(i + 1) != dir.substring(dir.lastIndexOf('/') + 1) + ".zip" || fsys->exists(path)) return false;
  File d = fsys->open(dir);
  bool ok = d && d.isDirectory();
  if (d) d.close();
  return ok;
}
static String zipProp(const String &path, uint32_t size, time_t t) {
  return "<D:response><D:href>/dav" + urlEncodePath(path) + "</D:href><D:propstat><D:prop><D:displayname>" + xmlEsc(baseName(path)) +
         "</D:displayname><D:resourcetype/><D:getcontentlength>" + String(size) + "</D:getcontentlength>"
         "<D:getcontenttype>application/zip</D:getcontenttype><D:getlastmodified>" + httpDate(t) +
         "</D:getlastmodified></D:prop><D:status>HTTP/1.1 200 OK</D:status></D:propstat></D:response>";
}

class DavHandler : public RequestHandler {
  File putFile;
  int putCode = 0;
  uint32_t putSince = 0;   // bytes since the app behind was last given a turn (bgYield)

  static bool isDav(const String &uri) { return uri == "/dav" || uri.startsWith("/dav/"); }

  void propfind(WebServer &srv, fs::FS *fsys, const String &path) {
    String zd;
    uint32_t zs;
    if (davZipPath(fsys, path, zd)) {   // the folder's ZIP, asked about by itself
      if (!davZipInfo(fsys, zd, zs)) { srv.send(404, "text/plain", "Not found"); return; }
      srv.send(207, "application/xml; charset=\"utf-8\"", "<?xml version=\"1.0\" encoding=\"utf-8\"?><D:multistatus xmlns:D=\"DAV:\">" +
               zipProp(path, zs, time(nullptr)) + "</D:multistatus>");
      return;
    }
    File f = fsys->open(path);
    if (!f) { srv.send(404, "text/plain", "Not found"); return; }
    bool depth1 = srv.header("Depth") != "0";
    srv.setContentLength(CONTENT_LENGTH_UNKNOWN);
    srv.send(207, "application/xml; charset=\"utf-8\"", "");
    srv.sendContent("<?xml version=\"1.0\" encoding=\"utf-8\"?><D:multistatus xmlns:D=\"DAV:\">");
    srv.sendContent(propEntry(path, f, path == "/"));
    if (f.isDirectory() && depth1) {
      for (File c = f.openNextFile(); c; c = f.openNextFile()) {
        String cp = (path == "/" ? "" : path) + "/" + baseName(c.name());
        if (canSee(davStore(), cp)) srv.sendContent(propEntry(cp, c, false));
        c.close();
      }
      String zp = path + "/" + baseName(path) + ".zip";
      if (path != "/" && davZipPath(fsys, zp, zd) && davZipInfo(fsys, path, zs)) srv.sendContent(zipProp(zp, zs, time(nullptr)));
    }
    f.close();
    srv.sendContent("</D:multistatus>");
    srv.sendContent("");
  }

  // Destination header -> local path ("http://host/dav/a/b" -> "/a/b")
  static String destPath(WebServer &srv) {
    String d = srv.header("Destination");
    int p = d.indexOf("://");
    if (p >= 0) d = d.substring(d.indexOf('/', p + 3));
    if (!isDav(d)) return "";
    return davPathOf(d);
  }

public:
  bool canHandle(WebServer &, HTTPMethod, const String &uri) override { return isDav(uri); }
  bool canRaw(WebServer &srv, const String &uri) override { return isDav(uri) && srv.method() == HTTP_PUT; }

  void raw(WebServer &srv, const String &uri, HTTPRaw &r) override {
    if (r.status == RAW_START) {
      putCode = 0;
      putSince = 0;
      if (bgLowRam()) { putCode = 503; return; }
      checkAuth();
      fs::FS *fsys = davFS();
      String path = davPathOf(uri);
      if (permFor(davStore(), path) < P_WRITE) { putCode = authAcc ? 403 : 401; return; }
      if (!fsys || !safePath(path) || path == "/") { putCode = 403; return; }
      bool existed = fsys->exists(path);
      putFile = fsys->open(path, "w");
      putCode = putFile ? (existed ? 204 : 201) : 409;
    } else if (r.status == RAW_WRITE) {
      if (putFile && putFile.write(r.buf, r.currentSize) != r.currentSize) { putFile.close(); putCode = 507; }
      if ((putSince += r.currentSize) >= 32768) { putSince = 0; if (bgYield) bgYield(); }
    } else if (r.status == RAW_END || r.status == RAW_ABORTED) {
      if (putFile) putFile.close();
    }
  }

  bool handle(WebServer &srv, HTTPMethod m, const String &uri) override {
    if (m == HTTP_OPTIONS) {   // no login needed: clients probe this first
      srv.sendHeader("DAV", "1, 2");
      srv.sendHeader("MS-Author-Via", "DAV");
      srv.sendHeader("Allow", "OPTIONS, PROPFIND, PROPPATCH, GET, HEAD, PUT, DELETE, MKCOL, MOVE, COPY, LOCK, UNLOCK");
      srv.send(200, "text/plain", "");
      return true;
    }
    if (bgLowRam() || putCode == 503) {   // behind an app that needs its memory now
      putCode = 0;
      srv.sendHeader("Retry-After", "5");
      srv.send(503, "text/plain", "Busy: the app open on the board needs the memory, try again shortly");
      return true;
    }
    bool writes = m == HTTP_PUT || m == HTTP_DELETE || m == HTTP_MKCOL || m == HTTP_MOVE || m == HTTP_COPY ||
                  m == HTTP_LOCK || m == HTTP_UNLOCK || m == HTTP_PROPPATCH;
    if (m == HTTP_PUT) {   // the body was already stored by raw()
      String te = srv.header("Transfer-Encoding");
      if (te.equalsIgnoreCase("chunked")) {   // body not readable by WebServer: refuse instead of saving an empty file
        if (davFS()) davFS()->remove(davPathOf(uri));
        srv.send(501, "text/plain", "Chunked upload not supported");
        return true;
      }
      if (putCode == 401) { srv.requestAuthentication(BASIC_AUTH, "QuasiPC", "Login required"); return true; }
      srv.send(putCode ? putCode : 500, "text/plain", "");
      trackClient();
      return true;
    }
    fs::FS *fsys = davFS();
    if (!fsys) { srv.send(503, "text/plain", "No storage"); return true; }
    String path = davPathOf(uri);
    if (!safePath(path)) { srv.send(403, "text/plain", "Forbidden"); return true; }
    checkAuth();
    trackClient();
    int st = davStore();
    bool allowed = writes ? permFor(st, path) >= P_WRITE && !restrictedBelow(st, path)
                 : (m == HTTP_PROPFIND ? canSee(st, path) : permFor(st, path) >= P_READ);
    if ((m == HTTP_MOVE || m == HTTP_COPY) && allowed) {
      String dst = destPath(srv);
      allowed = dst.length() && permFor(st, dst) >= P_WRITE && !restrictedBelow(st, dst);
    }
    if (m == HTTP_COPY && !allowed) allowed = permFor(st, path) >= P_READ && destPath(srv).length() &&
                                              permFor(st, destPath(srv)) >= P_WRITE;
    if (!allowed) {
      if (authAcc) srv.send(403, "text/plain", "Forbidden");
      else srv.requestAuthentication(BASIC_AUTH, "QuasiPC", "Login required");
      return true;
    }

    switch (m) {
      case HTTP_PROPFIND: propfind(srv, fsys, path); break;
      case HTTP_GET:
      case HTTP_HEAD: {
        String zd;
        if (davZipPath(fsys, path, zd)) { davZipSend(fsys, zd, m == HTTP_HEAD); break; }
        File f = fsys->open(path);
        bool dir = f && f.isDirectory();
        f.close();
        if (dir) { srv.sendHeader("Location", "/"); srv.send(302, "text/plain", ""); }
        else streamPath(fsys, path, m == HTTP_HEAD);
        break;
      }
      case HTTP_DELETE:
        if (path == "/" || !fsys->exists(path)) { srv.send(path == "/" ? 403 : 404, "text/plain", ""); break; }
        rmrf(fsys, path);
        srv.send(204, "text/plain", "");
        break;
      case HTTP_MKCOL:
        if (fsys->exists(path)) srv.send(405, "text/plain", "Exists");
        else srv.send(fsys->mkdir(path) ? 201 : 409, "text/plain", "");
        break;
      case HTTP_MOVE:
      case HTTP_COPY: {
        String dst = destPath(srv);
        if (dst == "" || !safePath(dst) || dst == "/" || path == "/") { srv.send(403, "text/plain", ""); break; }
        if (!fsys->exists(path)) { srv.send(404, "text/plain", ""); break; }
        bool existed = fsys->exists(dst);
        if (existed) {
          if (srv.header("Overwrite") == "F") { srv.send(412, "text/plain", ""); break; }
          rmrf(fsys, dst);
        }
        bool ok = m == HTTP_MOVE ? fsys->rename(path, dst) : copyTree(fsys, path, fsys, dst);
        srv.send(ok ? (existed ? 204 : 201) : 409, "text/plain", "");
        break;
      }
      case HTTP_LOCK: {   // fake exclusive lock: enough for Windows / Office to write
        if (!fsys->exists(path)) { File f = fsys->open(path, "w"); f.close(); }
        String tok = "opaquelocktoken:" + String(esp_random(), HEX) + String(millis(), HEX);
        srv.sendHeader("Lock-Token", "<" + tok + ">");
        srv.send(200, "application/xml; charset=\"utf-8\"",
                 "<?xml version=\"1.0\" encoding=\"utf-8\"?><D:prop xmlns:D=\"DAV:\"><D:lockdiscovery><D:activelock>"
                 "<D:locktype><D:write/></D:locktype><D:lockscope><D:exclusive/></D:lockscope><D:depth>0</D:depth>"
                 "<D:timeout>Second-3600</D:timeout><D:locktoken><D:href>" + tok + "</D:href></D:locktoken>"
                 "<D:lockroot><D:href>" + xmlEsc(uri) + "</D:href></D:lockroot></D:activelock></D:lockdiscovery></D:prop>");
        break;
      }
      case HTTP_UNLOCK: srv.send(204, "text/plain", ""); break;
      case HTTP_PROPPATCH:   // accept (and ignore) property changes, e.g. timestamps from Windows
        srv.send(207, "application/xml; charset=\"utf-8\"",
                 "<?xml version=\"1.0\" encoding=\"utf-8\"?><D:multistatus xmlns:D=\"DAV:\"><D:response><D:href>" +
                 xmlEsc(uri) + "</D:href><D:propstat><D:prop/><D:status>HTTP/1.1 200 OK</D:status></D:propstat>"
                 "</D:response></D:multistatus>");
        break;
      default: srv.send(405, "text/plain", "Method not allowed");
    }
    return true;
  }
};
