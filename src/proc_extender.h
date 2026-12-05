// App "Wi-Fi Extender" of QuasiOS: the board joins your home Wi-Fi and gives
// it again with its own hotspot, so devices too far from the router get
// internet through the board (NAT: IPv4 forwarding + address translation in lwIP).
//
// What makes it work (and what usually breaks ESP32 repeaters):
//   - NAPT must be compiled in lwIP (CONFIG_LWIP_IPV4_NAPT=y: true on the
//     Arduino 3.x core, NOT on the old 2.x one) and enabled on the AP side
//     AFTER the hotspot is up;
//   - the hotspot's DHCP must give the devices a real DNS server (the home
//     router's, or 8.8.8.8 until we know it): by default the ESP32 offers itself,
//     and the NAS captive portal would answer every name with the board;
//   - no Wi-Fi power saving on the station side (it makes traffic crawl);
//   - the hotspot uses another subnet than the home network (192.168.4.x, or
//     192.168.5.x if the home network already is 192.168.4.x);
//   - one radio: the hotspot always follows the home Wi-Fi's channel.
// Defaults: the extended network has the board hotspot's name and password,
// so phones already connected to the board come back by themselves.
// The app does its own networking (SVC_OWNNET): no NAS hotspot, no captive portal.
// Included by main.cpp after netinfo.h.
#pragma once

namespace wx {

static String up, upPass, name, pass;     // home Wi-Fi to repeat; extended network
enum St : uint8_t { NOCONF, JOINING, UP, LOST };
static St st = NOCONF;
static IPAddress apIP(192, 168, 4, 1);
static bool natOn = false;
static uint32_t since = 0, upAt = 0;

static void loadCfg() {
  prefs.begin("ext", true);
  up = prefs.getString("up", staSsid);
  upPass = prefs.getString("upp", staPass);
  name = prefs.getString("n", apSsid);
  pass = prefs.getString("p", apPass);
  prefs.end();
  if (pass.length() && pass.length() < 8) pass = apPass;
}

static void apConfig(IPAddress dns) {
  WiFi.softAPConfig(apIP, apIP, IPAddress(255, 255, 255, 0), IPAddress(apIP[0], apIP[1], apIP[2], 2), dns);
}

// The home Wi-Fi is up: hotspot on another subnet, real DNS for the devices, NAT on.
static void onUp() {
  IPAddress me = WiFi.localIP(), dns = WiFi.dnsIP(0);
  IPAddress want = (me[0] == 192 && me[1] == 168 && me[2] == 4) ? IPAddress(192, 168, 5, 1) : IPAddress(192, 168, 4, 1);
  if ((uint32_t)dns == 0) dns = IPAddress(8, 8, 8, 8);
  apIP = want;
  apConfig(dns);                      // restarts the hotspot's DHCP with the new DNS
  natOn = WiFi.AP.enableNAPT(true);
  upAt = millis();
  Serial.printf("extender: home Wi-Fi %s ch %d, board %s, DNS %s, hotspot %s, NAT %s\n", up.c_str(), WiFi.channel(),
                me.toString().c_str(), dns.toString().c_str(), apIP.toString().c_str(), natOn ? "on" : "FAILED");
}

// ---------- screen: home <-> board, with packets going back and forth ----------
static bool full = true;
static uint32_t drawAt = 0, infoAt = 0;
static void tower(int x, int y, uint16_t c) {
  int k = K();
  gfx->fillTriangle(x - 4 * k, y + 12 * k, x + 4 * k, y + 12 * k, x, y, c);
  gfx->fillRect(x - 1, y - 2 * k, 2 + k, 3 * k, c);
  gfx->drawCircle(x, y, 5 * k, c);
}
static void draw() {
  if (!hasScreen || !screenOn) return;
  int k = K(), y = 18 * k, x0 = 16 * k, x1 = W - 16 * k;
  if (full) {
    full = false;
    gfx->fillScreen(RGB565_BLACK);
    lcdText("HOME", 2, 2, k, k, C_MID, RGB565_BLACK);
    lcdText("EXTENDER", W - 8 * 6 * k - 2, 2, k, k, C_MID, RGB565_BLACK);
    tower(x0, y, st == UP ? C_HI : C_DIM);
    tower(x1, y, C_HI);
    infoAt = 0;
  }
  // the link: dashes, a packet travelling on it when connected
  int ly = y + 6 * k, from = x0 + 9 * k, to = x1 - 9 * k;
  static int px = -1;
  if (px >= 0) gfx->fillRect(px - 2 * k, ly - 2 * k, 4 * k + 1, 4 * k + 1, RGB565_BLACK);
  for (int x = from; x < to; x += 6 * k) gfx->drawFastHLine(x, ly, 3 * k, st == UP ? C_MID : C_DIM);
  if (st == UP) {
    uint32_t t = millis() % 1600;
    px = t < 800 ? from + (to - from) * t / 800 : to - (to - from) * (t - 800) / 800;
    gfx->fillRect(px - 2 * k, ly - 2 * k, 4 * k + 1, 4 * k + 1, C_HI);
  } else px = -1;
  if (millis() - infoAt < 1000) return;
  infoAt = millis();
  int n = WiFi.softAPgetStationNum();
  String a, b = String(n) + (n == 1 ? " device" : " devices");
  if (st == NOCONF) a = "choose the home Wi-Fi";
  else if (st == UP) { a = lcdStr(up); b = String(WiFi.RSSI()) + " dBm  " + b; }
  else a = "looking for " + lcdStr(up);
  lcdLine(a, H - 22 * k, st == UP ? C_FG : C_MID);
  lcdLine(b, H - 11 * k, C_HI);
}

// ---------- phone page ----------
static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Wi-Fi Extender</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
.st b{display:block;font-size:1.05em}.st small{color:var(--mut)}.ok{color:var(--acc)}.bad{color:var(--red)}
.crow{padding:9px 0;border-bottom:1px solid var(--line)}.crow:last-child{border:0}.crow small{display:block;color:var(--mut);font-size:.8em;font-family:ui-monospace,Menlo,monospace}
.help{font-size:.85em;color:var(--mut);line-height:1.5}
</style></head>
<body style="--acc:#ff50aa"><div class="wrap">
<div class="card st" id="s1"></div><div class="card st" id="s2"></div>
<h3>Devices on the extended network</h3><div class="card" id="cl"></div>
<h3>Settings</h3><div class="card">
 <div class="field">Home Wi-Fi to extend<div style="display:flex;gap:6px"><select id="up"></select><button class="btn" onclick="scan()">Scan</button></div></div>
 <div class="field">Its password<input id="upp" type="password" placeholder="unchanged" autocomplete="off"></div>
 <div class="two"><div class="field">Extended network name<input id="n" maxlength="31"></div><div class="field">Its password (8+)<input id="p" type="password" placeholder="unchanged" autocomplete="new-password"></div></div>
 <div class="btns"><button class="btn pri" onclick="save()">Save and restart</button></div></div>
<p class="help">Speed: a few Mbit/s, fine for browsing, chat, music and HD video, not for big downloads.
Devices on the extended network reach the internet and the home devices, but the home devices can't reach them (they are behind the board, like behind a router): casting from a phone to a TV works only if both are on the same network.</p>
</div>
<script src="/os/app.js?1"></script><script>
let D=null,first=true;
const bars=v=>v>=-55?'excellent':v>=-67?'good':v>=-78?'weak':'very weak';
async function poll(){try{D=await getj('/api/ext')}catch(e){return}
 $('s1').innerHTML=`<small>HOME WI-FI</small><b>${esc(D.up||'not chosen yet')}</b>`+(D.st==2?`<span class="ok">connected</span> &middot; signal ${bars(D.r)} (${D.r} dBm) &middot; channel ${D.ch}<br><small>board on the home network: ${D.ip}</small>`:
  D.st==0?'<span class="bad">choose it below</span>':'<span class="bad">'+(D.st==1?'connecting...':'lost, trying again...')+'</span><br><small>check the password, or move the board closer to the router</small>');
 $('s2').innerHTML=`<small>EXTENDED NETWORK</small><b>${esc(D.n)}</b>${D.nat?'<span class="ok">sharing the internet</span>':'<span class="mut">no internet yet</span>'} &middot; ${D.cnt} device${D.cnt==1?'':'s'}<br><small>this page: http://${D.apip}</small>`;
 if(first){first=false;$('n').value=D.n;$('up').innerHTML=`<option value="${esc(D.up)}">${esc(D.up||'Choose a network')}</option>`}}
async function devs(){try{const d=await getj('/api/clients');const l=d.list.filter(c=>c.hot);
 $('cl').innerHTML=l.length?l.map(c=>`<div class="crow">${esc(c.n||(c.p?'Phone or tablet':'Device'))}${c.you?' <span class="ok">(this one)</span>':''}<small>${c.ip||'getting an address'} &middot; ${c.m}</small></div>`).join(''):'<span class="mut">Nobody yet</span>'}catch(e){$('cl').innerHTML='<span class="mut">Log in as master to see them</span>'}}
async function scan(){toast('Scanning...');try{const l=await getj('/api/ext/scan');$('up').innerHTML=l.map(x=>`<option${x.s==D.up?' selected':''}>${esc(x.s)}</option>`).join('')}catch(e){toast('Log in as master',1)}}
async function save(){const p=$('p').value;if(p&&p.length<8)return toast('The extended network password needs 8+ characters',1);
 if(!await dlg('Restart the extender?','<p class="mut">Afterwards join "'+esc($('n').value)+'"'+(p?' with the new password':'')+'; this page comes back by itself.</p>','Restart'))return;
 post(`/api/ext?up=${enc($('up').value)}&upp=${enc($('upp').value)}&n=${enc($('n').value)}&p=${enc(p)}`)}
window.onLogin=()=>{poll();devs()};shell('Wi-Fi Extender').then(()=>{poll();devs()});setInterval(poll,3000);setInterval(devs,8000);
</script></body></html>)HTML";
#include "gz/proc_extender.h"   // the same pages, gzip-compressed (tools/gzpages.py)

static void start() {
  loadCfg();
  // Home Wi-Fi first (up to 10 s): then the hotspot starts already on its
  // channel and on a free subnet, so nobody is thrown off a moment later
  // when the radio has to move to the home Wi-Fi's channel.
  WiFi.setSleep(false);                 // no power saving: it makes the traffic crawl
  if (up.length()) {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(up.c_str(), upPass.c_str());
    st = JOINING;
    if (hasScreen) { gfx->fillScreen(RGB565_BLACK); lcdLine("joining " + lcdStr(up), H / 2 - 4, C_FG); }
    for (uint32_t t0 = millis(); !WiFi.isConnected() && millis() - t0 < 10000;) delay(100);
  }
  WiFi.mode(WIFI_AP_STA);
  IPAddress me = WiFi.localIP();
  if (WiFi.isConnected() && me[0] == 192 && me[1] == 168 && me[2] == 4) apIP = IPAddress(192, 168, 5, 1);
  WiFi.softAP(name.c_str(), pass.length() ? pass.c_str() : nullptr, WiFi.isConnected() ? WiFi.channel() : 1, 0, 8);
  apConfig(IPAddress(8, 8, 8, 8));      // a real DNS from the start (the home router's once connected)
  if (WiFi.isConnected()) { st = UP; onUp(); }   // otherwise tick() does it when the home Wi-Fi shows up
  since = millis();

  server.on("/", [] { trackClient(); sendGz("text/html", PAGE_GZ, PAGE_GZ_LEN); });
  clientsRoute();
  server.on("/api/ext", HTTP_GET, [] {
    if (!need(P_READ)) return;
    server.send(200, "application/json", "{\"st\":" + String((int)st) + ",\"up\":\"" + jsonEsc(up) + "\",\"n\":\"" + jsonEsc(name) +
                "\",\"r\":" + String(WiFi.isConnected() ? WiFi.RSSI() : 0) + ",\"ch\":" + String(WiFi.channel()) +
                ",\"ip\":\"" + WiFi.localIP().toString() + "\",\"apip\":\"" + apIP.toString() + "\",\"nat\":" +
                (natOn && st == UP ? "1" : "0") + ",\"cnt\":" + String(WiFi.softAPgetStationNum()) + "}");
  });
  server.on("/api/ext/scan", HTTP_GET, [] {
    if (!need(P_ADMIN)) return;
    int n = WiFi.scanNetworks();
    String j = "[";
    for (int i = 0; i < n; i++) {
      String s = WiFi.SSID(i);
      if (!s.length() || s == name || j.indexOf("\"" + jsonEsc(s) + "\"") >= 0) continue;
      j += String(j.length() > 1 ? "," : "") + "{\"s\":\"" + jsonEsc(s) + "\",\"r\":" + String(WiFi.RSSI(i)) + "}";
    }
    WiFi.scanDelete();
    server.send(200, "application/json", j + "]");
  });
  server.on("/api/ext", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    String u = server.arg("up"), up2 = server.arg("upp"), n = server.arg("n"), p = server.arg("p");
    for (String *v : {&u, &up2, &p}) if (*v == "undefined" || *v == "null") *v = "";   // a page's missing field
    if (n == "undefined" || n == "null") n = "";
    if (n.length() > 31 || (n.length() == 0)) { server.send(400, "text/plain", "Extended network name: 1 to 31 characters"); return; }
    if (p.length() && (p.length() < 8 || p.length() > 63)) { server.send(400, "text/plain", "Password: 8 to 63 characters"); return; }
    prefs.begin("ext", false);
    if (u.length()) { if (u != up || up2.length()) prefs.putString("upp", up2); prefs.putString("up", u); }
    prefs.putString("n", n);
    if (p.length()) prefs.putString("p", p);
    prefs.end();
    carrySession();                       // stay logged in after the restart
    rebootAt = millis() + 1000;
    server.send(200, "text/plain", "Saved, restarting...");
  });
  full = true;
}

static void tick() {
  bool c = WiFi.isConnected();
  if (st == JOINING && c) { st = UP; onUp(); full = true; }
  else if (st == UP && !c) { st = LOST; since = millis(); full = true; Serial.println("extender: home Wi-Fi lost"); }
  else if (st == LOST && c) {
    st = UP; full = true;
    IPAddress me = WiFi.localIP();
    if (me[0] == 192 && me[1] == 168 && me[2] == apIP[2]) onUp();   // the home network moved onto our subnet
  }
  if (wifiEvt) { wifiEvt = 0; infoAt = 0; }
  if (millis() - drawAt >= 40) { drawAt = millis(); draw(); }
}
static void stop() { if (natOn) WiFi.AP.enableNAPT(false); }
static void redraw() { full = true; }

}  // namespace wx
