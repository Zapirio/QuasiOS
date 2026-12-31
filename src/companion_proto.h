// QuasiOS Companion: the wire protocol between QuasiOS (the main board, e.g. an ESP32-S3)
// and a classic ESP32 running the Companion firmware (src/companion/), on one UART.
// Shared by both sides: change it here and both stay in step (COMPANION_PROTO).
//
// A frame: SOF, type, id (2 bytes, little endian), length (2 bytes, LE), payload, CRC-8.
// The CRC (polynomial 0x07, start 0) covers type, id, length and payload. A frame with a
// bad CRC is dropped; the reader then looks for the next SOF.
//
// Main board -> Companion          Companion -> main board
//   HELLO   text: who asks           R_HELLO  text "key=value;..." (name, ver, proto, mac, bt, lua, heap)
//   PING                             R_PONG
//   BT_SCAN  [secs]                  R_FOUND  rssi (int8), audio (u8), mac (6), name   (one per device)
//                                    R_SCANNED                                         (the scan is over)
//   BT_CONNECT  mac (6) or a name    R_BT     state (u8), mac (6), name                (on every change)
//   BT_DISCONNECT, BT_FORGET, BT_STATUS
//   AU_START  rate (u32 LE)          the Companion listens to the main board's I2S (it is the clock
//   AU_STOP                          master) and sends it to the Bluetooth speaker
//   JOB_RUN (id)  secs (u16), code length (u32), code, input as JSON
//                                    R_DONE (id)  ok (u8), ms (u32), the result as JSON or the error
//   JOB_CANCEL (id)                  R_LOG  (id)  a line printed by a job, or by the Companion (id 0)
//                                    R_SLEEP      it goes to sleep now (light sleep, Bluetooth off) (idle; only if the HELLO
//                                                 said "wake=1": the main board can wake it)
// Sleep: a Companion whose main board can wake it (HELLO "...;wake=1") sleeps when nothing
// needs it (no speaker playing, no job, no scan) for a while. The main board wakes it with
// a high pulse on the Companion's I2S data pin (GPIO35, an RTC pin), holds that pin low
// otherwise, and sends again what it asked meanwhile once R_HELLO comes back.
#pragma once
#include <stdint.h>
#include <stddef.h>

#define COMPANION_PROTO 1

namespace cmpp {

static const uint32_t BAUD = 921600;
static const uint8_t SOF = 0xC5;
static const uint16_t MAXPAY = 8192;             // the biggest payload (a job's code + input, or its result)

enum : uint8_t {
  HELLO = 0x01, PING = 0x02,
  BT_SCAN = 0x10, BT_CONNECT = 0x11, BT_DISCONNECT = 0x12, BT_FORGET = 0x13, BT_STATUS = 0x14,
  AU_START = 0x18, AU_STOP = 0x19,
  JOB_RUN = 0x20, JOB_CANCEL = 0x21,
  R_HELLO = 0x81, R_PONG = 0x82, R_LOG = 0x83, R_SLEEP = 0x84,
  R_FOUND = 0x90, R_SCANNED = 0x91, R_BT = 0x92,
  R_DONE = 0xA0,
};
// R_BT states
enum : uint8_t { BT_IDLE = 0, BT_CONNECTING = 1, BT_CONNECTED = 2, BT_PLAYING = 3 };

static inline uint8_t crc8(uint8_t c, uint8_t b) {
  c ^= b;
  for (int i = 0; i < 8; i++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x07) : (uint8_t)(c << 1);
  return c;
}

// Builds a frame in `out` (6 + n + 1 bytes); returns its size.
static inline size_t frame(uint8_t *out, uint8_t type, uint16_t id, const uint8_t *p, uint16_t n) {
  out[0] = SOF; out[1] = type; out[2] = id & 255; out[3] = id >> 8; out[4] = n & 255; out[5] = n >> 8;
  uint8_t c = 0;
  for (int i = 1; i < 6; i++) c = crc8(c, out[i]);
  for (uint16_t i = 0; i < n; i++) { out[6 + i] = p[i]; c = crc8(c, p[i]); }
  out[6 + n] = c;
  return 7 + (size_t)n;
}

// The reader: give it bytes one at a time; true when a whole, good frame is in it.
struct Reader {
  uint8_t *buf = nullptr;                        // the payload (MAXPAY bytes, given by the owner)
  uint8_t type = 0; uint16_t id = 0, len = 0;
  uint8_t st = 0, crc = 0; uint16_t got = 0;
  uint32_t bad = 0;                              // frames dropped (bad CRC or too long)
  bool put(uint8_t b) {
    switch (st) {
      case 0: if (b == SOF) { st = 1; crc = 0; } return false;
      case 1: type = b; crc = crc8(crc, b); st = 2; return false;
      case 2: id = b; crc = crc8(crc, b); st = 3; return false;
      case 3: id |= (uint16_t)b << 8; crc = crc8(crc, b); st = 4; return false;
      case 4: len = b; crc = crc8(crc, b); st = 5; return false;
      case 5: len |= (uint16_t)b << 8; crc = crc8(crc, b); got = 0;
        if (len > MAXPAY) { bad++; st = 0; return false; }
        st = len ? 6 : 7; return false;
      case 6: buf[got++] = b; crc = crc8(crc, b); if (got == len) st = 7; return false;
      default:
        st = 0;
        if (b != crc) { bad++; return false; }
        return true;
    }
  }
};

}  // namespace cmpp
