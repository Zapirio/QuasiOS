// Shredder: deletes files of the microSD so that the usual recovery programs can't bring them
// back. Used by the NAS (Files > Shred) and by the Vault (the originals it has encrypted).
//
// How: the file (or the whole folder) is first moved to /.sys/shred/<random name>, so it is gone
// from its place at once; then every file is written over IN PLACE with random bytes (opened
// "r+": the same clusters), and only then deleted. One pass: more would only wear the card.
// The name stays in the folder's table after a delete: a dummy with a name of the same shape is
// made and deleted right away, which normally takes the same slots.
// A bit of work per loop, so the pages keep answering. Power cut, app closed: what is in
// /.sys/shred is taken up again the next time the NAS or the Vault runs.
//
// What it can't promise: the card's controller decides where bytes really land, so pieces of the
// old data may survive in spare cells that only a laboratory reads; and copies made before
// (an older version of the file, already deleted) are not touched. Private from the start: Vault.
// Only the microSD: the internal memory (LittleFS) never writes over the same place.
// Included by main.cpp before proc_nas.h and proc_vault.h.
#pragma once
#include <esp_random.h>
#include <ff.h>

namespace shred {

static const char DIR[] = "/.sys/shred";
static const uint32_t CHUNK = 8192;
static bool look = true;                       // there may be something in DIR
static File f;                                 // the file being written over
static String cur;                             // its path
static uint32_t size = 0, pos = 0, done = 0;   // done: files shredded since the start
static uint8_t tries = 0;
static uint8_t *buf = nullptr;
static String err;                             // the last failure, for the page
static uint32_t rs[4];

static uint32_t rnd() {                        // xorshift128, seeded by the chip's generator for each file
  uint32_t t = rs[3], s = rs[0];
  rs[3] = rs[2]; rs[2] = rs[1]; rs[1] = s;
  t ^= t << 11; t ^= t >> 8;
  return rs[0] = t ^ s ^ (s >> 19);
}
static String dirOf(const String &p) { int i = p.lastIndexOf('/'); return i <= 0 ? String("") : p.substring(0, i); }

// The deleted name's slots in the folder's table: taken by a name of the same shape, then freed.
static void scrubName(const String &dir, const String &name) {
  String n;
  for (size_t i = 0; i < name.length(); i++) {
    uint8_t c = name[i];
    if ((c & 0xC0) == 0x80) continue;          // the rest of a character of more bytes
    if (c >= 0xF0) n += "xx";                  // two units in the table
    else if (c >= 0x80) n += 'x';
    else if (isdigit(c)) n += (char)('0' + esp_random() % 10);
    else if (isupper(c)) n += (char)('A' + esp_random() % 26);
    else if (islower(c)) n += (char)('a' + esp_random() % 26);
    else n += (char)c;
  }
  String p = dir + "/" + n;
  if (!n.length() || SD.exists(p)) return;
  File x = SD.open(p, "w");
  if (!x) return;
  x.close();
  SD.remove(p);
}

// Takes p (a file or a folder of the microSD) for shredding; false: it stays where it is.
static bool add(const String &p) {
  if (!sdOk || p.length() < 2) return false;
  File x = SD.open(p);
  if (!x) return false;
  x.close();
  mkdirs(SD, DIR);
  String id;
  do {
    char b[20];
    snprintf(b, sizeof b, "/%08lx%08lx", (unsigned long)esp_random(), (unsigned long)esp_random());
    id = String(DIR) + b;
  } while (SD.exists(id));
  if (!SD.rename(p, id)) return false;
  scrubName(dirOf(p), p.substring(p.lastIndexOf('/') + 1));
  if (!look) err = "";
  look = true;
  storeChanged();
  return true;
}

static void closeFile() { if (f) f.close(); f = File(); }
static void idle() { look = false; free(buf); buf = nullptr; storeChanged(); }
static void stop() { closeFile(); free(buf); buf = nullptr; cur = ""; look = true; }   // taken up again later

// The next file, at any depth; empty folders go on the way. false: nothing left (or stuck).
static bool nextFile() {
  String p = DIR;
  for (int depth = 0; depth < 40; depth++) {
    std::vector<String> c = childBatch(&SD, p, 0, 1);
    if (c.empty()) {
      if (p == DIR) return false;
      if (!SD.rmdir(p)) { err = "a folder can't be deleted"; return false; }
      if (dirOf(p) != DIR) scrubName(dirOf(p), p.substring(p.lastIndexOf('/') + 1));
      return true;                             // cur stays empty: look again at the next step
    }
    p += "/" + c[0];
    File x = SD.open(p);
    bool dir = x && x.isDirectory();
    if (x) x.close();
    if (!dir) { cur = p; tries = 0; return true; }
  }
  err = "too many folders one inside the other";
  return false;
}
static void removeCur(bool clean) {
  String p = cur;
  cur = "";
  if (!SD.remove(p)) { err = "a file can't be deleted (is the card read-only?)"; idle(); return; }
  if (dirOf(p) != DIR) scrubName(dirOf(p), p.substring(p.lastIndexOf('/') + 1));
  if (clean) done++;
  else { err = "a file couldn't be written over: it was only deleted"; Serial.println("shred: " + err); }
}
static void step() {
  if (!cur.length()) { if (!nextFile()) idle(); return; }
  if (!f) {
    f = SD.open(cur, "r+");
    size = f ? f.size() : 0;
    pos = 0;
    if (!f) {
      f_chmod(("0:" + cur).c_str(), 0, AM_RDO);   // marked read-only on a computer: it can't be written over, nor deleted
      if (++tries >= 3) removeCur(false);
      return;
    }
    esp_fill_random(rs, sizeof rs);
    rs[0] |= 1;
  }
  if (pos < size) {
    uint32_t n = min(CHUNK, size - pos);
    for (uint32_t i = 0; i < CHUNK / 4; i++) ((uint32_t *)buf)[i] = rnd();
    if (f.write(buf, n) != n) {                // the card refused: from the start again, 3 times at most
      closeFile();
      if (++tries >= 3) removeCur(false);
      return;
    }
    pos += n;
    if (pos < size) return;
  }
  f.flush();                                   // on the card before its clusters are freed
  closeFile();
  removeCur(true);
}
#ifdef SHRED_SELFTEST
static void selftest();
#endif
static void tick() {
#ifdef SHRED_SELFTEST
  static bool tested = false;
  if (!tested && millis() > 20000 && sdOk) { tested = true; selftest(); }
#endif
  if (!look || !sdOk) return;
  if (!buf && !(buf = (uint8_t *)malloc(CHUNK))) return;   // no memory now: at another loop
  for (uint32_t t0 = millis(); look && millis() - t0 < 30;) step();
}
static bool busy() { return look && sdOk; }
static String json() {
  return "{\"busy\":" + String(busy() ? 1 : 0) + ",\"pct\":" + String(size && f ? (int)((uint64_t)pos * 100 / size) : 0) +
         ",\"done\":" + String(done) + ",\"err\":\"" + err + "\"}";
}

#ifdef SHRED_SELFTEST
#include "shred_selftest.h"
#endif

}  // namespace shred
