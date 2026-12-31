// QuasiOS Companion, the QuasiOS side: a classic ESP32 with the Companion firmware
// (src/companion/), wired to two pins of this board (COMPANION_TX / COMPANION_RX in
// board.h) and to its I2S pins. It gives this board:
//   - Bluetooth speakers and headphones: an output of Music ("Bluetooth: <name>", audio.h).
//     The sound goes out of the I2S pins as for the speaker on the board; the Companion
//     listens to them and sends it over Bluetooth (A2DP). Set up in Settings > Sound.
//   - two more cores for script apps: companion.run(code, input) runs a piece of Lua
//     there (proc_script.h), and the app goes on meanwhile.
// Nothing happens without a Companion: the board asks for one every few seconds and
// shows nothing until it answers. Protocol: companion_proto.h.
#pragma once
#if defined(COMPANION_TX) && !defined(QUASIOS_BT)
#include <vector>
#include "companion_proto.h"

namespace cmp {

static HardwareSerial &port = Serial1;
static uint8_t rxb[cmpp::MAXPAY];
static cmpp::Reader rd;
static bool up = false;                       // a Companion answers
// Asleep: it said R_SLEEP (or it answered before this boot, info kept): it wakes with a high
// pulse on COMPANION_I2S, and what is asked meanwhile waits in `pending` until its R_HELLO.
static bool asleep = false;
static uint32_t wokeAt = 0, pulseAt = 0;
static std::vector<std::vector<uint8_t>> pending;
static size_t pendingBytes = 0;
static Preferences cprefs;
static uint32_t heardAt = 0, askedAt = 0;
static String info;                           // its R_HELLO: "name=...;ver=...;..."
static uint8_t bt = cmpp::BT_IDLE;            // the Bluetooth speaker's state
static uint8_t btMac[6];
static String btName;
struct Found { uint8_t mac[6]; int8_t rssi; bool audio; String name; };
static std::vector<Found> found;              // the last scan
static bool scanning = false;
static uint32_t scanAt = 0;
struct Job { uint16_t id; bool done, ok; uint32_t ms, at; String out; };
static std::vector<Job> jobs;                 // sent, and the results not taken yet
static uint16_t nextId = 1;

static String field(const String &k) {        // a value of the hello text
  int i = info.indexOf(k + "=");
  if (i < 0) return "";
  int e = info.indexOf(';', i);
  return info.substring(i + k.length() + 1, e < 0 ? info.length() : e);
}
static String mac6(const uint8_t *b) { char t[18]; snprintf(t, sizeof t, "%02x:%02x:%02x:%02x:%02x:%02x", b[0], b[1], b[2], b[3], b[4], b[5]); return t; }

static bool pulsing = false;
static void wake(bool now = false) {           // now: the pulse is over on return (the pin is free)
#ifdef COMPANION_I2S
  if (up || (pulseAt && millis() - pulseAt < 2000)) return;
  pinMode(COMPANION_I2S, OUTPUT);
  digitalWrite(COMPANION_I2S, HIGH);           // low again after 50 ms (here, or in tick())
  pulseAt = wokeAt = millis();
  if (now) { delay(50); digitalWrite(COMPANION_I2S, LOW); } else pulsing = true;
#endif
}
static void rawSend(uint8_t type, uint16_t id, const void *p, size_t n);
static void send(uint8_t type, uint16_t id = 0, const void *p = nullptr, size_t n = 0) {
  if (n > cmpp::MAXPAY) return;
  if (!up && asleep && type != cmpp::HELLO && type != cmpp::PING) {   // asleep: wake it, and this waits
    wake();
    if (pendingBytes + n > 16384) return;
    std::vector<uint8_t> f(7 + n);
    cmpp::frame(f.data(), type, id, (const uint8_t *)p, n);
    pendingBytes += f.size();
    pending.push_back(std::move(f));
    return;
  }
  rawSend(type, id, p, n);
}
static void rawSend(uint8_t type, uint16_t id, const void *p, size_t n) {
  uint8_t h[6] = {cmpp::SOF, type, (uint8_t)(id & 255), (uint8_t)(id >> 8), (uint8_t)(n & 255), (uint8_t)(n >> 8)};
  uint8_t c = 0;
  for (int i = 1; i < 6; i++) c = cmpp::crc8(c, h[i]);
  for (size_t i = 0; i < n; i++) c = cmpp::crc8(c, ((const uint8_t *)p)[i]);
  port.write(h, 6);
  if (n) port.write((const uint8_t *)p, n);
  port.write(c);
}

static void lost() {                          // no answer any more: what was going on is over
  if (up) Serial.println("companion: gone");
  up = false; asleep = false; bt = cmpp::BT_IDLE; scanning = false;
  pending.clear(); pendingBytes = 0;
  for (Job &j : jobs) if (!j.done) { j.done = true; j.ok = false; j.out = "the Companion went away"; j.at = millis(); }
}
static void onFrame(uint8_t type, uint16_t id, const uint8_t *p, uint16_t n) {
  heardAt = millis();
  switch (type) {
    case cmpp::R_HELLO:
      info = String((const char *)p, n);
      if (!up) Serial.printf("companion: %s %s (Bluetooth %s, mac %s)%s\n", field("name").c_str(), field("ver").c_str(), field("bt").c_str(), field("mac").c_str(), asleep ? ", awake" : "");
      up = true; asleep = false; wokeAt = 0;
      cprefs.begin("cmp", false); cprefs.putString("info", info); cprefs.end();
      for (auto &f : pending) port.write(f.data(), f.size());   // what was asked while it slept
      pending.clear(); pendingBytes = 0;
      break;
    case cmpp::R_SLEEP:
      Serial.println("companion: asleep (it wakes when it is needed)");
      up = false; asleep = true; bt = cmpp::BT_IDLE; scanning = false;
      break;
    case cmpp::R_PONG: break;
    case cmpp::R_LOG: Serial.printf("companion%s: %.*s\n", id ? (" job " + String(id)).c_str() : "", (int)n, (const char *)p); break;
    case cmpp::R_FOUND: {
      if (n < 8) break;
      Found f;
      f.rssi = (int8_t)p[0]; f.audio = p[1]; memcpy(f.mac, p + 2, 6); f.name = String((const char *)p + 8, n - 8);
      for (Found &g : found) if (!memcmp(g.mac, f.mac, 6)) { if (f.name.length()) g.name = f.name; g.rssi = f.rssi; return; }
      if (found.size() < 30) found.push_back(f);
      break;
    }
    case cmpp::R_SCANNED: scanning = false; break;
    case cmpp::R_BT:
      if (n < 7) break;
      bt = p[0]; memcpy(btMac, p + 1, 6); btName = String((const char *)p + 7, n - 7);
      cprefs.begin("cmp", false); cprefs.putBytes("mac", btMac, 6); cprefs.putString("name", btName); cprefs.end();
      break;
    case cmpp::R_DONE:
      if (n < 5) break;
      for (Job &j : jobs) if (j.id == id && !j.done) {
        j.done = true; j.ok = p[0]; j.ms = p[1] | p[2] << 8 | p[3] << 16 | (uint32_t)p[4] << 24;
        j.out = String((const char *)p + 5, n - 5); j.at = millis();
      }
      break;
    default: break;
  }
}

static void hello() {
#ifdef COMPANION_I2S
  send(cmpp::HELLO, 0, "QuasiOS;wake=1", 14);  // it may sleep: we can wake it
#else
  send(cmpp::HELLO, 0, "QuasiOS", 7);
#endif
}
static void begin() {
  port.setRxBufferSize(cmpp::MAXPAY + 1024);
  port.begin(cmpp::BAUD, SERIAL_8N1, COMPANION_RX, COMPANION_TX);
  rd.buf = rxb;
#ifdef COMPANION_I2S
  pinMode(COMPANION_I2S, OUTPUT);              // low: a high pulse wakes the Companion
  digitalWrite(COMPANION_I2S, LOW);
  cprefs.begin("cmp", true);                   // it answered before: it may be asleep now
  info = cprefs.getString("info", "");
  if (cprefs.getBytes("mac", btMac, 6) == 6) btName = cprefs.getString("name", "");
  cprefs.end();
  asleep = info.length() > 0;
#endif
  hello();
  askedAt = millis();
}
static void tick() {
  int budget = 4096;
  while (port.available() && budget--) if (rd.put(port.read())) onFrame(rd.type, rd.id, rd.buf, rd.len);
  uint32_t now = millis();
#ifdef COMPANION_I2S
  if (pulsing && now - pulseAt > 50) { pulsing = false; digitalWrite(COMPANION_I2S, LOW); }
  if (wokeAt && !up && now - wokeAt > 15000) { Serial.println("companion: it doesn't wake (power? the wire on GPIO" + String(COMPANION_I2S) + "?)"); lost(); wokeAt = 0; }
#endif
  if (!up && now - askedAt > 3000) { askedAt = now; hello(); }
  else if (up && now - heardAt > 5000 && now - askedAt > 5000) { askedAt = now; send(cmpp::PING); }
  if (up && now - heardAt > 16000) lost();
  if (scanning && now - scanAt > 30000) scanning = false;
  for (size_t i = 0; i < jobs.size(); i++)     // results nobody took: away after 5 minutes
    if (jobs[i].done && now - jobs[i].at > 300000) { jobs.erase(jobs.begin() + i); i--; }
}

// ---------------------------------------------------------------- what the rest of QuasiOS uses
static bool present() { return up || asleep; }
static bool havePeer() { for (int i = 0; i < 6; i++) if (btMac[i]) return true; return false; }
// a speaker to play on: connected, or kept (the Companion connects it when the sound starts)
static bool btReady() { return (up && bt >= cmpp::BT_CONNECTED) || (present() && havePeer()); }
static void audioStart(uint32_t rate) { uint8_t b[4] = {(uint8_t)rate, (uint8_t)(rate >> 8), (uint8_t)(rate >> 16), (uint8_t)(rate >> 24)}; send(cmpp::AU_START, 0, b, 4); }
static void audioStop() { send(cmpp::AU_STOP); }
static void scan() { found.clear(); scanning = true; scanAt = millis(); uint8_t s = 10; send(cmpp::BT_SCAN, 0, &s, 1); }
static void connect(const String &macOrName) { send(cmpp::BT_CONNECT, 0, macOrName.c_str(), macOrName.length()); }
static void disconnect() { send(cmpp::BT_DISCONNECT); }
static void forget() { send(cmpp::BT_FORGET); }

// A job: the Lua code, its input as JSON, the time limit. 0 = can't (err says why).
static uint16_t run(const String &code, const String &input, uint16_t secs, String &err) {
  if (!present()) { err = "no Companion connected"; return 0; }
  size_t n = 6 + code.length() + input.length();
  if (n > cmpp::MAXPAY) { err = "the code and its input are bigger than " + String(cmpp::MAXPAY - 6) + " bytes"; return 0; }
  int waiting = 0;
  for (Job &j : jobs) if (!j.done) waiting++;
  if (waiting >= 16) { err = "16 jobs are running or waiting already"; return 0; }
  uint8_t *b = (uint8_t *)malloc(n);
  if (!b) { err = "not enough memory"; return 0; }
  uint32_t cl = code.length();
  b[0] = secs & 255; b[1] = secs >> 8; b[2] = cl; b[3] = cl >> 8; b[4] = cl >> 16; b[5] = cl >> 24;
  memcpy(b + 6, code.c_str(), cl);
  memcpy(b + 6 + cl, input.c_str(), input.length());
  uint16_t id = nextId++;
  if (!nextId) nextId = 1;
  send(cmpp::JOB_RUN, id, b, n);
  free(b);
  jobs.push_back({id, false, false, 0, millis(), ""});
  return id;
}
// 0 = still running, 1 = done (ok, out), -1 = no such job. A finished job is forgotten once taken.
static int result(uint16_t id, bool &ok, String &out, uint32_t &ms) {
  for (size_t i = 0; i < jobs.size(); i++) {
    if (jobs[i].id != id) continue;
    if (!jobs[i].done) return 0;
    ok = jobs[i].ok; out = jobs[i].out; ms = jobs[i].ms;
    jobs.erase(jobs.begin() + i);
    return 1;
  }
  return -1;
}
static void cancel(uint16_t id) { send(cmpp::JOB_CANCEL, id); }
static void cancelAll() { for (Job &j : jobs) if (!j.done) send(cmpp::JOB_CANCEL, j.id); jobs.clear(); }

static const char *stateName() {
  static const char *N[] = {"not connected", "connecting", "connected", "playing"};
  return bt <= 3 ? N[bt] : "?";
}
static String json() {
  String j = "{\"up\":" + String(up ? "true" : "false") + ",\"asleep\":" + (asleep ? "true" : "false");
  j += ",\"tx\":" + String(COMPANION_TX) + ",\"rx\":" + String(COMPANION_RX);
  if (up || asleep) j += ",\"name\":\"" + jsonEsc(field("name")) + "\",\"ver\":\"" + jsonEsc(field("ver")) + "\",\"mac\":\"" + field("mac") + "\",\"heap\":" + String(field("heap").toInt());
  j += ",\"bt\":{\"state\":" + String(bt) + ",\"name\":\"" + jsonEsc(btName) + "\",\"mac\":\"" + mac6(btMac) + "\"},\"scanning\":" + (scanning ? "true" : "false") + ",\"found\":[";
  bool first = true;
  for (Found &f : found) {
    j += String(first ? "" : ",") + "{\"mac\":\"" + mac6(f.mac) + "\",\"name\":\"" + jsonEsc(f.name) + "\",\"rssi\":" + f.rssi + ",\"audio\":" + (f.audio ? "true" : "false") + "}";
    first = false;
  }
  return j + "]}";
}
// Settings > Sound: the Bluetooth speaker; Advanced settings: the Companion (master)
static void routes() {
  server.on("/os/companion", HTTP_GET, [] { if (!need(P_ADMIN)) return; server.send(200, "application/json", json()); });
  server.on("/os/companion", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    if (!present()) { server.send(409, "text/plain", "No QuasiOS Companion connected"); return; }
    String a = server.arg("a"), d = server.arg("d");
    if (a == "scan") { scan(); server.send(200, "text/plain", "Looking for Bluetooth devices: about 10 seconds"); }
    else if (a == "connect" && d.length()) { connect(d); server.send(200, "text/plain", "Connecting: if it asks, accept on the speaker"); }
    else if (a == "disconnect") { disconnect(); server.send(200, "text/plain", "Disconnected"); }
    else if (a == "forget") { forget(); server.send(200, "text/plain", "Forgotten"); }
    else server.send(400, "text/plain", "What?");
  });
}
// The console's "companion"
static void console(Print &out, const std::vector<String> &a) {
  String c = a.size() > 1 ? a[1] : "";
  String rest;
  for (size_t i = 2; i < a.size(); i++) rest += (i > 2 ? " " : "") + a[i];
  if (c == "scan") { scan(); out.println("companion: looking for Bluetooth devices (10 s), then: companion found"); return; }
  if (c == "found") {
    for (Found &f : found) out.printf("  %s  %4d dBm %s %s\n", mac6(f.mac).c_str(), f.rssi, f.audio ? "audio" : "     ", f.name.c_str());
    out.printf("%d device(s)%s\n", (int)found.size(), scanning ? ", still looking" : "");
    return;
  }
  if (c == "connect" && rest.length()) { connect(rest); out.println("companion: connecting to " + rest); return; }
  if (c == "disconnect") { disconnect(); out.println("companion: disconnecting"); return; }
  if (c == "forget") { forget(); out.println("companion: forgetting the speaker"); return; }
  if (c == "run" && rest.length()) {
    String e;
    uint16_t id = run(rest, "", 10, e);
    if (!id) { out.println("companion: " + e); return; }
    uint32_t t = millis();
    bool ok; String o; uint32_t ms;
    int r = 0;
    while (millis() - t < 12000 && (r = result(id, ok, o, ms)) == 0) { tick(); delay(2); }
    if (r == 1) out.printf("companion: %s in %lu ms: %s\n", ok ? "done" : "failed", (unsigned long)ms, o.c_str());
    else { cancel(id); out.println("companion: no answer"); }
    return;
  }
  if (c.length() && c != "status") { out.println("companion [status | wake | scan | found | connect <name or mac> | disconnect | forget | run <lua>]"); return; }
  if (c == "wake") { if (!present()) asleep = true; wake(); out.println("companion: waking it"); return; }
  if (asleep) { out.printf("companion: asleep (%s %s): it wakes when it is needed\n", field("name").c_str(), field("ver").c_str()); return; }
  if (!up) { out.println("companion: none connected (it is asked every 3 s)"); return; }
  out.printf("companion: %s %s, mac %s, free RAM %s B\n", field("name").c_str(), field("ver").c_str(), field("mac").c_str(), field("heap").c_str());
  out.printf("bluetooth: %s%s\n", stateName(), btName.length() || bt ? (" (" + btName + " " + mac6(btMac) + ")").c_str() : "");
}

}  // namespace cmp
#endif
