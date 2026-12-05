// Who is on the network: shared by the NAS settings ("Clients"), Blue Radar
// (network scan) and the Wi-Fi extender.
//   - devices on the board's hotspot: MAC, signal, IP (from the DHCP server)
//   - devices that used the NAS lately (IP, who was logged in)
//   - MAC of an IP on the home network (ARP table)
//   - device names: the DHCP server of the ESP32 doesn't keep host names, so
//     the board asks the devices themselves: NetBIOS (Windows, Samba, many
//     TVs / NAS boxes) and a reverse mDNS query (Apple, Linux, ESP boards).
//     Android phones often answer neither: they stay "unknown".
//   - ARP sweep of the home subnet (Blue Radar), a few addresses at a time
// Included by main.cpp after app_common.h.
#pragma once
#include <esp_wifi.h>
#include <esp_netif.h>
#include <WiFiUdp.h>
#include "lwip/etharp.h"
#include "lwip/tcpip.h"
#include <esp_netif_net_stack.h>

static String macStr(const uint8_t *m) {
  char b[18];
  snprintf(b, sizeof b, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
  return b;
}
// Locally administered MAC: phones and tablets make up one per network ("private address").
static bool macPrivate(const uint8_t *m) { return m[0] & 2; }

// ---------- names ----------
struct NameEntry { uint32_t ip; char name[28]; };
static NameEntry nameCache[16];
static int nameNext = 0;
static const char *cachedName(uint32_t ip) {
  for (auto &e : nameCache) if (e.ip == ip && e.name[0]) return e.name;
  return "";
}
static void putName(uint32_t ip, const char *n) {
  if (!n[0]) return;
  for (auto &e : nameCache) if (e.ip == ip) { strlcpy(e.name, n, sizeof e.name); return; }
  nameCache[nameNext].ip = ip;
  strlcpy(nameCache[nameNext].name, n, sizeof nameCache[0].name);
  nameNext = (nameNext + 1) % 16;
}

// Reads a DNS name at `pos` (with compression pointers); returns its first label in `first`.
static bool dnsName(const uint8_t *b, int len, int &pos, char *first, int firstLen) {
  int p = pos, jumps = 0;
  bool jumped = false;
  first[0] = 0;
  while (p < len) {
    uint8_t l = b[p];
    if (l == 0) { if (!jumped) pos = p + 1; return true; }
    if ((l & 0xC0) == 0xC0) {
      if (p + 1 >= len || ++jumps > 8) return false;
      if (!jumped) pos = p + 2;
      jumped = true;
      p = ((l & 0x3F) << 8) | b[p + 1];
      continue;
    }
    if (p + 1 + l > len) return false;
    if (!first[0]) { int n = min((int)l, firstLen - 1); memcpy(first, b + p + 1, n); first[n] = 0; }
    p += 1 + l;
  }
  return false;
}

static void parseNbstat(const uint8_t *b, int len, uint32_t ip) {
  if (len < 57) return;
  int n = b[56];
  for (int k = 0; k < n && 57 + 18 * k + 18 <= len; k++) {
    const uint8_t *e = b + 57 + 18 * k;
    uint16_t flags = (e[16] << 8) | e[17];
    if (e[15] != 0x00 || (flags & 0x8000)) continue;   // the computer's own name, not a group
    char nm[16];
    memcpy(nm, e, 15);
    nm[15] = 0;
    for (int i = 14; i >= 0 && nm[i] == ' '; i--) nm[i] = 0;
    putName(ip, nm);
    return;
  }
}

static void parseMdns(const uint8_t *b, int len, uint32_t ip) {
  if (len < 12) return;
  int qd = (b[4] << 8) | b[5], an = (b[6] << 8) | b[7], pos = 12;
  char tmp[28];
  for (int i = 0; i < qd; i++) { if (!dnsName(b, len, pos, tmp, sizeof tmp)) return; pos += 4; }
  for (int i = 0; i < an && pos + 10 <= len; i++) {
    if (!dnsName(b, len, pos, tmp, sizeof tmp) || pos + 10 > len) return;
    uint16_t type = (b[pos] << 8) | b[pos + 1], rdl = (b[pos + 8] << 8) | b[pos + 9];
    pos += 10;
    if (type == 12) {                                   // PTR: "<name>.local"
      int p = pos;
      if (dnsName(b, len, p, tmp, sizeof tmp) && tmp[0]) { putName(ip, tmp); return; }
    }
    pos += rdl;
  }
}

// Asks each address for its name (NetBIOS + reverse mDNS) and waits up to `ms` for the answers.
static void probeNames(const std::vector<uint32_t> &ips, uint32_t ms) {
  if (ips.empty()) return;
  WiFiUDP u;
  if (!u.begin(50137)) return;
  static const uint8_t nb[] = {0x4E, 0x42, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0x20, 'C', 'K',
                               'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A',
                               'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 'A', 0, 0, 0x21, 0, 1};
  for (uint32_t ip : ips) {
    IPAddress a(ip);
    u.beginPacket(a, 137); u.write(nb, sizeof nb); u.endPacket();
    // reverse lookup "d.c.b.a.in-addr.arpa" PTR, sent straight to the device's mDNS port
    uint8_t q[64];
    int n = 0;
    q[n++] = 0x12; q[n++] = 0x34; q[n++] = 0; q[n++] = 0; q[n++] = 0; q[n++] = 1;
    for (int i = 0; i < 6; i++) q[n++] = 0;
    for (int i = 3; i >= 0; i--) { char t[4]; int l = snprintf(t, sizeof t, "%d", a[i]); q[n++] = l; memcpy(q + n, t, l); n += l; }
    q[n++] = 7; memcpy(q + n, "in-addr", 7); n += 7;
    q[n++] = 4; memcpy(q + n, "arpa", 4); n += 4;
    q[n++] = 0; q[n++] = 0; q[n++] = 12; q[n++] = 0x80; q[n++] = 1;   // PTR, IN, unicast answer please
    u.beginPacket(a, 5353); u.write(q, n); u.endPacket();
    delay(2);
  }
  uint8_t buf[512];
  for (uint32_t t0 = millis(); millis() - t0 < ms;) {
    int len = u.parsePacket();
    if (len <= 0) { delay(10); continue; }
    uint32_t from = (uint32_t)u.remoteIP();
    uint16_t port = u.remotePort();
    len = u.read(buf, sizeof buf);
    if (port == 137) parseNbstat(buf, len, from);
    else if (port == 5353) parseMdns(buf, len, from);
  }
  u.stop();
}

// ---------- ARP ----------
static struct netif *staNetif() { return (struct netif *)esp_netif_get_netif_impl(WiFi.STA.netif()); }

static bool arpMac(uint32_t ip, uint8_t *mac) {
  struct netif *n = staNetif();
  if (!n) return false;
  ip4_addr_t a, *ipr;
  a.addr = ip;
  struct eth_addr *e;
  LOCK_TCPIP_CORE();
  ssize_t i = etharp_find_addr(n, &a, &e, (const ip4_addr_t **)&ipr);
  if (i >= 0) memcpy(mac, e->addr, 6);
  UNLOCK_TCPIP_CORE();
  return i >= 0;
}

// ---------- the list ----------
struct NetClient { uint32_t ip; uint8_t mac[6]; int8_t rssi; bool hot, hasMac; int32_t ago; String user; };

static void listClients(std::vector<NetClient> &out) {
  out.clear();
  // on the hotspot
  if (WiFi.getMode() & WIFI_MODE_AP) {
    wifi_sta_list_t sl;
    if (esp_wifi_ap_get_sta_list(&sl) == ESP_OK && sl.num > 0) {
      esp_netif_pair_mac_ip_t pairs[ESP_WIFI_MAX_CONN_NUM];
      for (int i = 0; i < sl.num; i++) memcpy(pairs[i].mac, sl.sta[i].mac, 6), pairs[i].ip.addr = 0;
      esp_netif_dhcps_get_clients_by_mac(WiFi.AP.netif(), sl.num, pairs);
      for (int i = 0; i < sl.num; i++) {
        NetClient c{pairs[i].ip.addr, {}, (int8_t)sl.sta[i].rssi, true, true, -1, ""};
        memcpy(c.mac, sl.sta[i].mac, 6);
        out.push_back(c);
      }
    }
  }
  // used the NAS (web page / network drive) in the last 10 minutes
  for (auto &s : seenClients) {
    if (!s.at || millis() - s.at > 600000) continue;
    NetClient *c = nullptr;
    for (auto &x : out) if (x.ip == s.ip) c = &x;
    if (!c) {
      out.push_back(NetClient{s.ip, {}, 0, false, false, -1, ""});
      c = &out.back();
      c->hasMac = arpMac(s.ip, c->mac);
    }
    c->ago = (millis() - s.at) / 1000;
    c->user = s.user;
  }
}

static String clientsJson(bool names) {
  std::vector<NetClient> l;
  listClients(l);
  if (names) {
    std::vector<uint32_t> ips;
    for (auto &c : l) if (c.ip) ips.push_back(c.ip);
    probeNames(ips, 1200);
  }
  uint32_t you = (uint32_t)server.client().remoteIP();
  String j = "{\"mode\":\"" + String(WiFi.isConnected() ? (WiFi.getMode() & WIFI_MODE_AP ? "both" : "sta") : "ap") +
             "\",\"me\":\"" + (WiFi.isConnected() ? WiFi.localIP() : WiFi.softAPIP()).toString() + "\",\"list\":[";
  for (size_t i = 0; i < l.size(); i++) {
    NetClient &c = l[i];
    j += String(i ? "," : "") + "{\"ip\":\"" + (c.ip ? IPAddress(c.ip).toString() : String("")) + "\",\"m\":\"" +
         (c.hasMac ? macStr(c.mac) : String("")) + "\",\"p\":" + (c.hasMac && macPrivate(c.mac) ? "1" : "0") +
         ",\"r\":" + String(c.rssi) + ",\"hot\":" + (c.hot ? "1" : "0") + ",\"you\":" + (c.ip == you ? "1" : "0") + ",\"ago\":" + String(c.ago) +
         ",\"u\":\"" + jsonEsc(c.user) + "\",\"n\":\"" + jsonEsc(cachedName(c.ip)) + "\"}";
  }
  return j + "]}";
}

static void clientsRoute() {
  server.on("/api/clients", HTTP_GET, [] {
    if (!need(P_ADMIN)) return;
    server.send(200, "application/json", clientsJson(server.arg("names") == "1"));
  });
}
