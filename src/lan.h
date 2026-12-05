// The home network, for script apps with the "lan" permission (proc_script.h: lan.*).
// Small on purpose: wake a computer (Wake-on-LAN), see whether a device answers,
// read a device's MAC address. Nothing that sends data of the app's choosing.
//  - wake: the "magic packet" (6 x FF, then the MAC 16 times) by UDP to the network's
//    broadcast and 255.255.255.255, ports 9 and 7, three times (UDP can get lost).
//  - up: a ping, and if it doesn't answer a knock on a TCP port (445, 3389, 22, 80);
//    a device that refuses the knock at once is on too. Only the addresses a script
//    asked about in the last 15 s are checked, one every 2 s, in the background.
//  - mac: the board's own ARP table; if the address isn't there it is pinged (the ARP
//    request comes first and is answered even behind a firewall), ask again a moment later.
// Calls from scripts never wait: the work happens in tick().
// Included by proc_script.h.
#pragma once
#include <WiFiUdp.h>
#include "ping/ping_sock.h"
#include "lwip/etharp.h"
#include "lwip/tcpip.h"

namespace lan {

static const int MAXIP = 16;
struct Probe { uint32_t ip; int8_t up; uint32_t asked; };
static std::vector<Probe> probes;
static int next = 0;

static bool parseMac(const char *s, uint8_t m[6]) {   // "aa:bb:cc:dd:ee:ff", "-" or nothing between
  char h[13];
  int n = 0;
  for (; *s; s++) {
    if (isxdigit((uint8_t)*s)) { if (n >= 12) return false; h[n++] = *s; }
    else if (!strchr(":-. ", *s)) return false;
  }
  if (n != 12) return false;
  for (int i = 0; i < 6; i++) { char b[3] = {h[i * 2], h[i * 2 + 1], 0}; m[i] = strtoul(b, nullptr, 16); }
  return (m[0] | m[1] | m[2] | m[3] | m[4] | m[5]) != 0;
}
static String macStr(const uint8_t m[6]) { char b[18]; snprintf(b, sizeof b, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]); return b; }

static IPAddress bcast() {
  if (netState == NET_STA) { IPAddress ip = WiFi.localIP(), m = WiFi.subnetMask(); return IPAddress(ip[0] | ~m[0], ip[1] | ~m[1], ip[2] | ~m[2], ip[3] | ~m[3]); }
  IPAddress ip = WiFi.softAPIP();
  return IPAddress(ip[0], ip[1], ip[2], 255);
}
static bool wake(const uint8_t mac[6]) {
  uint8_t pk[102];
  memset(pk, 0xFF, 6);
  for (int i = 0; i < 16; i++) memcpy(pk + 6 + i * 6, mac, 6);
  WiFiUDP u;
  IPAddress dst[2] = {bcast(), IPAddress(255, 255, 255, 255)};
  int sent = 0;
  for (int t = 0; t < 3; t++)
    for (auto &d : dst)
      for (uint16_t port : {9, 7}) { if (u.beginPacket(d, port)) { u.write(pk, sizeof pk); if (u.endPacket()) sent++; } }
  for (auto &p : probes) p.up = -1;   // it may change now: ask again
  return sent > 0;
}

// ---------- ping (runs in its own task; one at a time) ----------
static esp_ping_handle_t ping = nullptr;
static volatile bool pingOk = false, pingDone = true;
static int pingIdx = -1;               // the probe being pinged (-1 = a ping for mac())
static void onOk(esp_ping_handle_t, void *) { pingOk = true; }
static void onEnd(esp_ping_handle_t, void *) { pingDone = true; }
static void pingStop() { if (ping) { esp_ping_stop(ping); esp_ping_delete_session(ping); ping = nullptr; } pingDone = true; }
static bool pingStart(uint32_t ip) {
  if (ping) { esp_ping_stop(ping); esp_ping_delete_session(ping); ping = nullptr; }
  esp_ping_config_t c = ESP_PING_DEFAULT_CONFIG();
  ip_addr_set_ip4_u32(&c.target_addr, ip);
  c.count = 1;
  c.timeout_ms = 1000;
  c.task_stack_size = 2560;
  esp_ping_callbacks_t cb = {};
  cb.on_ping_success = onOk;
  cb.on_ping_end = onEnd;
  pingOk = false; pingDone = false;
  if (esp_ping_new_session(&c, &cb, &ping) != ESP_OK) { ping = nullptr; pingDone = true; return false; }
  esp_ping_start(ping);
  return true;
}
static bool knock(uint32_t ip, uint16_t port) {   // a TCP port answers, or refuses at once: it's on
  WiFiClient c;
  uint32_t t0 = millis();
  bool ok = c.connect(IPAddress(ip), port, 250);
  uint32_t dt = millis() - t0;
  c.stop();
  return ok || dt < 120;
}

static bool parseIp(const char *s, uint32_t &out) {
  ip4_addr_t a;
  if (!ip4addr_aton(s, &a) || !a.addr || a.addr == 0xFFFFFFFF) return false;
  out = a.addr;
  return true;
}
// The last answer about `ip`: 1 on, 0 no answer, -1 not known yet. Asking keeps it checked.
static int up(uint32_t ip) {
  for (auto &p : probes) if (p.ip == ip) { p.asked = millis(); return p.up; }
  if ((int)probes.size() >= MAXIP) {                 // make room: the one asked least recently
    size_t o = 0;
    for (size_t i = 1; i < probes.size(); i++) if (millis() - probes[i].asked > millis() - probes[o].asked) o = i;
    probes.erase(probes.begin() + o);
    pingIdx = -1;
  }
  probes.push_back({ip, -1, millis()});
  return -1;
}
// The MAC of `ip` from the ARP table ("" = not there yet: it gets pinged).
static String mac(uint32_t ip) {
  ip4_addr_t want;
  want.addr = ip;
  String r;
  LOCK_TCPIP_CORE();
  for (size_t i = 0; i < ARP_TABLE_SIZE; i++) {
    ip4_addr_t *a; struct netif *nf; struct eth_addr *e;
    if (etharp_get_entry(i, &a, &nf, &e) && ip4_addr_cmp(a, &want)) { r = macStr(e->addr); break; }
  }
  UNLOCK_TCPIP_CORE();
  if (!r.length() && pingDone) { pingIdx = -1; pingStart(ip); }
  return r;
}

static void tick() {
  if (!pingDone) return;
  if (pingIdx >= 0 && pingIdx < (int)probes.size()) {   // the last ping's answer (plus a knock if it didn't answer)
    Probe &p = probes[pingIdx];
    bool ok = pingOk;
    if (!ok) { static uint8_t r = 0; static const uint16_t P[] = {445, 3389, 22, 80}; ok = knock(p.ip, P[r++ % 4]); }
    p.up = ok ? 1 : 0;
  }
  pingIdx = -1;
  static uint32_t at = 0;
  if (millis() - at < 2000) return;                     // one address every 2 s
  at = millis();
  for (size_t i = 0; i < probes.size();)                 // forget what nobody asked about lately
    if (millis() - probes[i].asked > 15000) probes.erase(probes.begin() + i); else i++;
  if (probes.empty()) { pingStop(); probes.shrink_to_fit(); return; }
  int i = next++ % probes.size();
  if (pingStart(probes[i].ip)) pingIdx = i;
}
static void stop() { pingStop(); pingIdx = -1; probes.clear(); probes.shrink_to_fit(); }

}  // namespace lan
