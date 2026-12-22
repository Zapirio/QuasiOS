// App "Vault" of QuasiOS: an encrypted folder on the microSD (/Vault).
//
// Keys:
//   password --PBKDF2-SHA256 (salt, ~1 s of work)--> key-encryption key
//   a random 256-bit data key, kept in /Vault/.vault encrypted (AES-256-GCM)
//   with that key: changing the password re-wraps it, the files stay as they are.
//   Forgotten password = files lost: there is no back door.
// Files: /Vault/<random id>.qv, nothing readable outside (not even the name):
//   header 576 B: "QVF1" | nonce 16 | chunk size 4 | meta IV 12 | meta len 2 |
//                 meta 480 (size, date, type, name; AES-GCM) | meta tag 16 | pad
//   then the content in 64 KB pieces, each AES-256-GCM with its own 16 B tag;
//   per-file key = HMAC-SHA256(data key, "QVF1" | nonce); piece i uses IV
//   0..0|i and authenticates (i, last?): pieces can't be swapped, cut or forged.
// Unlocking is per device (a "vt" cookie): another phone needs the password too.
// It locks again by itself after some minutes without use, and at every reboot
// (the data key lives only in RAM). 5 wrong passwords = 1 minute pause.
// Encrypting files already on the card / saving decrypted copies runs in the
// background (one piece per loop), with a read-back check before an original
// is deleted: written over with random bytes first (shred.h).
// Note: the web page is plain http: on the hotspot the Wi-Fi password (WPA2)
// protects the traffic; on a shared network others on it could listen.
// Included by main.cpp after app_common.h.
#pragma once
#include <deque>
#include <mbedtls/gcm.h>
#include <mbedtls/pkcs5.h>
#include <mbedtls/md.h>
#include <mbedtls/platform_util.h>
#include <esp_random.h>

namespace vlt {

static const char *DIR = "/.sys/vault", *KEYF = "/.sys/vault/.vault", *OUTDIR = "/Unlocked";
static const uint32_t CH = 65536;
static const int HSZ = 576, META = 480;

static uint8_t dataKey[32];
static bool unlocked = false;
static uint8_t *buf = nullptr;               // one piece (CH) + room
struct Tok { char t[33]; };
static Tok toks[4];
static uint32_t lastUse = 0, lockMin = 10, lockoutUntil = 0;
static uint8_t fails = 0;
static bool full = true;

static void wr32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static uint32_t rd32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
static String hexOf(const uint8_t *p, int n) { String s; char b[3]; for (int i = 0; i < n; i++) { snprintf(b, 3, "%02x", p[i]); s += b; } return s; }

// ---------- crypto ----------
static bool gcm(bool enc, const uint8_t *key, const uint8_t *iv, const uint8_t *aad, size_t aadLen, uint8_t *data, size_t len, uint8_t *tag) {
  mbedtls_gcm_context c;
  mbedtls_gcm_init(&c);
  bool ok = mbedtls_gcm_setkey(&c, MBEDTLS_CIPHER_ID_AES, key, 256) == 0 &&
            (enc ? mbedtls_gcm_crypt_and_tag(&c, MBEDTLS_GCM_ENCRYPT, len, iv, 12, aad, aadLen, data, data, 16, tag) == 0
                 : mbedtls_gcm_auth_decrypt(&c, len, iv, 12, aad, aadLen, tag, 16, data, data) == 0);
  mbedtls_gcm_free(&c);
  return ok;
}
static void fileKey(const uint8_t *nonce, uint8_t *out) {
  uint8_t m[20];
  memcpy(m, "QVF1", 4);
  memcpy(m + 4, nonce, 16);
  mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), dataKey, 32, m, 20, out);
}
static bool chunk(bool enc, const uint8_t *key, uint32_t i, bool last, uint8_t *data, size_t len, uint8_t *tag) {
  uint8_t iv[12] = {0}, aad[5];
  wr32(iv + 8, i);
  wr32(aad, i);
  aad[4] = last;
  return gcm(enc, key, iv, aad, 5, data, len, tag);
}
static uint32_t nChunks(uint64_t size) { return size == 0 ? 1 : (size + CH - 1) / CH; }
static uint32_t chunkLen(uint64_t size, uint32_t i) { uint64_t r = size - (uint64_t)i * CH; return r > CH ? CH : r; }

struct Meta { uint64_t size = 0; uint32_t t = 0; String mime, name; };

static void makeHeader(uint8_t *h, const uint8_t *nonce, const uint8_t *key, const Meta &m) {
  memset(h, 0, HSZ);
  memcpy(h, "QVF1", 4);
  memcpy(h + 4, nonce, 16);
  wr32(h + 20, CH);
  esp_fill_random(h + 24, 12);
  h[24] |= 0x80;                         // never equal to a piece IV (those start with zeros)
  h[36] = META >> 8; h[37] = META & 255;
  snprintf((char *)h + 38, META, "%llu\t%lu\t%s\t%s", (unsigned long long)m.size, (unsigned long)m.t, m.mime.c_str(), m.name.c_str());
  uint8_t aad[20];
  memcpy(aad, "QVM1", 4);
  memcpy(aad + 4, nonce, 16);
  gcm(true, key, h + 24, aad, 20, h + 38, META, h + 38 + META);
}
static bool readHeader(File &f, uint8_t *key, Meta &m, uint8_t *nonceOut = nullptr) {
  uint8_t h[HSZ];
  if (f.read(h, HSZ) != HSZ || memcmp(h, "QVF1", 4) || rd32(h + 20) != CH || ((h[36] << 8) | h[37]) != META) return false;
  fileKey(h + 4, key);
  uint8_t aad[20];
  memcpy(aad, "QVM1", 4);
  memcpy(aad + 4, h + 4, 16);
  if (!gcm(false, key, h + 24, aad, 20, h + 38, META, h + 38 + META)) return false;
  if (nonceOut) memcpy(nonceOut, h + 4, 16);
  h[38 + META - 1] = 0;
  char *p = (char *)h + 38, *a = strchr(p, '\t'), *b = a ? strchr(a + 1, '\t') : nullptr, *c = b ? strchr(b + 1, '\t') : nullptr;
  if (!c) return false;
  m.size = strtoull(p, nullptr, 10);
  m.t = strtoul(a + 1, nullptr, 10);
  *c = 0;
  m.mime = b + 1;
  m.name = c + 1;
  return true;
}

static void lock() {
  mbedtls_platform_zeroize(dataKey, 32);
  unlocked = false;
  memset(toks, 0, sizeof toks);
  full = true;
}

static uint32_t calibrate() {                          // PBKDF2 rounds for ~1 s on this chip
  uint8_t o[32], s[16] = {0};
  uint32_t t0 = millis();
  mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256, (const uint8_t *)"x", 1, s, 16, 2000, 32, o);
  uint32_t ms = max(1UL, (unsigned long)(millis() - t0));
  return constrain(2000UL * 1000 / ms, 20000UL, 600000UL);
}
static void kek(const String &pw, const uint8_t *salt, uint32_t iter, uint8_t *out) {
  mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256, (const uint8_t *)pw.c_str(), pw.length(), salt, 16, iter, 32, out);
}
// .vault: "QVK1" | rounds 4 | salt 16 | IV 12 | wrapped data key 32 | tag 16
static bool writeKeyFile(const String &pw) {
  uint8_t r[84], k[32];
  memcpy(r, "QVK1", 4);
  uint32_t iter = calibrate();
  wr32(r + 4, iter);
  esp_fill_random(r + 8, 16);
  esp_fill_random(r + 24, 12);
  memcpy(r + 36, dataKey, 32);
  kek(pw, r + 8, iter, k);
  bool ok = gcm(true, k, r + 24, r, 4, r + 36, 32, r + 68);
  mbedtls_platform_zeroize(k, 32);
  if (!ok) return false;
  String tmp = String(KEYF) + ".new";
  File f = SD.open(tmp, "w");
  if (!f) return false;
  size_t w = f.write(r, 84);
  f.close();
  if (w != 84) { SD.remove(tmp); return false; }
  SD.remove(String(KEYF) + ".old");
  SD.rename(KEYF, String(KEYF) + ".old");             // the old key file stays until the new one is in place
  if (!SD.rename(tmp, KEYF)) { SD.rename(String(KEYF) + ".old", KEYF); return false; }
  SD.remove(String(KEYF) + ".old");
  return true;
}
static bool tryUnlock(const String &pw) {
  File f = SD.open(KEYF, "r");
  if (!f) { f = SD.open(String(KEYF) + ".old", "r"); if (!f) return false; }
  uint8_t r[84], k[32];
  bool ok = f.read(r, 84) == 84 && !memcmp(r, "QVK1", 4);
  f.close();
  if (!ok) return false;
  kek(pw, r + 8, rd32(r + 4), k);
  ok = gcm(false, k, r + 24, r, 4, r + 36, 32, r + 68);
  mbedtls_platform_zeroize(k, 32);
  if (ok) { memcpy(dataKey, r + 36, 32); unlocked = true; }
  mbedtls_platform_zeroize(r, 84);
  return ok;
}
static bool exists() { return sdOk && (SD.exists(KEYF) || SD.exists(String(KEYF) + ".old")); }

// ---------- who may use it ----------
static String vtCookie() {
  String c = "; " + server.header("Cookie");
  int i = c.indexOf("; vt=");
  if (i < 0) return "";
  i += 5;
  int e = c.indexOf(';', i);
  return c.substring(i, e < 0 ? c.length() : e);
}
static bool tokenOk() {
  if (!unlocked) return false;
  String t = vtCookie();
  if (t.length() != 32) return false;
  for (auto &k : toks) if (t == k.t) return true;
  return false;
}
// gate for the handlers: logged in enough for this board + the vault open for this device
static bool gate(uint8_t level = P_READ) {
  if (!need(level)) return false;
  if (!tokenOk()) { server.send(423, "text/plain", "The vault is locked"); return false; }
  lastUse = millis();
  return true;
}

// This device may now use the vault: a random token in a session cookie.
static void issueToken() {
  static int next = 0;
  uint8_t r[16];
  esp_fill_random(r, 16);
  strlcpy(toks[next].t, hexOf(r, 16).c_str(), 33);
  server.sendHeader("Set-Cookie", String("vt=") + toks[next].t + "; Path=/; HttpOnly; SameSite=Strict");
  next = (next + 1) % 4;
  lastUse = millis();
  full = true;
}

static String mimeOf(const String &n) {
  String e = ext(n);
  static const char *M[][2] = {{"jpg", "image/jpeg"}, {"jpeg", "image/jpeg"}, {"png", "image/png"}, {"gif", "image/gif"}, {"webp", "image/webp"},
                               {"heic", "image/heic"}, {"bmp", "image/bmp"}, {"mp4", "video/mp4"}, {"m4v", "video/mp4"}, {"mov", "video/quicktime"},
                               {"webm", "video/webm"}, {"mp3", "audio/mpeg"}, {"m4a", "audio/mp4"}, {"wav", "audio/wav"}, {"ogg", "audio/ogg"},
                               {"pdf", "application/pdf"}, {"txt", "text/plain"}, {"md", "text/plain"}, {"csv", "text/plain"}, {"json", "text/plain"}};
  for (auto &m : M) if (e == m[0]) return m[1];
  return "application/octet-stream";
}
static String newId() { uint8_t r[8]; esp_fill_random(r, 8); return hexOf(r, 8); }
static String pathOf(const String &id) { return String(DIR) + "/" + id + ".qv"; }
static bool okId(const String &id) { if (id.length() != 16) return false; for (char c : id) if (!isxdigit((unsigned char)c)) return false; return true; }

// ---------- adding a file from the phone (raw body) ----------
class PutHandler : public RequestHandler {
  int code = 0;
  String msg, id, tmp;
  Meta m;
  File out;
  uint8_t key[32], nonce[16];
  uint64_t got = 0;
  uint32_t ci = 0, fill = 0;
  bool started = false;

  void fail(int c, const String &s) { code = c; msg = s; if (out) out.close(); if (tmp.length()) SD.remove(tmp); }
  bool flushChunk(bool last) {
    uint8_t tag[16];
    if (!chunk(true, key, ci, last, buf, fill, tag)) return false;
    if (out.write(buf, fill) != fill || out.write(tag, 16) != 16) return false;
    ci++;
    fill = 0;
    return true;
  }

 public:
  bool canHandle(WebServer &, HTTPMethod m, const String &uri) override { return m == HTTP_POST && uri == "/api/vault/put"; }
  bool canRaw(WebServer &s, const String &uri) override { return s.method() == HTTP_POST && uri == "/api/vault/put"; }
  void raw(WebServer &s, const String &, HTTPRaw &r) override {
    if (r.status == RAW_START) {
      started = true; code = 0; msg = ""; tmp = ""; got = 0; ci = 0; fill = 0;
      checkAuth();
      trackClient(true);
      if (baseLevel() < P_WRITE) return fail(authAcc ? 403 : 401, "Log in to add files");
      if (!tokenOk() || !buf) return fail(423, "The vault is locked");
      lastUse = millis();
      m.name = rawArg("n");
      m.name.replace("\t", " ");
      m.size = strtoull(rawArg("size").c_str(), nullptr, 10);
      m.t = rawArg("t").toInt();
      m.mime = mimeOf(m.name);
      if (!m.name.length() || m.name.length() > 200) return fail(400, "Bad file name");
      if (m.size >= 0xFFFFFFFFULL - HSZ) return fail(413, "Bigger than 4 GB: the card (FAT32) can't hold it");
      id = newId();
      tmp = String(DIR) + "/.up-" + id;
      esp_fill_random(nonce, 16);
      fileKey(nonce, key);
      uint8_t h[HSZ];
      makeHeader(h, nonce, key, m);
      out = SD.open(tmp, "w");
      if (!out || out.write(h, HSZ) != HSZ) return fail(507, "Can't write on the microSD");
    } else if (r.status == RAW_WRITE) {
      if (code) return;
      const uint8_t *p = r.buf;
      size_t left = r.currentSize;
      if (got + left > m.size) return fail(400, "More data than announced");
      got += left;
      while (left) {
        size_t n = min(left, (size_t)(CH - fill));
        memcpy(buf + fill, p, n);
        fill += n; p += n; left -= n;
        if (fill == CH && !flushChunk((uint64_t)ci * CH + CH >= m.size)) return fail(507, "The microSD is full");
      }
    } else if (r.status == RAW_END) {
      if (code) return;
      if (got != m.size) return fail(400, "The file arrived incomplete");
      if ((fill || ci == 0) && !flushChunk(true)) return fail(507, "The microSD is full");
      out.close();
      if (!SD.rename(tmp, pathOf(id))) return fail(507, "Can't save the file");
      tmp = "";
      storeChanged();
      full = true;
      msg = "Encrypted and saved";
    } else fail(400, "Connection dropped");
  }
  bool handle(WebServer &s, HTTPMethod, const String &) override {
    s.send(!started ? 400 : code ? code : 200, "text/plain", !started ? String("No data") : msg);
    started = false;
    mbedtls_platform_zeroize(key, 32);
    return true;
  }
};

// ---------- background jobs: encrypt files already on the card / save decrypted copies ----------
struct Job { bool enc; String src; bool del; };
static std::deque<Job> jobs;
static File jin, jout;
static Meta jm;
static uint8_t jkey[32], jnonce[16];
static uint32_t jci = 0, jDone = 0, jFail = 0, jTotal = 0;
static uint8_t jPhase = 0;                    // 0 idle, 1 working, 2 checking (encrypt only)
static String jTmp, jDst, jErr, jName;

static void jobEnd(bool ok, const String &why = "") {
  if (jin) jin.close();
  if (jout) jout.close();
  if (!ok) { if (jTmp.length()) SD.remove(jTmp); jFail++; jErr = jName + ": " + why; Serial.printf("vault: %s\n", jErr.c_str()); }
  else jDone++;
  jTmp = ""; jPhase = 0;
  mbedtls_platform_zeroize(jkey, 32);
  jobs.pop_front();
  storeChanged();
  full = true;
}
static String freeName(const String &dir, const String &name) {
  String p = dir + "/" + name;
  int dot = name.lastIndexOf('.');
  String stem = dot > 0 ? name.substring(0, dot) : name, ex = dot > 0 ? name.substring(dot) : String("");
  for (int k = 2; SD.exists(p) && k < 1000; k++) p = dir + "/" + stem + " (" + k + ")" + ex;
  return p;
}
static void jobStart() {
  Job &j = jobs.front();
  jci = 0;
  jName = baseName(j.src);
  if (j.enc) {
    jin = SD.open(j.src, "r");
    if (!jin || jin.isDirectory()) return jobEnd(false, "can't open it");
    jm.size = jin.size(); jm.t = jin.getLastWrite(); jm.name = jName; jm.mime = mimeOf(jName);
    jm.name.replace("\t", " ");
    jDst = pathOf(newId());
    jTmp = jDst + ".tmp";
    esp_fill_random(jnonce, 16);
    fileKey(jnonce, jkey);
    uint8_t h[HSZ];
    makeHeader(h, jnonce, jkey, jm);
    jout = SD.open(jTmp, "w");
    if (!jout || jout.write(h, HSZ) != HSZ) return jobEnd(false, "can't write on the card");
  } else {
    jin = SD.open(pathOf(j.src), "r");
    if (!jin || !readHeader(jin, jkey, jm)) return jobEnd(false, "can't read it");
    jName = jm.name;
    mkdirs(SD, OUTDIR);
    String safe = jm.name;
    for (char &c : safe) if (strchr("/\\:*?\"<>|", c)) c = '_';
    jDst = freeName(OUTDIR, safe);
    jTmp = String(OUTDIR) + "/.part-" + j.src;
    jout = SD.open(jTmp, "w");
    if (!jout) return jobEnd(false, "can't write on the card");
  }
  jPhase = 1;
}
static void jobStep() {
  if (jobs.empty() || !unlocked) return;
  if (!jPhase) { jobStart(); return; }
  Job &j = jobs.front();
  uint32_t n = nChunks(jm.size), len = chunkLen(jm.size, jci);
  bool last = jci == n - 1;
  uint8_t tag[16];
  lastUse = millis();                       // a job keeps the vault open
  if (jPhase == 1 && j.enc) {               // read plain, write encrypted
    if (jin.read(buf, len) != (int)len) return jobEnd(false, "read error");
    if (!chunk(true, jkey, jci, last, buf, len, tag) || jout.write(buf, len) != len || jout.write(tag, 16) != 16) return jobEnd(false, "card full?");
    if (++jci == n) { jin.close(); jout.close(); jout = SD.open(jTmp, "r"); if (!jout) return jobEnd(false, "can't check it"); jout.seek(HSZ); jci = 0; jPhase = 2; }
  } else if (jPhase == 2) {                 // read back what was written: every piece must decrypt
    if (jout.read(buf, len) != (int)len || jout.read(tag, 16) != 16 || !chunk(false, jkey, jci, last, buf, len, tag)) return jobEnd(false, "failed the check on the card");
    if (++jci == n) {
      jout.close();
      if (!SD.rename(jTmp, jDst)) return jobEnd(false, "can't rename");
      jTmp = "";
      if (j.del && !shred::add(j.src)) return jobEnd(false, "encrypted, but the original is still there");   // the original goes only now: shredded (shred.h)
      jobEnd(true);
    }
  } else {                                  // decrypt to /Unlocked
    if (jin.read(buf, len) != (int)len || jin.read(tag, 16) != 16) return jobEnd(false, "read error");
    if (!chunk(false, jkey, jci, last, buf, len, tag)) return jobEnd(false, "damaged or tampered with");
    if (jout.write(buf, len) != len) return jobEnd(false, "card full?");
    if (++jci == n) {
      jout.close();
      if (!SD.rename(jTmp, jDst)) return jobEnd(false, "can't rename");
      jTmp = "";
      jobEnd(true);
    }
  }
}
static void stopJobs() {
  if (jPhase) { if (jin) jin.close(); if (jout) jout.close(); if (jTmp.length()) SD.remove(jTmp); jTmp = ""; jPhase = 0; }
  jobs.clear();
  jTotal = jDone = jFail = 0;
}
// A path of the card the vault may take: no hidden part (/.sys: the system, the apps, the vault itself).
static bool okSrc(const String &p) { return safePath(p) && p.indexOf("/.") < 0; }
static void addFiles(const String &p, bool del, int depth = 0) {   // a file, or a folder with what is inside
  if (jobs.size() >= 2000 || depth > 8 || !okSrc(p)) return;
  File f = SD.open(p);
  if (!f) return;
  if (!f.isDirectory()) {                    // only what this account may read (and delete, to move it in)
    f.close();
    if (permFor(0, p) >= (del ? P_WRITE : P_READ)) { jobs.push_back({true, p, del}); jTotal++; }
    return;
  }
  for (File c = f.openNextFile(); c; c = f.openNextFile()) {
    String n = baseName(c.name());
    c.close();
    if (n.length() && n[0] != '.') addFiles((p == "/" ? "" : p) + "/" + n, del, depth + 1);
  }
  f.close();
}

// ---------- screen: a padlock ----------
static uint32_t drawAt = 0;
static void padlock(int cx, int cy, int s, bool shut, uint16_t c) {
  int bw = 14 * s, bh = 11 * s, bx = cx - bw / 2, by = cy - bh / 2 + 3 * s;
  int r = 4 * s, sx = shut ? cx : cx + 6 * s, sy = by - (shut ? 0 : 4 * s);
  for (int t = 0; t < 2 * s; t++) {         // the shackle: half a ring and two legs
    for (int a = 0; a <= 180; a += 6) {
      float rad = a * 3.14159f / 180;
      gfx->drawPixel(sx + (int)((r + t) * cosf(rad)), sy - 1 * s - (int)((r + t) * sinf(rad)), c);
    }
    gfx->drawFastVLine(sx - r - t, sy - s, 2 * s, c);
    gfx->drawFastVLine(sx + r + t, sy - s, shut ? 2 * s : s, c);
  }
  gfx->fillRoundRect(bx, by, bw, bh, 2 * s, c);
  gfx->fillCircle(cx, by + bh / 2 - s, 1 + s, RGB565_BLACK);       // keyhole
  gfx->fillRect(cx - s / 2, by + bh / 2, max(1, s), 3 * s, RGB565_BLACK);
}
static void draw() {
  if (!hasScreen || !screenOn) return;
  static int was = -1;
  int k = K(), state = unlocked ? 1 : 0;
  if (full || state != was) {
    full = false; was = state;
    gfx->fillScreen(RGB565_BLACK);
    padlock(24 * k, H / 2 - 4 * k, 2 * k, !unlocked, unlocked ? C_HI : C_FG);
    lcdText(unlocked ? "OPEN" : "LOCKED", 50 * k, 12 * k, 3 * k, 3 * k, unlocked ? C_HI : C_FG, RGB565_BLACK);
  }
  String a, b;
  if (!exists()) { a = "no vault yet"; b = "create it on the phone"; }
  else if (!jobs.empty()) {
    a = (jobs.front().enc ? "encrypting " : "decrypting ") + String(jDone + jFail + 1) + "/" + String(jTotal);
    uint32_t n = nChunks(jm.size);
    int pct = n ? jci * 100 / n : 0;
    b = String(jPhase == 2 ? "checking " : "") + String(pct) + "%";
  } else if (unlocked) {
    uint32_t left = lockMin * 60 - min(lockMin * 60, (millis() - lastUse) / 1000);
    a = "locks in " + String(left / 60) + ":" + (left % 60 < 10 ? "0" : "") + String(left % 60);
    b = "AES-256";
  } else { a = "password needed"; b = "AES-256"; }
  gfx->fillRect(50 * k, 40 * k, W - 50 * k, 30 * k, RGB565_BLACK);
  lcdText(lcdStr(a), 50 * k, 44 * k, k, k, C_FG, RGB565_BLACK);
  lcdText(b, 50 * k, 56 * k, k, k, C_MID, RGB565_BLACK);
}

#include "vault_html.h"

// ---------- web API ----------
static void sendFile() {                     // decrypts on the fly; Range for video (max 1 MB per answer)
  if (!gate()) return;
  String id = server.arg("id");
  File f = okId(id) ? SD.open(pathOf(id), "r") : File();
  uint8_t key[32];
  Meta m;
  if (!f || !readHeader(f, key, m)) { if (f) f.close(); server.send(404, "text/plain", "Not found"); return; }
  uint64_t a = 0, b = m.size ? m.size - 1 : 0;
  bool range = false;
  String rh = server.header("Range");
  if (rh.startsWith("bytes=") && m.size) {
    int dash = rh.indexOf('-');
    if (dash == 6) {                          // "bytes=-N": the last N bytes
      uint64_t k = strtoull(rh.c_str() + 7, nullptr, 10);
      a = k >= m.size ? 0 : m.size - k;
    } else {
      a = strtoull(rh.c_str() + 6, nullptr, 10);
      if (dash + 1 < (int)rh.length()) b = min((uint64_t)strtoull(rh.c_str() + dash + 1, nullptr, 10), m.size - 1);
    }
    if (a > b) { f.close(); server.sendHeader("Content-Range", "bytes */" + String((unsigned long)m.size)); server.send(416, "text/plain", ""); return; }
    if (b - a >= 1048576) b = a + 1048575;  // the browser asks for the rest later: the board stays free
    range = true;
  }
  String disp = server.arg("dl") == "1" ? "attachment" : "inline", mime = m.mime;
  if (mime.startsWith("text/")) mime = "text/plain; charset=utf-8";   // never run html from the vault
  String fn = m.name.substring(0, 120);
  fn.replace("\"", "'");
  server.sendHeader("Content-Disposition", disp + "; filename=\"" + fn + "\"");
  server.sendHeader("Accept-Ranges", "bytes");
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  if (range) server.sendHeader("Content-Range", "bytes " + String((unsigned long)a) + "-" + String((unsigned long)b) + "/" + String((unsigned long)m.size));
  server.setContentLength(m.size ? b - a + 1 : 0);
  server.send(range ? 206 : 200, mime, "");
  auto &cl = server.client();
  uint32_t n = nChunks(m.size);
  for (uint32_t i = a / CH; m.size && i <= b / CH && cl.connected(); i++) {
    uint32_t len = chunkLen(m.size, i);
    uint8_t tag[16];
    f.seek(HSZ + (uint64_t)i * (CH + 16));
    if (f.read(buf, len) != (int)len || f.read(tag, 16) != 16 || !chunk(false, key, i, i == n - 1, buf, len, tag)) break;   // damaged: cut
    uint32_t from = i == a / CH ? a % CH : 0, to = i == b / CH ? b % CH + 1 : len;
    cl.write(buf + from, to - from);
    lastUse = millis();
  }
  f.close();
  mbedtls_platform_zeroize(key, 32);
}

static void start() {
  buf = (uint8_t *)malloc(CH);
  prefs.begin("vault", true);
  lockMin = constrain(prefs.getUChar("lock", 10), 1, 60);
  prefs.end();
  server.addHandler(new PutHandler());
  server.on("/", [] { sdp::send("vault"); });   // the page is on the microSD (sdpages.h)
  server.on("/api/vault/state", HTTP_GET, [] {   // does not count as "use": the page polls it
    if (!need(P_READ)) return;
    uint32_t left = unlocked ? lockMin * 60 - min(lockMin * 60, (millis() - lastUse) / 1000) : 0;
    server.send(200, "application/json", "{\"sd\":" + String(sdOk ? 1 : 0) + ",\"exists\":" + String(exists() ? 1 : 0) +
                ",\"open\":" + String(tokenOk() ? 1 : 0) + ",\"left\":" + String(left) + ",\"lock\":" + String(lockMin) +
                ",\"wait\":" + String(lockoutUntil > millis() ? (lockoutUntil - millis()) / 1000 + 1 : 0) +
                ",\"job\":{\"n\":" + String(jTotal) + ",\"done\":" + String(jDone) + ",\"fail\":" + String(jFail) + ",\"q\":" + String(jobs.size()) +
                ",\"cur\":\"" + jsonEsc(jobs.empty() ? String("") : jName) + "\",\"pct\":" + String(jobs.empty() || !jPhase ? 0 : jci * 100 / max(1UL, (unsigned long)nChunks(jm.size))) +
                ",\"chk\":" + String(jPhase == 2 ? 1 : 0) + ",\"err\":\"" + jsonEsc(jErr) + "\"}}");
  });
  server.on("/api/vault/create", HTTP_POST, [] {
    if (!need(P_WRITE)) return;
    if (!sdOk) { server.send(409, "text/plain", "Insert a microSD"); return; }
    if (exists()) { server.send(409, "text/plain", "The vault already exists"); return; }
    String pw = server.arg("pw");
    if (pw.length() < 8) { server.send(400, "text/plain", "Use at least 8 characters"); return; }
    mkdirs(SD, DIR);
    esp_fill_random(dataKey, 32);
    if (!writeKeyFile(pw)) { lock(); server.send(500, "text/plain", "Can't write on the microSD"); return; }
    unlocked = true;
    issueToken();
    server.send(200, "text/plain", "Vault created and open");
  });
  server.on("/api/vault/unlock", HTTP_POST, [] {
    if (!need(P_READ)) return;
    if (lockoutUntil > millis()) { server.send(429, "text/plain", "Too many wrong passwords: wait a minute"); return; }
    if (!unlocked) {
      if (!tryUnlock(server.arg("pw"))) {
        delay(400);
        if (++fails >= 5) { fails = 0; lockoutUntil = millis() + 60000; }
        server.send(403, "text/plain", "Wrong password");
        return;
      }
    } else {                                  // already open on another device: the password must be right here too
      uint8_t keep[32];
      memcpy(keep, dataKey, 32);
      bool ok = tryUnlock(server.arg("pw"));
      memcpy(dataKey, keep, 32);
      mbedtls_platform_zeroize(keep, 32);
      unlocked = true;
      if (!ok) { delay(400); if (++fails >= 5) { fails = 0; lockoutUntil = millis() + 60000; } server.send(403, "text/plain", "Wrong password"); return; }
    }
    fails = 0;
    issueToken();
    server.send(200, "text/plain", "Unlocked");
  });
  server.on("/api/vault/lock", HTTP_POST, [] {
    if (!need(P_READ)) return;
    if (!tokenOk()) { server.send(200, "text/plain", "Locked"); return; }
    stopJobs();
    lock();
    server.sendHeader("Set-Cookie", "vt=; Path=/; Max-Age=0");
    server.send(200, "text/plain", "Locked");
  });
  server.on("/api/vault/list", HTTP_GET, [] {
    if (!gate()) return;
    String j = "[";
    File d = SD.open(DIR);
    int n = 0;
    for (File f = d ? d.openNextFile() : File(); f && n < 3000; f = d.openNextFile()) {
      String nm = baseName(f.name());
      Meta m;
      uint8_t key[32];
      if (!f.isDirectory() && nm.endsWith(".qv") && nm.length() == 19 && readHeader(f, key, m))
        j += String(n++ ? "," : "") + "{\"id\":\"" + nm.substring(0, 16) + "\",\"n\":\"" + jsonEsc(m.name) + "\",\"s\":" +
             String((double)m.size, 0) + ",\"t\":" + String(m.t) + ",\"m\":\"" + m.mime + "\"}";
      f.close();
    }
    if (d) d.close();
    server.send(200, "application/json", j + "]");
  });
  server.on("/api/vault/get", HTTP_GET, sendFile);
  server.on("/api/vault/ren", HTTP_POST, [] {
    if (!gate(P_WRITE)) return;
    String id = server.arg("id"), nn = server.arg("n");
    nn.replace("\t", " ");
    if (!okId(id) || !nn.length() || nn.length() > 200) { server.send(400, "text/plain", "Bad name"); return; }
    File f = SD.open(pathOf(id), "r+");
    uint8_t key[32], nonce[16], h[HSZ];
    Meta m;
    if (!f || !readHeader(f, key, m, nonce)) { if (f) f.close(); server.send(404, "text/plain", "Not found"); return; }
    m.name = nn;
    m.mime = mimeOf(nn);
    makeHeader(h, nonce, key, m);
    f.seek(0);
    bool ok = f.write(h, HSZ) == HSZ;
    f.close();
    mbedtls_platform_zeroize(key, 32);
    server.send(ok ? 200 : 500, "text/plain", ok ? "Renamed" : "Can't write on the microSD");
  });
  server.on("/api/vault/del", HTTP_POST, [] {
    if (!gate(P_WRITE)) return;
    String id = server.arg("id");
    if (!okId(id) || !SD.remove(pathOf(id))) { server.send(404, "text/plain", "Not found"); return; }
    storeChanged();
    server.send(200, "text/plain", "Deleted");
  });
  server.on("/api/vault/ls", HTTP_GET, [] {   // the card, to choose files to encrypt
    if (!gate(P_WRITE)) return;
    String p = server.arg("p");
    if (!p.length()) p = "/";
    if (!okSrc(p) && p != "/") { server.send(400, "text/plain", "Bad path"); return; }
    if (!canSee(0, p)) { deny(); return; }   // the folder rules of this account
    File d = SD.open(p);
    if (!d || !d.isDirectory()) { server.send(404, "text/plain", "Folder not found"); return; }
    String j = "[";
    int n = 0;
    for (File f = d.openNextFile(); f && n < 400; f = d.openNextFile()) {
      String nm = baseName(f.name()), full = (p == "/" ? "" : p) + "/" + nm;
      if (nm[0] != '.' && full != DIR && canSee(0, full))
        j += String(n++ ? "," : "") + "{\"n\":\"" + jsonEsc(nm) + "\",\"d\":" + (f.isDirectory() ? "1" : "0") + ",\"s\":" + String((unsigned long)f.size()) + "}";
      f.close();
    }
    d.close();
    server.send(200, "application/json", j + "]");
  });
  server.on("/api/vault/import", HTTP_POST, [] {   // p=path (several), del=1: delete the originals once safe
    if (!gate(P_WRITE)) return;
    if (jobs.empty()) jTotal = jDone = jFail = 0, jErr = "";
    bool del = server.arg("del") == "1";
    size_t before = jobs.size();
    for (int i = 0; i < server.args(); i++)
      if (server.argName(i) == "p" && safePath(server.arg(i)) && server.arg(i) != "/") addFiles(server.arg(i), del);
    server.send(200, "text/plain", String(jobs.size() - before) + " files to encrypt");
  });
  server.on("/api/vault/export", HTTP_POST, [] {   // id=... (several): decrypted copies in /Unlocked
    if (!gate(P_WRITE)) return;
    if (permFor(0, OUTDIR) < P_WRITE) { server.send(403, "text/plain", String("You may not write in ") + OUTDIR); return; }
    if (jobs.empty()) jTotal = jDone = jFail = 0, jErr = "";
    int n = 0;
    for (int i = 0; i < server.args(); i++)
      if (server.argName(i) == "id" && okId(server.arg(i))) { jobs.push_back({false, server.arg(i), false}); jTotal++; n++; }
    server.send(200, "text/plain", String(n) + " files to save in " + OUTDIR);
  });
  server.on("/api/vault/stop", HTTP_POST, [] { if (!gate()) return; stopJobs(); server.send(200, "text/plain", "Stopped"); });
  server.on("/api/vault/pw", HTTP_POST, [] {
    if (!gate(P_WRITE)) return;
    String old = server.arg("old"), nw = server.arg("pw");
    if (nw.length() < 8) { server.send(400, "text/plain", "Use at least 8 characters"); return; }
    uint8_t keep[32];
    memcpy(keep, dataKey, 32);
    bool ok = tryUnlock(old);
    memcpy(dataKey, keep, 32);
    mbedtls_platform_zeroize(keep, 32);
    unlocked = true;
    if (!ok) { server.send(403, "text/plain", "The current password is wrong"); return; }
    server.send(writeKeyFile(nw) ? 200 : 500, "text/plain", "Password changed");
  });
  server.on("/api/vault/autolock", HTTP_POST, [] {
    if (!gate(P_WRITE)) return;
    lockMin = constrain(server.arg("m").toInt(), 1, 60);
    prefs.begin("vault", false); prefs.putUChar("lock", lockMin); prefs.end();
    server.send(200, "text/plain", "Locks after " + String(lockMin) + " minutes without use");
  });
  server.on("/api/vault/wipe", HTTP_POST, [] {
    if (!gate(P_ADMIN)) return;
    if (server.arg("confirm") != "DELETE") { server.send(400, "text/plain", "Type DELETE to confirm"); return; }
    stopJobs();
    lock();
    rmrf(&SD, DIR);
    storeChanged();
    server.send(200, "text/plain", "The vault and all its files are deleted");
  });
}

#ifdef VAULT_SELFTEST
#include "vault_selftest.h"
#endif

static void tick() {
#ifdef VAULT_SELFTEST
  static bool tested = false;
  if (!tested && millis() > 8000) { tested = true; selftest(); }
#endif
  if (buf) for (uint32_t t0 = millis(); !jobs.empty() && unlocked && millis() - t0 < 60;) jobStep();   // ~60 ms of work per loop
  if (jobs.empty()) shred::tick();             // the originals, once all is encrypted (closed before the end: the NAS goes on)
  if (unlocked && jobs.empty() && millis() - lastUse > lockMin * 60000UL) { lock(); Serial.println("vault: locked (not used)"); }
  if (millis() - drawAt >= 500) { drawAt = millis(); draw(); }
}
static void stop() { stopJobs(); shred::stop(); lock(); free(buf); buf = nullptr; }
static void redraw() { full = true; }

}  // namespace vlt
