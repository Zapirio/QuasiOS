// Paired devices over ESP-NOW: the ESP Server's main link (DogC and any other board).
// ESP-NOW is what QuasiPC is good at (a Raspberry Pi or a Jetson can't do it easily);
// the HTTP device API in nas_devices.h is only the backup. Same folders, same PIN:
//   /.sys/devices/<name>/logs/<log>-YYYY-MM-DD.log   and   /.sys/devices/<name>/files/<file>
// The protocol and its encryption are in nas_link_proto.h (the same file is in
// the DogC project). In short: pairing with the PIN + an X25519 key
// exchange, then AES-GCM frames of at most 250 bytes, one at a time, each one
// acknowledged.
//
// Light on purpose:
//  - ESP-NOW listens whenever the ESP Server is on (a few KB of RAM): a board that
//    was removed gets an UNPAIRED answer instead of silence, so it can tell
//    "pair again" from "QuasiPC is off".
//  - One receive slot of 250 bytes; the sender repeats a frame until its ACK
//    arrives, so nothing is lost when the slot is busy.
//  - Files are written to storage while they arrive (one file at a time).
//
// Presence (watch / online below): is a paired board on? QuasiPets uses it for DogC.
//
// Channels: ESP-NOW only works when both boards are on the same Wi-Fi channel.
// With the NAS on the home Wi-Fi, the router decides and both follow it. With
// the NAS on its own hotspot, the hotspot moves to the device's channel (saved,
// so it stays there after a restart).
// Included by nas_devices.h.
#pragma once
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_rom_crc.h>
#include <esp_idf_version.h>

namespace nlink {

static bool up = false;
static uint8_t rx[nlp::FRAME_MAX];
static volatile int rxLen = 0;
static uint8_t rxMac[6];
static uint32_t moveApAt = 0;

// The file being received (one at a time, from any device)
static File xf;
static bool xOpen = false;
static String xDev, xPath, xTmp;
static uint32_t xSize = 0, xGot = 0, xCrc = 0, xAt = 0;

// A PAIR_OK is kept for a little while: if it gets lost, the device asks again
// with the same request and gets the same answer (the PIN is already closed).
static uint8_t pairReply[nlp::FRAME_MAX];
static size_t pairReplyLen = 0;
static uint32_t pairReplySeq = 0, pairReplyAt = 0;
// The same for a PAIR_NO: a repeated request (lost answer) gets the same refusal,
// and a wrong PIN is counted once, not once per repeat.
static uint8_t noMac[6], noCode = 0;
static uint32_t noSeq = 0, noAt = 0;

static uint8_t channel() {
  uint8_t ch = 0;
  wifi_second_chan_t s;
  return esp_wifi_get_channel(&ch, &s) == ESP_OK ? ch : 0;
}
static wifi_interface_t ifx() { return (netState == NET_STA || netState == NET_JOINING) ? WIFI_IF_STA : WIFI_IF_AP; }

static String macStr(const uint8_t *m) {
  char b[18];
  snprintf(b, sizeof b, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
  return b;
}

static void onRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (rxLen || !nlp::isFrame(data, len)) return;
  memcpy(rx, data, len);
  memcpy(rxMac, info->src_addr, 6);
  rxLen = len;
}

// ---------- presence: is the watched board on? ----------
// Two answers only: online or not reachable. Anything the board sends (ESP-NOW
// or HTTP) counts. When it has been quiet for a minute, one round of checks:
//   1. ESP-NOW ping, 4 tries 8 s apart: a PING frame to its MAC address. Its
//      Wi-Fi chip acknowledges it by itself, even with ESP-NOW off there, and the
//      send callback tells us. Each try is a burst of 3 frames 150 ms apart,
//      for a board whose Wi-Fi naps between beacons (power save).
//   2. All failed: 30 s later an HTTP check (a TCP connection to port 80 at its
//      last IP, or <name>.local), and 30 s after that a second one (backup only:
//      it works only when both are on the same network).
//   All failed: not reachable. A new round every minute after that.
// NOTE: that the chip acknowledges with ESP-NOW off is expected, not yet seen
// on real hardware.
static const uint32_t W_EVERY = 60000, W_PING_GAP = 8000, W_HTTP_GAP = 30000, W_BURST_GAP = 150;
static const uint8_t W_PINGS = 4, W_BURST = 3, W_HTTPS = 2;
enum : uint8_t { W_IDLE, W_PING, W_HTTP };
static String wName;                    // the board watched ("" = none)
static bool wOnline = false;
static uint8_t wPhase = W_IDLE, wTry = 0, wBurstN = 0;
static uint32_t wAt = 0;                // when the next step runs
static uint8_t wMac[6];
static volatile bool wPingOk = false;
static volatile uint8_t wHttp = 0;      // 0 none, 1 running, 2 answered, 3 failed
static String wHost;                    // for the HTTP task: an IP or an mDNS name
static IPAddress wIp;

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 5, 0)
static void onSent(const esp_now_send_info_t *i, esp_now_send_status_t st) {
  const uint8_t *mac = i ? i->des_addr : nullptr;
#else
static void onSent(const uint8_t *mac, esp_now_send_status_t st) {
#endif
  if (st == ESP_NOW_SEND_SUCCESS && mac && wPhase != W_IDLE && !memcmp(mac, wMac, 6)) wPingOk = true;
}

static void begin() {
  if (up) return;
  if (esp_now_init() != ESP_OK) { Serial.println("ESP-NOW: start failed"); return; }
  esp_now_register_recv_cb(onRecv);
  esp_now_register_send_cb(onSent);
  up = true;
  Serial.printf("ESP-NOW: listening on channel %d\n", channel());
}

static void sendTo(const uint8_t *mac, const uint8_t *f, size_t n) {
  esp_now_peer_info_t p = {};
  memcpy(p.peer_addr, mac, 6);
  p.channel = 0;               // the channel the Wi-Fi is on
  p.ifidx = ifx();
  p.encrypt = false;           // frames are encrypted by nas_link_proto.h
  if (esp_now_is_peer_exist(mac)) esp_now_mod_peer(&p);
  else if (esp_now_add_peer(&p) != ESP_OK) {   // peer table full: forget one
    esp_now_peer_info_t o;
    if (esp_now_fetch_peer(true, &o) == ESP_OK) esp_now_del_peer(o.peer_addr);
    esp_now_add_peer(&p);
  }
  esp_now_send(mac, f, n);
}

// The device knows the time (DogC has internet): useful when the NAS runs its hotspot
static void setClock(uint32_t t) {
  struct tm tm;
  if (t < 1700000000UL || devs::clockOk(tm)) return;
  timeval tv = {(time_t)t, 0};
  settimeofday(&tv, nullptr);
  Serial.println("clock set by a paired device");
}

// Hotspot only: moves to the device's channel (after the reply has gone out).
// Returns the channel the NAS will be on.
static uint8_t follow(uint8_t homeCh) {
  if (netState != NET_AP || homeCh < 1 || homeCh > 13) return channel();
  if (homeCh != channel() && homeCh != apChannel) {
    apChannel = homeCh;
    prefs.begin("net", false);
    prefs.putUChar("apch", apChannel);
    prefs.end();
  }
  if (homeCh != channel()) moveApAt = (millis() + 600) | 1;
  return homeCh;
}

static devs::Dev *byKid(const uint8_t *kid) {
  for (auto &d : devs::list) if (d.en && nlp::sameBytes(d.kid, kid, 4)) return &d;
  return nullptr;
}

static void abortFile() {
  if (!xOpen) return;
  xf.close();
  if (devs::fsys()) devs::fsys()->remove(xTmp);
  xOpen = false;
}

// ---------- pairing ----------
static void pairReq(int len) {
  uint32_t seq = nlp::seqOf(rx);
  const uint8_t *b = rx + nlp::HDR;
  if (pairReplyLen && seq == pairReplySeq && millis() - pairReplyAt < 30000) {   // our answer got lost
    sendTo(rxMac, pairReply, pairReplyLen);
    return;
  }
  auto no = [&](uint8_t code) {
    memcpy(noMac, rxMac, 6); noCode = code; noSeq = seq; noAt = millis() | 1;
    uint8_t f[nlp::HDR + 1];
    nlp::putHdr(f, nlp::T_PAIR_NO, nullptr, seq);
    f[nlp::HDR] = code;
    sendTo(rxMac, f, sizeof f);
  };
  if (noAt && seq == noSeq && !memcmp(rxMac, noMac, 6) && millis() - noAt < 30000) { no(noCode); return; }   // our refusal got lost
  if (!devs::pin.length()) { no(nlp::NO_CLOSED); return; }
  if (len < (int)(nlp::HDR + 34 + 16)) return;
  uint8_t homeCh = b[32], nl = b[33];
  if (nl < 1 || nl > nlp::DEVNAME_MAX || len < (int)(nlp::HDR + 34 + nl + 16)) return;
  String name((const char *)b + 34, nl);
  uint8_t msg[128], pf[16];
  size_t ml = nlp::proofMsg(msg, "NLpair1", b, 32, &homeCh, 1, b + 34, nl);
  nlp::proof(devs::pin.c_str(), msg, ml, pf);
  if (!nlp::sameBytes(pf, b + 34 + nl, 16)) {
    if (++devs::pinFails >= 5) devs::closePin();   // 5 wrong tries close the pairing
    no(nlp::NO_PIN);
    return;
  }
  if (!devs::nameOk(name)) { no(nlp::NO_NAME); return; }
  if (netState != NET_AP && homeCh && homeCh != channel()) { no(nlp::NO_CHANNEL); return; }
  devs::Dev *d = devs::byName(name);
  if (!d && devs::list.size() >= devs::MAX_DEVICES) { no(nlp::NO_FULL); return; }

  nlp::KeyPair *kp = new (std::nothrow) nlp::KeyPair;
  uint8_t key[16], kid[4];
  bool ok = kp && nlp::kpGen(*kp) && nlp::kpDerive(*kp, b, b, kp->pub, key, kid);
  if (!ok) {
    if (kp) { nlp::kpFree(*kp); delete kp; }
    Serial.println("ESP-NOW: pairing failed (memory)");
    return;   // the device tries again
  }
  if (!d) {
    devs::list.push_back(devs::Dev());
    d = &devs::list.back();
    d->name = name;
  }
  memcpy(d->key, key, 16);
  memcpy(d->kid, kid, 4);
  d->en = true;
  d->hash = "";                 // an HTTP key of the same name stops working
  d->live = false;
  d->ackLen = 0;
  d->ip = d->mac = macStr(rxMac);
  uint8_t nasCh = follow(homeCh);

  // PAIR_OK: pubN nasCh nameLen name proof
  String nn = hostName.substring(0, nlp::DEVNAME_MAX);
  uint8_t *f = pairReply, *o = pairReply + nlp::HDR;
  nlp::putHdr(f, nlp::T_PAIR_OK, nullptr, seq);
  memcpy(o, kp->pub, 32);
  o[32] = nasCh;
  o[33] = nn.length();
  memcpy(o + 34, nn.c_str(), nn.length());
  ml = nlp::proofMsg(msg, "NLok1", kp->pub, 32, b, 32, (const uint8_t *)nn.c_str(), nn.length());
  nlp::proof(devs::pin.c_str(), msg, ml, o + 34 + nn.length());
  pairReplyLen = nlp::HDR + 34 + nn.length() + 16;
  pairReplySeq = seq;
  pairReplyAt = millis();
  nlp::kpFree(*kp);
  delete kp;
  memset(key, 0, sizeof key);

  sendTo(rxMac, pairReply, pairReplyLen);
  devs::afterPair(*d);
  devs::closePin();
}

// ---------- session ----------
static void touch(devs::Dev &d) {
  d.seen = millis() | 1;
  d.ip = macStr(rxMac);
  if (d.mac != d.ip) { d.mac = d.ip; devs::save(); }   // kept for the presence ping (saved only when it changes)
}

static void hello(devs::Dev &d, int len) {
  if (len < (int)(nlp::HDR + 7)) return;
  uint8_t nonceD[7];
  memcpy(nonceD, rx + nlp::HDR, 7);
  int n = nlp::unseal(d.key, nonceD, 0, rx, len, nlp::HDR + 7);
  if (n < 5) return;
  const uint8_t *b = rx + nlp::HDR + 7;
  setClock(nlp::getU32(b));
  d.caps = n >= 6 ? b[5] : 0;                     // newer boards: what they can do (C_MAIL)
  uint8_t nasCh = follow(b[4]);
  esp_fill_random(d.sess, 7);
  d.live = true;
  d.lastSeq = 0;
  d.ackLen = 0;
  touch(d);

  uint8_t f[nlp::FRAME_MAX];
  nlp::putHdr(f, nlp::T_HELLO_OK, d.kid, 0);
  memcpy(f + nlp::HDR, nonceD, 7);
  uint8_t *o = f + nlp::HDR + 7;
  memcpy(o, d.sess, 7);
  struct tm t;
  nlp::putU32(o + 7, devs::clockOk(t) ? (uint32_t)time(nullptr) : 0);
  o[11] = nasCh;
  o[12] = (devs::fsys() ? nlp::F_STORAGE : 0) | (d.perm & devs::PERM_SEND ? nlp::F_SEND : 0) | (d.perm & devs::PERM_READ ? nlp::F_READ : 0) |
         (d.perm & devs::PERM_CMD && devs::mailOn ? nlp::F_CMD : 0);
  size_t fl = nlp::seal(d.key, nonceD, 1, f, nlp::HDR + 7, 13);
  if (fl) sendTo(rxMac, f, fl);
}

// LIST and GET: the answer's data goes in `out` (up to REPLY_DATA bytes).
static uint8_t readReq(devs::Dev &d, uint8_t type, const uint8_t *b, int n, uint32_t &val, uint8_t *out, size_t &outLen) {
  fs::FS *f = devs::fsys();
  if (!f) return nlp::ST_NOSPACE;
  if (n < 1 || b[0] > nlp::PATH_MAX_LEN || n < 1 + b[0] + (type == nlp::T_LIST ? 2 : 4)) return nlp::ST_BADNAME;
  bool sh;
  String p = devs::devPath(d, String((const char *)b + 1, b[0]), sh);
  if (!p.length()) return nlp::ST_BADNAME;
  if (!devs::mayRead(d, sh)) return nlp::ST_DENIED;
  File x = f->open(p, "r");
  if (!x) return nlp::ST_NOTFOUND;
  const uint8_t *a = b + 1 + b[0];
  if (type == nlp::T_GET) {
    if (x.isDirectory()) { x.close(); return nlp::ST_BADNAME; }
    uint32_t off = nlp::getU32(a);
    val = x.size();
    if (off > val) { x.close(); return nlp::ST_OFFSET; }
    x.seek(off);
    int k = x.read(out, min((uint32_t)nlp::REPLY_DATA, val - off));
    outLen = k > 0 ? k : 0;
    x.close();
    return nlp::ST_OK;
  }
  if (!x.isDirectory()) { x.close(); return nlp::ST_BADNAME; }
  uint16_t start = a[0] | a[1] << 8;
  uint32_t idx = 0;
  for (File e = x.openNextFile(); e; e = x.openNextFile()) {
    String nm = baseName(e.name());
    if (nm.startsWith(".")) continue;
    if (idx++ < start) continue;
    size_t nl = min((size_t)nm.length(), (size_t)nlp::PATH_MAX_LEN);
    if (outLen + 6 + nl <= nlp::REPLY_DATA) {
      out[outLen] = e.isDirectory() ? 1 : 0;
      nlp::putU32(out + outLen + 1, e.size());
      out[outLen + 5] = nl;
      memcpy(out + outLen + 6, nm.c_str(), nl);
      outLen += 6 + nl;
    } else start = 0xFFFF;   // full: keep counting only
  }
  x.close();
  val = idx;                 // how many entries the folder has
  return nlp::ST_OK;
}

static uint8_t handleData(devs::Dev &d, uint8_t type, const uint8_t *b, int n, uint32_t &val) {
  fs::FS *f = devs::fsys();
  if (!f) return nlp::ST_NOSPACE;
  if (!(d.perm & devs::PERM_SEND)) return nlp::ST_DENIED;
  auto nameAt = [&](int need, String &name) {   // nameLen name ...
    if (n < 1 || b[0] < 1 || b[0] > nlp::DEVNAME_MAX || n < 1 + b[0] + need) return false;
    name = String((const char *)b + 1, b[0]);
    return devs::nameOk(name);
  };
  String name;
  switch (type) {
    case nlp::T_LOG: {
      if (!nameAt(0, name)) return nlp::ST_BADNAME;
      File o = devs::openLog(*f, d, name);
      if (!o) return nlp::ST_NOSPACE;
      size_t len = n - 1 - b[0];
      size_t w = o.write(b + 1 + b[0], len);
      o.close();
      storeChanged();
      autom::devLog(d.name, String((const char *)b + 1 + b[0], min(len, (size_t)200)));   // Q Automate
      return w == len ? nlp::ST_OK : nlp::ST_NOSPACE;
    }
    case nlp::T_FBEGIN: {
      bool sh = false;
      if (n > 8 && b[0] > 7 && b[0] <= 7 + nlp::DEVNAME_MAX && !memcmp(b + 1, "shared/", 7) && n >= 1 + b[0] + 4) {
        name = String((const char *)b + 8, b[0] - 7);   // publish for the other devices: /Shared/<device>/<name>
        if (!devs::nameOk(name)) return nlp::ST_BADNAME;
        sh = true;
      } else if (!nameAt(4, name)) return nlp::ST_BADNAME;
      uint32_t size = nlp::getU32(b + 1 + b[0]);
      if (size > devs::MAX_FILE_BODY) return nlp::ST_TOOBIG;
      if (xOpen && xDev != d.name && millis() - xAt < 15000) return nlp::ST_BUSY;
      abortFile();
      String dir = sh ? String(devs::SHARED) + "/" + d.name : devs::devDir(d) + "/files";
      mkdirs(*f, dir);
      xPath = dir + "/" + name;
      xTmp = dir + "/.part-" + name;   // the old copy stays until the new one is complete
      xf = f->open(xTmp, "w");
      if (!xf) return nlp::ST_NOSPACE;
      xOpen = true;
      xDev = d.name;
      xSize = size;
      xGot = xCrc = 0;
      xAt = millis();
      return nlp::ST_OK;
    }
    case nlp::T_FDATA: {
      if (!xOpen || xDev != d.name || n < 4) return nlp::ST_NOFILE;
      uint32_t off = nlp::getU32(b);
      if (off != xGot) { val = xGot; return nlp::ST_OFFSET; }
      size_t len = n - 4;
      if (xGot + len > xSize) { abortFile(); return nlp::ST_TOOBIG; }
      if (xf.write(b + 4, len) != len) { abortFile(); return nlp::ST_NOSPACE; }
      xCrc = esp_rom_crc32_le(xCrc, b + 4, len);
      xGot += len;
      xAt = millis();
      val = xGot;
      return nlp::ST_OK;
    }
    case nlp::T_STATUS: {
      if (n < 1 || b[0] < 1 || b[0] > 16 || n < 1 + b[0]) return nlp::ST_BADNAME;
      String st((const char *)b + 1, b[0]), text((const char *)b + 1 + b[0], n - 1 - b[0]);
      return devs::setStatus(d, st, text) ? nlp::ST_OK : nlp::ST_BADNAME;
    }
    case nlp::T_FEND: {
      if (!xOpen || xDev != d.name) return nlp::ST_NOFILE;
      uint32_t crc = n >= 4 ? nlp::getU32(b) : 0;
      xf.close();
      xOpen = false;
      if (xGot != xSize || crc != xCrc) { f->remove(xTmp); return nlp::ST_CRC; }
      f->remove(xPath);
      f->rename(xTmp, xPath);
      storeChanged();
      autom::devFile(d.name, xPath.substring(xPath.lastIndexOf('/') + 1));   // Q Automate
      return nlp::ST_OK;
    }
  }
  return nlp::ST_BADNAME;
}

static bool parseMac(const String &s, uint8_t m[6]);
// POLL: the next command or question for this board. ANSWER: how it went.
static uint8_t mailReq(devs::Dev &d, uint8_t type, const uint8_t *b, int n, uint32_t &val, uint8_t *out, size_t &outLen) {
  if (!(d.perm & devs::PERM_CMD) || !devs::mailOn) return nlp::ST_DENIED;
  if (type == nlp::T_ANSWER) {
    if (n < 3) return nlp::ST_BADNAME;
    String t((const char *)b + 3, min(n - 3, 160));
    for (auto &c : t) if ((uint8_t)c < 0x20) c = ' ';
    devs::mailAnswer(d.name, b[0] | b[1] << 8, b[2] <= nlp::RES_UNKNOWN ? b[2] : nlp::RES_FAIL, t);
    return nlp::ST_OK;
  }
  devs::Mail *m = devs::mailNext(d.name, val);
  if (!m) return nlp::ST_NOTFOUND;
  size_t nl = m->name.length(), tl = min((size_t)m->text.length(), nlp::REPLY_DATA - 4 - nl);
  out[0] = m->kind; out[1] = m->id; out[2] = m->id >> 8; out[3] = nl;
  memcpy(out + 4, m->name.c_str(), nl);
  memcpy(out + 4 + nl, m->text.c_str(), tl);
  outLen = 4 + nl + tl;
  return nlp::ST_OK;
}
// MAIL: tells a board that listens that something waits (every 20 s, 6 times at most).
static void mailNudge() {
  for (auto &m : devs::mail) {
    if (m.state || m.nudges >= 6 || (m.nudgeAt && (int32_t)(millis() - m.nudgeAt) < 0)) continue;
    devs::Dev *d = devs::byName(m.dev);
    uint8_t mac[6];
    if (!d || !d->en || !(d->caps & nlp::C_MAIL) || !parseMac(d->mac, mac)) continue;
    uint8_t f[nlp::HDR];
    nlp::putHdr(f, nlp::T_MAIL, d->kid, 0);
    sendTo(mac, f, sizeof f);
    m.nudges++;
    m.nudgeAt = (millis() + 20000) | 1;
    return;                                        // one a tick
  }
}

static void noSession(const uint8_t *kid, uint32_t seq, uint8_t type = nlp::T_NOSESS) {
  uint8_t f[nlp::HDR];
  nlp::putHdr(f, type, kid, seq);
  sendTo(rxMac, f, sizeof f);
}

static void data(devs::Dev &d, int len) {
  uint32_t seq = nlp::seqOf(rx);
  if (!d.live) { noSession(d.kid, seq); return; }
  if (seq <= d.lastSeq) {                         // a repeat: same answer as before
    if (seq == d.lastSeq && d.ackLen) sendTo(rxMac, d.ack, d.ackLen);
    return;
  }
  int n = nlp::unseal(d.key, d.sess, 0, rx, len, nlp::HDR);
  if (n < 0) { noSession(d.kid, seq); return; }   // an old session (one of the two restarted)
  uint32_t val = 0;
  uint8_t type = nlp::typeOf(rx), out[nlp::REPLY_DATA];
  size_t outLen = 0;
  bool rd = type == nlp::T_LIST || type == nlp::T_GET || type == nlp::T_POLL;
  uint8_t st = type == nlp::T_STATS ? (!(d.perm & devs::PERM_SEND) ? nlp::ST_DENIED   // its CPU, RAM, disks: RAM only, no storage needed
                                       : devs::setStats(d, String((const char *)rx + nlp::HDR, min(n, (int)nlp::STATS_MAX))) ? nlp::ST_OK : nlp::ST_BADNAME)
             : type == nlp::T_POLL || type == nlp::T_ANSWER ? mailReq(d, type, rx + nlp::HDR, n, val, out, outLen)
             : rd ? readReq(d, type, rx + nlp::HDR, n, val, out, outLen) : handleData(d, type, rx + nlp::HDR, n, val);
  if ((d.caps & nlp::C_MAIL) && devs::mailWaiting(d.name)) st |= nlp::ST_MAIL;   // something waits: it will POLL
  touch(d);
  d.bytes += n;
  uint8_t *f = d.ack;
  nlp::putHdr(f, rd ? nlp::T_REPLY : nlp::T_ACK, d.kid, seq);
  f[nlp::HDR] = st;
  nlp::putU32(f + nlp::HDR + 1, val);
  if (outLen) memcpy(f + nlp::HDR + 5, out, outLen);
  d.ackLen = nlp::seal(d.key, d.sess, 1, f, nlp::HDR, 5 + outLen);
  d.lastSeq = seq;
  if (d.ackLen) sendTo(rxMac, d.ack, d.ackLen);
}

// The ESP Server is turned off: ESP-NOW off, a file being received is dropped.
// (An app switch keeps it on: os.h, osServices.)
static void end() {
  if (!up) return;
  if (xOpen) abortFile();
  esp_now_unregister_recv_cb();
  esp_now_unregister_send_cb();
  esp_now_deinit();
  up = false;
  rxLen = 0;
}

// Called by the QuasiOS loop, whatever process runs
static void tick() {
  if (!up) return;
  if (moveApAt && (int32_t)(millis() - moveApAt) >= 0) {
    moveApAt = 0;
    if (netState == NET_AP) {
      WiFi.softAP(apSsid, apPass.c_str(), apChannel, 0, AP_MAX_STA);
      Serial.printf("ESP-NOW: hotspot moved to channel %d (the paired device's channel)\n", apChannel);
    }
  }
  if (xOpen && millis() - xAt > 30000) abortFile();   // the sender went away
  if (devs::mail.size()) mailNudge();
  if (!rxLen) return;
  int len = rxLen;
  uint8_t t = nlp::typeOf(rx);
  if (t == nlp::T_PAIR_REQ) {
    pairReq(len);
  } else if (t == nlp::T_HELLO || (t >= nlp::T_LOG && t <= nlp::T_STATS)) {
    devs::Dev *d = byKid(nlp::kidOf(rx));
    if (d) (t == nlp::T_HELLO) ? hello(*d, len) : data(*d, len);
    else noSession(nlp::kidOf(rx), nlp::seqOf(rx), nlp::T_UNPAIRED);   // removed here (or paired again over HTTP)
  }
  rxLen = 0;
}

// ---------- presence (the steps are described above onSent) ----------
static bool parseMac(const String &s, uint8_t m[6]) {
  unsigned v[6];
  if (sscanf(s.c_str(), "%x:%x:%x:%x:%x:%x", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5]) != 6) return false;
  for (int i = 0; i < 6; i++) m[i] = v[i];
  return true;
}

static void httpTask(void *) {
  bool ok = false;
  IPAddress ip = wIp;
  if (ip == IPAddress(0, 0, 0, 0) && wHost.length()) ip = MDNS.queryHost(wHost, 1500);   // <name>.local
  if (ip != IPAddress(0, 0, 0, 0)) {
    WiFiClient c;
    ok = c.connect(ip, 80, 1500);
    c.stop();
  }
  wHttp = ok ? 2 : 3;
  vTaskDelete(nullptr);
}
static void httpStart(const devs::Dev &d) {
  wIp = IPAddress(0, 0, 0, 0);
  if (d.ip.indexOf('.') > 0) wIp.fromString(d.ip);   // an HTTP board: its last IP
  wHost = "";
  for (char c : d.name) if (isalnum((unsigned char)c) || c == '-') wHost += (char)tolower(c);
  wHttp = 1;
  if (xTaskCreate(httpTask, "presence", 5120, nullptr, 1, nullptr) != pdPASS) wHttp = 3;
}

static void wDone(bool online) {
  if (online != wOnline) Serial.printf("ESP Server: %s %s\n", wName.c_str(), online ? "online" : "not reachable");
  wOnline = online;
  wPhase = W_IDLE;
  wAt = millis() + W_EVERY;
}

// Watches one board (QuasiPets calls it from its tick with DogC's device name).
static void watch(const String &name) {
  uint32_t now = millis();
  if (name != wName) { wName = name; wOnline = false; wPhase = W_IDLE; wAt = now; }
  if (!wName.length()) return;
  devs::Dev *d = devs::byName(wName);
  if (!d) { wOnline = false; wPhase = W_IDLE; return; }
  if (d->seen && now - d->seen < W_EVERY) {                // it talked to us lately: on
    if (!wOnline || wPhase != W_IDLE) wDone(true);
    wAt = d->seen + W_EVERY;
    return;
  }
  if (wPhase != W_IDLE && wPingOk) { wDone(true); return; }
  if (wPhase == W_HTTP && wHttp >= 2) {                    // an HTTP check finished
    if (wHttp == 2) { wHttp = 0; wDone(true); return; }
    wHttp = 0;
    if (++wTry >= W_HTTPS) { wDone(false); return; }
    wAt = now + W_HTTP_GAP;
  }
  if ((int32_t)(now - wAt) < 0) return;
  switch (wPhase) {
    case W_IDLE:                                           // a new round
      wTry = wBurstN = 0;
      wPingOk = false;
      if (wHttp >= 2) wHttp = 0;                           // the answer of a check from an older round
      if (up && parseMac(d->mac, wMac)) wPhase = W_PING;
      else { wPhase = W_HTTP; wAt = now; return; }         // no ESP-NOW (or no MAC yet): straight to HTTP
      // fall through
    case W_PING: {
      uint8_t f[nlp::HDR];
      nlp::putHdr(f, nlp::T_PING, d->en ? d->kid : nullptr, 0);
      sendTo(wMac, f, sizeof f);
      if (++wBurstN < W_BURST) { wAt = now + W_BURST_GAP; break; }
      wBurstN = 0;
      if (++wTry < W_PINGS) { wAt = now + W_PING_GAP; break; }
      wPhase = W_HTTP;                                     // the ESP-NOW tries failed: HTTP as a backup
      wTry = 0;
      wAt = now + W_HTTP_GAP;
      break;
    }
    case W_HTTP:
      if (wHttp == 1) { wAt = now + 200; break; }          // still running
      httpStart(*d);
      break;
  }
}
static bool online() { return wName.length() && wOnline; }

}  // namespace nlink
