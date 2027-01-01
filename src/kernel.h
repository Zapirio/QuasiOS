// QuasiOS - the tiny base layer, on QuasiPC (ESP32-C6, small SPI LCD or e-ink, microSD; other boards: board.h).
//
// It owns the hardware and the shared services, and runs ONE process at a time:
//   - screen (detection, driver, themes, brightness, blue-light filter)
//   - storage (microSD, internal flash) - mounted only if the process needs it
//   - network (hotspot or home Wi-Fi with fallback, captive portal, mDNS, clock)
//   - accounts and login sessions, the web server
// The processes (the NAS is the default one, the others are "apps") live in
// proc_*.h; the process table and the boot/tick of the system are in os.h.
// Switching process is live (see os.h); only a few switches restart the board.
#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Arduino_GFX_Library.h>
#include <vector>
#include <new>
#include <esp_mac.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include <WiFiUdp.h>
#include "ff.h"
#include <time.h>
#include <nvs.h>
#include <esp_system.h>
#include <soc/soc_caps.h>
#if SOC_USB_SERIAL_JTAG_SUPPORTED
#include <driver/usb_serial_jtag.h>   // usb_serial_jtag_is_connected(): a computer on the USB port
#endif

// ---------- The board: pins and features (one profile per board) ----------
#include "board.h"

static const char *AP_DEFAULT_PASS = "QuasiQuasi";
static String hostName = "quasipc";             // -> http://quasipc.local (changeable)
static String apPass = AP_DEFAULT_PASS;         // hotspot password (changeable)
static String staSsid, staPass;                 // home Wi-Fi to join
static uint8_t netMode = 0;                     // 0 = own hotspot (default), 1 = join the home network
// Exactly one of the two is active. If the home network can't be reached
// the hotspot comes back as a fallback, and the board keeps retrying.
enum NetState { NET_AP, NET_JOINING, NET_STA, NET_FALLBACK };
static NetState netState = NET_AP;
static uint32_t netSince = 0, netRetryAt = 0;
// Why the home Wi-Fi didn't work the last time (the reason of the last STA disconnect,
// set by the Wi-Fi event in os.h; 0 = none) and its signal when it was seen.
static volatile uint8_t staReason = 0;
static bool staBadPass() {             // the password was refused: retrying won't help
  return staReason == 2 || staReason == 15 || staReason == 202 || staReason == 204;
}
static const char *staWhy() {          // in words, for the page and the console
  switch (staReason) {
    case 0: return "";
    case 2: case 15: case 202: case 204: return "wrong password";
    case 201: case 210: case 211: return "network not found";
    case 212: case 200: case 203: case 205: case 4: case 8: return "signal too weak or network busy";
    default: return "it didn't answer";
  }
}
// Captive portal DNS: on the hotspot the board answers with its own address
// only for its own name and for the addresses phones and computers try right
// after joining a Wi-Fi ("is there internet?"): that makes them open the page
// by themselves. Every other name gets "doesn't exist" (a DNS that answered
// every name with the board made e.g. dogc.local open the NAS).
class CaptiveDNS {
  WiFiUDP u;
  IPAddress ip;
  static bool ours(const String &n);
 public:
  bool start(uint16_t port, const char *, IPAddress a) { ip = a; return u.begin(port); }
  void stop() { u.stop(); }
  void processNextRequest();
};
static CaptiveDNS dns;
static bool dnsOn = false;
static uint32_t rebootAt = 0;
static Print *con = &Serial;                    // where console commands write (USB serial, or the web terminal)                   // scheduled restart after a settings change
static char apSsid[32];
static WebServer server(80);

#include "screencap.h"   // Screen Recorder: the bus below copies the pixels while someone watches
static Arduino_DataBus *bus = new scap::MirrorBus(new Arduino_HWSPI(LCD_DC, LCD_CS, PIN_SCK, PIN_MOSI, PIN_MISO, &SPI));
static Arduino_GFX *gfx = nullptr;
static bool lcdOk = false;
// The firmware also runs on boards without a screen: at boot it checks whether a
// panel answers on the SPI bus. With no screen every drawing call goes to a
// "null" display and the screen features are switched off.
static uint8_t screenPref = 0;      // 0 = auto-detect, 1 = always on, 2 = no screen
static bool hasScreen = true;
static bool einkMode = false;       // the screen is e-ink (lcd.drv 2): eink.h
static uint32_t panelId = 0;

class NullGFX : public Arduino_GFX {
 public:
  NullGFX(int16_t w, int16_t h) : Arduino_GFX(w, h) {}
  bool begin(int32_t) override { return true; }
  void writePixelPreclipped(int16_t, int16_t, uint16_t) override {}
  void writeFillRectPreclipped(int16_t, int16_t, int16_t, int16_t, uint16_t) override {}
  void draw16bitRGBBitmap(int16_t, int16_t, uint16_t *, int16_t, int16_t) override {}
};

// Panel configuration, editable from the web UI and saved in NVS: struct LcdCfg in
// board.h (the defaults are the board's own screen).
static LcdCfg lcd;
static Preferences prefs;

// ---------- Processes (filled in by os.h) ----------
enum : uint16_t {           // services a process asks the kernel for
  SVC_SD = 1,               // microSD
  SVC_LFS = 2,              // internal flash file system (also used as fallback when there is no card)
  SVC_MDNS = 4,             // name.local on the network
  SVC_NTP = 8,              // clock from the internet (home Wi-Fi only)
  SVC_BLE = 16,             // Bluetooth memory kept at boot
  SVC_OWNNET = 32,          // the process sets up Wi-Fi itself (no NAS hotspot / home network / captive portal)
};
enum BtnEvent { BTN_SHORT, BTN_LONG };   // BOOT button, forwarded to the process
struct Proc {
  const char *id, *name, *icon, *desc;
  int8_t theme;             // LCD colour (index in THEMES), -1 = the user's theme
  const char *color;        // the same colour for web pages
  uint16_t needs;           // SVC_* bit mask: only these get started
  uint8_t files;            // files open at the same time (each one reserves a buffer when storage mounts)
  void (*start)();          // register web routes, start the process' own hardware
  void (*tick)();           // called continuously
  void (*stop)();           // save what needs saving, before a switch
  void (*redraw)();         // repaint the screen (theme, brightness, screen on); may be null
  void (*yieldScreen)();    // the kernel is about to draw (test pattern): stop using the LCD; may be null
  void (*button)(BtnEvent); // may be null
  const char *cat;          // group in the apps page
  uint8_t hw;               // HW_* bit mask: hardware the process can't work without (checked before it opens)
  uint8_t flags;            // PF_* bit mask (0 if left out)
};
enum : uint8_t {
  PF_BGFILES = 1,           // light, draws nothing all the time: the network drive can stay on behind it (os.h)
  PF_EINK = 2,              // draws on an e-ink screen too (eink.h); without it, e-ink shows only the app's name
};
// Background file transfers (os.h, osServices): the memory an app keeps for itself, and its
// screen kept alive during a long transfer (called every 32 KB).
static bool bgGuard = false;
static const uint32_t BG_MIN_HEAP = 60000;
static void (*bgYield)() = nullptr;
static bool bgLowRam() { return bgGuard && ESP.getFreeHeap() < BG_MIN_HEAP; }
enum : uint8_t {             // hardware an app needs; never shown as such, only as a message if missing
  HW_SCREEN = 1,            // a screen the app can draw on: an LCD, or an e-ink if the app has PF_EINK
  HW_SDCARD = 2,            // a microSD card (the internal memory is too small: Phone to SD, Vault)
  HW_MIC = 4,               // a microphone (Settings > Board audio): audio.h
  HW_SPEAKER = 8,           // a speaker (Settings > Board audio): audio.h
  HW_RGBLED = 16,           // an RGB LED on the board (RGB_LED_PINS in board.h: a WS2812)
  HW_LIGHT = 32,            // something that lights up: the RGB LED, or else an LCD (screen.lamp)
};
static const Proc *osProc = nullptr;                 // the process running now
static const Proc *homeProc = nullptr;               // the default process (the NAS), set by os.h
static void osSettingsRoutes();                      // shared settings API (os.h), for the process with the settings UI

#include "accounts.h"

static bool sdOk = false, intOk = false;
// (its date and time of build is FW_BUILD, runtime.h: it tells two builds apart)
#ifdef QUASIOS_BT
static const char *OS_VERSION = "QuasiOS-BT 1.0.11";
#else
static const char *OS_VERSION = "QuasiOS 1.0.11";
#endif
static String sdName;               // volume label of the card ("" if none)

// ---------- Colour themes: same 4 shades for every hue ----------
// {highlight, main, mid, dim} as 8-bit RGB
static const uint8_t THEMES[][4][3] = {
  {{150, 255, 150}, {0, 255, 65}, {0, 140, 30}, {0, 60, 12}},        // green (old terminal)
  {{110, 170, 255}, {0, 90, 255}, {0, 45, 150}, {0, 20, 70}},        // blue
  {{255, 255, 255}, {255, 255, 255}, {150, 150, 150}, {60, 60, 60}}, // white (pure)
  {{255, 150, 200}, {255, 80, 170}, {150, 35, 95}, {70, 14, 45}},    // pink
  {{255, 190, 80}, {240, 140, 30}, {140, 80, 20}, {70, 38, 10}},     // orange
  {{255, 60, 40}, {255, 0, 0}, {150, 0, 0}, {70, 0, 0}},             // red
  // used by the apps (not offered for the NAS)
  {{255, 240, 140}, {255, 212, 0}, {150, 120, 0}, {70, 56, 0}},      // 6 yellow
  {{150, 255, 255}, {0, 229, 255}, {0, 130, 150}, {0, 55, 65}},      // 7 cyan
  {{215, 170, 255}, {178, 107, 255}, {95, 50, 150}, {45, 22, 72}},   // 8 purple
  {{150, 255, 220}, {0, 230, 170}, {0, 130, 95}, {0, 55, 40}},        // 9 teal
  {{225, 255, 160}, {170, 240, 40}, {95, 140, 20}, {40, 60, 8}},      // 10 lime
};
static const int NTHEMES = sizeof THEMES / sizeof THEMES[0];
static uint8_t theme = 0;
static uint16_t C_HI, C_FG, C_MID, C_DIM;

static volatile uint8_t wifiEvt = 0; // 1 = a device connected, 2 = disconnected (read by the process)

// Backlight / colour filter
static uint8_t brightness = 100;    // 0..100 %
static bool screenOn = true;
static int16_t lampPct = -1;        // the screen used as a lamp (Lua screen.lamp): its light, 0..100 %, instead of `brightness`; -1 = no
static uint8_t filterMode = 0;      // 0 = none, 1 = less blue light, 2 = monochrome in theme colour
// MEMO: which GPIO really switches the screen's light OFF depends on the board, the
// screen and how they are wired. QuasiPC's board (ESP32-C6 + 0.96" ST7735): GPIO3,
// active high (LOW = off), found by trying the free pins one by one (GPIO22 is NOT it).
// Another board, screen or setup: try the free GPIOs in NAS > Settings > Screen >
// Backlight pin ("Use this pin", then "Turn off": the right one turns the light off
// for real). If none does, the backlight is wired straight to the power: "off" can only
// paint the screen black and put the panel to sleep, the light stays on.
static int8_t blPin = -1;           // backlight GPIO, -1 = unknown (then brightness is done in software)
static bool blActiveLow = false;
// Brightness applied to the pixels when there is no backlight control
static int swDim() { return blPin < 0 && !einkMode ? max(5, (int)brightness) : 100; }

static void applyTheme() {
  int f = swDim();
  uint16_t *dst[] = {&C_HI, &C_FG, &C_MID, &C_DIM};
  for (int i = 0; i < 4; i++) {
    const uint8_t *c = THEMES[theme][i];
    int r = c[0], g = c[1], b = c[2];
    if (filterMode == 1) {          // blue-light filter on the interface: less blue and green, theme still recognisable
      b = b * 35 / 100;
      g = g * 75 / 100;
    }
    *dst[i] = RGB565(r * f / 100, g * f / 100, b * f / 100);
  }
}
static int cpuPct = 0;


// Screen geometry, computed after the panel is initialised
static int W = 160, H = 80;
static int HDR = 11;                // title bar height
static int COLS = 26;               // 6 px wide font
static const int MAXCOLS = 64;
static const int LINE_H = 10;
static int ROWS = 6;

// ---------- Storage helpers ----------
static fs::FS *store(int s) {
  if (s == 0 && sdOk) return &SD;
  if (s == 1 && intOk) return &LittleFS;
  return nullptr;
}

// Used/total space, cached for 10 s: counting it walks the whole internal file
// system, and the dashboard asks 4 times a second. Writers call storeChanged().
static uint64_t usageTot[2], usageUsed[2];
static uint32_t usageAt[2] = {0, 0};
static uint32_t storeGen = 0;   // goes up at every change of the files (the To Do reminders read the lists again)
static void storeChanged() { usageAt[0] = usageAt[1] = 0; storeGen++; }
// The network drive shows "<folder>.zip" inside each folder: copying it downloads the folder as
// one ZIP (proc_nas.h, webdav.h). Off for drives kept in sync by an app, which would copy those too
// (Settings > Network drive; os.h keeps it).
static bool davZip = true;
static void storeUsage(int s, uint64_t &total, uint64_t &used) {
  total = used = 0;
  if (s < 0 || s > 1 || !(s == 0 ? sdOk : intOk)) return;
  if (!usageAt[s] || millis() - usageAt[s] > 10000) {
    if (s == 0) { usageTot[0] = SD.totalBytes(); usageUsed[0] = SD.usedBytes(); }
    else { usageTot[1] = LittleFS.totalBytes(); usageUsed[1] = LittleFS.usedBytes(); }
    usageAt[s] = millis() | 1;
  }
  total = usageTot[s];
  used = usageUsed[s];
}
// Whether `need` more bytes fit on the store, keeping 256 KB for the file system's own
// writes (folders, the system's files). Asked before an upload starts, so a file that can't
// fit is refused at once instead of breaking off half-way (fresh numbers, not the cache).
static bool storeRoom(int s, uint64_t need) {
  if (s < 0 || s > 1) return false;
  usageAt[s] = 0;
  uint64_t t, u;
  storeUsage(s, t, u);
  return t && u <= t && t - u >= need + 262144;
}
static String roomMsg(uint64_t need) {
  return "Not enough space on the " + String(sdOk ? "microSD" : "internal memory") + ": " + String((double)need / 1048576.0, 1) + " MB needed";
}

static bool safePath(const String &p) { return p.startsWith("/") && p.indexOf("..") < 0; }

static String baseName(const String &p) { return p.substring(p.lastIndexOf('/') + 1); }

static String ext(const String &p) {
  int dot = p.lastIndexOf('.');
  if (dot < 0 || dot < p.lastIndexOf('/')) return "";
  String e = p.substring(dot + 1);
  e.toLowerCase();
  return e;
}

static String fmtSize(uint64_t b) {
  char t[24];
  if (b < 1024) snprintf(t, sizeof t, "%u B", (unsigned)b);
  else if (b < 1048576) snprintf(t, sizeof t, "%.1f KB", b / 1024.0);
  else if (b < 1073741824ULL) snprintf(t, sizeof t, "%.1f MB", b / 1048576.0);
  else snprintf(t, sizeof t, "%.2f GB", b / 1073741824.0);
  return t;
}

// CPU load from FreeRTOS run-time stats: share of time NOT spent in the idle task.
static void sampleCpu() {
  static uint32_t lastT = 0, lastIdle = 0;
  uint32_t t = (uint32_t)esp_timer_get_time();
  uint32_t idle = (uint32_t)ulTaskGetIdleRunTimeCounter();
  if (lastT && t != lastT)
    cpuPct = constrain(100 - (int)((uint64_t)(idle - lastIdle) * 100 / (t - lastT)), 0, 100);
  lastT = t;
  lastIdle = idle;
}

// System (the System app): how much time each job of the main loop takes, in µs from the boot,
// its own time only (a job inside another, e.g. Weather inside the NAS, is taken off the outer one).
// The page asks again every few seconds and shows the difference: the share of CPU of each job.
// SYS_JOB("weather") at the top of a block, or SYS_TIME("web", server.handleClient()).
namespace sysmon {
struct Job { const char *id; uint64_t us; uint32_t runs; };
static Job jobs[24];
static int nJobs = 0;
static int64_t childUs[8];            // the time of the jobs inside the ones still running
static int depth = 0;
static int slot(const char *id) {
  for (int i = 0; i < nJobs; i++) if (!strcmp(jobs[i].id, id)) return i;
  if (nJobs >= 24) return -1;
  jobs[nJobs] = {id, 0, 0};
  return nJobs++;
}
struct Scope {
  int k; int64_t t0;
  explicit Scope(int k) : k(k), t0(esp_timer_get_time()) { if (depth < 8) childUs[depth] = 0; depth++; }
  ~Scope() {
    int64_t el = esp_timer_get_time() - t0;
    depth--;
    int64_t own = depth < 8 ? el - childUs[depth] : el;
    if (depth > 0 && depth - 1 < 8) childUs[depth - 1] += el;
    if (k >= 0) { jobs[k].us += own > 0 ? own : 0; jobs[k].runs++; }
  }
};
}  // namespace sysmon
#define SYS_CAT2(a, b) a##b
#define SYS_CAT(a, b) SYS_CAT2(a, b)
#define SYS_JOB(id) static const int SYS_CAT(_sjk, __LINE__) = sysmon::slot(id); sysmon::Scope SYS_CAT(_sjs, __LINE__)(SYS_CAT(_sjk, __LINE__))
#define SYS_TIME(id, stmt) do { SYS_JOB(id); stmt; } while (0)


static int K() { return H >= 150 ? 2 : 1; }   // scale factor for bigger panels

// Largest text size (from maxSize down) at which `s` fits in `width` pixels.
static int fitSize(const String &s, int width, int maxSize) {
  int sz = maxSize;
  while (sz > 1 && (int)s.length() * 6 * sz > width) sz--;
  return sz;
}

// ---------- Display init / test ----------
static void loadLcdCfg() {
  prefs.begin("lcd", true);
  if (prefs.isKey("cfg2") && prefs.getBytesLength("cfg2") == sizeof(LcdCfg)) prefs.getBytes("cfg2", &lcd, sizeof lcd);
  prefs.end();
}

static void saveLcdCfg() {
  prefs.begin("lcd", false);
  prefs.putBytes("cfg2", &lcd, sizeof lcd);
  prefs.end();
}

static void applyBacklight() {
  if (blPin < 0 || einkMode) return;
  int b = lampPct >= 0 ? lampPct : brightness;                     // (the user's setting is never changed by the lamp)
  int duty = screenOn && lampPct != 0 ? max(1, b * b * 255 / 10000) : 0;   // perceptual curve
  ledcWrite(blPin, blActiveLow ? 255 - duty : duty);
}

static void attachBacklight() {
  if (blPin >= 0) ledcAttach(blPin, 20000, 8);   // 20 kHz PWM: no whine, no flicker
  applyBacklight();
}

// Repaints what the process shows (after a theme/brightness/filter change).
static void redrawScreen() {
  if (screenOn && osProc && osProc->redraw) osProc->redraw();
}

// ---------- screen auto-off ----------
// lcd/aof: 0 = auto (never while a computer is on the USB, 1 minute otherwise:
// battery or charger, the board can't tell them apart), 1 = never, 2.. = AOFF_S[].
static const uint16_t AOFF_S[] = {0, 0, 30, 60, 120, 300, 600};
static uint8_t autoOff = 0;
static uint8_t audioViz = 0;         // the sound waves in the apps while the board plays: 0 bars, 1 a line, 2 off (Settings > Screen)
static bool dashClock = false;      // lcd/clk: time and date pages among the statistics (the user turns them on)
static uint32_t screenActAt = 0;     // last thing that wanted the screen (button, PIN, a file shown...)
// A spot (a QuasiOS logo, the cat, the dinosaur) is never cut by the screen saver: the screen goes
// off 5 s after it ends at the earliest.
static bool spotOn = false;
static uint32_t spotEndAt = 0;
static void spotSet(bool on) { if (spotOn && !on) spotEndAt = millis() | 1; spotOn = on; }
static bool spotHolds() { return spotOn || (spotEndAt && millis() - spotEndAt < 5000); }
static bool usbHost() {
#if SOC_USB_SERIAL_JTAG_SUPPORTED
  return usb_serial_jtag_is_connected();   // a computer talks to the USB port (a charger doesn't)
#else
  return false;
#endif
}
static uint16_t autoOffSecs() { return autoOff == 0 ? (usbHost() ? 0 : 60) : AOFF_S[min((int)autoOff, 6)]; }
static void screenKeep() { screenActAt = millis(); }

static void setScreen(bool on) {
  if (on) screenActAt = millis();
  if (einkMode) return;              // paper: always "on"; who draws is decided by eink.h
  if (on == screenOn) return;
  screenOn = on;
  if (on) { gfx->displayOn(); applyBacklight(); redrawScreen(); }
  else { applyBacklight(); gfx->fillScreen(RGB565_BLACK); gfx->displayOff(); }
}

static void loadDisplayPrefs() {
  prefs.begin("lcd", true);
  brightness = prefs.getUChar("bri", 100);
  filterMode = prefs.getUChar("flt", 0);
  theme = prefs.getUChar("thm", 0) % NTHEMES;
  blPin = prefs.getChar("blp", -1);
  blActiveLow = prefs.getBool("bla", false);
  autoOff = prefs.getUChar("aof", 0);
  audioViz = min((int)prefs.getUChar("viz", 0), 2);
  dashClock = prefs.getBool("clk", false);
  bool bl3 = prefs.isKey("bl3");      // (the key's name is from when the pin was always GPIO3)
  prefs.end();
  if (hasScreen && !bl3) {   // once: the backlight pin of the board's own screen (board.h)
    if (blPin < 0) { blPin = BL_PIN; blActiveLow = BL_ACTIVE_LOW; }
    prefs.begin("lcd", false);
    prefs.putChar("blp", blPin);
    prefs.putBool("bla", blActiveLow);
    prefs.putBool("bl3", true);
    prefs.end();
  }
  applyTheme();
}

static void saveDisplayPrefs() {
  prefs.begin("lcd", false);
  prefs.putUChar("bri", brightness);
  prefs.putUChar("flt", filterMode);
  prefs.putUChar("thm", theme);
  prefs.putChar("blp", blPin);
  prefs.putBool("bla", blActiveLow);
  prefs.putUChar("aof", autoOff);
  prefs.putUChar("viz", audioViz);
  prefs.putBool("clk", dashClock);
  prefs.end();
}

// Reads the panel ID (command 04h) by bit-banging the bus, with the data line
// pulled up and then down. If the two reads differ, nothing is wired to the
// line (it just follows the pull): no screen. Many small panels never answer
// reads and the SD slot pull-ups hold the line high, so "same value" (even all
// ones) counts as "screen present"; the web UI can force either choice.
static uint32_t readPanelId(bool pullUp) {
  pinMode(LCD_CS, OUTPUT); pinMode(LCD_DC, OUTPUT); pinMode(PIN_SCK, OUTPUT); pinMode(PIN_MOSI, OUTPUT);
  if (!SD_OWN_BUS) { pinMode(SD_CS, OUTPUT); digitalWrite(SD_CS, HIGH); }   // keep the card quiet (same bus)
  digitalWrite(PIN_SCK, LOW);
  digitalWrite(LCD_DC, LOW);
  digitalWrite(LCD_CS, LOW);
  for (int i = 7; i >= 0; i--) {
    digitalWrite(PIN_MOSI, (0x04 >> i) & 1);
    delayMicroseconds(2); digitalWrite(PIN_SCK, HIGH); delayMicroseconds(2); digitalWrite(PIN_SCK, LOW);
  }
  digitalWrite(LCD_DC, HIGH);
  pinMode(PIN_MOSI, pullUp ? INPUT_PULLUP : INPUT_PULLDOWN);
  delayMicroseconds(20);
  uint32_t v = 0;
  for (int i = 0; i < 25; i++) {      // 1 dummy clock + 24 bits of ID
    digitalWrite(PIN_SCK, HIGH); delayMicroseconds(3);
    v = (v << 1) | digitalRead(PIN_MOSI);
    digitalWrite(PIN_SCK, LOW); delayMicroseconds(3);
  }
  digitalWrite(LCD_CS, HIGH);
  pinMode(PIN_MOSI, OUTPUT);
  return v & 0xFFFFFF;
}

static bool detectPanel() {
  pinMode(LCD_RST, OUTPUT);
  digitalWrite(LCD_RST, HIGH); delay(5);
  digitalWrite(LCD_RST, LOW); delay(20);
  digitalWrite(LCD_RST, HIGH); delay(150);
  uint32_t a = readPanelId(true), b = readPanelId(false);
  Serial.printf("screen check: id %06lX / %06lX\n", (unsigned long)a, (unsigned long)b);
  panelId = a;
  return a == b;
}

#include "eink.h"

static void initDisplay() {
  scap::stop(); scap::tft = nullptr;     // a new screen (settings): the recorder starts again with it
  if (hasScreen && lcd.drv == 2) {   // e-ink: drawing goes to a canvas in RAM (eink.h)
    einkMode = eink::begin(lcd.w, lcd.h, lcd.rot);
    lcdOk = einkMode;
    if (einkMode) {
      gfx = eink::nullG;               // until the first process says what it draws (eink::procChanged)
      W = gfx->width(); H = gfx->height();
      HDR = H >= 150 ? 14 : 11; COLS = min(W / 6, MAXCOLS); ROWS = (H - HDR) / LINE_H;
      return;
    }
    hasScreen = false;               // no memory for the canvas: carry on without a screen
  }
  if (!hasScreen) {
    gfx = new NullGFX(160, 80);
    gfx->begin();
    lcdOk = false;
    W = 160; H = 80; HDR = 11; COLS = 26; ROWS = (H - HDR) / LINE_H;
    return;
  }
  if (lcd.drv == 1)
    gfx = new Arduino_ST7789(bus, LCD_RST, lcd.rot, lcd.ips, lcd.w, lcd.h, lcd.c1, lcd.r1, lcd.c2, lcd.r2);
  else
    gfx = new Arduino_ST7735(bus, LCD_RST, lcd.rot, lcd.ips, lcd.w, lcd.h, lcd.c1, lcd.r1, lcd.c2, lcd.r2, lcd.bgr);
  lcdOk = gfx->begin(lcd.drv == 1 ? 40000000 : 27000000);
  scap::tft = (Arduino_TFT *)gfx;
  W = gfx->width();
  H = gfx->height();
  HDR = H >= 150 ? 14 : 11;
  COLS = min(W / 6, MAXCOLS);
  ROWS = (H - HDR) / LINE_H;
}

// Frame on the outermost pixels, corner marks and R/G/B/W stripes:
// tells at a glance if size, offsets, inversion and colour order are right.
static void drawTestPattern() {
  static bool onPaper = false;
  if (einkMode && !onPaper) {           // e-ink: the same pattern on the canvas, then a refresh
    onPaper = true;
    eink::testPattern(drawTestPattern);
    onPaper = false;
    return;
  }
  if (osProc && osProc->yieldScreen) osProc->yieldScreen();
  gfx->fillScreen(RGB565_BLACK);
  gfx->drawRect(0, 0, W, H, RGB565_WHITE);
  gfx->drawRect(1, 1, W - 2, H - 2, RGB565_YELLOW);
  gfx->fillRect(0, 0, 6, 6, RGB565_RED);            // top-left = red square
  gfx->fillRect(W - 6, H - 6, 6, 6, RGB565_GREEN);  // bottom-right = green square
  int sw = (W - 8) / 4, sy = H / 2, sh = max(6, H / 6);
  const uint16_t col[] = {RGB565_RED, RGB565_GREEN, RGB565_BLUE, RGB565_WHITE};
  const char *lab[] = {"R", "G", "B", "W"};
  gfx->setTextSize(1);
  for (int i = 0; i < 4; i++) {
    gfx->fillRect(4 + i * sw, sy, sw, sh, col[i]);
    gfx->setTextColor(i == 3 ? RGB565_BLACK : RGB565_WHITE);
    gfx->setCursor(4 + i * sw + sw / 2 - 3, sy + sh / 2 - 4);
    gfx->print(lab[i]);
  }
  gfx->setTextColor(RGB565_WHITE);
  gfx->setCursor(8, 9);
  gfx->printf("%dx%d %s", W, H, lcd.drv ? "ST7789" : "ST7735");
  gfx->setCursor(8, sy + sh + 4);
  gfx->printf("off %d,%d inv%d bgr%d", lcd.c1, lcd.r1, lcd.ips, lcd.bgr);
}

static String jsonEsc(const String &s) {
  String o;
  for (char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 0x20) o += ' ';
    else o += c;
  }
  return o;
}

bool CaptiveDNS::ours(const String &n) {
  if (n == hostName || n == hostName + ".local" || n == hostName + ".lan") return true;
  static const char *PROBES[] = {
    "connectivitycheck.gstatic.com", "connectivitycheck.android.com", "clients1.google.com", "clients3.google.com",
    "www.google.com", "play.googleapis.com", "connectivitycheck.platform.hicloud.com", "connect.rom.miui.com",
    "captive.apple.com", "www.apple.com", "www.appleiphonecell.com", "www.itools.info", "www.ibook.info",
    "www.airport.us", "www.thinkdifferent.us", "www.msftconnecttest.com", "www.msftncsi.com", "dns.msftncsi.com",
    "ipv6.msftconnecttest.com", "detectportal.firefox.com", "nmcheck.gnome.org", "connectivity-check.ubuntu.com",
    "network-test.debian.org", "connectivity.samsung.com.cn"};
  for (auto p : PROBES) if (n == p) return true;
  return false;
}
void CaptiveDNS::processNextRequest() {
  int len = u.parsePacket();
  if (len <= 0) return;
  uint8_t q[300];
  if (len > (int)sizeof q) { u.flush(); return; }
  len = u.read(q, sizeof q);
  if (len < 17 || (q[2] & 0x80) || q[4] || q[5] != 1) return;   // only plain queries with one question
  String name;
  int p = 12;
  while (p < len && q[p]) {
    int l = q[p];
    if (l > 63 || p + 1 + l >= len) return;
    if (name.length()) name += '.';
    for (int i = 0; i < l; i++) name += (char)tolower(q[p + 1 + i]);
    p += 1 + l;
  }
  p++;
  if (p + 4 > len) return;
  uint16_t qtype = (q[p] << 8) | q[p + 1];
  int qend = p + 4;
  bool mine = ours(name), a = mine && qtype == 1;
  uint8_t r[320];
  memcpy(r, q, qend);
  r[2] = 0x84 | (q[2] & 0x79);                 // answer, authoritative, same opcode / recursion flag
  r[3] = mine ? 0x00 : 0x03;                   // ok / "no such name"
  r[6] = 0; r[7] = a; r[8] = r[9] = r[10] = r[11] = 0;
  int n = qend;
  if (a) {
    const uint8_t ans[] = {0xC0, 0x0C, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4};
    memcpy(r + n, ans, sizeof ans);
    n += sizeof ans;
    for (int i = 0; i < 4; i++) r[n++] = ip[i];
  }
  u.beginPacket(u.remoteIP(), u.remotePort());
  u.write(r, n);
  u.endPacket();
}

// ---------- Network: hotspot OR home Wi-Fi, with fallback ----------
// Hotspot channel. It follows the boards paired over ESP-NOW (nas_espnow.h):
// ESP-NOW only works when both sides are on the same channel.
static uint8_t apChannel = 1;
static const int AP_MAX_STA = 10;   // phones on the hotspot at once (Arduino's default is 4: too few for a quiz party)
// A board that shares one USB port with many modules (WIFI_TX_POWER in board.h): the radio's
// peaks a little lower, so the 5 V doesn't sag (a brownout resets the board).
static void wifiPower() {
#ifdef WIFI_TX_POWER
  WiFi.setTxPower(WIFI_TX_POWER);
#endif
}
static void startAP(bool keepSta) {
  WiFi.mode(keepSta ? WIFI_AP_STA : WIFI_AP);
  wifiPower();
  WiFi.softAP(apSsid, apPass.c_str(), apChannel, 0, AP_MAX_STA);
  delay(100);
  dnsOn = dns.start(53, "*", WiFi.softAPIP());
}

static void stopAP() {
  if (dnsOn) dns.stop();
  dnsOn = false;
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  wifiPower();
}

static void netBegin() {
  if (netMode == 1 && staSsid.length()) {
    WiFi.mode(WIFI_STA);
    wifiPower();
    WiFi.setAutoReconnect(true);
    WiFi.begin(staSsid.c_str(), staPass.c_str());
    netState = NET_JOINING;
    netSince = millis();
  } else {
    startAP(false);
    netState = NET_AP;
  }
}

static void goFallback() {
  WiFi.setAutoReconnect(false);   // retries are done by hand, only when nobody uses the hotspot
  startAP(true);
  netState = NET_FALLBACK;
  netRetryAt = millis() + 60000;
  Serial.printf("home Wi-Fi not reachable (%s, reason %d): fallback hotspot on\n", staWhy(), staReason);
}

static void netRetryNow() {           // "Try again now" on the page: the next tick tries
  if (netState == NET_FALLBACK) netRetryAt = millis();
}

static void netTick() {
  switch (netState) {
    case NET_JOINING:
      if (WiFi.isConnected()) { netState = NET_STA; netSince = 0; staReason = 0; }
      else if (millis() - netSince > 30000) goFallback();   // a weak network or a repeater can be slow
      break;
    case NET_STA:
      if (WiFi.isConnected()) netSince = 0;
      else if (!netSince) netSince = millis();
      else if (millis() - netSince > 30000) goFallback();   // network lost for 30 s
      break;
    case NET_FALLBACK:
      if (WiFi.isConnected()) {                             // home Wi-Fi is back
        stopAP();
        WiFi.setAutoReconnect(true);
        netState = NET_STA;
        netSince = 0;
        staReason = 0;
        Serial.println("home Wi-Fi back: hotspot off");
      } else if ((int32_t)(millis() - netRetryAt) >= 0) {
        // Trying to connect hops channels: the hotspot's users lose it for a few seconds. So with
        // somebody on it, only every 2 minutes, and never for a refused password (it won't change by
        // itself: the master fixes it, or taps "Try again now"). With nobody on it, every minute.
        bool busy = WiFi.softAPgetStationNum() > 0;
        if (!busy || !staBadPass()) WiFi.begin(staSsid.c_str(), staPass.c_str());
        netRetryAt = millis() + (busy ? 120000 : 60000);
      }
      break;
    default: break;
  }
}


// ---------- Process data on storage ----------
// Everything the system and the apps keep for themselves lives in one hidden
// folder, /.sys (the NAS doesn't list names starting with "."):
//   /.sys/apps/<id>  app data (Blue Radar logs...)   /.sys/checklists  /.sys/notes
//   /.sys/vault      the encrypted files               /.sys/devices     paired boards
// on the microSD (internal flash if there is no card).
static String appDir(const char *id) { return String("/.sys/apps/") + id; }
static bool appCanSave() { return sdOk || intOk; }
static fs::FS &appFS() { return sdOk ? (fs::FS &)SD : (fs::FS &)LittleFS; }
static const char *appStoreName() { return sdOk ? "microSD" : "internal memory"; }
// Creates every folder of `dir` ("/a/b/c") that doesn't exist yet.
static void mkdirs(fs::FS &f, const String &dir) {
  int i = 0;
  while ((i = dir.indexOf('/', i + 1)) > 0) {
    String p = dir.substring(0, i);
    if (!f.exists(p)) f.mkdir(p);
  }
  if (dir.length() > 1 && !f.exists(dir)) f.mkdir(dir);
}
// Up to `max` names of the entries of folder `path`, skipping the first `skip`.
// Folders are walked in small batches so that a folder with thousands of files
// never needs more than a few hundred bytes of RAM, and only 2 files are open.
static std::vector<String> childBatch(fs::FS *fsys, const String &path, size_t skip, size_t max = 24) {
  std::vector<String> out;
  File d = fsys->open(path);
  if (!d || !d.isDirectory()) return out;
  size_t i = 0;
  for (File c = d.openNextFile(); c && out.size() < max; c = d.openNextFile()) {
    if (i++ >= skip) out.push_back(baseName(c.name()));
    c.close();
  }
  d.close();
  return out;
}

static void rmrf(fs::FS *fsys, const String &path) {
  File f = fsys->open(path);
  if (!f) return;
  bool dir = f.isDirectory();
  f.close();
  if (!dir) { fsys->remove(path); storeChanged(); return; }
  String base = path == "/" ? "" : path;
  size_t stuck = 0;   // entries that could not be deleted stay at the front: skip them
  while (true) {
    std::vector<String> batch = childBatch(fsys, path, stuck);
    if (batch.empty()) break;
    for (auto &n : batch) {
      rmrf(fsys, base + "/" + n);
      if (fsys->exists(base + "/" + n)) stuck++;
    }
    delay(1);
  }
  if (path != "/") fsys->rmdir(path);
  storeChanged();
}
static void appMkdirs(const String &dir) { if (appCanSave()) mkdirs(appFS(), dir); }
// Service folders made by older versions in plain sight: moved into /.sys once.
static void sysMigrate(fs::FS &f) {
  static const char *M[][2] = {{"/.apps", "/.sys/apps"}, {"/Checklists", "/.sys/checklists"}, {"/Notes", "/.sys/notes"},
                               {"/Vault", "/.sys/vault"}, {"/devices", "/.sys/devices"}};
  for (auto &m : M)
    if (f.exists(m[0]) && !f.exists(m[1])) {
      mkdirs(f, "/.sys");
      Serial.printf("storage: %s -> %s %s\n", m[0], m[1], f.rename(m[0], m[1]) ? "moved" : "NOT moved");
    }
}

// ---------- Splash: the name scrolls by while a process starts, like opening an app on a phone ----------
static void appSplash(const char *verb, const char *name) {
  if (!hasScreen || einkMode) return;   // e-ink: nothing moves (eink.h shows the app's name)
  if (!screenOn) { screenOn = true; gfx->displayOn(); applyBacklight(); }
  int k = K(), ts = 3 * k;
  String n = name;
  n.toUpperCase();
  int tw = n.length() * 6 * ts, y = (H - 7 * ts) / 2;
  gfx->fillScreen(RGB565_BLACK);
  gfx->setTextWrap(false);
  gfx->setTextSize(k);
  gfx->setTextColor(C_MID, RGB565_BLACK);
  gfx->setCursor((W - (int)strlen(verb) * 6 * k) / 2, 3 * k);
  gfx->print(verb);
  const uint32_t dur = 1900;
  uint32_t t0 = millis();
  int lastX = W;
  gfx->setTextSize(ts);
  for (uint32_t t = 0; t <= dur; t = millis() - t0) {
    float p = t / (float)dur;
    int x = W - (int)((W + tw) * p);
    gfx->setTextColor(C_HI, RGB565_BLACK);
    gfx->setCursor(x, y);
    gfx->print(n);
    if (lastX > x) gfx->fillRect(x + tw, y, lastX - x + 1, 7 * ts, RGB565_BLACK);   // trail on the right
    lastX = x;
    gfx->fillRect(0, H - 4 * k, (int)(W * p), 3 * k, C_FG);
    delay(15);
  }
  gfx->fillScreen(RGB565_BLACK);
}

// ---------- The login travels across a process switch (= a reboot) ----------
static void carrySession() {
  prefs.begin("os", false);
  prefs.putString("tok", authAcc ? cookieToken() : String(""));
  prefs.putString("usr", authAcc ? authAcc->name : String(""));
  prefs.end();
}
static void restoreSession() {
  prefs.begin("os", false);
  String t = prefs.isKey("tok") ? prefs.getString("tok", "") : String("");
  String u = prefs.isKey("usr") ? prefs.getString("usr", "") : String("");
  if (prefs.isKey("tok")) prefs.remove("tok");
  if (prefs.isKey("usr")) prefs.remove("usr");
  prefs.end();
  Account *a = findAccount(u);
  if (t.length() && a && a != &guest) sessions[0] = {t, u, millis()};
}
