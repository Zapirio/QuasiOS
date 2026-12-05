// Checks src/zipfmt.h on a computer: zips a folder the way the board does (two passes per file,
// the central directory kept apart), then Python's zipfile tests and compares it.
//   g++ -std=c++17 -O2 -o /tmp/test_zip tools/test_zip.cpp && /tmp/test_zip <folder> <out.zip>
//   python3 -c "import zipfile,sys; z=zipfile.ZipFile(sys.argv[1]); print(z.testzip() or 'OK')" out.zip
#include "../src/zipfmt.h"
#include <dirent.h>
#include <sys/stat.h>
#include <cstdio>
#include <string>
#include <vector>

static FILE *out;
static std::vector<uint8_t> cd;
static uint32_t off = 0, n = 0;
static uint64_t dataBytes = 0, nameBytes = 0;
static void put(const void *p, size_t len) { fwrite(p, 1, len, out); off += len; }

static void entry(const std::string &path, const std::string &name, bool dir, uint32_t size, time_t mt) {
  uint8_t h[64], buf[4096];
  uint32_t crc = 0;
  if (!dir) {
    FILE *f = fopen(path.c_str(), "rb");
    size_t r;
    while ((r = fread(buf, 1, sizeof buf, f)) > 0) crc = zipfmt::crc32(crc, buf, r);
    fclose(f);
  }
  uint16_t tm, dt;
  zipfmt::dosTime(mt, tm, dt);
  uint32_t at = off;
  dataBytes += size;
  nameBytes += name.size();
  put(h, zipfmt::local(h, crc, size, tm, dt, name.size()));
  put(name.data(), name.size());
  if (!dir) {
    FILE *f = fopen(path.c_str(), "rb");
    size_t r;
    while ((r = fread(buf, 1, sizeof buf, f)) > 0) put(buf, r);
    fclose(f);
  }
  size_t k = zipfmt::central(h, crc, size, tm, dt, name.size(), at, dir);
  cd.insert(cd.end(), h, h + k);
  cd.insert(cd.end(), name.begin(), name.end());
  n++;
}
static void walk(const std::string &path, const std::string &rel) {
  entry(path, rel + "/", true, 0, 0);
  DIR *d = opendir(path.c_str());
  for (dirent *e; (e = readdir(d));) {
    std::string nm = e->d_name;
    if (nm[0] == '.') continue;
    std::string p = path + "/" + nm;
    struct stat st;
    stat(p.c_str(), &st);
    if (S_ISDIR(st.st_mode)) walk(p, rel + "/" + nm);
    else entry(p, rel + "/" + nm, false, st.st_size, st.st_mtime);
  }
  closedir(d);
}
int main(int argc, char **argv) {
  out = fopen(argv[2], "wb");
  std::string root = argv[1];
  walk(root, root.substr(root.find_last_of('/') + 1));
  uint32_t cdOff = off;
  put(cd.data(), cd.size());
  uint8_t h[32];
  put(h, zipfmt::end(h, n, cd.size(), cdOff));
  fclose(out);
  printf("%u entries, %u bytes; zipfmt::total says %llu: %s\n", n, off, (unsigned long long)zipfmt::total(n, dataBytes, nameBytes),
         zipfmt::total(n, dataBytes, nameBytes) == off ? "exact" : "WRONG");
  return zipfmt::total(n, dataBytes, nameBytes) == off ? 0 : 1;
}
