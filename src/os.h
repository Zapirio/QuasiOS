// QuasiOS - process table, boot and main loop.
//
// One process at a time. The default process is the NAS; the others are
// "apps" that get the whole board. Switching is live (doSwitch: the old
// process frees what it took, the web server is rebuilt); the Wi-Fi Extender
// reboots, and Bluetooth apps go through the loader to QuasiOS-BT (runtime.h).
//
// RAM bookkeeping: the boot measures what each service costs (screen, storage,
// accounts, Wi-Fi, mDNS, the process itself) and /os/info and the "mem" console
// command show it, with the free heap, its lowest point and the largest block.
//
// Safety: if a process fails to start 3 boots in a row the board goes back to
// the default process; a crash is remembered (which process, and why) and
// shown in /os/info. Holding BOOT for 3 s goes back to the default process.
//
// USB serial console: the terminal commands (runCommand, "help"), rx (receive
// a file), and the USB Transfer protocol (usbxfer.h) when its page connects.
// Included by main.cpp after all the processes.
#pragma once


// cat: group in the apps page. Order here = order on the page.
static const Proc PROCS[] = {
#ifndef QUASIOS_BT   // QuasiOS-BT (Blue Radar with Bluetooth, runtime.h) has only Blue Radar
  {"nas", "QuasiOS", "&#128190;", "Your files on the network: web page, network drive, board screen.",
   -1, "#00ff41", SVC_SD | SVC_LFS | SVC_MDNS | SVC_NTP, 4,   // a video on the LCD + a stream + a folder listing
   nas::start, nas::tick, nas::stop, nasRedraw, nas::yieldScreen, nas::button, "", 0},
  // ---- Basic
  {"clock", "Clock", "&#9200;", "Timer and stopwatch on the phone and big on the board's screen; with a screen, also the clock (date and time from your phone).",
   4, "#f08c1e", SVC_MDNS | SVC_NTP, 0, clk::start, clk::tick, clk::stop, clk::redraw, nullptr, clk::button, "Basic", 0},
  {"checklist", "To Do", "&#9989;", "Things to do and lists to tick off (the shopping), with due dates if you like: reminded on the home and on the screen.",
   6, "#ffd400", SVC_SD | SVC_MDNS, 2, ck::start, ck::tick, ck::stop, ck::redraw, nullptr, ck::button, "Basic", 0, PF_BGFILES},
  // ---- Office
  {"notes", "Noticine", "&#128221;", "Little notes with bold, italic, underline and strikethrough, saved on the microSD.",
   8, "#b26bff", SVC_SD | SVC_MDNS, 2, notes::start, notes::tick, notes::stop, notes::redraw, nullptr, nullptr, "Office", 0, PF_BGFILES},
  {"numerini", "Numerini", "&#129518;", "Simple sums with a tag on every number: money, percentages, dates and times. Saved as a CSV file.",
   10, "#aaf028", SVC_SD | SVC_MDNS, 2, nm::start, nm::tick, nm::stop, nm::redraw, nullptr, nullptr, "Office", 0, PF_BGFILES},
#endif
  // ---- Connections
  {"blueradar", "Blue Radar", "&#128225;",
   "Bluetooth and Wi-Fi scanner: nearby devices and networks with signal and distance, and the devices on your home network. Logged to the microSD.",
   1, "#3d8bff", SVC_SD | SVC_MDNS | SVC_NTP | SVC_BLE, 2, br::start, br::tick, br::stop, br::redraw, nullptr, nullptr, "Connections", HW_SDCARD},
#ifndef QUASIOS_BT
  {"extender", "Wi-Fi Extender", "&#127753;", "The board repeats your home Wi-Fi with its hotspot: devices far from the router get internet.",
   3, "#ff50aa", SVC_MDNS | SVC_NTP | SVC_OWNNET, 0, wx::start, wx::tick, wx::stop, wx::redraw, nullptr, nullptr, "Connections", 0},
  // ---- File and Media
  {"transfer", "Phone to SD", "&#128242;", "Copy files from the phone to the microSD, checked one by one. Two ways: photos and videos sorted by month and year (you pick the months), or any files you choose yourself.",
   9, "#00e6aa", SVC_SD | SVC_MDNS, 4, xf::start, xf::tick, xf::stop, xf::redraw, nullptr, nullptr, "File and Media", HW_SDCARD},
  {"vault", "Vault", "&#128272;", "An encrypted folder on the microSD (AES-256): without the password nobody reads the files, not even their names.",
   5, "#ff2020", SVC_SD | SVC_MDNS, 3, vlt::start, vlt::tick, vlt::stop, vlt::redraw, nullptr, nullptr, "File and Media", HW_SDCARD},
  {"backup", "Backup", "&#128230;", "The whole microSD in one ZIP file, saved on your phone or computer: everything, or only what is new since the last time.",
   7, "#00e5ff", SVC_SD | SVC_MDNS | SVC_NTP, 4, bk::start, bk::tick, bk::stop, bk::redraw, nullptr, nullptr, "File and Media", HW_SDCARD},
#endif
};
static const int NPROCS = sizeof PROCS / sizeof PROCS[0];
static const Proc *const DEFAULT_PROC = &PROCS[0];

// Folder where an app keeps what it saves ("" = nothing), for the "files" link of the NAS.
static String procDataDir(const Proc &p) {
  if (!strcmp(p.id, "blueradar")) return appDir(p.id);
  if (!strcmp(p.id, "checklist")) return "/.sys/checklists";
  if (!strcmp(p.id, "notes")) return "/.sys/notes";
  if (!strcmp(p.id, "numerini")) return "/.sys/numerini";
  if (!strcmp(p.id, "transfer")) return "/Phone";
  return "";
}

static const Proc *findProc(const String &id) {
  for (auto &p : PROCS) if (id == p.id) return &p;
  return nullptr;
}
bool qs::isBuiltin(const String &id) { return findProc(id) != nullptr; }
#include "runtime.h"
// A built-in app, or a script app "@<id>" installed on the microSD (it must be
// able to run: its app.json is fine and the master approved its permissions).
// err: why not. Never re-points the script app that is running.
static void startServices(uint16_t n);
static const Proc *findAnyProc(const String &id, String &err) {
  if (const Proc *p = findProc(id)) return p;
  if (!id.startsWith("@")) { err = "Unknown app"; return nullptr; }
#ifdef QUASIOS_BT
  err = "Close the app first";                 // QuasiOS-BT runs one Bluetooth app per start
  return nullptr;
#else
  if (qs::isMine(osProc)) { err = "Close the app that is running first"; return nullptr; }
  if (!sdOk) startServices(SVC_SD);
  qs::Manifest m;
  if (!sdOk || !qs::chooseChecked(id.substring(1), m)) { err = (m.name.length() ? m.name : id.substring(1)) + " can't open: " + (sdOk ? m.err : String("no microSD")); return nullptr; }
  if (!qs::approved(m)) { err = "Approve the permissions of " + m.name + " first"; return nullptr; }
  if (m.perms & qs::PM_BLUETOOTH) if (const char *x = rt::btMissing()) { err = m.name + " uses Bluetooth: " + x; return nullptr; }
  return &qs::proc;
#endif
}

// Bluetooth memory is kept only when the next process needs it (the Arduino
// core frees it before setup() otherwise). Read straight from NVS: this runs
// before setup().
extern "C" bool bleInUse(void) {
#ifdef QUASIOS_BT
  return true;           // QuasiOS-BT is Blue Radar: always Bluetooth
#else
  return false;          // QuasiOS has no Bluetooth (Blue Radar runs as QuasiOS-BT)
#endif
}

// ---------- which process to run ----------
static String crashNote;          // last crash: "<process>: <reason>"
static const char *resetName(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_PANIC: return "crash (panic)";
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return "froze (watchdog)";
    case ESP_RST_BROWNOUT: return "power too low (brownout)";
    default: return nullptr;   // normal start / reboot
  }
}

static const Proc *bootProc() {
  prefs.begin("os", false);
  String id = prefs.isKey("run") ? prefs.getString("run", "") : String("");
  const Proc *p = findProc(id);
  if (!p && id.startsWith("@")) { qs::choose(id.substring(1), prefs.getString("runname", "")); p = &qs::proc; }   // app.json is read once the card is up
  if (!p) p = DEFAULT_PROC;
  const char *why = resetName(esp_reset_reason());
  if (why) prefs.putString("crash", String(p->name) + ": " + why);
  crashNote = prefs.isKey("crash") ? prefs.getString("crash", "") : String("");
  if (p != DEFAULT_PROC) {
    uint8_t boots = prefs.getUChar("boots", 0) + 1;
    prefs.putUChar("boots", boots);
    if (boots > 3) {
      Serial.printf("os: %s failed to start 3 times, back to %s\n", p->name, DEFAULT_PROC->name);
      prefs.remove("run");
      p = DEFAULT_PROC;
    }
  }
  prefs.end();
  return p;
}
static void setBootProc(const Proc *p) {
  prefs.begin("os", false);
  if (p && p != DEFAULT_PROC) { prefs.putString("run", p->id); prefs.putString("runname", p->name); prefs.putUChar("boots", 0); }
  else if (prefs.isKey("run")) prefs.remove("run");
  prefs.end();
}

// ---------- RAM bookkeeping ----------
struct MemMark { const char *what; int32_t bytes; };
static MemMark memMarks[10];
static int nMarks = 0;
static uint32_t memLast = 0, heapAtBoot = 0;
static void memMark(const char *what) {
  uint32_t f = ESP.getFreeHeap();
  if (nMarks < 10) memMarks[nMarks++] = {what, (int32_t)memLast - (int32_t)f};
  memLast = f;
}
static void memReport() {
  con->printf("os: RAM at boot %lu B, used by:", (unsigned long)heapAtBoot);
  for (int i = 0; i < nMarks; i++) con->printf("  %s %.1f KB", memMarks[i].what, memMarks[i].bytes / 1024.0f);
  con->printf("\nos: free %lu B, lowest %lu B, largest block %lu B\n", (unsigned long)ESP.getFreeHeap(),
                (unsigned long)ESP.getMinFreeHeap(), (unsigned long)ESP.getMaxAllocHeap());
  if (ESP.getPsramSize())   // boards with PSRAM (board.h): big buffers go there by themselves
    con->printf("os: PSRAM %lu KB, free %lu KB\n", (unsigned long)ESP.getPsramSize() / 1024, (unsigned long)ESP.getFreePsram() / 1024);
}

// ---------- switching process ----------
static const Proc *switchTo = nullptr;
static uint32_t switchAt = 0;
static void osSwitch(const Proc *p, uint32_t delayMs) { switchTo = p; switchAt = millis() + delayMs; }
#include "autom.h"   // Q Automate: rules checked here whatever app runs (it opens apps: after osSwitch)
// Most switches happen live: the old process stops and frees what it took,
// the web server is rebuilt empty (its routes belonged to the old process) and
// the new process starts. The Wi-Fi stays up, so phones stay connected.
// A reboot is still needed when the Bluetooth memory is involved (kept or
// released only before setup()), when a process sets up the Wi-Fi itself
// (the extender), or when the heap is too fragmented for the next one.
static const uint8_t SD_FILES = 5;   // the same for every process, so a live switch needs no remount
static bool mdnsOn = false, ntpOn = false, ntpWant = false;
#include "term_html.h"
#include "screen_html.h"
#ifndef QUASIOS_BT
#include "usb_html.h"
#endif
static void runCommand(const String &raw, String &cwd, bool web);
static void osRoutes();
static void osServices();
static bool needsReboot(const Proc *a, const Proc *b) { return ((a->needs | b->needs) & (SVC_BLE | SVC_OWNNET)) != 0; }
static void startServices(uint16_t n) {   // whatever the next process needs (SVC_*) and isn't running yet
  if ((n & SVC_SD) && !sdOk) {
    sdOk = sdMount(20000000, "/sd", SD_FILES);   // board.h: SPI or the SD bus, a slower try if needed
    if (sdOk) {                                  // the card's volume label, e.g. "microSD: FOTO"
      char lab[24] = {0};
      if (f_getlabel("0:", lab, nullptr) == FR_OK) { sdName = lab; sdName.trim(); }
      sysMigrate(SD);
    }
  }
  if (((n & SVC_LFS) || ((n & SVC_SD) && !sdOk)) && !intOk) {
    intOk = LittleFS.begin(true, "/littlefs", SD_FILES);
    if (intOk) sysMigrate(LittleFS);
  }
  if ((n & SVC_MDNS) && !mdnsOn && MDNS.begin(hostName.c_str())) { MDNS.addService("http", "tcp", 80); mdnsOn = true; }
  if (n & SVC_NTP) ntpWant = true;               // started by ntpTick, once on the home Wi-Fi
}
// The clock from the internet (re-synced every hour by itself), started only after a first name
// lookup: the Arduino core's first lookup after getting an address clears lwIP's DNS cache without
// lwIP's lock, and if SNTP is waiting for its server's address right then, that crashes the board
// ("Required to lock TCPIP core functionality", seen with an HTTPS call of Weather at the start).
// Done first, in a small task (it can take seconds), with SNTP not running: nothing to clear.
static volatile uint8_t ntpPrime = 0;            // 0 not yet, 1 looking up, 2 done
static void ntpPrimeTask(void *) {
  IPAddress ip;
  Network.hostByName("pool.ntp.org", ip);
  ntpPrime = 2;
  vTaskDelete(nullptr);
}
static void ntpTick() {
  if (!ntpWant || ntpOn || !WiFi.isConnected()) return;
  if (ntpPrime == 0) { ntpPrime = 1; if (xTaskCreate(ntpPrimeTask, "ntp1", 4096, nullptr, 1, nullptr) != pdPASS) ntpPrime = 2; return; }
  if (ntpPrime != 2) return;
  configTzTime(tzSaved().c_str(), "pool.ntp.org", "time.google.com");
  ntpOn = true;
}
// Hardware the process needs and the board doesn't have (nullptr = all there).
static const char *missingHw(const Proc &p) {
#ifndef QUASIOS_BT
  if (!strcmp(p.id, "blueradar")) { if (!sdOk) startServices(SVC_SD); if (const char *m = rt::btMissing()) return m; }
#endif
  if ((p.hw & HW_SCREEN) && !hasScreen) return "it needs the board's screen, and no screen is connected";
  if ((p.hw & HW_SCREEN) && einkMode && !(p.flags & PF_EINK)) return "it needs a colour screen (LCD): it can't draw on this board's e-ink";
  if ((p.hw & HW_MIC) && !aud::micPresent()) return "it needs a microphone on the board (Settings > Advanced settings > Board audio)";
  if ((p.hw & HW_SPEAKER) && !aud::speakerPresent()) return "it needs a speaker on the board (Settings > Advanced settings > Board audio)";
  if ((p.hw & HW_SDCARD) && !sdOk) {
    startServices(SVC_SD);                     // maybe the card is there but this process didn't mount it
    if (!sdOk) return "it needs a microSD card in the board";
  }
  return nullptr;
}

// Survives a software restart (not a power-off): set when the restart only switches app.
static RTC_NOINIT_ATTR uint32_t appSwitchBoot;
static const uint32_t APP_SWITCH_MAGIC = 0x51A5B007;
static void doSwitch() {
  const Proc *to = switchTo;
  switchTo = nullptr;
#ifdef QUASIOS_BT
  // QuasiOS-BT only has Blue Radar: any switch means back to QuasiOS, through the loader
  if (!sdOk) startServices(SVC_SD);
  appSplash("BACK TO", "QuasiOS");
  osProc->stop();
  setBootProc(DEFAULT_PROC);                   // QuasiOS starts with the NAS
  if (!rt::toQuasi()) {
    Serial.printf("runtime: %s\n", rt::err.c_str());
    if (hasScreen) {                           // why, on the board's screen
      gfx->fillScreen(RGB565_BLACK);
      gfx->setTextSize(1);
      gfx->setTextColor(RGB565_RED);
      gfx->setCursor(2, 2);
      gfx->print("CAN'T GO BACK");
      gfx->setTextColor(C_FG);
      gfx->setCursor(0, 14);
      gfx->print(rt::err);
    }
    delay(5000);
    osProc->start();
  }
  return;
#else
  bool btApp = false;                          // a script app that uses Bluetooth: it runs on QuasiOS-BT
  if (qs::isMine(to)) { qs::Manifest m; btApp = qs::loadManifest(String(to->id).substring(1), m) && (m.perms & qs::PM_BLUETOOTH); }
  if (!strcmp(to->id, "blueradar") || btApp) {  // Blue Radar and Bluetooth apps are QuasiOS-BT, on the microSD
    if (!sdOk) startServices(SVC_SD);
    Serial.printf("runtime: opening %s (QuasiOS-BT)\n", to->name);
    appSplash("LAUNCHING", to->name);
    setBootProc(btApp ? to : DEFAULT_PROC);    // what QuasiOS-BT starts (no "run" = Blue Radar)
    carrySession();
    osProc->stop();
    if (!rt::toBt()) {                         // didn't happen: say why, carry on
      Serial.printf("runtime: %s\n", rt::err.c_str());
      setBootProc(osProc);
      osProc->start();
    }
    return;
  }
  rt::err = "";
#endif
  bool reboot = needsReboot(osProc, to);
  Serial.printf("os: %s -> %s (%s)\n", osProc->name, to->name, reboot ? "restart" : "live");
  osProc->stop();
  setBootProc(to);
  if (to->theme >= 0) { theme = to->theme; applyTheme(); }   // splash in the colour of the next one
  else loadDisplayPrefs();
  if (hasScreen) setScreen(true);     // an app starts: show it
  appSplash(to == DEFAULT_PROC ? "BACK TO" : "LAUNCHING", to->name);
  if (!reboot && ESP.getMaxAllocHeap() < 90000) { reboot = true; Serial.println("os: heap too fragmented, restarting instead"); }
  if (reboot) { server.stop(); appSwitchBoot = APP_SWITCH_MAGIC; ESP.restart(); }
  server.~WebServer();                         // frees every route and handler of the old process
  new (&server) WebServer(80);
  gfx->setFont((const GFXfont *)nullptr);      // the NAS text viewer may have left its font on
  gfx->setTextSize(1);
  gfx->fillScreen(RGB565_BLACK);
  startServices(to->needs);
  osProc = to;
  osRoutes();
  osServices();
  if (einkMode) eink::procChanged();
  osProc->start();
  server.begin();
  Serial.printf("os: %s running, free %lu B, largest block %lu B\n", to->name, (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getMaxAllocHeap());
}

// ---------- background services: on behind every app ----------
// Phase 1: the paired boards (their HTTP API and ESP-NOW, nas_devices.h). Not with
// the apps that set up the Wi-Fi themselves (Wi-Fi Extender), nor in QuasiOS-BT.
static bool bgDevices() {
#ifdef QUASIOS_BT
  return false;
#else
  return !(osProc->needs & SVC_OWNNET);
#endif
}
// Phase 2: the network drive (WebDAV) and the download links stay on behind the apps
// that declare PF_BGFILES, if the master leaves it on (os/bgf, Settings > Network drive).
// Low memory: "busy, retry" (bgLowRam); a long transfer gives the app its turns (bgYield).
static bool bgFiles = true;
static bool bgFilesNow() {
#ifdef QUASIOS_BT
  return false;
#else
  return bgFiles && osProc != DEFAULT_PROC && (osProc->flags & PF_BGFILES);
#endif
}
static void osServices() {
#ifndef QUASIOS_BT
  if (bgDevices()) devs::serviceRoutes();
  bgGuard = bgFilesNow();
  bgYield = nullptr;
  if (bgGuard) bgYield = [] { if (osProc->tick) osProc->tick(); };
  if (bgGuard) {
    server.addHandler(new DavHandler());
    server.on("/dl", handleDownload);
    server.on("/raw", handleRaw);
  }
#endif
}
static void osBgTick() {
#ifndef QUASIOS_BT
  if (bgDevices()) { devs::tick(); nlink::tick(); }
#endif
}

// ---------- who may use the app that is running ----------
// The id of the running app as the accounts name it ("clock", "@image-compressor").
static String runningAppId() {
#ifndef QUASIOS_BT
  if (qs::isMine(osProc)) return "@" + qs::appId;
#endif
  return osProc->id;
}
// The first handler: while an app runs, its page and API answer only to whom may use it
// (Settings > Accounts). The system (/os/: logging in, the style, closing the app), the network
// drive, the downloads and the paired boards stay as they are (they have their own rules), and
// so do the keys of script apps' pages (/app/api, /app/fs: checked with the key's account).
// It also notices a device that comes to an app left open on another one (a phone put in a
// pocket): if nobody used the app for a minute, "/" asks that device what it wants, the NAS
// or the app (?stay=1). Nothing is closed by itself: some apps work with nobody watching.
class AppGate : public RequestHandler {
  uint32_t appIp = 0, appAt = 0;               // the device that used the app last, and when
  const Proc *appOf = nullptr;                 // ... of this app
  bool pick = false;                           // this request gets the question
  static bool open(const String &uri) {
    return uri.startsWith("/os/") || uri.startsWith("/dev/") || uri == "/dav" || uri.startsWith("/dav/") || uri == "/dl" || uri == "/raw" ||
           uri.startsWith("/app/api/") || uri.startsWith("/app/fs/") || uri == "/app/mic" || uri == "/usb.html" ||
           uri == "/favicon.ico" || uri.startsWith("/apple-touch-icon");   // the browser's icons, whatever runs
  }
  bool shut(const String &uri) {
    pick = false;
    if (osProc != appOf) { appOf = osProc; appIp = 0; }   // another app: whoever comes first is its user
    if (osProc == DEFAULT_PROC) return false;
    String host = server.hostHeader();          // a phone's "is there internet?" probe: the captive portal answers it
    if (dnsOn && host != WiFi.softAPIP().toString() && !host.startsWith(hostName)) return false;
    bool used = !uri.startsWith("/os/") && !uri.startsWith("/dev/") && uri != "/dav" && !uri.startsWith("/dav/");
    uint32_t ip = (uint32_t)server.client().remoteIP();
    bool other = uri == "/" && appIp && ip != appIp && millis() - appAt > 60000 && !server.hasArg("stay");
    if (used && !other) { appIp = ip; appAt = millis(); }
    if (open(uri)) return false;
    checkAuth();
    if (isolatedReq && uri.startsWith("/app/")) return false;   // a script app's own page files (its data needs its key)
    if (!isMasterReq() && !appAllowed(authAcc ? authAcc : &guest, runningAppId())) return true;
    pick = other;
    return pick;
  }
 public:
  bool canHandle(WebServer &, HTTPMethod, const String &uri) override { return shut(uri); }
  bool canUpload(WebServer &, const String &uri) override { return shut(uri); }
  bool canRaw(WebServer &, const String &uri) override { return shut(uri); }
  void upload(WebServer &, const String &, HTTPUpload &) override {}   // the data goes nowhere
  void raw(WebServer &, const String &, HTTPRaw &) override {}
  bool handle(WebServer &s, HTTPMethod, const String &uri) override {
    s.sendHeader("X-Content-Type-Options", "nosniff");
    s.sendHeader("Cache-Control", "no-store");
    String n = jsonEsc(osProc->name);
    n.replace("<", "\\u003c");                 // never "</script>" inside the script
    if (pick) {                                 // an app left open on another device: the NAS, or the app?
      uint32_t idle = (millis() - appAt) / 60000;
      s.send(200, "text/html", String("<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
        "<title>QuasiPC</title><link rel=\"stylesheet\" href=\"/os/app.css?1\"></head><body><div class=\"wrap\"><div class=\"card\" style=\"text-align:center\">"
        "<div style=\"font-size:3em\">&#128241;</div><h2 id=\"t\"></h2><p class=\"mut\" id=\"m\"></p>"
        "<div class=\"btns\" style=\"flex-direction:column\"><button class=\"btn pri\" id=\"nas\">&#127968; Close it and open the NAS</button>"
        "<button class=\"btn\" id=\"keep\"></button></div></div></div>"
        "<script src=\"/os/app.js?1\"></script><script>const N=\"") + n + "\",I=" + String(idle) + ";"
        "$('t').textContent=N+' is open';$('m').textContent='It was opened on another device'+(I?', not used for '+(I<60?I+' min':Math.floor(I/60)+' h'):'')+'.';"
        "$('keep').textContent='Use '+N+' here';$('keep').onclick=()=>location.replace('/?stay=1');"
        "$('nas').onclick=async()=>{if(await post('/os/exit',1)==null)return;$('bye').classList.remove('hide');"
        "setTimeout(function poll(){fetch('/os/ping',{cache:'no-store',signal:AbortSignal.timeout?AbortSignal.timeout(2500):null}).then(r=>r.json()).then(j=>j.proc=='nas'?location.replace('/'):setTimeout(poll,700)).catch(()=>setTimeout(poll,1200))},1500)};"
        "shell(N)</script></body></html>");
      return true;
    }
    bool page = uri == "/" || uri == "/app/page";
    if (!page) { s.send(403, "text/plain", "You may not use this app: ask the master"); return true; }
    s.send(403, "text/html", String("<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
      "<title>QuasiPC</title><link rel=\"stylesheet\" href=\"/os/app.css?1\"></head><body><div class=\"wrap\"><div class=\"card\" style=\"text-align:center\">"
      "<div style=\"font-size:3em\">&#128274;</div><h2 id=\"t\"></h2><p class=\"mut\">The QuasiPC is running this app, and your account may not use it. "
      "Log in with one that may, or ask the master to allow it (Settings &rarr; Accounts).</p></div></div>"
      "<script src=\"/os/app.js?1\"></script><script>const N=\"") + n + "\";document.getElementById('t').textContent=N;"
      "shell(N);window.onLogin=()=>location.reload()</script></body></html>");
    return true;
  }
};

// ---------- system web API (every process has it) ----------
// Screen sharing (the Screen Recorder's "Share screen" switch, NVS "scap"/"share"): while on,
// /os/screen.bmp answers anyone on the network, no login (for a headless recorder).
static int8_t scapShareCache = -1;
static bool scapShared() {
  if (scapShareCache < 0) { prefs.begin("scap", true); scapShareCache = prefs.getBool("share", false); prefs.end(); }
  return scapShareCache == 1;
}
static void scapShare(bool on) {
  prefs.begin("scap", false); prefs.putBool("share", on); prefs.end();
  scapShareCache = on;
}

static void osRoutes() {
  server.addHandler(new AppGate());   // first: checked before the app's own routes
#ifndef QUASIOS_BT
  autom::hookRoute();                 // Q Automate's calls from outside (404 unless turned on)
#endif
  static const char *hdrs[] = {"Range", "Depth", "Destination", "Overwrite", "Transfer-Encoding", "Cookie", "Content-Length", "X-Args", "Origin", "If-None-Match"};
  server.collectHeaders(hdrs, 10);
  server.onNotFound([] {
    // Captive portal: phones probe some "is there internet?" URL right after
    // joining the hotspot; redirecting it makes them open the page by themselves.
    String host = server.hostHeader();
    if (dnsOn && host != WiFi.softAPIP().toString() && !host.startsWith(hostName)) {
      server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/", true);
      server.send(302, "text/plain", "");
      return;
    }
    server.send(404, "text/plain", "Not found");
  });
  appShellRoutes();   // style and script shared by the pages, taps (screen saver) and phone clock
  // the terminal: the console commands from the phone, master only
#ifndef QUASIOS_BT
  // the USB Transfer page, as a file to save and open in Chrome / Edge (usbxfer.h)
  server.on("/usb.html", [] {
    trackClient();
    server.sendHeader("Content-Disposition", "attachment; filename=\"QuasiPC-USB-Transfer.html\"");
    sendGz("text/html", USB_HTML_GZ, USB_HTML_GZ_LEN);
  });
#endif
  server.on("/term", [] { trackClient(); sendGz("text/html", TERM_HTML_GZ, TERM_HTML_GZ_LEN); });
  // the Screen Recorder (screencap.h): its page, and the screen as a BMP picture (16-bit,
  // 5-6-5, top-down). ?v=<X-Frame of the last one>: 204 if nothing changed. Master only,
  // or anyone while the screen is shared.
  server.on("/os/screen", [] { trackClient(); sendGz("text/html", SCREEN_HTML_GZ, SCREEN_HTML_GZ_LEN); });
  server.on("/os/screen.bmp", HTTP_GET, [] {
    if (!scapShared() && !need(P_ADMIN)) return;   // shared: other devices need no login
    server.sendHeader("Cache-Control", "no-store");
    if (!hasScreen || einkMode || !scap::tft) { server.send(404, "text/plain", "This board has no screen to record (e-ink screens: not yet)"); return; }
    bool fresh = !scap::fb;
    if (!scap::start(W, H)) { server.send(503, "text/plain", "Not enough free memory for a copy of the screen right now: try again in a moment"); return; }
    if (fresh) redrawScreen();                 // the copy starts empty: the app paints it all again
    server.sendHeader("X-App", osProc ? osProc->name : "");
    server.sendHeader("X-Screen", screenOn ? "1" : "0");
    server.sendHeader("X-Frame", String(scap::ver));
    if (!fresh && server.arg("v") == String(scap::ver)) { server.send(204); return; }
    const uint32_t row = (W * 2 + 3) & ~3u, data = row * H, size = 66 + data;
    uint8_t h[66] = {0};
    auto put = [&](int at, uint32_t v) { for (int i = 0; i < 4; i++) h[at + i] = v >> (8 * i); };
    h[0] = 'B'; h[1] = 'M'; put(2, size); put(10, 66);
    put(14, 40); put(18, W); put(22, (uint32_t)(-(int32_t)H));   // negative height: top-down
    h[26] = 1; h[28] = 16; put(30, 3); put(34, data);              // 16 bits, BI_BITFIELDS
    put(38, 2835); put(42, 2835);
    put(54, 0xF800); put(58, 0x07E0); put(62, 0x001F);            // the 5-6-5 masks
    server.setContentLength(size);
    server.send(200, "image/bmp", "");
    server.sendContent((const char *)h, sizeof h);
    static uint8_t buf[2048];
    uint32_t n = 0;
    for (int y = 0; y < H; y++) {
      if (n + row > sizeof buf) { server.sendContent((const char *)buf, n); n = 0; }
      memcpy(buf + n, scap::fb + y * W, W * 2);                  // RISC-V is little-endian, as BMP
      memset(buf + n + W * 2, 0, row - W * 2);
      n += row;
    }
    if (n) server.sendContent((const char *)buf, n);
  });
  // the "Share screen" switch: ?on=1 / ?on=0 (master); without it, only reads it
  server.on("/os/screen/share", [] {
    if (!need(P_ADMIN)) return;
    if (server.hasArg("on")) scapShare(server.arg("on") == "1");
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", scapShared() ? "{\"on\":1}" : "{\"on\":0}");
  });
  server.on("/os/term", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    struct Cap : Print {
      String s;
      size_t write(uint8_t c) override { if (s.length() < 40000) s += (char)c; return 1; }
      size_t write(const uint8_t *b, size_t n) override { for (size_t i = 0; i < n; i++) write(b[i]); return n; }
    } cap;
    String cwd = server.arg("cwd");
    if (!cwd.startsWith("/")) cwd = sdOk ? "/sd" : "/int";
    con = &cap;
    runCommand(server.arg("c").substring(0, 300), cwd, true);
    con = &Serial;
    String o;                                          // JSON text that keeps new lines and tabs
    o.reserve(cap.s.length() + 64);
    for (char ch : cap.s) {
      if (ch == '"' || ch == '\\') { o += '\\'; o += ch; }
      else if (ch == '\n') o += "\\n";
      else if (ch == '\t') o += "\\t";
      else if ((uint8_t)ch < 0x20) o += ' ';
      else o += ch;
    }
    server.send(200, "application/json", "{\"out\":\"" + o + "\",\"cwd\":\"" + jsonEsc(cwd) + "\",\"proc\":\"" + osProc->id + "\"}");
  });
  server.on("/os/ping", [] { server.send(200, "application/json", String("{\"proc\":\"") + osProc->id + "\",\"err\":\"" + jsonEsc(rt::err) + "\"}"); });
  server.on("/os/me", [] {
    checkAuth();
    server.send(200, "application/json", String("{\"admin\":") + (isMasterReq() ? "true" : "false") +
                ",\"master\":" + (hasMaster() ? "true" : "false") + ",\"logged\":" + (authAcc ? "true" : "false") +
                ",\"u\":\"" + jsonEsc(authAcc ? authAcc->name : String("")) + "\",\"ap\":\"" + jsonEsc(apSsid) +
                "\",\"sta\":" + (netState == NET_STA ? "true" : "false") + "}");   // ap/sta: for "connect again" hints
  });
  server.on("/os/login", HTTP_POST, [] {
    trackClient();
    Account *a = checkPassword(server.arg("n"), server.arg("pw"));
    if (!a) { server.send(401, "text/plain", "Wrong name or password"); return; }
    server.sendHeader("Set-Cookie", "sid=" + newSession(a->name) + "; Path=/; HttpOnly; SameSite=Lax; Max-Age=604800");
    server.send(200, "text/plain", "Hi " + a->name);
  });
  server.on("/os/logout", HTTP_POST, [] {
    endSession(cookieToken());
    server.sendHeader("Set-Cookie", "sid=; Path=/; Max-Age=0");
    server.send(200, "text/plain", "Logged out");
  });
  server.on("/os/procs", HTTP_GET, [] {
    if (!need(P_READ)) return;
    String j = "[";
    for (int i = 0; i < NPROCS; i++) {
      const Proc &p = PROCS[i];
      if (i) j += ',';
      j += String("{\"id\":\"") + p.id + "\",\"name\":\"" + jsonEsc(p.name) + "\",\"icon\":\"" + p.icon +
           "\",\"desc\":\"" + jsonEsc(p.desc) + "\",\"color\":\"" + p.color + "\",\"default\":" + (&p == DEFAULT_PROC ? "true" : "false") +
           ",\"dir\":\"" + procDataDir(p) + "\",\"cat\":\"" + p.cat + "\",\"boot\":" + (needsReboot(osProc, &p) ? "true" : "false") + ((p.needs & SVC_BLE) ? ",\"bt\":true" : "") +
           ",\"miss\":\"" + (missingHw(p) ? missingHw(p) : "") + "\",\"s\":" + (sdOk ? "0" : "1") + "}";
    }
#ifdef QUASIOS_BT
    server.send(200, "application/json", j + "]");
#else
    server.send(200, "application/json", j + qs::listJson(isMasterReq()) + "]");
#endif
  });
  server.on("/os/launch", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    String why;
    const Proc *p = findAnyProc(server.arg("id"), why);
    if (!p) { server.send(409, "text/plain", why); return; }
    if (p == osProc) { server.send(200, "text/plain", "Already running"); return; }
    if (const char *m = missingHw(*p)) { server.send(409, "text/plain", String(p->name) + " can't open: " + m); return; }
    carrySession();
    rt::err = "";
    qs::launchArg = server.arg("arg").substring(0, 300);   // qa.openApp: what the app is asked to do ("" = just open)
    osSwitch(p, 300);   // let the reply reach the browser first
    server.send(200, "text/plain", String("Launching ") + p->name);
  });
#ifndef QUASIOS_BT
  // installs QuasiOS-BT (quasios-bt.bin) on the microSD: master only, and only the
  // exact file made for this QuasiOS (its SHA-256 is built in)
  static File rtUp;
  static String rtErr;
  server.on("/os/runtime", HTTP_POST, [] {
    if (!rtErr.length()) {
      String tmp = String(rt::BTF) + ".part";
      uint8_t h[32];
      if (!rt::fileSha(tmp.c_str(), h) || memcmp(h, BT_SHA256, 32)) rtErr = "this is not the quasios-bt.bin made for this QuasiOS";
      if (rtErr.length()) SD.remove(tmp);
      else { SD.remove(rt::BTF); SD.rename(tmp, rt::BTF); }
    }
    if (rtErr.length()) server.send(rtErr.startsWith("only") ? 403 : 400, "text/plain", rtErr);
    else server.send(200, "text/plain", "Blue Radar installed on the microSD");
  }, [] {
    HTTPUpload &up = server.upload();
    if (up.status == UPLOAD_FILE_START) {
      rtErr = "";
      checkAuth();
      if (!isMasterReq()) { rtErr = "only the master installs it"; return; }
      if (!sdOk) startServices(SVC_SD);
      if (!sdOk) { rtErr = "no microSD"; return; }
      mkdirs(SD, rt::DIR);
      rtUp = SD.open(String(rt::BTF) + ".part", "w");
      if (!rtUp) rtErr = "can't write on the microSD";
    } else if (up.status == UPLOAD_FILE_WRITE) {
      if (rtUp && rtUp.write(up.buf, up.currentSize) != up.currentSize) { rtErr = "microSD full?"; rtUp.close(); }
    } else {
      if (rtUp) rtUp.close();
      if (up.status == UPLOAD_FILE_ABORTED && !rtErr.length()) rtErr = "upload interrupted";
    }
  });
#endif
  server.on("/os/exit", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    carrySession();
    osSwitch(DEFAULT_PROC, 300);
    server.send(200, "text/plain", String("Closing, back to ") + DEFAULT_PROC->name);
  });
  server.on("/os/info", HTTP_GET, [] {
    if (!need(P_READ)) return;
    String j = String("{\"os\":\"") + OS_VERSION + "\",\"board\":\"" + BOARD_NAME + "\",\"proc\":\"" + osProc->id + "\",\"name\":\"" + jsonEsc(osProc->name) +
               "\",\"uptime\":" + String(millis() / 1000) + ",\"cpu\":" + String(cpuPct) +
               ",\"heap\":" + String(ESP.getFreeHeap()) + ",\"min\":" + String(ESP.getMinFreeHeap()) +
               ",\"block\":" + String(ESP.getMaxAllocHeap()) + ",\"total\":" + String(ESP.getHeapSize()) +
               ",\"atboot\":" + String(heapAtBoot) + ",\"crash\":\"" + jsonEsc(crashNote) + "\",\"boot\":[";
    for (int i = 0; i < nMarks; i++)
      j += String(i ? "," : "") + "{\"w\":\"" + jsonEsc(memMarks[i].what) + "\",\"b\":" + String(memMarks[i].bytes) + "}";
    server.send(200, "application/json", j + "]}");
  });
}

// ---------- System: the board's statistics (the System app, sys_html.h) ----------
// /api/sys: the chip and QuasiOS, RAM, CPU, storage, network, people, the apps that run by
// themselves and the time each job of the loop and each FreeRTOS task took (counters from the
// boot: the page shows the difference between two answers). Master only: it names users and devices.
#ifndef QUASIOS_BT
#include "sys_html.h"
static const char *phyName() {
  if (!WiFi.isConnected()) return "";
  wifi_phy_mode_t m;
  if (esp_wifi_sta_get_negotiated_phymode(&m) != ESP_OK) return "";
  switch (m) {
    case WIFI_PHY_MODE_11B: return "802.11b";
    case WIFI_PHY_MODE_11G: return "802.11g";
    case WIFI_PHY_MODE_HT20: case WIFI_PHY_MODE_HT40: return "Wi-Fi 4 (802.11n)";
    case WIFI_PHY_MODE_HE20: return "Wi-Fi 6 (802.11ax)";
    case WIFI_PHY_MODE_LR: return "Long Range";
    default: return "";
  }
}
static void sysRoutes() {
  server.on("/system", [] { trackClient(); sendGz("text/html", SYS_PAGE_GZ, SYS_PAGE_GZ_LEN); });
  server.on("/api/sys", HTTP_GET, [] {
    if (!need(P_ADMIN)) return;
    String j;
    j.reserve(3072);
    auto q = [](const String &v) { return "\"" + jsonEsc(v) + "\""; };
    float tc = temperatureRead();
    j = "{\"os\":" + q(OS_VERSION) + ",\"build\":" + q(FW_BUILD) + ",\"board\":" + q(BOARD_NAME) +
        ",\"chip\":" + q(ESP.getChipModel()) + ",\"rev\":" + String(ESP.getChipRevision()) + ",\"cores\":" + String(ESP.getChipCores()) +
        ",\"mhz\":" + String(ESP.getCpuFreqMHz()) + ",\"flash\":" + String(ESP.getFlashChipSize()) + ",\"fmhz\":" + String(ESP.getFlashChipSpeed() / 1000000) +
        ",\"psram\":" + String(ESP.getPsramSize()) + ",\"sketch\":" + String(ESP.getSketchSize()) + ",\"slot\":" + String(ESP.getFreeSketchSpace()) +
        ",\"idf\":" + q(esp_get_idf_version()) + ",\"mac\":" + q(WiFi.macAddress()) +
        ",\"temp\":" + (isnan(tc) ? String("null") : String(tc, 1)) +
        ",\"uptime\":" + String((uint32_t)(esp_timer_get_time() / 1000000)) + ",\"crash\":" + q(crashNote) +
        ",\"cpu\":" + String(cpuPct) + ",\"heap\":" + String(ESP.getFreeHeap()) + ",\"hmin\":" + String(ESP.getMinFreeHeap()) +
        ",\"block\":" + String(ESP.getMaxAllocHeap()) + ",\"htot\":" + String(ESP.getHeapSize()) + ",\"atboot\":" + String(heapAtBoot) + ",\"marks\":[";
    for (int i = 0; i < nMarks; i++) j += String(i ? "," : "") + "[" + q(memMarks[i].what) + "," + String(memMarks[i].bytes) + "]";
    j += "],\"st\":[";
    for (int s = 0; s < 2; s++) {
      uint64_t t, u;
      storeUsage(s, t, u);
      j += String(s ? "," : "") + "[" + String((double)t, 0) + "," + String((double)u, 0) + "]";
    }
    bool ap = WiFi.getMode() & WIFI_MODE_AP, sta = WiFi.isConnected();
    j += "],\"net\":{\"host\":" + q(hostName + ".local") + ",\"state\":" + String((int)netState) +
         ",\"ssid\":" + q(sta ? WiFi.SSID() : String("")) + ",\"ip\":" + q(sta ? WiFi.localIP().toString() : String("")) +
         ",\"rssi\":" + String(sta ? WiFi.RSSI() : 0) + ",\"ch\":" + String(WiFi.channel()) + ",\"phy\":" + q(phyName()) +
         ",\"ap\":" + q(ap ? String(apSsid) : String("")) + ",\"apip\":" + q(ap ? WiFi.softAPIP().toString() : String("")) +
         ",\"apn\":" + String(ap ? WiFi.softAPgetStationNum() : 0) + ",\"tx\":" + String(WiFi.getTxPower() / 4.0f, 1) + "}";
    std::vector<NetClient> cl;
    listClients(cl);
    int sess = 0, devOn = 0;
    for (auto &x : sessions) if (x.tok.length()) sess++;
    for (auto &d : devs::list) if (d.seen && millis() - d.seen < 600000) devOn++;
    j += ",\"people\":{\"accounts\":" + String(accounts.size()) + ",\"sessions\":" + String(sess) + ",\"clients\":" + String(cl.size()) +
         ",\"devices\":" + String(devs::list.size()) + ",\"devon\":" + String(devOn) + ",\"esps\":" + (devs::on ? "true" : "false") + "}";
    // what runs: the app in front, what starts at the boot, the NAS apps that are on
    prefs.begin("os", true);
    String boot = prefs.isKey("run") ? prefs.getString("run", "") : String("");
    String bootName = prefs.isKey("runname") ? prefs.getString("runname", "") : String("");
    prefs.end();
    const Proc *bp = findProc(boot);
    j += ",\"proc\":{\"id\":" + q(runningAppId()) + ",\"name\":" + q(osProc->name) + "},\"boot\":" +
         q(bp ? String(bp->name) : bootName.length() ? bootName : String(DEFAULT_PROC->name)) +
         ",\"bgfiles\":" + (bgFilesNow() ? "true" : "false") + ",\"feats\":[";
    for (int i = 0; i < feat::N; i++) j += String(i ? "," : "") + "[" + q(feat::LIST[i].id) + "," + q(feat::LIST[i].name) + "," + (feat::on(i) ? "1" : "0") + "]";
    int ar = 0;
    for (auto &r : autom::rules) if (r.on) ar++;
    j += "],\"auto\":" + String(ar);   // Q Automate's rules that are on (0 until it has read them)
    j += ",\"jobs\":[";
    for (int i = 0; i < sysmon::nJobs; i++)
      j += String(i ? "," : "") + "[" + q(sysmon::jobs[i].id) + "," + String((double)sysmon::jobs[i].us, 0) + "," + String(sysmon::jobs[i].runs) + "]";
    j += "],\"now\":" + String((double)esp_timer_get_time(), 0) + ",\"tasks\":[";
    UBaseType_t n = uxTaskGetNumberOfTasks() + 2;
    TaskStatus_t *ts = (TaskStatus_t *)malloc(n * sizeof(TaskStatus_t));
    if (ts) {
      configRUN_TIME_COUNTER_TYPE total = 0;
      n = uxTaskGetSystemState(ts, n, &total);
      for (UBaseType_t i = 0; i < n; i++)
        j += String(i ? "," : "") + "[" + q(ts[i].pcTaskName) + "," + String((uint32_t)ts[i].ulRunTimeCounter) + "," +
             String((uint32_t)ts[i].usStackHighWaterMark) + "," + String((int)ts[i].uxCurrentPriority) + "]";
      free(ts);
    }
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", j + "]}");
  });
  // the certificates' list on the microSD (certs.h): how it is, and a new one from the NAS page (master)
  server.on("/api/certs", HTTP_GET, [] {
    if (!need(P_READ)) return;
    File f = sdOk ? SD.open(certs::PATH, "r") : File();
    uint32_t n = 0;
    if (f) { uint8_t h[4]; if (f.read(h, 4) == 4) n = certs::rd32(h) / 4; f.close(); }
    server.send(200, "application/json", String("{\"sd\":") + (sdOk ? "true" : "false") + ",\"card\":" + String(n) +
                ",\"builtin\":" + String(certs::rd32(CERTS_BUILTIN) / 4) + ",\"found\":" + String(certs::nFound.load()) +
                ",\"miss\":\"" + jsonEsc(certs::lastMiss) + "\"}");
  });
  static File crUp;
  static String crErr;
  server.on("/api/certs", HTTP_POST, [] {
    String tmp = String(certs::PATH) + ".part";
    if (!crErr.length()) {
      File f = SD.open(tmp, "r");
      bool ok = f && certs::validFile(f);
      if (f) f.close();
      if (!ok) crErr = "this is not a list of certificates (roots.bin)";
      else { SD.remove(certs::PATH); if (!SD.rename(tmp, certs::PATH)) crErr = "can't write on the microSD"; }
    }
    if (crErr.length()) SD.remove(tmp);
    if (crErr.length()) server.send(crErr.startsWith("only") ? 403 : 400, "text/plain", crErr);
    else server.send(200, "text/plain", "The certificates are on the microSD");
  }, [] {
    HTTPUpload &up = server.upload();
    if (up.status == UPLOAD_FILE_START) {
      crErr = "";
      checkAuth();
      if (!isMasterReq()) { crErr = "only the master saves them"; return; }
      if (!sdOk) { crErr = "no microSD"; return; }
      mkdirs(SD, certs::DIR);
      crUp = SD.open(String(certs::PATH) + ".part", "w");
      if (!crUp) crErr = "can't write on the microSD";
    } else if (up.status == UPLOAD_FILE_WRITE) {
      if (crUp && (crUp.size() + up.currentSize > 262144 || crUp.write(up.buf, up.currentSize) != up.currentSize)) { crErr = "too big, or the microSD is full"; crUp.close(); }
    } else {
      if (crUp) crUp.close();
      if (up.status == UPLOAD_FILE_ABORTED && !crErr.length()) crErr = "upload interrupted";
    }
  });
  // the speed between this device and the board: n KB (at most 2 MB) of nothing, timed by the page
  server.on("/api/sys/speed", HTTP_GET, [] {
    if (!need(P_ADMIN)) return;
    uint32_t kb = constrain(server.arg("kb").toInt(), 16, 2048);
    static uint8_t blk[1024];
    server.sendHeader("Cache-Control", "no-store");
    server.setContentLength(kb * 1024);
    server.send(200, "application/octet-stream", "");
    for (uint32_t i = 0; i < kb && server.client().connected(); i++) server.sendContent((const char *)blk, sizeof blk);
  });
}
#endif

// ---------- shared settings API (screen, accounts, network) ----------
// Registered by the process that shows the settings page (the NAS).
static void osSettingsRoutes() {
#ifndef QUASIOS_BT
  sysRoutes();
  aud::sysRoutes();          // Settings > Board audio
#ifdef COMPANION_TX
  cmp::routes();             // Settings > Board audio: the Bluetooth speaker (QuasiOS Companion)
#endif
#endif
  server.on("/api/bgfiles", HTTP_GET, [] {
    String a;
    for (auto &p : PROCS) if (p.flags & PF_BGFILES) a += String(a.length() ? ", " : "") + p.name;
    server.send(200, "application/json", String("{\"on\":") + (bgFiles ? "1" : "0") + ",\"apps\":\"" + jsonEsc(a) + "\"}");
  });
  server.on("/api/davzip", HTTP_GET, [] { server.send(200, "application/json", String("{\"on\":") + (davZip ? "1" : "0") + "}"); });
  server.on("/api/davzip", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    davZip = server.arg("v") == "1";
    prefs.begin("os", false);
    prefs.putBool("davzip", davZip);
    prefs.end();
    server.send(200, "text/plain", davZip ? "Each folder shows its ZIP on the network drive" : "No ZIPs on the network drive");
  });
  server.on("/api/bgfiles", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    bgFiles = server.arg("v") == "1";
    prefs.begin("os", false);
    prefs.putBool("bgf", bgFiles);
    prefs.end();
    server.send(200, "text/plain", bgFiles ? "The network drive stays on behind light apps" : "The network drive turns off when an app opens");
  });
  server.on("/api/screen", HTTP_GET, [] {
    if (!need(P_READ)) return;
    server.send(200, "application/json", "{\"bri\":" + String(brightness) + ",\"on\":" + (screenOn ? "1" : "0") +
                ",\"flt\":" + String(filterMode) + ",\"thm\":" + String(theme) + ",\"blp\":" + String(blPin) +
                ",\"bla\":" + (blActiveLow ? "1" : "0") + ",\"aof\":" + String(autoOff) + ",\"usb\":" + (usbHost() ? "1" : "0") + ",\"eink\":" + (einkMode ? "1" : "0") +
                ",\"clk\":" + (dashClock ? "1" : "0") + ",\"viz\":" + String(audioViz) + ",\"now\":\"" + clockText(true) + " " + clockText(false) + "\"}");
  });
  server.on("/api/screen", HTTP_POST, [] {
    // changing the board screen affects everybody: needs "can edit" (the pin: the master)
    if (!need(server.hasArg("blp") ? P_ADMIN : P_WRITE)) return;
    bool repaint = false;
    if (server.hasArg("bri")) { brightness = constrain(server.arg("bri").toInt(), 0, 100); applyBacklight(); repaint = blPin < 0; }
    if (server.hasArg("flt")) { filterMode = constrain(server.arg("flt").toInt(), 0, 2); repaint = true; }
    if (server.hasArg("thm")) { theme = server.arg("thm").toInt() % NTHEMES; repaint = true; }
    if (server.hasArg("blp")) {
      if (blPin >= 0) { ledcDetach(blPin); pinMode(blPin, INPUT); }
      blPin = constrain(server.arg("blp").toInt(), -1, 23);
      blActiveLow = server.arg("bla") == "1";
      attachBacklight();
      repaint = true;
    }
    if (repaint) { applyTheme(); redrawScreen(); }
    if (server.hasArg("aof")) { autoOff = constrain(server.arg("aof").toInt(), 0, 6); screenKeep(); }
    if (server.hasArg("on")) setScreen(server.arg("on") == "1");
    if (server.hasArg("clk")) dashClock = server.arg("clk") == "1";
    if (server.hasArg("viz")) audioViz = constrain(server.arg("viz").toInt(), 0, 2);
    saveDisplayPrefs();
    server.send(200, "text/plain", screenOn ? "Screen on, brightness " + String(brightness) + "%" : String("Screen off"));
  });
  server.on("/api/lcdflip", HTTP_POST, [] {   // the screen upside down: rotation 3 <-> 1 (same size, offsets per rotation)
    if (!need(P_ADMIN)) return;
    if (!hasScreen) { server.send(409, "text/plain", "No screen connected"); return; }
    lcd.rot ^= 2;
    saveLcdCfg();
    if (einkMode) { eink::setRotation(lcd.rot); server.send(200, "text/plain", "Screen turned 180\xC2\xB0 (e-ink: a few seconds)"); return; }
    gfx->setRotation(lcd.rot);
    redrawScreen();
    server.send(200, "text/plain", "Screen turned 180\xC2\xB0");
  });
  server.on("/api/test", HTTP_POST, [] { if (!need(P_ADMIN)) return; drawTestPattern(); server.send(200, "text/plain", "Test pattern on screen"); });
  server.on("/api/lcd", HTTP_GET, [] {
    if (!need(P_READ)) return;
    char j[240];
    prefs.begin("lcd", true);
    int ebsy = prefs.getChar("ebsy", LCD_DEF_EBSY), eik = prefs.getUChar("eik", LCD_DEF_EIK);
    prefs.end();
    snprintf(j, sizeof j, "{\"drv\":%d,\"w\":%d,\"h\":%d,\"c1\":%d,\"r1\":%d,\"c2\":%d,\"r2\":%d,\"rot\":%d,\"ips\":%d,\"bgr\":%d,\"sw\":%d,\"sh\":%d,\"ebsy\":%d,\"eik\":%d}",
             lcd.drv, lcd.w, lcd.h, lcd.c1, lcd.r1, lcd.c2, lcd.r2, lcd.rot, lcd.ips, lcd.bgr, W, H, ebsy, eik);
    String o = j;                                       // + the pins free on this board (board.h)
    o.remove(o.length() - 1);
    o += ",\"pins\":[";
    for (size_t i = 0; i < sizeof FREE_PINS; i++) o += String(i ? "," : "") + FREE_PINS[i];
    server.send(200, "application/json", o + "]}");
  });
  server.on("/api/lcd", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    LcdCfg c;
    c.drv = constrain(server.arg("drv").toInt(), 0, 2);
    c.w = constrain(server.arg("w").toInt(), 16, c.drv == 2 ? 800 : 320);
    c.h = constrain(server.arg("h").toInt(), 16, c.drv == 2 ? 800 : 320);
    c.c1 = constrain(server.arg("c1").toInt(), 0, 255); c.r1 = constrain(server.arg("r1").toInt(), 0, 255);
    c.c2 = constrain(server.arg("c2").toInt(), 0, 255); c.r2 = constrain(server.arg("r2").toInt(), 0, 255);
    c.rot = server.arg("rot").toInt() & 3;
    c.ips = server.arg("ips").toInt() != 0;
    c.bgr = server.arg("bgr").toInt() != 0;
    bool paper = c.drv == 2 || lcd.drv == 2;
    lcd = c;
    saveLcdCfg();
    if (server.hasArg("ebsy")) {
      prefs.begin("lcd", false);
      prefs.putChar("ebsy", constrain(server.arg("ebsy").toInt(), -1, 48));
      prefs.putUChar("eik", server.arg("eik").toInt() & 3);
      prefs.end();
    }
    if (paper) {   // e-ink in or out: the screen is set up at start, a clean restart is simpler
      rebootAt = millis() + 1500;
      server.send(200, "text/plain", "Saved: restarting the board for the e-ink screen. Then tap Show test.");
      return;
    }
    // Re-create the driver with the new geometry (includes a hardware reset).
    // The old object is leaked on purpose: Arduino_GFX has no virtual destructor.
    initDisplay();
    drawTestPattern();
    server.send(200, "text/plain", "Applied: " + String(W) + "x" + String(H) + " - check the test pattern on screen");
  });
  server.on("/api/scrmode", HTTP_POST, [] {   // screen: 0 auto, 1 always on, 2 none (applies after a reboot)
    if (!need(P_ADMIN)) return;
    screenPref = constrain(server.arg("v").toInt(), 0, 2);
    prefs.begin("lcd", false);
    prefs.putUChar("scr", screenPref);
    prefs.end();
    rebootAt = millis() + 800;
    server.send(200, "text/plain", "Saved, rebooting...");
  });
  // ---- accounts (master only; open while no master exists yet)
  server.on("/api/master", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    String n = server.arg("n"), pw = server.arg("pw");
    if (!validName(n)) { server.send(400, "text/plain", "Invalid name (letters, digits, . _ -)"); return; }
    if (pw.length() < 6) { server.send(400, "text/plain", "Password too short (min 6)"); return; }
    Account *other = findAccount(n);
    if (other && other != &guest && other->perm != P_ADMIN) { server.send(400, "text/plain", "A user with this name already exists"); return; }
    Account *m = nullptr;
    for (auto &a : accounts) if (a.perm == P_ADMIN) m = &a;
    if (!m) { accounts.push_back({n, "", "", P_ADMIN, {}}); m = &accounts.back(); }
    m->name = n;
    setPassword(*m, pw);
    saveAccounts();
    // log the master in right away
    server.sendHeader("Set-Cookie", "sid=" + newSession(n) + "; Path=/; HttpOnly; SameSite=Lax; Max-Age=604800");
    server.send(200, "text/plain", "Master account saved, logged in as " + n);
  });
  server.on("/api/guest", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    guest.perm = constrain(server.arg("v").toInt(), 0, 2);
    saveAccounts();
    server.send(200, "text/plain", guest.perm == 0 ? "Guests: no access" : guest.perm == 1 ? "Guests: view only" : "Guests: view and edit");
  });
  server.on("/api/users", HTTP_GET, [] {
    if (!need(P_ADMIN)) return;
    String j = "[";
    for (auto &a : accounts) {
      if (j.length() > 1) j += ',';
      j += "{\"n\":\"" + jsonEsc(a.name) + "\",\"p\":" + String(a.perm) + ",\"r\":" + String(a.rules.size()) + ",\"a\":\"" + jsonEsc(a.apps) + "\"}";
    }
    // the people not logged in, last ("g": the guest): which apps they may use
    j += String(j.length() > 1 ? "," : "") + "{\"n\":\"*\",\"g\":true,\"p\":" + String(guest.perm) + ",\"r\":0,\"a\":\"" + jsonEsc(guest.apps) + "\"}";
    server.send(200, "application/json", j + "]");
  });
  server.on("/api/users", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    if (!hasMaster()) { server.send(400, "text/plain", "Create the master account first"); return; }
    String op = server.arg("op"), n = server.arg("n"), pw = server.arg("pw");
    int perm = constrain(server.arg("p").toInt(), 0, 2);
    Account *a = n.length() ? findAccount(n) : nullptr;
    if (op == "apps") {                          // the apps it may use: "*", "" or "id,id" (n "*": not logged in)
      Account *t = n == "*" ? &guest : a;
      String v = server.arg("a");
      if (!t || (t != &guest && t->perm == P_ADMIN)) { server.send(400, "text/plain", "User not found"); return; }
      if (!validApps(v)) { server.send(400, "text/plain", "Invalid list of apps"); return; }
      t->apps = v;
      saveAccounts();
      server.send(200, "text/plain", "Apps updated");
      return;
    }
    if (op == "add") {
      if (!validName(n)) { server.send(400, "text/plain", "Invalid name (letters, digits, . _ -)"); return; }
      if (a) { server.send(400, "text/plain", "User already exists"); return; }
      if (pw.length() < 4) { server.send(400, "text/plain", "Password too short (min 4)"); return; }
      accounts.push_back({n, "", "", (uint8_t)perm, {}});
      setPassword(accounts.back(), pw);
    } else if (!a || a == &guest || a->perm == P_ADMIN) {
      server.send(400, "text/plain", "User not found");
      return;
    } else if (op == "perm") {
      a->perm = perm;
    } else if (op == "pw") {
      if (pw.length() < 4) { server.send(400, "text/plain", "Password too short (min 4)"); return; }
      setPassword(*a, pw);
    } else if (op == "del") {
      for (auto &ss : sessions) if (ss.user == a->name) ss = {"", "", 0};
      accounts.erase(accounts.begin() + (a - &accounts[0]));
    }
    saveAccounts();
    server.send(200, "text/plain", "Users updated");
  });
  // ---- network settings (applied after a restart)
  server.on("/api/wifi/scan", HTTP_GET, [] {
    if (!need(P_ADMIN)) return;
    if (WiFi.getMode() == WIFI_AP) WiFi.mode(WIFI_AP_STA);   // scanning needs the station interface
    int n = WiFi.scanNetworks();
    String j = "[";
    for (int i = 0; i < n; i++) {
      String ss = WiFi.SSID(i);
      if (!ss.length() || j.indexOf("\"" + jsonEsc(ss) + "\"") >= 0) continue;   // hidden / duplicates
      if (j.length() > 1) j += ',';
      j += "{\"s\":\"" + jsonEsc(ss) + "\",\"r\":" + String(WiFi.RSSI(i)) + "}";
    }
    WiFi.scanDelete();
    if (netState == NET_AP) WiFi.mode(WIFI_AP);
    server.send(200, "application/json", j + "]");
  });
  server.on("/api/net", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    int m = server.arg("mode").toInt() == 1 ? 1 : 0;
    String ss = server.arg("s"), sp = server.arg("p"), apn = server.arg("apn"), app = server.arg("app"), host = server.arg("host");
    if (app == "undefined" || app == "null") app = "";   // a page's missing field, not a password
    host.toLowerCase();
    if (m == 1 && !ss.length() && !staSsid.length()) { server.send(400, "text/plain", "Choose the home network"); return; }
    if (apn.length() > 31) { server.send(400, "text/plain", "Hotspot name too long (max 31)"); return; }
    if (app.length() && (app.length() < 8 || app.length() > 63)) { server.send(400, "text/plain", "The hotspot password must be 8 to 63 characters"); return; }
    bool hostOk = host.length() >= 1 && host.length() <= 31;
    for (char c : host) if (!isalnum((unsigned char)c) && c != '-') hostOk = false;
    if (host.length() && !hostOk) { server.send(400, "text/plain", "Network name: letters, digits and - only"); return; }
    prefs.begin("net", false);
    prefs.putUChar("mode", m);
    if (ss.length()) { prefs.putString("ssid", ss); prefs.putString("pass", sp); }
    if (apn.length()) prefs.putString("apssid", apn);
    if (app.length()) prefs.putString("ap", app);
    if (host.length()) prefs.putString("host", host);
    prefs.end();
    rebootAt = millis() + 1200;
    server.send(200, "text/plain", "Saved, rebooting...");
  });
  server.on("/api/net/retry", HTTP_POST, [] {   // backup hotspot on: try the home Wi-Fi again now
    if (!need(P_ADMIN)) return;
    netRetryNow();
    server.send(200, "text/plain", netState == NET_FALLBACK ? "Trying the home Wi-Fi: if it works, the hotspot turns off" : "Nothing to retry");
  });
  server.on("/api/reboot", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    rebootAt = millis() + 800;
    server.send(200, "text/plain", "Rebooting...");
  });
  server.on("/api/crash", HTTP_POST, [] {   // forget the last crash note
    if (!need(P_ADMIN)) return;
    prefs.begin("os", false);
    if (prefs.isKey("crash")) prefs.remove("crash");
    prefs.end();
    crashNote = "";
    server.send(200, "text/plain", "Cleared");
  });
}

// ---------- USB serial console (physical access only) ----------
static uint32_t crc32Update(uint32_t crc, const uint8_t *p, size_t n) {   // same as zlib's crc32
  crc = ~crc;
  while (n--) {
    crc ^= *p++;
    for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & -(crc & 1));
  }
  return ~crc;
}

// "rx <path> <size> <crc32 hex>" then the raw bytes in blocks of 192: the
// board answers "+" after each block (the USB serial has no flow control and a
// 256-byte buffer, so the PC must wait). Saves a file on the microSD (internal memory without a
// card), e.g. a backup from the PC.
static void osReceive(const String &args) {
  int a = args.indexOf(' '), b = args.indexOf(' ', a + 1);
  String path = args.substring(0, a);
  uint32_t size = args.substring(a + 1, b).toInt(), want = strtoul(args.substring(b + 1).c_str(), nullptr, 16);
  fs::FS *f = sdOk ? (fs::FS *)&SD : intOk ? (fs::FS *)&LittleFS : nullptr;
  if (a < 0 || b < 0 || !f || !safePath(path) || !size) { Serial.println("rx error: rx <path> <size> <crc32>"); return; }
  mkdirs(*f, path.substring(0, path.lastIndexOf('/')));
  File out = f->open(path, "w");
  if (!out) { Serial.println("rx error: can't create the file"); return; }
  Serial.println("rx ready");
  uint8_t buf[192];
  uint32_t got = 0, crc = 0, last = millis();
  uint32_t inBlock = 0;
  bool saved = true;
  while (got < size && millis() - last < 5000) {
    uint32_t ask = min((uint32_t)sizeof buf - inBlock, size - got);
    int n = Serial.read(buf + inBlock, ask);
    if (n <= 0) { delay(1); continue; }
    inBlock += n;
    got += n;
    last = millis();
    if (inBlock == sizeof buf || got == size) {   // a whole block: save it, then ask for the next one
      if (out.write(buf, inBlock) != inBlock) { saved = false; break; }   // the card is full, or stopped answering
      crc = crc32Update(crc, buf, inBlock);
      inBlock = 0;
      Serial.println("+");
    }
  }
  out.close();
  storeChanged();
  if (saved && got == size) {          // what is really on the card: the last writes happen at the close
    File chk = f->open(path, "r");
    saved = chk && chk.size() == size;
    if (chk) chk.close();
  }
  if (!saved) { f->remove(path); Serial.printf("rx failed: the file could not be written (%lu of %lu bytes received): check the microSD\n", (unsigned long)got, (unsigned long)size); }
  else if (got == size && crc == want) Serial.printf("rx ok %s %lu bytes\n", path.c_str(), (unsigned long)got);
  else { f->remove(path); Serial.printf("rx failed (%lu of %lu bytes, crc %08lx)\n", (unsigned long)got, (unsigned long)size, (unsigned long)crc); }
}

// ---------- console commands: USB serial and the web terminal (master only) ----------
// Paths: /sd/... = microSD, /int/... = internal memory; relative to the current folder.
// A path without /sd or /int (old serial use) means the microSD, or the internal memory without a card.
static bool termPath(const String &cwd, const String &arg, fs::FS *&f, String &p, String &v) {
  String a = arg.length() ? arg : cwd;
  bool legacy = a.startsWith("/") && !(a == "/sd" || a.startsWith("/sd/") || a == "/int" || a.startsWith("/int/") || a == "/");
  String full = legacy ? (sdOk ? "/sd" : "/int") + a : a.startsWith("/") ? a : cwd + "/" + a;
  std::vector<String> seg;
  for (int s = 0; s <= (int)full.length();) {
    int e = full.indexOf('/', s);
    if (e < 0) e = full.length();
    String x = full.substring(s, e);
    s = e + 1;
    if (x == "" || x == ".") continue;
    if (x == "..") { if (seg.size()) seg.pop_back(); continue; }
    seg.push_back(x);
  }
  v = "/";
  p = "";
  f = nullptr;
  for (size_t i = 0; i < seg.size(); i++) { v += (i ? "/" : "") + seg[i]; if (i) p += "/" + seg[i]; }
  if (!p.length()) p = "/";
  if (!seg.size()) return true;                       // the root: lists sd and int
  if (seg[0] == "sd" && sdOk) f = &SD;
  else if (seg[0] == "int" && intOk) f = &LittleFS;
  else return false;
  return true;
}
static std::vector<String> termArgs(const String &line) {   // words; "quoted text" stays one word
  std::vector<String> a;
  String w;
  bool q = false, any = false;
  for (char c : line) {
    if (c == '"') { q = !q; any = true; continue; }
    if (c == ' ' && !q) { if (any) a.push_back(w); w = ""; any = false; continue; }
    w += c; any = true;
  }
  if (any) a.push_back(w);
  return a;
}
static const char *TERM_HELP =
  "files     ls [-a] [dir]   cd <dir>   pwd   cat <file>   rm [-r] <path>\n"
  "          mkdir <dir>   mv <from> <to>   cp <file> <to>\n"
  "          echo <text> > file   echo <text> >> file   (/sd = microSD, /int = internal)\n"
  "system    df   mem   uptime   date [unix time|clear]   wifi   ver   whoami   (ls -l: with dates)\n"
  "apps      ps   run <id>   exit   reboot\n"
  "audio     audio [sug | off | <bclk> <lrc> <din> <mic>]   the speaker and microphone pins (-1 = none)\n"
  "          companion [status | scan | found | connect <name|mac> | disconnect | forget | run <lua>]   QuasiOS Companion\n"
  "other     devices   pet [...]   auto [on|off|run <n>|ev <dev> <state>|cx dev|out|in on|off|cmd|ask <dev> <name>|ans <dev> <id> <text>]   clear   (USB only: rx <path> <size> <crc32>)\n"
  "install   appinst begin <id>, rx the files into /.sys/apps/.inst-<id>/, appinst commit <id>\n"
  "update    update check | apply | back   (USB only; the files: rx /.sys/runtime/update.bin, update-bt.bin)\n";

// Runs one command; writes its answer to `con`. web = from the web terminal.
static void runCommand(const String &raw, String &cwd, bool web) {
  String line = raw;
  line.trim();
  std::vector<String> a = termArgs(line);
  if (!a.size()) return;
  String c = a[0];
  auto path = [&](size_t i, fs::FS *&f, String &p, String &v) {
    if (!termPath(cwd, i < a.size() ? a[i] : String(), f, p, v)) { con->printf("%s: not found (use /sd or /int)\n", i < a.size() ? a[i].c_str() : ""); return false; }
    return true;
  };
  fs::FS *f; String p, v;
  if (c == "help" || c == "?") {
    con->print(TERM_HELP);
  } else if (c == "ps") {
    for (auto &pr : PROCS) con->printf("%s %-10s %s\n", &pr == osProc ? "*" : " ", pr.id, pr.name);
#ifndef QUASIOS_BT
    if (qs::isMine(osProc)) con->printf("* %-10s %s (script app)\n", osProc->id, osProc->name);
#endif
  } else if (c == "mem") {
    memReport();
#ifndef QUASIOS_BT
  } else if (c == "pet") {
    pets::console(line);
  } else if (c == "auto") {   // Q Automate: auto | auto on|off | auto run <n> | auto ev <device> <state text>
    if (a.size() > 1 && (a[1] == "on" || a[1] == "off")) feat::set(feat::AUTO, a[1] == "on");
    else if (a.size() > 2 && a[1] == "run" && a[2].toInt() >= 1 && a[2].toInt() <= (int)autom::rules.size()) autom::fire(autom::rules[a[2].toInt() - 1], "console");
    else if (a.size() > 3 && a[1] == "ev") { int at = line.indexOf(a[2]) + a[2].length() + 1; autom::devStatus(a[2], line.substring(at), true); }
    else if (a.size() > 3 && a[1] == "cx") {   // auto cx dev|out|in on|off
      prefs.begin("auto", false); prefs.putBool(a[2].c_str(), a[3] == "on"); prefs.end();
      autom::cxLoad();
      if (a[2] == "in" && a[3] == "on" && autom::hookKey.length() != 24) {
        char b[25]; for (int i = 0; i < 24; i++) b[i] = "abcdefghijkmnpqrstuvwxyz23456789"[esp_random() % 32]; b[24] = 0;
        prefs.begin("auto", false); prefs.putString("key", b); prefs.end(); autom::cxLoad();
      }
    }
#ifdef HOME_SELFTEST
    else if (a.size() > 2 && a[1] == "ht") {   // auto ht add | del: the test rules (names "HT ...")
      if (a[2] == "add") {
        auto R = [](const char *name, uint8_t w, const char *wa, const char *wb, const char *wc, uint8_t d, const char *da, const char *db, const char *dc) {
          autom::Rule r; r.name = name; r.w = w; r.a = wa; r.b = wb; r.c = wc; r.nact = 1; r.act[0].d = d; r.act[0].a = da; r.act[0].b = db; r.act[0].c = dc;
          String e = autom::check(r); if (e.length()) { con->println(String(name) + ": " + e); return; }
          r.everyAt = millis(); autom::rules.push_back(r);
        };
        R("HT LED off", autom::W_HOME, "LED", "off", "", autom::D_NOTIFY, "LED went {text}", "", "");
        R("HT any", autom::W_HOME, "", "", "", autom::D_LOG, "{device} is {text}", "", "");
        R("HT Forno 1 min", autom::W_HOME, "Forno", "on", "1", autom::D_NOTIFY, "Forno on too long: {text}", "", "");
        R("HT all off", autom::W_EVERY, "10080", "", "", autom::D_HOME_SET, "*", "off", "");
        R("HT dim", autom::W_EVERY, "10080", "", "", autom::D_HOME_SET, "Dimmer", "bri", "65");
        R("HT bad", autom::W_EVERY, "10080", "", "", autom::D_HOME_SET, "Nobody", "on", "");
        R("HT bad bri", autom::W_EVERY, "10080", "", "", autom::D_HOME_SET, "LED", "bri", "300");
      } else for (size_t i = autom::rules.size(); i-- > 0;) if (autom::rules[i].name.startsWith("HT ")) autom::rules.erase(autom::rules.begin() + i);
      autom::save();
    }
#endif
    else if (a.size() > 1 && a[1] == "home") {   // auto home | auto home add <name> <type> <ip> [ch] | auto home find | auto home <name|*> on|off|toggle|bri|preset [n]
      if (!autom::cx[autom::CX_HOME]) con->println("home: the connection Home is off (auto cx home on)");
      else {
        if (!autom::home::loaded) autom::home::load();
        autom::home::tick();
        if (a.size() > 4 && a[2] == "add") {
          autom::home::Dev d;
          int t = autom::home::typeOf(a[4]);
          if (a.size() < 6 || t < 0 || !autom::home::parseIp(a[5], d.ip, d.port) || !autom::home::nameOk(a[3]) || autom::home::byName(a[3])) con->println("home add <name> shelly1|shelly|tasmota|wled <ip> [channel]");
          else { d.name = a[3]; d.type = t; d.ch = a.size() > 6 ? constrain(a[6].toInt(), 0L, 7L) : 0; autom::home::list.push_back(d); autom::home::gen++; autom::home::save(); con->println("added"); }
        } else if (a.size() > 2 && a[2] == "find") { autom::home::found.clear(); autom::home::finding = autom::home::push(autom::home::OP_FIND, -1); con->println("looking (auto home again in a few seconds)"); }
        else if (a.size() > 2 && a[2] == "ident" && a.size() > 3) { uint32_t ip; uint16_t pt; if (autom::home::parseIp(a[3], ip, pt)) autom::home::push(autom::home::OP_IDENT, -1, 0, "", ip, pt); con->println("checking"); }
        else if (a.size() > 3) { String e = autom::home::act(a[2], a[3], a.size() > 4 ? a[4] : String(""), "console"); con->println(e.length() ? "home: " + e : String("sent")); }
        for (auto &d : autom::home::list) con->printf("  %-16s %-8s %-15s ch%d%s  %s%s%s\n", d.name.c_str(), autom::home::TYPE[d.type], autom::home::ipStr(d.ip, d.port).c_str(), d.ch, d.light ? " light" : "",
                                                     d.on < 0 ? "?" : d.on ? "ON" : "off", d.bri >= 0 ? (" " + String(d.bri) + "%").c_str() : "", d.err ? (String(" (") + autom::home::ERR[d.err] + ")").c_str() : "");
        for (auto &f : autom::home::found) con->printf("  found: %s %s %s\n", f.name.c_str(), autom::home::TYPE[f.type], autom::home::ipStr(f.ip, f.port).c_str());
        if (autom::home::identMsg.length()) con->println("  " + autom::home::identMsg);
        if (autom::home::finding) con->println("  still looking...");
      }
    }
    else if (a.size() > 3 && (a[1] == "cmd" || a[1] == "ask")) {   // auto cmd|ask <device> <name> [text]
      int at = line.indexOf(a[3]) + a[3].length() + 1;
      String e = devs::mailAdd(a[2], a[1] == "ask" ? nlp::K_ASK : nlp::K_CMD, a[3], at < (int)line.length() ? line.substring(at) : String(""), 120, "console");
      con->println(e.length() ? "not queued: " + e : String("queued"));
    }
    else if (a.size() > 4 && a[1] == "ans") {   // auto ans <device> <id> <text>: as if the board answered
      int at = line.indexOf(a[4], line.indexOf(a[3]) + a[3].length());
      devs::mailAnswer(a[2], a[3].toInt(), nlp::RES_OK, line.substring(at));
    }
    con->printf("Q Automate: %s, %d rules, clock %s\n", feat::on(feat::AUTO) ? "on" : "off", (int)autom::rules.size(), clockValid() ? "ok" : "unknown");
    for (size_t i = 0; i < autom::rules.size(); i++) { auto &r = autom::rules[i]; con->printf("  %d %s %-24s %s  last: %s\n", (int)i + 1, r.on ? "on " : "off", r.name.c_str(), autom::WHEN[r.w].id, r.last.c_str()); }
    for (auto &n : autom::notes) con->printf("  note %u: %s\n", (unsigned)n.seq, n.text.c_str());
    con->printf("  connections: devices %s, calls out %s, calls in %s, home %s%s%s\n", autom::cx[1] ? "on" : "off", autom::cx[2] ? "on" : "off", autom::cx[3] ? "on" : "off", autom::cx[4] ? "on" : "off",
                autom::cx[3] ? "  /hook/" : "", autom::cx[3] ? autom::hookKey.c_str() : "");
    for (auto &m : devs::mail) con->printf("  mail %u for %s: %s %s \"%s\" (%s)\n", m.id, m.dev.c_str(), m.kind == nlp::K_ASK ? "ask" : "cmd", m.name.c_str(), m.text.c_str(), m.state ? "taken" : "waiting");
  } else if (c == "qr" && a.size() > 1) {   // a QR on the screen (NAS): qr wifi | qr <text>
    if (osProc != DEFAULT_PROC) con->println("qr: only while the NAS runs");
    else {
      String ssid, t = a[1] == "wifi" ? shr::wifiNet(ssid) : line.substring(line.indexOf(' ') + 1);
      String e = shr::showQr(t, a[1] == "wifi" ? "WI-FI" : "QR", a[1] == "wifi" ? ssid : t.substring(0, 40), "", 120);
      con->println(e.length() ? "qr: " + e : String("qr: on the screen for 2 minutes"));
    }
  } else if (c == "logo" && a.size() > 1) {   // plays an intro now: logo <n> (0-4 built in, then the card's, by name)
    nas::playLogo(a[1].toInt());
#endif
#ifndef QUASIOS_BT
  } else if (c == "audio") {
    aud::console(*con, a);
#ifdef COMPANION_TX
  } else if (c == "companion") {
    cmp::console(*con, a);
#endif
#endif
#ifdef RGB_LED_PINS
  } else if (c == "led") {              // the board's RGB LED: led <r> <g> <b> (0-255) | off | <pin> <r> <g> <b>
    int pin = -1, k = 1;
    if (a.size() == 5) { pin = a[1].toInt(); k = 2; }
    int r = 0, g = 0, b = 0;
    if (a.size() >= (size_t)k + 3) { r = constrain(a[k].toInt(), 0, 255); g = constrain(a[k + 1].toInt(), 0, 255); b = constrain(a[k + 2].toInt(), 0, 255); }
    else if (!(a.size() == 2 && a[1] == "off")) { con->println("led <r> <g> <b> (0-255) | led off | led <pin> <r> <g> <b>"); return; }
    for (int p : std::initializer_list<int> RGB_LED_PINS) if (pin < 0 || pin == p) rgbLedWrite(p, r, g, b);
    con->printf("led: %d %d %d\n", r, g, b);
#endif
#if !SD_NATIVE
  } else if (c == "sdprobe") {          // the microSD's answer to CMD0, raw (wiring check): 01 = it is there
    if (sdOk) { con->println("sdprobe: the microSD is mounted: nothing to do"); return; }
    SD.end();
    pinMode(LCD_CS, OUTPUT); digitalWrite(LCD_CS, HIGH);
    pinMode(SD_CS, OUTPUT);
    SPIClass &b = sdSpi();
    b.beginTransaction(SPISettings(400000, MSBFIRST, SPI_MODE0));
    digitalWrite(SD_CS, HIGH);
    for (int i = 0; i < 20; i++) b.transfer(0xFF);
    String r;
    for (int t = 0; t < 3; t++) {
      digitalWrite(SD_CS, LOW);
      const uint8_t c0[] = {0x40, 0, 0, 0, 0, 0x95};
      for (uint8_t x : c0) b.transfer(x);
      for (int i = 0; i < 10; i++) { uint8_t v = b.transfer(0xFF); char h[4]; snprintf(h, sizeof h, "%02X ", v); r += h; }
      digitalWrite(SD_CS, HIGH);
      b.transfer(0xFF);
      r += "| ";
    }
    b.endTransaction();
    con->println("sdprobe: CMD0 -> " + r + " (01 = the card answers; all FF = no answer: wires, power; 00 = MISO held low)");
    bool ok = sdMount(4000000, "/sd", SD_FILES);
    if (ok) { sdOk = true; con->println("sdprobe: mounted now"); } else con->println("sdprobe: still not mounted");
#endif
  } else if (c == "df") {               // used space: microSD and internal memory
    for (int st = 0; st < 2; st++) {
      uint64_t tot, used;
      storeUsage(st, tot, used);
      if (!tot) con->printf("%s: not mounted\n", st ? "internal" : "microSD");
      else con->printf("%s: %.1f%% used (%llu KB of %llu KB, %llu KB free)\n", st ? "internal" : "microSD", used * 100.0 / tot,
                       used / 1024, tot / 1024, (tot - used) / 1024);
    }
  } else if (c == "run" && a.size() > 1) {
    String why;
    const Proc *pr = findAnyProc(a[1], why);
    const char *m = pr ? missingHw(*pr) : nullptr;
    if (!pr) con->println(why + " (try: ps)");
    else if (m) con->printf("%s can't open: %s\n", pr->name, m);
    else if (pr != osProc) { con->printf("starting %s%s\n", pr->name, web ? ": this page comes back when it is running" : ""); osSwitch(pr, web ? 600 : 0); }
    else con->println("already running");
  } else if (c == "exit" || line == "app close") {
#ifdef QUASIOS_BT
    con->println("back to QuasiOS");             // QuasiOS-BT: through the loader
    osSwitch(DEFAULT_PROC, web ? 600 : 0);
#else
    if (osProc != DEFAULT_PROC) { con->println("back to the NAS"); osSwitch(DEFAULT_PROC, web ? 600 : 0); }
    else con->println("the NAS is already running");
#endif
  } else if (c == "app" && a.size() > 1) {   // old name of "run"
    const Proc *pr = findProc(a[1]);
    if (pr && pr != osProc) osSwitch(pr, 0);
  } else if (c == "appinst" && a.size() > 2) {   // the App Installer over USB: see qs::usbInstall
    con->println(qs::usbInstall(a[1], a[2]));
  } else if (c == "rx") {
    if (web) con->println("rx works only over USB");
    else osReceive(line.substring(3));
  } else if (c == "reboot") {
    con->println("restarting...");
    if (web) rebootAt = (millis() + 800) | 1; else ESP.restart();
  } else if (c == "pwd") {
    con->println(cwd);
  } else if (c == "cd") {
    if (!path(1, f, p, v)) return;
    if (f) { File d = f->open(p); bool ok = d && d.isDirectory(); if (d) d.close(); if (!ok) { con->printf("cd: %s is not a folder\n", v.c_str()); return; } }
    cwd = v;
  } else if (c == "ls" || c == "dir") {
    bool opt = a.size() > 1 && a[1].startsWith("-"), all = opt && a[1].indexOf('a') > 0, lng = opt && a[1].indexOf('l') > 0;
    if (!path(opt ? 2 : 1, f, p, v)) return;
    auto when = [&](File &e) -> String {        // -l: the file's date ("-" for 1980 and before: no clock when written)
      if (!lng) return "";
      time_t t = e.getLastWrite();
      struct tm l;
      char b[24];
      if (t < 315532800 + 86400 || !localtime_r(&t, &l)) return "                 ";
      strftime(b, sizeof b, "%d/%m/%Y %H:%M  ", &l);
      return b;
    };
    if (!f) { con->printf("sd/    microSD%s\nint/   internal memory%s\n", sdOk ? "" : " (not mounted)", intOk ? "" : " (not mounted)"); return; }
    File d = f->open(p);
    if (!d) { con->printf("ls: %s not found\n", v.c_str()); return; }
    if (!d.isDirectory()) { con->printf("%10u  %s%s\n", (unsigned)d.size(), when(d).c_str(), baseName(d.name()).c_str()); d.close(); return; }
    int n = 0;
    for (File e = d.openNextFile(); e; e = d.openNextFile()) {
      String nm = baseName(e.name());
      if (nm.startsWith(".") && !all) continue;
      if (e.isDirectory()) con->printf("%10s  %s/\n", "<dir>", nm.c_str());
      else con->printf("%10u  %s%s\n", (unsigned)e.size(), when(e).c_str(), nm.c_str());
      if (++n >= 500) { con->println("... (first 500)"); break; }
    }
    d.close();
    if (!n) con->println("(empty)");
  } else if (c == "cat" && a.size() > 1) {
    if (!path(1, f, p, v) || !f) return;
    File x = f->open(p, "r");
    if (!x || x.isDirectory()) { con->printf("cat: %s is not a file\n", v.c_str()); if (x) x.close(); return; }
    uint32_t lim = web ? 24576 : 1u << 20;
    uint8_t b[256];
    uint32_t done = 0;
    while (done < lim) { int k = x.read(b, min((uint32_t)sizeof b, lim - done)); if (k <= 0) break; con->write(b, k); done += k; }
    if (x.size() > done) con->printf("\n... (%u of %u bytes shown: download it from the NAS)\n", (unsigned)done, (unsigned)x.size());
    x.close();
  } else if (c == "rm" && a.size() > 1) {
    bool r = a[1] == "-r";
    if (!path(r ? 2 : 1, f, p, v) || !f) return;
    if (p == "/") { con->println("rm: not the whole storage"); return; }
    File x = f->open(p);
    if (!x) { con->printf("rm: %s not found\n", v.c_str()); return; }
    bool dir = x.isDirectory();
    x.close();
    if (dir && !r) { con->printf("rm: %s is a folder: rm -r to delete it with everything inside\n", v.c_str()); return; }
    rmrf(f, p);
    storeChanged();
    con->println(f->exists(p) ? "rm failed" : "deleted " + v);
  } else if (c == "mkdir" && a.size() > 1) {
    if (!path(1, f, p, v) || !f) return;
    mkdirs(*f, p);
    storeChanged();
    con->println(f->exists(p) ? "created " + v : "mkdir failed");
  } else if ((c == "mv" || c == "cp") && a.size() > 2) {
    fs::FS *f2; String p2, v2;
    if (!path(1, f, p, v) || !path(2, f2, p2, v2) || !f || !f2) return;
    File x = f->open(p, "r");
    if (!x) { con->printf("%s: %s not found\n", c.c_str(), v.c_str()); return; }
    bool dir = x.isDirectory();
    x.close();
    File d2 = f2->open(p2);                                // into a folder: keep the name
    if (d2 && d2.isDirectory()) { p2 += (p2.endsWith("/") ? "" : "/") + baseName(p); v2 += "/" + baseName(p); }
    if (d2) d2.close();
    if (c == "mv" && f == f2) { con->println(f->rename(p, p2) ? "moved to " + v2 : "mv failed"); storeChanged(); return; }
    if (dir) { con->printf("%s: folders only within the same storage (mv)\n", c.c_str()); return; }
    File in = f->open(p, "r"), out = f2->open(p2, "w");
    bool ok = in && out;
    uint8_t b[512];
    while (ok) { int k = in.read(b, sizeof b); if (k <= 0) break; ok = out.write(b, k) == (size_t)k; }
    if (in) in.close();
    if (out) out.close();
    if (ok && c == "mv") f->remove(p);
    storeChanged();
    con->println(ok ? (c == "mv" ? "moved to " : "copied to ") + v2 : c + " failed");
  } else if (c == "echo") {
    int gt = -1;
    for (size_t i = 1; i < a.size(); i++) if (a[i] == ">" || a[i] == ">>") { gt = i; break; }
    String text;
    for (size_t i = 1; i < (gt < 0 ? a.size() : (size_t)gt); i++) text += (i > 1 ? " " : "") + a[i];
    if (gt < 0) { con->println(text); return; }
    if ((size_t)gt + 1 >= a.size() || !path(gt + 1, f, p, v) || !f) { con->println("echo: where? echo text > file"); return; }
    File o = f->open(p, a[gt] == ">>" ? FILE_APPEND : FILE_WRITE);
    if (!o) { con->printf("echo: can't write %s\n", v.c_str()); return; }
    o.println(text);
    o.close();
    storeChanged();
  } else if (c == "uptime") {
    uint32_t s = millis() / 1000;
    con->printf("up %lud %luh %lum %lus\n", (unsigned long)(s / 86400), (unsigned long)(s / 3600 % 24), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
#ifndef QUASIOS_BT
#ifndef QUASIOS_BT
  } else if (c == "https" && !web && a.size() > 1) {   // USB only: https <url> - a GET, to check the certificates (certs.h)
    if (!WiFi.isConnected()) { con->println("https: not on a Wi-Fi with internet"); return; }
    uint32_t before = certs::lookedAt;
    for (int t = 0; t < 2; t++) {
      NetworkClientSecure sc;
      sc.useBuiltinCACertBundle();
      HTTPClient h;
      h.setConnectTimeout(6000);
      h.setTimeout(8000);
      int code = h.begin(sc, a[1]) ? h.GET() : -1;
      h.end();
      con->printf("https: %s -> %d %s\n", a[1].c_str(), code, code > 0 ? "" : HTTPClient::errorToString(code).c_str());
      if (code > 0 || !certs::lookup()) break;                    // not a missing root, or not on the card
      con->println("https: the root was on the microSD, again");
    }
    if (certs::lookedAt != before && certs::lastMiss.length()) con->println("https: " + certs::why());
#endif
  } else if (c == "update" && !web) {   // USB only: update check | apply | back (the files: tools/sd_send.py)
    String op = a.size() > 1 ? a[1] : "check";
    if (!sdOk) { con->println("update: no microSD"); return; }
    if (op == "check") {
      con->printf("this: %s, build %s; previous: %s; last: %s\n", OS_VERSION, FW_BUILD, rt::prevBuild().c_str(), rt::lastMsg().c_str());
      for (int k = 0; k < 2; k++) {
        const char *p = k ? rt::UPBT : rt::UPOS;
        if (!SD.exists(p)) { con->printf("%s: none\n", p); continue; }
        rt::FwInfo fi;
        uint32_t t0 = millis();
        String e = rt::verifyFw(p, k ? "bt" : "os", fi);
        con->printf("%s: %s (%u bytes, %s, %s, %u ms)\n", p, e.length() ? e.c_str() : "OK", (unsigned)fi.size, fi.board.c_str(), fi.build.c_str(), (unsigned)(millis() - t0));
      }
    } else if (op == "apply" || op == "back") {
      String e = op == "apply" ? rt::applyUpdate() : rt::toPrev();
      if (e.length()) { con->printf("update: %s\n", e.c_str()); return; }
      con->println("update: restarting into the loader");
      rt::handOff(rt::QUASIOS, true);
    } else con->println("update check | apply | back");
#endif
  } else if (c == "screen" && !web) {          // USB only: the screen's copy (screencap.h), "screen W H frame" then H rows of hex RGB565
    bool fresh = !scap::fb;
    if (!hasScreen || einkMode || !scap::tft) con->println("screen: no screen to copy");
    else if (!scap::start(W, H)) con->println("screen: not enough memory");
    else {
      if (fresh) redrawScreen();
      con->printf("screen %d %d %lu\n", W, H, (unsigned long)scap::ver);
      char line[4 * 320 + 2];
      for (int y = 0; y < H; y++) {
        int n = 0;
        for (int x = 0; x < W && x < 320; x++) n += snprintf(line + n, 5, "%04x", scap::fb[y * W + x]);
        line[n++] = '\n'; line[n] = 0;
        con->print(line);
      }
    }
  } else if (c == "date" && a.size() > 1 && !web) {   // USB only: date <unix time> (e.g. date +%s on the PC)
    uint32_t u = strtoul(a[1].c_str(), nullptr, 10);
    if (a[1] == "clear") {                     // as after a power cut: to try the apps without a clock
      timeval tv = {0, 0};
      settimeofday(&tv, nullptr);
      con->println("the clock is not set now");
      return;
    }
    if (u < 1609459200UL) { con->println("date: give the unix time, e.g. $(date +%s)"); return; }
    timeval tv = {(time_t)u, 0};               // the time only: the time zone stays as the phone set it
    settimeofday(&tv, nullptr);
    fakeClockTick(true);
    struct tm t;
    char b[40];
    if (getLocalTime(&t, 0)) { strftime(b, sizeof b, "%d/%m/%Y %H:%M:%S", &t); con->println(b); }
  } else if (c == "date") {
    struct tm t;
    char b[40];
    if (getLocalTime(&t, 0) && t.tm_year > 120) { strftime(b, sizeof b, "%d/%m/%Y %H:%M:%S", &t); con->println(b); }
    else con->println("the clock is not set yet (it comes from the phone or the internet)");
  } else if (c == "wifi" || c == "ip") {
    static const char *M[] = {"own hotspot", "joining the home network", "home network", "backup hotspot"};
    con->printf("mode: %s\n", M[netState]);
    if (netState != NET_STA) con->printf("hotspot: %s  %s  channel %d  %d connected\n", apSsid, WiFi.softAPIP().toString().c_str(), WiFi.channel(), WiFi.softAPgetStationNum());
    if (WiFi.status() == WL_CONNECTED) con->printf("home Wi-Fi: %s  %s  %d dBm\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str(), WiFi.RSSI());
    if (netState == NET_FALLBACK && staSsid.length()) con->printf("home Wi-Fi \"%s\": %s (reason %d)\n", staSsid.c_str(), staWhy(), staReason);
    con->printf("address: http://%s.local\n", hostName.c_str());
  } else if (c == "ver" || c == "uname") {
    con->printf("%s on %s, %d MB flash, running %s\n", OS_VERSION, ESP.getChipModel(), (int)(ESP.getFlashChipSize() >> 20), osProc->name);
  } else if (c == "whoami") {
    con->println(web ? (authAcc ? authAcc->name + " (master)" : String("master (no password set yet)")) : String("USB console"));
#ifndef QUASIOS_BT
  } else if (c == "devices") {
    if (!devs::list.size()) con->println("no paired devices");
    for (auto &d : devs::list)
      con->printf("%-24s %s %s%s  %s\n", d.name.c_str(), d.en ? "ESP-NOW" : "HTTP   ", d.perm & 1 ? "send " : "", d.perm & 2 ? "read" : "", d.seen ? (String((millis() - d.seen) / 1000) + " s ago").c_str() : "not seen since boot");
    con->printf("ESP Server: %s\n", devs::on ? "on" : "off");
#endif
  } else {
    con->printf("%s: unknown command (help lists them)\n", c.c_str());
  }
}

#ifndef QUASIOS_BT
#include "usbxfer.h"
static bool usbActive() { return usbx::active; }
#else
static bool usbActive() { return false; }
#endif
static void osConsole() {
  static String line, cwd = "/sd";
#ifndef QUASIOS_BT
  if (usbx::tick()) return;                      // the USB Transfer page is connected
#endif
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') { if (line.length() < 160) line += c; continue; }
#ifndef QUASIOS_BT
    if (line == "QUSB1") { line = ""; usbx::start(); return; }   // the USB Transfer page says hello
#endif
    if (line.length()) runCommand(line, cwd, false);
    line = "";
  }
}

// ---------- BOOT button: wakes the screen, events to the process, hold 3 s = back to the default ----------
static void osButton() {
  static uint32_t pressedAt = 0;
  static bool longSent = false, swallow = false;
  bool down = digitalRead(PIN_BOOT) == LOW;
  uint32_t now = millis();
  if (down && !pressedAt) {
    pressedAt = now;
    screenKeep();                       // any press: the screen stays on a while longer
    longSent = false;
    swallow = hasScreen && !screenOn && !einkMode;   // first press only switches the screen back on
    if (swallow) setScreen(true);
  }
  if (down && pressedAt && !swallow) {
    if (!longSent && now - pressedAt > 800) { longSent = true; if (osProc->button) osProc->button(BTN_LONG); }
#ifdef QUASIOS_BT
    if (now - pressedAt > 3000 && !switchTo) osSwitch(DEFAULT_PROC, 0);   // back to QuasiOS
#else
    if (now - pressedAt > 3000 && osProc != DEFAULT_PROC && !switchTo) osSwitch(DEFAULT_PROC, 0);
#endif
  }
  if (!down && pressedAt) {
    if (!swallow && !longSent && now - pressedAt > 30 && osProc->button) osProc->button(BTN_SHORT);
    pressedAt = 0;
  }
}

// ---------- boot ----------
static void osBoot() {
  Serial.begin(115200);
  delay(800);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  heapAtBoot = memLast = ESP.getFreeHeap();
  bool viaLoader = rt::markSelf();             // tell the loader what is in the program slot
#ifndef QUASIOS_BT
  rt::updBoot();                               // a new version from an update: the loader stays the start for 45 s
#endif
  osProc = bootProc();
  homeProc = DEFAULT_PROC;
  uint16_t needs = osProc->needs;
  Serial.printf("\n%s on %s: starting %s\n", OS_VERSION, BOARD_NAME, osProc->name);
  if (crashNote.length()) Serial.printf("os: last crash: %s\n", crashNote.c_str());

  useTz(tzSaved());   // the chip kept the time over the restart: local time at once
  fakeClockBegin();   // the files' dates until the clock is set (app_common.h)
  prefs.begin("os", true);
  bgFiles = prefs.getBool("bgf", true);
  davZip = prefs.getBool("davzip", true);
  prefs.end();

  // screen
  prefs.begin("lcd", true);
  screenPref = prefs.getUChar("scr", 0);
  prefs.end();
  loadLcdCfg();
  // an e-ink panel can't be detected like the LCDs (it never answers): chosen in Settings
  // a screen soldered on the board (board.h) is there: no need to ask the bus
  hasScreen = screenPref == 1 || (screenPref == 0 && (lcd.drv == 2 || SCREEN_ON_BOARD || detectPanel()));
  boardSpiBegin();                             // the screen's bus, and the microSD's if it has its own
  loadDisplayPrefs();
  initDisplay();
  if (hasScreen && !einkMode) attachBacklight();
  if (osProc->theme >= 0) { theme = osProc->theme; applyTheme(); }   // each app has its own colour
  esp_reset_reason_t why = esp_reset_reason();
  // the QuasiOS intro: at power-on and at every reboot, not when the restart only opens another app
  bool appSwitch = (why == ESP_RST_SW && appSwitchBoot == APP_SWITCH_MAGIC) || viaLoader;
  appSwitchBoot = 0;
#ifndef QUASIOS_BT
  if (why == ESP_RST_POWERON || why == ESP_RST_EXT || (why == ESP_RST_SW && !appSwitch)) bootLogo();
#else
  (void)appSwitch;
#endif
  gfx->fillScreen(RGB565_BLACK);
  gfx->setTextColor(C_FG);
  gfx->setTextSize(1);
  gfx->setCursor(4, H / 2 - 4);
  gfx->printf("starting %s...", osProc->name);
  memMark("screen");

  // storage: only what the process uses (the internal flash also as fallback for a missing card)
  startServices(needs & (SVC_SD | SVC_LFS));   // storage only: the network isn't up yet
  memMark("storage");
#ifndef QUASIOS_BT
  rt::bootFiles();                             // after an update: its QuasiOS-BT, or the files of a going back
#endif
#ifdef QUASIOS_BT
  {                                            // Blue Radar crashed 3 times in a row: back to QuasiOS
    prefs.begin("os", false);
    uint8_t n = resetName(why) ? prefs.getUChar("btcrash", 0) + 1 : 0;
    prefs.putUChar("btcrash", n);
    prefs.end();
    if (n >= 3) { Serial.println("runtime: Blue Radar keeps crashing, back to QuasiOS"); prefs.begin("os", false); prefs.putUChar("btcrash", 0); prefs.end(); rt::toQuasi(); }
  }
#endif

  loadAccounts();
  restoreSession();
  memMark("accounts");

  // network: same settings for every process
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  snprintf(apSsid, sizeof apSsid, "QuasiPC-%02X%02X", mac[4], mac[5]);
  prefs.begin("net", true);
  netMode = prefs.getUChar("mode", 0);
  staSsid = prefs.getString("ssid", "");
  staPass = prefs.getString("pass", "");
  apPass = prefs.getString("ap", AP_DEFAULT_PASS);
  if (apPass == "undefined" || apPass == "null") {   // saved by an old NAS page (its field read as nothing): back to the default
    apPass = AP_DEFAULT_PASS;
    prefs.end(); prefs.begin("net", false); prefs.remove("ap"); prefs.end(); prefs.begin("net", true);
  }
  String apn = prefs.getString("apssid", "");
  hostName = prefs.getString("host", "quasipc");
  apChannel = prefs.getUChar("apch", 1);
  if (apChannel < 1 || apChannel > 13) apChannel = 1;
  prefs.end();
  if (apn.length()) snprintf(apSsid, sizeof apSsid, "%s", apn.c_str());
  WiFi.onEvent([](arduino_event_id_t e, arduino_event_info_t info) {
    if (e == ARDUINO_EVENT_WIFI_AP_STACONNECTED || e == ARDUINO_EVENT_WIFI_STA_GOT_IP) wifiEvt = 1;
    else if (e == ARDUINO_EVENT_WIFI_AP_STADISCONNECTED) wifiEvt = 2;
    else if (e == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) staReason = info.wifi_sta_disconnected.reason;
  });
  WiFi.setHostname(hostName.c_str());
  if (!(needs & SVC_OWNNET)) netBegin();
  memMark("wifi");
  startServices(needs);   // name.local, clock
  memMark("mdns+clock");

  osRoutes();
  osServices();
  memMark("devices");
#if defined(COMPANION_TX) && !defined(QUASIOS_BT)
  cmp::begin();                                // a QuasiOS Companion, if one is wired (companion.h)
#endif
  if (einkMode) eink::procChanged();
  osProc->start();
  server.begin();
  memMark(osProc->id);

  if (einkMode) Serial.printf("screen: e-ink %dx%d rot %d\n", W, H, lcd.rot);
  else Serial.printf("LCD %s %dx%d off %d,%d/%d,%d rot %d inv %d bgr %d\n", lcd.drv ? "ST7789" : "ST7735",
                     W, H, lcd.c1, lcd.r1, lcd.c2, lcd.r2, lcd.rot, lcd.ips, lcd.bgr);
  Serial.printf("%s  LCD:%s  SD:%s  internal:%s\nWi-Fi %s / %s -> http://%s\n", osProc->name,
                !hasScreen ? "none" : lcdOk ? "ok" : "FAIL", sdOk ? "ok" : "none", intOk ? "ok" : "off",
                apSsid, apPass.c_str(), WiFi.softAPIP().toString().c_str());
  Serial.printf("mode: %s  home Wi-Fi: %s  accounts: %d (master %s)\n", netMode ? "network" : "hotspot",
                staSsid.length() ? staSsid.c_str() : "-", (int)accounts.size(), hasMaster() ? "yes" : "no");
  memReport();
}

// ---------- main loop ----------
static void osTick() {
  osConsole();
  if (switchTo && (int32_t)(millis() - switchAt) >= 0) doSwitch();
  SYS_TIME("web", server.handleClient());
  SYS_TIME("devices", osBgTick());
  fakeClockTick();
#ifndef QUASIOS_BT
  rt::updTick();
#endif
  if (einkMode) eink::tick();
#if defined(COMPANION_TX) && !defined(QUASIOS_BT)
  SYS_TIME("companion", cmp::tick());
#endif
  SYS_TIME("screencap", scap::tick());
  if (rebootAt && (int32_t)(millis() - rebootAt) >= 0) ESP.restart();
  if (dnsOn) SYS_TIME("dns", dns.processNextRequest());
  SYS_TIME("net", netTick());
  ntpTick();
  osButton();

  static uint32_t lastSec = 0;
  if (millis() - lastSec >= 1000) {
    lastSec = millis();
    // screen saver: off after N s without taps on a phone page (or BOOT presses); apps made for the screen (Text to screen, Clock, Dino Dash) keep it on
    uint16_t aoff = autoOffSecs();
    // after a start the screen stays on at least 3 minutes: a restart from the phone (e.g. to join the home
    // Wi-Fi) leaves nobody tapping, and a dark board looked switched off instead of restarted
    if (hasScreen && !einkMode && screenOn && lampPct < 0 && aoff && millis() > 180000UL && !(osProc->hw & HW_SCREEN) && (int32_t)(millis() - screenActAt) > (int32_t)(aoff * 1000UL) && !spotHolds()) setScreen(false);   // never during a spot   // e-ink: nothing to save
    sampleCpu();
#ifndef QUASIOS_BT
    SYS_TIME("auto", autom::tick());   // Q Automate (nothing when it's off)
#endif
    static int n = 0;
    if (++n % 10 == 0  && !usbActive()) Serial.printf("cpu %d%%  heap free %lu B (lowest %lu)\n", cpuPct, (unsigned long)ESP.getFreeHeap(),
                                     (unsigned long)ESP.getMinFreeHeap());
    if (n == 30 && osProc != DEFAULT_PROC) {   // it ran fine for 30 s: reset the failed-start counter
      prefs.begin("os", false);
      prefs.putUChar("boots", 0);
      prefs.end();
    }
  }

  certs::tick();   // a root an HTTPS call missed: looked for on the microSD (here: the card shares the bus with the screen)
  SYS_TIME("app", osProc->tick());
  delay(1);   // let the idle task run (also what makes the CPU % meaningful)
}
