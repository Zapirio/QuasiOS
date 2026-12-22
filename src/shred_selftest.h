// Temporary on-board test of the shredder (build with -DSHRED_SELFTEST): files full of a
// marker, then the card's raw sectors (every cluster of each file) are read to see what is left.
typedef std::vector<uint32_t> Secs;            // first sector of each cluster
static uint32_t csz = 0;
static Secs where(const String &p) {
  Secs v;
  FIL x;
  if (f_open(&x, ("0:" + p).c_str(), FA_READ) != FR_OK) return v;
  FATFS *fs = x.obj.fs;
  csz = fs->csize;
  for (FSIZE_t o = 0; o < f_size(&x); o += (FSIZE_t)csz * 512) {
    if (f_lseek(&x, o + 1) != FR_OK) break;
    v.push_back(fs->database + (x.clust - 2) * csz);
  }
  f_close(&x);
  return v;
}
static uint32_t dirSec(const String &p) {
  FF_DIR d;
  if (f_opendir(&d, ("0:" + p).c_str()) != FR_OK) return 0;
  uint32_t s = d.obj.fs->database + (d.obj.sclust - 2) * d.obj.fs->csize;
  f_closedir(&d);
  return s;
}
static uint32_t hits(const Secs &v, uint32_t max, const char *m, size_t ml, uint32_t *total = nullptr) {
  static uint8_t s[512];
  uint32_t h = 0, n = 0;
  for (uint32_t a : v) for (uint32_t i = 0; i < csz && n < max; i++, n++) {
    if (!SD.readRAW(s, a + i)) { Serial.println("SHTEST raw read failed"); return 0xFFFFFFFF; }
    for (size_t k = 0; k + ml <= 512; k++) if (!memcmp(s + k, m, ml)) { h++; break; }
  }
  if (total) *total = n;
  return h;
}
static void mk(const String &p, uint32_t kb) {
  File x = SD.open(p, "w");
  static char b[1024];
  for (int i = 0; i < 1024; i += 16) memcpy(b + i, "QSECRET-MARKER-!", 16);
  for (uint32_t i = 0; i < kb; i++) x.write((uint8_t *)b, 1024);
  x.close();
}
static uint32_t run() { uint32_t t = millis(); while (look && millis() - t < 60000) { tick(); delay(1); } return millis() - t; }
static void selftest() {
  static const char N1[] = {'M', 0, 'y', 0, ' ', 0, 'P', 0}, N2[] = {'I', 0, 'n', 0, 'n', 0, 'e', 0}, N3[] = {'C', 0, 'o', 0, 'n', 0, 't', 0};
  const char *M = "SECRET-MARKER";
  const String A = "/shtest/My Private Diary.txt", B = "/shtest/Sub Folder/Inner Secret Name.txt", C = "/shtest/Control Deleted Only.txt";
  SD.mkdir("/shtest");
  SD.mkdir("/shtest/Sub Folder");
  mk(A, 2048); mk(B, 30); mk(C, 64);
  Secs a = where(A), b = where(B), c = where(C), d = {dirSec("/shtest")}, e = {dirSec("/shtest/Sub Folder")};
  uint32_t t;
  Serial.printf("SHTEST before: file %lu/4096 inner %lu/60 control %lu/128, names %lu %lu %lu\n", hits(a, 4096, M, 13), hits(b, 60, M, 13), hits(c, 128, M, 13), hits(d, 64, N1, 8), hits(e, 64, N2, 8), hits(d, 64, N3, 8));
  bool ok = add(A);
  tick();                                      // a piece, then "the power goes": taken up again
  uint32_t half = pos;
  stop();
  Serial.printf("SHTEST cut at %lu bytes, waiting %u\n", half, (unsigned)childBatch(&SD, DIR, 0).size());
  uint32_t ms = run();
  uint32_t h = hits(a, 4096, M, 13, &t);
  Serial.printf("SHTEST file ok %d, 2 MB in %lu ms, marker %lu/%lu, name %lu, err '%s'\n", ok, ms, h, t, hits(d, 64, N1, 8), err.c_str());
  ok = add("/shtest/Sub Folder");
  ms = run();
  Serial.printf("SHTEST folder ok %d in %lu ms, marker %lu/60, inner name %lu, left %u, done %lu, err '%s'\n", ok, ms, hits(b, 60, M, 13), hits(e, 64, N2, 8), (unsigned)childBatch(&SD, DIR, 0).size(), done, err.c_str());
  SD.remove(C);
  Serial.printf("SHTEST control (plain delete): marker %lu/128, name %lu\n", hits(c, 128, M, 13), hits(d, 64, N3, 8));
  SD.rmdir("/shtest");
  Serial.println("SHTEST end");
}
