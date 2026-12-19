// "QuasiOS" logo animations: five intros drawn on the board's screen.
// The logo designs are (c) 2026 Zapirio, all rights reserved: NOT under the Apache License
// (free for personal and non-commercial use; commercial use needs a license, TRADEMARKS.md).
//   0 HYPERSPACE   stars stretch into a jump, white flash, chrome letters, a shine sweeps across
//   1 TIME TRAVEL  the letters shoot in from the left leaving two trails of fire
//   2 METEOR       a meteor crosses the sky, impact, a scan line reveals the letters
//   3 HELLFIRE     heavy rusty-metal letters slam down, the screen shakes, flames rise
//                  behind them (in the spirit of 90s shooters; own letters and drawing)
//   4 STENCIL      street art: a spray can stencils the letters on a brick wall, the
//                  paint drips, a red tag signs it
// logoFrame() draws the whole frame for time t (ms) from scratch: it keeps no
// state, so it works on any canvas. Shown at power-on (os.h, with a temporary
// frame buffer) and now and then among the NAS idle pages (anims.h).
// Included by main.cpp after app_common.h.
#pragma once

static const uint32_t LOGO_MS = 4600;
static const int NLOGOS = 5;

// The letters: 5x7 cells, own design (the font is the drawing style: shear, gradient, depth).
static const char *const LOGO_GLYPHS[5][7] = {
  {" ### ", "#   #", "#   #", "#   #", "# # #", "#  # ", " ## #"},   // Q
  {"#   #", "#   #", "#   #", "#   #", "#   #", "#   #", " ####"},   // U
  {" ####", "#   #", "#   #", "#####", "#   #", "#   #", "#   #"},   // A
  {" ####", "#    ", "#    ", " ### ", "    #", "    #", "#### "},   // S
  {"#####", "  #  ", "  #  ", "  #  ", "  #  ", "  #  ", "#####"},   // I
};
// gradient top to bottom (7 rows) + the colour of the 3D depth
static const uint32_t LOGO_PAL[3][8] = {
  {0x2050C0, 0x4C8CF0, 0xA8DCFF, 0xFFFFFF, 0x5A3C8C, 0x9A70D0, 0xE0CCFF, 0x14104A},   // 80s chrome
  {0xFFF6A8, 0xFFD400, 0xFFAA00, 0xFF7A00, 0xFF4800, 0xE01E00, 0xA00000, 0x3C0800},   // fire
  {0xE8FFFF, 0xB4ECFF, 0x86CCF4, 0x5CA4DA, 0x3E7CBC, 0x2A5C9C, 0x1E4074, 0x081830},   // ice / silver-blue
};

static uint32_t lgHash(uint32_t x) { x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; x ^= x >> 16; return x; }
// p 0..256, rounded to 9 steps: the 8-bit frame buffer has a 256-colour palette
// for the whole animation, so the number of different shades must stay small.
static uint32_t lgMix(uint32_t a, uint32_t b, int p) {
  p = constrain((p + 16) & ~31, 0, 256);
  int r = (((a >> 16) & 255) * (256 - p) + ((b >> 16) & 255) * p) >> 8;
  int g = (((a >> 8) & 255) * (256 - p) + ((b >> 8) & 255) * p) >> 8;
  int bl = ((a & 255) * (256 - p) + (b & 255) * p) >> 8;
  return (r << 16) | (g << 8) | bl;
}

struct LogoGeo { int cw, ch, gap, shear, x0, y0, w; };
static LogoGeo logoGeo(int W_, int H_) {
  LogoGeo L;
  L.cw = max(2, W_ / 40);                  // 160 px -> 4
  L.ch = max(3, (H_ * 6) / 80);            // 80 px -> 6
  L.gap = L.cw + 1;
  L.shear = max(1, L.cw / 2);              // italic: each row shifted right
  L.w = 5 * 5 * L.cw + 4 * L.gap + 6 * L.shear;
  L.x0 = (W_ - L.w) / 2;
  L.y0 = max(2, (H_ - 7 * L.ch) / 2 - H_ / 10);
  return L;
}

// The word "QUASI". dx = horizontal offset, reveal = only cells left of this x,
// shine = x of a light band sweeping across (-1000 = none).
static void logoWord(Arduino_GFX *g, const LogoGeo &L, int style, int dx, int reveal, int shine) {
  const uint32_t *pal = LOGO_PAL[style];
  for (int pass = 0; pass < 2; pass++) {             // 0 = depth (behind), 1 = face
    int off = pass ? 0 : max(1, L.cw / 2);
    for (int i = 0; i < 5; i++)
      for (int r = 0; r < 7; r++)
        for (int c = 0; c < 5; c++) {
          if (LOGO_GLYPHS[i][r][c] != '#') continue;
          int x = L.x0 + dx + i * (5 * L.cw + L.gap) + c * L.cw + (6 - r) * L.shear + off, y = L.y0 + r * L.ch + off;
          if (x > reveal || x + L.cw < 0 || x >= g->width()) continue;
          uint32_t col = pass ? pal[r] : pal[7];
          if (pass && shine > -1000) {
            int d = abs(x - (shine - r * L.shear * 2));
            if (d < 3 * L.cw) col = lgMix(col, 0xFFFFFF, 256 - d * 256 / (3 * L.cw));
          }
          g->fillRect(x, y, L.cw, L.ch, lcdRGB(col));
        }
  }
}

// "O S" under the word, between two lines: the operating system's badge.
static void logoTag(Arduino_GFX *g, const LogoGeo &L, uint32_t col, int chars) {
  int W_ = g->width(), s = L.cw >= 4 ? 2 : 1, y = L.y0 + 7 * L.ch + L.ch + 2;
  const char *t = "O S";
  int tw = 3 * 6 * s, x = (W_ - tw) / 2;
  if (chars <= 0) return;
  uint16_t c = lcdRGB(col);
  g->setTextSize(s);
  g->setTextColor(c);
  for (int i = 0; i < 3 && i < chars; i++) { g->setCursor(x + i * 6 * s, y); g->print(t[i]); }
  int ly = y + 4 * s, len = min(chars * 12, x - 6);
  g->drawFastHLine(x - 6 - len, ly, len, c);         // speed lines on both sides
  g->drawFastHLine(x + tw + 4, ly, len, c);
  g->drawFastHLine(x - 6 - len / 2, ly + 2, len / 2, c);
  g->drawFastHLine(x + tw + 4, ly + 2, len / 2, c);
}

// Upright block letters (no shear), for the HELLFIRE and STENCIL intros.
static bool logoCell(int i, int r, int c) { return i >= 0 && i < 5 && r >= 0 && r < 7 && c >= 0 && c < 5 && LOGO_GLYPHS[i][r][c] == '#'; }
static int logoCellX(const LogoGeo &L, int i, int c) { return (L.x0 + 3 * L.shear) + i * (5 * L.cw + L.gap) + c * L.cw; }

// HELLFIRE: rusty metal with bevelled edges and a black outline.
static void hellWord(Arduino_GFX *g, const LogoGeo &L, int dy, int glow) {
  static const uint32_t METAL[7] = {0xFFE08A, 0xF0B040, 0xD88A2A, 0xB8601C, 0x984414, 0x78300E, 0x581E08};
  for (int pass = 0; pass < 2; pass++)                // 0 = black outline, 1 = metal
    for (int i = 0; i < 5; i++)
      for (int r = 0; r < 7; r++)
        for (int c = 0; c < 5; c++) {
          if (!logoCell(i, r, c)) continue;
          int x = logoCellX(L, i, c), y = L.y0 + dy + r * L.ch;
          if (pass == 0) { g->fillRect(x - 1, y - 1, L.cw + 2, L.ch + 2, RGB565_BLACK); continue; }
          uint32_t col = glow ? lgMix(METAL[r], 0xFF3000, glow) : METAL[r];
          g->fillRect(x, y, L.cw, L.ch, lcdRGB(col));
          if (!logoCell(i, r - 1, c)) g->drawFastHLine(x, y, L.cw, lcdRGB(0xFFF4C8));                   // bevel: light on top
          if (!logoCell(i, r, c - 1)) g->drawFastVLine(x, y, L.ch, lcdRGB(lgMix(METAL[r], 0xFFFFFF, 96)));
          if (!logoCell(i, r + 1, c)) g->drawFastHLine(x, y + L.ch - 1, L.cw, lcdRGB(0x2A0A02));        // dark underneath
          if (!logoCell(i, r, c + 1)) g->drawFastVLine(x + L.cw - 1, y, L.ch, lcdRGB(0x3A1004));
          if (lgHash(i * 97 + r * 13 + c) % 5 == 0) g->drawPixel(x + 1, y + L.ch / 2, lcdRGB(0x401406));     // rivets / dents
        }
}
// Flames from the bottom edge: no state, every column's height is noise of (x, t).
static void hellFire(Arduino_GFX *g, uint32_t t, int strength) {
  int W_ = g->width(), H_ = g->height();
  for (int x = 0; x < W_; x += 2) {
    float n = sinf(x * 0.21f + t * 0.011f) + sinf(x * 0.057f - t * 0.007f) * 0.8f + sinf(x * 0.5f + t * 0.023f) * 0.4f;
    int h = (int)((n + 2.2f) * strength * H_ / 2600) + (int)(lgHash(x * 31 + t / 60) % 4);
    for (int y = 0; y < h; y += 2) {
      int p = y * 256 / max(1, h);                    // 0 bottom .. 256 tip
      uint32_t col = p < 96 ? lgMix(0xFFF0A0, 0xFFB000, p * 256 / 96) : p < 190 ? lgMix(0xFFB000, 0xE03000, (p - 96) * 256 / 94) : lgMix(0xE03000, 0x400000, (p - 190) * 256 / 66);
      g->fillRect(x, H_ - 1 - y - 1, 2, 2, lcdRGB(col));
    }
  }
}

// STENCIL: a brick wall, sprayed letters with overspray and drips.
static void brickWall(Arduino_GFX *g) {
  int W_ = g->width(), H_ = g->height(), bh = max(5, H_ / 13), bw = bh * 5 / 2;
  g->fillScreen(lcdRGB(0x8C877E));                     // mortar (a wall painted light grey)
  for (int row = 0, y = 0; y < H_; row++, y += bh) {
    int off = row % 2 ? bw / 2 : 0;
    for (int x = -off; x < W_; x += bw) {
      uint32_t h = lgHash(row * 131 + (x + off) / bw * 17 + 3);
      static const uint32_t BRICK_RGB[3] = {0xC4BFB4, 0xB8B3A8, 0xCECAC0};
      g->fillRect(x + 1, y + 1, bw - 1, bh - 1, lcdRGB(BRICK_RGB[h % 3]));
    }
  }
}
static void stencilWord(Arduino_GFX *g, const LogoGeo &L, int reveal, uint32_t t, int dripT) {
  uint16_t ink = lcdRGB(0x101010), mist = lcdRGB(0x5A5650);
  for (int i = 0; i < 5; i++)
    for (int r = 0; r < 7; r++)
      for (int c = 0; c < 5; c++) {
        if (!logoCell(i, r, c)) continue;
        int x = logoCellX(L, i, c), y = L.y0 + r * L.ch;
        if (x > reveal) continue;
        // stencil bridges: the middle row of upright strokes is left unpainted
        bool bridge = r == 3 && (c == 0 || c == 4) && logoCell(i, 2, c) && logoCell(i, 4, c);
        if (bridge) { g->fillRect(x, y + L.ch / 2 - 1, L.cw, 1, ink); continue; }
        g->fillRect(x, y, L.cw, L.ch, ink);
        for (int k = 0; k < 2; k++) {                  // overspray around the edges
          uint32_t h = lgHash(i * 1009 + r * 71 + c * 13 + k * 5);
          g->drawPixel(x - 1 + h % (L.cw + 2), y - 1 + (h >> 8) % (L.ch + 2), mist);
        }
        // drips: from the bottom of some strokes, growing with time
        if (dripT > 0 && !logoCell(i, r + 1, c) && lgHash(i * 7 + c * 3 + r) % 3 == 0) {
          int len = min((int)(lgHash(i + c * 11 + r * 5) % (3 * L.ch)) + L.ch / 2, dripT / 40);
          int dx = x + (int)(lgHash(i * 3 + c) % max(1, L.cw - 1));
          g->drawFastVLine(dx, y + L.ch, len, ink);
          g->fillRect(dx, y + L.ch + len - 1, 2, 2, ink); // the drop at the end
        }
      }
  (void)t;
}
// The spray cloud where the can is, and a red tag at the end.
static void sprayCloud(Arduino_GFX *g, const LogoGeo &L, int x, uint32_t t) {
  for (int k = 0; k < 18; k++) {
    uint32_t h = lgHash(k * 37 + t / 30);
    int dx = (int)(h % 13) - 6, dy = (int)((h >> 8) % (7 * L.ch + 10)) - 5;
    g->drawPixel(x + dx, L.y0 + dy, lcdRGB(k % 3 ? 0x3A3634 : 0x6A6660));
  }
}
// "OS" big and bold (2 or 3 times the font), with a dark outline so it reads on the light wall.
static void redTag(Arduino_GFX *g, const LogoGeo &L, int chars) {
  int W_ = g->width(), H_ = g->height(), s = L.cw >= 6 ? 3 : 2, tw = 2 * 6 * s + s;
  int y = min(L.y0 + 7 * L.ch + 2, H_ - 8 * s - 2), x = W_ - tw - 4;
  uint16_t red = lcdRGB(0xFF1E1E), dark = lcdRGB(0x200404);
  g->setTextSize(s);
  const char *t = "OS";
  for (int i = 0; i < 2 && i < chars; i++) {
    int cx = x + i * (6 * s + s);
    g->setTextColor(dark);                             // outline
    for (int k = 0; k < 8; k++) { static const int8_t D[8][2] = {{-1,0},{2,0},{0,-1},{0,1},{-1,-1},{2,1},{-1,1},{2,-1}}; g->setCursor(cx + D[k][0], y + D[k][1]); g->print(t[i]); }
    g->setTextColor(red);                              // bold: twice, 1 px apart
    g->setCursor(cx, y); g->print(t[i]);
    g->setCursor(cx + 1, y); g->print(t[i]);
  }
  if (chars >= 2) {                                    // a sprayed underline with a drip
    int uy = min(y + 8 * s, H_ - 2);
    g->drawLine(x - 3, uy + 1, x + tw + 2, uy, red);
    g->drawLine(x - 3, uy, x + tw + 2, uy - 1, red);
    g->drawFastVLine(x + 3 * s, uy + 1, max(1, min(3 * s, H_ - uy - 1)), red);
  }
}

static void logoFrame(Arduino_GFX *g, uint32_t t, int style) {
  int W_ = g->width(), H_ = g->height(), cx = W_ / 2, cy = H_ / 2;
  LogoGeo L = logoGeo(W_, H_);
  g->fillScreen(RGB565_BLACK);
  int tagAt = 2300;
  if (style == 0) {                                   // ---------- HYPERSPACE
    const int N = 44;
    float R = sqrtf(cx * cx + cy * cy) + 4;
    if (t < 1500) {
      float speed = 0.02f + t * t * 0.00000022f;      // accelerates
      float travel = t * 0.03f + t * t * t * 0.0000000075f * 10;
      for (int i = 0; i < N; i++) {
        uint32_t h = lgHash(i * 977 + 13);
        float a = (h % 6283) / 1000.0f, d0 = (h >> 13) % 100 / 100.0f * R;
        float r = fmodf(d0 + travel * (0.6f + (h >> 7) % 50 / 100.0f), R);
        float len = min(R, 1.5f + speed * r * 9);
        int x1 = cx + cosf(a) * r, y1 = cy + sinf(a) * r * 0.6f, x2 = cx + cosf(a) * (r + len), y2 = cy + sinf(a) * (r + len) * 0.6f;
        int b = min(255, 90 + (int)(r * 255 / R));
        g->drawLine(x1, y1, x2, y2, lcdRGB(lgMix(0x3060FF, 0xFFFFFF, b)));
      }
    } else if (t < 1750) {                            // flash, fading
      int p = (t - 1500) * 256 / 250;
      g->fillScreen(lcdRGB(lgMix(0xFFFFFF, 0x000000, p)));
      if (t > 1600) logoWord(g, L, 0, 0, 9999, -1000);
    } else {
      for (int i = 0; i < 24; i++) {                  // still stars, slowly twinkling
        uint32_t h = lgHash(i * 31 + 7);
        if (((t / 200) + i) % 7 == 0) continue;
        g->drawPixel(h % W_, (h >> 10) % H_, lcdRGB(i % 3 ? 0x5060A0 : 0xC0D0FF));
      }
      int shine = t < 3400 ? -40 + (int)(t - 1750) * (W_ + 120) / 1650 : -1000;
      logoWord(g, L, 0, 0, 9999, shine);
      logoTag(g, L, 0xA8DCFF, (t - tagAt) / 90);
    }
  } else if (style == 1) {                            // ---------- TIME TRAVEL
    int land = 900, dx = t < (uint32_t)land ? -(int)((L.x0 + L.w) * (1.0f - t / (float)land) * (1.0f - t / (float)land)) : 0;
    if (t > (uint32_t)land && t < (uint32_t)land + 160) dx = ((t / 20) % 2 ? 2 : -2);   // shake on arrival
    // two trails of fire from the left edge to under the letters
    int fade = t < 1400 ? 256 : max(0, 256 - (int)(t - 1400) * 256 / 1800);
    if (fade > 0) {
      int end = L.x0 + dx + L.w / 3;
      for (int line = 0; line < 2; line++) {
        int y = L.y0 + 7 * L.ch + 3 + line * (L.ch + 1);
        for (int x = 0; x < end; x += 2) {
          uint32_t h = lgHash(x * 7 + line * 101 + t / 45);
          int fh = (1 + h % 5) * fade / 256 * (x + 40) / (end + 40) + 1;
          uint32_t col = lgMix(0xFFE060, 0xFF3000, (h >> 8) & 255);
          g->drawFastVLine(x, y - fh, fh, lcdRGB(lgMix(0x000000, col, fade)));
        }
      }
    }
    logoWord(g, L, 1, dx, 9999, t > 1700 && t < 3200 ? -40 + (int)(t - 1700) * (W_ + 120) / 1500 : -1000);
    tagAt = 1900;
    if (t > (uint32_t)tagAt) logoTag(g, L, 0xFFD400, (t - tagAt) / 90);
  } else if (style == 3) {                            // ---------- HELLFIRE
    int land = 650;
    int dy = t < (uint32_t)land ? -(int)((L.y0 + 7 * L.ch + 4) * (1.0f - t / (float)land) * (1.0f - t / (float)land) * 1.3f) : 0;
    bool shaking = t >= (uint32_t)land && t < (uint32_t)land + 420;
    int shx = shaking ? ((t / 25) % 2 ? 3 : -3) * (int)(land + 420 - t) / 420 : 0;
    if (t >= (uint32_t)land && t < (uint32_t)land + 120) g->fillScreen(lcdRGB(0x600000));   // the slam: a red flash
    if (t > (uint32_t)land) hellFire(g, t, min(256, (int)(t - land) * 256 / 1200));
    LogoGeo S = L;
    S.x0 += shx;
    int glow = t > 2600 && t < 3600 ? 128 - abs((int)(t - 3100)) * 128 / 500 : 0;   // the letters glow hot once
    hellWord(g, S, dy, glow);
    tagAt = 1700;
    if (t > (uint32_t)tagAt) logoTag(g, L, 0xFF3010, (t - tagAt) / 90);
  } else if (style == 4) {                            // ---------- STENCIL
    brickWall(g);
    int start = 300, spray = 1700;                    // the can moves left to right
    int reveal = t < (uint32_t)start ? -1 : (int)(t - start) * (W_ + 20) / spray - 10;
    stencilWord(g, L, reveal, t, (int)t - start - spray / 2);
    if (t >= (uint32_t)start && reveal < W_) sprayCloud(g, L, reveal, t);
    tagAt = 2500;
    if (t > (uint32_t)tagAt) redTag(g, L, (t - tagAt) / 300);
  } else {                                            // ---------- METEOR
    for (int i = 0; i < 26; i++) {
      uint32_t h = lgHash(i * 131 + 5);
      g->drawPixel(h % W_, (h >> 9) % H_, lcdRGB(i % 4 ? 0x304060 : 0x90A0C0));
    }
    if (t < 900) {                                    // the meteor: head + tail, top right -> centre
      float p = t / 900.0f;
      int hx = W_ + 10 - (int)((W_ * 0.65f) * p), hy = -10 + (int)((cy + 10) * p);
      for (int k = 14; k >= 0; k--) {
        int tx = hx + k * 3, ty = hy - k * 2;
        g->fillCircle(tx, ty, max(1, 4 - k / 4), lcdRGB(lgMix(0xFFFFFF, 0xFF5000, k * 256 / 15)));
      }
    } else if (t < 1300) {                            // impact: a ring opening up
      int p = t - 900, r = p * W_ / 400;
      g->drawCircle(W_ * 35 / 100, cy, r, lcdRGB(lgMix(0xFFFFFF, 0x2050FF, p * 256 / 400)));
      g->drawCircle(W_ * 35 / 100, cy, r / 2, lcdRGB(0xFFC060));
    }
    if (t >= 1100) {
      int scan = (int)(t - 1100) * (W_ + 40) / 900;   // the scan line reveals the word
      logoWord(g, L, 2, 0, scan, t > 2300 && t < 3700 ? -40 + (int)(t - 2300) * (W_ + 120) / 1400 : -1000);
      if (scan < W_) g->drawFastVLine(scan, L.y0 - 3, 7 * L.ch + 6, lcdRGB(0xE8FFFF));
    }
    tagAt = 2200;
    if (t > (uint32_t)tagAt) logoTag(g, L, 0xB4ECFF, (t - tagAt) / 90);
  }
}

static const char *const LOGO_NAMES[NLOGOS] = {"Hyperspace", "Time travel", "Meteor", "Hellfire", "Stencil"};

// ---------- More intros on the microSD ----------
// /.sys/logos/*.qlg, made on a PC by tools/logos/make_logos.py: whole
// animations already drawn, so the firmware only plays them and each new logo
// costs nothing in flash. The format (little endian):
//   "QLG1", u16 width, u16 height, u16 frames, u16 ms per frame, u16 colours (1-256),
//   colours x 3 bytes (RGB), then the frames one after the other, each a list of:
//   0x00-0x3F n: the next byte is a colour, repeated n+1 times;
//   0x40-0x7F n: (n & 0x3F) + 1 colours follow, one byte each;
//   0x80-0xFF n: (n & 0x7F) + 1 pixels unchanged from the previous frame.
// A frame smaller than the screen is shown centred, enlarged by a whole factor
// when the screen is at least twice as big.
namespace qlg {
static const char *DIR = "/.sys/logos";
static File f;
static uint16_t w = 0, h = 0, frames = 0, ms = 66;
static int done = 0, shown = 0, k = 1, ox = 0, oy = 0;
static uint8_t buf[2048];                 // big reads from the card: fewer calls per frame
static int dirtyA = 0, dirtyB = -1;       // the rows changed since the last flush
static uint32_t slip = 0;                 // time lost while the board was busy: the logo waits instead of jumping
static int bn = 0, bp = 0;
static int rd() {
  if (bp >= bn) { bn = f.read(buf, sizeof buf); bp = 0; if (bn <= 0) return -1; }
  return buf[bp++];
}
static bool isQlg(const String &n) { String e = n; e.toLowerCase(); return e.endsWith(".qlg") && !n.startsWith("."); }
// The names of the logos on the card, sorted.
static int list(String *out, int max) {
  int n = 0;
  if (!sdOk) return 0;
  File d = SD.open(DIR);
  if (!d || !d.isDirectory()) return 0;
  for (File e = d.openNextFile(); e && n < max; e = d.openNextFile()) {
    String nm = baseName(e.name());
    if (!e.isDirectory() && isQlg(nm)) out[n++] = nm;
  }
  for (int i = 1; i < n; i++) for (int j = i; j > 0 && out[j] < out[j - 1]; j--) { String t = out[j]; out[j] = out[j - 1]; out[j - 1] = t; }
  return n;
}
static void close() { if (f) f.close(); frames = 0; }
// Opens a logo and sets the canvas palette. False if it isn't a valid file.
static bool open(const String &name, Arduino_Canvas_Indexed *cv) {
  close();
  f = SD.open(String(DIR) + "/" + name, "r");
  if (!f) return false;
  bn = bp = 0;
  uint8_t hd[14];
  for (int i = 0; i < 14; i++) { int c = rd(); if (c < 0) { close(); return false; } hd[i] = c; }
  w = hd[4] | hd[5] << 8; h = hd[6] | hd[7] << 8; frames = hd[8] | hd[9] << 8; ms = hd[10] | hd[11] << 8;
  int ncol = hd[12] | hd[13] << 8;
  if (memcmp(hd, "QLG1", 4) || !w || !h || w > 480 || h > 480 || !frames || ncol < 1 || ncol > 256) { close(); return false; }
  ms = constrain(ms, 20, 1000);
  uint16_t *pal = cv->getColorIndex();
  int darkest = 0, dl = 9999;
  for (int i = 0; i < ncol; i++) {
    int r = rd(), g = rd(), b = rd();
    if (b < 0) { close(); return false; }
    pal[i] = lcdRGB((uint32_t)r << 16 | g << 8 | b);
    if (r + g + b < dl) { dl = r + g + b; darkest = i; }
  }
  int W_ = cv->width(), H_ = cv->height();
  k = max(1, min(W_ / w, H_ / h));
  ox = (W_ - w * k) / 2; oy = (H_ - h * k) / 2;     // negative = cropped (a screen smaller than the logo)
  memset(cv->getFramebuffer(), darkest, (size_t)W_ * H_);
  done = shown = 0;
  slip = 0;
  dirtyA = 0; dirtyB = H_ - 1;              // the first flush sends the whole screen
  return true;
}
static uint32_t duration() { return (uint32_t)frames * ms; }
// Decodes the next frame into the canvas. False at the end or on a broken file.
static bool next(Arduino_Canvas_Indexed *cv) {
  if (!f || done >= frames) return false;
  uint8_t *fb = cv->getFramebuffer();
  int W_ = cv->width(), H_ = cv->height(), n = w * h, p = 0, sx = 0, sy = 0;
  while (p < n) {
    int b = rd();
    if (b < 0) { close(); return false; }
    if (b & 0x80) { p += (b & 0x7F) + 1; sx = p % w; sy = p / w; continue; }
    bool lit = b & 0x40;
    int cnt = (b & 0x3F) + 1, c = lit ? 0 : rd();
    if (c < 0) { close(); return false; }
    for (; cnt > 0 && p < n; cnt--, p++) {
      if (lit && (c = rd()) < 0) { close(); return false; }
      int dy = oy + sy * k, dx = ox + sx * k;
      if (dy < dirtyA) dirtyA = max(0, dy);
      if (dy + k - 1 > dirtyB) dirtyB = min(H_ - 1, dy + k - 1);
      for (int yy = 0; yy < k; yy++) {
        int y = dy + yy;
        if (y < 0 || y >= H_) continue;
        uint8_t *row = fb + y * W_;
        for (int xx = 0; xx < k; xx++) { int x = dx + xx; if (x >= 0 && x < W_) row[x] = c; }
      }
      if (++sx == w) { sx = 0; sy++; }
    }
  }
  done++;
  return true;
}
// Sends only the rows that changed (a logo often moves in a part of the screen).
static void flushRows(Arduino_Canvas_Indexed *cv) {
  if (!hasScreen || dirtyB < dirtyA) return;
  uint8_t *fb = cv->getFramebuffer();
  uint16_t *pal = cv->getColorIndex();
  int W_ = cv->width();
  uint8_t out[640];
  Arduino_TFT *tft = (Arduino_TFT *)gfx;
  tft->startWrite();
  tft->writeAddrWindow(0, dirtyA, W_, dirtyB - dirtyA + 1);
  int n = W_ * (dirtyB - dirtyA + 1);
  uint8_t *p = fb + dirtyA * W_;
  for (int i = 0; i < n;) {
    int m = min(320, n - i);
    for (int j = 0; j < m; j++) { uint16_t c = pal[p[i + j]]; out[2 * j] = c >> 8; out[2 * j + 1] = c; }
    bus->writeBytes(out, 2 * m);
    i += m;
  }
  tft->endWrite();
  dirtyA = cv->height(); dirtyB = -1;
}
// Plays the logo at time t (ms from the start); false when it is over. One frame per
// call at most: when the board was busy (a web request...), the logo goes on from
// where it was instead of jumping ahead, so it never stutters.
static bool playTo(Arduino_Canvas_Indexed *cv, uint32_t t) {
  uint32_t te = t - slip;
  if (f && done < frames && te >= (uint32_t)(done + 2) * ms) { slip += te - (uint32_t)(done + 1) * ms; te = t - slip; }
  if (f && done < frames && (uint32_t)done * ms <= te) {
    if (!next(cv)) return false;
    flushRows(cv);
    shown++;
  }
  return f && (done < frames || te < duration() + 400);
}
}  // namespace qlg

// Picks an intro at random among the built-in ones and those on the card:
// < NLOGOS = built in, otherwise the name in `sdName`.
// A shuffled deck: every logo comes once, in a random order, before any comes
// again; then a new order. The position is kept in NVS, so it goes on across
// restarts (at power-on the radio is still off and the chip's random numbers
// are only pseudo-random: without the deck the same few logos came back).
static int nextInDeck(int tot) {
  Preferences pr;
  pr.begin("logo", false);
  uint32_t seed = pr.getUInt("seed", 0);
  int pos = pr.getUShort("pos", 0), was = pr.getUShort("tot", 0), last = pr.getShort("last", -1);
  if (!seed || was != tot || pos >= tot) {        // a new round (or logos added / removed on the card)
    seed = (esp_random() ^ (uint32_t)micros() ^ (seed * 2654435761u)) | 1;
    pos = 0;
  }
  uint8_t order[64];
  int t = min(tot, 64);
  for (int i = 0; i < t; i++) order[i] = i;
  uint32_t r = seed;
  for (int i = t - 1; i > 0; i--) {               // Fisher-Yates, from the seed
    r = r * 1664525u + 1013904223u;
    int j = (r >> 8) % (i + 1);
    uint8_t x = order[i]; order[i] = order[j]; order[j] = x;
  }
  if (pos == 0 && t > 1 && order[0] == last) { uint8_t x = order[0]; order[0] = order[1]; order[1] = x; }   // never twice in a row
  int s = order[min(pos, t - 1)];
  pr.putUInt("seed", seed);
  pr.putUShort("pos", pos + 1);
  pr.putUShort("tot", tot);
  pr.putShort("last", s);
  pr.end();
  return s;
}
static int pickLogo(String &sdName, int avoid) {
  static String names[40];
  int n = qlg::list(names, 40), tot = NLOGOS + n;
  (void)avoid;
  int s = nextInDeck(tot);
  sdName = s >= NLOGOS ? names[s - NLOGOS] : String();
  return s;
}

// At power-on: plays one of the intros with a temporary frame buffer (freed
// right after). The card is mounted just for this and released again: the
// services mount it later in their own way.
static void bootLogo() {
  if (!hasScreen || einkMode) return;   // e-ink shows a still logo instead (eink.h)
  Arduino_Canvas_Indexed *cv = new (std::nothrow) Arduino_Canvas_Indexed(W, H, gfx);
  if (!cv) return;
  if (!cv->begin(GFX_SKIP_OUTPUT_BEGIN)) { delete cv; return; }
  bool mounted = !sdOk && sdMount(20000000, "/sd", 2);
  if (mounted) sdOk = true;
  String name;
  int style = pickLogo(name, -1);
  bool fromSd = style >= NLOGOS && qlg::open(name, cv);
  if (style >= NLOGOS && !fromSd) style = esp_random() % NLOGOS;
  Serial.printf("logo: %s\n", fromSd ? name.c_str() : LOGO_NAMES[style]);
  uint32_t t0 = millis(), end = fromSd ? qlg::duration() + 3000 : LOGO_MS;   // a card logo ends by itself (playTo), even if it had to wait
  for (uint32_t t = 0; t < end; t = millis() - t0) {
    if (fromSd) { if (!qlg::playTo(cv, t)) break; }
    else { logoFrame(cv, t, style); flushIndexed(cv); }
    if (digitalRead(PIN_BOOT) == LOW) break;          // BOOT skips it
    delay(5);
  }
  if (fromSd) Serial.printf("logo: %d of %d frames shown in %lu ms\n", qlg::shown, qlg::frames, (unsigned long)(millis() - t0));
  if (fromSd) { uint32_t hold = millis(); while (millis() - hold < 400 && digitalRead(PIN_BOOT) == HIGH) delay(10); }
  qlg::close();
  if (mounted) { SD.end(); sdOk = false; }
  delete cv;
  gfx->fillScreen(RGB565_BLACK);
}
