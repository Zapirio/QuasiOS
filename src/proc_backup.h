// App "Backup" of QuasiOS: the whole microSD in one ZIP, saved on the phone or computer that
// downloads it (a copy on the same card would be lost with the card). Only the master.
//  1. Look (scan): the card is walked and every file read once, for its CRC-32: the list goes in
//     the index, /.sys/backup/index.bin. A file that didn't change since the last time (same
//     size and date) is not read again: its CRC is in the old index.
//  2. Send: GET /api/backup/get makes the ZIP on the fly from the index (bkzip.h): its size is
//     known, and a download that broke goes on from the byte where it was (HTTP Range: "Resume"
//     in the browser's downloads). It is sent a little at a time from tick(), so the page, the
//     screen and the button go on.
// "Only new and changed": the files that weren't in a backup downloaded to its end, or are not as
// they were then. The apps' things (/.sys: To Do, Noticine, Vault, installed apps, settings kept
// on the card) are in too, unless left out; never what can be made again (SKIP_SYS).
// Only one process runs: while this app is open the NAS is off, so the files don't change. If one
// is not the file of the index any more (the USB cable), the ZIP stops: better none than a wrong one.
// The day of the last backup is in NVS: the NAS reminds when it gets old (todo_rem.h).
// Included by main.cpp after app_common.h.
#pragma once
#include <ff.h>
#include <lwip/sockets.h>
#include "bkzip.h"
#include "todo_dates.h"

namespace bk {

static const char *DIR = "/.sys/backup", *IDX = "/.sys/backup/index.bin", *NEW = "/.sys/backup/index.new";
static const size_t BUFSZ = 16384;
enum State : uint8_t { IDLE, COUNT, READ, READY, SEND, WAITEND, DONE };
static State st = IDLE;
static String note;                              // why it stopped, for the page
static uint8_t *buf = nullptr;
static bool full = true;

// ---------- the index ----------
// Head, then for each file: size, crc, dos (4 bytes each), flags, 0, name length (2 bytes), name
struct Head {
  char magic[4] = {'Q', 'B', 'K', '1'};
  uint32_t id = 0, all = 0, n = 0;               // all: the entries of the index; n: the ones in the ZIP
  uint64_t bytes = 0, zip = 0;                   // their data; the whole ZIP
  uint8_t mode = 0, ready = 0, done = 0, big = 0;   // mode 1: only new and changed; done: downloaded to its end (then all is F_SAVED)
  uint32_t skipped = 0;                          // files that couldn't be read
};
static Head hd;
static bool readHead(Head &h) {
  File f = SD.open(IDX, "r");
  bool ok = f && f.read((uint8_t *)&h, sizeof h) == sizeof h && !memcmp(h.magic, "QBK1", 4) && h.ready;
  if (f) f.close();
  return ok;
}
static bool readEntry(File &f, bkz::Entry &e) {
  uint8_t b[16];
  if (f.read(b, 16) != 16) return false;
  memcpy(&e.size, b, 4); memcpy(&e.crc, b + 4, 4); memcpy(&e.dos, b + 8, 4);
  e.flags = b[12];
  e.len = b[14] | b[15] << 8;
  if (!e.len || e.len > bkz::NAMEMAX || f.read((uint8_t *)e.name, e.len) != e.len) { e.len = 0; return false; }
  e.name[e.len] = 0;
  return true;
}
static bool writeEntry(File &f, const bkz::Entry &e) {
  uint8_t b[16];
  memcpy(b, &e.size, 4); memcpy(b + 4, &e.crc, 4); memcpy(b + 8, &e.dos, 4);
  b[12] = e.flags; b[13] = 0; b[14] = e.len; b[15] = e.len >> 8;
  return f.write(b, 16) == 16 && f.write((const uint8_t *)e.name, e.len) == e.len;
}

// The files as they were the last time. The card gives them in about the same order, so the next
// one is nearly always the one wanted; a small filter (Bloom) knows most of the new ones at once.
struct Old {
  File f;
  Head h;
  uint8_t *bloom = nullptr;
  bkz::Entry e;
  bool on = false;
  static const uint32_t BITS = 65536;
  static uint32_t hash(const char *s, uint32_t h) { while (*s) h = (h ^ (uint8_t)*s++) * 16777619u; return h; }
  void bits(const char *n, uint32_t *b) { uint32_t a = hash(n, 2166136261u), c = hash(n, 0x1234567u) | 1; for (int i = 0; i < 3; i++) b[i] = ((a + i * c) >> 7) % BITS; }
  void open() {
    close();
    if (!readHead(h)) return;
    f = SD.open(IDX, "r");
    bloom = (uint8_t *)calloc(1, BITS / 8);
    if (!f || !bloom || !f.seek(sizeof(Head))) { close(); return; }
    uint32_t b[3];
    for (uint32_t i = 0; i < h.all && readEntry(f, e); i++) {
      bits(e.name, b);
      for (uint32_t x : b) bloom[x >> 3] |= 1 << (x & 7);
      if (i % 200 == 199) delay(1);
    }
    f.seek(sizeof(Head));
    on = true;
  }
  bool find(const char *name) {                  // -> e
    if (!on) return false;
    uint32_t b[3];
    bits(name, b);
    for (uint32_t x : b) if (!(bloom[x >> 3] & 1 << (x & 7))) return false;
    for (uint32_t i = 0; i <= h.all; i++) {
      if (!readEntry(f, e)) { f.seek(sizeof(Head)); continue; }   // the end: from the start again
      if (!strcmp(e.name, name)) return true;
      if (i % 200 == 199) delay(1);
    }
    return false;
  }
  void close() { if (f) f.close(); free(bloom); bloom = nullptr; on = false; }
};
static Old *old = nullptr;

// ---------- walking the card ----------
// FatFs itself (f_readdir): size, date and name of every file without opening it.
struct Level { FF_DIR d; uint16_t len; };        // len: how long the path was before this folder
static std::vector<Level *> walk;
static char path[bkz::NAMEMAX + 2];              // of the folder being read: "" or "a/b/"
static std::vector<String> leaveOut;             // folders of the card's root the user doesn't want
static bool withApps = true, onlyNew = false;
static const char *SKIP_SYS[] = {"tmp", "runtime", "trash", "shred", "backup", "thumbs", "space", "logs"};   // of /.sys: temporary, or made again

#ifdef BACKUP_SELFTEST
static bool skipBig = false;                     // backup_selftest.h: no file over 20 MB, to be quick
#endif
static bool skip(const FILINFO &fi) {
#ifdef BACKUP_SELFTEST
  if (skipBig && fi.fsize > (20u << 20)) return true;
#endif
  const char *n = fi.fname;
  if (walk.size() == 1) {                        // the root
    if (!strcasecmp(n, "System Volume Information") || !strcasecmp(n, "$RECYCLE.BIN") || !strcasecmp(n, "LOST.DIR") || !strcasecmp(n, ".Spotlight-V100") ||
        !strcasecmp(n, ".Trashes") || !strcasecmp(n, ".fseventsd")) return true;
    if (!strcasecmp(n, ".sys")) return !withApps;
    for (auto &x : leaveOut) if (x == n) return true;
  }
  if (walk.size() == 2 && !strcasecmp(path, ".sys/"))
    for (const char *x : SKIP_SYS) if (!strcasecmp(n, x)) return true;
  size_t l = strlen(n);
  return n[0] == '.' && ((l > 5 && !strcmp(n + l - 5, ".part")) || (l > 9 && !strcmp(n + l - 9, ".part.crc")));   // copies left halfway
}
static bool enter(size_t was) {                  // the folder in path
  char p[sizeof path + 4];
  size_t l = snprintf(p, sizeof p, "0:/%s", path);
  if (l > 3 && p[l - 1] == '/') p[l - 1] = 0;
  Level *v = new (std::nothrow) Level;
  if (!v) return false;
  v->len = was;
  if (f_opendir(&v->d, p) != FR_OK) { delete v; return false; }
  walk.push_back(v);
  return true;
}
static void leave() { Level *v = walk.back(); path[v->len] = 0; f_closedir(&v->d); delete v; walk.pop_back(); }
static void walkEnd() { while (!walk.empty()) leave(); }
static bool walkStart() { walkEnd(); path[0] = 0; return enter(0); }
static uint32_t skipped = 0;
static String skippedName;
static void miss(const char *n) { skipped++; skippedName = n; }
// The next file or folder; false at the end of the card
static bool walkNext(bkz::Entry &e) {
  static FILINFO fi;
  while (!walk.empty()) {
    if (f_readdir(&walk.back()->d, &fi) != FR_OK) { miss(path); leave(); continue; }
    if (!fi.fname[0]) { leave(); continue; }
    if (skip(fi)) continue;
    size_t pl = strlen(path), nl = strlen(fi.fname);
    bool dir = fi.fattrib & AM_DIR;
    if (pl + nl + 1 > bkz::NAMEMAX || (dir && walk.size() > 24)) { miss(fi.fname); continue; }
    memcpy(e.name, path, pl);
    memcpy(e.name + pl, fi.fname, nl);
    e.len = pl + nl;
    if (dir) e.name[e.len++] = '/';
    e.name[e.len] = 0;
    e.size = dir ? 0 : (uint32_t)fi.fsize;
    e.dos = (uint32_t)fi.fdate << 16 | fi.ftime;
    if (!(e.dos >> 16)) e.dos = 0x00210000;      // no date: 1980-01-01, the first a ZIP can hold
    e.crc = 0;
    e.flags = dir ? bkz::F_DIR : 0;
    if (dir) {
      memcpy(path, e.name, e.len + 1);
      if (!enter(pl)) { path[pl] = 0; miss(fi.fname); continue; }
    }
    return true;
  }
  return false;
}

// ---------- 1. look: count, then read ----------
static File out;
static FIL *fil = nullptr;                       // the file being read (FatFs, no buffer in between)
static bool filOpen = false;
static bkz::Entry cur;
static bool curOn = false;
static uint32_t curAt = 0;
static bkz::Total tot;
static uint32_t cntFiles = 0, doneFiles = 0;
static uint64_t cntBytes = 0, doneBytes = 0;
static void filClose() { if (filOpen) { f_close(fil); filOpen = false; } }
static bool filOpenAt(const char *name, uint32_t from) {
  char p[sizeof path + 4];
  snprintf(p, sizeof p, "0:/%s", name);
  filClose();
  if (f_open(fil, p, FA_READ) != FR_OK) return false;
  filOpen = true;
  if (from && f_lseek(fil, from) != FR_OK) { filClose(); return false; }
  return true;
}
static void scanEnd() {                          // stopped, or finished: nothing stays open
  walkEnd();
  filClose();
  if (out) out.close();
  if (old) { old->close(); delete old; old = nullptr; }
  curOn = false;
}
static void failScan(const String &why) { scanEnd(); SD.remove(NEW); st = IDLE; note = why; full = true; }
static void scanStart() {
  scanEnd();
  note = "";
  skipped = 0; skippedName = "";
  cntFiles = doneFiles = 0;
  cntBytes = doneBytes = 0;
  tot = bkz::Total();
  if (!sdOk || !buf || !fil) { failScan(sdOk ? "Not enough memory right now: close the app and open it again" : "No microSD in the board"); return; }
  if (!walkStart()) { failScan("Can't read the microSD"); return; }
  st = COUNT;
  full = true;
}
static void readStart() {                        // counted: now the index
  mkdirs(SD, DIR);
  skipped = 0; skippedName = "";
  old = new (std::nothrow) Old;
  if (old) old->open();
  out = SD.open(NEW, "w");
  hd = Head();
  hd.id = esp_random() | 1;
  hd.mode = onlyNew;
  if (!out || out.write((const uint8_t *)&hd, sizeof hd) != sizeof hd) { failScan("Can't write on the microSD: is it full, or locked?"); return; }
  if (!walkStart()) { failScan("Can't read the microSD"); return; }
  st = READ;
}
static bool keep() {                             // the entry is complete: into the index
  bool saved = cur.flags & bkz::F_SAVED;
  if (cur.flags & bkz::F_DIR ? !onlyNew : !(onlyNew && saved)) cur.flags |= bkz::F_IN;
  if (!writeEntry(out, cur)) { failScan("The microSD is full: free some space, the list of the files needs a little"); return false; }
  hd.all++;
  if (cur.flags & bkz::F_IN) tot.add(cur);
  if (!(cur.flags & bkz::F_DIR)) doneFiles++;
  return true;
}
static void readEnd() {
  walkEnd();
  hd.n = tot.n; hd.bytes = tot.bytes; hd.zip = tot.zip(); hd.big = tot.big();
  hd.ready = 1;
  hd.skipped = skipped;
  bool ok = out.seek(0) && out.write((const uint8_t *)&hd, sizeof hd) == sizeof hd;
  scanEnd();
  if (ok && !hd.n) {                             // nothing new: the old index stays, it is right
    SD.remove(NEW);
    st = IDLE; full = true;
    note = onlyNew ? "Nothing new or changed since the last backup" : "There is nothing to save on the microSD";
    return;
  }
  if (ok) { SD.remove(IDX); ok = SD.rename(NEW, IDX); }
  if (!ok) { failScan("Can't write on the microSD"); return; }
  st = READY;
  full = true;
}
static void scanTick() {
  uint32_t t0 = millis();
  while (millis() - t0 < 35) {
    if (st == COUNT) {
      if (walkNext(cur)) { if (!(cur.flags & bkz::F_DIR)) { cntFiles++; cntBytes += cur.size; } }
      else { readStart(); return; }
    } else if (!curOn) {
      if (!walkNext(cur)) { readEnd(); return; }
      if (cur.flags & bkz::F_DIR || !cur.size) { if (old && old->find(cur.name) && old->e.dos == cur.dos && !old->e.size && (old->h.done || old->e.flags & bkz::F_SAVED)) cur.flags |= bkz::F_SAVED; if (!keep()) return; continue; }
      if (old && old->find(cur.name) && old->e.size == cur.size && old->e.dos == cur.dos) {   // as it was: no need to read it
        cur.crc = old->e.crc;
        if (old->h.done || old->e.flags & bkz::F_SAVED) cur.flags |= bkz::F_SAVED;
        doneBytes += cur.size;
        if (!keep()) return;
        continue;
      }
      if (!filOpenAt(cur.name, 0)) { miss(cur.name); doneBytes += cur.size; continue; }
      curOn = true;
      curAt = 0;
    } else {
      UINT r = 0;
      if (f_read(fil, buf, BUFSZ, &r) != FR_OK || !r) {   // damaged on the card: left out, and said
        filClose(); curOn = false;
        miss(cur.name);
        doneBytes += cur.size - curAt;
        continue;
      }
      cur.crc = crc32Fast(cur.crc, buf, r);
      curAt += r;
      doneBytes += r;
      if (curAt >= cur.size) { filClose(); curOn = false; if (!keep()) return; }
    }
  }
}

// ---------- 2. send ----------
struct Card : bkz::Source {
  File ix;
  bool rewind() override { if (!ix) ix = SD.open(IDX, "r"); return ix && ix.seek(sizeof(Head)); }
  bool next(bkz::Entry &e) override { return ix && readEntry(ix, e); }
  bool open(const bkz::Entry &e, uint32_t from) override {
    static FILINFO fi;
    char p[sizeof path + 4];
    snprintf(p, sizeof p, "0:/%s", e.name);
    if (f_stat(p, &fi) != FR_OK || fi.fsize != e.size) return false;
    uint32_t d = (uint32_t)fi.fdate << 16 | fi.ftime;
    if ((d >> 16 ? d : 0x00210000) != e.dos) return false;
    return filOpenAt(e.name, from);
  }
  int read(uint8_t *b, size_t n) override { UINT r = 0; return f_read(fil, b, n, &r) == FR_OK ? (int)r : -1; }
  void close() override { filClose(); }
  uint32_t crc(uint32_t c, const uint8_t *b, size_t n) override { return crc32Fast(c, b, n); }
  void end() { filClose(); if (ix) ix.close(); }
};
static Card card;
static bkz::Stream *zs = nullptr;
static NetworkClient cl;
static uint64_t toSend = 0;                      // of this answer
static size_t bn = 0, bp = 0;                    // in buf: how much, how much is gone
static uint64_t top = 0;                         // the farthest byte ever sent of this ZIP (percent, "resume")
static uint32_t movedAt = 0, endAt = 0, spAt = 0;
static uint64_t sentAll = 0, spBytes = 0;
static float speed = 0;

static void sendEnd() { delete zs; zs = nullptr; card.end(); if (cl) cl.stop(); cl = NetworkClient(); bn = bp = 0; toSend = 0; }
static void broke(const String &why) { sendEnd(); st = READY; note = why; full = true; speed = 0; }
static void backupDone() {
  uint32_t bad = zs ? zs->bad : 0;
  String bn = zs ? String(zs->badName) : String("");
  sendEnd();
  hd.done = bad ? 0 : 1;                         // with a damaged file: said, and all of it goes in the next one too
  File f = SD.open(IDX, "r+");
  if (f) { f.write((const uint8_t *)&hd, sizeof hd); f.close(); }
  if (!bad) {
    time_t now = time(nullptr);
    prefs.begin("backup", false);
    prefs.putUInt("last", tdd::today() ? (uint32_t)now : 0);
    prefs.putUInt("files", hd.n);
    prefs.putULong64("bytes", hd.zip);
    prefs.putUChar("mode", hd.mode);
    prefs.end();
  }
  note = bad ? String(bad) + (bad == 1 ? " file" : " files") + " couldn't be read well from the card (the last: " + bn + "): the ZIP is saved, but not that. The microSD may be failing." : String("");
  st = DONE;
  full = true;
}
static String zipName() {
  char d[16] = "";
  time_t now = time(nullptr);
  struct tm t;
  if (tdd::today() && localtime_r(&now, &t)) strftime(d, sizeof d, " %Y-%m-%d", &t);
  return "QuasiPC backup" + String(d) + (hd.mode ? " (only new)" : "") + ".zip";
}
static void handleGet() {
#ifdef BACKUP_SELFTEST
  if (server.arg("test") != "1")
#endif
  if (!need(P_ADMIN)) return;
  if ((st != READY && st != SEND && st != WAITEND && st != DONE) || strtoul(server.arg("id").c_str(), nullptr, 10) != hd.id) {
    server.send(410, "text/plain", "This backup is not ready any more: open Backup and prepare it again");
    return;
  }
  uint64_t from = 0, to = hd.zip - 1;
  String r = server.header("Range");
  bool part = false;
  if (r.startsWith("bytes=") && r.indexOf(',') < 0 && isdigit((uint8_t)r[6])) {   // from a byte on (or to another)
    from = strtoull(r.c_str() + 6, nullptr, 10);
    int m = r.indexOf('-');
    if (m > 0 && m + 1 < (int)r.length()) to = min(to, (uint64_t)strtoull(r.c_str() + m + 1, nullptr, 10));
    part = true;
    if (from >= hd.zip || to < from) {
      server.sendHeader("Content-Range", "bytes */" + String((unsigned long long)hd.zip));
      server.send(416, "text/plain", "");
      return;
    }
  }
  sendEnd();                                     // the same download asked again: the new one goes on
  zs = new (std::nothrow) bkz::Stream(card);
  if (!zs || !zs->seek(from)) { sendEnd(); st = READY; server.send(503, "text/plain", "Not enough memory right now: try again"); return; }
  // the server's own answers count at most 4 GB: written here, and the connection stays with the app
  cl = server.client();
  String h = String(part ? "HTTP/1.1 206 Partial Content" : "HTTP/1.1 200 OK") + "\r\nContent-Type: application/zip\r\nContent-Disposition: attachment; filename=\"" + zipName() +
             "\"\r\nContent-Length: " + String((unsigned long long)(to - from + 1)) + "\r\nAccept-Ranges: bytes\r\nETag: \"" + String(hd.id) +
             "\"\r\nCache-Control: no-store\r\nConnection: close\r\n" +
             (part ? "Content-Range: bytes " + String((unsigned long long)from) + "-" + String((unsigned long long)to) + "/" + String((unsigned long long)hd.zip) + "\r\n" : String("")) + "\r\n";
  cl.setNoDelay(true);
  cl.write((const uint8_t *)h.c_str(), h.length());
  toSend = to - from + 1;
  if (!from) top = 0;
  movedAt = spAt = millis();
  spBytes = sentAll;
  note = "";
  st = SEND;
  full = true;
}
static void sendTick() {
  uint32_t t0 = millis();
  int fd = cl.fd();
  while (millis() - t0 < 45) {
    if (bp == bn) {
      if (!toSend) {                             // all of it: wait for the other side to have it
        shutdown(fd, SHUT_WR);
        st = WAITEND;
        endAt = millis();
        return;
      }
      bn = zs->fill(buf, (size_t)min((uint64_t)BUFSZ, toSend));
      bp = 0;
      if (!bn) { broke("A file on the card changed (" + String(zs->name()) + "): prepare the backup again"); return; }
      toSend -= bn;
    }
    int k = send(fd, buf + bp, bn - bp, MSG_DONTWAIT);
    if (k > 0) {
      bp += k; sentAll += k; movedAt = millis();
      top = max(top, zs->pos - (bn - bp));
      continue;
    }
    if (k < 0 && errno != EAGAIN && errno != EWOULDBLOCK) { broke("The download stopped. In the browser's downloads tap Resume: it goes on from where it was. Or download it again."); return; }
    if (millis() - movedAt > 600000UL) { broke("Nobody took the download for 10 minutes (paused?). Tap Resume in the browser's downloads."); return; }
    fd_set w;
    FD_ZERO(&w);
    FD_SET(fd, &w);
    timeval tv = {0, 4000};
    select(fd + 1, nullptr, &w, nullptr, &tv);
    if (millis() - movedAt > 400) return;        // slow or paused: the rest of the board first
  }
}
static void waitTick() {
  uint8_t x[32];
  int k = recv(cl.fd(), x, sizeof x, MSG_DONTWAIT);
  bool end = zs && zs->pos == hd.zip;            // up to the last byte of the ZIP (not a piece in the middle)
  if (k == 0 || (k < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno == ENOTCONN) || millis() - endAt > 20000) {
    if (end) backupDone(); else { sendEnd(); st = READY; full = true; }
  } else if (k < 0 && errno != EAGAIN && errno != EWOULDBLOCK) broke("The download stopped just before the end. Tap Resume in the browser's downloads.");
}

// ---------- the screen ----------
static uint32_t drawAt = 0;
static BigText bigPct;
static int percent() {
  if (st == READ) return cntBytes ? (int)min((uint64_t)99, doneBytes * 100 / cntBytes) : 99;
  if (st == SEND || st == WAITEND) return hd.zip ? (int)min((uint64_t)99, top * 100 / hd.zip) : 0;
  return st == DONE ? 100 : 0;
}
static uint32_t etaS() { return st == SEND && speed > 1000 ? (uint32_t)((hd.zip - min(hd.zip, top)) / speed) : 0; }
static String span(uint32_t s) { return s < 90 ? String(s) + " s" : s < 5400 ? String((s + 30) / 60) + " min" : String(s / 3600) + " h " + String(s % 3600 / 60) + " min"; }
static void draw() {
  if (!hasScreen || !screenOn) return;
  int k = K();
  if (full) {
    full = false;
    gfx->fillScreen(RGB565_BLACK);
    bigPct.last = "";
    const char *t = st == COUNT || st == READ ? "BACKUP: LOOKING" : st == SEND || st == WAITEND ? "BACKUP: SAVING" : "BACKUP";
    lcdText(t, 1, 1, k, k, C_MID, RGB565_BLACK);
    if (st >= READY) { String z = fmtSize(hd.zip); lcdText(z, W - (int)z.length() * 6 * k - 1, 1, k, k, C_FG, RGB565_BLACK); }
  }
  int p = percent();
  String s = st == IDLE ? "HELLO" : st == COUNT ? "..." : st == READY ? (top ? "PAUSED" : "READY") : st == DONE ? (note.length() ? "CHECK" : "DONE") : String(p) + "%";
  int sx = min(4 * k, (W - 4) / ((int)s.length() * 6));
  bigText(bigPct, s, (W - (int)s.length() * 6 * sx) / 2, 13 * k, sx, 4 * k, st == IDLE ? C_DIM : C_HI, false);
  if (st != IDLE) {
    int by = 48 * k, bw = (W - 4) * (st == READY && top ? (int)(top * 100 / hd.zip) : p) / 100;
    gfx->fillRect(2, by, bw, 5 * k, C_FG);
    gfx->fillRect(2 + bw, by, W - 4 - bw, 5 * k, C_DIM);
  }
  String a, b;
  if (st == IDLE) { a = "your card, safe in one ZIP"; b = "open it on the phone"; }
  else if (st == COUNT) { a = String(cntFiles) + " files"; b = fmtSize(cntBytes); }
  else if (st == READ) { a = lcdStr(baseName(String(cur.name))); b = String(doneFiles) + " of " + String(cntFiles) + " files"; }
  else if (st == READY) { a = String(hd.n) + " files"; b = top ? "resume it on the phone" : "download it on the phone"; }
  else if (st == DONE) { a = String(hd.n) + " files saved"; b = note.length() ? "look at the phone" : "well done!"; }
  else {
    String n = zs ? String(zs->name()) : String("");
    if (n.endsWith("/")) n.remove(n.length() - 1);
    a = n.length() ? lcdStr(baseName(n)) : String("finishing");
    char t[24];
    snprintf(t, sizeof t, "%.2f MB/s", speed / 1048576.0f);
    b = String(t) + (etaS() ? "  " + span(etaS()) : String(""));
  }
  static String la, lb;
  static int lw = 0;
  if (a != la || !bigPct.last.length() || lw != st) { la = a; lcdLine(a, 57 * k, C_FG); }
  if (b != lb || lw != st) { lb = b; lcdLine(b, 69 * k, C_HI); }
  lw = st;
}

#include "backup_html.h"

static void start() {
  st = IDLE; note = ""; top = 0; speed = 0; sentAll = spBytes = 0; full = true;
  buf = (uint8_t *)malloc(BUFSZ);
  fil = new (std::nothrow) FIL;
  if (sdOk) SD.remove(NEW);
  if (sdOk && readHead(hd) && !hd.done) st = READY;     // prepared and not downloaded: a changed file is noticed while sending
  server.on("/", [] { trackClient(); sendGz("text/html", PAGE_GZ, PAGE_GZ_LEN); });
  server.on("/api/backup", HTTP_GET, [] {
    if (!need(P_ADMIN)) return;
    static const char *N[] = {"idle", "look", "look", "ready", "send", "send", "done"};
    prefs.begin("backup", true);
    uint32_t last = prefs.getUInt("last", 0), lf = prefs.getUInt("files", 0);
    uint64_t lb = prefs.getULong64("bytes", 0);
    int every = prefs.getUShort("every", 30), lm = prefs.getUChar("mode", 0);
    prefs.end();
    Head o;
    bool can = st >= READY ? true : sdOk && readHead(o);   // "only new" needs a backup before
    String j = "{\"sd\":" + String(sdOk ? 1 : 0) + ",\"st\":\"" + N[st] + "\",\"pct\":" + String(percent()) + ",\"note\":\"" + jsonEsc(note) + "\",\"last\":" + String(last) +
               ",\"lf\":" + String(lf) + ",\"lb\":" + String((unsigned long long)lb) + ",\"lm\":" + String(lm) + ",\"every\":" + String(every) + ",\"can\":" + String(can && last ? 1 : 0);
    if (st == COUNT || st == READ)
      j += ",\"cnt\":" + String(st == COUNT ? 1 : 0) + ",\"files\":" + String(cntFiles) + ",\"bytes\":" + String((unsigned long long)cntBytes) + ",\"df\":" + String(doneFiles) + ",\"name\":\"" + jsonEsc(String(cur.name)) + "\"";
    if (st >= READY)
      j += ",\"id\":" + String(hd.id) + ",\"files\":" + String(hd.n) + ",\"bytes\":" + String((unsigned long long)hd.zip) + ",\"mode\":" + String(hd.mode) + ",\"big\":" + String(hd.big) +
           ",\"skipped\":" + String(hd.skipped) + ",\"sn\":\"" + jsonEsc(skippedName) + "\",\"top\":" + String((unsigned long long)top) + ",\"speed\":" + String((uint32_t)speed) + ",\"eta\":" + String(etaS()) +
           ",\"name\":\"" + jsonEsc(zs ? String(zs->name()) : String("")) + "\"";
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", j + "}");
  });
  server.on("/api/backup/folders", HTTP_GET, [] {       // of the card's root, to leave some out
    if (!need(P_ADMIN)) return;
    String j = "[";
    FF_DIR d;
    static FILINFO fi;
    if (sdOk && f_opendir(&d, "0:/") == FR_OK) {
      for (int n = 0; n < 100 && f_readdir(&d, &fi) == FR_OK && fi.fname[0];)
        if (fi.fattrib & AM_DIR && fi.fname[0] != '.' && strcasecmp(fi.fname, "System Volume Information")) { j += String(n ? "," : "") + "\"" + jsonEsc(String(fi.fname)) + "\""; n++; }
      f_closedir(&d);
    }
    server.send(200, "application/json", j + "]");
  });
  server.on("/api/backup/look", HTTP_POST, [] {         // mode=new, apps=0, x=<folder left out> (repeated)
    if (!need(P_ADMIN)) return;
    if (st == SEND || st == WAITEND) { server.send(409, "text/plain", "The backup is being downloaded: stop it first"); return; }
    onlyNew = server.arg("mode") == "new";
    withApps = server.arg("apps") != "0";
    leaveOut.clear();
    for (int i = 0; i < server.args() && leaveOut.size() < 100; i++) if (server.argName(i) == "x") leaveOut.push_back(server.arg(i));
    top = 0;
    scanStart();
    server.send(note.length() ? 507 : 200, "text/plain", note);
  });
  server.on("/api/backup/stop", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    if (st == COUNT || st == READ) { failScan(""); if (readHead(hd) && !hd.done) st = READY; }
    else if (st == SEND || st == WAITEND) broke("Stopped. It can go on: Resume in the browser's downloads.");
    else if (st == DONE || st == READY) { st = IDLE; note = ""; full = true; }
    server.send(200, "text/plain", "");
  });
  server.on("/api/backup/every", HTTP_POST, [] {        // the days after which the NAS reminds; 0: never
    if (!need(P_ADMIN)) return;
    prefs.begin("backup", false);
    prefs.putUShort("every", constrain((int)server.arg("d").toInt(), 0, 365));
    prefs.end();
    server.send(200, "text/plain", "Saved");
  });
  server.on("/api/backup/get", HTTP_GET, handleGet);
}
#ifdef BACKUP_SELFTEST
static void selftest();
#endif
static void tick() {
#ifdef BACKUP_SELFTEST
  selftest();
#endif
  if (st == COUNT || st == READ) scanTick();
  else if (st == SEND) sendTick();
  else if (st == WAITEND) waitTick();
  uint32_t now = millis();
  if (st == SEND && now - spAt >= 2000) {
    float s = (sentAll - spBytes) * 1000.0f / (now - spAt);
    speed = speed ? speed * 0.8f + s * 0.2f : s;
    spBytes = sentAll;
    spAt = now;
  }
  if (full || now - drawAt >= 500) { drawAt = now; draw(); }
}
static void stop() {
  if (st == COUNT || st == READ) { scanEnd(); SD.remove(NEW); }
  sendEnd();
  free(buf); buf = nullptr;
  delete fil; fil = nullptr;
  leaveOut.clear(); leaveOut.shrink_to_fit();
  walk.shrink_to_fit();
  st = IDLE;
}
static void redraw() { full = true; }
#ifdef BACKUP_SELFTEST
#include "backup_selftest.h"
#endif

}  // namespace bk
