// Process (app) "Blue Radar" of QuasiOS: scans Bluetooth LE devices and Wi-Fi networks nearby and
// shows them with signal bars (and an estimated distance for Bluetooth: the
// signal strength tells how far, not in which direction). Results go to the
// web page and to the CSV files; the LCD only shows a sweep animation.
//
// One antenna: Bluetooth and Wi-Fi never scan at the same time. The app runs a
// cycle of short sweeps: Bluetooth, Bluetooth, Wi-Fi, ... with a pause after
// each one, so the phone connected to the board keeps working. The Wi-Fi sweep
// stays ~120 ms on each channel, short enough not to drop the hotspot's clients.
//
// Logs (CSV, on the microSD in /.sys/apps/blueradar/): every new device or network,
// or one coming back after a while, is written to bluetooth.csv / wifi.csv.
// Lines are buffered in RAM and written every 30 seconds, so the card isn't
// touched at every detection. Each file rotates at 512 KB (*_prev.csv kept).
// RAM: the lists live on the heap only while the app runs.
// Included by main.cpp after kernel.h.
#pragma once
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>

namespace br {

// ---------- data ----------
constexpr int MAXB = 40, MAXW = 40;
struct BtDev { char mac[18]; char name[32]; int rssi; uint32_t lastSeen; };
struct WifiNet { char bssid[18]; char ssid[33]; int rssi; uint8_t ch, enc; uint32_t lastSeen; };
static BtDev *bt = nullptr;     // MAXB entries, allocated by start()
static WifiNet *wf = nullptr;   // MAXW entries
static int nb = 0, nw = 0;

static const uint32_t BT_GONE_MS = 60000, WIFI_GONE_MS = 120000;   // drop from the list
static const uint32_t REAPPEAR_MS = 60000;                          // back after this: log again
static const uint32_t FLUSH_MS = 30000;
static const size_t ROTATE_BYTES = 512 * 1024;

static float distOf(int rssi) { return powf(10.0f, (-59.0f - rssi) / 22.0f); }

// ---------- CSV logs, buffered ----------
struct Log {
  const char *file, *prev, *header;
  String path, prevPath, pending;
  uint32_t lines = 0;
};
static Log logBt = {"bluetooth.csv", "bluetooth_prev.csv", "Time,Uptime_s,Name,MAC,RSSI_dBm,Est_Distance_m\n"};
static Log logWf = {"wifi.csv", "wifi_prev.csv", "Time,Uptime_s,SSID,BSSID,Channel,Security,RSSI_dBm\n"};
static Log logLan = {"network.csv", "network_prev.csv", "Time,Uptime_s,IP,MAC,Name\n"};

static void flush(Log &l) {
  if (!appCanSave() || !l.pending.length()) return;
  fs::FS &f = appFS();
  File x = f.open(l.path, "r");
  size_t sz = x ? x.size() : 0;
  if (x) x.close();
  if (sz >= ROTATE_BYTES) {
    f.remove(l.prevPath);
    f.rename(l.path, l.prevPath);
  }
  bool fresh = !f.exists(l.path);
  File o = f.open(l.path, FILE_APPEND);
  if (!o) return;
  if (fresh) o.print(l.header);
  o.print(l.pending);
  o.close();
  l.pending = "";
}
static void flushAll() { flush(logBt); flush(logWf); flush(logLan); }

static String csvClean(const char *s) {
  String o;
  for (; *s && o.length() < 32; s++) o += (*s == ',' || *s == '"' || *s == '\n' || *s == '\r') ? ' ' : *s;
  if (o.length() && strchr("=+-@\t", o[0])) o = "'" + o;   // a nearby device named "=..." must not be a formula in Excel
  return o;
}
static String timeNow() {
  char when[24] = "";
  struct tm tmv;
  if (getLocalTime(&tmv, 0) && tmv.tm_year > 120) strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", &tmv);
  return when;
}
static void addLine(Log &l, const String &line) {
  if (!appCanSave()) return;   // nowhere to save: don't let them pile up in RAM
  l.pending += timeNow() + "," + String(millis() / 1000) + "," + line + "\n";
  l.lines++;
  if (l.pending.length() > 4096) flush(l);
}

static const char *encName(uint8_t e) {
  switch (e) {
    case WIFI_AUTH_OPEN: return "open";
    case WIFI_AUTH_WEP: return "WEP";
    case WIFI_AUTH_WPA_PSK: return "WPA";
    case WIFI_AUTH_WPA2_PSK: return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK: return "WPA/WPA2";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2-Ent";
    case WIFI_AUTH_WPA3_PSK: return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/WPA3";
    default: return "other";
  }
}

// ---------- lists ----------
static void upsertBt(const char *mac, const char *name, int rssi) {
  uint32_t now = millis();
  bool named = name[0] != 0;
  for (int i = 0; i < nb; i++) {
    if (strcmp(bt[i].mac, mac)) continue;
    if (now - bt[i].lastSeen > REAPPEAR_MS)
      addLine(logBt, csvClean(named ? name : bt[i].name) + "," + mac + "," + rssi + "," + String(distOf(rssi), 1));
    bt[i].rssi = rssi;
    bt[i].lastSeen = now;
    if (named) strlcpy(bt[i].name, name, sizeof bt[i].name);
    return;
  }
  addLine(logBt, csvClean(named ? name : "Unknown") + "," + mac + "," + rssi + "," + String(distOf(rssi), 1));
  int slot = nb;
  if (nb < MAXB) nb++;
  else {                                           // full: replace the weakest if this one is stronger
    slot = 0;
    for (int i = 1; i < MAXB; i++) if (bt[i].rssi < bt[slot].rssi) slot = i;
    if (rssi <= bt[slot].rssi) return;
  }
  strlcpy(bt[slot].mac, mac, sizeof bt[slot].mac);
  strlcpy(bt[slot].name, named ? name : "Unknown", sizeof bt[slot].name);
  bt[slot].rssi = rssi;
  bt[slot].lastSeen = now;
}

static void upsertWifi(const char *bssid, const char *ssid, int rssi, uint8_t ch, uint8_t enc) {
  uint32_t now = millis();
  const char *shown = ssid[0] ? ssid : "(hidden)";
  for (int i = 0; i < nw; i++) {
    if (strcmp(wf[i].bssid, bssid)) continue;
    if (now - wf[i].lastSeen > REAPPEAR_MS)
      addLine(logWf, csvClean(shown) + "," + bssid + "," + ch + "," + encName(enc) + "," + rssi);
    wf[i].rssi = rssi; wf[i].ch = ch; wf[i].enc = enc; wf[i].lastSeen = now;
    return;
  }
  addLine(logWf, csvClean(shown) + "," + bssid + "," + ch + "," + encName(enc) + "," + rssi);
  int slot = nw;
  if (nw < MAXW) nw++;
  else {
    slot = 0;
    for (int i = 1; i < MAXW; i++) if (wf[i].rssi < wf[slot].rssi) slot = i;
    if (rssi <= wf[slot].rssi) return;
  }
  strlcpy(wf[slot].bssid, bssid, sizeof wf[slot].bssid);
  strlcpy(wf[slot].ssid, shown, sizeof wf[slot].ssid);
  wf[slot].rssi = rssi; wf[slot].ch = ch; wf[slot].enc = enc; wf[slot].lastSeen = now;
}

static void cleanup() {
  uint32_t now = millis();
  for (int i = 0; i < nb;) { if (now - bt[i].lastSeen > BT_GONE_MS) bt[i] = bt[--nb]; else i++; }
  for (int i = 0; i < nw;) { if (now - wf[i].lastSeen > WIFI_GONE_MS) wf[i] = wf[--nw]; else i++; }
}

// ---------- devices on the home network (only when the board is on it) ----------
// ARP sweep of the board's /24: 8 addresses at a time (lwIP keeps only 10 ARP
// entries), the answers are read from the ARP table after 350 ms; ~11 s for
// 254 addresses. Then each device is asked its name (netinfo.h). Every device
// on the network has to answer ARP, so nobody is missed (unlike ping).
struct LanDev { uint32_t ip; uint8_t mac[6]; };
static const int MAXL = 64;
static LanDev *lan = nullptr;
static int nl = 0;
enum LanState : uint8_t { LAN_IDLE, LAN_SCAN, LAN_DONE };
static LanState lanSt = LAN_IDLE;
static int lanNext = 1;                 // next host number (1..254)
static uint32_t lanAt = 0, lanBase = 0, lanWhen = 0;

static void addLan(uint32_t ip, const uint8_t *mac) {
  for (int i = 0; i < nl; i++) if (lan[i].ip == ip) { memcpy(lan[i].mac, mac, 6); return; }
  if (nl >= MAXL) return;
  lan[nl].ip = ip;
  memcpy(lan[nl].mac, mac, 6);
  nl++;
}
static void lanCollect() {
  struct netif *n = staNetif();
  LOCK_TCPIP_CORE();
  for (size_t i = 0; i < ARP_TABLE_SIZE; i++) {
    ip4_addr_t *ip;
    struct netif *nf;
    struct eth_addr *e;
    if (etharp_get_entry(i, &ip, &nf, &e) && nf == n) addLan(ip->addr, e->addr);
  }
  UNLOCK_TCPIP_CORE();
}
static void lanStart() {
  if (!lan || !WiFi.isConnected() || lanSt == LAN_SCAN) return;
  nl = 0;
  lanBase = lwip_ntohl((uint32_t)WiFi.localIP()) & 0xFFFFFF00;   // scans the board's /24
  lanNext = 1;
  lanAt = millis();
  lanSt = LAN_SCAN;
  uint8_t me[6];
  WiFi.macAddress(me);
  addLan((uint32_t)WiFi.localIP(), me);
}
static void lanTick() {
  if (lanSt != LAN_SCAN || (int32_t)(millis() - lanAt) < 0) return;
  if (!WiFi.isConnected()) { lanSt = LAN_IDLE; return; }
  lanCollect();
  if (lanNext <= 254) {
    struct netif *n = staNetif();
    LOCK_TCPIP_CORE();
    for (int k = 0; k < 8 && lanNext <= 254; k++, lanNext++) {
      ip4_addr_t a;
      a.addr = lwip_htonl(lanBase | lanNext);
      if (a.addr != (uint32_t)WiFi.localIP()) etharp_request(n, &a);
    }
    UNLOCK_TCPIP_CORE();
    lanAt = millis() + 350;
    return;
  }
  // all asked: names, then the log
  std::vector<uint32_t> ips;
  for (int i = 0; i < nl; i++) ips.push_back(lan[i].ip);
  probeNames(ips, 1500);
  for (int i = 0; i < nl; i++)
    addLine(logLan, IPAddress(lan[i].ip).toString() + "," + macStr(lan[i].mac) + "," + csvClean(cachedName(lan[i].ip)));
  lanSt = LAN_DONE;
  lanWhen = millis();
  Serial.printf("radar: network scan, %d devices\n", nl);
}

// ---------- scan scheduler: one radio, one sweep at a time ----------
enum Phase { IDLE, BT_SWEEP, WIFI_SWEEP };
static Phase phase = IDLE;
static BLEScan *scan = nullptr;
static volatile bool btDone = false;
static uint32_t nextSweepAt = 0, sweeps = 0;
static const int BT_SWEEP_SEC = 2;
static const uint32_t PAUSE_MS = 3000;          // radio free for the hotspot between sweeps
static const int WIFI_EVERY = 3;                // 1 sweep out of 3 is Wi-Fi (~every 15 s)

static void onBtDone(BLEScanResults) { btDone = true; }   // runs in the Bluetooth task

static void startSweep() {
  sweeps++;
  if (sweeps % WIFI_EVERY == 0) {
    // passive=false, 120 ms per channel, hidden networks too
    if (WiFi.scanNetworks(true, true, false, 120) == WIFI_SCAN_FAILED) { nextSweepAt = millis() + 2000; return; }
    phase = WIFI_SWEEP;
  } else {
    if (!scan->start(BT_SWEEP_SEC, onBtDone, false)) { nextSweepAt = millis() + 2000; return; }
    phase = BT_SWEEP;
  }
}

static void sweepTick() {
  uint32_t now = millis();
  if (phase == IDLE && lanSt == LAN_SCAN) return;   // radio sweeps wait: they would disturb the home network scan
  if (phase == IDLE && (int32_t)(now - nextSweepAt) >= 0) startSweep();
  if (phase == BT_SWEEP && btDone) {
    btDone = false;
    BLEScanResults *res = scan->getResults();
    int cnt = res ? res->getCount() : 0;
    for (int i = 0; i < cnt; i++) {
      BLEAdvertisedDevice d = res->getDevice(i);
      upsertBt(d.getAddress().toString().c_str(), d.haveName() ? d.getName().c_str() : "", d.getRSSI());
    }
    scan->clearResults();
    phase = IDLE;
  } else if (phase == WIFI_SWEEP) {
    int16_t r = WiFi.scanComplete();
    if (r == WIFI_SCAN_RUNNING) return;
    for (int i = 0; i < r; i++)
      upsertWifi(WiFi.BSSIDstr(i).c_str(), WiFi.SSID(i).c_str(), WiFi.RSSI(i), WiFi.channel(i), WiFi.encryptionType(i));
    WiFi.scanDelete();
    phase = IDLE;
  } else {
    return;
  }
  cleanup();
  nextSweepAt = millis() + PAUSE_MS;
  Serial.printf("radar: sweep %lu  bluetooth %d  wifi %d  heap %lu\n", (unsigned long)sweeps, nb, nw, (unsigned long)ESP.getFreeHeap());
}

// ---------- LCD: just an animation ----------
// The results are for the web page and the CSV files; the little screen only
// shows a sonar sweep (a half radar at the bottom edge) so you can see it's working.
static bool lcdClear = true;
static void drawLcd() {
  if (!hasScreen || !screenOn) return;
  static float ang = 3.1416f;
  static float dir = 1;
  static int lx[3], ly[3];   // the last 3 sweep lines: bright, mid, dim
  int cx = W / 2, cy = H - 2, r = min(W / 2 - 2, H - 4);
  if (lcdClear) {
    lcdClear = false;
    gfx->fillScreen(RGB565_BLACK);
    for (int i = 0; i < 3; i++) { lx[i] = cx; ly[i] = cy; }
  }
  // the oldest line goes away, the others fade one step
  gfx->drawLine(cx, cy, lx[2], ly[2], RGB565_BLACK);
  gfx->drawLine(cx, cy, lx[1], ly[1], C_DIM);
  gfx->drawLine(cx, cy, lx[0], ly[0], C_MID);
  lx[2] = lx[1]; ly[2] = ly[1];
  lx[1] = lx[0]; ly[1] = ly[0];
  ang += 0.14f * dir;                        // back and forth over the half circle
  if (ang > 6.2832f) { ang = 6.2832f; dir = -1; }
  if (ang < 3.1416f) { ang = 3.1416f; dir = 1; }
  lx[0] = cx + (int)(cosf(ang) * (r - 1));
  ly[0] = cy + (int)(sinf(ang) * (r - 1));
  static uint8_t frame = 0;
  if (++frame % 3 == 0) {                    // rings: only now and then (pixel by pixel = slow)
    for (int i = 1; i <= 3; i++) gfx->drawCircle(cx, cy, r * i / 3, i == 3 ? C_MID : C_DIM);
    gfx->drawFastHLine(cx - r, cy, 2 * r + 1, C_MID);
  }
  gfx->drawLine(cx, cy, lx[0], ly[0], C_HI);
  gfx->fillCircle(cx, cy, 2, C_HI);
}

// ---------- phone page ----------
static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><meta name="theme-color" content="#040911"><title>Blue Radar</title><style>
*{box-sizing:border-box}body{background:#040911;color:#00d4ff;font-family:ui-monospace,Menlo,monospace;margin:0;padding:16px 14px 40px;display:flex;flex-direction:column;align-items:center;text-shadow:0 0 4px #00d4ff59}
.top{width:100%;max-width:600px;display:flex;align-items:center;gap:8px;margin-bottom:8px}.top span{flex:1;font-size:.8em;color:#2b7a9e}
h1{margin:4px 0 12px;font-size:1.9em;letter-spacing:3px;color:#00e5ff;text-shadow:0 0 10px #00d4ff,0 0 22px #00d4ff99}
.toolbar{display:flex;flex-wrap:wrap;justify-content:center;gap:10px;margin-bottom:8px}
#status{font-size:.85em;color:#66e0ff;background:#061220;padding:7px 14px;border-radius:4px;border:1px solid #00aaff;box-shadow:0 0 12px #00aaff40,inset 0 0 8px #00aaff26}
.btn{background:#06182c;color:#00e5ff;border:1px solid #00aaff;padding:7px 12px;font:inherit;font-size:.8em;cursor:pointer;text-decoration:none;border-radius:4px;box-shadow:0 0 10px #00aaff40}
.btn:hover,.btn.on{background:#00aaff;color:#040911}.btn.x{border-color:#ff5a7a;color:#ff8aa0;box-shadow:none}.btn.x:hover{background:#ff5a7a;color:#040911}
.tabs{display:flex;gap:8px;width:100%;max-width:600px;margin:6px 0 12px}.tabs .btn{flex:1;font-size:.9em;padding:10px}
.note{font-size:.75em;color:#2b7a9e;margin-bottom:12px;text-align:center}
.grid{width:100%;max-width:600px;display:flex;flex-direction:column;gap:10px}
.card{background:#050e1a;border:1px solid #0d3b66;border-radius:4px;padding:12px 16px;display:flex;justify-content:space-between;align-items:center;box-shadow:0 0 12px #00b4ff26,inset 0 0 10px #008cff14}
.card.near{border-color:#00d4ff;box-shadow:0 0 16px #00d4ff59,inset 0 0 12px #00d4ff1f}
.info{display:flex;flex-direction:column;gap:4px;overflow:hidden;padding-right:10px}
.nm{font-weight:bold;font-size:1.05em;color:#80ebff;text-shadow:0 0 6px #00d4ff99;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.mac{font-size:.8em;color:#2b7a9e;text-shadow:none}.sig{display:flex;align-items:center;gap:16px;flex-shrink:0}
.meta{text-align:right;font-size:.85em;color:#4db8d9}.dist{font-weight:bold;color:#00e5ff;text-shadow:0 0 8px #00e5ffb3}
.bars{display:flex;align-items:flex-end;gap:4px;height:30px}.bar{width:6px;background:#0a2239;border:1px solid #10375c;border-radius:1px}
.bar:nth-child(1){height:24%}.bar:nth-child(2){height:42%}.bar:nth-child(3){height:60%}.bar:nth-child(4){height:80%}.bar:nth-child(5){height:100%}
.bar.on{background:#00b8ff;border-color:#66e0ff;box-shadow:0 0 8px #00b8ff,0 0 14px #00b8ff99}.bar.on.hot{background:#0ff;border-color:#fff;box-shadow:0 0 10px #0ff,0 0 18px #00d4ff}
.empty{text-align:center;color:#2b7a9e;padding:25px;font-size:.9em;border:1px dashed #0d3b66}
#ov{position:fixed;inset:0;background:#000;overflow:hidden;z-index:9}
#ov .mq{position:absolute;left:0;top:42%;white-space:nowrap;font-size:3em;font-weight:700;color:#00ff41;text-shadow:none;animation:mq 2.2s linear infinite}
#ov p{position:absolute;width:100%;text-align:center;top:60%;color:#5f9a6c;text-shadow:none}@keyframes mq{from{transform:translateX(100vw)}to{transform:translateX(-100%)}}
.howto{width:100%;max-width:600px;margin-top:14px;font-size:.8em;color:#4db8d9;border:1px dashed #0d3b66;border-radius:4px;padding:12px 16px;line-height:1.6;text-shadow:none}
.howto b{color:#80ebff}.howto ol{margin:6px 0;padding-left:20px}.tag{color:#00e5ff}
.hide{display:none!important}
</style></head><body>
<div class="top"><span id="who">QuasiPC app</span><button class="btn hide" id="loginbtn" onclick="login()">LOG IN</button>
<button class="btn x hide" id="closebtn" onclick="closeApp()" style="background:#ff5a7a;color:#040911;font-weight:700;font-size:1em;padding:13px 18px;border-radius:12px"><span style="font-size:1.3em">&#10005;</span> CLOSE APP</button></div>
<h1>BLUE RADAR</h1>
<div class="toolbar"><div id="status">SYSTEM ONLINE // INITIALIZING SCAN...</div></div>
<div class="tabs"><button class="btn on" id="tb0" onclick="tab(0)">BLUETOOTH</button><button class="btn" id="tb1" onclick="tab(1)">WI-FI</button><button class="btn hide" id="tb2" onclick="tab(2)">NETWORK</button></div>
<div class="toolbar"><a class="btn" id="dl">DOWNLOAD CSV</a><button class="btn hide" id="clearbtn" onclick="clearLog()">CLEAR LOGS</button></div>
<div class="note" id="note"></div>
<div class="grid" id="list"><div class="empty">SCANNING FREQUENCY 2.4 GHZ...</div></div>
<div id="ov" class="hide"><div class="mq">QuasiOS</div><p id="ovp">Closing Blue Radar... the board restarts, this page comes back by itself</p></div>
<script src="/os/tap.js"></script>
<script>
const $=id=>document.getElementById(id),esc=s=>String(s).replace(/[&<>"']/g,c=>'&#'+c.charCodeAt(0)+';');
const bars=r=>r>=-55?5:r>=-65?4:r>=-75?3:r>=-85?2:1;
let TAB=0,D=null;
function tab(t){TAB=t;for(let i=0;i<3;i++)$('tb'+i).classList.toggle('on',i==t);render()}
const ipn=s=>s.split('.').reduce((a,b)=>a*256+ +b,0);
function renderLan(){const L=D.lan;
 $('note').textContent=D.save?`DEVICES ON YOUR HOME NETWORK -> ${D.store} ${D.dir}/network.csv`:'DEVICES ON YOUR HOME NETWORK';
 let h=`<div class="toolbar"><button class="btn" onclick="lanScan()"${L.st==1?' disabled':''}>${L.st==1?'SCANNING... '+L.pct+'%':'SCAN NETWORK'}</button></div>`;
 h+=L.list.slice().sort((a,b)=>ipn(a.ip)-ipn(b.ip)).map(x=>{const tag=x.ip==L.gw?'ROUTER / MODEM':x.ip==L.me?'THIS BOARD':x.p?'PRIVATE MAC: PHONE / TABLET':'';
  return `<div class="card"><div class="info"><div class="nm">${esc(x.n||tag||'UNKNOWN DEVICE')}</div><div class="mac">${x.ip} &middot; ${x.m}${x.n&&tag?' &middot; <span class="tag">'+tag+'</span>':''}</div></div></div>`}).join('')||
  `<div class="empty">${L.st==1?'SCANNING THE NETWORK...':'PRESS SCAN NETWORK (ABOUT 15 SECONDS)'}</div>`;
 h+=`<div class="howto"><b>HOW TO KNOW WHO THEY ARE</b><ol><li>Open your modem's page: <b>http://${esc(L.gw)}</b> (user and password are usually on its sticker).</li>
 <li>Look for <b>Connected devices</b>, <b>DHCP clients</b>, <b>Attached devices</b> or <b>Network map</b>: every device has a name and a MAC there.</li>
 <li>Match the MAC with the list above.</li><li>Phones and tablets use a made-up (private) MAC for each network: on the phone, open the Wi-Fi settings of this network to see the one it uses.</li>
 <li>Still a mystery? Switch that device's Wi-Fi off and scan again: the one that disappears is it.</li></ol>Names come from the devices themselves: computers and Apple devices answer, Android phones often don't.</div>`;
 $('list').innerHTML=h}
async function lanScan(){const r=await fetch('/api/lan/scan',{method:'POST'});if(!r.ok)alert(await r.text());update()}
async function me(){const m=await(await fetch('/os/me')).json();
 $('closebtn').classList.toggle('hide',!m.admin);$('clearbtn').classList.toggle('hide',!m.admin);$('loginbtn').classList.toggle('hide',m.admin);
 $('who').textContent=m.admin?(m.u?'master: '+m.u:'QuasiPC app'):'only the master can close the app'}
async function login(){const n=prompt('Name');if(!n)return;const p=prompt('Password');if(p==null)return;
 const r=await fetch(`/os/login?n=${encodeURIComponent(n)}&pw=${encodeURIComponent(p)}`,{method:'POST'});alert(await r.text());me()}
function sigHtml(r,top){const lv=bars(r);let b='';for(let i=1;i<=5;i++)b+=`<div class="bar${i<=lv?(lv>=4?' on hot':' on'):''}"></div>`;
 return `<div class="sig"><div class="meta">${top}<div>${r} dBm</div></div><div class="bars">${b}</div></div>`}
function render(){if(!D)return;
 $('tb2').classList.toggle('hide',!D.lanok);if(TAB==2&&!D.lanok)TAB=0;$('tb2').textContent='NETWORK ('+D.lan.list.length+')';
 if(TAB==2){$('dl').href='/network.csv';return renderLan()}
 const l=(TAB?D.wifi:D.bt).slice().sort((a,b)=>b.r-a.r);
 $('tb0').textContent='BLUETOOTH ('+D.bt.length+')';$('tb1').textContent='WI-FI ('+D.wifi.length+')';
 $('dl').href=TAB?'/wifi.csv':'/bluetooth.csv';
 $('note').textContent=D.save?`LOGGED ${TAB?D.lw:D.lb} EVENTS -> ${D.store} ${D.dir}/${TAB?'wifi':'bluetooth'}.csv`:'NO STORAGE: LOG NOT SAVED';
 if(!l.length){$('list').innerHTML=`<div class="empty">${TAB?'NO NETWORKS DETECTED YET...':'NO TARGETS DETECTED IN RANGE...'}</div>`;return}
 $('list').innerHTML=l.map(x=>`<div class="card${bars(x.r)>=4?' near':''}"><div class="info"><div class="nm">${esc(TAB?x.s:x.n)}</div>
  <div class="mac">${TAB?esc(x.b)+' &middot; CH '+esc(x.c)+' &middot; '+esc(x.e):esc(x.m)}</div></div>`+
  sigHtml(x.r,TAB?'':`<div class="dist">~${Math.pow(10,(-59-x.r)/22).toFixed(1)} m</div>`)+'</div>').join('')}
async function update(){try{const r=await fetch('/data');
 if(r.status==401||r.status==403){$('status').textContent='LOG IN TO SEE THE RESULTS';return}
 D=await r.json();
 $('status').textContent=(D.phase?'SWEEPING '+(D.phase==1?'BLUETOOTH':'WI-FI'):'NEXT SWEEP: '+D.next+'s')+'  |  BT '+D.bt.length+'  WIFI '+D.wifi.length;render()
 }catch(e){$('status').textContent='SYNCING WITH RADAR...'}}
async function clearLog(){if(!confirm('Delete the saved Bluetooth and Wi-Fi logs?'))return;const r=await fetch('/api/app/clear',{method:'POST'});alert(await r.text())}
// After a restart the phone may join another known Wi-Fi instead of the board's: say how to come back.
function backHint(m){return m.sta?'Not back yet? Check that this phone is on the same Wi-Fi as the board, then reload this page.':
 'Not back yet? The phone may have joined another Wi-Fi. Open its Wi-Fi settings, connect to \u201c'+(m.ap||'QuasiPC')+'\u201d, then open http://'+location.host+' again.'}
async function closeApp(){if(!confirm('Close Blue Radar and go back to the NAS?'))return;
 let m={};try{m=await(await fetch('/os/me')).json()}catch(e){}
 const r=await fetch('/os/exit',{method:'POST'});if(!r.ok)return alert(await r.text());
 $('ov').classList.remove('hide');clearInterval(T);
 setTimeout(()=>{$('ovp').innerHTML='Closing Blue Radar...<br><br>'+backHint(m).replace(/[&<>"]/g,c=>'&#'+c.charCodeAt(0)+';')},15000);
 setTimeout(function poll(){fetch('/os/ping',{cache:'no-store',signal:AbortSignal.timeout?AbortSignal.timeout(2500):null}).then(r=>r.json()).then(j=>j.proc=='nas'?location.replace('/'):setTimeout(poll,1500)).catch(()=>setTimeout(poll,1500))},4000)}
const T=setInterval(update,2000);update();me();
</script></body></html>)HTML";
#include "gz/proc_blueradar.h"   // the same pages, gzip-compressed (tools/gzpages.py)

// ---------- app lifecycle ----------
static String dir;

static void serveLog(Log &l, const char *download) {
  if (!need(P_READ)) return;   // same rule as the NAS files
  flush(l);
  File f = appCanSave() ? appFS().open(l.path, "r") : File();
  server.sendHeader("Content-Disposition", String("attachment; filename=\"") + download + "\"");
  if (!f) { server.send(200, "text/csv", l.header); return; }
  server.streamFile(f, "text/csv");
  f.close();
}

static void start() {
  bt = (BtDev *)calloc(MAXB, sizeof(BtDev));
  lan = (LanDev *)calloc(MAXL, sizeof(LanDev));
  wf = (WifiNet *)calloc(MAXW, sizeof(WifiNet));
  if (!bt || !wf || !lan) { Serial.println("radar: no memory"); return; }
  dir = appDir("blueradar");
  appMkdirs(dir);
  for (Log *l : {&logBt, &logWf, &logLan}) { l->path = dir + "/" + l->file; l->prevPath = dir + "/" + l->prev; }

  server.on("/", [] { sendGz("text/html", PAGE_GZ, PAGE_GZ_LEN); });
  server.on("/data", [] {
    if (!need(P_READ)) return;
    cleanup();
    int next = phase != IDLE ? 0 : max((int32_t)0, (int32_t)(nextSweepAt - millis())) / 1000 + 1;
    String j = "{\"next\":" + String(next) + ",\"phase\":" + String((int)phase) + ",\"lb\":" + String(logBt.lines) +
               ",\"lw\":" + String(logWf.lines) + ",\"save\":" + (appCanSave() ? "true" : "false") +
               ",\"store\":\"" + appStoreName() + "\",\"dir\":\"" + dir + "\",\"bt\":[";
    for (int i = 0; i < nb; i++) {
      if (i) j += ',';
      j += "{\"m\":\"" + String(bt[i].mac) + "\",\"n\":\"" + jsonEsc(bt[i].name) + "\",\"r\":" + String(bt[i].rssi) + "}";
    }
    j += "],\"lanok\":" + String(WiFi.isConnected() ? "true" : "false") + ",\"lan\":{\"st\":" + String((int)lanSt) +
         ",\"pct\":" + String(min(99, lanNext * 100 / 255)) + ",\"gw\":\"" + WiFi.gatewayIP().toString() + "\",\"me\":\"" +
         WiFi.localIP().toString() + "\",\"list\":[";
    for (int i = 0; i < nl; i++)
      j += String(i ? "," : "") + "{\"ip\":\"" + IPAddress(lan[i].ip).toString() + "\",\"m\":\"" + macStr(lan[i].mac) + "\",\"p\":" +
           (macPrivate(lan[i].mac) ? "1" : "0") + ",\"n\":\"" + jsonEsc(cachedName(lan[i].ip)) + "\"}";
    j += "]},\"wifi\":[";
    for (int i = 0; i < nw; i++) {
      if (i) j += ',';
      j += "{\"b\":\"" + String(wf[i].bssid) + "\",\"s\":\"" + jsonEsc(wf[i].ssid) + "\",\"r\":" + String(wf[i].rssi) +
           ",\"c\":" + String(wf[i].ch) + ",\"e\":\"" + encName(wf[i].enc) + "\"}";
    }
    server.send(200, "application/json", j + "]}");
  });
  server.on("/bluetooth.csv", [] { serveLog(logBt, "blue_radar_bluetooth.csv"); });
  server.on("/wifi.csv", [] { serveLog(logWf, "blue_radar_wifi.csv"); });
  server.on("/network.csv", [] { serveLog(logLan, "blue_radar_network.csv"); });
  server.on("/api/lan/scan", HTTP_POST, [] {
    if (!need(P_READ)) return;
    if (!WiFi.isConnected()) { server.send(409, "text/plain", "The board is not on the home network"); return; }
    lanStart();
    server.send(200, "text/plain", "Scanning");
  });
  server.on("/api/app/clear", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    for (Log *l : {&logBt, &logWf, &logLan}) {
      l->pending = "";
      l->lines = 0;
      if (appCanSave()) { appFS().remove(l->path); appFS().remove(l->prevPath); }
    }
    server.send(200, "text/plain", "Logs deleted");
  });

  BLEDevice::init("");
  scan = BLEDevice::getScan();
  scan->setActiveScan(false);   // passive: just listen, never ask the devices anything
  scan->setInterval(100);
  scan->setWindow(60);
  // Wi-Fi scans need the station side on; in hotspot mode switch to AP+STA once
  // now, so the hotspot doesn't restart at the first sweep.
  if (WiFi.getMode() == WIFI_AP) WiFi.mode(WIFI_AP_STA);
  nextSweepAt = millis() + 800;
  if (hasScreen) gfx->fillScreen(RGB565_BLACK);
}

static uint32_t flushAt = 0, frameAt = 0;
static void redraw() { lcdClear = true; }
static void tick() {
  if (!bt || !wf || !lan) return;
  sweepTick();
  lanTick();
  uint32_t now = millis();
  if (now - flushAt >= FLUSH_MS) {
    flushAt = now;
    flushAll();
  }
  if (now - frameAt >= 66) { frameAt = now; drawLcd(); }   // 15 fps: smooth enough, light on the CPU
}

static void stop() {
  if (!bt || !wf) return;
  if (phase == BT_SWEEP) scan->stop();
  if (phase == WIFI_SWEEP) WiFi.scanDelete();
  flushAll();
}

}  // namespace br
