// The board's audio outputs (used by the Music page, music.h).
//
// The phone is always the decoder: its browser reads MP3, AAC, FLAC, Opus... and,
// when the music should come out of the board instead of the phone, it sends plain
// PCM (16-bit, stereo, RATE Hz) to POST /api/mus/pcm, a little ahead of time. The
// board only has to push it to an output ("sink"): no decoder on the board, so every
// output works with every format, and adding an output is only its driver.
//
// Sinks:
//   i2s   an I2S DAC/amplifier on free pins, chosen in Music > Board audio (master):
//         a MAX98357A + a small speaker, or a PCM5102 with a headphone jack. The
//         ESP32-C6 of QuasiPC has I2S: it works on this board too, with the module.
//         A future board with a speaker or a jack built in sets AUDIO_I2S_* in its
//         block of board.h: then it is there by default.
//   bt    a Bluetooth speaker / headphones (A2DP source). Only chips with Bluetooth
//         Classic (the original ESP32): esp_a2d_source_* with a data callback that
//         reads ring[] like i2sPump() does. Its place is marked below; QuasiPC's C6
//         has only Bluetooth LE, so nothing is compiled here.
//   usb   USB headphones / DAC on the board's USB port (USB Audio Class host): only
//         chips with USB OTG (ESP32-S2, S3, P4), with the usb_host_uac component;
//         again a sink with the same begin/write/end. Not on the C6 (its USB is
//         serial only).
// Included by proc_nas.h (the NAS owns the outputs; they stop when it does).
#pragma once
#include <driver/i2s_std.h>

namespace aud {

static const uint32_t RATE = 32000;          // what the phone sends: 16-bit stereo, 128 KB/s
static const size_t RINGMAX = 128 * 1024;    // ~1 s of music, for the Wi-Fi's hiccups

struct Sink {
  const char *id;
  String (*name)();
  bool (*present)();                         // usable now?
  bool (*begin)();
  size_t (*write)(const uint8_t *pcm, size_t bytes);   // must not block
  void (*end)();
};

// ---------------------------------------------------------------- I2S
static int8_t pB = -1, pW = -1, pD = -1;     // BCLK, LRCK (WS), DOUT
static uint8_t i2sKind = 0;                  // 0 = speaker, 1 = headphone jack (only the name)
static i2s_chan_handle_t tx = nullptr;
static void loadPrefs() {
  prefs.begin("aud", true);
#if defined(AUDIO_I2S_BCLK)                  // a board with audio built in: its pins by default
  pB = prefs.getChar("b", AUDIO_I2S_BCLK); pW = prefs.getChar("w", AUDIO_I2S_WS); pD = prefs.getChar("d", AUDIO_I2S_DOUT);
#else
  pB = prefs.getChar("b", -1); pW = prefs.getChar("w", -1); pD = prefs.getChar("d", -1);
#endif
  i2sKind = prefs.getUChar("k", 0);
  prefs.end();
}
static String i2sName() { return i2sKind ? "Headphone jack on the board" : "Speaker on the board"; }
static bool i2sPresent() { return pB >= 0 && pW >= 0 && pD >= 0; }
static bool i2sBegin() {
  if (tx || !i2sPresent()) return !!tx;
  i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
  cc.dma_desc_num = 6;
  cc.dma_frame_num = 480;
  cc.auto_clear = true;                      // nothing to play: silence, not the last sound again
  if (i2s_new_channel(&cc, &tx, nullptr) != ESP_OK) { tx = nullptr; return false; }
  i2s_std_config_t sc;
  memset(&sc, 0, sizeof sc);
  sc.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(RATE);
  sc.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  sc.gpio_cfg.mclk = I2S_GPIO_UNUSED;
  sc.gpio_cfg.bclk = (gpio_num_t)pB;
  sc.gpio_cfg.ws = (gpio_num_t)pW;
  sc.gpio_cfg.dout = (gpio_num_t)pD;
  sc.gpio_cfg.din = I2S_GPIO_UNUSED;
  if (i2s_channel_init_std_mode(tx, &sc) != ESP_OK || i2s_channel_enable(tx) != ESP_OK) { i2s_del_channel(tx); tx = nullptr; return false; }
  return true;
}
static size_t i2sWrite(const uint8_t *p, size_t n) {
  size_t w = 0;
  if (tx) i2s_channel_write(tx, p, n, &w, 0);
  return w;
}
static void i2sEnd() {
  if (!tx) return;
  i2s_channel_disable(tx);
  i2s_del_channel(tx);
  tx = nullptr;
  for (int8_t p : {pB, pW, pD}) if (p >= 0) pinMode(p, INPUT);
}

static Sink SINKS[] = {
    {"i2s", i2sName, i2sPresent, i2sBegin, i2sWrite, i2sEnd},
    // {"bt",  ...}   Bluetooth Classic A2DP source (original ESP32 only): see the top
    // {"usb", ...}   USB Audio Class host (ESP32-S2/S3/P4): see the top
};
static const int NSINKS = sizeof SINKS / sizeof SINKS[0];

// ---------------------------------------------------------------- the ring and the pump
static Sink *cur = nullptr;                  // nullptr = the phone plays
static uint8_t *ring = nullptr;
static size_t ringN = 0, head = 0, tail = 0, fill = 0;
static bool primed = false;                  // enough in the ring to start (and after running dry)
static uint8_t vol = 80;
static uint32_t fedAt = 0;

static void stop() {
  if (cur) cur->end();
  cur = nullptr;
  free(ring); ring = nullptr;
  ringN = head = tail = fill = 0;
  primed = false;
}
static String start(const String &id) {     // "" = done
  stop();
  if (id == "phone" || !id.length()) return "";
  for (int i = 0; i < NSINKS; i++) {
    if (id != SINKS[i].id) continue;
    if (!SINKS[i].present()) return "not set up";
    for (size_t n = RINGMAX; n >= 32768 && !ring; n /= 2) { ring = (uint8_t *)malloc(n); if (ring) ringN = n; }
    if (!ring) return "not enough memory";
    if (!SINKS[i].begin()) { stop(); return "the output doesn't start (check the pins)"; }
    cur = &SINKS[i];
    fedAt = millis();
    return "";
  }
  return "no such output";
}
// From the phone: PCM into the ring (with the volume). Returns how much was taken.
static size_t feed(const uint8_t *p, size_t n) {
  if (!ring) return 0;
  n &= ~(size_t)3;                           // whole frames (2 channels x 16 bit)
  size_t take = min(n, ringN - fill) & ~(size_t)3;
  for (size_t i = 0; i < take; i += 2) {
    int16_t s = (int16_t)(p[i] | (p[i + 1] << 8));
    s = (int32_t)s * vol / 100;
    ring[head] = s & 255;
    ring[(head + 1) % ringN] = s >> 8;
    head = (head + 2) % ringN;
  }
  fill += take;
  fedAt = millis();
  return take;
}
static void tick() {
  if (!cur) return;
  if (millis() - fedAt > 30000) { stop(); return; }   // the phone went away: free the memory
  if (!primed) { if (fill >= ringN * 3 / 10) primed = true; else return; }
  while (fill) {
    size_t chunk = min(fill, ringN - tail);
    size_t w = cur->write(ring + tail, min(chunk, (size_t)4096)) & ~(size_t)3;
    if (!w) break;
    tail = (tail + w) % ringN;
    fill -= w;
  }
  if (!fill) primed = false;                 // ran dry: wait for a cushion again
}

// ---------------------------------------------------------------- the web side
class PcmPut : public RequestHandler {
  size_t took = 0, got = 0;
  bool ok = false, started = false;
  uint8_t carry[4];
  size_t nc = 0;
 public:
  bool canHandle(WebServer &, HTTPMethod m, const String &uri) override { return m == HTTP_POST && uri == "/api/mus/pcm"; }
  bool canRaw(WebServer &s, const String &uri) override { return s.method() == HTTP_POST && uri == "/api/mus/pcm"; }
  void raw(WebServer &, const String &, HTTPRaw &r) override {
    if (r.status == RAW_START) { started = true; took = got = 0; nc = 0; checkAuth(); ok = baseLevel() >= P_READ && cur; }
    else if (r.status == RAW_WRITE && ok) {
      const uint8_t *p = r.buf;
      size_t n = r.currentSize;
      got += n;
      while (nc && n) { carry[nc++] = *p++; n--; if (nc == 4) { took += feed(carry, 4); nc = 0; } }
      size_t whole = n & ~(size_t)3;
      took += feed(p, whole);
      for (size_t i = whole; i < n; i++) carry[nc++] = p[i];
      tick();                                // keep the output going while the body comes in
    }
  }
  bool handle(WebServer &s, HTTPMethod, const String &) override {
    if (!started) { s.send(400, "text/plain", "No data"); return true; }
    started = false;
    if (!ok) { s.send(cur ? 403 : 409, "text/plain", cur ? "Log in" : "The board's output is off"); return true; }
    s.send(200, "application/json", "{\"took\":" + String(took) + ",\"fill\":" + String(fill) + ",\"size\":" + String(ringN) + "}");
    return true;
  }
};
static String outputsJson() {
  String j = "{\"rate\":" + String(RATE) + ",\"cur\":\"" + String(cur ? cur->id : "phone") + "\",\"vol\":" + String(vol) +
             ",\"i2s\":{\"b\":" + String(pB) + ",\"w\":" + String(pW) + ",\"d\":" + String(pD) + ",\"k\":" + String(i2sKind) + "},\"free\":[";
  bool first = true;
  for (uint8_t p : FREE_PINS) if (p != blPin) { j += String(first ? "" : ",") + p; first = false; }
  j += "],\"outs\":[{\"id\":\"phone\",\"name\":\"This phone\"}";
  for (int i = 0; i < NSINKS; i++)
    if (SINKS[i].present()) j += ",{\"id\":\"" + String(SINKS[i].id) + "\",\"name\":\"" + jsonEsc(SINKS[i].name()) + "\"}";
  return j + "]}";
}
static bool freePin(int p) {
  if (p == blPin) return false;
  for (uint8_t f : FREE_PINS) if (f == p) return true;
  return false;
}
static void routes() {
  loadPrefs();
  server.addHandler(new PcmPut());
  server.on("/api/mus/outputs", HTTP_GET, [] { if (!need(P_READ)) return; server.send(200, "application/json", outputsJson()); });
  server.on("/api/mus/out", HTTP_POST, [] {             // which output plays
    if (!need(P_READ)) return;
    String e = start(server.arg("k"));
    server.send(e.length() ? 409 : 200, "text/plain", e.length() ? "The board's output: " + e : String(cur ? cur->name() : String("On this phone")));
  });
  server.on("/api/mus/vol", HTTP_POST, [] {
    if (!need(P_READ)) return;
    vol = constrain(server.arg("v").toInt(), 0, 100);
    server.send(200, "text/plain", "");
  });
  server.on("/api/mus/hw", HTTP_POST, [] {              // the I2S module's pins (master)
    if (!need(P_ADMIN)) return;
    int b = server.arg("b").toInt(), w = server.arg("w").toInt(), d = server.arg("d").toInt();
    bool off = b < 0 || w < 0 || d < 0;
    if (!off && (!freePin(b) || !freePin(w) || !freePin(d) || b == w || b == d || w == d)) { server.send(400, "text/plain", "Choose three different free pins"); return; }
    stop();
    pB = off ? -1 : b; pW = off ? -1 : w; pD = off ? -1 : d;
    i2sKind = server.arg("k") == "1" ? 1 : 0;
    prefs.begin("aud", false);
    prefs.putChar("b", pB); prefs.putChar("w", pW); prefs.putChar("d", pD); prefs.putUChar("k", i2sKind);
    prefs.end();
    server.send(200, "text/plain", off ? "No audio module" : "Saved: choose it as the output in the player");
  });
}

}  // namespace aud
