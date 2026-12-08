// Paired devices (the ESP Server, part of the NAS): other ESP32 boards that keep their logs,
// files and state on QuasiPC, read shared files, and (if allowed) take commands and
// questions from Q Automate (the mailbox below).
//
// Pairing: the master presses "Pair a device" in the web page; the NAS shows a
// 6-digit PIN (page and LCD) valid for 10 minutes. The device sends it once:
//   POST /dev/pair?name=<name>&pin=<pin>     -> its key (32 hex characters)
// and keeps the key. Only a hash of the key is stored on the NAS.
// Then, with the header "Authorization: Bearer <key>":
//   POST /dev/log[?f=<log>][&stamp=1]  body = text, appended to the log of the day
//   POST /dev/put?f=<file>             body = a whole file (replaced)
//   GET  /dev/ping                     -> {"name":..,"time":<unix time, 0 if unknown>}
//   POST /dev/notify?app=..&title=..&text=..   a notification on the screen (notify.h)
//   POST /dev/status?s=<state>[&t=<text>]   the device's state (e.g. guarding): shown by
//                                      QuasiPets for the DogC pet, and logged in logs/status
//   GET  /dev/list?d=<folder>          -> {"d":..,"files":[{"n":..,"s":..,"dir":..}]}
//   GET  /dev/get?f=<file>[&off=N][&len=N]  -> the file (or a piece of it)
// Permissions, chosen by the master for each device: Send (log, put, status,
// publish in /Shared/<device>/) and Read (the /Shared folder). A device can
// always read its own folder. Paths: "files/x", "logs/x" (its own folder),
// "shared/..." (/Shared on the NAS; put with shared=1 writes /Shared/<device>/x).
// /dev/log and /dev/put carry binary bodies: the web server does not read the
// URL's ?arguments for them, so clients send them in an "X-Args" header too
// (same text: f=today.csv&stamp=1). NasLogger does it.
// Everything is tidy, one folder per device (microSD, internal memory without a card):
//   /.sys/devices/<name>/logs/<log>-YYYY-MM-DD.log   (<log>.log when the NAS has no clock yet;
//                                                 rotates at 1 MB, previous one kept as .old)
//   /.sys/devices/<name>/files/<file>
// The body is written to storage while it arrives (never kept whole in RAM).
// /.sys/devices is hidden from people not logged in when the first device pairs.
// The client library for the other boards is in extras/NasLogger.
//
// ESP-NOW is the main link (nas_espnow.h: same PIN, same folders, no IP address
// needed; DogC uses it). This HTTP API is the backup, for boards or moments
// where ESP-NOW can't be used.
// Included by proc_nas.h.
#pragma once
#include "nas_link_proto.h"
namespace ntf { static bool push(const String &from, const String &app, const String &title, const String &text); }   // notify.h

namespace devs {

struct Dev {
  String name, hash;     // hash of the HTTP key ("" for ESP-NOW devices)
  uint32_t seen = 0;     // millis() of the last request (0 = not since boot)
  String ip;             // HTTP: its IP; ESP-NOW: its MAC address
  String mac;            // its MAC address once it has used ESP-NOW (kept in NVS, for the presence ping)
  uint32_t bytes = 0;    // received since boot
  String st, stText;     // last state sent with /dev/status or T_STATUS ("" = none), and its text
  uint32_t stAt = 0;     // millis() when it came
  // ESP-NOW devices (nas_espnow.h)
  bool en = false;
  uint8_t key[16], kid[4];
  bool live = false;     // a session is open (after its HELLO)
  uint8_t sess[7];
  uint32_t lastSeq = 0;
  uint8_t perm = 1;      // PERM_SEND | PERM_READ | PERM_CMD
  uint8_t caps = 0;      // what its HELLO said it can do (nlp::C_MAIL: takes commands and questions)
  uint8_t ack[nlp::FRAME_MAX];            // last ACK / REPLY, sent again if the same frame comes again
  uint8_t ackLen = 0;
  String stats;          // its last statistics (Remote Stats, rstat.h): "cpu=12 ram=40 ...", RAM only
  uint32_t statsAt = 0;  // millis() when they came (0 = none since boot)
};
static std::vector<Dev> list;
static const size_t MAX_DEVICES = 16;
static const uint32_t MAX_LOG_BODY = 64 * 1024, MAX_FILE_BODY = 1024 * 1024, ROTATE_LOG = 1024 * 1024;
static const char *ROOT = "/.sys/devices";
static const char *SHARED = "/Shared";   // files every device with the Read permission can read
enum : uint8_t { PERM_SEND = 1, PERM_READ = 2, PERM_CMD = 4 };   // CMD: takes commands and questions (off unless the master gives it)
static uint8_t pinPerm = PERM_SEND;      // what the device paired with the current PIN may do

// The ESP Server is off until the master turns it on (NAS > Apps > ESP Server):
// then /dev/* answers and ESP-NOW listens (only while some board uses it).
static bool on = false;
static String pin;                 // "" = pairing closed
static uint32_t pinUntil = 0;
static uint8_t pinFails = 0;
static bool pinOnLcd = false;

static int storeIdx() { return sdOk ? 0 : 1; }
static fs::FS *fsys() { return store(storeIdx()); }
static String devDir(const Dev &d) { return String(ROOT) + "/" + d.name; }

static void load() {
  list.clear();
  prefs.begin("devs", true);
  String all = prefs.isKey("list") ? prefs.getString("list", "") : String("");
  on = prefs.isKey("on") ? prefs.getBool("on", false) : all.length() > 0;   // already in use before the switch existed: stays on
  prefs.end();
  int st = 0;
  while (st < (int)all.length()) {
    int e = all.indexOf('\n', st);
    if (e < 0) e = all.length();
    String line = all.substring(st, e);
    st = e + 1;
    int t = line.indexOf('\t');
    if (t <= 0) continue;
    Dev d;
    d.name = line.substring(0, t);
    int t2 = line.indexOf('\t', t + 1);
    d.hash = line.substring(t + 1, t2 < 0 ? line.length() : t2);
    if (t2 > 0 && line.length() - t2 - 1 == 32) {   // ESP-NOW device: "name<TAB><TAB>key"
      String k = line.substring(t2 + 1);
      for (int i = 0; i < 16; i++) d.key[i] = strtoul(k.substring(2 * i, 2 * i + 2).c_str(), nullptr, 16);
      nlp::kidFor(d.key, d.kid);
      d.en = true;
    }
    list.push_back(d);
  }
  prefs.begin("devs", true);                       // permissions: "name<TAB>n" lines
  String pm = prefs.isKey("perm") ? prefs.getString("perm", "") : String("");
  prefs.end();
  for (auto &d : list) {
    int i = pm.indexOf(d.name + "\t");
    while (i > 0 && pm[i - 1] != '\n') i = pm.indexOf(d.name + "\t", i + 1);
    if (i >= 0) d.perm = pm.substring(i + d.name.length() + 1).toInt() & 7;
  }
  prefs.begin("devs", true);                       // MAC addresses: "name<TAB>AA:BB:CC:DD:EE:FF" lines
  String mc = prefs.isKey("macs") ? prefs.getString("macs", "") : String("");
  prefs.end();
  for (int st2 = 0; st2 < (int)mc.length();) {
    int e = mc.indexOf('\n', st2);
    if (e < 0) e = mc.length();
    int t = mc.indexOf('\t', st2);
    if (t > st2 && t < e) { Dev *d = nullptr; String n = mc.substring(st2, t); for (auto &x : list) if (x.name == n) d = &x; if (d) d->mac = mc.substring(t + 1, e); }
    st2 = e + 1;
  }
}
static void save() {
  String all;
  for (auto &d : list) {
    all += d.name + "\t" + d.hash;
    if (d.en) {
      char k[33];
      for (int i = 0; i < 16; i++) sprintf(k + 2 * i, "%02x", d.key[i]);
      all += "\t" + String(k);
    }
    all += "\n";
  }
  String pm;
  String mc;
  for (auto &d : list) { pm += d.name + "\t" + String(d.perm) + "\n"; if (d.mac.length()) mc += d.name + "\t" + d.mac + "\n"; }
  prefs.begin("devs", false);
  prefs.putString("list", all);
  prefs.putString("perm", pm);
  prefs.putString("macs", mc);
  prefs.end();
}

static Dev *byName(const String &n) {
  for (auto &d : list) if (d.name == n) return &d;
  return nullptr;
}
// The device of this request (key in "Authorization: Bearer ..."), or nullptr.
static Dev *fromRequest() {
  String h = server.header("Authorization");
  if (!h.startsWith("Bearer ")) return nullptr;
  String key = h.substring(7);
  key.trim();
  if (key.length() != 32) return nullptr;
  String hh = sha256Hex(key);
  for (auto &d : list) {
    if (d.hash == hh) {
      d.seen = millis() | 1;
      d.ip = server.client().remoteIP().toString();
      return &d;
    }
  }
  return nullptr;
}

static bool clockOk(struct tm &t) { return getLocalTime(&t, 0) && t.tm_year > 120; }
static String stampNow() {
  struct tm t;
  char b[24];
  if (clockOk(t)) strftime(b, sizeof b, "%Y-%m-%d %H:%M:%S ", &t);
  else snprintf(b, sizeof b, "+%lus ", (unsigned long)(millis() / 1000));
  return b;
}

static bool nameOk(const String &n) {   // file and log names: letters, digits, . _ - (no hidden files)
  return validName(n) && n[0] != '.' && n.indexOf("..") < 0;
}

// One folder or file name in a path a device asks for: no hidden names, no "..".
static bool segOk(const String &s) {
  if (!s.length() || s.length() > 64 || s[0] == '.' || s.indexOf("..") >= 0) return false;
  for (char c : s) if ((uint8_t)c < 0x20 || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') return false;
  return true;
}
// A path from a device: "" / "files/x" / "logs/x" = its own folder, "shared/..." = /Shared.
// Returns the path on the storage, "" if not valid; `shared` tells which one.
static String devPath(const Dev &d, String p, bool &shared) {
  while (p.endsWith("/")) p.remove(p.length() - 1);
  shared = p == "shared" || p.startsWith("shared/");
  String rest = shared ? p.substring(6) : (p.length() ? "/" + p : String());
  int depth = 0;
  for (int s = 1; s < (int)rest.length();) {
    int e = rest.indexOf('/', s);
    if (e < 0) e = rest.length();
    if (!segOk(rest.substring(s, e)) || ++depth > 6) return "";
    s = e + 1;
  }
  return (shared ? String(SHARED) : devDir(d)) + rest;
}
static bool mayRead(const Dev &d, bool shared) { return !shared || (d.perm & PERM_READ); }

// Opens (append) the log of the day for a device: logs/<log>-YYYY-MM-DD.log,
// or logs/<log>.log rotating at 1 MB while the NAS has no clock.
static File openLog(fs::FS &f, const Dev &d, const String &name) {
  String dir = devDir(d) + "/logs";
  mkdirs(f, dir);
  String path;
  struct tm t;
  if (clockOk(t)) {
    char day[16];
    strftime(day, sizeof day, "%Y-%m-%d", &t);
    path = dir + "/" + name + "-" + day + ".log";
  } else {
    path = dir + "/" + name + ".log";
    File x = f.open(path, "r");
    bool big = x && x.size() >= ROTATE_LOG;
    if (x) x.close();
    if (big) { f.remove(path + ".old"); f.rename(path, path + ".old"); }
  }
  return f.open(path, FILE_APPEND);
}

// A device's state (DogC: guarding, sniffing...): kept in RAM for QuasiPets and,
// when it changes, written in its "status" log. False = not a valid state word.
static bool setStatus(Dev &d, const String &st, const String &text) {
  if (!st.length() || st.length() > 16) return false;
  for (char c : st) if (!(islower((unsigned char)c) || isdigit((unsigned char)c) || c == '-')) return false;
  String t = text.substring(0, 100);
  for (auto &c : t) if ((uint8_t)c < 0x20) c = ' ';
  bool changed = st != d.st || t != d.stText;
  autom::devStatus(d.name, t.length() ? st + " " + t : st, changed);   // Q Automate
  d.st = st; d.stText = t; d.stAt = millis() | 1; d.seen = d.stAt;
  fs::FS *f = fsys();
  if (changed && f) {
    File o = openLog(*f, d, "status");
    if (o) { o.print(stampNow()); o.print(st); if (t.length()) { o.print(" "); o.print(t); } o.print("\n"); o.close(); storeChanged(); }
  }
  return true;
}

// Its CPU / RAM / GPU / disks for Remote Stats (rstat.h): kept in RAM only, never logged
// (they come every few seconds). False = not a statistics text.
static bool setStats(Dev &d, const String &text) {
  String t = text.substring(0, nlp::STATS_MAX);
  for (auto &c : t) if ((uint8_t)c < 0x20 || (uint8_t)c > 0x7e) c = ' ';
  t.trim();
  if (!t.length() || t.indexOf('=') < 0) return false;
  d.stats = t; d.statsAt = millis() | 1; d.seen = d.statsAt;
  return true;
}

// After a pairing: its folders, and /.sys/devices hidden from people not logged in
static void afterPair(Dev &d) {
  d.seen = millis() | 1;
  d.perm = pinPerm;
  save();
  if (fsys()) { mkdirs(*fsys(), devDir(d) + "/logs"); mkdirs(*fsys(), devDir(d) + "/files"); }
  bool rule = false;
  for (auto &r : guest.rules) if (r.s == storeIdx() && r.path == ROOT) rule = true;
  if (!rule) { guest.rules.push_back({(uint8_t)storeIdx(), ROOT, P_NONE}); saveAccounts(); }
  Serial.printf("devices: %s paired (%s)\n", d.name.c_str(), d.en ? "ESP-NOW" : d.ip.c_str());
}

static void showPinOnLcd() {
  if (!hasScreen || pin == "") return;
  setScreen(true);   // the PIN must be readable
  stopVideo();
  if (animCv) { animEnd(); dashPage = 0; }
  mode = M_INFO;
  curPath = "";
  showMessage("PAIRING", "\nPIN  " + pin + "\n\nvalid for 10 minutes");
  pinOnLcd = true;
}
static void closePin() {
  pin = "";
  pinFails = 0;
  if (pinOnLcd && mode == M_INFO && curPath == "") goHome();
  pinOnLcd = false;
}

// ---------- commands and questions for the boards (Q Automate) ----------
// Q Automate puts them here; the board fetches them: ESP-NOW POLL (nas_espnow.h, which
// also sends the MAIL nudge) or HTTP GET /dev/poll, and answers with ANSWER or POST
// /dev/answer. Only with Q Automate's "Commands and questions to devices" on (mailOn,
// off by default) and the board's Commands permission (off by default). Nothing in RAM
// otherwise: the list is empty.
struct Mail { String dev, name, text, rule; uint16_t id = 0; uint8_t kind = 0, state = 0, nudges = 0; uint32_t until = 0, nudgeAt = 0; };
static std::vector<Mail> mail;       // state: 0 waiting, 1 handed to the board
static bool mailOn = false;
static uint16_t mailId = 0;
static bool mailNameOk(const String &n) {
  if (!n.length() || n.length() > nlp::MAILNAME_MAX) return false;
  for (char c : n) if (!(islower((unsigned char)c) || isdigit((unsigned char)c) || c == '-' || c == '_')) return false;
  return true;
}
// "" = queued, else why not
static String mailAdd(const String &dev, uint8_t kind, const String &name, const String &text, uint32_t secs, const String &rule) {
  if (!mailOn) return "commands to devices are off (Q Automate > Connections)";
  if (!on) return "the ESP Server is off";
  Dev *d = byName(dev);
  if (!d) return "no device called " + dev;
  if (!(d->perm & PERM_CMD)) return dev + " may not take commands (ESP Server: give it Commands)";
  if (!mailNameOk(name)) return "the name of a command is 1-24 of a-z 0-9 - _";
  int n = 0;
  for (auto &m : mail) if (m.dev == dev) n++;
  if (n >= 4 || mail.size() >= 16) return "too many waiting for " + dev;
  Mail m;
  m.dev = dev; m.kind = kind; m.name = name; m.text = text.substring(0, 160); m.rule = rule;
  if (!++mailId) ++mailId;
  m.id = mailId;
  m.until = millis() + constrain(secs, 10u, 86400u) * 1000UL;
  mail.push_back(m);
  return "";
}
static bool mailWaiting(const String &dev) { for (auto &m : mail) if (m.dev == dev && m.state == 0) return true; return false; }
static Mail *mailNext(const String &dev, uint32_t &more) {   // the next one for this board (handed over)
  Mail *r = nullptr;
  more = 0;
  for (auto &m : mail) if (m.dev == dev && m.state == 0) { if (!r) r = &m; else more++; }
  if (r) r->state = 1;
  return r;
}
static void mailAnswer(const String &dev, uint16_t id, uint8_t res, const String &text) {
  for (size_t i = 0; i < mail.size(); i++)
    if (mail[i].dev == dev && mail[i].id == id) {
      Mail m = mail[i];
      mail.erase(mail.begin() + i);
      autom::devAnswer(m.dev, m.kind, m.name, res, text, m.rule);
      break;
    }
  if (mail.empty()) mail.shrink_to_fit();
}
static void mailTick() {
  for (size_t i = 0; i < mail.size();)
    if ((int32_t)(millis() - mail[i].until) > 0) {
      Mail m = mail[i];
      mail.erase(mail.begin() + i);
      autom::devAnswer(m.dev, m.kind, m.name, 255, m.state ? "taken, but no answer in time" : "the board didn't come to take it", m.rule);
      if (mail.empty()) mail.shrink_to_fit();
    } else i++;
}

// Called by the QuasiOS loop: the PIN expires; commands nobody took expire.
static void tick() {
  if (pin.length() && (int32_t)(millis() - pinUntil) >= 0) closePin();
  if (mail.size()) mailTick();
}

// ---------- the device API ----------
class Handler : public RequestHandler {
  Dev *cur = nullptr;
  File out;
  String outPath, tmpPath;
  int code = 0;
  bool stamp = false, lineStart = true;
  uint32_t limit = 0;

  void writeStamped(const uint8_t *p, size_t n) {   // a time stamp at the start of every line
    size_t from = 0;
    for (size_t i = 0; i < n; i++) {
      if (lineStart) {
        if (i > from) out.write(p + from, i - from);
        from = i;
        out.print(stampNow());
        lineStart = false;
      }
      if (p[i] == '\n') {
        out.write(p + from, i + 1 - from);
        from = i + 1;
        lineStart = true;
      }
    }
    if (from < n) out.write(p + from, n - from);
  }

  String head;   // the first bytes of a log, for Q Automate
  void begin(WebServer &srv, const String &uri) {
    code = 0;
    head = "";
    cur = fromRequest();
    fs::FS *f = fsys();
    if (!cur) { code = 401; return; }
    if (!(cur->perm & PERM_SEND)) { code = 403; return; }
    if (!f) { code = 507; return; }
    uint32_t len = srv.header("Content-Length").toInt();
    String name = rawArg("f").length() ? rawArg("f") : srv.arg("f");   // raw request: arguments in X-Args
    if (uri == "/dev/log") {
      if (name == "") name = "log";
      if (!nameOk(name)) { code = 400; return; }
      limit = MAX_LOG_BODY;
      stamp = (rawArg("stamp").length() ? rawArg("stamp") : srv.arg("stamp")) == "1";
      lineStart = true;
      tmpPath = "";
      out = openLog(*f, *cur, name);
    } else {
      if (!nameOk(name)) { code = 400; return; }
      limit = MAX_FILE_BODY;
      bool sh = (rawArg("shared").length() ? rawArg("shared") : srv.arg("shared")) == "1";   // publish for the other devices
      String dir = sh ? String(SHARED) + "/" + cur->name : devDir(*cur) + "/files";
      mkdirs(*f, dir);
      outPath = dir + "/" + name;
      tmpPath = dir + "/.part-" + name;   // the old file stays until the new one is complete
      stamp = false;
      out = f->open(tmpPath, "w");
    }
    if (len > limit) { if (out) out.close(); if (tmpPath.length()) f->remove(tmpPath); code = 413; return; }
    code = out ? 200 : 507;
  }

 public:
  bool canHandle(WebServer &, HTTPMethod, const String &uri) override { return uri.startsWith("/dev/"); }
  bool canRaw(WebServer &srv, const String &uri) override {
    return on && srv.method() == HTTP_POST && (uri == "/dev/log" || uri == "/dev/put");
  }

  void raw(WebServer &srv, const String &uri, HTTPRaw &r) override {
    if (r.status == RAW_START) {
      begin(srv, uri);
    } else if (r.status == RAW_WRITE) {
      if (code != 200 || !out) return;
      if (r.totalSize > limit) { code = 413; return; }
      if (head.length() < 200) head += String((const char *)r.buf, min((size_t)r.currentSize, (size_t)(200 - head.length())));   // for Q Automate
      if (stamp) writeStamped(r.buf, r.currentSize);
      else if (out.write(r.buf, r.currentSize) != r.currentSize) code = 507;
      cur->bytes += r.currentSize;
    } else {   // RAW_END / RAW_ABORTED
      if (out) out.close();
      fs::FS *f = fsys();
      if (tmpPath.length() && f) {
        if (code == 200 && r.status == RAW_END) { f->remove(outPath); f->rename(tmpPath, outPath); autom::devFile(cur->name, outPath.substring(outPath.lastIndexOf('/') + 1)); }
        else f->remove(tmpPath);
      } else if (code == 200 && r.status == RAW_END && cur) autom::devLog(cur->name, head);
    }
  }

  bool handle(WebServer &srv, HTTPMethod m, const String &uri) override {
    if (!on) { srv.send(503, "text/plain", "the ESP Server is off: turn it on in QuasiPC, Apps > ESP Server"); return true; }
    if (uri == "/dev/log" || uri == "/dev/put") {
      static const char *msg[] = {"saved", "key not valid: pair again", "too big", "storage full or missing", "bad file name",
                                  "this device may not send: ask the NAS owner for the Send permission"};
      int i = code == 200 ? 0 : code == 401 ? 1 : code == 413 ? 2 : code == 400 ? 4 : code == 403 ? 5 : 3;
      srv.send(code ? code : 500, "text/plain", msg[i]);
      return true;
    }
    if (uri == "/dev/ping") {
      Dev *d = fromRequest();
      if (!d) { srv.send(401, "text/plain", "key not valid: pair again"); return true; }
      struct tm t;
      time_t now = clockOk(t) ? time(nullptr) : 0;
      srv.send(200, "application/json", "{\"name\":\"" + d->name + "\",\"time\":" + String((uint32_t)now) + "}");
      return true;
    }
    if (uri == "/dev/poll" || (uri == "/dev/answer" && m == HTTP_POST)) {   // commands and questions over HTTP
      Dev *d = fromRequest();
      if (!d) { srv.send(401, "text/plain", "key not valid: pair again"); return true; }
      if (!(d->perm & PERM_CMD) || !mailOn) { srv.send(403, "text/plain", "this device takes no commands: ask the NAS owner (Commands permission)"); return true; }
      d->seen = millis() | 1;
      if (uri == "/dev/answer") {
        String t = srv.arg("t").substring(0, 160);
        for (auto &c : t) if ((uint8_t)c < 0x20) c = ' ';
        mailAnswer(d->name, srv.arg("id").toInt(), constrain(srv.arg("r").toInt(), 0, 2), t);
        srv.send(200, "text/plain", "ok");
        return true;
      }
      uint32_t more;
      Mail *x = mailNext(d->name, more);
      if (!x) { srv.send(204, "text/plain", ""); return true; }
      srv.send(200, "application/json", "{\"id\":" + String(x->id) + ",\"kind\":\"" + (x->kind == nlp::K_ASK ? "ask" : "cmd") + "\",\"name\":\"" + x->name +
               "\",\"text\":\"" + jsonEsc(x->text) + "\",\"more\":" + String(more) + "}");
      return true;
    }
    if (uri == "/dev/stats" && m == HTTP_POST) {   // Remote Stats: ?t=cpu=12 ram=40 gpu=5 disk.C=61
      Dev *d = fromRequest();
      if (!d) { srv.send(401, "text/plain", "key not valid: pair again"); return true; }
      if (!(d->perm & PERM_SEND)) { srv.send(403, "text/plain", "this device may not send"); return true; }
      if (!setStats(*d, srv.arg("t"))) { srv.send(400, "text/plain", "stats: name=value pairs, e.g. cpu=12 ram=40"); return true; }
      srv.send(200, "text/plain", "ok");
      return true;
    }
    if (uri == "/dev/notify" && m == HTTP_POST) {   // Notifications (notify.h): ?app=..&title=..&text=..
      Dev *d = fromRequest();
      if (!d) { srv.send(401, "text/plain", "key not valid: pair again"); return true; }
      if (!(d->perm & PERM_SEND)) { srv.send(403, "text/plain", "this device may not send"); return true; }
      String b = srv.arg("plain");
      int nl = b.indexOf('\n');
      String ti = srv.hasArg("title") ? srv.arg("title") : nl < 0 ? b : b.substring(0, nl), tx = srv.hasArg("text") ? srv.arg("text") : nl < 0 ? String("") : b.substring(nl + 1);
      srv.send(ntf::push(d->name, srv.arg("app"), ti.substring(0, 300), tx.substring(0, 600)) ? 200 : 409, "text/plain", "ok");
      return true;
    }
    if (uri == "/dev/status" && m == HTTP_POST) {
      Dev *d = fromRequest();
      if (!d) { srv.send(401, "text/plain", "key not valid: pair again"); return true; }
      if (!(d->perm & PERM_SEND)) { srv.send(403, "text/plain", "this device may not send"); return true; }
      if (!setStatus(*d, srv.arg("s"), srv.arg("t"))) { srv.send(400, "text/plain", "state: 1-16 lowercase letters, digits, -"); return true; }
      srv.send(200, "text/plain", "saved");
      return true;
    }
    if ((uri == "/dev/list" || uri == "/dev/get") && m == HTTP_GET) {
      Dev *d = fromRequest();
      if (!d) { srv.send(401, "text/plain", "key not valid: pair again"); return true; }
      bool sh;
      String p = devPath(*d, srv.arg(uri == "/dev/list" ? "d" : "f"), sh);
      fs::FS *f = fsys();
      if (!p.length()) { srv.send(400, "text/plain", "bad path: files/..., logs/... or shared/..."); return true; }
      if (!mayRead(*d, sh)) { srv.send(403, "text/plain", "this device may not read the shared folder: ask the NAS owner for the Read permission"); return true; }
      if (!f) { srv.send(507, "text/plain", "storage missing"); return true; }
      File x = f->open(p, "r");
      if (!x) { srv.send(404, "text/plain", "not found"); return true; }
      if (uri == "/dev/list") {
        if (!x.isDirectory()) { x.close(); srv.send(400, "text/plain", "not a folder"); return true; }
        String j = "{\"d\":\"" + jsonEsc(srv.arg("d")) + "\",\"files\":[";
        int n = 0;
        for (File e = x.openNextFile(); e && n < 256; e = x.openNextFile()) {
          String nm = baseName(e.name());
          if (nm.startsWith(".")) continue;
          j += String(n++ ? "," : "") + "{\"n\":\"" + jsonEsc(nm) + "\",\"s\":" + String((uint32_t)e.size()) + ",\"dir\":" + (e.isDirectory() ? "true" : "false") + "}";
        }
        x.close();
        srv.send(200, "application/json", j + "]}");
        return true;
      }
      if (x.isDirectory()) { x.close(); srv.send(400, "text/plain", "a folder: use /dev/list"); return true; }
      uint32_t size = x.size(), off = min((uint32_t)srv.arg("off").toInt(), size);
      uint32_t len = srv.hasArg("len") ? min((uint32_t)srv.arg("len").toInt(), size - off) : size - off;
      x.seek(off);
      d->seen = millis() | 1;
      srv.sendHeader("X-File-Size", String(size));
      srv.setContentLength(len);
      srv.send(200, "application/octet-stream", "");
      uint8_t buf[1024];
      while (len) {
        int k = x.read(buf, min((uint32_t)sizeof buf, len));
        if (k <= 0 || srv.client().write(buf, k) != (size_t)k) break;
        len -= k;
      }
      x.close();
      return true;
    }
    if (uri == "/dev/pair" && m == HTTP_POST) {
      String n = srv.arg("name"), p = srv.arg("pin");
      if (!pin.length()) { srv.send(403, "text/plain", "pairing is closed: press Pair a device on the NAS"); return true; }
      if (p != pin) {
        delay(400);   // slows down guessing; 5 wrong tries close the pairing
        if (++pinFails >= 5) closePin();
        srv.send(403, "text/plain", "wrong PIN");
        return true;
      }
      if (!validName(n)) { srv.send(400, "text/plain", "device name: letters, digits, . _ - (max 24)"); return true; }
      Dev *d = byName(n);
      if (!d) {
        if (list.size() >= MAX_DEVICES) { srv.send(507, "text/plain", "too many devices"); return true; }
        list.push_back(Dev());
        d = &list.back();
        d->name = n;
      }
      String key = randHex(16);
      d->hash = sha256Hex(key);   // pairing again with the same name gives a new key
      d->en = false;
      d->live = false;
      d->ip = srv.client().remoteIP().toString();
      afterPair(*d);              // the logs are private by default: people not logged in don't see /devices
      closePin();
      srv.send(200, "text/plain", key);
      return true;
    }
    srv.send(404, "text/plain", "Not found");
    return true;
  }
};

// Boards of the ESP Server heard in the last 2 minutes (the screen's "N DEVICES"):
// ESP-NOW ones, and HTTP ones that come through the home network; an HTTP board
// on the hotspot is already one of its stations, so it isn't counted again.
static int onlineCount() {
  if (!on) return 0;
  IPAddress ap = WiFi.softAPIP(), ip;
  bool apOn = WiFi.getMode() & WIFI_AP;
  int n = 0;
  for (auto &d : list) {
    if (!d.seen || millis() - d.seen >= 120000) continue;
    if (apOn && !d.en && ip.fromString(d.ip) && ip[0] == ap[0] && ip[1] == ap[1] && ip[2] == ap[2]) continue;
    n++;
  }
  return n;
}

}  // namespace devs

#include "nas_espnow.h"   // the same devices over ESP-NOW (DogC)

static void startServices(uint16_t n);   // os.h: mounts the storage

namespace devs {

// ---------- always on: the boards' API ----------
// Called by QuasiOS for every process (os.h, osServices), not only the NAS: the paired
// boards keep sending their logs and files while an app runs (a few KB of RAM).
// Loaded once: the ESP-NOW sessions survive an app switch.
static void serviceRoutes() {
  static bool loaded = false;
  if (!loaded) { load(); loaded = true; }
  if (on && list.size()) startServices(SVC_SD);   // their folders (an app opened at power-on may not mount it)
  if (on) nlink::begin();   // ESP-NOW is the main link: it listens whenever the ESP Server is on
  server.addHandler(new Handler());
}

// ---------- the master's API (the NAS page) ----------
static void routes() {
  server.on("/api/devices", HTTP_GET, [] {
    if (!need(P_ADMIN)) return;
    tick();
    String j = "{\"on\":" + String(on ? "true" : "false") + ",\"pin\":\"" + pin + "\",\"left\":" + String(pin.length() ? (pinUntil - millis()) / 1000 : 0) +
               ",\"s\":" + String(storeIdx()) + ",\"root\":\"" + ROOT + "\",\"ch\":" + String(nlink::channel()) + ",\"pp\":" + String(pinPerm) + ",\"devices\":[";
    for (size_t i = 0; i < list.size(); i++) {
      Dev &d = list[i];
      if (i) j += ',';
      j += "{\"n\":\"" + jsonEsc(d.name) + "\",\"ago\":" + String(d.seen ? (int32_t)((millis() - d.seen) / 1000) : -1) +
           ",\"ip\":\"" + d.ip + "\",\"bytes\":" + String(d.bytes) + ",\"en\":" + (d.en ? "true" : "false") + ",\"p\":" + String(d.perm) + "}";
    }
    server.send(200, "application/json", j + "]}");
  });
  server.on("/api/devices", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    String op = server.arg("op");
    if (op == "on") {
      on = server.arg("v") == "1";
      prefs.begin("devs", false);
      prefs.putBool("on", on);
      prefs.end();
      if (on) { if (fsys()) mkdirs(*fsys(), SHARED); nlink::begin(); }
      else { closePin(); nlink::end(); }
      server.send(200, "text/plain", on ? "ESP Server on" : "ESP Server off");
    } else if (op == "pin" && !on) {
      server.send(409, "text/plain", "Turn the ESP Server on first");
    } else if (op == "perm") {
      Dev *d = byName(server.arg("n"));
      if (!d) { server.send(404, "text/plain", "No such device"); return; }
      d->perm = server.arg("p").toInt() & 7;
      save();
      String w;
      if (d->perm & PERM_SEND) w = "send";
      if (d->perm & PERM_READ) w += String(w.length() ? ", " : "") + "read";
      if (d->perm & PERM_CMD) w += String(w.length() ? ", " : "") + "take commands";
      server.send(200, "text/plain", d->name + ": " + (w.length() ? w : String("nothing (paired, but blocked)")));
    } else if (op == "pin") {
      pinPerm = server.hasArg("p") ? (server.arg("p").toInt() & 3) : PERM_SEND;
      if (fsys()) mkdirs(*fsys(), SHARED);
      char b[8];
      snprintf(b, sizeof b, "%06lu", (unsigned long)(esp_random() % 1000000));
      pin = b;
      pinUntil = millis() + 10 * 60 * 1000;
      pinFails = 0;
      nlink::begin();   // ESP-NOW boards (DogC) pair with the same PIN
      showPinOnLcd();
      server.send(200, "text/plain", "PIN " + pin);
    } else if (op == "close") {
      closePin();
      server.send(200, "text/plain", "Pairing closed");
    } else if (op == "del") {
      for (size_t i = 0; i < list.size(); i++)
        if (list[i].name == server.arg("n")) { list.erase(list.begin() + i); save(); break; }
      server.send(200, "text/plain", "Device removed (its files stay in " + String(ROOT) + ")");
    } else {
      server.send(400, "text/plain", "Invalid request");
    }
  });
}

}  // namespace devs
