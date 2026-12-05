// ZIP archives written while they are sent (the NAS, "Download as ZIP"): the pieces of the format.
// No Arduino here, so tools/test_zip.cpp can check it on a computer.
// "Stored" entries (no compression: photos and videos don't shrink, and the board has no time to
// spare), sizes and CRC in the local header (the CRC is computed first: no data descriptors,
// which some unzippers refuse for stored entries), names in UTF-8 (flag 11). No ZIP64: at most
// 65535 entries and 4 GB in all (zipfmt::fits).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <time.h>

namespace zipfmt {

static uint32_t crc32(uint32_t crc, const uint8_t *p, size_t n) {   // the usual CRC-32 (zlib), 4 bits at a time
  static const uint32_t T[16] = {0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4, 0x4DB26158, 0x5005713C,
                                 0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C, 0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C};
  crc = ~crc;
  while (n--) {
    crc ^= *p++;
    crc = (crc >> 4) ^ T[crc & 15];
    crc = (crc >> 4) ^ T[crc & 15];
  }
  return ~crc;
}

static void dosTime(time_t t, uint16_t &tm, uint16_t &dt) {   // MS-DOS date and time (local); 1980-01-01 if unknown
  struct tm g;
  if (t < 315532800 || !localtime_r(&t, &g) || g.tm_year < 80) { tm = 0; dt = (1 << 5) | 1; return; }
  tm = (uint16_t)((g.tm_hour << 11) | (g.tm_min << 5) | (g.tm_sec / 2));
  dt = (uint16_t)(((g.tm_year - 80) << 9) | ((g.tm_mon + 1) << 5) | g.tm_mday);
}

static void w16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
static void w32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

static const size_t LOCAL = 30, CENTRAL = 46, END = 22;

// The local header (30 bytes; the name follows it, then the data).
static size_t local(uint8_t *h, uint32_t crc, uint32_t size, uint16_t tm, uint16_t dt, uint16_t nameLen) {
  w32(h, 0x04034b50); w16(h + 4, 20); w16(h + 6, 0x0800); w16(h + 8, 0);   // version 2.0, UTF-8 names, stored
  w16(h + 10, tm); w16(h + 12, dt); w32(h + 14, crc); w32(h + 18, size); w32(h + 22, size);
  w16(h + 26, nameLen); w16(h + 28, 0);
  return LOCAL;
}
// Its entry in the central directory (46 bytes; the name follows). dir: a folder ("name/").
static size_t central(uint8_t *h, uint32_t crc, uint32_t size, uint16_t tm, uint16_t dt, uint16_t nameLen, uint32_t offset, bool dir) {
  w32(h, 0x02014b50); w16(h + 4, (3 << 8) | 20); w16(h + 6, 20); w16(h + 8, 0x0800); w16(h + 10, 0);   // made on "Unix": keeps the modes
  w16(h + 12, tm); w16(h + 14, dt); w32(h + 16, crc); w32(h + 20, size); w32(h + 24, size);
  w16(h + 28, nameLen); w16(h + 30, 0); w16(h + 32, 0); w16(h + 34, 0); w16(h + 36, 0);
  w32(h + 38, dir ? (0040755u << 16) | 0x10 : (0100644u << 16)); w32(h + 42, offset);
  return CENTRAL;
}
// The end of the archive (22 bytes).
static size_t end(uint8_t *h, uint16_t entries, uint32_t cdSize, uint32_t cdOffset) {
  w32(h, 0x06054b50); w16(h + 4, 0); w16(h + 6, 0); w16(h + 8, entries); w16(h + 10, entries);
  w32(h + 12, cdSize); w32(h + 16, cdOffset); w16(h + 20, 0);
  return END;
}
// The exact size of the ZIP of `entries` entries holding `bytes` of data, with `names` bytes of
// names in all (known before writing it: the network drive announces it).
static uint64_t total(uint32_t entries, uint64_t bytes, uint64_t names) {
  return bytes + entries * (uint64_t)(LOCAL + CENTRAL) + 2 * names + END;
}
// Whether they fit in a ZIP without ZIP64.
static bool fits(uint32_t entries, uint64_t bytes, uint64_t names) { return entries <= 65535 && total(entries, bytes, names) < 0xFFFFFFFFull; }

}  // namespace zipfmt
