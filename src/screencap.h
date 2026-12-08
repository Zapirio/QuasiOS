// Screen Recorder, the board side: a copy of the screen in RAM, for other devices to see
// and record it (/screen, the page in screen_html.h; /os/screen.bmp, a picture).
//
// The LCD can't be read back (its data line only goes to it), so the copy is made on the
// way there: the screen's SPI bus is wrapped in MirrorBus, which passes everything on and,
// only while someone watches, follows the ST7735/ST7789 commands (column and row window,
// memory write) and puts each pixel in a W x H RGB565 buffer. Everything that reaches the
// screen goes through the bus: the gfx calls of every app, the canvases of the games and
// of script apps, the intro animations (flushIndexed, flushRows), the screen saver.
// Nobody watching: no buffer, one test per bus call. Watching: W*H*2 bytes (25 KB on the
// 160x80 panel), freed 20 s after the last request. E-ink panels and boards without a
// screen are not mirrored.
// Included by kernel.h before the screen's bus is made; routes() is called by osRoutes.
#pragma once
#include <Arduino_GFX_Library.h>

namespace scap {

static uint16_t *fb = nullptr;          // the copy (W x H), only while watched
static int16_t fw = 0, fh = 0;          // its size
static uint32_t ver = 0;                // goes up when a pixel of the copy changes
static uint32_t lastAsk = 0;            // last request of a viewer
static Arduino_TFT *tft = nullptr;      // the real screen (for its offsets): set by initDisplay

// The panel's offsets of the visible window (they change with the rotation): protected
// members of Arduino_TFT, read through a derived class.
struct Peek : public Arduino_TFT {
  static int16_t xs(Arduino_TFT *t) { return static_cast<Peek *>(t)->_xStart; }
  static int16_t ys(Arduino_TFT *t) { return static_cast<Peek *>(t)->_yStart; }
};

class MirrorBus : public Arduino_DataBus {
  Arduino_DataBus *in;
  uint8_t cmd = 0, nArg = 0, args[4] = {0, 0, 0, 0}, hi = 0;
  bool ram = false, half = false;
  int16_t x0 = 0, x1 = 0, y0 = 0, y1 = 0, cx = 0, cy = 0;
  // the window (CASET / RASET) is followed always: the driver doesn't send it again when
  // it hasn't changed. Only the pixels wait for a viewer.
  inline void arg(uint8_t b) {
    if (nArg < 4) args[nArg++] = b;
    if (nArg == 4) {
      nArg = 5;
      int16_t a = args[0] << 8 | args[1], z = args[2] << 8 | args[3];
      if (cmd == 0x2A) { x0 = a; x1 = z; } else { y0 = a; y1 = z; }
    }
  }
  inline bool win() const { return cmd == 0x2A || cmd == 0x2B; }
  inline void px(uint16_t c) {
    int16_t x = cx - Peek::xs(tft), y = cy - Peek::ys(tft);
    if (x >= 0 && x < fw && y >= 0 && y < fh) { uint16_t &d = fb[y * fw + x]; if (d != c) { d = c; ver++; } }
    if (++cx > x1) { cx = x0; ++cy; }
  }
  inline bool on() const { return fb != nullptr && ram; }
  void bytes(const uint8_t *d, uint32_t n) {
    if (win()) { for (uint32_t i = 0; i < n; i++) arg(d[i]); return; }
    if (!on()) return;
    for (uint32_t i = 0; i < n; i++) {
      if (half) { px(hi << 8 | d[i]); half = false; } else { hi = d[i]; half = true; }
    }
  }
 public:
  explicit MirrorBus(Arduino_DataBus *b) : in(b) {}
  bool begin(int32_t speed = GFX_NOT_DEFINED, int8_t mode = GFX_NOT_DEFINED) override { return in->begin(speed, mode); }
  void beginWrite() override { in->beginWrite(); }
  void endWrite() override { in->endWrite(); }
  void writeCommand(uint8_t c) override {
    cmd = c; nArg = 0; half = false;
    ram = c == 0x2C;
    if (ram) { cx = x0; cy = y0; }
    in->writeCommand(c);
  }
  void writeCommand16(uint16_t c) override { cmd = 0; ram = false; in->writeCommand16(c); }
  void writeCommandBytes(uint8_t *d, uint32_t n) override { cmd = 0; ram = false; in->writeCommandBytes(d, n); }
  void write(uint8_t b) override { bytes(&b, 1); in->write(b); }
  void write16(uint16_t d) override {
    if (win()) { arg(d >> 8); arg(d); } else if (on()) px(d);
    in->write16(d);
  }
  void writeRepeat(uint16_t p, uint32_t n) override { if (on()) for (uint32_t i = 0; i < n; i++) px(p); in->writeRepeat(p, n); }
  void writeBytes(uint8_t *d, uint32_t n) override { bytes(d, n); in->writeBytes(d, n); }
  void writePixels(uint16_t *d, uint32_t n) override { if (on()) for (uint32_t i = 0; i < n; i++) px(d[i]); in->writePixels(d, n); }
#if !defined(LITTLE_FOOT_PRINT)
  void writeIndexedPixels(uint8_t *d, uint16_t *idx, uint32_t n) override {
    if (on()) for (uint32_t i = 0; i < n; i++) px(idx[d[i]]);
    in->writeIndexedPixels(d, idx, n);
  }
  void writeIndexedPixelsDouble(uint8_t *d, uint16_t *idx, uint32_t n) override {
    if (on()) for (uint32_t i = 0; i < n; i++) { px(idx[d[i]]); px(idx[d[i]]); }
    in->writeIndexedPixelsDouble(d, idx, n);
  }
#endif
};

static bool start(int16_t w, int16_t h) {       // a viewer came: the buffer, then the app repaints
  lastAsk = millis();
  if (fb) return true;
  if (!tft || w <= 0 || h <= 0) return false;
  if (heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) < (size_t)w * h * 2 + 32768) return false;
  uint16_t *b = (uint16_t *)calloc((size_t)w * h, 2);
  if (!b) return false;
  fw = w; fh = h; fb = b;
  ver++;
  return true;
}
static void stop() { uint16_t *b = fb; fb = nullptr; free(b); }
static void tick() { if (fb && millis() - lastAsk > 20000) stop(); }

}  // namespace scap
