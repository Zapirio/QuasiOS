// Process "QuasiOS" (the NAS) - the default process of QuasiOS: the one the board starts
// with and goes back to. Its page (index_html.h) is also the home of the system:
// Apps (to open the other processes), Settings, accounts. Some apps live inside it
// and run together with it: Gallery, Music, Share, Space, QuasiPets, Q Automate's
// page (feats.h: off until turned on), the ESP Server and Firmware Update.
// The board's files from the web: browse, upload, download, cut/copy/paste,
// rename, delete, per-folder permissions, WebDAV network drive, phone viewer
// with streaming. On the LCD: an idle dashboard (network, CPU, RAM, storage,
// what the phone is playing, cat-eyes / dino animations) and a viewer for
// texts, JPEG/BMP images and MJPEG videos.
// RAM: big buffers exist only while used (JPEG decoder, video frame, transfer
// and copy buffers, animation frame buffer).
// Included by main.cpp after kernel.h.
#pragma once
#include <JPEGDEC.h>


// Latin-1 6x10 font from the U8g2 library (accented letters for the text viewer)
extern "C" const uint8_t u8g2_font_6x10_tf[];

// ---------- Screen state ----------
enum Mode { M_HOME, M_TEXT, M_IMAGE, M_INFO, M_VIDEO };
static Mode mode = M_HOME;
static int curStore = 0;            // 0 = SD, 1 = internal
static String curPath;              // file currently on screen
static std::vector<uint32_t> pageStart;   // byte offset of every text page seen so far
static int curPage = 0;
static bool textEof = false;
static int drawnPage = -1;          // dashboard page currently on the LCD
static String drawnA, drawnB;       // last values drawn, to repaint only what changed
static int drawnLit = -1;
static int dashPage = 0;
// pages: 0 wifi, 1 cpu, 2 ram, 3 internal flash, 4 sd, 5 phone, 6 animation, 7 time, 8 date
static const uint8_t DASH_ORDER[] = {0, 13, 1, 9, 7, 2, 3, 4, 8, 11, 12, 10, 5};   // the round of pages (time and date among the statistics)
// 9: another device's figures (Remote Stats, rstat.h), one after the other, instead of 1-4
// 10: prices and candles (BTC etc., market.h), one symbol after the other; with its "Always", the only page
// 11: the weather (Weather, weather.h); with its "Always", the only page (or with BTC etc.'s, one after the other)
// 12: the trip times (Traffic, traffic.h), one route after the other, only in the hours chosen; "Always" like 10 and 11
static const int DASH_N = sizeof DASH_ORDER;

// What the phone is viewing (reported by the web page while its viewer is open)
struct PhoneView {
  String name, kind;     // kind: video, audio, foto, pdf, testo, file
  float t = 0, d = 0;    // position / duration in seconds (media only)
  bool playing = false;
  uint32_t seenAt = 0;
};
static PhoneView phoneV;
static bool phoneActive() { return phoneV.name.length() && millis() - phoneV.seenAt < 10000; }

static uint32_t dashSwitchAt = 0, dashRefreshAt = 0;

// MJPEG player
static File vidFile;
static uint8_t *vbuf = nullptr;
static const size_t VBUF = 48 * 1024;   // max size of one frame
static const int VID_FPS = 12;
static uint32_t vidNextAt = 0;

// ---------- Screen: common bits ----------
static void titleBar(const String &left, const String &right, uint16_t color) {
  gfx->fillRect(0, 0, W, HDR, color);
  gfx->setTextSize(1);
  gfx->setTextColor(RGB565_BLACK);
  gfx->setTextWrap(false);
  int maxLeft = COLS - right.length() - 1;
  String l = left.length() > (unsigned)maxLeft ? left.substring(0, maxLeft - 1) + "~" : left;
  int ty = (HDR - 8) / 2 + 1;
  gfx->setCursor(2, ty);
  gfx->print(l);
  gfx->setCursor(W - 2 - right.length() * 6, ty);
  gfx->print(right);
}

static String mmss(float sec) {
  int s = (int)sec;
  char b[16];
  snprintf(b, sizeof b, "%d:%02d", s / 60, s % 60);
  return b;
}

// The dashboard draws straight to the LCD (no 25 KB framebuffer): a page is
// drawn once, then only the parts whose value changed are repainted, using
// text with a background colour so nothing flickers.
static void drawBar(int y, int h, int pct, bool force) {
  const int segs = 16;
  int sw = (W - 2) / segs, lit = constrain((pct * segs + 50) / 100, 0, segs);
  if (!force && lit == drawnLit) return;
  drawnLit = lit;
  for (int i = 0; i < segs; i++)
    gfx->fillRect(1 + i * sw, y, sw - 2, h, i < lit ? (pct >= 90 ? C_HI : C_FG) : C_DIM);
}

// Prints `s` right-aligned so that its bottom is at `bottom`; clears what the
// previous, possibly longer, value left on the left side.
// Text is sx wide and sy tall per font pixel (sy > sx = stretched upwards).
static void printValue(const String &s, int x0, int bottom, int maxSx, int sy, uint16_t col, bool force) {
  if (!force && s == drawnA) return;
  int sz = fitSize(s, W - x0, maxSx);
  int w = s.length() * 6 * sz, x = W - w, y = bottom - 7 * sy;
  if (force || s.length() != drawnA.length()) gfx->fillRect(x0, bottom - 7 * sy - 1, W - x0, 7 * sy + 2, RGB565_BLACK);
  drawnA = s;
  gfx->setTextSize(sz, sy);
  gfx->setTextColor(col, RGB565_BLACK);
  gfx->setCursor(x, y);
  gfx->print(s);
}

namespace devs { static int onlineCount(); }   // nas_devices.h: the ESP Server's boards
// Phones / PCs (hotspot stations or web users) + the boards of the ESP Server
static int deviceCount() { return max((int)WiFi.softAPgetStationNum(), recentClients()) + devs::onlineCount(); }

static void drawNetPage(bool force) {
  int k = K(), n = deviceCount();
  // "OFFLINE" sounded like "no internet": only how many devices are connected, on two lines, nothing else
  String state = n ? String(n) + (n == 1 ? " DEVICE" : " DEVICES") : String("ZERO DEVICES"), sub = "CONNECTED";
  // On the home Wi-Fi the board's address, which phones need when name.local doesn't open
  // (many Android phones and some repeaters don't find .local names); the devices below it.
  if (netState == NET_STA && WiFi.isConnected()) { sub = state; state = WiFi.localIP().toString(); }
  if (!force && state + sub == drawnA) return;
  drawnA = state + sub;
  gfx->fillScreen(RGB565_BLACK);
  int sx = min(fitSize(state, W - 4, 3 * k), fitSize(sub, W - 4, 3 * k)), sy = sx * 3 / 2;   // a little taller than wide
  int gap = 4 * k, top = (H - (14 * sy + gap)) / 2;
  gfx->setTextSize(sx, sy);
  gfx->setTextColor(n ? C_HI : C_MID);
  gfx->setCursor((W - state.length() * 6 * sx) / 2, top);
  gfx->print(state);
  gfx->setCursor((W - sub.length() * 6 * sx) / 2, top + 7 * sy + gap);
  gfx->print(sub);
}

static void drawCastPage(bool force) {
  int k = K();
  bool media = phoneV.kind == "video" || phoneV.kind == "audio";
  int cols = (W - 22 * k) / (12 * k);
  String n = phoneV.name;
  if ((int)n.length() > cols) {                      // marquee for long names
    String loop = n + "   " + n;
    int off = (millis() / 400) % (n.length() + 3);
    n = loop.substring(off, off + cols);
  }
  while ((int)n.length() < cols) n += ' ';
  String st = (media && !phoneV.playing ? "p" : "P") + String(media ? mmss(phoneV.t) + "/" + mmss(phoneV.d) : phoneV.kind);
  if (force) gfx->fillScreen(RGB565_BLACK);
  if (force || st[0] != drawnB[0]) {                 // play / pause icon
    int y = 8 * k;
    gfx->fillRect(2, y, 14 * k, 16 * k, RGB565_BLACK);
    if (st[0] == 'P') gfx->fillTriangle(2, y, 2, y + 15 * k, 2 + 13 * k, y + 7 * k, C_HI);
    else { gfx->fillRect(2, y, 4 * k, 15 * k, C_HI); gfx->fillRect(2 + 8 * k, y, 4 * k, 15 * k, C_HI); }
  }
  gfx->setTextSize(2 * k);
  if (force || n != drawnA) {
    drawnA = n;
    gfx->setTextColor(C_HI, RGB565_BLACK);
    gfx->setCursor(22 * k, 9 * k);
    gfx->print(n);
  }
  if (force || st != drawnB) {
    String t = st.substring(1);
    if (!media) t.toUpperCase();
    while ((int)t.length() < W / (12 * k)) t += ' ';
    drawnB = st;
    gfx->setTextColor(C_FG, RGB565_BLACK);
    gfx->setCursor(2, 34 * k);
    gfx->print(t);
  }
  if (media) drawBar(62 * k, 10 * k, phoneV.d > 0 ? (int)(phoneV.t * 100 / phoneV.d) : 0, force);
}

// Time ("14:05") or date ("Wed 11 Nov 26"): as big as the screen allows, stretched upwards like the statistics.
static void drawClockPage(bool force) {
  bool time = dashPage == 7;
  String s = clockText(time);
  if (!s.length() || (!force && s == drawnA)) return;
  drawnA = s;
  gfx->fillScreen(RGB565_BLACK);
  int k = K(), sx = fitSize(s, W - 4, (time ? 6 : 3) * k);
  int sy = min(time ? sx * 2 : sx * 5 / 2, (H - 4) / 7);
  gfx->setTextSize(sx, sy);
  gfx->setTextColor(C_FG);
  gfx->setCursor((W - (int)s.length() * 6 * sx + sx) / 2, (H - 7 * sy) / 2);
  gfx->print(s);
}

namespace rst { static bool active(); static bool metric(String &lab, int &pct); static void first(); static bool next(); }   // rstat.h
namespace mkt { static bool pageOn(); static bool fixedOn(); static void first(); static bool next(); static bool nextWrap(); static void draw(bool force); }   // market.h
namespace wth { static bool pageOn(); static bool fixedOn(); static void first(); static bool next(); static bool nextWrap(); static void draw(bool force); }   // weather.h
namespace tdr { static bool pageOn(); static void first(); static bool next(); static void draw(bool force); }   // todo_rem.h
namespace trf { static bool pageOn(); static bool fixedOn(); static void first(); static bool next(); static bool nextWrap(); static void draw(bool force); }   // traffic.h

// Another device's figure (Remote Stats): the QuasiPC layout upside down, the bar
// on top and "CPU 42%" at the bottom, so it can't be taken for QuasiPC's own.
static void drawRemotePage(bool force) {
  String lab;
  int pct, k = K();
  if (!rst::metric(lab, pct)) return;
  const int TS = 4 * k, TY = 6 * k;
  int bottom = H - 2 * k, top = bottom - 7 * TY;
  if (force || lab != drawnB) {
    drawnB = lab; drawnA = ""; drawnLit = -1;
    gfx->fillScreen(RGB565_BLACK);
    gfx->setTextSize(TS, TY);
    gfx->setTextColor(C_FG);
    gfx->setCursor(1, top);
    gfx->print(lab);
  }
  String v = pct >= 100 ? String("MAX") : String(pct) + "%";
  printValue(v, lab.length() * 6 * TS + 4 * k, bottom, TS, TY, C_FG, force);
  drawBar(2 * k, top - 7 * k - 2 * k, pct, force);
}

// Draws (force) or refreshes the current dashboard page.
static void drawDash(bool force) {
  static const char *lab[] = {"", "CPU", "RAM", "INT", "SD"};
  int k = K();
  if (force) { drawnA = drawnB = ""; drawnLit = -1; drawnPage = dashPage; }
  if (dashPage == 0) { drawNetPage(force); return; }
  if (dashPage == 5) { drawCastPage(force); return; }
  if (dashPage == 6) return;   // animation: drawn by animStep()
  if (dashPage == 9) { drawRemotePage(force); return; }
  if (dashPage == 10) { mkt::draw(force); return; }
  if (dashPage == 11) { wth::draw(force); return; }
  if (dashPage == 12) { trf::draw(force); return; }
  if (dashPage == 13) { tdr::draw(force); return; }
  if (dashPage >= 7) { drawClockPage(force); return; }

  int pct = 0;
  bool ok = true;
  if (dashPage == 1) {
    pct = cpuPct;
  } else if (dashPage == 2) {
    uint32_t tot = ESP.getHeapSize();
    pct = (tot - ESP.getFreeHeap()) * 100ULL / tot;
  } else {
    uint64_t tot, used;
    storeUsage(dashPage == 3 ? 1 : 0, tot, used);
    ok = tot > 0;
    pct = ok ? used * 100 / tot : 0;
  }
  // layout: label left and value right, same size and colour, bar at the bottom.
  // Width 4 is the most that fits "CPU" + "99%" side by side, so the text is
  // stretched upwards instead (4 wide, 6 tall). At 100% the value becomes "MAX".
  const int TS = 4 * k, TY = 6 * k;
  int bottom = 2 * k + 7 * TY;          // text from the top edge down to here
  int labW = strlen(lab[dashPage]) * 6 * TS;
  if (force) {
    gfx->fillScreen(RGB565_BLACK);
    gfx->setTextSize(TS, TY);
    gfx->setTextColor(C_FG);
    gfx->setCursor(1, bottom - 7 * TY);
    gfx->print(lab[dashPage]);
  }
  String v = !ok ? String("--") : pct >= 100 ? String("MAX") : String(pct) + "%";
  printValue(v, labW + 4 * k, bottom, TS, TY, ok ? C_FG : C_DIM, force);
  int barY = bottom + 7 * k;
  drawBar(barY, H - 2 * k - barY, pct, force);
}

// Page change: quick scan-line wipe (needs no extra RAM), then the new page.
static void showDashPage(bool wipe) {
  if (wipe) {
    int step = max(8, W / 12);
    for (int x = 0; x < W; x += step) {
      gfx->fillRect(x, 0, step, H, RGB565_BLACK);
      gfx->drawFastVLine(min(x + step, W - 1), 0, H, C_HI);
      delay(10);
    }
  }
  drawDash(true);
}

// The internal memory page only without a microSD: with a card everything goes there, the
// internal memory stays empty, and two storage bars in a row looked like "SD" twice.
static bool dashPageAvailable(int p) {
  if (p == 10) return mkt::pageOn();   // BTC etc.: prices and candles (market.h)
  if (p == 11) return wth::pageOn();    // Weather (weather.h)
  if (p == 12) return trf::pageOn();    // Traffic (traffic.h)
  if (p == 13) return tdr::pageOn();    // To Do reminders (todo_rem.h)
  if (p == 9 || (p >= 1 && p <= 4)) { bool r = rst::active(); if (p == 9) return r; if (r) return false; }   // another device instead of QuasiPC's CPU / RAM / storage
  return p >= 7 ? dashClock && clockValid() : p == 6 ? false : p == 5 ? phoneActive() : p == 4 ? sdOk : p == 3 ? (intOk && !sdOk) : true; }

#include "anims.h"

// Switches dashboard page, releasing the animation buffer if one was running.
static void setDashPage(int p, bool wipe) {
  if (dashPage == 6 && p != 6) animEnd();
  dashPage = p;
  dashSwitchAt = millis();
  showDashPage(wipe);
}
// A page that shows its items one after the other starts from the first.
static void enterPage(int p) {
  if (p == 9) rst::first();
  if (p == 10) mkt::first();
  if (p == 11) wth::first();
  if (p == 12) trf::first();
  if (p == 13) tdr::first();
  setDashPage(p, true);
}
// The apps set to "Always" on the screen: BTC etc. (10), Weather (11), Traffic (12, in its hours).
static bool fixedPage(int p) { return p == 10 ? mkt::fixedOn() : p == 11 ? wth::fixedOn() : p == 12 ? trf::fixedOn() : false; }
static bool anyFixed() { return fixedPage(10) || fixedPage(11) || fixedPage(12); }

static void stopVideo();
static void startAnim(int kind) {
  if (mode != M_HOME) { stopVideo(); mode = M_HOME; }
  if (animBegin(kind)) { dashPage = 6; dashSwitchAt = millis(); }
}

// ---------- Screen: text viewer ----------
// Decodes one UTF-8 code point to a Latin-1 glyph of the text font.
// Returns 0 at end of file, -1 for code points to skip.
static int readGlyph(File &f) {
  int c = f.read();
  if (c < 0) return 0;
  if (c < 0x80) return c;
  uint32_t cp;
  int extra;
  if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
  else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
  else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; extra = 3; }
  else return '?';   // stray byte (not UTF-8: e.g. Latin-1)
  while (extra--) {
    int n = f.peek();
    if (n < 0 || (n & 0xC0) != 0x80) return '?';
    cp = (cp << 6) | (f.read() & 0x3F);
  }
  if (cp >= 0x20 && cp <= 0xFF) return cp;
  switch (cp) {
    case 0x2019: case 0x2018: return '\'';
    case 0x201C: case 0x201D: return '"';
    case 0x2013: case 0x2014: return '-';
    case 0x20AC: return 'E';
    case 0x2026: return 0xB7;
    case 0xFEFF: return -1;   // BOM
    default: return '?';
  }
}

// Renders one page starting at byte `start`. Returns the offset of the next
// page, or -1 if the file ends on this page.
static int32_t renderTextPage(File &f, uint32_t start) {
  f.seek(start);
  int glyph[MAXCOLS + 1];
  uint32_t off[MAXCOLS + 1];
  int len = 0, row = 0;

  auto emit = [&](int n) {
    gfx->setCursor(1, HDR + 9 + row * LINE_H);   // u8g2 fonts: y is the baseline
    for (int i = 0; i < n; i++) gfx->write((uint8_t)glyph[i]);
    row++;
  };

  while (row < ROWS) {
    uint32_t pos = f.position();
    int g = readGlyph(f);
    if (g == 0) {                       // EOF
      if (len) emit(len);
      return -1;
    }
    if (g < 0 || g == '\r') continue;
    if (g == '\t') g = ' ';
    if (g == '\n') { emit(len); len = 0; continue; }
    glyph[len] = g;
    off[len] = pos;
    len++;
    if (len > COLS) {                   // overflow: wrap at the last space
      int cut = COLS;
      for (int i = COLS; i > COLS / 2; i--)
        if (glyph[i] == ' ') { cut = i; break; }
      emit(cut);
      int skip = (glyph[cut] == ' ') ? cut + 1 : cut;
      if (row >= ROWS) return skip < len ? off[skip] : f.position();
      memmove(glyph, glyph + skip, (len - skip) * sizeof(int));
      memmove(off, off + skip, (len - skip) * sizeof(uint32_t));
      len -= skip;
    }
  }
  // Page full: the next page starts at the first char not yet printed
  uint32_t next = len ? off[0] : f.position();
  if (!len && f.peek() < 0) return -1;
  return next;
}

static void showTextPage() {
  File f = store(curStore)->open(curPath, "r");
  if (!f) return;
  gfx->fillScreen(RGB565_BLACK);
  gfx->setFont(u8g2_font_6x10_tf);
  gfx->setUTF8Print(false);
  gfx->setTextColor(C_FG);
  int32_t next = renderTextPage(f, pageStart[curPage]);
  gfx->setFont((const GFXfont *)nullptr);   // back to the built-in font
  textEof = next < 0;
  if (!textEof && (int)pageStart.size() == curPage + 1) pageStart.push_back(next);
  String pg = String(curPage + 1) + (textEof ? "." : ">");
  titleBar(baseName(curPath), pg, C_FG);
  f.close();
}

// ---------- Screen: images ----------
// Per-pixel colour filter, applied while drawing: costs no extra RAM.
static inline uint16_t filterPx(uint16_t c) {
  int r = c >> 11, g = (c >> 5) & 63, b = c & 31;
  if (filterMode == 1) {          // strong blue-light filter: no blue, half green (amber)
    b = 0;
    g = g / 2;
  } else if (filterMode == 2) {   // monochrome tinted with the theme colour
    int y = (r * 2 * 77 + g * 150 + b * 2 * 29) >> 8;   // luminance 0..63
    const uint8_t *t = THEMES[theme][0];
    r = y * t[0] / (63 * 8);
    g = y * t[1] / (63 * 4);
    b = y * t[2] / (63 * 8);
  }
  int f = swDim();
  if (f < 100) { r = r * f / 100; g = g * f / 100; b = b * f / 100; }
  return (r << 11) | (g << 5) | b;
}
static void filterBuf(uint16_t *p, int n) {
  if (filterMode || swDim() < 100) for (int i = 0; i < n; i++) p[i] = filterPx(p[i]);
}

// The JPEG decoder is ~18 KB: it exists only while an image is decoded or a video plays.
static JPEGDEC *jpeg = nullptr;
static bool jpegAlloc() {
  if (!jpeg) jpeg = new (std::nothrow) JPEGDEC;
  return jpeg != nullptr;
}
static void jpegFree() {
  delete jpeg;
  jpeg = nullptr;
}

static File imgFile;
static int jpegDraw(JPEGDRAW *d) {
  filterBuf(d->pPixels, d->iWidth * d->iHeight);
  gfx->draw16bitRGBBitmap(d->x, d->y, d->pPixels, d->iWidth, d->iHeight);
  return 1;
}
static void *jOpen(const char *, int32_t *size) { *size = imgFile.size(); return &imgFile; }
static void jClose(void *) {}
static int32_t jRead(JPEGFILE *p, uint8_t *buf, int32_t n) {
  int32_t r = imgFile.read(buf, n);
  p->iPos = imgFile.position();
  return r;
}
static int32_t jSeek(JPEGFILE *p, int32_t pos) {
  imgFile.seek(pos);
  p->iPos = pos;
  return pos;
}

// Decodes the JPEG already opened in `jpeg`, scaled (1/1..1/8) and centred.
static bool decodeFit(bool clear) {
  int w = jpeg->getWidth(), h = jpeg->getHeight();
  int scale = 1, opt = 0;
  const int opts[] = {0, JPEG_SCALE_HALF, JPEG_SCALE_QUARTER, JPEG_SCALE_EIGHTH};
  for (int i = 0; i < 4; i++) {
    scale = 1 << i; opt = opts[i];
    if (w / scale <= W && h / scale <= H) break;
  }
  int x = (W - w / scale) / 2, y = (H - h / scale) / 2;
  if (clear) gfx->fillScreen(RGB565_BLACK);
  jpeg->setPixelType(RGB565_LITTLE_ENDIAN);
  int ok = jpeg->decode(x < 0 ? 0 : x, y < 0 ? 0 : y, opt);
  jpeg->close();
  return ok;
}

static String showJpeg() {
  if (!jpegAlloc()) return "not enough memory for the JPEG decoder";
  if (!jpeg->open(curPath.c_str(), jOpen, jClose, jRead, jSeek, jpegDraw)) return "invalid JPEG";
  if (jpeg->getWidth() > W * 16 || jpeg->getHeight() > H * 16) { jpeg->close(); return "JPEG troppo grande"; }
  return decodeFit(true) ? "" : "decode error (progressive JPEG?)";
}

// Uncompressed 24/32-bit BMP, scaled down by an integer factor to fit.
static String showBmp() {
  uint8_t hd[54];
  if (imgFile.read(hd, 54) != 54 || hd[0] != 'B' || hd[1] != 'M') return "invalid BMP";
  uint32_t dataOff = hd[10] | hd[11] << 8 | hd[12] << 16 | hd[13] << 24;
  int32_t w = hd[18] | hd[19] << 8 | hd[20] << 16 | hd[21] << 24;
  int32_t h = hd[22] | hd[23] << 8 | hd[24] << 16 | hd[25] << 24;
  int bpp = hd[28] | hd[29] << 8;
  uint32_t comp = hd[30] | hd[31] << 8;
  if ((bpp != 24 && bpp != 32) || (comp != 0 && comp != 3)) return "only uncompressed 24/32-bit BMP";
  bool flip = h > 0;
  if (h < 0) h = -h;
  int scale = 1;
  while (w / scale > W || h / scale > H) scale++;
  int ow = w / scale, oh = h / scale;
  int x0 = (W - ow) / 2, y0 = (H - oh) / 2;
  int bytesPP = bpp / 8;
  uint32_t rowSize = ((w * bpp + 31) / 32) * 4;
  std::vector<uint8_t> src(rowSize);
  std::vector<uint16_t> line(ow);
  gfx->fillScreen(RGB565_BLACK);
  for (int oy = 0; oy < oh; oy++) {
    int sy = oy * scale;
    int fileRow = flip ? (h - 1 - sy) : sy;
    imgFile.seek(dataOff + (uint32_t)fileRow * rowSize);
    if (imgFile.read(src.data(), rowSize) != (int)rowSize) break;
    for (int ox = 0; ox < ow; ox++) {
      const uint8_t *p = &src[ox * scale * bytesPP];
      line[ox] = RGB565(p[2], p[1], p[0]);
    }
    filterBuf(line.data(), ow);
    gfx->draw16bitRGBBitmap(x0, y0 + oy, line.data(), ow, 1);
  }
  return "";
}

static void showInfoCard(const String &why) {
  File f = store(curStore)->open(curPath, "r");
  gfx->fillScreen(RGB565_BLACK);
  titleBar(baseName(curPath), f ? fmtSize(f.size()) : String("?"), C_FG);
  gfx->setTextColor(C_HI);
  gfx->setTextWrap(true);
  gfx->setCursor(1, HDR + 3);
  gfx->println(why.length() ? why : String("Can't display this format. Hex:"));
  if (!f) return;
  int bpr = constrain((COLS - 5) / 4, 1, 8);       // bytes per row that fit
  uint8_t b[8];
  gfx->setTextColor(C_MID);
  gfx->setTextWrap(false);
  for (int r = 0, y = gfx->getCursorY() + 2; y + 8 <= H; r++, y += LINE_H) {
    int n = f.read(b, bpr);
    if (n <= 0) break;
    gfx->setCursor(1, y);
    gfx->printf("%04X ", r * bpr);
    for (int i = 0; i < bpr; i++) i < n ? gfx->printf("%02X ", b[i]) : gfx->print("   ");
    for (int i = 0; i < n; i++) gfx->write(b[i] >= 32 && b[i] < 127 ? b[i] : '.');
  }
  f.close();
}

static void showMessage(const String &title, const String &body) {
  gfx->fillScreen(RGB565_BLACK);
  titleBar(title, "", C_FG);
  gfx->setTextColor(C_FG);
  gfx->setTextSize(1);
  gfx->setTextWrap(true);
  gfx->setCursor(0, HDR + 4);
  gfx->print(body);
  gfx->setTextWrap(false);
}

// ---------- MJPEG video (a plain sequence of JPEG frames) ----------
static void stopVideo() {
  if (vidFile) vidFile.close();
  free(vbuf);
  vbuf = nullptr;
  jpegFree();
}

static bool startVideo(fs::FS *fsys, const String &path) {
  stopVideo();
  vbuf = (uint8_t *)malloc(VBUF);
  vidFile = fsys->open(path, "r");
  if (!vbuf || !vidFile || !jpegAlloc()) { stopVideo(); return false; }
  gfx->fillScreen(RGB565_BLACK);
  mode = M_VIDEO;
  vidNextAt = millis();
  return true;
}

// Reads the next frame (SOI ... EOI) and draws it. False at end of file.
static bool videoFrame() {
  int c, prev = -1;
  while ((c = vidFile.read()) >= 0) {        // look for the Start Of Image marker
    if (prev == 0xFF && c == 0xD8) break;
    prev = c;
  }
  if (c < 0) return false;
  vbuf[0] = 0xFF; vbuf[1] = 0xD8;
  size_t len = 2;
  while (len < VBUF) {
    int n = vidFile.read(vbuf + len, min((size_t)4096, VBUF - len));
    if (n <= 0) return false;
    size_t from = len > 2 ? len - 1 : 2;
    len += n;
    for (size_t i = from; i + 1 < len; i++) {
      if (vbuf[i] == 0xFF && vbuf[i + 1] == 0xD9) {   // End Of Image
        size_t flen = i + 2;
        vidFile.seek(vidFile.position() - (len - flen));
        if (jpeg->openRAM(vbuf, flen, jpegDraw)) decodeFit(false);
        return true;
      }
    }
  }
  return true;   // frame bigger than the buffer: skipped
}

static bool isVideo(const String &e) {
  return e == "mp4" || e == "m4v" || e == "mov" || e == "mkv" || e == "webm" || e == "avi" || e == "3gp";
}

static bool isText(const String &e) {
  static const char *t[] = {"txt", "md", "csv", "log", "json", "ini", "cfg", "conf", "xml", "html",
                            "htm", "css", "js", "c", "cpp", "h", "hpp", "py", "sh", "yaml", "yml",
                            "srt", "toml", "ino", "nfo", ""};
  for (auto x : t) if (e == x) return true;
  return false;
}

// Puts a file on the LCD. Returns "" on success or an error message.
static String showFile(int s, const String &path) {
  if (hasScreen) setScreen(true);   // something was sent to the screen: switch it on
  fs::FS *fsys = store(s);
  if (!fsys || !safePath(path)) return "invalid path";
  if (!fsys->exists(path)) return "file not found";
  String e = ext(path);
  if (isVideo(e)) {
    // The C6 has no video decoder and far too little power for H.264/MP4.
    // An .mjpeg twin (sequence of JPEG frames) can play; otherwise the phone does it.
    String mj = path.substring(0, path.lastIndexOf('.')) + ".mjpeg";
    if (!fsys->exists(mj)) return "NEEDS_PHONE";
    stopVideo();
    curStore = s;
    curPath = mj;
    return startVideo(fsys, mj) ? "" : "not enough memory for the video";
  }
  stopVideo();
  curStore = s;
  curPath = path;
  if (e == "mjpeg" || e == "mjpg") {
    if (!startVideo(fsys, path)) return "not enough memory for the video";
    return "";
  }
  if (e == "jpg" || e == "jpeg" || e == "bmp") {
    imgFile = fsys->open(path, "r");
    String err = (e == "bmp") ? showBmp() : showJpeg();
    imgFile.close();
    jpegFree();
    if (err.length()) { mode = M_INFO; showInfoCard(err); return err; }
    mode = M_IMAGE;
    return "";
  }
  if (isText(e)) {
    mode = M_TEXT;
    pageStart.assign(1, 0);
    curPage = 0;
    showTextPage();
    return "";
  }
  mode = M_INFO;
  showInfoCard("");
  return "";
}

static void goHome() {
  stopVideo();
  mode = M_HOME;
  dashSwitchAt = millis();
  showDashPage(false);
}

static void pageStep(int dir) {
  if (mode != M_TEXT) return;
  if (dir > 0) {
    if (textEof) curPage = 0;   // wrap around to the first page
    else curPage++;
  } else if (curPage > 0) {
    curPage--;
  }
  showTextPage();
}

namespace shr { static void redraw(); }   // share.h: a QR on the screen
static void nasRedraw() {
  if (mode == M_HOME) showDashPage(false);
  else if (mode == M_TEXT) showTextPage();
  else if (mode == M_IMAGE || mode == M_INFO) { if (curPath.length()) showFile(curStore, curPath); else shr::redraw(); }
}

// ---------- Web UI ----------
#include "index_html.h"
#include "zipfmt.h"      // Download as ZIP

static int argStore() { return server.arg("s").toInt() == 1 ? 1 : 0; }

static void handleList() {
  checkAuth();
  trackClient();
  int s = argStore();
  String d = server.arg("d");
  if (d == "") d = "/";
  fs::FS *fsys = store(s);
  if (fsys && safePath(d) && !canSee(s, d)) { deny(); return; }
  uint64_t t, u;
  storeUsage(s, t, u);
  // Sent in pieces of ~1 KB: a folder with thousands of files never needs more RAM than that.
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  String j = "{\"ok\":" + String(fsys ? "true" : "false") +
             ",\"total\":" + String((double)t, 0) + ",\"used\":" + String((double)u, 0) +
             ",\"w\":" + (permFor(s, d) >= P_WRITE ? "1" : "0") + ",\"files\":[";
  j.reserve(1200);
  if (fsys && safePath(d)) {
    File dir = fsys->open(d);
    bool first = true;
    if (dir && dir.isDirectory()) {
      for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
        String n = baseName(f.name());
        String cp = (d == "/" ? "" : d) + "/" + n;
        if (n[0] != '.' && canSee(s, cp)) {   // hidden entries (e.g. /.apps) are not listed
          if (!first) j += ',';
          first = false;
          j += "{\"n\":\"" + jsonEsc(n) + "\",\"s\":" + String((uint32_t)f.size()) +
               ",\"d\":" + (f.isDirectory() ? "1" : "0") + ",\"p\":" + String(permFor(s, cp)) +
               ",\"t\":" + String((uint32_t)f.getLastWrite()) + "}";   // t: for the phone's cache of thumbnails
          if (j.length() > 1000) { server.sendContent(j); j = ""; }
        }
        f.close();
      }
    }
  }
  j += "]}";
  server.sendContent(j);
  server.sendContent("");   // end of the response
}

static File uploadFile;
static String uploadErr, uploadTmp, uploadDst;
static void handleUploadData() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    uploadErr = "";
    checkAuth();
    int s = argStore();
    fs::FS *fsys = store(s);
    String d = server.arg("d");
    if (d == "") d = "/";
    String p = (d == "/" ? "" : d) + "/" + baseName(up.filename);
    if (!fsys || !safePath(p) || up.filename == "") { uploadErr = "invalid destination"; return; }
    if (permFor(s, d) < P_WRITE) { uploadErr = "no permission to write here"; return; }
    uint64_t need = server.clientContentLength() > 0 ? (uint64_t)server.clientContentLength() : 0;   // the file + a few hundred bytes of form
    if (!storeRoom(s, need)) { uploadErr = roomMsg(need); return; }
    // Written as a hidden ".part-name" first: an upload that breaks off leaves no half file in
    // sight, and a file of the same name stays until the new one is complete.
    uploadDst = p;
    uploadTmp = (d == "/" ? "" : d) + "/.part-" + baseName(up.filename);
    uploadFile = fsys->open(uploadTmp, "w");
    if (!uploadFile) uploadErr = "can't create " + p;
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (uploadFile && uploadFile.write(up.buf, up.currentSize) != up.currentSize) {
      uploadErr = "storage full?";
      uploadFile.close();
    }
  } else if (up.status == UPLOAD_FILE_END || up.status == UPLOAD_FILE_ABORTED) {
    if (uploadFile) uploadFile.close();
    fs::FS *fsys = store(argStore());
    if (up.status == UPLOAD_FILE_ABORTED) uploadErr = "upload interrupted";
    if (fsys && uploadTmp.length()) {
      if (uploadErr.length()) fsys->remove(uploadTmp);
      else {
        if (fsys->exists(uploadDst)) fsys->remove(uploadDst);
        if (!fsys->rename(uploadTmp, uploadDst)) { fsys->remove(uploadTmp); uploadErr = "can't save " + uploadDst; }
      }
    }
    uploadTmp = "";
  }
}
static void handleUploadDone() {
  trackClient();
  storeChanged();
  if (uploadErr.length()) server.send(uploadErr.startsWith("no perm") ? 403 : uploadErr.startsWith("Not enough") ? 507 : 500, "text/plain", "Error: " + uploadErr);
  else server.send(200, "text/plain", "Uploaded: " + baseName(server.upload().filename));
  if (mode == M_HOME) goHome();   // refresh free space
}

static void streamPath(fs::FS *fsys, const String &p, bool headOnly);

static void handleDownload() {
  int s = argStore();
  fs::FS *fsys = store(s);
  String p = server.arg("p");
  if (!fsys || !safePath(p)) { server.send(400, "text/plain", "invalid path"); return; }
  if (!needPath(s, p, P_READ)) return;
  server.sendHeader("Content-Disposition", "attachment; filename=\"" + baseName(p) + "\"");
  streamPath(fsys, p, false);
}

static const char *mimeFor(const String &e) {
  static const char *m[][2] = {
    {"mp4", "video/mp4"}, {"m4v", "video/mp4"}, {"mov", "video/quicktime"}, {"webm", "video/webm"},
    {"mkv", "video/x-matroska"}, {"3gp", "video/3gpp"}, {"mp3", "audio/mpeg"}, {"m4a", "audio/mp4"},
    {"wav", "audio/wav"}, {"ogg", "audio/ogg"}, {"flac", "audio/flac"}, {"aac", "audio/aac"},
    {"opus", "audio/ogg"}, {"oga", "audio/ogg"}, {"weba", "audio/webm"}, {"jpg", "image/jpeg"},
    {"jpeg", "image/jpeg"}, {"png", "image/png"}, {"gif", "image/gif"}, {"bmp", "image/bmp"},
    {"webp", "image/webp"}, {"svg", "image/svg+xml"}, {"pdf", "application/pdf"},
    {"json", "application/json"}, {"html", "text/plain; charset=utf-8"}};
  for (auto &x : m) if (e == x[0]) return x[1];
  return isText(e) ? "text/plain; charset=utf-8" : "application/octet-stream";
}

// Streams a file to the browser. Supports "Range: bytes=a-b" (needed by
// phones to play and seek videos). Open ranges are capped at 512 KB per
// request so the server stays responsive: the browser simply asks again.
// ---- Streaming scheduler ----
// The web server runs on one task, so a long transfer would block everybody.
// Media is therefore served in slices (HTTP Range): the more devices are
// streaming, the smaller each slice, so requests from different users
// interleave fairly. Transfers yield regularly to Wi-Fi and the other tasks,
// a 5th simultaneous streamer or low memory gets "503, retry in 2 s".
struct Streamer { uint32_t ip, at; };
static Streamer streamers[4];
static bool streamingNow() {
  for (auto &x : streamers) if (x.at && millis() - x.at < 3000) return true;
  return false;
}
// Registers the client; returns how many are streaming, or 0 if there is no room.
static int noteStreamer(uint32_t ip) {
  int n = 0, slot = -1;
  for (int i = 0; i < 4; i++) {
    bool active = streamers[i].at && millis() - streamers[i].at < 5000;
    if (streamers[i].ip == ip) slot = i;
    else if (active) n++;
    else if (slot < 0) slot = i;
  }
  if (slot < 0) return 0;
  streamers[slot] = {ip, millis() | 1};
  return n + 1;
}

static void streamPath(fs::FS *fsys, const String &p, bool headOnly) {
  int sharing = noteStreamer((uint32_t)server.client().remoteIP());
  if (!sharing || ESP.getFreeHeap() < 30000 || bgLowRam()) {
    server.sendHeader("Retry-After", "2");
    server.send(503, "text/plain", "Busy: too many transfers at once, try again shortly");
    return;
  }
  uint32_t slice = max(64u * 1024, 384u * 1024 / sharing);
  File f = fsys->open(p, "r");
  if (!f || f.isDirectory()) { server.send(404, "text/plain", "not found"); return; }
  uint32_t size = f.size(), start = 0, end = size ? size - 1 : 0;
  int code = 200;
  String r = server.header("Range");
  if (r.startsWith("bytes=")) {
    int dash = r.indexOf('-');
    String a = r.substring(6, dash), b = r.substring(dash + 1);
    if (a.length()) {
      start = a.toInt();
      end = b.length() ? (uint32_t)b.toInt() : size - 1;
      end = min(end, start + slice - 1);   // fair share: the client asks again for the rest
    } else {
      start = size - min((uint32_t)b.toInt(), size);   // "bytes=-N": last N bytes
    }
    if (end >= size) end = size - 1;
    if (start >= size || start > end) {
      server.sendHeader("Content-Range", "bytes */" + String(size));
      server.send(416, "text/plain", "");
      return;
    }
    code = 206;
    server.sendHeader("Content-Range", "bytes " + String(start) + "-" + String(end) + "/" + String(size));
  }
  uint32_t len = size ? end - start + 1 : 0;
  server.sendHeader("Accept-Ranges", "bytes");
  server.setContentLength(len);
  server.send(code, mimeFor(ext(p)), "");
  if (headOnly) { f.close(); return; }
  f.seek(start);
  const size_t BUF = 4096;
  uint8_t *buf = (uint8_t *)malloc(BUF);   // only while transferring
  if (!buf) { f.close(); return; }
  WiFiClient c = server.client();
  uint32_t chunks = 0;
  while (len && c.connected()) {
    int n = f.read(buf, min((uint32_t)BUF, len));
    if (n <= 0) break;
    if (c.write(buf, n) != (size_t)n) break;
    len -= n;
    if (++chunks % 8 == 0) {       // every 32 KB: breathe, and stay registered as streaming
      delay(1);
      if (bgYield) bgYield();      // an app is open: its screen goes on
      noteStreamer((uint32_t)c.remoteIP());
    }
  }
  free(buf);
  f.close();
}

static void handleRaw() {
  int s = argStore();
  fs::FS *fsys = store(s);
  String p = server.arg("p");
  if (!fsys || !safePath(p)) { server.send(400, "text/plain", "invalid path"); return; }
  if (!needPath(s, p, P_READ)) return;
  streamPath(fsys, p, false);
}

static bool davZipInfo(fs::FS *fsys, const String &dir, uint32_t &size);   // below: the folders' ZIPs on the network drive
static void davZipSend(fs::FS *fsys, const String &dir, bool headOnly);
#include "webdav.h"

static String parentOf(const String &p) {
  int i = p.lastIndexOf('/');
  return i <= 0 ? String("/") : p.substring(0, i);
}

// ---------- Trash ----------
// Deleting from the NAS page moves the item into /.sys/trash/<id>/ of the same storage (a rename:
// instant, whatever its size). Next to it ".from" says when ("unix time", 0 if the board had no
// clock yet: then the 30 days start the first time the clock is known) and where it was.
// Restored to its place; deleted for good after 30 days, or by hand. Apps never see /.sys.
static const char TRASH[] = "/.sys/trash";
static const uint32_t TRASH_DAYS = 30;
static uint32_t trashSeq = 0;
static bool inTrash(const String &p) { return p == TRASH || p.startsWith(String(TRASH) + "/"); }
static bool toTrash(fs::FS *fsys, const String &p) {
  mkdirs(*fsys, TRASH);
  uint32_t t = clockValid() ? (uint32_t)time(nullptr) : 0;
  String id;
  do id = String(TRASH) + "/" + String(t ? t : millis()) + "-" + String(++trashSeq);
  while (fsys->exists(id));
  if (!fsys->mkdir(id)) return false;
  File f = fsys->open(id + "/.from", "w");
  if (!f) { fsys->rmdir(id); return false; }
  f.print(String(t) + "\n" + p);
  f.close();
  if (fsys->rename(p, id + "/" + baseName(p))) { storeChanged(); return true; }
  fsys->remove(id + "/.from");
  fsys->rmdir(id);
  return false;
}
struct TrashItem { String name, from; uint32_t t = 0, size = 0; bool dir = false; };
static bool trashRead(fs::FS *fsys, const String &id, TrashItem &it) {   // id: the folder's name in TRASH
  String base = String(TRASH) + "/" + id;
  File f = fsys->open(base + "/.from", "r");
  if (!f) return false;
  it.t = f.readStringUntil('\n').toInt();
  it.from = f.readString();
  f.close();
  File d = fsys->open(base);
  if (!d || !d.isDirectory()) return false;
  bool got = false;
  for (File c = d.openNextFile(); c; c = d.openNextFile()) {
    String n = baseName(c.name());
    if (n != ".from" && !got) { it.name = n; it.dir = c.isDirectory(); it.size = it.dir ? 0 : c.size(); got = true; }
    c.close();
  }
  d.close();
  return got && it.from.startsWith("/");
}
static bool trashId(const String &id) { return id.length() && id.length() < 40 && id.indexOf('/') < 0 && id.indexOf("..") < 0; }
// Items older than 30 days go; those put there without a clock start counting now.
static void trashPurge(fs::FS *fsys) {
  if (!clockValid()) return;
  uint32_t now = time(nullptr);
  size_t kept = 0;
  while (true) {
    std::vector<String> ids = childBatch(fsys, TRASH, kept);
    if (ids.empty()) break;
    for (auto &id : ids) {
      TrashItem it;
      String base = String(TRASH) + "/" + id;
      if (!trashRead(fsys, id, it)) {   // broken: removed only if nothing of the user's is inside
        if (childBatch(fsys, base, 0, 2).size() <= (fsys->exists(base + "/.from") ? 1u : 0u)) rmrf(fsys, base);
        if (fsys->exists(base)) kept++;
        continue;
      }
      if (!it.t) {
        File f = fsys->open(base + "/.from", "w");
        if (f) { f.print(String(now) + "\n" + it.from); f.close(); }
        kept++;
      } else if (now > it.t && now - it.t > TRASH_DAYS * 86400UL) { rmrf(fsys, base); if (fsys->exists(base)) kept++; }
      else kept++;
    }
    delay(1);
  }
}
// GET /api/trash?s=  what the user may see: [{id, n, from, t, s, d, w}] (w: may restore or delete it)
static void handleTrash() {
  checkAuth();
  trackClient();
  int s = argStore();
  fs::FS *fsys = store(s);
  if (!fsys) { server.send(400, "text/plain", "No such storage"); return; }
  if (baseLevel() < P_READ) { deny(); return; }
  trashPurge(fsys);
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  String j = "{\"days\":" + String(TRASH_DAYS) + ",\"items\":[";
  bool first = true;
  size_t skip = 0;
  int n = 0;
  while (n < 2000) {
    std::vector<String> ids = childBatch(fsys, TRASH, skip);
    if (ids.empty()) break;
    skip += ids.size();
    for (auto &id : ids) {
      TrashItem it;
      if (!trashRead(fsys, id, it) || !canSee(s, it.from)) continue;
      if (!first) j += ',';
      first = false;
      n++;
      j += "{\"id\":\"" + jsonEsc(id) + "\",\"n\":\"" + jsonEsc(it.name) + "\",\"from\":\"" + jsonEsc(it.from) +
           "\",\"t\":" + String(it.t) + ",\"s\":" + String(it.size) + ",\"d\":" + (it.dir ? "1" : "0") +
           ",\"w\":" + (permFor(s, it.from) >= P_WRITE && !restrictedBelow(s, it.from) ? "1" : "0") + "}";
      if (j.length() > 1000) { server.sendContent(j); j = ""; }
    }
  }
  j += "]}";
  server.sendContent(j);
  server.sendContent("");
}
// POST /api/trash/restore?s=&id=   /api/trash/del?s=&id=   /api/trash/empty?s=  (what the user may change)
static void handleTrashOp(int op) {   // 0 restore, 1 delete for good, 2 empty
  checkAuth();
  trackClient();
  int s = argStore();
  fs::FS *fsys = store(s);
  if (!fsys) { server.send(400, "text/plain", "No such storage"); return; }
  if (op == 2) {
    int done = 0, left = 0;
    size_t skip = 0;
    while (true) {
      std::vector<String> ids = childBatch(fsys, TRASH, skip);
      if (ids.empty()) break;
      for (auto &id : ids) {
        TrashItem it;
        String base = String(TRASH) + "/" + id;
        if (trashRead(fsys, id, it) && permFor(s, it.from) >= P_WRITE && !restrictedBelow(s, it.from)) rmrf(fsys, base);
        if (fsys->exists(base)) { skip++; left++; } else done++;
      }
      delay(1);
    }
    storeChanged();
    server.send(200, "text/plain", left ? String(done) + " deleted; " + left + " belong to folders you can't change" : String("The Trash is empty"));
    return;
  }
  String id = server.arg("id"), base = String(TRASH) + "/" + id;
  TrashItem it;
  if (!trashId(id) || !trashRead(fsys, id, it)) { server.send(404, "text/plain", "Not in the Trash"); return; }
  if (permFor(s, it.from) < P_WRITE || restrictedBelow(s, it.from)) { deny(); return; }
  if (op == 1) {
    rmrf(fsys, base);
    server.send(fsys->exists(base) ? 500 : 200, "text/plain", fsys->exists(base) ? "Delete failed" : "Deleted for good: " + it.name);
    return;
  }
  String parent = parentOf(it.from), dst = it.from;
  mkdirs(*fsys, parent);
  for (int k = 2; fsys->exists(dst) && k < 100; k++) {   // something new took its place: "name (2).ext"
    String n = baseName(it.from);
    int dot = it.dir ? -1 : n.lastIndexOf('.');
    String nn = dot > 0 ? n.substring(0, dot) + " (" + k + ")" + n.substring(dot) : n + " (" + k + ")";
    dst = (parent == "/" ? "" : parent) + "/" + nn;
  }
  if (!fsys->rename(base + "/" + it.name, dst)) { server.send(500, "text/plain", "Restore failed"); return; }
  fsys->remove(base + "/.from");
  fsys->rmdir(base);
  storeChanged();
  server.send(200, "text/plain", "Restored: " + dst);
}

// ---------- Download as ZIP ----------
// POST /api/zip  s, d (the folder), n (one per file or folder of d; repeated): the ZIP is made
// while it is sent (src/zipfmt.h). check=1: only counts, {files, bytes} or the reason why not.
// The central directory waits in a temporary file (/.sys/tmp), not in RAM.
struct ZipJob {
  fs::FS *fsys = nullptr;
  int s = 0;
  bool dry = true, ok = true;
  uint32_t entries = 0, off = 0, limit = 0, deadline = 0;   // limit/deadline: a count that gives up (the drive's listings)
  uint64_t bytes = 0, names = 0;
  File cd;
  uint8_t *buf = nullptr;
  uint32_t chunks = 0;
  void put(const uint8_t *b, size_t len) {
    if (!ok) return;
    if (!server.client().connected()) { ok = false; return; }
    server.sendContent((const char *)b, len);
    off += len;
    if (++chunks % 8 == 0) { delay(1); if (bgYield) bgYield(); }
  }
};
static void zipEntry(ZipJob &z, const String &path, const String &name, bool dir, uint32_t size, time_t mt) {
  z.entries++;
  z.names += name.length();
  z.bytes += size;
  if (z.dry || !z.ok) return;
  uint32_t crc = 0;
  File f;
  if (!dir) {   // first the CRC, then the data (no data descriptors: see zipfmt.h)
    f = z.fsys->open(path, "r");
    if (!f) return;
    int r;
    while ((r = f.read(z.buf, 4096)) > 0) { crc = zipfmt::crc32(crc, z.buf, r); if (++z.chunks % 16 == 0) delay(1); }
    f.seek(0);
  }
  uint16_t tm, dt;
  zipfmt::dosTime(mt, tm, dt);
  uint8_t h[48];
  uint32_t at = z.off;
  z.put(h, zipfmt::local(h, crc, size, tm, dt, name.length()));
  z.put((const uint8_t *)name.c_str(), name.length());
  if (f) {
    uint32_t left = size;
    int r;
    while (left && z.ok && (r = f.read(z.buf, min((uint32_t)4096, left))) > 0) { z.put(z.buf, r); left -= r; }
    while (left && z.ok) {   // the file got shorter meanwhile: zeros keep the archive whole
      uint32_t k = min((uint32_t)4096, left);
      memset(z.buf, 0, k);
      z.put(z.buf, k);
      left -= k;
    }
    f.close();
  }
  z.cd.write(h, zipfmt::central(h, crc, size, tm, dt, name.length(), at, dir));
  z.cd.write((const uint8_t *)name.c_str(), name.length());
}
static void zipWalk(ZipJob &z, const String &path, const String &rel, int depth) {   // path: a folder; rel: its name in the ZIP
  File d = z.fsys->open(path);
  time_t mt = d ? d.getLastWrite() : 0;
  if (d) d.close();
  if (permFor(z.s, path) >= P_READ) zipEntry(z, path, rel + "/", true, 0, mt);
  if (depth > 16) return;
  size_t skip = 0;
  while (z.ok && z.entries <= 65535) {
    if (z.limit && (z.entries > z.limit || (int32_t)(millis() - z.deadline) > 0)) { z.ok = false; return; }
    std::vector<String> batch = childBatch(z.fsys, path, skip);
    if (batch.empty()) break;
    skip += batch.size();
    for (auto &n : batch) {
      if (n[0] == '.') continue;   // hidden: the system's, temporary files
      String cp = (path == "/" ? "" : path) + "/" + n;
      if (!canSee(z.s, cp)) continue;
      File f = z.fsys->open(cp);
      if (!f) continue;
      bool dir = f.isDirectory();
      uint32_t size = dir ? 0 : f.size();
      time_t t = f.getLastWrite();
      f.close();
      if (dir) zipWalk(z, cp, rel + "/" + n, depth + 1);
      else if (permFor(z.s, cp) >= P_READ) zipEntry(z, cp, rel + "/" + n, false, size, t);
    }
  }
}
static void zipAll(ZipJob &z, const String &d, const std::vector<String> &names) {
  for (auto &n : names) {
    String p = (d == "/" ? "" : d) + "/" + n;
    File f = z.fsys->open(p);
    if (!f) continue;
    bool dir = f.isDirectory();
    uint32_t size = dir ? 0 : f.size();
    time_t t = f.getLastWrite();
    f.close();
    if (dir) zipWalk(z, p, n, 0);
    else zipEntry(z, p, n, false, size, t);
  }
}
static String urlEnc(const String &s) {
  String o;
  for (uint8_t c : s) {
    if (isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~') o += (char)c;
    else { char b[4]; snprintf(b, 4, "%%%02X", c); o += b; }
  }
  return o;
}
static void zipSend(fs::FS *fsys, int s, const String &d, const std::vector<String> &names, std::function<void()> headers);
static void handleZip() {
  checkAuth();
  trackClient(true);
  int s = argStore();
  fs::FS *fsys = store(s);
  String d = server.arg("d");
  if (d == "") d = "/";
  std::vector<String> names;
  for (int i = 0; i < server.args(); i++)
    if (server.argName(i) == "n") {
      String n = server.arg(i);
      if (!n.length() || n.indexOf('/') >= 0 || n == "." || n == "..") { server.send(400, "text/plain", "Invalid name"); return; }
      names.push_back(n);
    }
  if (!fsys || !safePath(d) || names.empty()) { server.send(400, "text/plain", "Nothing to put in the ZIP"); return; }
  for (auto &n : names)
    if (!canSee(s, (d == "/" ? "" : d) + "/" + n)) { deny(); return; }
  ZipJob z;
  z.fsys = fsys;
  z.s = s;
  zipAll(z, d, names);   // first only counting
  if (!z.entries) { server.send(404, "text/plain", "Nothing you may download"); return; }
  if (!zipfmt::fits(z.entries, z.bytes, z.names)) {
    server.send(413, "text/plain", "Too big for one ZIP (at most 4 GB and 65535 files): choose fewer");
    return;
  }
  if (server.arg("check") == "1") {
    server.send(200, "application/json", "{\"files\":" + String(z.entries) + ",\"bytes\":" + String((double)z.bytes, 0) + "}");
    return;
  }
  String zn = names.size() == 1 ? names[0] : (d == "/" ? String("QuasiPC") : baseName(d));
  int dot = names.size() == 1 ? zn.lastIndexOf('.') : -1;
  if (dot > 0) zn = zn.substring(0, dot);
  zn += ".zip";
  String ascii;
  for (uint8_t c : zn) ascii += (c >= 32 && c < 127 && c != '"' && c != '\\') ? (char)c : '_';
  zipSend(fsys, s, d, names, [&] {
    server.sendHeader("Content-Disposition", "attachment; filename=\"" + ascii + "\"; filename*=UTF-8''" + urlEnc(zn));
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, "application/zip", "");
  });
}
// Sends the ZIP of `names` in folder d: headers() sends the answer's headers once the memory and
// the temporary file are there (else 503).
static void zipSend(fs::FS *fsys, int s, const String &d, const std::vector<String> &names, std::function<void()> headers) {
  ZipJob z;
  z.fsys = fsys;
  z.s = s;
  fs::FS &tf = appFS();   // the central directory, on the microSD if there is one
  mkdirs(tf, "/.sys/tmp");
  String tmp = "/.sys/tmp/zip-" + String(millis()) + ".cd";
  z.cd = tf.open(tmp, "w");
  z.buf = (uint8_t *)malloc(4096);
  if (!z.cd || !z.buf) {
    if (z.cd) z.cd.close();
    free(z.buf);
    tf.remove(tmp);
    server.send(503, "text/plain", "Not enough memory or space right now: try again");
    return;
  }
  headers();
  z.dry = false;
  zipAll(z, d, names);
  z.cd.close();
  uint32_t cdOff = z.off, cdSize = 0;
  File c = tf.open(tmp, "r");
  if (c) {
    int r;
    while (z.ok && (r = c.read(z.buf, 4096)) > 0) { z.put(z.buf, r); cdSize += r; }
    c.close();
  }
  uint8_t h[24];
  z.put(h, zipfmt::end(h, z.entries, cdSize, cdOff));
  free(z.buf);
  tf.remove(tmp);
  server.sendContent("");   // the end of a chunked answer (nothing when the length was given)
  Serial.printf("zip: %u entries, %u bytes%s\n", (unsigned)z.entries, (unsigned)z.off, z.ok ? "" : " (the download was stopped)");
}

// ---------- small edits of a file ----------
// POST /api/edit?s=&p=  e=<offset>:<length>:<hex> (repeated, in order): replaces `length` bytes at
// `offset` with the given bytes (length 0: inserts). The page uses it to turn a JPEG without
// touching its picture (the EXIF orientation). Same sizes: changed in place; else the file is
// copied with the changes into a hidden ".part-" file that then takes its place.
struct FileEdit { uint32_t off, len; std::vector<uint8_t> b; };
static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static void handleEdit() {
  int s = argStore();
  fs::FS *fsys = store(s);
  String p = server.arg("p");
  if (!fsys || !safePath(p) || p == "/") { server.send(400, "text/plain", "invalid path"); return; }
  if (!needPath(s, p, P_WRITE)) return;
  File f = fsys->open(p, "r");
  if (!f || f.isDirectory()) { if (f) f.close(); server.send(404, "text/plain", "Not found"); return; }
  uint32_t size = f.size();
  f.close();
  std::vector<FileEdit> eds;
  size_t total = 0;
  uint32_t last = 0;
  bool same = true;
  for (int i = 0; i < server.args(); i++) {
    if (server.argName(i) != "e") continue;
    String a = server.arg(i);
    int c1 = a.indexOf(':'), c2 = c1 < 0 ? -1 : a.indexOf(':', c1 + 1);
    if (c2 < 0) { server.send(400, "text/plain", "Bad edit"); return; }
    FileEdit e;
    e.off = strtoul(a.substring(0, c1).c_str(), nullptr, 10);
    e.len = strtoul(a.substring(c1 + 1, c2).c_str(), nullptr, 10);
    String h = a.substring(c2 + 1);
    total += h.length() / 2;
    if (h.length() % 2 || total > 4096 || e.off < last || e.off + e.len > size) { server.send(400, "text/plain", "Bad edit"); return; }
    for (unsigned k = 0; k < h.length(); k += 2) {
      int hi = hexv(h[k]), lo = hexv(h[k + 1]);
      if (hi < 0 || lo < 0) { server.send(400, "text/plain", "Bad edit"); return; }
      e.b.push_back(hi << 4 | lo);
    }
    if (e.b.size() != e.len) same = false;
    last = e.off + e.len;
    eds.push_back(std::move(e));
  }
  if (eds.empty()) { server.send(400, "text/plain", "No edits"); return; }
  bool ok = true;
  if (same) {
    File w = fsys->open(p, "r+");
    if (!w) ok = false;
    for (auto &e : eds) if (ok) { ok = w.seek(e.off) && w.write(e.b.data(), e.len) == e.len; }
    if (w) w.close();
  } else {
    String tmp = parentOf(p) + (parentOf(p) == "/" ? "" : "/") + ".part-" + baseName(p);
    File in = fsys->open(p, "r"), out = fsys->open(tmp, "w");
    uint8_t *buf = (uint8_t *)malloc(4096);
    ok = in && out && buf;
    uint32_t at = 0;
    auto copy = [&](uint32_t upto) {
      while (ok && at < upto) {
        int r = in.read(buf, min((uint32_t)4096, upto - at));
        if (r <= 0 || out.write(buf, r) != (size_t)r) ok = false;
        at += r;
      }
    };
    for (auto &e : eds) {
      copy(e.off);
      if (ok && e.b.size() && out.write(e.b.data(), e.b.size()) != e.b.size()) ok = false;
      if (ok && e.len) { at += e.len; in.seek(at); }
    }
    copy(size);
    free(buf);
    if (in) in.close();
    if (out) out.close();
    if (ok) { fsys->remove(p); ok = fsys->rename(tmp, p); }
    else fsys->remove(tmp);
  }
  storeChanged();
  server.send(ok ? 200 : 500, "text/plain", ok ? "Saved" : "Couldn't change the file (out of space?)");
}

// ---------- the folders' ZIPs on the network drive ----------
// Inside each folder (not the top one) the drive shows "<folder>.zip": its size is exact (counted
// first, at most 3000 entries and 1.5 s, else it isn't offered), so file managers copy it like a
// file; the board makes it while it is sent. A file of that name, if there is one, wins.
struct DavZipCache { String dir; uint32_t size = 0, at = 0; bool ok = false; };
static DavZipCache dzc[4];
static int dzcNext = 0;
static bool davZipInfo(fs::FS *fsys, const String &dir, uint32_t &size) {
  for (auto &c : dzc)
    if (c.at && c.dir == dir && millis() - c.at < 15000) { size = c.size; return c.ok; }   // drives ask again and again
  ZipJob z;
  z.fsys = fsys;
  z.s = davStore();
  z.limit = 3000;
  z.deadline = millis() + 1500;
  zipAll(z, parentOf(dir), {baseName(dir)});
  bool ok = z.ok && z.entries && zipfmt::fits(z.entries, z.bytes, z.names);
  size = ok ? (uint32_t)zipfmt::total(z.entries, z.bytes, z.names) : 0;
  dzc[dzcNext].dir = dir; dzc[dzcNext].size = size; dzc[dzcNext].at = millis() | 1; dzc[dzcNext].ok = ok;
  dzcNext = (dzcNext + 1) % 4;
  return ok;
}
static void davZipSend(fs::FS *fsys, const String &dir, bool headOnly) {
  uint32_t size;
  for (auto &c : dzc) if (c.dir == dir) c.at = 0;   // counted again: the size must be today's
  if (!davZipInfo(fsys, dir, size)) { server.send(404, "text/plain", "This folder is too big for a ZIP"); return; }
  if (headOnly) { server.setContentLength(size); server.send(200, "application/zip", ""); return; }
  zipSend(fsys, davStore(), parentOf(dir), {baseName(dir)}, [&] {
    server.setContentLength(size);
    server.send(200, "application/zip", "");
  });
}

static void handleDelete() {
  int s = argStore();
  fs::FS *fsys = store(s);
  String p = server.arg("p");
  if (!fsys || !safePath(p) || p == "/") { server.send(400, "text/plain", "invalid path"); return; }
  if (!needPath(s, p, P_WRITE)) return;
  if (restrictedBelow(s, p)) { server.send(403, "text/plain", "It contains folders you can't modify"); return; }
  if (!fsys->exists(p)) { server.send(404, "text/plain", "Not found"); return; }
  bool shr1 = server.arg("shred") == "1";      // written over with random bytes, then deleted (shred.h)
  if (shr1 && s != 0) { server.send(400, "text/plain", "Shred works only on the microSD"); return; }
  bool forever = server.arg("forever") == "1" || inTrash(p), ok;
  if (mode != M_HOME && curStore == s && underPath(curPath, p)) goHome();   // it may be on the screen: let it go first
  if (shr1) ok = shred::add(p);
  else if (forever) { rmrf(fsys, p); ok = !fsys->exists(p); }
  else ok = toTrash(fsys, p);
  if (mode == M_HOME) goHome();
  if (shr1) { server.send(ok ? 200 : 500, "text/plain", ok ? "Shredding: " + baseName(p) : "Couldn't shred it: it is still there"); return; }
  server.send(ok ? 200 : 500, "text/plain", ok ? (forever ? "Deleted: " : "In the Trash: ") + baseName(p)
                                              : String(forever ? "Delete failed" : "Couldn't move it to the Trash"));
}

static void handleMkdir() {
  int s = argStore();
  fs::FS *fsys = store(s);
  String p = server.arg("p");
  if (!fsys || !safePath(p)) { server.send(400, "text/plain", "invalid path"); return; }
  if (!needPath(s, parentOf(p), P_WRITE)) return;
  bool ok = fsys->mkdir(p);
  storeChanged();
  server.send(ok ? 200 : 500, "text/plain", ok ? "Folder created" : "Couldn't create the folder");
}

// Cut / copy & paste: moves or copies `p` (storage s) into folder `dd` (storage ds).
static void handleMove() {
  int s = argStore(), ds = server.arg("ds").toInt() == 1 ? 1 : 0;
  String p = server.arg("p"), dd = server.arg("dd");
  if (dd == "") dd = "/";
  bool copy = server.arg("copy") == "1";
  fs::FS *sf = store(s), *df = store(ds);
  if (!sf || !df || !safePath(p) || !safePath(dd) || p == "/") { server.send(400, "text/plain", "invalid path"); return; }
  checkAuth();
  trackClient();
  bool ok = permFor(s, p) >= (copy ? P_READ : P_WRITE) && (copy || !restrictedBelow(s, p)) && permFor(ds, dd) >= P_WRITE;
  if (!ok) { deny(); return; }
  String dst = (dd == "/" ? "" : dd) + "/" + baseName(p);
  if (s == ds && (dst == p || underPath(dd, p))) { server.send(400, "text/plain", "Can't put a folder inside itself"); return; }
  if (df->exists(dst)) { server.send(409, "text/plain", "Something with this name is already here"); return; }
  bool done;
  if (!copy && s == ds) done = sf->rename(p, dst);
  else {
    done = copyTree(sf, p, df, dst);
    if (done && !copy) rmrf(sf, p);
  }
  if (mode == M_HOME) goHome();
  server.send(done ? 200 : 500, "text/plain", done ? String(copy ? "Copied: " : "Moved: ") + baseName(p) : String("Operation failed (out of space?)"));
}

static void handleRename() {
  int s = argStore();
  fs::FS *fsys = store(s);
  String p = server.arg("p"), n = server.arg("n");
  n.trim();
  if (!fsys || !safePath(p) || p == "/" || !n.length() || n.indexOf('/') >= 0 || n.indexOf("..") >= 0) {
    server.send(400, "text/plain", "Invalid name");
    return;
  }
  if (!needPath(s, p, P_WRITE)) return;
  String dst = (parentOf(p) == "/" ? "" : parentOf(p)) + "/" + n;
  if (fsys->exists(dst)) { server.send(409, "text/plain", "Something with this name already exists"); return; }
  bool ok = fsys->rename(p, dst);
  server.send(ok ? 200 : 500, "text/plain", ok ? "Renamed to " + n : String("Rename failed"));
}

static void handleShow() {
  String p = server.arg("p");
  if (!needPath(argStore(), p, P_READ)) return;
  if (!hasScreen) { server.send(409, "text/plain", "This board has no screen: opening it here"); return; }
  uint32_t t0 = millis();
  String err = showFile(argStore(), p);
  Serial.printf("show %s -> %s (%lu ms)\n", p.c_str(), err.length() ? err.c_str() : "ok", millis() - t0);
  if (err == "NEEDS_PHONE") {
    goHome();   // the monitor shows what the phone is playing
    server.send(409, "text/plain", "The monitor can't decode MP4: opening it on the phone");
  }
  else if (mode == M_VIDEO) server.send(200, "text/plain", "Playing: " + baseName(curPath) + " (Home to stop)");
  else if (err.length()) server.send(200, "text/plain", "On screen: " + baseName(p) + " (" + err + ")");
  else server.send(200, "text/plain", "On screen: " + baseName(p) +
                   (mode == M_TEXT ? (textEof ? "" : " - use Page ▶ to continue") : ""));
}

static void handlePage() {
  if (!need(P_READ)) return;
  if (mode != M_TEXT) { server.send(200, "text/plain", "The screen is not showing a text"); return; }
  pageStep(server.arg("d").toInt() < 0 ? -1 : 1);
  server.send(200, "text/plain", baseName(curPath) + " - page " + String(curPage + 1) + (textEof ? " (last)" : ""));
}
// ---------- Process lifecycle ----------
// The internal memory is left to the user: older versions put a sample file
// there; it goes away if nobody changed it.
static void removeSampleFiles(fs::FS &fsys) {
  static const char SAMPLE[] = "Welcome to QuasiPC!\n\n"
          "This file lives in the internal memory. From the web page you can upload "
          "texts (.txt .md .csv .json ...) and JPEG or BMP images, and send them to "
          "this screen with the Monitor button.\n\n"
          "For a long text use Page > on the web page, or press the BOOT button "
          "on the board. Holding BOOT takes you back to the home screen.\n\n"
          "Accented letters work: caf\xC3\xA9, na\xC3\xAFve, \xC3\xA0 la carte.\n";
  for (const char *p : {"/welcome.txt", "/benvenuto.txt"}) {
    File f = fsys.open(p, "r");
    size_t n = f ? f.size() : 0;
    if (f) f.close();
    if (n && (n == strlen(SAMPLE) || !strcmp(p, "/benvenuto.txt"))) { fsys.remove(p); storeChanged(); }
  }
}

namespace autom {   // autom.h (Q Automate, included by os.h): what happens on the NAS side
  static void devStatus(const String &dev, const String &text, bool changed);
  static void devLog(const String &dev, const String &text);
  static void devFile(const String &dev, const String &name);
  static void devAnswer(const String &dev, uint8_t kind, const String &name, uint8_t res, const String &text, const String &rule);
  static void routes();
  static String takeLcd();
}
#include "nas_devices.h"   // other ESP32 boards that save their logs here

#include "feats.h"   // Gallery, Music, Share, Space, QuasiPets: off until the master turns them on
#include "share.h"   // the board (clipboard), links for guests with a QR, the Wi-Fi QR
#include "space.h"   // what fills the card: folders, biggest files, kinds, duplicates
#include "gallery.h" // photos and videos by month, thumbnails made by the phone, albums
#include "fwupdate.h" // Firmware Update: a new QuasiOS from the browser (master), through the loader
#include "rstat.h"   // Remote Stats: another device's CPU / RAM / GPU / disks on the screen
#include "market.h"  // BTC etc.: prices and candles from the internet, on the screen, alerts on Telegram
#include "weather.h" // Weather: the weather now and the next days, on the screen (Open-Meteo)
#include "traffic.h" // Traffic: how long a trip takes now, on the screen (TomTom), in the hours chosen
#include "todo_rem.h" // To Do: the items due, on the screen and on the phone's home
#include "notify.h"  // Notifications: of the phones, computers and boards, on the screen and on /notify
#include "music.h"   // songs, albums, artists, playlists, the player; the board's audio outputs (audio.h)
namespace qs { static void adminRoutes(); }   // proc_script.h: installing script apps
namespace pets { static void routes(); static void begin(); static void tick(); static void stop(); static bool lcdWanted(); static bool dinoWantsToRun(); }   // pets.h: QuasiPets live inside the NAS
namespace nas {

static void start() {
  if (intOk) removeSampleFiles(LittleFS);
  server.addHandler(new DavHandler());   // network drive on /dav/
  feat::routes();       // ahead of the apps: answers for those that are off
  server.on("/", [] { trackClient(); server.sendHeader("Cache-Control", "no-cache"); sendGz("text/html", INDEX_HTML_GZ, INDEX_HTML_GZ_LEN); });   // no-cache: after an update the phone gets the new page
  server.on("/api/list", handleList);
  server.on("/api/upload", HTTP_POST, handleUploadDone, handleUploadData);
  server.on("/dl", handleDownload);
  server.on("/raw", handleRaw);
  server.on("/api/del", HTTP_POST, handleDelete);
  server.on("/api/shred", HTTP_GET, [] { if (!need(P_READ)) return; server.sendHeader("Cache-Control", "no-store"); server.send(200, "application/json", shred::json()); });   // how far it is
  server.on("/api/mkdir", HTTP_POST, handleMkdir);
  server.on("/api/move", HTTP_POST, handleMove);
  server.on("/api/trash", HTTP_GET, handleTrash);
  server.on("/api/trash/restore", HTTP_POST, [] { handleTrashOp(0); });
  server.on("/api/trash/del", HTTP_POST, [] { handleTrashOp(1); });
  server.on("/api/trash/empty", HTTP_POST, [] { handleTrashOp(2); });
  server.on("/api/zip", handleZip);
  server.on("/api/edit", HTTP_POST, handleEdit);
  server.on("/api/rename", HTTP_POST, handleRename);
  server.on("/api/show", HTTP_POST, handleShow);
  server.on("/api/page", HTTP_POST, handlePage);
  server.on("/api/home", HTTP_POST, [] { if (!need(P_READ)) return; goHome(); server.send(200, "text/plain", "Home screen"); });
  server.on("/api/anim", HTTP_POST, [] {
    if (!need(P_READ)) return;
    if (!hasScreen) { server.send(409, "text/plain", "No screen"); return; }
    startAnim(constrain(server.arg("k").toInt(), 0, 2));
    server.send(200, "text/plain", "Animation on screen");
  });
  // intro logos: the built-in ones and those on the microSD (logo.h)
  server.on("/api/logos", HTTP_GET, [] {
    if (!need(P_READ)) return;
    static String names[40];
    int n = qlg::list(names, 40);
    String j = "{\"sd\":" + String(sdOk ? "true" : "false") + ",\"built\":[";
    for (int i = 0; i < NLOGOS; i++) j += String(i ? "," : "") + "\"" + LOGO_NAMES[i] + "\"";
    j += "],\"files\":[";
    for (int i = 0; i < n; i++) j += String(i ? "," : "") + "{\"n\":\"" + jsonEsc(names[i]) + "\"}";   // removing one: delete its file from the card
    server.send(200, "application/json", j + "]}");
  });
  server.on("/api/logos/play", HTTP_POST, [] {   // (the console's "logo <n>" does the same: playLogo)
    if (!need(P_READ)) return;
    if (!hasScreen) { server.send(409, "text/plain", "No screen"); return; }
    if (einkMode) {   // e-ink: the still version of that logo, kept (eink.h)
      static String names[40];
      int i = server.arg("i").toInt() - NLOGOS, n = qlg::list(names, 40);
      String nm = i >= 0 && i < n ? names[i] : String("");
      if (nm.endsWith(".qlg")) nm.remove(nm.length() - 4);
      eink::chooseLogo(nm);
      server.send(200, "text/plain", "Logo on the e-ink screen in a few seconds");
      return;
    }
    logoAsk = max(0, (int)server.arg("i").toInt());
    if (dashPage == 6) animEnd();
    startAnim(2);
    server.send(200, "text/plain", "Logo on screen");
  });
  // a .qlg file into /.sys/logos (master only); checked once it has arrived
  static File logoUp;
  static String logoErr, logoName;
  server.on("/api/logos/add", HTTP_POST, [] {
    if (!logoErr.length()) {
      File f = SD.open(String(qlg::DIR) + "/" + logoName, "r");
      char m[4] = {0};
      if (!f || f.read((uint8_t *)m, 4) != 4 || memcmp(m, "QLG1", 4)) logoErr = "not a QuasiOS logo file";
      if (f) f.close();
      if (logoErr.length()) SD.remove(String(qlg::DIR) + "/" + logoName);
    }
    if (logoErr.length()) server.send(logoErr.startsWith("no perm") ? 403 : 400, "text/plain", "Error: " + logoErr);
    else server.send(200, "text/plain", "Added: " + logoName);
  }, [] {
    HTTPUpload &up = server.upload();
    if (up.status == UPLOAD_FILE_START) {
      logoErr = "";
      logoName = baseName(up.filename);
      checkAuth();
      if (!isMasterReq()) { logoErr = "no permission: only the master adds logos"; return; }
      if (!sdOk) { logoErr = "no microSD"; return; }
      if (!qlg::isQlg(logoName) || logoName.length() > 40 || logoName.indexOf("..") >= 0) { logoErr = "choose .qlg files"; return; }
      SD.mkdir("/.sys");
      SD.mkdir(qlg::DIR);
      logoUp = SD.open(String(qlg::DIR) + "/" + logoName, "w");
      if (!logoUp) logoErr = "can't write on the microSD";
    } else if (up.status == UPLOAD_FILE_WRITE) {
      if (logoUp && logoUp.write(up.buf, up.currentSize) != up.currentSize) { logoErr = "microSD full?"; logoUp.close(); }
    } else if (up.status == UPLOAD_FILE_END || up.status == UPLOAD_FILE_ABORTED) {
      if (logoUp) logoUp.close();
      if (up.status == UPLOAD_FILE_ABORTED && !logoErr.length()) logoErr = "upload interrupted";
    }
  });
  server.on("/api/phone", HTTP_POST, [] {
    if (!need(P_READ)) return;
    if (server.hasArg("off")) { phoneV.name = ""; server.send(200, "text/plain", ""); return; }
    bool fresh = !phoneActive() || phoneV.name != server.arg("n");
    phoneV.name = server.arg("n");
    phoneV.kind = server.arg("k");
    phoneV.t = server.arg("t").toFloat();
    phoneV.d = server.arg("d").toFloat();
    phoneV.playing = server.arg("pl") == "1";
    phoneV.seenAt = millis();
    if (fresh && hasScreen) setScreen(true);            // the phone plays something: show it
    if (phoneV.playing) screenKeep();                  // and keep the screen on while it plays
    if (fresh && mode == M_HOME) setDashPage(5, true);   // jump straight to the "cast" page
    server.send(200, "text/plain", phoneV.kind == "audio" ? mus::takeCmd() : String(""));   // the BOOT button, for the Music page
  });
  server.on("/api/me", HTTP_GET, [] {
    checkAuth();
    trackClient();
    String j = "{\"u\":\"" + jsonEsc(authAcc ? authAcc->name : String("")) + "\",\"logged\":" + (authAcc ? "true" : "false") +
               ",\"admin\":" + (isMasterReq() ? "true" : "false") + ",\"base\":" + String(baseLevel()) +
               ",\"master\":" + (hasMaster() ? "true" : "false") + ",\"guest\":" + String(guest.perm) +
               ",\"defap\":" + (apPass == AP_DEFAULT_PASS ? "true" : "false") + ",\"mode\":" + String(netMode) +
               ",\"state\":" + String((int)netState) + ",\"why\":\"" + staWhy() + "\"" + ",\"ap\":\"" + jsonEsc(apSsid) + "\",\"apip\":\"" +
               WiFi.softAPIP().toString() + "\",\"host\":\"" + hostName + "\",\"sta\":\"" + jsonEsc(staSsid) +
               "\",\"staok\":" + (WiFi.isConnected() ? "true" : "false") + ",\"staip\":\"" + WiFi.localIP().toString() +
               "\",\"rssi\":" + String(WiFi.isConnected() ? WiFi.RSSI() : 0) + ",\"sd\":" + (sdOk ? "true" : "false") + ",\"sdname\":\"" + jsonEsc(sdName) +
               "\",\"lcd\":" + (hasScreen ? "true" : "false") + ",\"scr\":" + String(screenPref) + "}";
    server.send(200, "application/json", j);
  });
  // ---- per-folder permissions
  server.on("/api/acl", HTTP_GET, [] {
    if (!need(P_ADMIN)) return;
    int s = argStore();
    String p = server.arg("p");
    if (p == "") p = "/";
    auto entry = [&](Account &a) {
      int r = -1;
      if (p == "/") r = a.perm;
      else for (auto &x : a.rules) if (x.s == s && x.path == p) r = x.v;
      return "{\"u\":\"" + jsonEsc(a.name) + "\",\"r\":" + String(r) + ",\"e\":" + String(permOf(&a, s, p)) + "}";
    };
    String j = "[" + entry(guest);
    for (auto &a : accounts) if (a.perm != P_ADMIN) j += "," + entry(a);
    server.send(200, "application/json", j + "]");
  });
  server.on("/api/acl", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    int s = argStore(), v = server.arg("v").toInt();
    String p = server.arg("p");
    if (p == "") p = "/";
    Account *a = findAccount(server.arg("u"));
    if (!a || a->perm == P_ADMIN || !safePath(p) || v > 2) { server.send(400, "text/plain", "Invalid request"); return; }
    if (p == "/") {
      if (v >= 0) a->perm = v;
    } else {
      for (size_t i = 0; i < a->rules.size(); i++)
        if (a->rules[i].s == s && a->rules[i].path == p) { a->rules.erase(a->rules.begin() + i); break; }
      if (v >= 0) a->rules.push_back({(uint8_t)s, p, (uint8_t)v});
    }
    saveAccounts();
    server.send(200, "text/plain", "Permissions updated");
  });
  devs::routes();
  pets::routes();       // QuasiPets: /pets and /api/pets/*
  shr::routes();        // Share: /share, /api/clip/*, /api/share/*, the guests' /S/<link>
  spc::routes();        // Space: /space, /api/space/*
  gal::routes();        // Gallery: /gallery, /api/gal/*
  fwu::routes();        // Firmware Update: /update, /api/fw/*
  mus::routes();        // Music: /music, /api/mus/* (and the board's audio outputs)
  rst::routes();        // Remote Stats: /rstat, /api/rstat/*
  mkt::routes();        // BTC etc.: /btc, /api/btc/*
  wth::routes();         // Weather: /weather, /api/wx/*
  tdr::routes();         // To Do reminders: /api/todo
  trf::routes();         // Traffic: /traffic, /api/trf/*
  ntf::routes();         // Notifications: /notify, /api/ntf/*, /n/<key>
  autom::routes();      // Q Automate: /auto, /api/auto/*
  if (feat::on(feat::PETS)) pets::begin();
  clientsRoute();       // Settings > Clients
  osSettingsRoutes();   // the NAS page is also the board's settings page
  qs::adminRoutes();    // installing / removing script apps (master)
  goHome();
}

// BOOT button: short press = next text page (or home), long press = home.
// While the phone plays music from the Music page: short = pause / play, long = next song.
static void button(BtnEvent e) {
  if (phoneActive() && phoneV.kind == "audio" && mode == M_HOME) { mus::push(e == BTN_SHORT ? "toggle" : "next"); return; }
  if (e == BTN_SHORT) (mode == M_TEXT) ? pageStep(1) : goHome();
  else goHome();
}

static void yieldScreen() {   // the kernel draws the LCD test pattern
  stopVideo();
  if (animCv) { animEnd(); dashPage = 0; }
  mode = M_INFO;
  curPath = "";
}

// Q Automate's "notify": the message on the screen for 15 s, while the NAS shows its own pages.
static uint32_t autoNoteUntil = 0;
static void autoNoteTick() {
  if (autoNoteUntil && mode == M_INFO && (int32_t)(millis() - autoNoteUntil) > 0) { autoNoteUntil = 0; goHome(); }
  if (autoNoteUntil && mode != M_INFO) autoNoteUntil = 0;
  String m = autom::takeLcd();
  if (!m.length() || !hasScreen || (mode != M_HOME && mode != M_INFO) || streamingNow()) return;
  stopVideo();
  if (animCv) { animEnd(); dashPage = 0; }
  mode = M_INFO;
  curPath = "";
  setScreen(true);
  showMessage("Q AUTOMATE", lcdStr(m));
  autoNoteUntil = millis() + 15000;
}

// Notifications (notify.h): the card on the screen for some seconds, while the NAS shows its own
// pages (not over a video or someone streaming); a new one replaces it.
static uint32_t ntfUntil = 0;
static void ntfTick() {
  if (ntfUntil && mode == M_INFO && (int32_t)(millis() - ntfUntil) > 0) { ntfUntil = 0; goHome(); }
  if (ntfUntil && mode != M_INFO) ntfUntil = 0;
  const ntf::Note *n = ntf::takePop();
  if (!n || !hasScreen || (mode != M_HOME && mode != M_INFO) || streamingNow() || autoNoteUntil) return;
  stopVideo();
  if (animCv) { animEnd(); dashPage = 0; }
  mode = M_INFO;
  curPath = "";
  setScreen(true);
  ntf::draw(*n);
  ntfUntil = millis() + ntf::popMs();
}

static void tick() {
  SYS_TIME("pets", pets::tick());
  SYS_TIME("share", shr::tick());
  SYS_TIME("shred", shred::tick());        // the files to shred, a piece at a time (also what a power cut left)
  SYS_TIME("space", spc::tick());          // the walk of Space, a little at a time
  SYS_TIME("gallery", gal::tick());          // the walk of Gallery, the same way
  fwu::tick();          // restarts into the loader once "Install" was answered
  SYS_TIME("music", mus::tick());          // the walk of Music; the board's audio output, fed by the phone
  SYS_TIME("btc", mkt::tick());          // BTC etc.: one call to the internet at a time, the alerts
  SYS_TIME("todo", tdr::tick());              // To Do reminders: the lists read again every 5 minutes
  SYS_TIME("weather", wth::tick());           // Weather: a call every 15-60 minutes (its turn at netgate.h)
  SYS_TIME("traffic", trf::tick());           // Traffic: in its hours, a route every 5-15 minutes (its turn at netgate.h)
  SYS_TIME("auto", autoNoteTick());       // a notification of Q Automate on the screen
  SYS_TIME("notify", ntfTick());            // a notification of a phone, computer, board (Notifications)
  if (mode != M_HOME && animCv) { animEnd(); dashPage = 0; }   // left home during an animation
  if (wifiEvt) {                                    // a device joined / left
    wifiEvt = 0;
    if (hasScreen && mode == M_HOME && screenOn && !anyFixed()) setDashPage(0, true);
  }
  // the animations (logos, cat, dino) every ~28 s of pages, the same with few pages (hotspot) or many (home
  // Wi-Fi: clock, date, BTC etc.); after one the round goes on from the page that was next
  static const uint32_t ANIM_GAP = 28000;
  static uint32_t pagesSince = 0;
  static uint8_t nextAnim = 0, afterAnim = 0;
  if (!hasScreen) {
    // headless: nothing to draw
  } else if (mode == M_HOME && screenOn && anyFixed()) {
    // "always": BTC etc. (one symbol every 5 s), Weather, Traffic (one route every 5 s): only them on
    // the screen, one after the other
    static const uint8_t FX[] = {10, 11, 12};
    int at = dashPage - 10;
    auto after = [](int from) { for (int s = 1; s <= 3; s++) { int p = FX[(from + s) % 3]; if (fixedPage(p)) return p; } return 10; };
    if (at < 0 || at > 2 || !fixedPage(dashPage)) { if (dashPage == 6) animEnd(); enterPage(after(at >= 0 && at <= 2 ? at : 2)); }
    else if (millis() - dashSwitchAt >= 5000u) {
      bool alone = after(at) == dashPage;
      if (dashPage == 10 && (alone ? mkt::nextWrap() : mkt::next())) setDashPage(10, true);        // the next symbol
      else if (dashPage == 11 && (alone ? wth::nextWrap() : wth::next())) setDashPage(11, true);   // the next day
      else if (dashPage == 12 && (alone ? trf::nextWrap() : trf::next())) setDashPage(12, true);   // the next route
      else if (!alone) enterPage(after(at));                                                     // the next app
      else dashSwitchAt = millis();
    } else if (millis() - dashRefreshAt >= 250) { dashRefreshAt = millis(); drawDash(false); }
  } else if (mode == M_HOME && screenOn && dashPage == 6) {
    if (animKind == 3 && pets::dinoWantsToRun()) startAnim(1);   // the dinosaur pet plays its game by itself
    else if (streamingNow() || !animStep()) {                    // over (or someone is streaming: save CPU)
      if (pets::lcdWanted() && !streamingNow()) startAnim(3);   // back to the pet
      else {
        int p = dashPageAvailable(afterAnim) ? afterAnim : 0;
        enterPage(p);
        afterAnim = 0;
        pagesSince = millis();
      }
    }
  } else if (mode == M_HOME && screenOn) {
    if (pets::lcdWanted() && !streamingNow() && (dashPage != 0 || millis() - dashSwitchAt >= 7000)) {
      startAnim(3);   // a pet on the screen instead of the CPU / RAM / storage pages (the network page stays 7 s after a device joins)
    } else if (dashPage == 9 && millis() - dashSwitchAt >= 3500u && rst::active() && rst::next()) {   // the device's next figure
      setDashPage(9, true);
      dashRefreshAt = millis();
    } else if (dashPage == 10 && millis() - dashSwitchAt >= 4000u && mkt::pageOn() && mkt::next()) {   // the next symbol
      setDashPage(10, true);
      dashRefreshAt = millis();
    } else if (dashPage == 11 && millis() - dashSwitchAt >= 5000u && wth::pageOn() && wth::next()) {   // the next day
      setDashPage(11, true);
      dashRefreshAt = millis();
    } else if (dashPage == 13 && millis() - dashSwitchAt >= 5000u && tdr::pageOn() && tdr::next()) {   // the next reminder
      setDashPage(13, true);
      dashRefreshAt = millis();
    } else if (dashPage == 12 && millis() - dashSwitchAt >= 5000u && trf::pageOn() && trf::next()) {   // the next route
      setDashPage(12, true);
      dashRefreshAt = millis();
    } else if (millis() - dashSwitchAt >= (dashPage == 5 ? 7000u : dashPage == 10 ? 4000u : dashPage >= 11 ? 5000u : 3500u)) {   // next page (BTC etc.: after its last symbol, 4 s each; the weather, a route 5 s)
      int at = 0, i;
      while (at < DASH_N - 1 && DASH_ORDER[at] != dashPage) at++;
      i = at;
      do i = (i + 1) % DASH_N; while (!dashPageAvailable(DASH_ORDER[i]));
      int p = DASH_ORDER[i];
      if (!pagesSince) pagesSince = millis();
      if (millis() - pagesSince >= ANIM_GAP && !streamingNow()) {   // time for an animation
        if (dashPage == 6) animEnd();
        afterAnim = p;
        static const uint8_t ORDER[4] = {2, 0, 2, 1};   // the QuasiOS logos every other time, then cat or dino
        startAnim(ORDER[nextAnim]);
        nextAnim = (nextAnim + 1) % 4;
      } else {
        enterPage(p);
      }
      dashRefreshAt = millis();
    } else if (millis() - dashRefreshAt >= 250) {   // repaint only what changed
      dashRefreshAt = millis();
      if (!dashPageAvailable(dashPage)) setDashPage(0, true);
      else drawDash(false);
    }
  }
  if (mode == M_VIDEO) screenKeep();   // a video on the screen keeps it on
  if (mode == M_VIDEO && (int32_t)(millis() - vidNextAt) >= 0) {
    vidNextAt += 1000 / VID_FPS;
    if ((int32_t)(millis() - vidNextAt) > 500) vidNextAt = millis();   // too far behind: resync
    if (!videoFrame()) goHome();
  }
}

static void stop() {
  shred::stop();
  pets::stop();
  mkt::stop();              // BTC etc. pauses while another app has the board
  wth::stop();               // Weather too
  tdr::stop();               // the To Do reminders
  trf::stop();               // and Traffic
  aud::stop();              // the board's audio output (its memory, its pins)
  stopVideo();
  if (animCv) animEnd();
  jpegFree();
  devs::pinOnLcd = false;   // pairing is a NAS page thing: it closes with the NAS
  devs::closePin();         // (the boards' API and ESP-NOW stay on: os.h, osServices)
  mode = M_HOME;
}

// Console "logo <n>": plays intro number n now (0-4 built in, then the card's .qlg in name order).
static void playLogo(int i) {
  if (!hasScreen) { con->println("logo: no screen"); return; }
  logoAsk = max(0, i);
  if (dashPage == 6) animEnd();
  startAnim(2);
}

}  // namespace nas
