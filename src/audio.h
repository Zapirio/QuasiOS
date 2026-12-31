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
// The microphone: an I2S one (INMP441...) on the speaker's clock (BCLK and WS shared, one
// more pin for its data), set up in the same form. Only apps that ask for it use it
// (script apps with the "microphone" permission: proc_script.h /app/mic), and only while
// nothing plays on the speaker. Everything is off until the master sets it up: QuasiOS
// works the same on a board with no audio at all.
// Included by proc_nas.h (the NAS owns the outputs; they stop when it does) and by
// proc_script.h (the microphone).
#pragma once
#include <driver/i2s_std.h>
#include <initializer_list>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include "companion.h"   // a QuasiOS Companion: Bluetooth speakers (the "bt" output below)

namespace aud {

static const uint32_t RATE = 32000;          // what the phone sends: 16-bit stereo, 128 KB/s
static const size_t RINGMAX = 128 * 1024;    // ~1 s of music, for the Wi-Fi's hiccups
static const size_t RINGPS = 512 * 1024;     // ~4 s, on a board with PSRAM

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
static int8_t pI = -1;                       // DIN: the microphone's data (-1: no microphone)
static uint8_t i2sKind = 0;                  // 0 = speaker, 1 = headphone jack (only the name)
static i2s_chan_handle_t tx = nullptr;
static i2s_chan_handle_t rx = nullptr;     // the microphone (below)
static String defOut = "phone";             // Settings: where the sound comes out (phone, speaker, bt...)
static void loadPrefs() {
  prefs.begin("aud", true);
#if defined(AUDIO_I2S_BCLK)                  // a board with audio built in: its pins by default
  pB = prefs.getChar("b", AUDIO_I2S_BCLK); pW = prefs.getChar("w", AUDIO_I2S_WS); pD = prefs.getChar("d", AUDIO_I2S_DOUT);
#else
  pB = prefs.getChar("b", -1); pW = prefs.getChar("w", -1); pD = prefs.getChar("d", -1);
#endif
#if defined(AUDIO_I2S_DIN)
  pI = prefs.getChar("i", AUDIO_I2S_DIN);
#else
  pI = prefs.getChar("i", -1);
#endif
  i2sKind = prefs.getUChar("k", 0);
  defOut = prefs.getString("o", "phone");
  prefs.end();
}
static bool loaded = false;
static void ensurePrefs() { if (!loaded) { loadPrefs(); loaded = true; } }
static bool micPresent() { ensurePrefs(); return pB >= 0 && pW >= 0 && pI >= 0; }
static bool speakerPresent() { ensurePrefs(); return pB >= 0 && pW >= 0 && pD >= 0; }
static String i2sName() { return i2sKind ? "Headphone jack on the board" : "Speaker on the board"; }
static bool i2sPresent() { return pB >= 0 && pW >= 0 && pD >= 0; }
static int8_t txD = -1;                      // the data pin of the I2S output now (the speaker's, or the Companion's)
static bool i2sOpen(int8_t dout) {
  if (dout < 0) dout = pD;
  if (tx || !i2sPresent()) return !!tx;
  if (rx) return false;                      // the microphone has the clock pins now
  i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
  cc.dma_desc_num = 8;
  cc.dma_frame_num = 512;                    // ~130 ms in the DMA
  cc.auto_clear = true;                      // nothing to play: silence, not the last sound again
  if (i2s_new_channel(&cc, &tx, nullptr) != ESP_OK) { tx = nullptr; return false; }
  i2s_std_config_t sc;
  memset(&sc, 0, sizeof sc);
  sc.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(RATE);
  sc.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  sc.gpio_cfg.mclk = I2S_GPIO_UNUSED;
  sc.gpio_cfg.bclk = (gpio_num_t)pB;
  sc.gpio_cfg.ws = (gpio_num_t)pW;
  sc.gpio_cfg.dout = (gpio_num_t)dout;
  txD = dout;
  sc.gpio_cfg.din = I2S_GPIO_UNUSED;
  if (i2s_channel_init_std_mode(tx, &sc) != ESP_OK || i2s_channel_enable(tx) != ESP_OK) { i2s_del_channel(tx); tx = nullptr; return false; }
  return true;
}
static bool i2sBegin() { return i2sOpen(-1); }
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
  for (int8_t p : {pB, pW, pD, txD}) if (p >= 0) pinMode(p, INPUT);
  txD = -1;
}

// ---------------------------------------------------------------- the microphone
// 16 kHz mono, 16 bit: what speech recognisers want (Whisper). The INMP441 sends 24 bits
// in a 32-bit slot, left channel (its L/R pin to GND); a high-pass filter takes away its
// offset (large for a moment after it starts) and the samples get a fixed gain.
static const uint32_t MIC_RATE = 16000;
static float hpX = 0, hpY = 0;
static uint32_t micAt = 0;
static String micBegin() {                   // "" = listening
  if (rx) return "";
  if (!micPresent()) return "no microphone set up (Settings > Advanced settings > Board audio)";
  if (tx) return "the speaker is playing";
  i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
  cc.dma_desc_num = 4;
  cc.dma_frame_num = 512;
  if (i2s_new_channel(&cc, nullptr, &rx) != ESP_OK) { rx = nullptr; return "the microphone doesn't start"; }
  i2s_std_config_t sc;
  memset(&sc, 0, sizeof sc);
  sc.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(MIC_RATE);
  sc.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO);
  sc.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;
  sc.gpio_cfg.mclk = I2S_GPIO_UNUSED;
  sc.gpio_cfg.bclk = (gpio_num_t)pB;
  sc.gpio_cfg.ws = (gpio_num_t)pW;
  sc.gpio_cfg.dout = I2S_GPIO_UNUSED;
  sc.gpio_cfg.din = (gpio_num_t)pI;
  if (i2s_channel_init_std_mode(rx, &sc) != ESP_OK || i2s_channel_enable(rx) != ESP_OK) {
    i2s_del_channel(rx); rx = nullptr;
    return "the microphone doesn't start (check the pins)";
  }
  hpX = hpY = 0;
  micAt = millis();
  return "";
}
// Up to n samples (blocks up to ~100 ms). The first 300 ms are dropped: the mic settles.
static size_t micRead(int16_t *out, size_t n) {
  if (!rx) return 0;
  static int32_t raw[256];
  n = min(n, (size_t)256);
  size_t got = 0;
  do {                                       // while it settles: read and drop
    got = 0;
    if (i2s_channel_read(rx, raw, n * 4, &got, 100) != ESP_OK && !got) return 0;
  } while (millis() - micAt < 300);
  got /= 4;
  for (size_t i = 0; i < got; i++) {
    float x = (float)(raw[i] >> 8);          // the 24-bit sample
    hpY = x - hpX + 0.995f * hpY;
    hpX = x;
    int32_t v = (int32_t)(hpY / 64);         // x4 over plain 16 bits: speech near the mic peaks around half scale
    out[i] = (int16_t)constrain(v, -32768, 32767);
  }
  return got;
}
static void micEnd() {
  if (!rx) return;
  i2s_channel_disable(rx);
  i2s_del_channel(rx);
  rx = nullptr;
  for (int8_t p : {pB, pW, pI}) if (p >= 0) pinMode(p, INPUT);
}
// A WAV file of `secs` seconds from the microphone, sent as it is recorded (no RAM for it).
static void sendMicWav(WebServer &s, int secs) {
  String e = micBegin();
  if (e.length()) { s.send(409, "text/plain", "The board's microphone: " + e); return; }
  uint32_t data = (uint32_t)secs * MIC_RATE * 2;
  uint8_t h[44];
  auto u32 = [&](int o, uint32_t v) { h[o] = v; h[o + 1] = v >> 8; h[o + 2] = v >> 16; h[o + 3] = v >> 24; };
  auto u16 = [&](int o, uint16_t v) { h[o] = v; h[o + 1] = v >> 8; };
  memcpy(h, "RIFF", 4); u32(4, 36 + data); memcpy(h + 8, "WAVEfmt ", 8); u32(16, 16); u16(20, 1); u16(22, 1);
  u32(24, MIC_RATE); u32(28, MIC_RATE * 2); u16(32, 2); u16(34, 16); memcpy(h + 36, "data", 4); u32(40, data);
  s.setContentLength(44 + data);
  s.sendHeader("Cache-Control", "no-store");
  s.send(200, "audio/wav", "");
  s.sendContent((const char *)h, 44);
  static int16_t buf[256];
  uint32_t left = data;
  uint32_t t0 = millis();
  while (left && millis() - t0 < (uint32_t)secs * 1000 + 3000) {
    size_t n = micRead(buf, min((size_t)256, (size_t)(left / 2)));
    if (!n) continue;
    s.sendContent((const char *)buf, n * 2);
    left -= n * 2;
  }
  while (left) { size_t n = min((size_t)512, (size_t)left); memset(buf, 0, n); s.sendContent((const char *)buf, n); left -= n; }   // the length was promised
  micEnd();
}

#ifdef COMPANION_TX
// A Bluetooth speaker through the QuasiOS Companion: the sound goes out of the I2S pins (on
// COMPANION_I2S if the board has it: the board's speaker stays quiet; else on the speaker's
// DIN, and the speaker plays too), the Companion takes it from there to the Bluetooth speaker.
static String btSinkName() { return "Bluetooth: " + (cmp::btName.length() ? cmp::btName : String("speaker")); }
static bool btSinkPresent() { return i2sPresent() && cmp::btReady(); }
#ifdef COMPANION_I2S
// the Companion's own data pin: the speaker's DIN held low, so it stays quiet
// (asleep: woken first, with a pulse on that same pin, before the I2S takes it)
static bool btSinkBegin() {
  if (cmp::asleep) cmp::wake(true);
  if (!i2sOpen(COMPANION_I2S)) return false;
  if (pD >= 0) { pinMode(pD, OUTPUT); digitalWrite(pD, LOW); }
  cmp::audioStart(RATE);
  return true;
}
#else
static bool btSinkBegin() { if (!i2sBegin()) return false; cmp::audioStart(RATE); return true; }
#endif
static void btSinkEnd() {
  cmp::audioStop();
  i2sEnd();
#ifdef COMPANION_I2S
  pinMode(COMPANION_I2S, OUTPUT); digitalWrite(COMPANION_I2S, LOW);   // low: a floating pin could wake the Companion
#endif
}
#endif
static Sink SINKS[] = {
    {"i2s", i2sName, i2sPresent, i2sBegin, i2sWrite, i2sEnd},
#ifdef COMPANION_TX
    {"bt", btSinkName, btSinkPresent, btSinkBegin, i2sWrite, btSinkEnd},
#endif
    // {"bt",  ...}   on a board with Bluetooth Classic itself (the original ESP32): A2DP source here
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

// The ring is filled by the web server (the phone's PCM) or by the board's own radio (a task
// of its own, below), and emptied by tick(): one lock (recursive: stop() inside start()).
static SemaphoreHandle_t rlock = nullptr;
struct RingLock {
  RingLock() { if (!rlock) rlock = xSemaphoreCreateRecursiveMutex(); xSemaphoreTakeRecursive(rlock, portMAX_DELAY); }
  ~RingLock() { xSemaphoreGiveRecursive(rlock); }
};
static void stop() {
  RingLock l;
  if (cur) cur->end();
  cur = nullptr;
  free(ring); ring = nullptr;
  ringN = head = tail = fill = 0;
  primed = false;
}
static String start(const String &id) {     // "" = done
  RingLock l;
  stop();
  if (id == "phone" || !id.length()) return "";
  for (int i = 0; i < NSINKS; i++) {
    if (id != SINKS[i].id) continue;
    if (!SINKS[i].present()) return "not set up";
    if (psramFound()) { ring = (uint8_t *)heap_caps_malloc(RINGPS, MALLOC_CAP_SPIRAM); if (ring) ringN = RINGPS; }   // more cushion for the Wi-Fi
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
  RingLock l;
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
// The pump: ring -> output, in a task of its own (high priority), so the main loop's pauses
// (an e-ink refresh, a web page) don't starve the output: the ring's seconds are really used.
static void pump();
static TaskHandle_t pumpTask = nullptr;
static uint32_t underruns = 0;               // the ring ran dry while playing (a gap you hear)
static void pumpLoop(void *) {
  for (;;) {
    if (cur) pump();
    vTaskDelay(pdMS_TO_TICKS(cur ? 5 : 30));
  }
}
static void tick() {
  if (!pumpTask) xTaskCreatePinnedToCore(pumpLoop, "audpump", 3072, nullptr, 4, &pumpTask, portNUM_PROCESSORS - 1);   // the second core where there is one (not on the C6)
  if (!cur) return;
  RingLock l;
  if (cur && millis() - fedAt > 30000) stop();   // the phone (or the radio) went away: free the memory
}
// What is playing now, for the sound waves on the screen (sound.wave / sound.bars in the apps):
// 256 mono samples, one every 8 frames (4 kHz: 64 ms), taken as they go to the output.
static int16_t scope[256];
static volatile uint16_t scopeAt = 0;
static volatile uint32_t scopeMs = 0;
static uint8_t scopeDec = 0;
static void scopeFeed(const uint8_t *p, size_t n) {
  for (size_t i = 0; i + 3 < n; i += 4) {
    if (++scopeDec < 8) continue;
    scopeDec = 0;
    int16_t l = (int16_t)(p[i] | (p[i + 1] << 8)), r = (int16_t)(p[i + 2] | (p[i + 3] << 8));
    scope[scopeAt] = (int16_t)(((int32_t)l + r) / 2);
    scopeAt = (scopeAt + 1) & 255;
  }
  scopeMs = millis();
}
static bool scopeLive() { return cur && millis() - scopeMs < 500; }   // the board plays something right now
static void pump() {
  RingLock l;
  if (!cur) return;
  if (!primed) { if (fill >= min(ringN * 3 / 10, (size_t)RATE * 4 * 3 / 4)) primed = true; else return; }   // 30%, at most 0.75 s (the rest of the ring: for the Wi-Fi's hiccups)
  while (fill) {
    size_t chunk = min(fill, ringN - tail);
    size_t w = cur->write(ring + tail, min(chunk, (size_t)4096)) & ~(size_t)3;
    if (!w) break;
    scopeFeed(ring + tail, w);
    tail = (tail + w) % ringN;
    fill -= w;
  }
  if (!fill) { primed = false; underruns++; }   // ran dry: wait for a cushion again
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
  String j = "{\"rate\":" + String(RATE) + ",\"cur\":\"" + String(cur ? cur->id : "phone") + "\",\"def\":\"" + jsonEsc(defOut) + "\",\"vol\":" + String(vol) +
             ",\"i2s\":{\"b\":" + String(pB) + ",\"w\":" + String(pW) + ",\"d\":" + String(pD) + ",\"i\":" + String(pI) + ",\"k\":" + String(i2sKind) + "}";
#if defined(AUDIO_SUG_BCLK)
  j += ",\"sug\":{\"b\":" + String(AUDIO_SUG_BCLK) + ",\"w\":" + String(AUDIO_SUG_WS) + ",\"d\":" + String(AUDIO_SUG_DOUT) + ",\"i\":" + String(AUDIO_SUG_DIN) + "}";
#endif
  j += ",\"inonly\":[";
  bool first = true;
  for (uint8_t p : std::initializer_list<uint8_t> IN_ONLY_PINS) { j += String(first ? "" : ",") + p; first = false; }
  j += "],\"free\":[";
  first = true;
  for (uint8_t p : FREE_PINS) if (p != blPin) { j += String(first ? "" : ",") + p; first = false; }
  j += "],\"outs\":[{\"id\":\"phone\",\"name\":\"This phone\"}";
  for (int i = 0; i < NSINKS; i++)
    if (SINKS[i].present()) j += ",{\"id\":\"" + String(SINKS[i].id) + "\",\"name\":\"" + jsonEsc(SINKS[i].name()) + "\"}";
  return j + "]}";
}
// The output chosen in Settings > Sound, if it is there now (nullptr: the phone plays).
static Sink *defSink() {
  ensurePrefs();
  for (int i = 0; i < NSINKS; i++) if (defOut == SINKS[i].id) return SINKS[i].present() ? &SINKS[i] : nullptr;
  return nullptr;
}

// ---------------------------------------------------------------- the radio relay
// A page that plays an internet radio on the board's output: the phone decodes the stream
// and sends the board its sound (as Music does), but most radios don't let a page read the
// sound they send (no CORS). So, only while a board output is chosen, the board fetches the
// stream itself and passes it to the phone as it comes, with CORS. One at a time, in a task
// of its own (the web server goes on meanwhile); a new one, or relayStop(), ends the old one.
// Internet only: no address of this network (the board must not be a door into the LAN).
static volatile uint32_t relayGen = 0;
struct Relay { NetworkClient cli; String url; uint32_t gen; };
static bool publicHost(const String &url) {
  int a = url.indexOf("://"); if (a < 0) return false;
  a += 3;
  int b = a; while (b < (int)url.length() && url[b] != '/' && url[b] != ':' && url[b] != '?') b++;
  String h = url.substring(a, b); h.toLowerCase();
  if (!h.length() || h.endsWith(".local") || h == "localhost" || h.indexOf('.') < 0) return false;
  IPAddress ip;
  if (!WiFi.hostByName(h.c_str(), ip)) return false;
  uint8_t x = ip[0], y = ip[1];
  return !(x == 0 || x == 10 || x == 127 || (x == 169 && y == 254) || (x == 172 && y >= 16 && y < 32) || (x == 192 && y == 168) ||
           (x == 100 && y >= 64 && y < 128) || x >= 224);
}
static void relayTask(void *arg) {
  Relay *r = (Relay *)arg;
  HTTPClient h;
  NetworkClient plain;
  NetworkClientSecure *sec = nullptr;
  bool ok = false;
  String ct;
  if (r->url.startsWith("https://")) { sec = new (std::nothrow) NetworkClientSecure(); if (sec) { sec->useBuiltinCACertBundle(); ok = h.begin(*sec, r->url); } }
  else ok = h.begin(plain, r->url);
  if (ok) {
    h.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    h.setRedirectLimit(4);
    h.setUserAgent("QuasiOS");
    h.setTimeout(8000);
    const char *keys[] = {"Content-Type"};
    h.collectHeaders(keys, 1);
    int code = h.GET();
    ct = h.header("Content-Type");
    ok = code == 200 && (ct.startsWith("audio/") || ct.startsWith("application/ogg") || ct.startsWith("application/octet-stream"));
  }
  if (!ok) r->cli.print("HTTP/1.1 502 Bad Gateway\r\nAccess-Control-Allow-Origin: *\r\nContent-Type: text/plain\r\nConnection: close\r\n\r\nNot an audio stream");
  else {
    r->cli.print("HTTP/1.1 200 OK\r\nContent-Type: " + ct + "\r\nAccess-Control-Allow-Origin: *\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n");
    NetworkClient *up = h.getStreamPtr();
    static uint8_t buf[2048];
    uint32_t last = millis();
    while (r->gen == relayGen && r->cli.connected() && up && (up->connected() || up->available())) {
      int n = up->available();
      if (n <= 0) { if (millis() - last > 15000) break; vTaskDelay(pdMS_TO_TICKS(5)); continue; }
      n = up->read(buf, min(n, (int)sizeof buf));
      if (n <= 0) continue;
      last = millis();
      if (r->cli.write(buf, n) != (size_t)n) break;
    }
  }
  h.end();
  delete sec;
  r->cli.stop();
  delete r;
  vTaskDelete(nullptr);
}
static void relayStop() { relayGen++; }
// The page's GET: the stream of url, from the internet, through the board.
static void relayStart(WebServer &s, const String &url) {
  relayGen++;
  if (!(url.startsWith("http://") || url.startsWith("https://")) || !publicHost(url)) { s.sendHeader("Access-Control-Allow-Origin", "*"); s.send(400, "text/plain", "Not a radio on the internet"); return; }
  if (ESP.getFreeHeap() < 70000) { s.sendHeader("Access-Control-Allow-Origin", "*"); s.send(503, "text/plain", "Not enough memory on the board"); return; }
  Relay *r = new (std::nothrow) Relay{s.client(), url, relayGen};   // a copy of the client: the socket stays open with it
  if (!r || xTaskCreate(relayTask, "radio", 8192, r, 1, nullptr) != pdPASS) { delete r; s.send(503, "text/plain", "The board is busy"); }
}

#ifdef BOARD_RADIO
// ---------------------------------------------------------------- the board's own radio (MP3)
// A board with room for it (BOARD_RADIO in board.h: the ESP32-S3) decodes an internet radio
// itself (minimp3, lib/minimp3: CC0): the phone only says which one, the Wi-Fi carries the
// radio's ~128 kbit/s and not the decoded sound, and it goes on with the phone's screen off.
// MP3 (minimp3) and AAC / HE-AAC in ADTS (Helix, lib/helix_aac): another format (Ogg, HLS)
// says so, and the page falls back to the relay above.
// One radio at a time, in a task of its own; its state for the page: radioState().
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"
#include "aacdec.h"                           // Helix AAC (lib/helix_aac: RPSL), HE-AAC too
static volatile uint32_t radioGen = 0;
static volatile uint8_t radioSt = 0;          // 0 off, 1 tuning, 2 playing, 3 error
static String radioErr, radioUrl;
static uint32_t radioHz = 0, radioKbps = 0;
static const char *radioCodec = "";
static volatile uint32_t radioBytes = 0, radioFrames = 0, radioDecUs = 0, radioWaitMs = 0;   // for "audio state"
struct Radio { String url; uint32_t gen; };
static void radioTask(void *arg) {
  Radio *r = (Radio *)arg;
  auto alive = [&] { return r->gen == radioGen; };
  HTTPClient h;
  NetworkClient plain;
  NetworkClientSecure *sec = nullptr;
  String err;
  bool ok, aac = false;
  HAACDecoder hd = nullptr;
  if (r->url.startsWith("https://")) { sec = new (std::nothrow) NetworkClientSecure(); ok = sec; if (sec) { sec->useBuiltinCACertBundle(); ok = h.begin(*sec, r->url); } }
  else ok = h.begin(plain, r->url);
  uint8_t *in = nullptr;
  mp3dec_t *dec = nullptr;
  int16_t *pcm = nullptr, *out = nullptr;
  if (!ok) err = "can't open it";
  else {
    h.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    h.setRedirectLimit(4);
    h.setUserAgent("QuasiOS");
    h.setTimeout(8000);
    const char *keys[] = {"Content-Type"};
    h.collectHeaders(keys, 1);
    int code = h.GET();
    String ct = h.header("Content-Type");
    ct.toLowerCase();
    if (code != 200) err = "the radio answered " + String(code);
    else if (ct.startsWith("audio/aac") || ct.startsWith("audio/x-aac")) aac = true;   // also aacp (HE-AAC)
    else if (!(ct.startsWith("audio/mpeg") || ct.startsWith("audio/mp3") || ct.startsWith("audio/x-mpeg") || ct.startsWith("application/octet-stream")))
      err = "format:" + ct;                        // neither: the page plays it the other way
  }
  const size_t INN = 16384;
  const int OUTN = 3072;
  if (!err.length()) {
    in = (uint8_t *)heap_caps_malloc(INN, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!in) in = (uint8_t *)malloc(INN);
    radioCodec = aac ? "aac" : "mp3";
    if (aac) hd = AACInitDecoder();
    else dec = (mp3dec_t *)malloc(sizeof(mp3dec_t));
    pcm = (int16_t *)malloc(aac ? AAC_MAX_NSAMPS * 2 * AAC_MAX_NCHANS * 2 : MINIMP3_MAX_SAMPLES_PER_FRAME * 2);   // HE-AAC: 2048 a channel
    out = (int16_t *)malloc(OUTN * 2 * 2);         // up to OUTN stereo frames at RATE
    if (!in || !(aac ? (void *)hd : (void *)dec) || !pcm || !out) err = "not enough memory";
  }
  if (!err.length()) {
    if (dec) mp3dec_init(dec);
    bool synced = false;                            // AAC: on an ADTS header
    NetworkClient *up = h.getStreamPtr();
    size_t have = 0;
    uint32_t last = millis();
    uint64_t pos = 0;                               // resampling: where we are in the input, 32.32 fixed point
    int16_t pL = 0, pR = 0;                         // the last input frame of the frame before
    bool first = true;
    while (alive() && up && (up->connected() || up->available())) {
      int a = up->available();
      if (a > 0 && have < INN) {
        int got = up->read(in + have, min((size_t)a, INN - have));
        if (got > 0) { have += got; last = millis(); radioBytes += got; }
      } else if (a <= 0) {
        if (millis() - last > 15000) { err = "the radio stopped sending"; break; }
        if (have < 2048) { vTaskDelay(pdMS_TO_TICKS(5)); continue; }
      }
      int ns = 0, ch = 1, hz = 0, kbps = 0;        // a frame: samples a channel, channels, rate
      size_t used = 0;
      bool more = false;                            // it needs more bytes
      uint32_t t0 = micros();
      if (aac) {
        if (!synced) {
          int o = AACFindSyncWord(in, have);
          if (o < 0) { if (have > 1) { in[0] = in[have - 1]; have = 1; } continue; }
          if (o) { memmove(in, in + o, have - o); have -= o; }
          synced = true;
        }
        unsigned char *p = in;
        int left = have;
        int e = AACDecode(hd, &p, &left, pcm);
        used = have - left;
        if (e == ERR_AAC_INDATA_UNDERFLOW) { used = 0; more = true; }
        else if (e) { synced = false; if (!used) used = 1; }   // a bad frame: look for the next header
        else {
          AACFrameInfo fi;
          AACGetLastFrameInfo(hd, &fi);
          ch = fi.nChans > 0 ? fi.nChans : 1; hz = fi.sampRateOut; ns = fi.outputSamps / ch; kbps = fi.bitRate / 1000;
        }
      } else {
        mp3dec_frame_info_t fi;
        ns = mp3dec_decode_frame(dec, in, have, pcm, &fi);
        used = fi.frame_bytes; ch = fi.channels > 0 ? fi.channels : 1; hz = fi.hz; kbps = fi.bitrate_kbps;
        if (!used) more = true;
      }
      radioDecUs += micros() - t0;
      if (ns > 0) radioFrames++;
      if (used) { memmove(in, in + used, have - used); have -= used; }
      else if (more && have == INN) { have = 0; synced = false; continue; }   // nothing in a whole buffer
      else if (more) { vTaskDelay(pdMS_TO_TICKS(2)); continue; }
      if (ns <= 0 || hz <= 0) continue;
      if (first) { radioHz = hz; radioKbps = kbps; radioSt = 2; first = false; }
      // linear resampling from fi.hz to RATE, mono -> stereo
      uint64_t step = ((uint64_t)hz << 32) / RATE;
      int no = 0;
      while ((pos >> 32) < (uint64_t)ns) {
        uint32_t i = pos >> 32;
        int32_t f = (pos >> 16) & 0xFFFF;
        int16_t aL = i ? pcm[(i - 1) * ch] : pL, aR = i ? pcm[(i - 1) * ch + ch - 1] : pR;
        int16_t bL = pcm[i * ch], bR = pcm[i * ch + ch - 1];
        out[2 * no] = aL + (((int32_t)(bL - aL) * f) >> 16);
        out[2 * no + 1] = aR + (((int32_t)(bR - aR) * f) >> 16);
        no++;
        pos += step;
        if (no == OUTN) break;
      }
      pos -= (uint64_t)ns << 32;
      pL = pcm[(ns - 1) * ch]; pR = pcm[(ns - 1) * ch + ch - 1];
      size_t bytes = no * 4, done = 0;
      while (done < bytes && alive()) {             // the ring full: wait for it (the radio waits too)
        done += feed((const uint8_t *)out + done, bytes - done);
        if (done < bytes) { vTaskDelay(pdMS_TO_TICKS(10)); radioWaitMs += 10; }
        if (!cur) { err = "the output stopped"; break; }
      }
      if (err.length()) break;
    }
    if (!err.length() && alive()) err = "the radio closed the connection";
  }
  h.end();
  delete sec;
  free(in); free(dec); free(pcm); free(out);
  if (hd) AACFreeDecoder(hd);
  if (alive()) { radioErr = err; radioSt = 3; }
  delete r;
  vTaskDelete(nullptr);
}
static void radioStop() { radioGen++; radioSt = 0; radioErr = ""; }
// Plays url on the output of Settings > Sound. "" = it is tuning (radioState() then).
static String radioPlay(const String &url) {
  radioStop();
  Sink *k = defSink();
  if (!k) return "the phone plays";
  if (!(url.startsWith("http://") || url.startsWith("https://")) || !publicHost(url)) return "not a radio on the internet";
  if (ESP.getFreeHeap() < 90000) return "not enough memory on the board";
  if (cur != k) { String e = start(k->id); if (e.length()) return e; }
  fedAt = millis();
  Radio *r = new (std::nothrow) Radio{url, radioGen};
  radioSt = 1; radioUrl = url; radioHz = radioKbps = 0;
  radioBytes = radioFrames = radioDecUs = radioWaitMs = 0; underruns = 0;
  // the decoder's scratch is on the stack (~16 KB): a big one
  if (!r || xTaskCreatePinnedToCore(radioTask, "radio", 28 * 1024, r, 2, nullptr, 0) != pdPASS) { delete r; radioSt = 0; return "the board is busy"; }
  return "";
}
static String radioState() {
  static const char *S[] = {"off", "tuning", "playing", "error"};
  return String("{\"st\":\"") + S[radioSt & 3] + "\",\"err\":\"" + jsonEsc(radioErr) + "\",\"hz\":" + radioHz + ",\"kbps\":" + radioKbps +
         ",\"codec\":\"" + radioCodec + "\",\"bytes\":" + radioBytes + ",\"frames\":" + radioFrames + ",\"dec_us\":" + radioDecUs + ",\"waited_ms\":" + radioWaitMs +
         ",\"fill_ms\":" + (uint32_t)(fill / 4 * 1000 / RATE) + ",\"ring_ms\":" + (uint32_t)(ringN / 4 * 1000 / RATE) + ",\"underruns\":" + underruns +
         ",\"out\":\"" + (cur ? cur->id : "none") + "\",\"heap\":" + ESP.getFreeHeap() + "}";
}
#else
static void radioStop() {}
#endif

static bool freePin(int p) {
  if (p == blPin) return false;
  for (uint8_t f : FREE_PINS) if (f == p) return true;
  return false;
}
static bool micPin(int p) {                  // the mic's data: a free pin, or one that can only read
  for (uint8_t f : std::initializer_list<uint8_t> IN_ONLY_PINS) if (f == p) return true;
  return freePin(p);
}
// Sets the pins of the I2S module(s) (-1 = none) and keeps them; false if they can't be used.
// msg: what to tell the user either way.
static bool hwSet(int b, int w, int d, int i, uint8_t kind, String &msg) {
  if (d < 0) d = -1;
  if (i < 0) i = -1;
  bool off = b < 0 || w < 0 || (d < 0 && i < 0);
  if (!off && (!freePin(b) || !freePin(w) || (d >= 0 && !freePin(d)) || (i >= 0 && !micPin(i)) || b == w || b == d || w == d ||
               (i >= 0 && (i == b || i == w || i == d)))) { msg = "Choose different free pins"; return false; }
  stop();
  micEnd();
  pB = off ? -1 : b; pW = off ? -1 : w; pD = off ? -1 : d; pI = off ? -1 : i;
  i2sKind = kind;
  prefs.begin("aud", false);
  prefs.putChar("b", pB); prefs.putChar("w", pW); prefs.putChar("d", pD); prefs.putChar("i", pI); prefs.putUChar("k", i2sKind);
  prefs.end();
  loaded = true;
  msg = off ? "No audio module" : pD >= 0 && pI >= 0 ? "Saved: the speaker is an output (Settings > Sound), the microphone is for the apps that ask for it"
      : pD >= 0 ? "Saved: choose it in Settings > Sound" : "Saved: the microphone is for the apps that ask for it";
  return true;
}
// The pins of the I2S module(s), from Settings (master).
static void hwSave() {
  if (!need(P_ADMIN)) return;
  ensurePrefs();
  int i = server.hasArg("i") ? server.arg("i").toInt() : pI;
  String m;
  bool ok = hwSet(server.arg("b").toInt(), server.arg("w").toInt(), server.arg("d").toInt(), i, server.arg("k") == "1" ? 1 : 0, m);
  server.send(ok ? 200 : 400, "text/plain", m);
}
// The console's "audio": shows the pins, or sets them (sug = the board's suggested ones, off = none).
static void console(Print &out, const std::vector<String> &a) {
  ensurePrefs();
  String m;
  if (a.size() == 2 && a[1] == "off") { hwSet(-1, -1, -1, -1, i2sKind, m); out.println(m); }
#ifdef AUDIO_SUG_BCLK
  else if (a.size() == 2 && a[1] == "sug") { hwSet(AUDIO_SUG_BCLK, AUDIO_SUG_WS, AUDIO_SUG_DOUT, AUDIO_SUG_DIN, i2sKind, m); out.println(m); }
#endif
#ifdef BOARD_RADIO
  else if (a.size() == 3 && a[1] == "radio") {   // an MP3 radio on the output of Settings > Sound
    String e = a[2] == "off" ? (radioStop(), stop(), String("")) : radioPlay(a[2]);
    out.println(e.length() ? "audio: " + e : a[2] == "off" ? String("audio: radio off") : "audio: tuning (audio radio state)");
    return;
  }
  else if (a.size() == 2 && a[1] == "state") { out.printf("%s  (uptime %lu s)\n", radioState().c_str(), millis() / 1000); return; }
#endif
  else if (a.size() >= 2 && a[1] == "test") {   // a 440 Hz tone for 4 s on an output (default: Settings > Sound)
    String id = a.size() > 2 ? a[2] : defOut;
    String e = start(id);
    if (e.length()) { out.println("audio: " + id + ": " + e); return; }
    static int16_t b[512];
    uint32_t ph = 0, t0 = millis();
    while (millis() - t0 < 4000) {
      for (int i = 0; i < 256; i++, ph++) b[2 * i] = b[2 * i + 1] = (int16_t)(sinf(2 * PI * 440 * ph / RATE) * 8000);
      size_t done = 0;
      while (done < sizeof b && millis() - t0 < 6000) { done += feed((uint8_t *)b + done, sizeof b - done); tick(); if (done < sizeof b) delay(2); }
    }
    while (fill && millis() - t0 < 9000) { tick(); delay(5); }
    stop();
    out.println("audio: played a 440 Hz tone on " + id);
    return;
  }
  else if (a.size() == 5) { hwSet(a[1].toInt(), a[2].toInt(), a[3].toInt(), a[4].toInt(), i2sKind, m); out.println(m); }
  else if (a.size() > 1) out.println("audio [sug | off | <bclk> <lrc> <din> <mic> | test [i2s|bt]]   (-1 = none)");
  out.printf("audio: BCLK %d  LRC %d  speaker DIN %d  microphone %d  (speaker %s, microphone %s)\n", pB, pW, pD, pI,
             speakerPresent() ? "on" : "off", micPresent() ? "on" : "off");
}
// Settings > Board audio: there whether Music is on or not (it is only one of the users).
static void sysRoutes() {
  server.on("/os/audio", HTTP_GET, [] { if (!need(P_ADMIN)) return; ensurePrefs(); server.send(200, "application/json", outputsJson()); });
  server.on("/os/audio", HTTP_POST, hwSave);
  server.on("/os/audio/out", HTTP_POST, [] {           // where the sound comes out, for every app
    if (!need(P_ADMIN)) return;
    ensurePrefs();
    String k = server.arg("k");
    bool ok = k == "phone";
    for (int i = 0; i < NSINKS && !ok; i++) ok = k == SINKS[i].id;
    if (!ok) { server.send(400, "text/plain", "No such output"); return; }
    defOut = k;
    prefs.begin("aud", false); prefs.putString("o", defOut); prefs.end();
    server.send(200, "text/plain", "Saved: the sound comes out " + String(k == "phone" ? "of the phone" : "of the board"));
  });
}
static void routes() {
  loadPrefs();
  loaded = true;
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
}

}  // namespace aud
