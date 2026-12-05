// E-ink screens: QuasiOS "e-ink mode" (Settings > Screen & board > Panel > Driver: E-ink).
//
// Paper-like screens: two to four colours, a refresh takes seconds, and the picture
// stays with no power at all. So in e-ink mode nothing moves:
//  - no intro animation, no splash, no rotating pages;
//  - the NAS shows one QuasiOS logo: the last frame of an intro spot, converted in
//    advance (tools/logos/make_eink.py -> /.sys/eink/<bw|bwr|bwy|bwry>/<name>.qei,
//    1 bit per pixel for black and white, 2 bits with colours);
//    the one chosen from the phone (Board screen > Intro logos) stays, otherwise a
//    random one at every start;
//  - an app shows only its name, unless it declares PF_EINK: then it draws as usual
//    and the system refreshes the paper once the picture has stayed still a moment.
// Nothing to do in the apps: those without PF_EINK see screenOn = false (and a
// null display), so they skip their drawing.
//
// Drawing goes to a canvas in RAM, 1 bit per pixel per plane: black/white only
// 122x250 = 4 KB, with red or yellow twice that (8 KB). Allocated only in e-ink mode.
// Colours: the apps draw light on black, so bright = ink and dark = paper; red-ish and
// yellow-ish become red / yellow ink if the panel has it, other colours become black.
//
// Panel: SSD1680 family (2.13" 122x250, 2.9" 128x296; black/white, or black/white
// plus red or yellow), on the screen's pins (CS 14, DC 15, RST 21) plus BUSY.
// Panels with red AND yellow (4 colours) use other controllers: the pictures are
// prepared for them, the driver isn't there yet.
// Included by kernel.h.
#pragma once

namespace eink {

enum : uint8_t { WHITE = 0, BLACK = 1, RED = 2, YELLOW = 3 };   // also the pixel codes of .qei files
static int8_t busyPin = -1;      // lcd/ebsy: -1 = none (fixed waits instead)
static uint8_t inks = 0;         // lcd/eik: bit 0 red, bit 1 yellow
static const char *DIR = "/.sys/eink";

static const char *variant() { static const char *V[] = {"bw", "bwr", "bwy", "bwry"}; return V[inks & 3]; }

// "bright = ink": see the top of the file
static uint8_t classify(uint16_t c) {
  int r = (c >> 8) & 0xF8, g = (c >> 3) & 0xFC, b = (c << 3) & 0xF8;
  int mx = max(r, max(g, b)), mn = min(r, min(g, b));
  if (mx - mn > 90) {                                                    // a colour
    if ((inks & 2) && r > 150 && g > 120 && b < 100 && abs(r - g) < 110) return YELLOW;
    if ((inks & 1) && r > 140 && g < 110 && r - g > 60) return RED;
    return mx > 60 ? BLACK : WHITE;
  }
  return (r * 3 + g * 6 + b) / 10 >= 110 ? BLACK : WHITE;               // grey: bright = ink
}

class Canvas : public Arduino_GFX {
  uint16_t stride;
 public:
  uint8_t *p0 = nullptr, *p1 = nullptr;   // pixel code bit 0 / bit 1 (p1 only with red or yellow)
  bool dirty = false;
  uint32_t changedAt = 0;
  Canvas(int16_t w, int16_t h) : Arduino_GFX(w, h), stride((w + 7) / 8) {}
  ~Canvas() { free(p0); free(p1); }
  size_t bytes() const { return (size_t)stride * HEIGHT; }
  uint16_t rowBytes() const { return stride; }
  bool begin(int32_t) override {
    p0 = (uint8_t *)calloc(bytes(), 1);
    if (inks) p1 = (uint8_t *)calloc(bytes(), 1);
    return p0 && (!inks || p1);
  }
  void clear(uint8_t code) {
    if (p0) memset(p0, (code & 1) ? 0xFF : 0, bytes());
    if (p1) memset(p1, (code & 2) ? 0xFF : 0, bytes());
    dirty = true;
    changedAt = millis();
  }
  // x, y on the rotated screen, like every drawing call
  void setCode(int16_t x, int16_t y, uint8_t code) {
    if (!p0 || x < 0 || y < 0 || x >= _width || y >= _height) return;
    int16_t nx, ny;
    switch (_rotation) {
      case 1: nx = WIDTH - 1 - y; ny = x; break;
      case 2: nx = WIDTH - 1 - x; ny = HEIGHT - 1 - y; break;
      case 3: nx = y; ny = HEIGHT - 1 - x; break;
      default: nx = x; ny = y;
    }
    size_t i = (size_t)ny * stride + (nx >> 3);
    uint8_t m = 0x80 >> (nx & 7), a = (code & 1) ? m : 0, b = (code & 2) ? m : 0;
    if (!p1) b = 0;
    bool same = (p0[i] & m) == a && (!p1 || (p1[i] & m) == b);
    if (same) return;                                 // only real changes make a refresh
    p0[i] = (p0[i] & ~m) | a;
    if (p1) p1[i] = (p1[i] & ~m) | b;
    dirty = true;
    changedAt = millis();
  }
  void writePixelPreclipped(int16_t x, int16_t y, uint16_t c) override { setCode(x, y, classify(c)); }
  void displayOn() override {}
  void displayOff() override {}
};

static Canvas *cv = nullptr;
static NullGFX *nullG = nullptr;  // what the apps without PF_EINK draw on

// ---------- the panel (SSD1680) ----------
static enum { P_IDLE, P_REFRESH } pst = P_IDLE;
static uint32_t refreshAt = 0, flushedAt = 0;
static const SPISettings EPD_SPI(4000000, MSBFIRST, SPI_MODE0);

static void cmd(uint8_t c) {
  SPI.beginTransaction(EPD_SPI);
  digitalWrite(LCD_DC, LOW); digitalWrite(LCD_CS, LOW);
  SPI.transfer(c);
  digitalWrite(LCD_CS, HIGH);
  SPI.endTransaction();
}
static void data(const uint8_t *d, size_t n, bool invert = false) {
  SPI.beginTransaction(EPD_SPI);
  digitalWrite(LCD_DC, HIGH); digitalWrite(LCD_CS, LOW);
  for (size_t i = 0; i < n; i++) SPI.transfer(invert ? (uint8_t)~d[i] : d[i]);
  digitalWrite(LCD_CS, HIGH);
  SPI.endTransaction();
}
static void cmdData(uint8_t c, std::initializer_list<uint8_t> d) { cmd(c); data(d.begin(), d.size()); }
static bool busy() {
  if (busyPin >= 0) return digitalRead(busyPin) == HIGH;
  return millis() - refreshAt < (inks ? 20000u : 4000u);   // no BUSY pin: the longest refresh
}
static void waitBusy(uint32_t ms) {   // short waits only (reset, init): a refresh is waited for in tick()
  uint32_t t = millis();
  if (busyPin < 0) { delay(20); return; }
  while (digitalRead(busyPin) == HIGH && millis() - t < ms) delay(1);
}

// Sends the canvas and starts a full refresh; tick() puts the panel to sleep when it's done.
static void flush() {
  if (!cv || !cv->p0 || pst != P_IDLE) return;
  uint16_t rows = cv->bytes() / cv->rowBytes();       // native height (gate lines)
  digitalWrite(LCD_RST, LOW); delay(10); digitalWrite(LCD_RST, HIGH); delay(10);   // wakes it from deep sleep
  waitBusy(1000);
  cmd(0x12); waitBusy(1000);                            // software reset
  cmdData(0x01, {(uint8_t)((rows - 1) & 0xFF), (uint8_t)((rows - 1) >> 8), 0x00});   // gate lines
  cmdData(0x11, {0x03});                                // X then Y increasing
  cmdData(0x44, {0x00, (uint8_t)(cv->rowBytes() - 1)});
  cmdData(0x45, {0x00, 0x00, (uint8_t)((rows - 1) & 0xFF), (uint8_t)((rows - 1) >> 8)});
  cmdData(0x3C, {0x05});                                // border
  cmdData(0x21, {0x00, 0x80});
  cmdData(0x18, {0x80});                                // internal temperature sensor
  // black/white RAM: 1 = white. Black pixels are code 1 (p0 set, p1 clear).
  cmdData(0x4E, {0x00}); cmdData(0x4F, {0x00, 0x00});
  cmd(0x24);
  {
    uint8_t row[64];
    size_t n = cv->bytes(), rb = min((size_t)sizeof row, n);
    for (size_t i = 0; i < n; i += rb) {
      size_t k = min(rb, n - i);
      for (size_t j = 0; j < k; j++) row[j] = ~(cv->p0[i + j] & (cv->p1 ? ~cv->p1[i + j] : 0xFF));
      data(row, k);
    }
  }
  // colour RAM: 1 = red (or yellow). Black/white panels: the same picture again (the "previous" one).
  cmdData(0x4E, {0x00}); cmdData(0x4F, {0x00, 0x00});
  cmd(0x26);
  if (cv->p1) data(cv->p1, cv->bytes());
  else data(cv->p0, cv->bytes(), true);
  cmdData(0x22, {0xF7});                                // full refresh
  cmd(0x20);
  Serial.println("e-ink: refresh");
  refreshAt = millis() | 1;
  pst = P_REFRESH;
  cv->dirty = false;
  flushedAt = millis();
}

// ---------- what is on the paper ----------
static String logoName;           // lcd/elogo: the logo chosen from the phone ("" = random)

// Draws /.sys/eink/<variant>/<name>.qei, fitted and centred; the edges take the colour of its corner.
static bool drawQei(const String &name) {
  if (!sdOk || !name.length()) return false;
  File f = SD.open(String(DIR) + "/" + variant() + "/" + name + ".qei", "r");
  uint8_t hd[8];
  if (!f || f.read(hd, 8) != 8 || (memcmp(hd, "QEI1", 4) && memcmp(hd, "QEB1", 4))) { if (f) f.close(); return false; }
  bool one = hd[2] == 'B';                              // QEB1: 1 bit per pixel (black and white), QEI1: 2 bits
  int sw = hd[4] | hd[5] << 8, sh = hd[6] | hd[7] << 8, rb = one ? (sw + 7) / 8 : (sw + 3) / 4;
  uint8_t *row = (uint8_t *)malloc(rb);
  if (!row || sw <= 0 || sh <= 0) { free(row); f.close(); return false; }
  int W_ = cv->width(), H_ = cv->height();
  int dw = W_, dh = sh * W_ / sw;
  if (dh > H_) { dh = H_; dw = sw * H_ / sh; }
  int ox = (W_ - dw) / 2, oy = (H_ - dh) / 2, last = -1;
  f.read(row, rb);
  cv->clear(one ? (row[0] >> 7) : (row[0] >> 6));
  for (int y = 0; y < dh; y++) {
    int sy = (int64_t)y * sh / dh;
    if (sy != last) { f.seek(8 + (uint32_t)sy * rb); f.read(row, rb); last = sy; }
    for (int x = 0; x < dw; x++) {
      int sx = (int64_t)x * sw / dw;
      cv->setCode(ox + x, oy + y, one ? (row[sx >> 3] >> (7 - (sx & 7))) & 1 : (row[sx >> 2] >> (6 - 2 * (sx & 3))) & 3);
    }
  }
  free(row);
  f.close();
  return true;
}

// Big text in the middle of the paper (the app's name; "QuasiOS" without logo files)
static void drawWord(const String &s, bool accent) {
  cv->clear(WHITE);
  int sx = fitSize(s, cv->width() - 8, 8), sy = min(sx * 3 / 2, (cv->height() - 8) / 7);
  cv->setTextWrap(false);
  cv->setTextSize(sx, sy);
  cv->setTextColor(RGB565_WHITE);                       // bright = ink
  int x = (cv->width() - (int)s.length() * 6 * sx + sx) / 2, y = (cv->height() - 7 * sy) / 2;
  cv->setCursor(x, y);
  cv->print(s);
  if (accent && inks) cv->fillRect(x, y + 7 * sy + 3, s.length() * 6 * sx - sx, max(2, sy / 2), (inks & 1) ? RGB565_RED : RGB565_YELLOW);
}

static String randomLogo() {
  File d = sdOk ? SD.open(String(DIR) + "/" + variant()) : File();
  String pick;
  int n = 0;
  for (File f = d ? d.openNextFile() : File(); f; f = d.openNextFile()) {
    String nm = f.name();
    nm = nm.substring(nm.lastIndexOf('/') + 1);
    f.close();
    if (!nm.endsWith(".qei")) continue;
    if (esp_random() % ++n == 0) pick = nm.substring(0, nm.length() - 4);   // one at random, in one pass
  }
  if (d) d.close();
  return pick;
}

static void showHome() {
  static String shown;
  if (!shown.length()) shown = logoName.length() ? logoName : randomLogo();
  if (logoName.length()) shown = logoName;
  bool ok = drawQei(shown);
  if (!ok) drawWord("QuasiOS", true);
  Serial.printf("e-ink: home, logo %s\n", ok ? shown.c_str() : "QuasiOS (text: no .qei on the card)");
}

// The process changed (boot, app switch): who draws, and what the paper shows.
static void procChanged() {
  if (!cv) return;
  bool draws = osProc->flags & PF_EINK;
  gfx = draws ? (Arduino_GFX *)cv : (Arduino_GFX *)nullG;
  screenOn = draws;
  if (osProc == homeProc) showHome();
  else if (!draws) { drawWord(osProc->name, false); Serial.printf("e-ink: %s (its name)\n", osProc->name); }
  else cv->clear(WHITE);                                // the app draws: refreshed once it stays still
  if (!draws) flushedAt = 0;                            // show it as soon as the panel is free
}

// A logo chosen from the phone ("" = the plain "QuasiOS"): kept, shown at once if the NAS runs.
static void chooseLogo(const String &name) {
  logoName = name;
  prefs.begin("lcd", false);
  prefs.putString("elogo", name);
  prefs.end();
  if (osProc == homeProc) { showHome(); flushedAt = 0; }
}

// Called by the QuasiOS loop.
static void tick() {
  if (!cv) return;
  if (pst == P_REFRESH) {
    if (busy()) return;
    cmdData(0x10, {0x01});                              // deep sleep: the picture stays, ~0 power
    pst = P_IDLE;
    return;
  }
  if (!cv->dirty || millis() - cv->changedAt < 1500) return;   // wait until the picture stays still
  uint32_t gap = inks ? 15000 : 5000;                   // never more often than this (an app drawing all the time)
  if (flushedAt && millis() - flushedAt < gap) return;
  flush();
}

// The test pattern (Settings > Panel > Show test): drawn on the canvas, refreshed now.
static void testPattern(void (*draw)()) {
  if (!cv) return;
  Arduino_GFX *was = gfx;
  gfx = cv;
  draw();
  gfx = was;
  flushedAt = 0;
}

static void setRotation(uint8_t r) {
  if (!cv) return;
  cv->setRotation(r);
  procChanged();
}

static bool begin(uint16_t w, uint16_t h, uint8_t rot) {
  prefs.begin("lcd", true);
  busyPin = prefs.getChar("ebsy", -1);
  inks = prefs.getUChar("eik", 0) & 3;
  logoName = prefs.getString("elogo", "");
  prefs.end();
  pinMode(LCD_CS, OUTPUT); digitalWrite(LCD_CS, HIGH);
  pinMode(LCD_DC, OUTPUT);
  pinMode(LCD_RST, OUTPUT); digitalWrite(LCD_RST, HIGH);
  if (busyPin >= 0) pinMode(busyPin, INPUT);
  delete cv;
  delete nullG;
  cv = new Canvas(w, h);
  if (!cv->begin(0)) { Serial.println("e-ink: not enough memory for the canvas"); delete cv; cv = nullptr; return false; }
  cv->setRotation(rot);
  nullG = new NullGFX(cv->width(), cv->height());
  nullG->begin(0);
  Serial.printf("e-ink: %dx%d, %s, canvas %u B, BUSY %d\n", cv->width(), cv->height(), variant(),
                (unsigned)(cv->bytes() * (inks ? 2 : 1)), busyPin);
  return true;
}

}  // namespace eink
