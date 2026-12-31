// QuasiOS Companion: firmware for a classic ESP32 (ESP32-D0WD: ESP-WROOM-32, ESP-32D,
// DevKit HW-394...) wired to a board running QuasiOS. It gives QuasiOS what its own
// chip lacks or has too little of:
//   - Bluetooth Classic audio: QuasiOS plays on its I2S pins (speaker on the board) and
//     the Companion listens to the same wires and sends the sound to a Bluetooth
//     speaker or headphones (A2DP). The ESP32-S3, C6, P4 have no Bluetooth Classic.
//   - two more cores for script apps: QuasiOS sends a piece of Lua with its input and
//     gets the result back (the app's code keeps running meanwhile).
//
// Wiring (Companion pin <- main board; e.g. the ESP32-S3 DevKit of src/board.h):
//   GPIO16 (RX2) <- the main board's TX for the Companion (S3: 15)
//   GPIO17 (TX2) -> the main board's RX for the Companion (S3: 16)
//   GPIO26       <- I2S BCLK (S3: 4, shared with the amplifier and the microphone)
//   GPIO25       <- I2S LRC / WS (S3: 5)
//   GPIO35       <- I2S data out for it (S3: 14, COMPANION_I2S; without one, the amplifier's DIN)
//   VIN <- 5V, GND <- GND (one GND for both boards)
// Protocol: src/companion_proto.h. Build and flash: pio run -e companion -t upload
// Its USB port is a console too (115200): type "help".
#include <Arduino.h>
#include <Preferences.h>
#include <driver/i2s_std.h>
#include <esp_bt.h>
#include <esp_bt_main.h>
#include <esp_bt_device.h>
#include <esp_gap_bt_api.h>
#include <esp_a2dp_api.h>
#include <esp_avrc_api.h>
#include <vector>
#include <esp_sleep.h>
#include <driver/gpio.h>
#include <driver/uart.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "../companion_proto.h"

static const char *FW_NAME = "QuasiOS Companion";
static const char *FW_VER = "1.0.0";
static const int PIN_RX = 16, PIN_TX = 17;                    // the link to the main board
static const int PIN_BCLK = 26, PIN_WS = 25, PIN_DIN = 35;    // its I2S (we only listen)
static const int PIN_LED = 2;            // the blue LED of most ESP32 DevKits: Bluetooth's state, below

// The Arduino core frees the Bluetooth controller's memory at boot unless a sketch says it uses it.
extern "C" bool btInUse(void) { return true; }

static Preferences prefs;
static HardwareSerial &host = Serial2;
static SemaphoreHandle_t txLock;

// ---------------------------------------------------------------- the link
static void send(uint8_t type, uint16_t id, const void *p, size_t n) {
  if (n > cmpp::MAXPAY) n = cmpp::MAXPAY;
  uint8_t h[6] = {cmpp::SOF, type, (uint8_t)(id & 255), (uint8_t)(id >> 8), (uint8_t)(n & 255), (uint8_t)(n >> 8)};
  uint8_t c = 0;
  for (int i = 1; i < 6; i++) c = cmpp::crc8(c, h[i]);
  for (size_t i = 0; i < n; i++) c = cmpp::crc8(c, ((const uint8_t *)p)[i]);
  xSemaphoreTake(txLock, portMAX_DELAY);       // the header, the payload where it is, the CRC: no copy
  host.write(h, 6);
  if (n) host.write((const uint8_t *)p, n);
  host.write(c);
  xSemaphoreGive(txLock);
}
static void sendStr(uint8_t type, uint16_t id, const String &s) { send(type, id, s.c_str(), s.length()); }
static void say(const String &s, uint16_t id = 0) {          // to the USB console and to the main board
  Serial.println(id ? "job " + String(id) + ": " + s : s);
  sendStr(cmpp::R_LOG, id, s.substring(0, 1024));
}

static String hex6(const uint8_t *b) { char t[18]; snprintf(t, sizeof t, "%02x:%02x:%02x:%02x:%02x:%02x", b[0], b[1], b[2], b[3], b[4], b[5]); return t; }
static bool parseMac(const String &s, uint8_t *m) {
  unsigned v[6];
  if (sscanf(s.c_str(), "%x:%x:%x:%x:%x:%x", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) return false;
  for (int i = 0; i < 6; i++) m[i] = v[i];
  return true;
}

// ---------------------------------------------------------------- Bluetooth
static volatile uint8_t btState = cmpp::BT_IDLE;
static uint8_t peer[6]; static bool havePeer = false; static String peerName;   // the speaker we keep (NVS)
static String wantName;                // connect to the first device with this name the scan finds
static bool scanning = false, wantAudio = false, mediaOn = false;
static volatile bool toneOn = false;           // the console's test beep
static uint32_t retryAt = 0;
static bool btOn = false;                // Bluetooth started
// Deep sleep while nothing needs us, if the main board can wake us (its HELLO says wake=1)
static bool canSleep = false;
static uint32_t busyAt = 0;              // the last time something needed us
static const uint32_t IDLE_SLEEP = 30000, CONNECTED_SLEEP = 60000, CONSOLE_AWAKE = 300000;
static uint32_t consoleAt = 0;
static void btUp(); static void btDown();

static void sendState() {
  uint8_t b[7 + 64];
  b[0] = btState;
  memcpy(b + 1, peer, 6);
  size_t n = min((size_t)64, (size_t)peerName.length());
  memcpy(b + 7, peerName.c_str(), n);
  send(cmpp::R_BT, 0, b, 7 + n);
}
static void setState(uint8_t s) {
  if (btState == s) return;
  btState = s;
  static const char *N[] = {"idle", "connecting", "connected", "playing"};
  say(String("bt: ") + N[s] + (havePeer ? " (" + peerName + ")" : ""));
  sendState();
}
static void keepPeer(const uint8_t *m, const String &name) {
  memcpy(peer, m, 6); havePeer = true;
  if (name.length()) peerName = name;
  prefs.putBytes("mac", peer, 6);
  prefs.putString("name", peerName);
}
static String eirName(uint8_t *eir) {
  uint8_t len = 0;
  uint8_t *p = esp_bt_gap_resolve_eir_data(eir, ESP_BT_EIR_TYPE_CMPL_LOCAL_NAME, &len);
  if (!p) p = esp_bt_gap_resolve_eir_data(eir, ESP_BT_EIR_TYPE_SHORT_LOCAL_NAME, &len);
  String s;
  if (p) for (int i = 0; i < len; i++) s += (char)p[i];
  return s;
}
static void connectTo(const uint8_t *m) {
  setState(cmpp::BT_CONNECTING);
  retryAt = millis();
  esp_a2d_source_connect((uint8_t *)m);
}
static void startScan(int secs) {
  if (scanning) return;
  scanning = true;
  int units = constrain((int)(secs / 1.28f + 0.5f), 1, 48);   // the inquiry counts in 1.28 s
  esp_bt_gap_start_discovery(ESP_BT_INQ_MODE_GENERAL_INQUIRY, units, 0);
}
// a device seen more than once in one scan is reported once
static std::vector<uint64_t> seen;
static void gapCb(esp_bt_gap_cb_event_t ev, esp_bt_gap_cb_param_t *p) {
  switch (ev) {
    case ESP_BT_GAP_DISC_RES_EVT: {
      String name; int rssi = -127; uint32_t cod = 0;
      for (int i = 0; i < p->disc_res.num_prop; i++) {
        esp_bt_gap_dev_prop_t &pr = p->disc_res.prop[i];
        if (pr.type == ESP_BT_GAP_DEV_PROP_EIR && !name.length()) name = eirName((uint8_t *)pr.val);
        else if (pr.type == ESP_BT_GAP_DEV_PROP_BDNAME && !name.length()) { name = ""; for (int k = 0; k < pr.len && ((char *)pr.val)[k]; k++) name += ((char *)pr.val)[k]; }
        else if (pr.type == ESP_BT_GAP_DEV_PROP_RSSI) rssi = *(int8_t *)pr.val;
        else if (pr.type == ESP_BT_GAP_DEV_PROP_COD) cod = *(uint32_t *)pr.val;
      }
      uint64_t key = 0;
      for (int i = 0; i < 6; i++) key = key << 8 | p->disc_res.bda[i];
      bool dup = false;
      for (uint64_t k : seen) if (k == key) dup = true;
      if (dup && !name.length()) break;
      if (!dup) seen.push_back(key);
      // an audio device: the "rendering" or "audio" service bits, or the audio/video major class
      bool audio = (cod & (1UL << 18)) || (cod & (1UL << 21)) || ((cod >> 8) & 0x1f) == 4;
      uint8_t b[8 + 64];
      b[0] = (uint8_t)(int8_t)rssi; b[1] = audio; memcpy(b + 2, p->disc_res.bda, 6);
      size_t n = min((size_t)64, (size_t)name.length());
      memcpy(b + 8, name.c_str(), n);
      if (!dup) {
        send(cmpp::R_FOUND, 0, b, 8 + n);
        Serial.printf("bt: found %s rssi %d%s '%s'\n", hex6(p->disc_res.bda).c_str(), rssi, audio ? " audio" : "", name.c_str());
      }
      if (wantName.length() && name.equalsIgnoreCase(wantName) && btState == cmpp::BT_IDLE) {
        wantName = "";
        keepPeer(p->disc_res.bda, name);
        esp_bt_gap_cancel_discovery();
        connectTo(peer);
      }
      break;
    }
    case ESP_BT_GAP_DISC_STATE_CHANGED_EVT:
      if (p->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STOPPED && scanning) {
        scanning = false;
        seen.clear();
        send(cmpp::R_SCANNED, 0, nullptr, 0);
        if (wantName.length()) { say("bt: no device called '" + wantName + "' nearby"); wantName = ""; }
      }
      break;
    case ESP_BT_GAP_AUTH_CMPL_EVT:
      if (p->auth_cmpl.stat == ESP_BT_STATUS_SUCCESS) {
        String n = (const char *)p->auth_cmpl.device_name;
        if (havePeer && !memcmp(peer, p->auth_cmpl.bda, 6) && n.length() && !peerName.length()) keepPeer(peer, n);
      } else say("bt: pairing failed (" + String((int)p->auth_cmpl.stat) + ")");
      break;
    case ESP_BT_GAP_PIN_REQ_EVT: {                // old devices: the usual PIN
      esp_bt_pin_code_t pin = {'0', '0', '0', '0'};
      esp_bt_gap_pin_reply(p->pin_req.bda, true, 4, pin);
      break;
    }
    case ESP_BT_GAP_CFM_REQ_EVT: esp_bt_gap_ssp_confirm_reply(p->cfm_req.bda, true); break;
    default: break;
  }
}
static void a2dCb(esp_a2d_cb_event_t ev, esp_a2d_cb_param_t *p) {
  switch (ev) {
    case ESP_A2D_CONNECTION_STATE_EVT:
      if (p->conn_stat.state == ESP_A2D_CONNECTION_STATE_CONNECTED) {
        if (!havePeer || memcmp(peer, p->conn_stat.remote_bda, 6)) keepPeer(p->conn_stat.remote_bda, "");
        mediaOn = false;
        setState(cmpp::BT_CONNECTED);
        if (wantAudio || toneOn) esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY);
      } else if (p->conn_stat.state == ESP_A2D_CONNECTION_STATE_DISCONNECTED) {
        say("bt: disconnected (reason " + String((int)p->conn_stat.disc_rsn) + ")");
        mediaOn = false;
        retryAt = millis();
        setState(cmpp::BT_IDLE);
      }
      break;
    case ESP_A2D_MEDIA_CTRL_ACK_EVT:
      if (p->media_ctrl_stat.status != ESP_A2D_MEDIA_CTRL_ACK_SUCCESS) { say("bt: media cmd " + String((int)p->media_ctrl_stat.cmd) + " refused"); break; }
      if (p->media_ctrl_stat.cmd == ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY) esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_START);
      else if (p->media_ctrl_stat.cmd == ESP_A2D_MEDIA_CTRL_START) { mediaOn = true; setState(cmpp::BT_PLAYING); }
      else if (p->media_ctrl_stat.cmd == ESP_A2D_MEDIA_CTRL_SUSPEND) { mediaOn = false; if (btState == cmpp::BT_PLAYING) setState(cmpp::BT_CONNECTED); }
      break;
    default: break;
  }
}
static void forget() {
  if (havePeer) esp_bt_gap_remove_bond_device(peer);
  if (btState != cmpp::BT_IDLE) esp_a2d_source_disconnect(peer);
  havePeer = false; peerName = ""; memset(peer, 0, 6);
  prefs.remove("mac"); prefs.remove("name");
  say("bt: forgot the speaker");
  sendState();
}

// ---------------------------------------------------------------- audio: I2S in -> A2DP out
// The main board is the I2S clock master; we read its data line as a slave (16-bit stereo,
// at its rate) into a ring, and the A2DP callback takes it out at 44.1 kHz, resampled. The
// two clocks drift a little: the resampler runs a hair faster or slower to keep the ring
// half full.
static const int RING = 4096;                    // stereo frames (~0.13 s at 32 kHz)
static int16_t ring[RING * 2];
static volatile uint32_t rHead = 0, rTail = 0;   // frames written / read (only grow)
static i2s_chan_handle_t rx = nullptr;
static volatile uint32_t inRate = 32000;

static TaskHandle_t i2sTask = nullptr;

static void i2sStop() {
  if (!rx) return;
  i2s_channel_disable(rx);
  i2s_del_channel(rx);
  rx = nullptr;
}
static bool i2sStart(uint32_t rate) {
  i2sStop();
  inRate = rate;
  i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_SLAVE);
  cc.dma_desc_num = 6;
  cc.dma_frame_num = 256;
  if (i2s_new_channel(&cc, nullptr, &rx) != ESP_OK) { rx = nullptr; return false; }
  i2s_std_config_t sc;
  memset(&sc, 0, sizeof sc);
  sc.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(rate);
  sc.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  sc.gpio_cfg.mclk = I2S_GPIO_UNUSED;
  sc.gpio_cfg.bclk = (gpio_num_t)PIN_BCLK;
  sc.gpio_cfg.ws = (gpio_num_t)PIN_WS;
  sc.gpio_cfg.dout = I2S_GPIO_UNUSED;
  sc.gpio_cfg.din = (gpio_num_t)PIN_DIN;
  if (i2s_channel_init_std_mode(rx, &sc) != ESP_OK || i2s_channel_enable(rx) != ESP_OK) { i2s_del_channel(rx); rx = nullptr; return false; }
  rHead = rTail = 0;
  return true;
}
static void i2sLoop(void *) {
  static int16_t buf[512];
  for (;;) {
    if (!rx) { vTaskDelay(20); continue; }
    size_t got = 0;
    if (i2s_channel_read(rx, buf, sizeof buf, &got, 50) != ESP_OK && !got) continue;
    size_t frames = got / 4;
    for (size_t i = 0; i < frames; i++) {
      if (rHead - rTail >= RING) break;          // full: the speaker is slower, drop the rest
      uint32_t k = rHead % RING;
      ring[2 * k] = buf[2 * i]; ring[2 * k + 1] = buf[2 * i + 1];
      rHead = rHead + 1;
    }
  }
}
// The A2DP source asks for 44.1 kHz, 16-bit stereo
static float frac = 0;
static int16_t aL = 0, aR = 0, bL = 0, bR = 0;   // the two input frames we are between
static bool primed = false;
static uint32_t toneN = 0;
static int32_t dataCb(uint8_t *data, int32_t len) {
  if (!data || len <= 0) return 0;
  int16_t *o = (int16_t *)data;
  int n = len / 4;
  if (toneOn) {                                   // the console's test: a beep a second
    for (int i = 0; i < n; i++, toneN++) {
      uint32_t ms = toneN / 44;
      int16_t v = (ms % 1000) < 300 ? (int16_t)(sinf(2 * PI * ((ms / 1000) % 2 ? 880 : 440) * toneN / 44100.f) * 8000) : 0;
      o[2 * i] = o[2 * i + 1] = v;
    }
    return len;
  }
  uint32_t fill = rHead - rTail;
  if (!rx || (!primed && fill < RING / 2)) { memset(data, 0, len); return len; }
  primed = true;
  // the drift correction: up to +-0.5% speed, by how far the ring is from half full
  float err = ((float)fill - RING / 2) / (RING / 2);
  float step = inRate / 44100.f * (1.f + 0.005f * constrain(err, -1.f, 1.f));
  for (int i = 0; i < n; i++) {
    while (frac >= 1.f) {
      frac -= 1.f;
      aL = bL; aR = bR;
      if (rHead == rTail) { primed = false; bL = bR = 0; continue; }   // ran dry: silence, then wait for a cushion
      uint32_t k = rTail % RING;
      bL = ring[2 * k]; bR = ring[2 * k + 1];
      rTail = rTail + 1;
    }
    o[2 * i] = aL + (int16_t)((bL - aL) * frac);
    o[2 * i + 1] = aR + (int16_t)((bR - aR) * frac);
    frac += step;
  }
  return len;
}
static void audioStart(uint32_t rate) {
  wantAudio = true;
  if (havePeer && btState == cmpp::BT_IDLE && !scanning) connectTo(peer);   // woken for it: the speaker now
  primed = false; frac = 0;
  if (!i2sStart(rate)) { say("audio: the I2S input doesn't start"); return; }
  if (btState == cmpp::BT_CONNECTED && !mediaOn) esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY);
}
static void audioStop() {
  wantAudio = false;
  i2sStop();
  if (mediaOn && !toneOn) esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_SUSPEND);
}

// ---------------------------------------------------------------- JSON <-> Lua (jobs' input and result)
static void jsonOut(lua_State *l, int i, String &o, int depth) {
  i = lua_absindex(l, i);
  if (depth > 32) luaL_error(l, "the result is nested too deep");
  switch (lua_type(l, i)) {
    case LUA_TNIL: o += "null"; break;
    case LUA_TBOOLEAN: o += lua_toboolean(l, i) ? "true" : "false"; break;
    case LUA_TNUMBER:
      if (lua_isinteger(l, i)) o += String((long)lua_tointeger(l, i));
      else { double d = lua_tonumber(l, i); if (isnan(d) || isinf(d)) o += "null"; else { char b[32]; snprintf(b, sizeof b, "%.14g", d); o += b; } }
      break;
    case LUA_TSTRING: {
      size_t n; const char *s = lua_tolstring(l, i, &n);
      o += '"';
      for (size_t k = 0; k < n; k++) {
        uint8_t c = s[k];
        if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
        else if (c == '\n') o += "\\n"; else if (c == '\r') o += "\\r"; else if (c == '\t') o += "\\t";
        else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += (char)c;
      }
      o += '"';
      break;
    }
    case LUA_TTABLE: {
      lua_Integer n = (lua_Integer)lua_rawlen(l, i);
      bool arr = n > 0;
      if (!arr) { lua_pushnil(l); if (lua_next(l, i)) lua_pop(l, 2); else { o += "[]"; break; } }   // {} -> [], as QuasiOS's json
      if (arr) {                                 // a sequence 1..n and nothing else
        lua_pushnil(l);
        while (lua_next(l, i)) { lua_pop(l, 1); if (!lua_isinteger(l, -1) || lua_tointeger(l, -1) < 1 || lua_tointeger(l, -1) > n) arr = false; }
      }
      if (arr) {
        o += '[';
        for (lua_Integer k = 1; k <= n; k++) { if (k > 1) o += ','; lua_rawgeti(l, i, k); jsonOut(l, -1, o, depth + 1); lua_pop(l, 1); }
        o += ']';
      } else {
        o += '{';
        bool first = true;
        lua_pushnil(l);
        while (lua_next(l, i)) {
          if (lua_type(l, -2) == LUA_TSTRING || lua_type(l, -2) == LUA_TNUMBER) {
            if (!first) o += ',';
            first = false;
            lua_pushvalue(l, -2);
            lua_pushstring(l, lua_tostring(l, -1));
            lua_remove(l, -2);
            jsonOut(l, -1, o, depth + 1);
            lua_pop(l, 1);
            o += ':';
            jsonOut(l, -1, o, depth + 1);
          }
          lua_pop(l, 1);
        }
        o += '}';
      }
      break;
    }
    default: luaL_error(l, "a %s can't be sent back (only nil, booleans, numbers, texts and tables)", luaL_typename(l, i));
  }
}
struct JIn {
  const char *p, *e;
  void ws() { while (p < e && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++; }
  bool lit(const char *w) { size_t n = strlen(w); if ((size_t)(e - p) < n || strncmp(p, w, n)) return false; p += n; return true; }
};
static void jsonIn(lua_State *l, JIn &r, int depth) {
  r.ws();
  if (r.p >= r.e) luaL_error(l, "the input: unexpected end");
  if (depth > 32) luaL_error(l, "the input is nested too deep");
  luaL_checkstack(l, 4, "the input is too deep");
  char c = *r.p;
  if (c == '{' || c == '[') {
    r.p++;
    lua_newtable(l);
    lua_Integer k = 0;
    r.ws();
    if (r.p < r.e && *r.p == (c == '{' ? '}' : ']')) { r.p++; return; }
    for (;;) {
      if (c == '{') { jsonIn(l, r, depth + 1); r.ws(); if (r.p >= r.e || *r.p++ != ':') luaL_error(l, "the input: ':' expected"); }
      jsonIn(l, r, depth + 1);
      if (c == '{') lua_rawset(l, -3); else lua_rawseti(l, -2, ++k);
      r.ws();
      if (r.p < r.e && *r.p == ',') { r.p++; continue; }
      if (r.p < r.e && *r.p == (c == '{' ? '}' : ']')) { r.p++; return; }
      luaL_error(l, "the input: ',' expected");
    }
  }
  if (c == '"') {
    r.p++;
    luaL_Buffer b;
    luaL_buffinit(l, &b);
    while (r.p < r.e && *r.p != '"') {
      char ch = *r.p++;
      if (ch != '\\') { luaL_addchar(&b, ch); continue; }
      if (r.p >= r.e) break;
      ch = *r.p++;
      switch (ch) {
        case 'n': luaL_addchar(&b, '\n'); break; case 'r': luaL_addchar(&b, '\r'); break; case 't': luaL_addchar(&b, '\t'); break;
        case 'b': luaL_addchar(&b, '\b'); break; case 'f': luaL_addchar(&b, '\f'); break;
        case 'u': {
          if (r.e - r.p < 4) luaL_error(l, "the input: bad \\u");
          char h[5] = {r.p[0], r.p[1], r.p[2], r.p[3], 0};
          r.p += 4;
          uint32_t v = strtoul(h, nullptr, 16);
          if (v >= 0xD800 && v < 0xDC00 && r.e - r.p >= 6 && r.p[0] == '\\' && r.p[1] == 'u') {
            char h2[5] = {r.p[2], r.p[3], r.p[4], r.p[5], 0};
            r.p += 6;
            v = 0x10000 + ((v - 0xD800) << 10) + (strtoul(h2, nullptr, 16) - 0xDC00);
          }
          char u[8]; int n = 0;
          if (v < 0x80) u[n++] = v;
          else if (v < 0x800) { u[n++] = 0xC0 | v >> 6; u[n++] = 0x80 | (v & 63); }
          else if (v < 0x10000) { u[n++] = 0xE0 | v >> 12; u[n++] = 0x80 | ((v >> 6) & 63); u[n++] = 0x80 | (v & 63); }
          else { u[n++] = 0xF0 | v >> 18; u[n++] = 0x80 | ((v >> 12) & 63); u[n++] = 0x80 | ((v >> 6) & 63); u[n++] = 0x80 | (v & 63); }
          luaL_addlstring(&b, u, n);
          break;
        }
        default: luaL_addchar(&b, ch);
      }
    }
    if (r.p >= r.e) luaL_error(l, "the input: a text is not closed");
    r.p++;
    luaL_pushresult(&b);
    return;
  }
  if (r.lit("true")) { lua_pushboolean(l, 1); return; }
  if (r.lit("false")) { lua_pushboolean(l, 0); return; }
  if (r.lit("null")) { lua_pushnil(l); return; }
  const char *s = r.p;
  while (r.p < r.e && (isdigit((unsigned char)*r.p) || strchr("+-.eE", *r.p))) r.p++;
  if (r.p == s) luaL_error(l, "the input: a value was expected");
  String num(s, r.p - s);
  if (num.indexOf('.') < 0 && num.indexOf('e') < 0 && num.indexOf('E') < 0 && num.length() < 10) lua_pushinteger(l, num.toInt());
  else lua_pushnumber(l, strtod(num.c_str(), nullptr));
}
static int jEncode(lua_State *l) { luaL_checkany(l, 1); String o; jsonOut(l, 1, o, 0); lua_pushlstring(l, o.c_str(), o.length()); return 1; }
static int jDecode(lua_State *l) { size_t n; const char *s = luaL_checklstring(l, 1, &n); JIn r{s, s + n}; jsonIn(l, r, 0); return 1; }

// ---------------------------------------------------------------- jobs: Lua from the main board
// The code is a Lua chunk: its input comes as ... (local x = ...) and what it returns is
// the result. The same cage as QuasiOS's script apps: only base (no dofile/loadfile, load
// of text only), string (no dump), table, math, utf8, coroutine, plus json and time. RAM
// and time limits per job; a fresh interpreter for every job.
static const size_t JOB_MEM = 48 * 1024;
static const int WORKERS = 2;
struct Job {
  uint16_t id = 0;
  uint16_t secs = 10;
  String code, input;
  volatile bool cancel = false;
  uint32_t started = 0;
  size_t mem = 0;
};
static QueueHandle_t jobQ;
static SemaphoreHandle_t jobsLock;
static std::vector<Job *> jobs;                  // waiting or running (for cancel)

static void *jobAlloc(void *ud, void *ptr, size_t osize, size_t nsize) {
  Job *j = (Job *)ud;
  if (!ptr) osize = 0;
  if (nsize == 0) { free(ptr); j->mem -= osize; return nullptr; }
  if (nsize > osize && j->mem - osize + nsize > JOB_MEM) return nullptr;
  void *q = realloc(ptr, nsize);
  if (q) j->mem = j->mem - osize + nsize;
  return q;
}
static void jobHook(lua_State *l, lua_Debug *) {
  Job *j; lua_getallocf(l, (void **)&j);
  if (j->cancel) luaL_error(l, "cancelled");
  if (millis() - j->started > j->secs * 1000UL) luaL_error(l, "took longer than %d s", (int)j->secs);
}
static int jPrint(lua_State *l) {
  Job *j; lua_getallocf(l, (void **)&j);
  String s;
  for (int i = 1; i <= lua_gettop(l); i++) { if (i > 1) s += ' '; s += luaL_tolstring(l, i, nullptr); lua_pop(l, 1); }
  say(s, j->id);
  return 0;
}
static int jMillis(lua_State *l) { lua_pushinteger(l, (lua_Integer)millis()); return 1; }
static int jLoad(lua_State *l) {                 // load() of text only
  size_t n; const char *s = luaL_checklstring(l, 1, &n);
  if (n && s[0] == LUA_SIGNATURE[0]) { lua_pushnil(l); lua_pushstring(l, "only text can be loaded"); return 2; }
  int r = luaL_loadbufferx(l, s, n, luaL_optstring(l, 2, "=load"), "t");
  if (r != LUA_OK) { lua_pushnil(l); lua_insert(l, -2); return 2; }
  return 1;
}
static int jobBody(lua_State *l) {
  Job *j = (Job *)lua_touserdata(l, 1);
  static const struct { const char *n; lua_CFunction f; } LIBS[] = {
      {LUA_GNAME, luaopen_base}, {LUA_STRLIBNAME, luaopen_string}, {LUA_TABLIBNAME, luaopen_table},
      {LUA_MATHLIBNAME, luaopen_math}, {LUA_UTF8LIBNAME, luaopen_utf8}, {LUA_COLIBNAME, luaopen_coroutine}};
  for (auto &x : LIBS) { luaL_requiref(l, x.n, x.f, 1); lua_pop(l, 1); }
  for (const char *g : {"dofile", "loadfile"}) { lua_pushnil(l); lua_setglobal(l, g); }
  lua_getglobal(l, "string"); lua_pushnil(l); lua_setfield(l, -2, "dump"); lua_pop(l, 1);
  lua_pushcfunction(l, jLoad); lua_setglobal(l, "load");
  lua_pushcfunction(l, jPrint); lua_setglobal(l, "print");
  lua_pushcfunction(l, jPrint); lua_setglobal(l, "log");
  static const luaL_Reg JSON[] = {{"encode", jEncode}, {"decode", jDecode}, {nullptr, nullptr}};
  static const luaL_Reg TIME[] = {{"millis", jMillis}, {nullptr, nullptr}};
  luaL_newlib(l, JSON); lua_setglobal(l, "json");
  luaL_newlib(l, TIME); lua_setglobal(l, "time");
  if (luaL_loadbufferx(l, j->code.c_str(), j->code.length(), "=job", "t") != LUA_OK) return lua_error(l);
  j->code = String();                             // the text is compiled: its RAM back
  if (j->input.length()) { JIn r{j->input.c_str(), j->input.c_str() + j->input.length()}; jsonIn(l, r, 0); }
  else lua_pushnil(l);
  j->input = String();
  lua_call(l, 1, 1);
  String o;
  jsonOut(l, -1, o, 0);
  lua_pushlstring(l, o.c_str(), o.length());
  return 1;
}
static void runJob(Job *j) {
  j->started = millis();
  String out; bool ok = false;
  lua_State *l = lua_newstate(jobAlloc, j);
  if (!l) out = "not enough memory to start the interpreter";
  else {
    lua_sethook(l, jobHook, LUA_MASKCOUNT, 1000);
    lua_pushcfunction(l, jobBody);
    lua_pushlightuserdata(l, j);
    if (lua_pcall(l, 1, 1, 0) == LUA_OK) { ok = true; size_t n; const char *s = lua_tolstring(l, -1, &n); out = String(s, n); }
    else out = lua_tostring(l, -1) ? lua_tostring(l, -1) : "error";
    j->started = millis() - j->started;           // now: how long it took
    lua_close(l);
  }
  if (out.length() > cmpp::MAXPAY - 5) { ok = false; out = "the result is bigger than " + String(cmpp::MAXPAY - 5) + " bytes"; }
  uint32_t ms = j->started;
  String b;
  b.reserve(out.length() + 5);
  b += (char)(ok ? 1 : 0);
  b += (char)(ms & 255); b += (char)(ms >> 8 & 255); b += (char)(ms >> 16 & 255); b += (char)(ms >> 24);
  b += out;
  send(cmpp::R_DONE, j->id, b.c_str(), b.length());
  if (!ok) Serial.printf("job %u failed: %s\n", j->id, out.c_str());
}
static void worker(void *) {
  for (;;) {
    Job *j;
    if (xQueueReceive(jobQ, &j, portMAX_DELAY) != pdTRUE) continue;
    if (!j->cancel) runJob(j);
    else { String b = String((char)0) + String((char)0) + String((char)0) + String((char)0) + String((char)0) + "cancelled"; send(cmpp::R_DONE, j->id, b.c_str(), b.length()); }
    xSemaphoreTake(jobsLock, portMAX_DELAY);
    for (size_t i = 0; i < jobs.size(); i++) if (jobs[i] == j) { jobs.erase(jobs.begin() + i); break; }
    xSemaphoreGive(jobsLock);
    delete j;
  }
}
static void queueJob(uint16_t id, uint16_t secs, const String &code, const String &input) {
  Job *j = new Job();
  j->id = id; j->secs = constrain(secs ? secs : 10, 1, 300); j->code = code; j->input = input;
  xSemaphoreTake(jobsLock, portMAX_DELAY);
  bool full = jobs.size() >= 16;
  if (!full) jobs.push_back(j);
  xSemaphoreGive(jobsLock);
  if (full || xQueueSend(jobQ, &j, 0) != pdTRUE) {
    if (!full) { xSemaphoreTake(jobsLock, portMAX_DELAY); jobs.pop_back(); xSemaphoreGive(jobsLock); }
    delete j;
    String b = String((char)0) + String((char)0) + String((char)0) + String((char)0) + String((char)0) + "the Companion is busy (16 jobs waiting)";
    send(cmpp::R_DONE, id, b.c_str(), b.length());
  }
}

// ---------------------------------------------------------------- commands
static String helloText() {
  return String("name=") + FW_NAME + ";ver=" + FW_VER + ";proto=" + COMPANION_PROTO + ";mac=" + hex6(esp_bt_dev_get_address()) +
         ";bt=a2dp;lua=" LUA_VERSION_MAJOR "." LUA_VERSION_MINOR ";workers=" + WORKERS + ";heap=" + ESP.getFreeHeap();
}
static void onFrame(uint8_t type, uint16_t id, const uint8_t *p, uint16_t n) {
  if (type != cmpp::PING && type != cmpp::HELLO) busyAt = millis();
  switch (type) {
    case cmpp::HELLO: {
      String h((const char *)p, n);
      canSleep = h.indexOf("wake=1") >= 0;
      sendStr(cmpp::R_HELLO, id, helloText()); sendState(); break;
    }
    case cmpp::PING: send(cmpp::R_PONG, id, nullptr, 0); break;
    case cmpp::BT_SCAN: startScan(n >= 1 && p[0] ? p[0] : 10); break;
    case cmpp::BT_CONNECT: {
      uint8_t m[6];
      String s((const char *)p, n);
      if (n == 6 && !isprint(p[0])) { keepPeer(p, ""); connectTo(peer); }
      else if (parseMac(s, m)) { keepPeer(m, ""); connectTo(peer); }
      else if (s.length()) { wantName = s; if (scanning) esp_bt_gap_cancel_discovery(); delay(50); startScan(10); }
      break;
    }
    case cmpp::BT_DISCONNECT: wantName = ""; if (btState != cmpp::BT_IDLE) esp_a2d_source_disconnect(peer); break;
    case cmpp::BT_FORGET: forget(); break;
    case cmpp::BT_STATUS: sendState(); break;
    case cmpp::AU_START: audioStart(n >= 4 ? (uint32_t)p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24 : 32000); break;
    case cmpp::AU_STOP: audioStop(); break;
    case cmpp::JOB_RUN: {
      if (n < 6) break;
      uint16_t secs = p[0] | p[1] << 8;
      uint32_t cl = p[2] | p[3] << 8 | p[4] << 16 | (uint32_t)p[5] << 24;
      if (cl > (uint32_t)n - 6) break;
      queueJob(id, secs, String((const char *)p + 6, cl), String((const char *)p + 6 + cl, n - 6 - cl));
      break;
    }
    case cmpp::JOB_CANCEL:
      xSemaphoreTake(jobsLock, portMAX_DELAY);
      for (Job *j : jobs) if (j->id == id) j->cancel = true;
      xSemaphoreGive(jobsLock);
      break;
    default: break;
  }
}

// Deep sleep: only when the main board can wake us and nothing needs us. Connected to the
// speaker but silent for a minute: disconnected first (the speaker may switch itself off).
static int jobsBusy() { xSemaphoreTake(jobsLock, portMAX_DELAY); int n = jobs.size(); xSemaphoreGive(jobsLock); return n; }
static void sleepCheck() {
  uint32_t now = millis();
  if (wantAudio || toneOn || scanning || wantName.length() || btState == cmpp::BT_CONNECTING || jobsBusy()) busyAt = now;
  if (!canSleep || (consoleAt && now - consoleAt < CONSOLE_AWAKE)) return;
  uint32_t idle = now - busyAt;
  if (btState >= cmpp::BT_CONNECTED) {
    if (idle < CONNECTED_SLEEP) return;
    esp_a2d_source_disconnect(peer);
    busyAt = now - IDLE_SLEEP + 3000;                // a moment for the disconnection
    return;
  }
  if (idle < IDLE_SLEEP) return;
  // light sleep, not deep: the code goes on from here when woken (a deep sleep wakes through
  // a whole boot, and some boards then hang in the ROM). Bluetooth off meanwhile: ~1 mA.
  Serial.println("sleeping: a high pulse on GPIO35 wakes me");
  send(cmpp::R_SLEEP, 0, nullptr, 0);
  host.flush();
  Serial.flush();
  digitalWrite(PIN_LED, LOW);
  btDown();
  pinMode(PIN_DIN, INPUT);
  gpio_wakeup_enable((gpio_num_t)PIN_DIN, GPIO_INTR_HIGH_LEVEL);
  esp_sleep_enable_gpio_wakeup();
  uart_set_wakeup_threshold(UART_NUM_0, 3);         // a key on the USB console wakes it too
  esp_sleep_enable_uart_wakeup(UART_NUM_0);
  esp_light_sleep_start();
  gpio_wakeup_disable((gpio_num_t)PIN_DIN);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  Serial.println("woken");
  btUp();
  busyAt = millis();
  sendStr(cmpp::R_HELLO, 0, helloText());           // the main board sends what it asked meanwhile
}

// The USB console, for trying it alone
static void consoleLine(String s) {
  s.trim();
  if (!s.length()) return;
  int sp = s.indexOf(' ');
  String c = sp < 0 ? s : s.substring(0, sp), a = sp < 0 ? "" : s.substring(sp + 1);
  a.trim();
  if (c == "help") Serial.println("status | scan | connect <name or mac> | disconnect | forget | tone on|off | run <lua> | heap");
  else if (c == "status") Serial.println(helloText() + ";state=" + btState + ";speaker=" + (havePeer ? peerName + " " + hex6(peer) : "-"));
  else if (c == "heap") Serial.printf("heap free %u, largest block %u\n", ESP.getFreeHeap(), heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  else if (c == "scan") startScan(10);
  else if (c == "connect") onFrame(cmpp::BT_CONNECT, 0, (const uint8_t *)a.c_str(), a.length());
  else if (c == "disconnect") onFrame(cmpp::BT_DISCONNECT, 0, nullptr, 0);
  else if (c == "forget") forget();
  else if (c == "tone") {
    toneOn = a != "off";
    if (toneOn && btState == cmpp::BT_CONNECTED) esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY);
    if (!toneOn && !wantAudio && mediaOn) esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_SUSPEND);
    Serial.println(toneOn ? "tone on" : "tone off");
  }
  else if (c == "run") queueJob(0xFFFF, 10, a, "");
  else Serial.println("? (help)");
}

// ---------------------------------------------------------------- start
static uint8_t rxBuf[cmpp::MAXPAY];
static cmpp::Reader rd;
void setup() {
  Serial.begin(115200);
  txLock = xSemaphoreCreateMutex();
  jobsLock = xSemaphoreCreateMutex();
  host.setRxBufferSize(4096);
  host.begin(cmpp::BAUD, SERIAL_8N1, PIN_RX, PIN_TX);
  rd.buf = rxBuf;
  prefs.begin("companion", false);
  if (prefs.getBytes("mac", peer, 6) == 6) { havePeer = true; peerName = prefs.getString("name", ""); }

  // Bluetooth a few seconds after power-on: the main board starts its Wi-Fi then, and on one
  // USB port both radios starting together can make the 5 V sag (a brownout resets the boards)
  while (millis() < 4000) delay(10);
  busyAt = millis();
  esp_bt_controller_mem_release(ESP_BT_MODE_BLE);   // Bluetooth Classic only: the LE part's RAM goes to the jobs
  pinMode(PIN_LED, OUTPUT);
  btUp();
  jobQ = xQueueCreate(16, sizeof(Job *));
  for (int i = 0; i < WORKERS; i++) xTaskCreatePinnedToCore(worker, "job", 10240, nullptr, 1, nullptr, i);
  xTaskCreatePinnedToCore(i2sLoop, "i2sin", 4096, nullptr, 5, &i2sTask, 1);
  say(String(FW_NAME) + " " + FW_VER + " ready, mac " + hex6(esp_bt_dev_get_address()) + ", speaker " + (havePeer ? peerName + " " + hex6(peer) : "none") + ", heap " + ESP.getFreeHeap());
  sendStr(cmpp::R_HELLO, 0, helloText());         // the main board may be up already
  if (havePeer) connectTo(peer);
}
// Bluetooth on (at boot, and after a sleep) and off (before a sleep)
static void btUp() {
  if (!btStartMode(BT_MODE_CLASSIC_BT) || esp_bluedroid_init() != ESP_OK || esp_bluedroid_enable() != ESP_OK) { say("bt: doesn't start"); return; }
  {
    btOn = true;
    esp_bt_gap_set_device_name(FW_NAME);
    esp_bt_gap_register_callback(gapCb);
    esp_bt_sp_param_t pt = ESP_BT_SP_IOCAP_MODE;
    esp_bt_io_cap_t io = ESP_BT_IO_CAP_NONE;     // no screen, no keys: "just works" pairing
    esp_bt_gap_set_security_param(pt, &io, sizeof io);
    esp_bt_pin_code_t pin = {'0', '0', '0', '0'};
    esp_bt_gap_set_pin(ESP_BT_PIN_TYPE_FIXED, 4, pin);
    esp_avrc_ct_init();                           // some speakers want a remote control too
    esp_a2d_register_callback(a2dCb);
    esp_a2d_source_register_data_callback(dataCb);
    esp_a2d_source_init();
    esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_NON_DISCOVERABLE);
  }
}
static void btDown() {
  if (!btOn) return;
  btOn = false;
  esp_a2d_source_deinit();
  esp_avrc_ct_deinit();
  esp_bluedroid_disable();
  esp_bluedroid_deinit();
  btStop();
  setState(cmpp::BT_IDLE);
}

static String con;
void loop() {
  int budget = 4096;                                // bytes per pass: the console too
  while (host.available() && budget--) {
    if (rd.put(host.read())) onFrame(rd.type, rd.id, rd.buf, rd.len);
  }
  if (Serial.available()) consoleAt = millis();
  while (Serial.available()) { char ch = Serial.read(); if (ch == '\n') { consoleLine(con); con = ""; } else if (ch != '\r') con += ch; }
  // the kept speaker: try again now and then while it is away (switched off, out of range)
  if (havePeer && btState == cmpp::BT_IDLE && !scanning && !wantName.length() && (!canSleep || wantAudio) && millis() - retryAt > 30000) connectTo(peer);
  sleepCheck();
  if (btState == cmpp::BT_CONNECTING && millis() - retryAt > 15000) setState(cmpp::BT_IDLE);
  // the blue LED: off = Bluetooth doesn't start; a short blink every 2 s = on, no speaker;
  // blinking = searching or connecting; on = connected (playing or ready)
  uint32_t t = millis();
  bool led = !btOn ? false : btState >= cmpp::BT_CONNECTED ? true : (scanning || btState == cmpp::BT_CONNECTING) ? (t / 250) % 2 : t % 2000 < 80;
  digitalWrite(PIN_LED, led);
  delay(2);
}
