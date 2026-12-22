// Q Automate, the connection "Home": lights and sockets of the home network, the ones that take
// orders on the local Wi-Fi with no cloud and no account: Shelly (Gen1 and Gen2+), Tasmota, WLED.
// OFF until the master turns it on (Q Automate > Connections); while it is off nothing of it is
// in memory and nothing is sent.
//
// Only addresses of the home network (10.x, 172.16-31.x, 192.168.x), only plain http (port 80, or ip:port):
// never Internet, no certificates, little memory.
//
// The devices: /.sys/auto/home.txt (the internal memory without a card), one per line:
//   H \t name \t type (shelly1 | shelly | tasmota | wled) \t ip[:port] \t channel (0..7) \t light (0|1)
// "light": a Shelly that is a dimmer or a bulb (its API says light, not relay / switch): found
// by itself the first time it answers.
//
// The calls happen in a task of its own, one after another (a device that doesn't answer takes
// ~2 s and must not stop the board): jobs and answers go through two FreeRTOS queues of plain
// structs. The task ends 15 s after the last job.
// The state of each device is asked only when it is needed: every 2 s for the device on the
// page /auto while somebody looks at it, or (one device every 4 s) when a rule "A home device
// is on / off" exists. A change of state is news for those rules (autom::event).
//
// What each kind is asked (their documented local HTTP APIs):
//   shelly1  GET /relay/<ch>[?turn=on|off|toggle]            -> {"ison":true}   (/light/<ch>, brightness)
//   shelly   GET /rpc/Switch.GetStatus?id=<ch>, Switch.Set?id=&on=true|false, Switch.Toggle
//                                                            -> {"output":true} (Light.*, brightness)
//   tasmota  GET /cm?cmnd=Power<ch+1>[%20On|Off|Toggle], Dimmer%20<n>  -> {"POWER":"ON"}
//   wled     GET /json/state; POST /json/state {"on":true,"v":true}    -> {"on":true,"bri":128}
// Included by autom.h (inside namespace autom).
#pragma once

static void event(uint8_t kind, const String &src, const String &text);
static void history(const String &rule, const String &res);

namespace home {

enum Type : uint8_t { T_SHELLY1, T_SHELLY, T_TASMOTA, T_WLED, T_N };
static const char *const TYPE[T_N] = {"shelly1", "shelly", "tasmota", "wled"};
static int typeOf(const String &s) { for (int i = 0; i < T_N; i++) if (s == TYPE[i]) return i; return -1; }
enum Op : uint8_t { OP_GET, OP_ON, OP_OFF, OP_TOGGLE, OP_BRI, OP_PRESET, OP_IDENT, OP_FIND };
static const int MAXDEV = 16;

struct Dev {
  String name;
  uint8_t type = T_SHELLY, ch = 0;
  uint32_t ip = 0;
  uint16_t port = 80;
  bool light = false;
  int8_t on = -1;            // -1: not known yet
  int16_t bri = -1;          // 0-100, -1: none
  uint8_t err = 0, fails = 0;
  uint32_t since = 0;        // millis() when it took this state
  uint32_t seenAt = 0;       // millis() of its last answer
};
static std::vector<Dev> list;
static bool loaded = false;
static uint32_t gen = 1;     // changes when the list changes: answers for an old list are dropped

struct Job { uint8_t op, type, ch, dev; bool light; uint32_t ip, gen; uint16_t port; int16_t val; char rule[41]; };
struct Res { uint8_t op, type, dev, err; bool light; int8_t on; int16_t bri; uint32_t ip, gen; uint16_t port; char name[33]; char rule[41]; };
enum : uint8_t { E_OK, E_NOANSWER, E_ODD, E_NOTLAN, E_UNKNOWN };
static const char *const ERR[] = {"", "no answer", "unexpected answer", "not an address of the home network", "not a Shelly, Tasmota or WLED"};
static QueueHandle_t jobQ = nullptr, resQ = nullptr;
static volatile bool workerOn = false;

// found by "Look for devices" or by an address typed in
struct Found { String name; uint8_t type; uint32_t ip; uint16_t port; };
static std::vector<Found> found;
static bool finding = false;
static String identMsg;      // what the last "check this address" said
static uint32_t pageAt = 0;  // millis() when the page last asked (it shows the states)

static bool lanIp(uint32_t ip) {
  IPAddress a(ip);
#ifdef HOME_SELFTEST
  if (a[0] == 127) return true;               // the test build: the board's own pretend devices
#endif
  return a[0] == 10 || (a[0] == 172 && a[1] >= 16 && a[1] <= 31) || (a[0] == 192 && a[1] == 168);
}
static bool parseIp(const String &s, uint32_t &ip, uint16_t &port) {   // "192.168.1.50" or "192.168.1.50:8080"
  IPAddress a;
  int c = s.indexOf(':');
  port = 80;
  if (c >= 0) { long p = s.substring(c + 1).toInt(); if (p < 1 || p > 65535) return false; port = p; }
  if (!a.fromString(c < 0 ? s : s.substring(0, c))) return false;
  ip = (uint32_t)a;
  return lanIp(ip) && a[3] != 0 && a[3] != 255;
}
static String ipStr(uint32_t ip, uint16_t port = 80) { return IPAddress(ip).toString() + (port == 80 ? "" : ":" + String(port)); }
static bool nameOk(const String &n) {
  if (!n.length() || n.length() > 24 || n == "*") return false;
  for (char c : n) if ((uint8_t)c < ' ' || c == '\t' || c == '"' || c == '\\') return false;
  return true;
}
static Dev *byName(const String &n) { for (auto &d : list) if (d.name.equalsIgnoreCase(n)) return &d; return nullptr; }

// ---------------------------------------------------------------- the list on the card
static void load() {
  loaded = true;
  list.clear();
  fs::FS *f = afs();
  if (!f) return;
  File in = f->open(String(DIR_) + "/home.txt", "r");
  while (in && in.available() && (int)list.size() < MAXDEV) {
    String l = in.readStringUntil('\n');
    l.replace("\r", "");
    if (!l.startsWith("H\t")) continue;
    Dev d;
    int t = typeOf(fld(l, 2));
    if (t < 0 || !parseIp(fld(l, 3), d.ip, d.port)) continue;
    d.name = fld(l, 1); d.type = t; d.ch = constrain(fld(l, 4).toInt(), 0L, 7L); d.light = fld(l, 5) == "1";
    if (nameOk(d.name) && !byName(d.name)) list.push_back(d);
  }
  if (in) in.close();
  gen++;
}
static bool save() {
  fs::FS *f = afs();
  if (!f) return false;
  mkdirs(*f, DIR_);
  String p = String(DIR_) + "/home.txt", tmp = p + ".new";
  File o = f->open(tmp, "w");
  if (!o) return false;
  for (auto &d : list) o.print("H\t" + d.name + "\t" + TYPE[d.type] + "\t" + ipStr(d.ip, d.port) + "\t" + String(d.ch) + "\t" + (d.light ? "1" : "0") + "\n");
  o.close();
  f->remove(p);
  bool ok = f->rename(tmp, p);
  storeChanged();
  return ok;
}
static void clear() {
  list.clear(); list.shrink_to_fit(); found.clear(); found.shrink_to_fit();
  identMsg = ""; finding = false; loaded = false;
  if (jobQ) xQueueReset(jobQ);
  gen++;
}

// ---------------------------------------------------------------- in the task: the calls
static uint16_t callPort = 80;               // the port of the device being called (only the task calls)
static int call(uint32_t ip, const String &path, String &body, const char *post = nullptr) {
  body = "";
  WiFiClient c;
  HTTPClient h;
  h.setConnectTimeout(1500);
  h.setTimeout(2500);
  h.setReuse(false);
  if (!h.begin(c, IPAddress(ip).toString(), callPort, path)) return -1;
  int code;
  if (post) { h.addHeader("Content-Type", "application/json"); code = h.POST(String(post)); }
  else code = h.GET();
  if (code > 0) {
    int sz = h.getSize();
    if (sz <= 6144) body = h.getString();        // -1 (chunked) too: these devices answer a few hundred bytes
    if (body.length() > 6144) body = body.substring(0, 6144);
  }
  h.end();
  return code;
}
static int8_t boolAfter(const String &b, const char *key) {        // "key":true / false -> 1 / 0, else -1
  int i = b.indexOf(key);
  if (i < 0) return -1;
  i += strlen(key);
  while (i < (int)b.length() && (b[i] == ' ' || b[i] == ':')) i++;
  return b.startsWith("true", i) ? 1 : b.startsWith("false", i) ? 0 : -1;
}
static long numAfter(const String &b, const char *key) {
  int i = b.indexOf(key);
  if (i < 0) return -1;
  i += strlen(key);
  while (i < (int)b.length() && (b[i] == ' ' || b[i] == ':')) i++;
  if (i >= (int)b.length() || !isdigit((unsigned char)b[i])) return -1;
  return b.substring(i).toInt();
}
static String strAfter(const String &b, const char *key) {         // "key":"value"
  int i = b.indexOf(key);
  if (i < 0) return "";
  i += strlen(key);
  while (i < (int)b.length() && (b[i] == ' ' || b[i] == ':' || b[i] == '[')) i++;
  if (i >= (int)b.length() || b[i] != '"') return "";
  int e = b.indexOf('"', i + 1);
  return e < 0 ? "" : b.substring(i + 1, min(e, i + 33));
}
static void state(const Job &j, Res &r) {
  String b, p;
  int code = -1;
  int v = constrain((int)j.val, 0, 255);
  switch (j.type) {
    case T_SHELLY1: {
      bool light = j.light;
      for (int k = 0; k < 2; k++) {
        p = String(light ? "/light/" : "/relay/") + j.ch;
        if (j.op == OP_ON || (j.op == OP_BRI && light)) p += "?turn=on";
        else if (j.op == OP_OFF) p += "?turn=off";
        else if (j.op == OP_TOGGLE) p += "?turn=toggle";
        if (j.op == OP_BRI && light) p += "&brightness=" + String(constrain(v, 1, 100));
        code = call(j.ip, p, b);
        if (code != 404 || k) break;
        light = !light;                       // a dimmer or a bulb: /light, not /relay (or the other way)
      }
      r.light = light;
      if (code != 200) break;
      r.on = boolAfter(b, "\"ison\"");
      r.bri = numAfter(b, "\"brightness\"");
      break;
    }
    case T_SHELLY: {
      bool light = j.light;
      for (int k = 0; k < 2; k++) {
        String comp = light ? "/rpc/Light." : "/rpc/Switch.", id = "?id=" + String(j.ch);
        if (j.op == OP_ON || j.op == OP_OFF) code = call(j.ip, comp + "Set" + id + "&on=" + (j.op == OP_ON ? "true" : "false"), b);
        else if (j.op == OP_TOGGLE) code = call(j.ip, comp + "Toggle" + id, b);
        else if (j.op == OP_BRI && light) code = call(j.ip, comp + "Set" + id + "&on=true&brightness=" + String(constrain(v, 1, 100)), b);
        else code = 200;
        if (code == 200) code = call(j.ip, comp + "GetStatus" + id, b);
        if (code == 200 || code < 0 || k) break;
        light = !light;                       // no such switch: perhaps a light (or the other way)
      }
      r.light = light;
      if (code != 200) break;
      r.on = boolAfter(b, "\"output\"");
      r.bri = numAfter(b, "\"brightness\"");
      break;
    }
    case T_TASMOTA: {
      String n = String(j.ch + 1);
      p = "/cm?cmnd=Power" + n;
      if (j.op == OP_ON) p += "%20On"; else if (j.op == OP_OFF) p += "%20Off"; else if (j.op == OP_TOGGLE) p += "%20Toggle";
      else if (j.op == OP_BRI) p = "/cm?cmnd=Dimmer%20" + String(constrain(v, 0, 100));
      code = call(j.ip, p, b);
      if (code == 200 && j.op == OP_BRI) code = call(j.ip, "/cm?cmnd=Power" + n, b);
      if (code != 200) break;
      int i = b.indexOf("\"POWER" + n + "\"");
      if (i < 0 && j.ch == 0) i = b.indexOf("\"POWER\"");
      if (i >= 0) { int q = b.indexOf('"', b.indexOf(':', i) + 1); r.on = b.startsWith("\"ON\"", q) ? 1 : b.startsWith("\"OFF\"", q) ? 0 : -1; }
      if (b.indexOf("WWW-Authenticate") >= 0 || b.indexOf("\"WARNING\"") >= 0) r.on = -1;   // a password on the web
      r.bri = numAfter(b, "\"Dimmer\"");
      break;
    }
    case T_WLED: {
      char body[64];
      const char *post = nullptr;
      if (j.op == OP_ON) post = "{\"on\":true,\"v\":true}";
      else if (j.op == OP_OFF) post = "{\"on\":false,\"v\":true}";
      else if (j.op == OP_TOGGLE) post = "{\"on\":\"t\",\"v\":true}";
      else if (j.op == OP_BRI) { snprintf(body, sizeof body, "{\"on\":true,\"bri\":%d,\"v\":true}", max(1, v * 255 / 100)); post = body; }
      else if (j.op == OP_PRESET) { snprintf(body, sizeof body, "{\"ps\":%d,\"v\":true}", constrain(v, 1, 250)); post = body; }
      code = call(j.ip, "/json/state", b, post);
      if (code != 200) break;
      r.on = boolAfter(b, "\"on\"");
      long br = numAfter(b, "\"bri\"");
      r.bri = br < 0 ? -1 : (br * 100 + 127) / 255;
      break;
    }
  }
  r.err = code < 0 ? E_NOANSWER : r.on < 0 ? E_ODD : E_OK;
}
// which kind of device answers at this address, and its name
static uint8_t ident(uint32_t ip, String &name, bool &light) {
  String b;
  light = false;
  int code = call(ip, "/shelly", b);
  if (code < 0) return 255;
  if (code == 200 && (b.indexOf("\"gen\"") >= 0 || b.indexOf("\"type\":\"SH") >= 0)) {
    if (b.indexOf("\"gen\"") >= 0) {
      name = strAfter(b, "\"name\"");
      if (!name.length()) name = strAfter(b, "\"app\"");
      String s;
      if (call(ip, "/rpc/Shelly.GetStatus", s) == 200) light = s.indexOf("\"switch:0\"") < 0 && s.indexOf("\"light:0\"") >= 0;
      return T_SHELLY;
    }
    name = strAfter(b, "\"type\"");
    String s;
    if (call(ip, "/relay/0", s) == 404) light = true;
    return T_SHELLY1;
  }
  if (call(ip, "/json/info", b) == 200 && b.indexOf("\"WLED\"") >= 0) { name = strAfter(b, "\"name\""); return T_WLED; }
  if (call(ip, "/cm?cmnd=Status", b) == 200 && b.indexOf("\"Status\"") >= 0) {
    name = strAfter(b, "\"DeviceName\"");
    if (!name.length()) name = strAfter(b, "\"FriendlyName\"");
    return T_TASMOTA;
  }
  return 254;
}
static void reply(Res &r) { xQueueSend(resQ, &r, pdMS_TO_TICKS(2000)); }
static void doJob(const Job &j) {
  Res r;
  memset(&r, 0, sizeof r);
  r.op = j.op; r.type = j.type; r.dev = j.dev; r.gen = j.gen; r.ip = j.ip; r.port = j.port; r.light = j.light; r.on = -1; r.bri = -1;
  callPort = j.port ? j.port : 80;
  memcpy(r.rule, j.rule, sizeof r.rule);
  if (j.op == OP_FIND) {                      // the devices that announce themselves (mDNS): most Shelly and WLED
    int n = MDNS.queryService("http", "tcp");
    for (int i = 0; i < n && i < 24; i++) {
      IPAddress a = MDNS.address(i);
      uint32_t ip = (uint32_t)a;
      if (!lanIp(ip) || a == WiFi.localIP()) continue;
      callPort = MDNS.port(i) ? MDNS.port(i) : 80;
      String nm; bool light;
      uint8_t t = ident(ip, nm, light);
      if (t >= T_N) continue;
      if (!nm.length()) nm = MDNS.hostname(i);
      Res f = r;
      f.type = t; f.ip = ip; f.port = callPort; f.light = light; f.dev = 0;
      strncpy(f.name, nm.c_str(), sizeof f.name - 1);
      reply(f);
    }
    r.dev = 255;                              // the end
    reply(r);
    return;
  }
  if (!lanIp(j.ip)) { r.err = E_NOTLAN; reply(r); return; }
  if (j.op == OP_IDENT) {
    String nm; bool light;
    uint8_t t = ident(j.ip, nm, light);
    r.err = t == 255 ? E_NOANSWER : t == 254 ? E_UNKNOWN : E_OK;
    r.type = t < T_N ? t : 0; r.light = light;
    strncpy(r.name, nm.c_str(), sizeof r.name - 1);
    reply(r);
    return;
  }
  state(j, r);
  reply(r);
}
static void work(void *) {
  Job j;
  while (xQueueReceive(jobQ, &j, pdMS_TO_TICKS(15000)) == pdTRUE) doJob(j);
  workerOn = false;
  vTaskDelete(nullptr);
}

// ---------------------------------------------------------------- here: jobs and answers
static bool push(uint8_t op, int dev, int16_t val = 0, const String &rule = "", uint32_t ip = 0, uint16_t port = 80) {
  if (!jobQ) { jobQ = xQueueCreate(20, sizeof(Job)); resQ = xQueueCreate(20, sizeof(Res)); }
  if (!jobQ || !resQ) return false;
  Job j;
  memset(&j, 0, sizeof j);
  j.op = op; j.val = val; j.gen = gen; j.dev = dev < 0 ? 0 : dev; j.ip = ip; j.port = port;
  if (dev >= 0 && dev < (int)list.size()) { const Dev &d = list[dev]; j.type = d.type; j.ch = d.ch; j.light = d.light; j.ip = d.ip; j.port = d.port; }
  strncpy(j.rule, rule.c_str(), sizeof j.rule - 1);
  if (xQueueSend(jobQ, &j, 0) != pdTRUE) return false;
  if (!workerOn) {
    workerOn = true;
    if (xTaskCreate(work, "home", 7168, nullptr, 1, nullptr) != pdPASS) { workerOn = false; return false; }
  }
  return true;
}
static int indexOf(const String &n) { for (size_t i = 0; i < list.size(); i++) if (list[i].name.equalsIgnoreCase(n)) return i; return -1; }
static uint8_t opOf(const String &s) {
  return s == "on" ? OP_ON : s == "off" ? OP_OFF : s == "toggle" ? OP_TOGGLE : s == "bri" ? OP_BRI : s == "preset" ? OP_PRESET : 255;
}
// what a rule (or the page) asks: one device, or "*" all of them. "" or what's wrong
static String act(const String &who, const String &what, const String &val, const String &rule) {
  if (!loaded) load();
  uint8_t op = opOf(what);
  if (op == 255) return "on, off, toggle, bri or preset";
  int n = 0, v = val.toInt();
  for (size_t i = 0; i < list.size(); i++) {
    if (who != "*" && !list[i].name.equalsIgnoreCase(who)) continue;
    if (op == OP_PRESET && list[i].type != T_WLED) continue;      // presets: WLED only; brightness: the dimmers
    if (!push(op, i, v, rule)) return "too many orders waiting";
    n++;
  }
  if (!n) return who == "*" ? "no home devices" : "no home device \"" + who + "\"";
  return "";
}
static uint32_t pollAt = 0;
static size_t pollNext = 0;
static bool watched() { for (auto &r : rules) if (r.on && r.w == W_HOME) return true; return false; }
static void tick() {
  if (!loaded) load();
  Res r;
  while (resQ && xQueueReceive(resQ, &r, 0) == pdTRUE) {
    if (r.op == OP_FIND) {
      if (r.dev == 255) { finding = false; continue; }
      bool had = false;
      for (auto &d : list) if (d.ip == r.ip && d.port == r.port) had = true;
      for (auto &f : found) if (f.ip == r.ip && f.port == r.port) had = true;
      if (!had && found.size() < 16) found.push_back({String(r.name), r.type, r.ip, r.port});
      continue;
    }
    if (r.op == OP_IDENT) {
      if (r.err) { identMsg = ipStr(r.ip, r.port) + ": " + ERR[r.err]; continue; }
      identMsg = ipStr(r.ip, r.port) + ": " + TYPE[r.type];
      for (size_t i = 0; i < found.size(); i++) if (found[i].ip == r.ip && found[i].port == r.port) { found.erase(found.begin() + i); break; }
      found.insert(found.begin(), {String(r.name), r.type, r.ip, r.port});   // first in the list: the page offers to add it
      if (found.size() > 16) found.pop_back();
      continue;
    }
    if (r.gen != gen || r.dev >= list.size()) continue;
    Dev &d = list[r.dev];
    if (r.err) {
      d.err = r.err;
      if (d.fails < 250) d.fails++;
      if (d.fails >= 3 && d.on >= 0) d.on = -1;          // gone (switched off at the wall, another address...)
      if (r.rule[0] && r.op != OP_GET) history(String(r.rule), d.name + ": " + ERR[r.err]);
      continue;
    }
    d.err = 0; d.fails = 0; d.seenAt = millis() | 1;
    if (r.light != d.light) { d.light = r.light; save(); }
    if (r.on != d.on) {
      int8_t was = d.on;
      d.on = r.on;
      d.since = millis() | 1;
      if (was >= 0) event(W_HOME, d.name, d.on ? "on" : "off");   // a change, not the first look
    }
    d.bri = r.bri;
  }
  // the states: only when someone looks at them, or a rule waits for them
  if (list.empty() || (jobQ && uxQueueMessagesWaiting(jobQ))) return;
  bool page = pageAt && millis() - pageAt < 60000;
  if (!page && !watched()) return;
  if (millis() - pollAt < (page ? 1500UL : 4000UL)) return;
  pollAt = millis();
  pollNext %= list.size();
  push(OP_GET, pollNext++);
}

}  // namespace home
