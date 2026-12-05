// USB file transfer: the files of the microSD and of the internal memory over
// the USB cable, for the page "USB Transfer" (usb_html.h, opened in Chrome or
// Edge on the computer: it talks to the board with Web Serial).
//
// The ESP32-C6's USB is a fixed serial port (no USB drive, no USB network):
// the console and this protocol share it. The page writes the line "QUSB1"; the
// board enlarges its USB receive buffer (256 B -> 48 KB, only while
// connected: the PC must not send anything until the answer) and from then on
// both sides exchange frames:
//   0xA5 0x5A | type u8 | id u8 | len u32 | payload | crc32 u32 (of type..payload)
// Other text on the port (log lines) sits between frames and is skipped.
// Requests (page -> board), the answer carries the same id:
//   'H' hello            -> 'H' JSON {ver, sd, int, buf}
//   'L' path             -> 'L' JSON {d, files:[{n,s,dir}]}
//   'G' path\0off u32    -> 'D' pieces (off u32 + bytes, 16 KB) ... 'E' JSON {size}
//   'P' path\0size u32   -> 'K' {"off":0}   then the page sends
//   'W' off u32 + bytes  -> 'K' {"off":n} after writing (the page keeps at most
//                           32 KB not yet confirmed: the board can't stop the PC)
//   'F' crc32 u32        -> 'K' {"ok":...} the file is complete: checked and renamed
//   'X' path (delete)  'M' path (new folder)  'R' from\0to (rename)  -> 'K' or '!'
//   'Q' (quit)           -> 'K'; the buffer goes back to normal
// '!' JSON {err} = refused. Paths: /sd/... and /int/... (as in the terminal).
// No login: whoever holds the USB cable can reflash the board anyway.
// Included by os.h (QuasiOS only).
#pragma once

namespace usbx {

static const uint32_t RXBUF = 49152, MAXFRAME = 17 * 1024, IDLE_MS = 30000;
static bool active = false;
static uint32_t lastAt = 0;
static uint8_t *fb = nullptr;            // the frame being received
static uint32_t fbLen = 0, need = 0;
static File up;                          // the file being received
static String upPath, upTmp;
static uint32_t upSize = 0, upGot = 0, upCrc = 0;
static fs::FS *upFs = nullptr;
static uint8_t *wbuf = nullptr;          // 16 KB write buffer for the card
static uint32_t wlen = 0;
static File dl;                          // the file being sent to the page (one piece per tick)
static uint32_t dlOff = 0, dlSize = 0;
static uint8_t dlId = 0;

static void sendFrame(uint8_t type, uint8_t id, const uint8_t *p, uint32_t n, const uint8_t *p2 = nullptr, uint32_t n2 = 0) {
  uint8_t h[8] = {0xA5, 0x5A, type, id, (uint8_t)(n + n2), (uint8_t)((n + n2) >> 8), (uint8_t)((n + n2) >> 16), (uint8_t)((n + n2) >> 24)};
  uint32_t crc = esp_rom_crc32_le(0, h + 2, 6);
  if (n) crc = esp_rom_crc32_le(crc, p, n);
  if (n2) crc = esp_rom_crc32_le(crc, p2, n2);
  Serial.write(h, 8);
  if (n) Serial.write(p, n);
  if (n2) Serial.write(p2, n2);
  Serial.write((uint8_t *)&crc, 4);
}
static void sendJson(uint8_t type, uint8_t id, const String &j) { sendFrame(type, id, (const uint8_t *)j.c_str(), j.length()); }
static void fail(uint8_t id, const String &why) { sendJson('!', id, "{\"err\":\"" + jsonEsc(why) + "\"}"); }

static void endDl() { if (dl) dl.close(); }
static void abortUp() {
  if (up) up.close();
  if (upFs && upTmp.length()) upFs->remove(upTmp);
  upTmp = ""; upFs = nullptr; wlen = 0;
}
static void stop() {
  abortUp();
  endDl();
  free(fb); fb = nullptr;
  free(wbuf); wbuf = nullptr;
  fbLen = need = 0;
  if (active) { Serial.setRxBufferSize(256); Serial.println("usb: transfer mode off"); }
  active = false;
}
static void hello(uint8_t id) {
  String j = String("{\"ver\":1,\"os\":\"") + OS_VERSION + "\",\"name\":\"" + jsonEsc(hostName) + "\",\"sd\":" + (sdOk ? "true" : "false") +
             ",\"int\":" + (intOk ? "true" : "false") + ",\"buf\":" + String(RXBUF) + "}";
  sendJson('H', id, j);
}
static void start() {
  if (active) { hello(0); return; }
  fb = (uint8_t *)malloc(MAXFRAME + 16);
  wbuf = (uint8_t *)malloc(16384);
  if (!fb || !wbuf || !Serial.setRxBufferSize(RXBUF)) {
    free(fb); free(wbuf); fb = wbuf = nullptr;
    Serial.setRxBufferSize(256);
    Serial.println("usb: not enough memory for the transfer mode");
    return;
  }
  if (!sdOk) startServices(SVC_SD);
  active = true;
  lastAt = millis();
  fbLen = need = 0;
  Serial.println("usb: transfer mode on");
  hello(0);
}

static bool flushW() {
  if (!wlen) return true;
  bool ok = up.write(wbuf, wlen) == wlen;
  wlen = 0;
  return ok;
}

// One complete frame from the page
static void handle(uint8_t type, uint8_t id, uint8_t *p, uint32_t n) {
  String cwd = "/";
  auto pathOf = [&](const char *s, fs::FS *&f, String &path, String &v) { return termPath(cwd, String(s), f, path, v) && f; };
  fs::FS *f; String path, v;
  p[n] = 0;                                      // room was kept for it: text payloads are C strings
  if (dl && type != 'H') endDl();                // any request stops a download in progress (cancel)
  switch (type) {
    case 'C': return sendJson('K', id, "{}");   // cancel
    case 'H': hello(id); return;
    case 'Q': stop(); sendJson('K', id, "{}"); return;
    case 'L': {
      if (!termPath(cwd, String((char *)p), f, path, v)) return fail(id, "not found");
      String j = "{\"d\":\"" + jsonEsc(v) + "\",\"files\":[";
      if (!f) {
        j += String("{\"n\":\"sd\",\"s\":0,\"dir\":true,\"ok\":") + (sdOk ? "true" : "false") + "},{\"n\":\"int\",\"s\":0,\"dir\":true,\"ok\":" + (intOk ? "true" : "false") + "}]";
        uint64_t t0, u0, t1, u1;
        storeUsage(0, t0, u0); storeUsage(1, t1, u1);
        j += ",\"sd\":[" + String((double)t0, 0) + "," + String((double)u0, 0) + "],\"int\":[" + String((double)t1, 0) + "," + String((double)u1, 0) + "]}";
        return sendJson('L', id, j);
      }
      File d = f->open(path);
      if (!d || !d.isDirectory()) { if (d) d.close(); return fail(id, "not a folder"); }
      int k = 0;
      for (File e = d.openNextFile(); e && k < 600; e = d.openNextFile(), k++)   // RAM: the list is one text
        j += String(k ? "," : "") + "{\"n\":\"" + jsonEsc(baseName(e.name())) + "\",\"s\":" + String((uint32_t)e.size()) + ",\"dir\":" + (e.isDirectory() ? "true" : "false") + "}";
      d.close();
      return sendJson('L', id, j + "]}");
    }
    case 'G': {
      size_t sl = strnlen((char *)p, n);
      if (sl + 5 > n || !pathOf((char *)p, f, path, v)) return fail(id, "not found");
      uint32_t off; memcpy(&off, p + sl + 1, 4);
      endDl();
      dl = f->open(path, "r");
      if (!dl || dl.isDirectory()) { endDl(); return fail(id, "not a file"); }
      dlSize = dl.size();
      dlOff = min(off, dlSize);
      dl.seek(dlOff);
      dlId = id;                                 // sent by tick(), one piece at a time: the board keeps working
      return;
    }
    case 'P': {
      size_t sl = strnlen((char *)p, n);
      if (sl + 5 > n || !pathOf((char *)p, f, path, v) || path == "/") return fail(id, "bad path");
      abortUp();
      memcpy(&upSize, p + sl + 1, 4);
      uint64_t tot, used;
      storeUsage(f == &SD ? 0 : 1, tot, used);
      if (tot && upSize > tot - used) return fail(id, "not enough free space");
      upPath = path;
      upTmp = path.substring(0, path.lastIndexOf('/') + 1) + ".part-" + baseName(path);
      up = f->open(upTmp, "w");
      if (!up) return fail(id, "can't create the file (does the folder exist?)");
      upFs = f; upGot = upCrc = 0; wlen = 0;
      return sendJson('K', id, "{\"off\":0}");
    }
    case 'W': {
      if (!up || n < 4) return fail(id, "no file being sent");
      uint32_t off; memcpy(&off, p, 4);
      uint32_t k = n - 4;
      if (off != upGot) return sendJson('K', id, "{\"off\":" + String(upGot) + "}");   // out of step: go on from here
      if (upGot + k > upSize) { abortUp(); return fail(id, "more data than announced"); }
      upCrc = esp_rom_crc32_le(upCrc, p + 4, k);
      upGot += k;
      while (k) {                                // the card likes big writes
        uint32_t m = min(k, 16384 - wlen);
        memcpy(wbuf + wlen, p + 4 + (n - 4 - k), m);
        wlen += m; k -= m;
        if (wlen == 16384 && !flushW()) { abortUp(); return fail(id, "storage full?"); }
      }
      return sendJson('K', id, "{\"off\":" + String(upGot) + "}");
    }
    case 'F': {
      if (!up || n < 4) return fail(id, "no file being sent");
      uint32_t crc; memcpy(&crc, p, 4);
      bool ok = flushW();
      up.close();
      if (!ok || upGot != upSize || crc != upCrc) { abortUp(); return fail(id, ok ? "the file arrived damaged: send it again" : "storage full?"); }
      upFs->remove(upPath);
      ok = upFs->rename(upTmp, upPath);
      if (!ok) { abortUp(); return fail(id, "can't rename the file"); }
      upTmp = ""; upFs = nullptr;
      storeChanged();
      return sendJson('K', id, "{\"ok\":true}");
    }
    case 'X': case 'M': {
      if (!pathOf((char *)p, f, path, v) || path == "/") return fail(id, "bad path");
      if (type == 'X') rmrf(f, path); else mkdirs(*f, path);
      storeChanged();
      bool there = f->exists(path);
      if ((type == 'X') == there) return fail(id, type == 'X' ? "can't delete" : "can't create");
      return sendJson('K', id, "{}");
    }
    case 'R': {
      size_t sl = strnlen((char *)p, n);
      fs::FS *f2; String p2, v2;
      if (sl + 1 >= n || !pathOf((char *)p, f, path, v) || !pathOf((char *)p + sl + 1, f2, p2, v2) || f != f2) return fail(id, "bad path");
      if (!f->rename(path, p2)) return fail(id, "can't rename");
      storeChanged();
      return sendJson('K', id, "{}");
    }
  }
  fail(id, "unknown request");
}

// Called by the console before reading a line: true = the bytes were taken here.
static bool tick() {
  if (!active) return false;
  if (millis() - lastAt > IDLE_MS) { stop(); return false; }   // the page went away
  if (dl) {                                      // the next piece of a download
    uint32_t k = dl.read(wbuf, min((uint32_t)16384, dlSize - dlOff));
    if (k) { sendFrame('D', dlId, (uint8_t *)&dlOff, 4, wbuf, k); dlOff += k; lastAt = millis(); }
    if (!k || dlOff >= dlSize) { endDl(); sendJson('E', dlId, "{\"size\":" + String(dlSize) + "}"); }
  }
  while (Serial.available() > 0) {
    if (need == 0) {                              // looking for the start of a frame
      int c = Serial.read();
      if (c < 0) break;
      static uint8_t hi = 0;                      // "QUSB1" again: the page was reloaded, say hello
      hi = c == "QUSB1"[hi] ? hi + 1 : (c == 'Q' ? 1 : 0);
      if (hi == 5) { hi = 0; abortUp(); fbLen = 0; lastAt = millis(); hello(0); continue; }
      if (fbLen == 0 && c != 0xA5) continue;
      if (fbLen == 1 && c != 0x5A) { fbLen = c == 0xA5 ? 1 : 0; continue; }
      fb[fbLen++] = c;
      if (fbLen == 8) {
        uint32_t len = fb[4] | fb[5] << 8 | fb[6] << 16 | (uint32_t)fb[7] << 24;
        if (len > MAXFRAME) { fbLen = 0; continue; }
        need = len + 4;
      }
      continue;
    }
    int k = Serial.read(fb + fbLen, min((uint32_t)Serial.available(), need));
    if (k <= 0) break;
    fbLen += k; need -= k;
    if (need) continue;
    uint32_t len = fbLen - 12, crc;
    memcpy(&crc, fb + 8 + len, 4);
    uint8_t type = fb[2], id = fb[3];
    fbLen = 0;
    lastAt = millis();
    if (esp_rom_crc32_le(0, fb + 2, 6 + len) != crc) { fail(id, "damaged frame"); continue; }
    handle(type, id, fb + 8, len);
    if (!active) return true;
  }
  return true;
}

}  // namespace usbx
