// Checks src/bkzip.h on a computer: a made-up card (folders, empty files, files left out, accents),
// zipped whole and then again in pieces from random bytes (a download that breaks and goes on):
// the same bytes must come out. Python's zipfile and unzip then open it.
//   g++ -std=c++17 -O2 -o /tmp/t tools/test_bkzip.cpp && /tmp/t out.zip [MB of two more big files]
//   ZIP64 on a small archive: add -DBKZ_LIM=100000 -DBKZ_MAXN=50
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "../src/bkzip.h"
using namespace bkz;

static uint8_t byteAt(uint32_t seed, uint32_t i) { return seed ? (uint8_t)((i * 2654435761u + seed * 40503u) >> 13) : 0; }
struct F { std::string n; uint32_t size, seed; uint8_t fl; uint32_t crc; };
static std::vector<F> card;
struct Src : Source {
  size_t i = 0;
  const F *f = nullptr;
  uint32_t p = 0;
  bool rewind() override { i = 0; return true; }
  bool next(Entry &e) override {
    if (i >= card.size()) return false;
    const F &c = card[i++];
    e.size = c.size; e.crc = c.crc; e.flags = c.fl;
    e.dos = (uint32_t)(((2026 - 1980) << 9) | (12 << 5) | 21) << 16 | (22 << 11);
    e.len = c.n.size();
    memcpy(e.name, c.n.c_str(), e.len + 1);
    return true;
  }
  bool open(const Entry &e, uint32_t from) override {
    for (auto &c : card) if (c.n == e.name) { f = &c; p = from; return true; }
    return false;
  }
  int read(uint8_t *b, size_t n) override {
    if (n > f->size - p) n = f->size - p;
    if (n > 4096) n = 4096;
    if (!f->seed) memset(b, 0, n); else for (size_t k = 0; k < n; k++) b[k] = byteAt(f->seed, p + k);
    p += n;
    return n;
  }
  void close() override { f = nullptr; }
};
static void add(const std::string &n, uint32_t size, uint32_t seed, bool in) {
  uint32_t c = 0;
  uint8_t b[4096] = {0};
  for (uint32_t p = 0; p < size;) {
    uint32_t k = size - p < 4096 ? size - p : 4096;
    if (seed) for (uint32_t q = 0; q < k; q++) b[q] = byteAt(seed, p + q);
    c = zipfmt::crc32(c, b, k);
    p += k;
  }
  card.push_back({n, size, seed, (uint8_t)((n.back() == '/' ? F_DIR : 0) | (in ? F_IN : 0)), c});
}
int main(int argc, char **argv) {
  srand(7);
  bool keep = argc <= 2;
  add("Foto/", 0, 0, true);
  for (int i = 1; i < 120; i++) add("Foto/perché " + std::to_string(i) + ".jpg", i % 7 ? rand() % 9000 : 0, i, i % 11 != 0);
  add(".sys/", 0, 0, true);
  add(".sys/notes/", 0, 0, true);
  add(".sys/notes/una nota.md", 777, 5, true);
  if (!keep) {
    for (int i = 0; i < 2; i++) add("big" + std::to_string(i) + ".bin", (uint32_t)atoi(argv[2]) * 1048576u, 0, true);
    add("after the big ones.txt", 5000, 9, true);
  }
  Total t;
  for (auto &c : card) { Entry e; e.size = c.size; e.len = c.n.size(); if (c.fl & F_IN) t.add(e); }
  Src s;
  auto *z = new Stream(s);
  z->start();
  FILE *o = fopen(argv[1], "wb");
  static uint8_t b[1 << 16], b2[1 << 16];
  size_t n;
  uint64_t tot = 0;
  std::vector<uint8_t> all;
  while ((n = z->fill(b, 1 + rand() % sizeof b))) {
    bool zero = true;
    for (size_t k = 0; k < n && zero; k++) zero = !b[k];
    if (zero) fseeko(o, n, SEEK_CUR); else fwrite(b, 1, n, o);   // zeros: a hole, no room on the disk
    if (keep) all.insert(all.end(), b, b + n);
    tot += n;
  }
  fclose(o);
  printf("entries %u, zip %llu, foretold %llu, zip64 %d, bad %u\n", t.n, (unsigned long long)tot, (unsigned long long)t.zip(), t.big(), z->bad);
  if (tot != t.zip() || z->bad) return 1;
  FILE *r = fopen(argv[1], "rb");
  int rounds = keep ? 4000 : 300;
  for (int k = 0; k < rounds; k++) {
    uint64_t at = k < rounds / 4 ? tot - rand() % 9000 : (uint64_t)(rand() / 2147483648.0 * (tot + 1));
    if (!z->seek(at)) return 2;
    size_t w = z->fill(b2, 1 + rand() % 20000);
    if (w > tot - at || (w == 0) != (at == tot)) return 3;
    fseeko(r, at, SEEK_SET);
    if (fread(b, 1, w, r) != w || memcmp(b, b2, w)) { printf("differs from byte %llu\n", (unsigned long long)at); return 4; }
  }
  if (z->seek(tot + 1)) return 5;
  printf("%d resumes from random bytes: the same bytes\n", rounds);
  return 0;
}
