// E-ink screens: QuasiOS "e-ink mode" (Settings > Screen > Panel > Driver: E-ink).
//
// Paper-like screens: two to four colours, a refresh takes seconds, and the picture
// stays with no power at all. So in e-ink mode little moves:
//  - no intro animation, no splash;
//  - the NAS alternates, a page a minute, a QuasiOS logo and one page with the
//    statistics (CPU, RAM, storage, network, time): the logo is the last frame of an
//    intro spot, converted in advance (tools/logos/make_eink.py ->
//    /.sys/eink/<bw|bwr|bwy|bwry>/<name>.qei, 1 bit per pixel for black and white,
//    2 bits with colours); the one chosen from the phone (Board screen > Intro logos)
//    always, otherwise a different one at random every time;
//  - "Turn off after" (Settings > Display) stops the pages instead: past that time
//    with no taps the paper goes back to the logo and stays (no refreshes, no power);
//    a tap or the BOOT button starts them again, from the statistics;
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
// Panels, on the screen's pins (LCD_CS, LCD_DC, LCD_RST of board.h) plus BUSY:
//  - SSD1680 family (2.13" 122x250, 2.9" 128x296; black/white, or black/white plus red
//    or yellow): BUSY high while it works;
//  - JD79660 (Good Display "F51" panels with red AND yellow, e.g. the WeAct 1.54" 200x200
//    GDEM0154F51H): chosen when both inks are ticked. 2 bits a pixel, BUSY low while it
//    works; init sequence as GxEPD2's GxEPD2_154c_GDEM0154F51H (fast full refresh, ~12 s).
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
  int16_t nativeW() const { return WIDTH; }
  int16_t nativeH() const { return HEIGHT; }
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
static uint32_t refreshAt = 0, flushedAt = 0;   // flushedAt = 0: the system changed the picture, refresh it at once
static uint32_t doneAt = 0;                       // when the last refresh ended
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
static bool jd() { return inks == 3; }                 // red and yellow: the JD79660 (see the top)
static int busyLevel() { return jd() ? LOW : HIGH; }    // the BUSY pin's level while the panel works
static bool busy() {
  if (busyPin >= 0) return digitalRead(busyPin) == busyLevel();
  return millis() - refreshAt < (inks ? 20000u : 4000u);   // no BUSY pin: the longest refresh
}
static void waitBusy(uint32_t ms) {   // short waits only (reset, init): a refresh is waited for in tick()
  uint32_t t = millis();
  if (busyPin < 0) { delay(20); return; }
  while (digitalRead(busyPin) == busyLevel() && millis() - t < ms) delay(1);
}

// JD79660: the whole picture, 2 bits a pixel (00 black, 01 white, 10 yellow, 11 red), then
// a full refresh. The panel is woken from deep sleep by a reset every time.
static void flushJD() {
  int w = cv->nativeW(), h = cv->nativeH();
  digitalWrite(LCD_RST, HIGH); delay(20);
  digitalWrite(LCD_RST, LOW); delay(2);
  digitalWrite(LCD_RST, HIGH); delay(2);
  waitBusy(1000);
  cmdData(0x4D, {0x78});
  cmdData(0x00, {0x0F, 0x29});                          // panel setting
  cmdData(0x06, {0x0D, 0x12, 0x30, 0x20, 0x19, 0x2A, 0x22});   // booster
  cmdData(0x50, {0x37});                                // border white
  cmdData(0x61, {(uint8_t)(w >> 8), (uint8_t)w, (uint8_t)(h >> 8), (uint8_t)h});   // resolution
  cmdData(0xE9, {0x01});
  cmdData(0x30, {0x08});
  cmdData(0xE0, {0x02}); cmdData(0xE6, {0x5D}); cmdData(0xA5, {0x00}); waitBusy(1000);   // fast full refresh
  cmd(0x04); waitBusy(1000);                            // power on
  cmd(0x10);
  static const uint8_t NAT[4] = {0x1, 0x0, 0x3, 0x2};  // our code (white, black, red, yellow) -> the panel's
  uint16_t rb = cv->rowBytes();
  SPI.beginTransaction(EPD_SPI);
  digitalWrite(LCD_DC, HIGH); digitalWrite(LCD_CS, LOW);
  for (int y = 0; y < h; y++) {
    const uint8_t *a = cv->p0 + (size_t)y * rb, *b = cv->p1 + (size_t)y * rb;
    for (int x = 0; x < w; x += 4) {
      uint8_t out = 0;
      for (int k = 0; k < 4; k++) {
        int xx = x + k;
        uint8_t m = 0x80 >> (xx & 7);
        uint8_t code = xx < w ? (((a[xx >> 3] & m) ? 1 : 0) | ((b[xx >> 3] & m) ? 2 : 0)) : WHITE;
        out = out << 2 | NAT[code];
      }
      SPI.transfer(out);
    }
    if ((y & 31) == 31) { digitalWrite(LCD_CS, HIGH); SPI.endTransaction(); yield();
                          SPI.beginTransaction(EPD_SPI); digitalWrite(LCD_DC, HIGH); digitalWrite(LCD_CS, LOW); }
  }
  digitalWrite(LCD_CS, HIGH);
  SPI.endTransaction();
  cmdData(0x50, {0x37});
  cmdData(0x12, {0x00});                                // display refresh
  Serial.println("e-ink: refresh (JD79660)");
  refreshAt = millis() | 1;
  pst = P_REFRESH;
  cv->dirty = false;
  flushedAt = millis();
}

// Sends the canvas and starts a full refresh; tick() puts the panel to sleep when it's done.
static void flush() {
  if (!cv || !cv->p0 || pst != P_IDLE) return;
  if (jd()) { flushJD(); return; }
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
// Square-ish panels (1.54" 200x200) have pictures drawn for them: <name>-sq.qei
// (tools/logos/make_eink_art.py), used instead of the spot's wide frame when there.
static bool squarePanel() { int w = cv->width(), h = cv->height(); return max(w, h) * 10 < min(w, h) * 13; }
static bool drawQei(const String &name) {
  if (!sdOk || !name.length()) return false;
  String base = String(DIR) + "/" + variant() + "/" + name;
  File f;
  if (squarePanel()) f = SD.open(base + "-sq.qei", "r");
  if (!f) f = SD.open(base + ".qei", "r");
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

// One at random, in one pass. On a square panel only among those drawn for it, if any.
static String randomLogo() {
  File d = sdOk ? SD.open(String(DIR) + "/" + variant()) : File();
  String pick, pickSq;
  int n = 0, nSq = 0;
  for (File f = d ? d.openNextFile() : File(); f; f = d.openNextFile()) {
    String nm = f.name();
    nm = nm.substring(nm.lastIndexOf('/') + 1);
    f.close();
    if (!nm.endsWith(".qei")) continue;
    nm = nm.substring(0, nm.length() - 4);
    if (nm.endsWith("-sq")) { if (esp_random() % ++nSq == 0) pickSq = nm.substring(0, nm.length() - 3); }
    else if (esp_random() % ++n == 0) pick = nm;
  }
  if (d) d.close();
  return squarePanel() && pickSq.length() ? pickSq : pick;
}

static void showHome(bool another = false) {
  static String shown;
  if (another && !logoName.length()) {                  // the carousel: a different one, if there are several
    String was = shown;
    for (int i = 0; i < 4 && (shown == was || !shown.length()); i++) shown = randomLogo();
  }
  if (!shown.length()) shown = logoName.length() ? logoName : randomLogo();
  if (logoName.length()) shown = logoName;
  bool ok = drawQei(shown);
  if (!ok) drawWord("QuasiOS", true);
  Serial.printf("e-ink: home, logo %s\n", ok ? shown.c_str() : "QuasiOS (text: no .qei on the card)");
}

// ---------- the home's pages: a logo, then the statistics, then another logo... ----------
static const uint32_t PAGE_MS = 60000;    // a page a minute: every change is a refresh of seconds (with flashes)
static uint8_t homePage = 0;              // 0 the logo, 1 the statistics
static uint32_t pageAt = 0;
static bool resting = false;              // "Turn off after" passed: the logo stays, nothing refreshes
static uint32_t phoneTapAt = 0;           // the last tap on a QuasiOS page (/os/tap): someone is using the phone

static uint16_t accent() { return (inks & 1) ? RGB565_RED : (inks & 2) ? RGB565_YELLOW : RGB565_WHITE; }
static void textAt(const String &t, int x, int y, int sz, uint16_t c) {
  cv->setTextSize(sz); cv->setTextColor(c); cv->setCursor(x, y); cv->print(t);
}

// A script app on e-ink (screen.paper in Lua): instead of its name, a picture (1 bit a pixel, rows
// of (w+7)/8 bytes, a set bit = black ink; may be none) with a title and a line below, e.g. Radio:
// the station's logo and name. Refreshed as soon as the panel is free.
static void paper(const String &title, const String &sub, const uint8_t *bits, int w, int h) {
  if (!cv) return;
  cv->clear(WHITE);
  cv->setTextWrap(false);
  int W_ = cv->width(), H_ = cv->height();
  int ts = title.length() ? max(1, fitSize(title, W_ - 6, 4)) : 0, ss = sub.length() ? max(1, fitSize(sub, W_ - 6, 2)) : 0;
  int textH = (ts ? 8 * ts + 4 : 0) + (ss ? 8 * ss + 3 : 0);
  int y = 3;
  if (bits && w > 0 && h > 0) {
    int boxW = W_ - 8, boxH = H_ - textH - 10;                  // the picture, as big as it fits, centred
    if (boxH > 8) {
      int dw = boxW, dh = h * boxW / w;
      if (dh > boxH) { dh = boxH; dw = w * boxH / h; }
      int ox = (W_ - dw) / 2, oy = 3 + (boxH - dh) / 2, rb = (w + 7) / 8;
      for (int yy = 0; yy < dh; yy++) {
        int sy = yy * h / dh;
        for (int xx = 0; xx < dw; xx++) {
          int sx = xx * w / dw;
          if (bits[sy * rb + (sx >> 3)] & (0x80 >> (sx & 7))) cv->setCode(ox + xx, oy + yy, BLACK);
        }
      }
      y = 3 + boxH + 4;
    }
  } else y = max(3, (H_ - textH) / 2);
  if (ts) { textAt(title, (W_ - (int)title.length() * 6 * ts + ts) / 2, y, ts, RGB565_WHITE); y += 8 * ts + 4; }
  if (ss) textAt(sub, (W_ - (int)sub.length() * 6 * ss + ss) / 2, y, ss, RGB565_WHITE);
  flushedAt = 0;                                        // shown as soon as the panel is free
}

// One page: QuasiOS and the time, CPU, RAM and storage with their bars, the network at the bottom.
// The numbers of the moment it is drawn (the paper isn't refreshed for every change).
static void drawStats() {
  int W_ = cv->width(), H_ = cv->height();
  int s = constrain(min(W_ / 54, (H_ - 20) / 55), 1, 4), ss = max(1, s - 1);   // text: 6x8 pixels times s
  uint32_t heap = ESP.getHeapSize();
  uint64_t tot = 0, used = 0;
  storeUsage(sdOk ? 0 : 1, tot, used);
  struct { const char *lab; int pct; bool ok; } m[3] = {
    {"CPU", cpuPct, true},
    {"RAM", heap ? (int)((heap - ESP.getFreeHeap()) * 100ULL / heap) : 0, heap > 0},
    {sdOk ? "SD" : "INT", tot ? (int)(used * 100 / tot) : 0, tot > 0}};
  String net = netState == NET_STA && WiFi.isConnected() ? WiFi.localIP().toString()
                                                          : WiFi.softAPSSID() + " " + String(WiFi.softAPgetStationNum());
  int barH = 3 * s + 2, rowH = 8 * s + 3 + barH;
  int gap = max(2, (H_ - (8 * s + 3) - 3 * rowH - 8 * ss) / 5), y = gap;
  cv->clear(WHITE);
  cv->setTextWrap(false);
  textAt("QuasiOS", 2, y, s, RGB565_WHITE);
  time_t now = time(nullptr);
  if (now > 1609459200) {                               // the clock is set
    char hm[6];
    strftime(hm, sizeof hm, "%H:%M", localtime(&now));
    textAt(hm, W_ - 2 - 5 * 6 * ss, y + 8 * (s - ss), ss, RGB565_WHITE);
  }
  y += 8 * s + 1;
  cv->fillRect(0, y, W_, max(2, s - 1), accent());
  y += 2 + gap;
  for (auto &r : m) {
    String v = !r.ok ? String("--") : r.pct >= 100 ? String("MAX") : String(r.pct) + "%";
    textAt(r.lab, 2, y, s, RGB565_WHITE);
    textAt(v, W_ - 2 - (int)v.length() * 6 * s + s, y, s, RGB565_WHITE);
    int by = y + 8 * s + 1, bw = W_ - 4;
    cv->drawRect(2, by, bw, barH, RGB565_WHITE);
    int f = (bw - 4) * constrain(r.pct, 0, 100) / 100;
    if (r.ok && f > 0) cv->fillRect(4, by + 2, f, barH - 4, r.pct >= 90 ? accent() : RGB565_WHITE);
    y += rowH + gap;
  }
  int fs = fitSize(net, W_ - 4, ss);
  textAt(net, (W_ - (int)net.length() * 6 * fs) / 2, min(y, H_ - 8 * fs - 1), fs, RGB565_WHITE);
}

// Within "Turn off after" (the first 3 minutes after a start always, like the LCD) the pages turn.
static bool pagesTurn() {
  uint16_t aoff = autoOffSecs();
  return !aoff || millis() < 180000UL || (int32_t)(millis() - screenActAt) <= (int32_t)(aoff * 1000UL);
}

// The NAS is shown (start, back from an app): its logo first.
static void homeStart() {
  homePage = 0;
  pageAt = millis();
  resting = false;
  showHome();
}

static void homeTick() {
  if (osProc != homeProc) return;
  if (!pagesTurn()) {
    if (!resting) {
      resting = true;
      if (homePage) { homePage = 0; showHome(true); flushedAt = 0; }
      Serial.println("e-ink: no taps for a while, the logo stays");
    }
    return;
  }
  if (resting) { resting = false; pageAt = millis() - PAGE_MS; homePage = 0; }   // a tap: the statistics at once
  if (millis() - pageAt < PAGE_MS) return;
  // someone is using the phone: they may open an app any moment, and a page refresh would hold the
  // paper for 12 s before its name. The page turns once the taps stop for a while
  if (phoneTapAt && millis() - phoneTapAt < 15000) return;
  pageAt = millis();
  homePage ^= 1;
  if (homePage) { drawStats(); Serial.println("e-ink: home, statistics"); }
  else showHome(true);
  flushedAt = 0;                                        // refreshed as soon as the panel is free
}

// The process changed (boot, app switch): who draws, and what the paper shows.
static void procChanged() {
  if (!cv) return;
  bool draws = osProc->flags & PF_EINK;
  gfx = draws ? (Arduino_GFX *)cv : (Arduino_GFX *)nullG;
  screenOn = draws;
  if (osProc == homeProc) homeStart();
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
  if (osProc == homeProc) { homeStart(); flushedAt = 0; }
}

// Called by the QuasiOS loop.
static void tick() {
  if (!cv) return;
  if (pst == P_REFRESH) {
    if (busy()) return;
    if (jd()) {
      cmdData(0x02, {0x00}); waitBusy(500);             // power off
      cmdData(0x07, {0xA5});                            // deep sleep: the picture stays, ~0 power
    } else cmdData(0x10, {0x01});                       // deep sleep: the picture stays, ~0 power
    Serial.printf("e-ink: refreshed in %lu ms\n", (unsigned long)(millis() - refreshAt));
    pst = P_IDLE;
    doneAt = millis();
    return;
  }
  homeTick();
  if (!cv->dirty) return;
  // the system's own pictures (an app's name, the home's pages, a chosen logo) are drawn in one go:
  // refreshed at once. An app that draws: wait until its picture stays still, and leave the paper
  // a pause after the last refresh (an app drawing all the time doesn't refresh it non-stop)
  if (flushedAt) {
    if (millis() - cv->changedAt < 1000) return;
    if (millis() - doneAt < (inks ? 3000u : 2000u)) return;
  }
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
  busyPin = prefs.getChar("ebsy", LCD_DEF_EBSY);
  inks = prefs.getUChar("eik", LCD_DEF_EIK) & 3;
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
