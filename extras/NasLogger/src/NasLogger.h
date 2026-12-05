// NasLogger - send logs and files from an ESP32 to QuasiPC (QuasiOS's ESP Server).
//
//   #include <NasLogger.h>
//   NasLogger nas;
//   setup():  WiFi.begin(...);            // QuasiPC's hotspot or the same home network
//             nas.begin();                // "quasipc.local" by default
//             if (!nas.paired()) nas.pair("garden-sensor", "123456");   // PIN from QuasiPC's page, once
//   loop():   nas.log("temp=21.5");      // buffered in RAM
//             nas.loop();                // sends the buffer every 30 s (and retries)
//             nas.put("today.csv", csvText);   // a whole file, replaced on QuasiPC
//             nas.status("guarding", "all quiet");   // the board's state (shown by QuasiPets)
//             nas.putShared("weather.json", json);   // published for the other boards
//             String cfg; nas.get("files/config.json", cfg);       // read back its own file
//             String w;   nas.get("shared/garden/weather.json", w); // read a shared file
//             String ls;  nas.list("shared");                       // a folder, as JSON
//
// On QuasiPC: /.sys/devices/<name>/logs/log-YYYY-MM-DD.log and /.sys/devices/<name>/files/,
// /Shared/<name>/ for what it publishes. QuasiPC's master decides what each board may
// do: Send (log, put, status, putShared) and/or Read (the Shared folder).
// A board can always read its own folder.
// The key received when pairing is kept in this board's NVS (namespace "naslog"),
// so pairing is needed only once. If QuasiPC is busy (the Wi-Fi Extender app is
// running, or it is unreachable) the lines stay in the buffer and go out later; when the buffer
// is full the oldest lines are dropped first.
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <sys/time.h>
#include <functional>
#include <vector>

class NasLogger {
 public:
  // host: name or IP of QuasiPC. If it can't be reached and this board is on
  // QuasiPC's hotspot, the gateway address (QuasiPC itself) is tried too.
  void begin(const char *host = "quasipc.local", size_t bufferBytes = 4096, uint32_t sendEveryMs = 30000) {
    _host = host;
    _max = bufferBytes;
    _every = sendEveryMs;
    Preferences p;
    p.begin("naslog", true);
    _key = p.isKey("key") ? p.getString("key", "") : String("");
    _name = p.isKey("name") ? p.getString("name", "") : String("");
    p.end();
  }

  bool paired() const { return _key.length() == 32; }
  const String &name() const { return _name; }
  const String &lastError() const { return _err; }

  // Pairs with QuasiPC using the PIN shown on its page (valid 10 minutes).
  bool pair(const char *deviceName, const char *pin) {
    HTTPClient h;
    if (!open(h, String("/dev/pair?name=") + deviceName + "&pin=" + pin)) return false;
    int code = h.POST("");
    String body = h.getString();
    h.end();
    if (code != 200 || body.length() != 32) { _err = body.length() ? body : String("HTTP ") + code; return false; }
    _key = body;
    _name = deviceName;
    Preferences p;
    p.begin("naslog", false);
    p.putString("key", _key);
    p.putString("name", _name);
    p.end();
    return true;
  }
  void unpair() {
    _key = "";
    Preferences p;
    p.begin("naslog", false);
    p.clear();
    p.end();
  }

  // Adds one line to the buffer (a time stamp is added by QuasiPC).
  void log(const String &line) {
    _buf += line;
    if (!line.endsWith("\n")) _buf += '\n';
    while (_buf.length() > _max) {          // full: drop the oldest lines
      int nl = _buf.indexOf('\n');
      _buf.remove(0, nl < 0 ? _buf.length() : nl + 1);
    }
  }
  void printf(const char *fmt, ...) {
    char b[160];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    log(b);
  }

  // Call often: sends the buffer when it's time.
  void loop() {
    if (_buf.length() && millis() - _lastTry >= _every) flush();
    if ((_cmds.size() || _asks.size()) && millis() - _mailAt >= _mailEvery) { _mailAt = millis(); checkMail(); }
  }

  // Commands and questions from QuasiPC (Q Automate), if its owner allows it (the
  // Commands permission, and Q Automate > Connections). Over HTTP QuasiPC can't call
  // this board: loop() asks every `everyMs` (30 s), or call checkMail() yourself.
  //   nas.onCommand("light-on", [](const String &text, String &reply) { ...; return true; });
  //   nas.onQuestion("temp", [](String &answer) { answer = "21.5"; return true; });
  void onCommand(const char *name, std::function<bool(const String &text, String &reply)> fn) { _cmds.push_back({name, fn}); }
  void onQuestion(const char *name, std::function<bool(String &answer)> fn) { _asks.push_back({name, fn}); }
  void mailEvery(uint32_t everyMs) { _mailEvery = everyMs; }
  // Takes and answers what waits on QuasiPC. Returns how many, -1 on error (lastError()).
  int checkMail() {
    if (!paired() || WiFi.status() != WL_CONNECTED) { _err = "not paired / no Wi-Fi"; return -1; }
    int done = 0;
    for (int i = 0; i < 8; i++) {
      HTTPClient h;
      if (!open(h, "/dev/poll")) return -1;
      h.addHeader("Authorization", "Bearer " + _key);
      int code = h.GET();
      String b = h.getString();
      h.end();
      if (code == 204) break;
      if (code != 200) { _err = b; return -1; }
      String kind = field(b, "kind"), name = field(b, "name"), text = field(b, "text"), out;
      int id = field(b, "id").toInt(), res = 2;                     // 2: unknown
      if (kind == "cmd") { for (auto &c : _cmds) if (name == c.name) { res = c.cmd(text, out) ? 0 : 1; break; } }
      else for (auto &a : _asks) if (name == a.name) { res = a.ask(out) ? 0 : 1; break; }
      HTTPClient r;
      if (!open(r, String("/dev/answer?id=") + id + "&r=" + res + "&t=" + urlEnc(out.c_str()))) return -1;
      r.addHeader("Authorization", "Bearer " + _key);
      r.POST("");
      r.end();
      done++;
      if (field(b, "more").toInt() == 0) break;
    }
    return done;
  }

  // Sends the buffer now. True if it reached QuasiPC (or there was nothing to send).
  bool flush(const char *logName = "log") {
    if (!_buf.length()) return true;
    _lastTry = millis();
    if (!paired() || WiFi.status() != WL_CONNECTED) { _err = paired() ? "no Wi-Fi" : "not paired"; return false; }
    HTTPClient h;
    if (!open(h, String("/dev/log?stamp=1&f=") + logName)) return false;
    h.addHeader("Authorization", "Bearer " + _key);
    h.addHeader("Content-Type", "text/plain");
    int code = h.POST(_buf);
    _err = h.getString();
    h.end();
    if (code == 200) { _buf = ""; return true; }
    if (code == 401) _err = "QuasiPC doesn't know this board any more: pair again";
    return false;
  }

  // Saves a whole file on QuasiPC (replaced if it exists). Up to 1 MB.
  bool put(const char *fileName, const uint8_t *data, size_t len) { return sendFile(fileName, data, len, false); }
  bool sendFile(const char *fileName, const uint8_t *data, size_t len, bool shared) {
    if (!paired() || WiFi.status() != WL_CONNECTED) { _err = "not paired / no Wi-Fi"; return false; }
    HTTPClient h;
    if (!open(h, String("/dev/put?f=") + urlEnc(fileName) + (shared ? "&shared=1" : ""))) return false;
    h.addHeader("Authorization", "Bearer " + _key);
    h.addHeader("Content-Type", "application/octet-stream");
    int code = h.POST((uint8_t *)data, len);
    _err = h.getString();
    h.end();
    if (code == 403) _err = "not allowed: QuasiPC's master must give this board the Send permission";
    return code == 200;
  }
  bool put(const char *fileName, const String &text) { return put(fileName, (const uint8_t *)text.c_str(), text.length()); }

  // Publishes a file for the other boards: /Shared/<this board's name>/<fileName> on QuasiPC.
  bool putShared(const char *fileName, const uint8_t *data, size_t len) { return sendFile(fileName, data, len, true); }
  bool putShared(const char *fileName, const String &text) { return putShared(fileName, (const uint8_t *)text.c_str(), text.length()); }

  // Reads a file: "files/x" or "logs/x" (its own folder), "shared/..." (needs Read).
  // For small files (they are kept in RAM); bigger ones: get() with a Stream.
  bool get(const char *path, String &out, size_t maxLen = 16384) {
    HTTPClient h;
    if (!startGet(h, String("/dev/get?f=") + urlEnc(path))) return false;
    int len = h.getSize();
    if (len > (int)maxLen) { h.end(); _err = "file too big for RAM: use get(path, stream)"; return false; }
    out = h.getString();
    h.end();
    return true;
  }
  // Writes the file into a Stream (e.g. a File on this board's SD).
  bool get(const char *path, Stream &to) {
    HTTPClient h;
    if (!startGet(h, String("/dev/get?f=") + urlEnc(path))) return false;
    int n = h.writeToStream(&to);
    h.end();
    if (n < 0) { _err = "download interrupted"; return false; }
    return true;
  }
  // The content of a folder as JSON: {"d":..,"files":[{"n":"name","s":size,"dir":false}, ...]}
  // ("" = its own folder, "files", "logs", "shared", "shared/garden"...).
  bool list(const char *folder, String &json) {
    HTTPClient h;
    if (!startGet(h, String("/dev/list?d=") + urlEnc(folder))) return false;
    json = h.getString();
    h.end();
    return true;
  }

  // Tells QuasiPC this board's state: one word (lowercase letters, digits, -, max 16)
  // and an optional short text. DogC uses it for its QuasiPets pet.
  bool status(const char *state, const char *text = "") {
    if (!paired() || WiFi.status() != WL_CONNECTED) { _err = "not paired / no Wi-Fi"; return false; }
    HTTPClient h;
    if (!open(h, String("/dev/status?s=") + state + "&t=" + urlEnc(text))) return false;
    h.addHeader("Authorization", "Bearer " + _key);
    int code = h.POST("");
    _err = h.getString();
    h.end();
    return code == 200;
  }

  // This board's figures for QuasiPC's screen (Remote Stats), in percent:
  //   nas.stats("cpu=12 ram=40 disk.SD=61 every=5");
  // cpu ram gpu bat, disk.<1-3 letters> (up to 4); every = seconds to the next one.
  // Kept in QuasiPC's RAM only, never written. Needs Send.
  bool stats(const char *text) {
    if (!paired() || WiFi.status() != WL_CONNECTED) { _err = "not paired / no Wi-Fi"; return false; }
    HTTPClient h;
    if (!open(h, String("/dev/stats?t=") + urlEnc(text))) return false;
    h.addHeader("Authorization", "Bearer " + _key);
    int code = h.POST("");
    _err = h.getString();
    h.end();
    return code == 200;
  }

  // Asks QuasiPC for the time and sets this board's clock (if QuasiPC knows it).
  bool syncTime() {
    if (!paired()) return false;
    HTTPClient h;
    if (!open(h, "/dev/ping")) return false;
    h.addHeader("Authorization", "Bearer " + _key);
    int code = h.GET();
    String b = h.getString();
    h.end();
    int i = b.indexOf("\"time\":");
    if (code != 200 || i < 0) { _err = b; return false; }
    time_t t = b.substring(i + 7).toInt();
    if (!t) { _err = "QuasiPC has no clock yet"; return false; }
    timeval tv = {t, 0};
    settimeofday(&tv, nullptr);
    return true;
  }

 private:
  String _host, _key, _name, _buf, _err;
  struct Cmd { String name; std::function<bool(const String &, String &)> cmd; };
  struct Ask { String name; std::function<bool(String &)> ask; };
  std::vector<Cmd> _cmds;
  std::vector<Ask> _asks;
  uint32_t _mailAt = 0, _mailEvery = 30000;
  // A value of QuasiPC's small JSON answer ("key":"text" or "key":number); \" and \\ undone.
  static String field(const String &j, const char *key) {
    String k = String("\"") + key + "\":";
    int i = j.indexOf(k);
    if (i < 0) return "";
    i += k.length();
    if (j[i] != '"') { int e = i; while (e < (int)j.length() && j[e] != ',' && j[e] != '}') e++; return j.substring(i, e); }
    String o;
    for (int p = i + 1; p < (int)j.length() && j[p] != '"'; p++) {
      if (j[p] == '\\' && p + 1 < (int)j.length()) { p++; o += j[p] == 'n' ? '\n' : j[p]; } else o += j[p];
    }
    return o;
  }

  bool startGet(HTTPClient &h, const String &path) {
    if (!paired() || WiFi.status() != WL_CONNECTED) { _err = "not paired / no Wi-Fi"; return false; }
    if (!openUrl(h, path)) return false;
    h.addHeader("Authorization", "Bearer " + _key);
    int code = h.GET();
    if (code == 200) return true;
    _err = code == 403 ? "not allowed: QuasiPC's master must give this board the Read permission"
         : code == 404 ? "not found" : code == 401 ? "QuasiPC doesn't know this board any more: pair again" : h.getString();
    h.end();
    return false;
  }
  size_t _max = 4096;
  uint32_t _every = 30000, _lastTry = 0;

  // Opens a connection to QuasiPC, trying the name first and then the gateway (QuasiPC's hotspot).
  static String urlEnc(const char *s) {
    String o;
    for (; *s; s++) { char c = *s; if (isalnum((unsigned char)c) || strchr("-_.~", c)) o += c; else { char b[4]; snprintf(b, sizeof b, "%%%02X", (uint8_t)c); o += b; } }
    return o;
  }
  // QuasiPC reads the arguments of requests with a body (/dev/log, /dev/put) from
  // the "X-Args" header: they are sent there too, the same text as in the URL.
  bool open(HTTPClient &h, const String &path) {
    int q = path.indexOf('?');
    bool ok = openUrl(h, path);
    if (ok && q >= 0) h.addHeader("X-Args", path.substring(q + 1));
    return ok;
  }
  bool openUrl(HTTPClient &h, const String &path) {
    h.setTimeout(5000);
    h.setConnectTimeout(3000);
    String hosts[2] = {_host, WiFi.gatewayIP().toString()};
    for (auto &host : hosts) {
      IPAddress ip;
      if (!host.length() || !WiFi.hostByName(host.c_str(), ip)) continue;
      if (h.begin("http://" + ip.toString() + path)) return true;
    }
    _err = "QuasiPC not found";
    return false;
  }
};
