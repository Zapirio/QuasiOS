// QuasiLink - talk to QuasiPC's ESP Server over ESP-NOW (no router, no IP).
//
//   #include <QuasiLink.h>
//   QuasiLink q;
//   setup():  q.begin();
//             if (!q.paired()) q.pair("garden", "123456");   // the PIN from QuasiPC, once
//   then:     q.log("temp=21.5\n");                 // appended to today's log on QuasiPC
//             q.put("today.csv", data, len);        // a whole file (up to 1 MB)
//             q.putShared("weather.json", json);    // published in /Shared/<name>/ for other boards
//             q.status("watering", "zone 2");       // this board's state
//             q.stats("cpu=12 ram=40 every=5");     // its figures on QuasiPC's screen (Remote Stats)
//             String cfg; q.get("files/config.json", cfg);        // read back its own file
//             String w;   q.get("shared/garden/weather.json", w); // read a shared file
//             q.list("shared", [](const char *n, uint32_t size, bool dir) { ... });
//
// What a board may do is chosen by QuasiPC's owner: Send (log, put, putShared,
// status) and/or Read (the Shared folder). Its own folder is always readable.
// canSend() / canRead() tell it after the first contact.
//
// Wi-Fi channel: ESP-NOW only works when both boards are on the same channel.
// - This board connected to a Wi-Fi network: QuasiPC must be on the same one
//   (or on its own hotspot: the hotspot moves to this board's channel).
// - This board not connected: it looks for QuasiPC on every channel by itself.
//
// One request at a time; every call waits for QuasiPC's answer (a few ms per
// 200-byte piece) and returns false with lastError() when something fails.
// The key is kept in this board's NVS (namespace "qlink"): pairing is needed once.
// removedByNas(): QuasiPC answered "this board is not paired here any more" (removed
// there, or paired again over HTTP). Show "pair again"; the key is not deleted by
// itself, because that answer is not encrypted (call unpair() when the user agrees).
//
// Commands and questions from QuasiPC (Q Automate), if its owner allows it (the
// Commands permission, and Q Automate > Connections): register what this board
// knows, then call q.loop() in loop():
//   q.onCommand("light-on", [](const String &text, String &reply) { digitalWrite(4, 1); return true; });
//   q.onQuestion("temp", [](String &answer) { answer = String(readTemp(), 1); return true; });
// QuasiPC keeps them until this board comes to take them (up to 30 minutes): a board
// that listens gets a nudge at once; a board that sleeps calls q.checkMail() when it
// wakes. Return false (and a reason in reply / answer) when it couldn't be done; a
// name nobody registered is answered "unknown" by itself.
// The protocol is in nas_link_proto.h (the same file as in QuasiPC: keep them identical).
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_rom_crc.h>
#include <Preferences.h>
#include <sys/time.h>
#include <functional>
#include <vector>
#include "nas_link_proto.h"

class QuasiLink {
 public:
  bool begin() {
    if (WiFi.getMode() == WIFI_OFF) WiFi.mode(WIFI_STA);
    if (esp_now_init() != ESP_OK) { _err = "ESP-NOW start failed"; return false; }
    self() = this;
    esp_now_register_recv_cb(onRecv);
    Preferences p;
    p.begin("qlink", true);
    _paired = p.getBytes("key", _key, 16) == 16 && p.getBytes("mac", _nas, 6) == 6;
    _ch = p.getUChar("ch", 0);
    _name = p.getString("name", "");
    p.end();
    if (_paired) nlp::kidFor(_key, _kid);
    return true;
  }

  bool paired() const { return _paired; }
  const String &name() const { return _name; }
  const String &lastError() const { return _err; }
  bool canSend() { return contact() && (_flags & nlp::F_SEND); }
  bool canRead() { return contact() && (_flags & nlp::F_READ); }
  uint8_t channel() const { return _ch; }
  bool removedByNas() const { return _gone; }
  bool canCommand() { return contact() && (_flags & nlp::F_CMD); }   // QuasiPC may send commands and questions

  void onCommand(const char *name, std::function<bool(const String &text, String &reply)> fn) { _cmds.push_back({name, fn}); _live = false; }
  void onQuestion(const char *name, std::function<bool(String &answer)> fn) { _asks.push_back({name, fn}); _live = false; }
  // In loop(): takes what QuasiPC has for this board when it says so. Cheap when there's nothing.
  void loop() { if (_mail && (_cmds.size() || _asks.size())) { _mail = false; checkMail(); } }
  // Asks QuasiPC for waiting commands and questions and answers them (a board that sleeps:
  // call it after waking). Returns how many were handled, -1 on error (lastError()).
  int checkMail() {
    int done = 0;
    for (int i = 0; i < 8; i++) {
      uint8_t st, data[nlp::REPLY_DATA];
      uint32_t more = 0;
      size_t dl = 0;
      if (!request(nlp::T_POLL, nullptr, 0, st, more, data, dl)) return -1;
      if (st == nlp::ST_NOTFOUND) break;
      if (!check(st)) return -1;
      if (dl < 4 || dl < (size_t)(4 + data[3])) break;
      uint8_t kind = data[0];
      uint16_t id = data[1] | data[2] << 8;
      String name((const char *)data + 4, data[3]), text((const char *)data + 4 + data[3], dl - 4 - data[3]), out;
      uint8_t res = nlp::RES_UNKNOWN;
      if (kind == nlp::K_CMD) { for (auto &h : _cmds) if (name == h.name) { res = h.cmd(text, out) ? nlp::RES_OK : nlp::RES_FAIL; break; } }
      else for (auto &h : _asks) if (name == h.name) { res = h.ask(out) ? nlp::RES_OK : nlp::RES_FAIL; break; }
      uint8_t b[nlp::BODY_MAX];
      size_t tl = min((size_t)out.length(), nlp::BODY_MAX - 3);
      b[0] = id; b[1] = id >> 8; b[2] = res;
      memcpy(b + 3, out.c_str(), tl);
      if (!ack(nlp::T_ANSWER, b, 3 + tl)) return -1;
      done++;
      if (!more) break;
    }
    return done;
  }

  // Pairs with QuasiPC: press "Pair a device" there and pass the PIN it shows.
  bool pair(const char *deviceName, const char *pin, uint32_t timeoutMs = 20000) {
    size_t nl = strlen(deviceName);
    if (!nl || nl > nlp::DEVNAME_MAX || strlen(pin) != nlp::PIN_LEN) { _err = "name 1-24 characters, PIN 6 digits"; return false; }
    nlp::KeyPair *kp = new nlp::KeyPair;
    if (!nlp::kpGen(*kp)) { nlp::kpFree(*kp); delete kp; _err = "key generation failed"; return false; }
    uint8_t f[nlp::FRAME_MAX], msg[128];
    uint32_t seq = esp_random();
    uint8_t homeCh = connected() ? WiFi.channel() : 0;
    nlp::putHdr(f, nlp::T_PAIR_REQ, nullptr, seq);
    uint8_t *o = f + nlp::HDR;
    memcpy(o, kp->pub, 32);
    o[32] = homeCh;
    o[33] = nl;
    memcpy(o + 34, deviceName, nl);
    size_t ml = nlp::proofMsg(msg, "NLpair1", kp->pub, 32, &homeCh, 1, (const uint8_t *)deviceName, nl);
    nlp::proof(pin, msg, ml, o + 34 + nl);
    size_t fl = nlp::HDR + 34 + nl + 16;
    static const uint8_t BC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    bool ok = false;
    uint32_t t0 = millis();
    _err = "QuasiPC not found: is pairing open and the ESP Server on?";
    while (!ok && millis() - t0 < timeoutMs) {
      for (int ch = connected() ? 0 : 1; ch <= (connected() ? 0 : 13) && !ok; ch++) {
        if (ch) setChannel(ch);
        _rxLen = 0;
        send(BC, f, fl);
        uint32_t w = millis();
        while (millis() - w < 220) {
          if (!_rxLen) { delay(2); continue; }
          uint8_t *r = (uint8_t *)_rx;
          int len = _rxLen;
          if (nlp::seqOf(r) == seq && nlp::typeOf(r) == nlp::T_PAIR_NO && len > (int)nlp::HDR) {
            static const char *why[] = {"", "pairing is closed on QuasiPC", "wrong PIN", "QuasiPC has too many devices", "bad name", "different Wi-Fi channel: connect to QuasiPC's network"};
            uint8_t c = r[nlp::HDR];
            _err = c <= 5 ? why[c] : "refused";
            nlp::kpFree(*kp); delete kp;
            return false;
          }
          if (nlp::seqOf(r) == seq && nlp::typeOf(r) == nlp::T_PAIR_OK && len >= (int)(nlp::HDR + 34 + 16)) {
            const uint8_t *b = r + nlp::HDR;
            uint8_t nasCh = b[32], nn = b[33];
            if (nn <= nlp::DEVNAME_MAX && len >= (int)(nlp::HDR + 34 + nn + 16)) {
              uint8_t pf[16];
              ml = nlp::proofMsg(msg, "NLok1", b, 32, kp->pub, 32, b + 34, nn);
              nlp::proof(pin, msg, ml, pf);
              if (nlp::sameBytes(pf, b + 34 + nn, 16) && nlp::kpDerive(*kp, b, kp->pub, b, _key, _kid)) {
                memcpy(_nas, (const void *)_rxMac, 6);
                _ch = nasCh;
                ok = true;
                break;
              }
            }
          }
          _rxLen = 0;
        }
      }
    }
    nlp::kpFree(*kp);
    delete kp;
    if (!ok) return false;
    _paired = true;
    _live = false;
    _gone = false;
    _name = deviceName;
    Preferences p;
    p.begin("qlink", false);
    p.putBytes("key", _key, 16);
    p.putBytes("mac", _nas, 6);
    p.putUChar("ch", _ch);
    p.putString("name", _name);
    p.end();
    if (!connected() && _ch) setChannel(_ch);
    delay(800);                 // QuasiPC's hotspot may move to this board's channel
    _err = "";
    return true;
  }
  void unpair() {
    _paired = _live = false;
    Preferences p;
    p.begin("qlink", false);
    p.clear();
    p.end();
  }

  // Appends text to a log of the day on QuasiPC (logs/<logName>-YYYY-MM-DD.log).
  bool log(const String &text, const char *logName = "log") {
    size_t nl = strlen(logName), per = nlp::BODY_MAX - 1 - nl;
    if (!nl || nl > nlp::DEVNAME_MAX) { _err = "bad log name"; return false; }
    for (size_t i = 0; i < text.length(); i += per) {
      uint8_t b[nlp::BODY_MAX];
      size_t k = min(per, (size_t)text.length() - i);
      b[0] = nl;
      memcpy(b + 1, logName, nl);
      memcpy(b + 1 + nl, text.c_str() + i, k);
      if (!ack(nlp::T_LOG, b, 1 + nl + k)) return false;
    }
    return true;
  }

  bool put(const char *fileName, const uint8_t *data, size_t len) { return sendFile(fileName, data, len); }
  bool put(const char *fileName, const String &text) { return put(fileName, (const uint8_t *)text.c_str(), text.length()); }
  bool putShared(const char *fileName, const uint8_t *data, size_t len) { return sendFile((String("shared/") + fileName).c_str(), data, len); }
  bool putShared(const char *fileName, const String &text) { return putShared(fileName, (const uint8_t *)text.c_str(), text.length()); }

  // This board's state: one word (lowercase letters, digits, -, max 16) and a short text.
  bool status(const char *state, const char *text = "") {
    size_t sl = strlen(state), tl = min(strlen(text), (size_t)100);
    if (!sl || sl > 16) { _err = "state: 1-16 characters"; return false; }
    uint8_t b[nlp::BODY_MAX];
    b[0] = sl;
    memcpy(b + 1, state, sl);
    memcpy(b + 1 + sl, text, tl);
    return ack(nlp::T_STATUS, b, 1 + sl + tl);
  }

  // This board's figures for QuasiPC's screen (Remote Stats), in percent:
  //   q.stats("cpu=12 ram=40 disk.SD=61 every=5");
  // cpu ram gpu bat, disk.<1-3 letters> (up to 4); every = seconds to the next one
  // (QuasiPC goes back to its own figures after 2.5 times that). Kept in QuasiPC's RAM
  // only, never written: send them as often as "every" says. Needs Send.
  bool stats(const char *text) {
    size_t tl = min(strlen(text), (size_t)nlp::STATS_MAX);
    if (!tl) { _err = "stats: empty"; return false; }
    return ack(nlp::T_STATS, (const uint8_t *)text, tl);
  }

  // Reads a file: "files/x", "logs/x" (its own folder) or "shared/..." (needs Read).
  bool get(const char *path, Stream &out) {
    return getFile(path, [&](const uint8_t *d, size_t n) { return out.write(d, n) == n; });
  }
  bool get(const char *path, String &out, size_t maxLen = 16384) {
    out = "";
    return getFile(path, [&](const uint8_t *d, size_t n) {
      if (out.length() + n > maxLen) { _err = "file too big for RAM: use get(path, stream)"; return false; }
      out.concat((const char *)d, n);
      return true;
    });
  }

  // Lists a folder ("" = its own, "files", "logs", "shared", "shared/garden"...).
  bool list(const char *folder, std::function<void(const char *name, uint32_t size, bool dir)> each) {
    uint16_t start = 0;
    for (;;) {
      uint8_t b[nlp::BODY_MAX], data[nlp::REPLY_DATA];
      size_t pl = strlen(folder), dl = 0;
      if (pl > nlp::PATH_MAX_LEN) { _err = "path too long"; return false; }
      b[0] = pl;
      memcpy(b + 1, folder, pl);
      b[1 + pl] = start; b[2 + pl] = start >> 8;
      uint32_t total = 0;
      if (!reply(nlp::T_LIST, b, 3 + pl, total, data, dl)) return false;
      int count = 0;
      for (size_t i = 0; i + 6 <= dl;) {
        uint8_t nl = data[i + 5];
        if (i + 6 + nl > dl) break;
        char nm[nlp::PATH_MAX_LEN + 1];
        memcpy(nm, data + i + 6, nl);
        nm[nl] = 0;
        each(nm, nlp::getU32(data + i + 1), data[i] & 1);
        i += 6 + nl;
        count++;
      }
      start += count;
      if (!count || start >= total) return true;
    }
  }

 private:
  uint8_t _key[16], _kid[4], _nas[6], _sess[7];
  uint8_t _ch = 0, _flags = 0;
  bool _paired = false, _live = false, _gone = false;
  uint32_t _seq = 0;
  String _name, _err;
  volatile bool _mail = false;   // QuasiPC said something waits (MAIL, or ST_MAIL in an answer)
  struct Cmd { String name; std::function<bool(const String &, String &)> cmd; };
  struct Ask { String name; std::function<bool(String &)> ask; };
  std::vector<Cmd> _cmds;
  std::vector<Ask> _asks;
  volatile uint8_t _rx[nlp::FRAME_MAX];
  volatile int _rxLen = 0;
  volatile uint8_t _rxMac[6];

  static QuasiLink *&self() { static QuasiLink *s = nullptr; return s; }
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  static void onRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) { if (self()) self()->got(info->src_addr, data, len); }
#else
  static void onRecv(const uint8_t *mac, const uint8_t *data, int len) { if (self()) self()->got(mac, data, len); }
#endif
  void got(const uint8_t *mac, const uint8_t *data, int len) {
    if (!nlp::isFrame(data, len)) return;
    if (nlp::typeOf(data) == nlp::T_MAIL) {      // a nudge: only from our QuasiPC, for our key
      if (_paired && nlp::sameBytes(nlp::kidOf(data), _kid, 4) && !memcmp(mac, _nas, 6)) _mail = true;
      return;
    }
    if (_rxLen) return;
    memcpy((void *)_rx, data, len);
    memcpy((void *)_rxMac, mac, 6);
    _rxLen = len;
  }

  static bool connected() { return WiFi.status() == WL_CONNECTED; }
  static void setChannel(uint8_t ch) { esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE); }
  void send(const uint8_t *mac, const uint8_t *f, size_t n) {
    esp_now_peer_info_t p = {};
    memcpy(p.peer_addr, mac, 6);
    p.channel = 0;   // the current channel
    p.ifidx = WIFI_IF_STA;
    if (esp_now_is_peer_exist(mac)) esp_now_mod_peer(&p);
    else esp_now_add_peer(&p);
    esp_now_send(mac, f, n);
  }

  bool contact() { return _live || hello(); }
  bool removed() {
    _gone = true;
    _err = "QuasiPC does not know this board any more (removed there): pair again";
    return false;
  }

  // Opens a session; looks for QuasiPC on the other channels when this board has no Wi-Fi.
  bool hello() {
    if (!_paired) { _err = "not paired"; return false; }
    uint8_t chans[14], nc = 0;
    if (connected()) chans[nc++] = WiFi.channel();
    else { if (_ch) chans[nc++] = _ch; for (uint8_t c = 1; c <= 13; c++) if (c != _ch) chans[nc++] = c; }
    for (int round = 0; round < 2; round++)
      for (int i = 0; i < nc; i++) {
        if (!connected()) setChannel(chans[i]);
        uint8_t f[nlp::FRAME_MAX], nonceD[7];
        esp_fill_random(nonceD, 7);
        nlp::putHdr(f, nlp::T_HELLO, _kid, 0);
        memcpy(f + nlp::HDR, nonceD, 7);
        time_t now = time(nullptr);
        nlp::putU32(f + nlp::HDR + 7, now > 1700000000 ? (uint32_t)now : 0);
        f[nlp::HDR + 11] = connected() ? WiFi.channel() : 0;
        f[nlp::HDR + 12] = (_cmds.size() || _asks.size()) ? nlp::C_MAIL : 0;   // caps: it takes commands and questions
        size_t fl = nlp::seal(_key, nonceD, 0, f, nlp::HDR + 7, 6);
        _rxLen = 0;
        send(_nas, f, fl);
        uint32_t w = millis();
        while (millis() - w < 250) {
          if (!_rxLen) { delay(2); continue; }
          uint8_t r[nlp::FRAME_MAX];
          int len = _rxLen;
          memcpy(r, (const void *)_rx, len);
          _rxLen = 0;
          if (nlp::typeOf(r) == nlp::T_UNPAIRED && nlp::sameBytes(nlp::kidOf(r), _kid, 4) && !memcmp((const void *)_rxMac, _nas, 6)) return removed();
          if (nlp::typeOf(r) != nlp::T_HELLO_OK || !nlp::sameBytes(nlp::kidOf(r), _kid, 4) || len < (int)(nlp::HDR + 7) || memcmp(r + nlp::HDR, nonceD, 7)) continue;
          if (nlp::unseal(_key, nonceD, 1, r, len, nlp::HDR + 7) < 13) continue;
          const uint8_t *b = r + nlp::HDR + 7;
          memcpy(_sess, b, 7);
          uint32_t t = nlp::getU32(b + 7);
          if (t > 1700000000 && time(nullptr) < 1700000000) { timeval tv = {(time_t)t, 0}; settimeofday(&tv, nullptr); }
          if (b[11] && b[11] != _ch) { _ch = b[11]; Preferences p; p.begin("qlink", false); p.putUChar("ch", _ch); p.end(); }
          if (!connected() && _ch) setChannel(_ch);
          _flags = b[12];
          _gone = false;
          _seq = 0;
          _live = true;
          return true;
        }
      }
    _err = "QuasiPC not answering (off, too far, ESP Server off, or its Wi-Fi Extender app is running)";
    return false;
  }

  // One request, repeated until its answer comes. st/val from ACK or REPLY; data for REPLY.
  bool request(uint8_t type, const uint8_t *body, size_t blen, uint8_t &st, uint32_t &val, uint8_t *data, size_t &dlen) {
    for (int sess = 0; sess < 2; sess++) {
      if (!contact()) return false;
      uint8_t f[nlp::FRAME_MAX];
      uint32_t seq = ++_seq;
      nlp::putHdr(f, type, _kid, seq);
      if (blen) memcpy(f + nlp::HDR, body, blen);
      size_t fl = nlp::seal(_key, _sess, 0, f, nlp::HDR, blen);
      if (!fl) { _err = "frame too big"; return false; }
      bool nosess = false;
      for (int tr = 0; tr < 8 && !nosess; tr++) {
        _rxLen = 0;
        send(_nas, f, fl);
        uint32_t w = millis();
        while (millis() - w < 200) {
          if (!_rxLen) { delay(1); continue; }
          uint8_t r[nlp::FRAME_MAX];
          int len = _rxLen;
          memcpy(r, (const void *)_rx, len);
          _rxLen = 0;
          if (nlp::seqOf(r) != seq || !nlp::sameBytes(nlp::kidOf(r), _kid, 4)) continue;
          if (nlp::typeOf(r) == nlp::T_NOSESS) { nosess = true; break; }
          if (nlp::typeOf(r) == nlp::T_UNPAIRED && !memcmp((const void *)_rxMac, _nas, 6)) { _live = false; return removed(); }   // only from its own QuasiPC
          if (nlp::typeOf(r) != nlp::T_ACK && nlp::typeOf(r) != nlp::T_REPLY) continue;
          int n = nlp::unseal(_key, _sess, 1, r, len, nlp::HDR);
          if (n < 5) continue;
          st = r[nlp::HDR];
          if (st & nlp::ST_MAIL) _mail = true;   // something waits for this board
          st &= ~nlp::ST_MAIL;
          val = nlp::getU32(r + nlp::HDR + 1);
          dlen = n - 5;
          if (data && dlen) memcpy(data, r + nlp::HDR + 5, dlen);
          return true;
        }
      }
      _live = false;   // QuasiPC restarted or went away: a new session
      if (!nosess) { _err = "QuasiPC not answering"; return false; }
    }
    return false;
  }
  bool check(uint8_t st) {
    static const char *msg[] = {"", "QuasiPC is receiving another file", "storage full or missing", "bad name or path", "out of step", "file damaged in transit",
                                "too big", "no file being sent", "not allowed: QuasiPC's owner must give this board the permission", "not found"};
    if (st == nlp::ST_OK) return true;
    _err = st <= nlp::ST_NOTFOUND ? msg[st] : "error";
    return false;
  }
  bool ack(uint8_t type, const uint8_t *b, size_t n) {
    uint8_t st; uint32_t v; size_t dl;
    return request(type, b, n, st, v, nullptr, dl) && check(st);
  }
  bool reply(uint8_t type, const uint8_t *b, size_t n, uint32_t &val, uint8_t *data, size_t &dl) {
    uint8_t st;
    return request(type, b, n, st, val, data, dl) && check(st);
  }

  bool sendFile(const char *name, const uint8_t *data, size_t len) {
    size_t nl = strlen(name);
    if (!nl || nl > nlp::DEVNAME_MAX + 7) { _err = "file name: 1-24 characters"; return false; }
    uint8_t b[nlp::BODY_MAX], st;
    uint32_t v;
    size_t dl;
    b[0] = nl;
    memcpy(b + 1, name, nl);
    nlp::putU32(b + 1 + nl, len);
    for (int i = 0;; i++) {                   // QuasiPC takes one file at a time from all boards
      if (!request(nlp::T_FBEGIN, b, 5 + nl, st, v, nullptr, dl)) return false;
      if (st != nlp::ST_BUSY || i >= 20) break;
      delay(500);
    }
    if (!check(st)) return false;
    uint32_t off = 0, crc = 0;
    while (off < len) {
      size_t k = min((size_t)nlp::DATA_MAX, (size_t)(len - off));
      nlp::putU32(b, off);
      memcpy(b + 4, data + off, k);
      if (!request(nlp::T_FDATA, b, 4 + k, st, v, nullptr, dl)) return false;
      if (st == nlp::ST_OFFSET) { off = v; crc = esp_rom_crc32_le(0, data, off); continue; }
      if (!check(st)) return false;
      crc = esp_rom_crc32_le(crc, data + off, k);
      off += k;
    }
    nlp::putU32(b, crc);
    return ack(nlp::T_FEND, b, 4);
  }

  bool getFile(const char *path, std::function<bool(const uint8_t *, size_t)> sink) {
    size_t pl = strlen(path);
    if (!pl || pl > nlp::PATH_MAX_LEN) { _err = "path: 1-64 characters"; return false; }
    uint8_t b[nlp::BODY_MAX], data[nlp::REPLY_DATA];
    b[0] = pl;
    memcpy(b + 1, path, pl);
    uint32_t off = 0, size = 0;
    do {
      nlp::putU32(b + 1 + pl, off);
      size_t dl = 0;
      if (!reply(nlp::T_GET, b, 5 + pl, size, data, dl)) return false;
      if (!dl && off < size) { _err = "file changed while reading"; return false; }
      if (dl && !sink(data, dl)) return false;
      off += dl;
    } while (off < size);
    return true;
  }
};
