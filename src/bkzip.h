// The ZIP of a backup (proc_backup.h), made while it is sent and never kept anywhere: its bytes
// come from a list of the files (the index) and from the files themselves. The same index always
// gives the same bytes, so the size is known before, and a download that broke can go on from any
// byte (seek). Stored entries like zipfmt.h, plus ZIP64 for more than 4 GB or 65535 files (each
// file stays under 4 GB: FAT32), which Windows, macOS, Linux and 7-Zip open.
// No Arduino here, so tools/test_bkzip.cpp can check it on a computer.
#pragma once
#include <string.h>
#include "zipfmt.h"

namespace bkz {

#ifndef BKZ_LIM
#define BKZ_LIM 0xFFFFFFFFull      // from here on the 32-bit fields are not enough (the test makes it small)
#endif
#ifndef BKZ_MAXN
#define BKZ_MAXN 65534u
#endif
static const size_t NAMEMAX = 600;

// A file or folder of the index. dos: its date and time as FAT keeps them (date << 16 | time).
enum : uint8_t { F_DIR = 1, F_IN = 2, F_SAVED = 4 };   // a folder; goes in this ZIP; was in a backup already, as it is now
struct Entry { uint32_t size = 0, crc = 0, dos = 0; uint8_t flags = 0; uint16_t len = 0; char name[NAMEMAX + 2]; };   // name: no "/" first; a folder ends with "/"

// Where the entries and the files come from
struct Source {
  virtual bool rewind() = 0;                               // the index from its first entry
  virtual bool next(Entry &e) = 0;                         // false: no more
  virtual bool open(const Entry &e, uint32_t from) = 0;    // false: can't be read, or not the file it was
  virtual int read(uint8_t *b, size_t n) = 0;
  virtual void close() = 0;
  virtual uint32_t crc(uint32_t c, const uint8_t *b, size_t n) { return zipfmt::crc32(c, b, n); }
};

static uint64_t entrySize(const Entry &e) { return zipfmt::LOCAL + e.len + (uint64_t)e.size; }
static size_t centralSize(const Entry &e, uint64_t at) { return zipfmt::CENTRAL + e.len + (at >= BKZ_LIM ? 12 : 0); }

// Counts what goes in (while the index is written): the size of the ZIP
struct Total {
  uint32_t n = 0;
  uint64_t bytes = 0, off = 0, cd = 0;
  void add(const Entry &e) { n++; bytes += e.size; cd += centralSize(e, off); off += entrySize(e); }
  bool big() const { return n > BKZ_MAXN || off >= BKZ_LIM || cd >= BKZ_LIM; }
  uint64_t zip() const { return off + cd + (big() ? 56 + 20 : 0) + zipfmt::END; }
};

class Stream {
  Source &s;
  Entry e;
  enum { LOCALS, CENTRALS, FINISHED } ph = LOCALS;
  uint8_t h[zipfmt::CENTRAL + NAMEMAX + 120];
  size_t hn = 0, hp = 0;                 // the header being sent
  uint32_t left = 0, crc = 0;            // the data of the file being sent
  bool isOpen = false, whole = true, broken = false;
  Total t;
  uint64_t at = 0;                       // the offset of the next entry of the central directory

  static void put64(uint8_t *p, uint64_t v) { zipfmt::w32(p, (uint32_t)v); zipfmt::w32(p + 4, (uint32_t)(v >> 32)); }
  bool nextIn() { while (s.next(e)) if (e.flags & F_IN) return true; return false; }
  void header() {                        // the next header, and its file if it has one
    hp = hn = 0;
    if (ph == LOCALS) {
      if (nextIn()) {
        hn = zipfmt::local(h, e.crc, e.size, (uint16_t)e.dos, (uint16_t)(e.dos >> 16), e.len);
        memcpy(h + hn, e.name, e.len);
        hn += e.len;
        t.add(e);
        left = e.size; crc = 0; whole = true; broken = false;
        return;
      }
      ph = CENTRALS;
      at = 0;
      s.rewind();
    }
    if (ph == CENTRALS) {
      if (nextIn()) {
        bool far = at >= BKZ_LIM;
        hn = zipfmt::central(h, e.crc, e.size, (uint16_t)e.dos, (uint16_t)(e.dos >> 16), e.len, far ? 0xFFFFFFFFu : (uint32_t)at, e.flags & F_DIR);
        memcpy(h + hn, e.name, e.len);
        hn += e.len;
        if (far) {                       // the real offset in a ZIP64 field after the name
          zipfmt::w16(h + 6, 45); zipfmt::w16(h + 30, 12);
          zipfmt::w16(h + hn, 1); zipfmt::w16(h + hn + 2, 8); put64(h + hn + 4, at);
          hn += 12;
        }
        at += entrySize(e);
        return;
      }
      if (t.big()) {
        uint8_t *p = h;
        zipfmt::w32(p, 0x06064b50); put64(p + 4, 44); zipfmt::w16(p + 12, (3 << 8) | 45); zipfmt::w16(p + 14, 45);
        zipfmt::w32(p + 16, 0); zipfmt::w32(p + 20, 0); put64(p + 24, t.n); put64(p + 32, t.n); put64(p + 40, t.cd); put64(p + 48, t.off);
        p += 56;
        zipfmt::w32(p, 0x07064b50); zipfmt::w32(p + 4, 0); put64(p + 8, t.off + t.cd); zipfmt::w32(p + 16, 1);
        hn = 76;
      }
      zipfmt::end(h + hn, t.big() ? 0xFFFF : t.n, t.big() ? 0xFFFFFFFFu : (uint32_t)t.cd, t.big() ? 0xFFFFFFFFu : (uint32_t)t.off);
      hn += zipfmt::END;
      ph = FINISHED;
    }
  }
  void shut() { if (isOpen) { s.close(); isOpen = false; } }

 public:
  uint64_t pos = 0;                      // how much of the ZIP has been given
  uint32_t bad = 0;                      // files that couldn't be read well (zeros in their place, or another CRC)
  char badName[80] = "";                 // the last of them
  bool changed = false;                  // a file is not the one of the index any more: the ZIP can't go on
  explicit Stream(Source &src) : s(src) {}
  ~Stream() { shut(); }
  const char *name() const { return ph == LOCALS && e.len ? e.name : ""; }

  void start() { shut(); ph = LOCALS; hn = hp = 0; left = 0; t = Total(); at = 0; pos = 0; changed = false; e.len = 0; e.name[0] = 0; s.rewind(); }

  // The next bytes (at most n); 0 at the end, or when `changed`
  size_t fill(uint8_t *b, size_t n) {
    size_t k = 0;
    while (k < n && !changed) {
      if (hp < hn) { size_t c = hn - hp < n - k ? hn - hp : n - k; memcpy(b + k, h + hp, c); hp += c; k += c; continue; }
      if (left) {
        if (!isOpen && !broken) {
          if (s.open(e, e.size - left)) isOpen = true;
          else { changed = true; break; }
        }
        size_t c = left < n - k ? left : n - k;
        int r = broken ? 0 : s.read(b + k, c);
        if (r <= 0) { broken = true; memset(b + k, 0, c); r = (int)c; }   // the card can't read it: the archive stays whole
        crc = s.crc(crc, b + k, r);
        k += r;
        left -= r;
        if (!left) {
          shut();
          if (broken || (whole && crc != e.crc)) { bad++; strncpy(badName, e.name, sizeof badName - 1); badName[sizeof badName - 1] = 0; }
        }
        continue;
      }
      if (ph == FINISHED) break;
      header();
    }
    pos += k;
    return k;
  }
  // Goes to a byte of the ZIP: the files before it are not read
  bool seek(uint64_t to) {
    start();
    while (pos < to) {
      if (hp < hn) { size_t c = hn - hp; if (c > to - pos) c = (size_t)(to - pos); hp += c; pos += c; continue; }
      if (left) { uint32_t c = left; if (c > to - pos) { c = (uint32_t)(to - pos); whole = false; } left -= c; pos += c; continue; }
      if (ph == FINISHED) return false;
      header();
    }
    return true;
  }
};

}  // namespace bkz
