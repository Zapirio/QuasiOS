// QuasiOS loader: lives in the "factory" partition and is never rewritten.
//
// The flash has ONE program slot (ota_0, 3 MB). Normally the loader just
// starts what is in it (QuasiOS). Firmwares that don't fit next to QuasiOS
// (QuasiOS-BT: Blue Radar with Bluetooth) live on the microSD in
// /.sys/runtime/ and are copied into the slot when they are opened:
//   QuasiOS opens Blue Radar  -> NVS qboot/want = 2 -> restart into the loader
//   loader: checks quasios-bt.bin against its SHA-256 (kept in NVS by QuasiOS,
//           which carries the expected value built in), copies it, starts it
//   Blue Radar closes          -> want = 1 -> loader copies quasios.bin back
// The fingerprints live in the internal NVS, never on the card: a firmware
// changed on the microSD is refused. Power lost during a copy: the slot is not
// valid, the chip starts the loader again and the copy starts over. Files,
// settings and accounts are never touched.
//
// NVS "qboot": want u8 (0 nothing to do, 1 QuasiOS, 2 QuasiOS-BT, 3 the previous QuasiOS),
//              has u8 (what is in the slot, written by the firmwares themselves),
//              hq / hb / hp: SHA-256 of quasios.bin / quasios-bt.bin / quasios-prev.bin,
//              upd u8: 1 = an update was installed and hasn't said "I work" yet (it does after
//              45 s; until then it leaves this loader as the chip's start, so a crash comes
//              back here), 2 = it didn't start and the previous version was put back;
//              ut u8: its failed starts. After 3, the previous version (want 3).
// Updates from the browser: src/runtime.h.
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Preferences.h>
#include <Arduino_GFX_Library.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_image_format.h>
#include <mbedtls/sha256.h>

#include "../board.h"   // the pins: the same profile as QuasiOS
static const char *FILES[4] = {"", "/.sys/runtime/quasios.bin", "/.sys/runtime/quasios-bt.bin", "/.sys/runtime/quasios-prev.bin"};
static const char *NAMES[4] = {"", "QuasiOS", "QuasiOS-BT", "QuasiOS"};

struct LcdCfg {          // the same as kernel.h
  uint8_t drv = 0;
  uint16_t w = 80, h = 160;
  uint8_t c1 = 26, r1 = 1, c2 = 26, r2 = 1;
  uint8_t rot = 3;
  bool ips = true;
  bool bgr = true;
};
static Arduino_GFX *gfx = nullptr;
static Preferences prefs;
static uint8_t want = 0, has = 0, upd = 0, ut = 0;
static uint8_t expect[32];
static const esp_partition_t *slot = nullptr;

// ---------- screen ----------
static void screenInit() {
  prefs.begin("lcd", true);
  uint8_t scr = prefs.getUChar("scr", 0);
  LcdCfg c;
  if (prefs.isKey("cfg2") && prefs.getBytesLength("cfg2") == sizeof c) prefs.getBytes("cfg2", &c, sizeof c);
  int8_t bl = prefs.getChar("blp", -1);
  bool blLow = prefs.getBool("bla", false);
  prefs.end();
  if (scr == 2) return;   // the owner said: no screen
  if (bl >= 0) { pinMode(bl, OUTPUT); digitalWrite(bl, blLow ? LOW : HIGH); }
  Arduino_DataBus *bus = new Arduino_HWSPI(LCD_DC, LCD_CS, PIN_SCK, PIN_MOSI, PIN_MISO, &SPI);
  if (c.drv == 1) gfx = new Arduino_ST7789(bus, LCD_RST, c.rot, c.ips, c.w, c.h, c.c1, c.r1, c.c2, c.r2);
  else gfx = new Arduino_ST7735(bus, LCD_RST, c.rot, c.ips, c.w, c.h, c.c1, c.r1, c.c2, c.r2, c.bgr);
  if (!gfx->begin(c.drv == 1 ? 40000000 : 27000000)) { delete gfx; gfx = nullptr; }
}
static void say(const char *top, const String &msg, uint16_t col = 0x07E8) {
  Serial.printf("loader: %s %s\n", top, msg.c_str());
  if (!gfx) return;
  int W = gfx->width(), H = gfx->height();
  gfx->fillScreen(0);
  gfx->setTextColor(col);
  gfx->setTextSize(W >= 200 ? 2 : 1);
  gfx->setCursor(4, 4);
  gfx->print(top);
  gfx->setTextColor(0xFFFF);
  gfx->setCursor(4, H / 3);
  gfx->print(msg);
}
static void bar(int pct) {
  if (!gfx) return;
  int W = gfx->width(), H = gfx->height(), y = H - 14, w = (W - 8) * pct / 100;
  gfx->drawRect(4, y, W - 8, 10, 0x07E8);
  gfx->fillRect(5, y + 1, max(0, w - 2), 8, 0x07E8);
}

// ---------- state ----------
static void loadState() {
  prefs.begin("qboot", true);
  want = prefs.getUChar("want", 0);
  has = prefs.getUChar("has", 0);
  upd = prefs.getUChar("upd", 0);
  ut = prefs.getUChar("ut", 0);
  memset(expect, 0, 32);
  if (want >= 1 && want <= 3) prefs.getBytes(want == 1 ? "hq" : want == 2 ? "hb" : "hp", expect, 32);
  prefs.end();
}
static void setState(const char *key, uint8_t v) {
  prefs.begin("qboot", false);
  prefs.putUChar(key, v);
  prefs.end();
}
static bool slotValid() {
  esp_partition_pos_t pos = {slot->address, slot->size};
  esp_image_metadata_t md;
  return esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &pos, &md) == ESP_OK;
}
static void bootSlot() {
  Serial.println("loader: starting the program slot");
  Serial.flush();
  esp_ota_set_boot_partition(slot);
  esp_restart();
}
static bool bootPressed() { return digitalRead(PIN_BOOT) == LOW; }

// SHA-256 of a file; false if it can't be read
static bool fileSha(File &f, uint8_t out[32]) {
  mbedtls_sha256_context c;
  mbedtls_sha256_init(&c);
  mbedtls_sha256_starts(&c, 0);
  static uint8_t buf[4096];
  f.seek(0);
  for (;;) {
    int n = f.read(buf, sizeof buf);
    if (n < 0) { mbedtls_sha256_free(&c); return false; }
    if (n == 0) break;
    mbedtls_sha256_update(&c, buf, n);
  }
  mbedtls_sha256_finish(&c, out);
  mbedtls_sha256_free(&c);
  return true;
}

// One attempt at the copy. Returns false with a message if it can't be done now.
static bool copy(String &why) {
  bool any = false;
  for (int i = 0; i < 32; i++) any |= expect[i];
  if (!any) { why = "no fingerprint: open it again from QuasiOS"; return false; }
  if (!SD.begin(SD_CS, SPI, 20000000, "/sd", 2)) { why = "insert the microSD"; return false; }
  File f = SD.open(FILES[want], "r");
  if (!f) { SD.end(); why = String(FILES[want] + 14) + " is not on the microSD"; return false; }
  uint32_t size = f.size();
  if (size < 1024 || size > slot->size) { f.close(); SD.end(); why = "the file is not a firmware"; return false; }
  const char *top = want == 2 ? "OPENING" : want == 3 ? "GOING BACK" : upd == 1 ? "UPDATING" : "BACK TO";
  String what = want == 3 ? String("the update didn't start:\n back to the previous QuasiOS") : String(NAMES[want]);
  say(top, what + "\n\n checking...");
  uint8_t h[32];
  if (!fileSha(f, h) || memcmp(h, expect, 32)) {
    f.close(); SD.end();
    why = "the file on the microSD was changed or damaged: refused";
    return false;
  }
  say(top, what + "\n\n copying...");
  setState("has", 0);                          // from here the slot is being rewritten
  esp_ota_handle_t oh;
  if (esp_ota_begin(slot, size, &oh) != ESP_OK) { f.close(); SD.end(); why = "flash error (begin)"; return false; }
  mbedtls_sha256_context c;
  mbedtls_sha256_init(&c);
  mbedtls_sha256_starts(&c, 0);
  static uint8_t buf[4096];
  f.seek(0);
  uint32_t done = 0;
  int lastPct = -1;
  bool ok = true;
  while (done < size) {
    int n = f.read(buf, min((uint32_t)sizeof buf, size - done));
    if (n <= 0) { ok = false; break; }
    mbedtls_sha256_update(&c, buf, n);
    if (esp_ota_write(oh, buf, n) != ESP_OK) { ok = false; break; }
    done += n;
    int pct = done * 100ULL / size;
    if (pct != lastPct && pct % 2 == 0) { bar(pct); lastPct = pct; }
  }
  mbedtls_sha256_finish(&c, h);
  mbedtls_sha256_free(&c);
  f.close();
  SD.end();
  if (!ok || memcmp(h, expect, 32)) { esp_ota_abort(oh); why = "reading the microSD failed during the copy"; return false; }
  if (esp_ota_end(oh) != ESP_OK) { why = "the copied firmware is not valid"; return false; }
  setState("has", want == 3 ? 1 : want);
  setState("want", 0);
  if (want == 3) { setState("upd", 2); setState("ut", 0); }   // QuasiOS (the previous one) will say what happened
  return true;
}

void setup() {
  Serial.begin(115200);
  delay(300);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  slot = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
  if (!slot) { Serial.println("loader: no program slot in the partition table"); for (;;) delay(1000); }
  loadState();
  bool valid = slotValid();
  Serial.printf("loader: want %d, has %d, slot %s\n", want, has, valid ? "valid" : "empty or damaged");
  if (want == 0 && upd == 1) {                 // an update that restarted before saying "I work"
    if (ut < 2 && valid) { setState("ut", ut + 1); bootSlot(); }   // maybe by chance: again (3 starts in all)
    Serial.println("loader: the update doesn't start: back to the previous QuasiOS");
    want = 3;
    prefs.begin("qboot", true);
    prefs.getBytes("hp", expect, 32);
    prefs.end();
  } else if (want == 0 || (want == has && valid)) {
    if (want) setState("want", 0);
    if (valid) bootSlot();
    want = 1;                                  // nothing valid in the slot: bring QuasiOS back from the card
    prefs.begin("qboot", true);
    prefs.getBytes("hq", expect, 32);
    prefs.end();
  }
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI);
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
  screenInit();
  for (int attempt = 0;; attempt++) {
    String why;
    if (copy(why)) { say("READY", String(NAMES[want]) + "\n\n starting..."); bootSlot(); }
    // can't do it now: say why; BOOT goes back to what is in the slot (if it is valid)
    say("WAITING", why + (valid ? "\n\n BOOT: cancel" : "\n\n or flash QuasiOS from a PC (USB)"), 0xFD20);
    uint32_t t0 = millis();
    while (millis() - t0 < 3000) {
      if (valid && bootPressed()) { setState("want", 0); bootSlot(); }
      delay(20);
    }
  }
}

void loop() {}
