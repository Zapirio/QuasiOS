// Idle animations shown every now and then between the dashboard pages:
// a pair of cat eyes looking around and a little dinosaur running and
// jumping over cacti. They draw into a temporary 8-bit frame buffer with a
// colour palette (W*H bytes, ~12.5 KB on 160x80, half of a full-colour one)
// that exists only while the animation is on screen.
// Included by main.cpp after the theme colours and `gfx` are defined.
#pragma once

namespace pets { static void draw(Arduino_GFX *g, uint32_t t); static bool lcdWanted(); }   // pets.h

static Arduino_Canvas_Indexed *animCv = nullptr;
static int animKind = 0;               // 0 = cat, 1 = dino, 2 = QuasiOS logo (logo.h), 3 = the QuasiPets pet (pets.h, no end)
static int logoStyle = 0;
static String logoSd;                  // the microSD logo playing (logoStyle >= NLOGOS)
static int logoAsk = -1;               // a logo chosen from the phone (-1 = at random)
static uint32_t animStart = 0, animFrameAt = 0;
static const uint32_t ANIM_MS = 9000;  // how long one animation stays on

static void dinoReset();
static void animEnd();
static bool animBegin(int kind) {
  animKind = kind;
  if (kind == 1) dinoReset();   // new run: cacti back off-screen, score from 0
  if (kind == 2 && animCv) animEnd();   // a fresh canvas: a logo from the card rewrites the palette
  if (!animCv) {
    animCv = new (std::nothrow) Arduino_Canvas_Indexed(W, H, gfx);
    if (!animCv) return false;
    if (!animCv->begin(GFX_SKIP_OUTPUT_BEGIN)) { delete animCv; animCv = nullptr; return false; }
  }
  if (kind == 2) {                      // a different intro each time, built in or from the card
    if (logoAsk >= 0) {
      static String names[40];
      int n = qlg::list(names, 40);
      logoStyle = logoAsk < NLOGOS + n ? logoAsk : 0;
      logoSd = logoStyle >= NLOGOS ? names[logoStyle - NLOGOS] : String();
      logoAsk = -1;
    } else logoStyle = pickLogo(logoSd, logoStyle);
    if (logoStyle >= NLOGOS && !qlg::open(logoSd, animCv)) logoStyle = esp_random() % NLOGOS;
    Serial.printf("logo: %s\n", logoStyle >= NLOGOS ? logoSd.c_str() : LOGO_NAMES[logoStyle]);
  }
  spotSet(kind < 3);                    // only once it really plays; the pet (3) stays on and on: not a spot
  animStart = millis();
  animFrameAt = 0;
  return true;
}

static void animEnd() {
  spotSet(false);
  qlg::close();
  delete animCv;   // frees the frame buffer
  animCv = nullptr;
}

static uint16_t dimRGB(uint8_t r, uint8_t g, uint8_t b) {
  int f = swDim();
  return RGB565(r * f / 100, g * f / 100, b * f / 100);
}

// ---------- Cat eyes ----------
static float eyeX = 0, eyeY = 0, eyeTX = 0, eyeTY = 0, pupilW = 4, pupilTW = 4;
static uint32_t nextLook = 0, blinkAt = 0;

static void drawCat(Arduino_GFX *g, uint32_t t) {
  int k = H >= 150 ? 2 : 1;
  if (t >= nextLook) {                       // pick a new point to stare at
    eyeTX = random(-13, 14) * k;
    eyeTY = random(-4, 5) * k;
    pupilTW = random(0, 4) == 0 ? 9 * k : 3 * k + random(0, 3);   // sometimes dilate
    nextLook = t + random(700, 2200);
  }
  eyeX += (eyeTX - eyeX) * 0.45f;   // per frame, at 12 fps
  eyeY += (eyeTY - eyeY) * 0.45f;
  pupilW += (pupilTW - pupilW) * 0.35f;
  if (!blinkAt || t > blinkAt + 260) blinkAt = t + random(1800, 4500);
  float open = 1;
  if (t >= blinkAt) {                        // 260 ms blink: close then open
    float p = (t - blinkAt) / 260.0f;
    open = fabsf(p * 2 - 1);
  }

  g->fillScreen(RGB565_BLACK);
  const uint8_t *hi = THEMES[theme][0];
  uint16_t iris = dimRGB(hi[0], hi[1], hi[2]);
  int rx = 30 * k, ry = 19 * k, cy = H / 2 + 2 * k;
  for (int side = 0; side < 2; side++) {
    int cx = side ? W - 42 * k : 42 * k;
    int ery = max(1, (int)(ry * open));
    if (ery <= 2) { g->drawFastHLine(cx - rx, cy, rx * 2, C_FG); g->drawFastHLine(cx - rx, cy + 1, rx * 2, C_FG); continue; }
    g->fillEllipse(cx, cy, rx + 2 * k, ery + 2 * k, C_MID);    // rim
    g->fillEllipse(cx, cy, rx, ery, iris);
    g->fillEllipse(cx, cy, rx * 2 / 3, ery * 2 / 3, C_FG);    // darker iris ring
    g->fillEllipse(cx, cy, rx / 2, ery / 2, iris);
    int px = cx + (int)eyeX, py = cy + (int)(eyeY * open);
    int pry = min((int)(16 * k * open), ery - 2);
    if (pry > 1) g->fillEllipse(px, py, (int)pupilW, pry, RGB565_BLACK);   // slit pupil
    if (pry > 6) g->fillCircle(px - (int)pupilW / 2 - 3 * k, py - pry / 2, 2 * k, dimRGB(255, 255, 255));
    // lids: black wedges make the eye almond shaped
    g->fillTriangle(cx - rx - 3 * k, cy - ery - 3 * k, cx - rx - 3 * k, cy, cx - rx / 2, cy - ery - 3 * k, RGB565_BLACK);
    g->fillTriangle(cx + rx + 3 * k, cy + ery + 3 * k, cx + rx + 3 * k, cy, cx + rx / 2, cy + ery + 3 * k, RGB565_BLACK);
  }
}

// ---------- Running dinosaur ----------
// 20x18 sprite, '#' = pixel. Rows 14-17 change with the running frame.
static const char *DINO_BODY[14] = {
  "           ####### ",
  "          ## ######",
  "          #########",
  "          #########",
  "          #####    ",
  "          ######   ",
  "#        #####     ",
  "#       ########   ",
  "##     ######  #   ",
  "###   #######      ",
  " ############      ",
  "  ###########      ",
  "   #########       ",
  "    #######        ",
};
static const char *DINO_LEGS[3][4] = {
  {"     ##  ##   ", "     #    ##  ", "     ##       ", "              "},   // run A
  {"     ##  ##   ", "    ##    #   ", "          ##  ", "              "},   // run B
  {"     ##  ##   ", "     #    #   ", "     ##   ##  ", "              "},   // in the air
};

static float dinoY = 0, dinoVY = 0;
static float cactX[3] = {0, 0, 0};
static uint8_t cactH[3];
static float groundOff = 0, cloudX[2];
static uint32_t dinoScore = 0, dinoBest = 0;

static void dinoReset() {
  dinoY = dinoVY = 0;
  for (int i = 0; i < 3; i++) { cactX[i] = W + 40 + i * random(70, 130); cactH[i] = random(10, 17); }
  cloudX[0] = W * 0.3f; cloudX[1] = W * 0.8f;
  dinoScore = 0;
}

static void drawSprite(Arduino_GFX *g, const char *const *rows, int nrows, int x, int y, int s, uint16_t c) {
  for (int r = 0; r < nrows; r++)
    for (int col = 0; rows[r][col]; col++)
      if (rows[r][col] == '#') g->fillRect(x + col * s, y + r * s, s, s, c);
}

static void drawDino(Arduino_GFX *g, uint32_t t) {
  int k = H >= 150 ? 2 : 1;
  int groundY = H - 12 * k, dx = 14 * k;
  const float speed = 3.2f * k;

  // physics: jump when a cactus gets close
  bool onGround = dinoY <= 0 && dinoVY <= 0;
  if (onGround) {
    dinoY = 0; dinoVY = 0;
    for (int i = 0; i < 3; i++)
      if (cactX[i] > dx + 20 * k && cactX[i] < dx + 46 * k) { dinoVY = 5.0f * k; break; }
  }
  dinoY += dinoVY;
  dinoVY -= 0.42f * k;
  if (dinoY < 0) dinoY = 0;
  for (int i = 0; i < 3; i++) {
    cactX[i] -= speed;
    if (cactX[i] < -12 * k) {                 // respawn behind the furthest one
      float far = max(cactX[0], max(cactX[1], cactX[2]));
      cactX[i] = max((float)W + 10, far + random(60, 150) * k);
      cactH[i] = random(10, 17);
    }
  }
  groundOff = fmodf(groundOff + speed, 24.0f * k);
  for (int i = 0; i < 2; i++) { cloudX[i] -= 0.5f * k; if (cloudX[i] < -30 * k) cloudX[i] = W + random(0, 40); }
  dinoScore++;
  if (dinoScore > dinoBest) dinoBest = dinoScore;

  g->fillScreen(RGB565_BLACK);
  // clouds
  for (int i = 0; i < 2; i++) {
    int cx = cloudX[i], cy = (10 + i * 9) * k;
    g->fillRoundRect(cx, cy, 22 * k, 5 * k, 2 * k, C_DIM);
    g->fillRoundRect(cx + 5 * k, cy - 3 * k, 11 * k, 5 * k, 2 * k, C_DIM);
  }
  // score
  char sc[32];
  snprintf(sc, sizeof sc, "HI %05lu %05lu", (unsigned long)dinoBest / 2, (unsigned long)dinoScore / 2);
  g->setTextSize(k);
  g->setTextColor(C_MID);
  g->setCursor(W - strlen(sc) * 6 * k - 2, 2);
  g->print(sc);
  // ground: line + scrolling pebbles
  g->drawFastHLine(0, groundY, W, C_MID);
  for (int x = -(int)groundOff; x < W; x += 24 * k) {
    g->drawPixel(x + 3 * k, groundY + 3 * k, C_DIM);
    g->drawFastHLine(x + 13 * k, groundY + 5 * k, 3 * k, C_DIM);
  }
  // cacti
  for (int i = 0; i < 3; i++) {
    int x = cactX[i], h = cactH[i] * k, top = groundY - h;
    g->fillRect(x, top, 4 * k, h, C_FG);
    g->fillRect(x - 3 * k, top + 4 * k, 3 * k, 2 * k, C_FG);
    g->fillRect(x - 3 * k, top + 1 * k, 2 * k, 4 * k, C_FG);
    g->fillRect(x + 4 * k, top + 6 * k, 3 * k, 2 * k, C_FG);
    g->fillRect(x + 5 * k, top + 3 * k, 2 * k, 4 * k, C_FG);
  }
  // dinosaur
  int y = groundY - 18 * k - (int)dinoY + 1;
  int frame = dinoY > 0 ? 2 : (t / 110) % 2;
  drawSprite(g, DINO_BODY, 14, dx, y, k, C_HI);
  drawSprite(g, DINO_LEGS[frame], 4, dx, y + 14 * k, k, C_HI);
}

// Draws the next frame if it is time. Returns false when the animation is over.
static bool animStep() {
  uint32_t t = millis();
  if (animKind == 2 && logoStyle >= NLOGOS) return animCv && qlg::playTo(animCv, t - animStart);   // a logo from the card: its own frame rate
  if (animKind == 3 ? !pets::lcdWanted() : t - animStart >= (animKind == 2 ? LOGO_MS + 600 : ANIM_MS)) return false;
  // the cat eyes are many filled ellipses: 12 fps is enough and keeps the CPU free for the web server
  if (t - animFrameAt < (animKind == 0 ? 80u : animKind == 2 ? 33u : animKind == 3 ? 100u : 40u)) return true;   // dino: 25 fps, logo: 30, pet: 10
  animFrameAt = t;
  if (!animCv) return false;
  if (animKind == 0) drawCat(animCv, t);
  else if (animKind == 1) drawDino(animCv, t);
  else if (animKind == 3) pets::draw(animCv, t);
  else logoFrame(animCv, min(t - animStart, LOGO_MS - 1), logoStyle);
  flushIndexed(animCv);
  return true;
}
