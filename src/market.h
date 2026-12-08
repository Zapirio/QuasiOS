// "BTC etc.", part of the NAS (it runs together with it, like Remote Stats): the price and
// the candles of Bitcoin, and of whatever else the user watches (crypto, stocks, ETFs,
// indices, currencies, commodities), on the board's screen and on its page, with alerts
// on Telegram. Off until the master turns it on (feats.h).
//
// Where the prices come from: Yahoo Finance's public chart and search addresses (no
// account, no key), asked over HTTPS by the board itself, so only when the board is on a
// Wi-Fi with internet (not on its own hotspot). One call at a time, in a task of its own
// (TLS takes a second or two: the NAS keeps answering): every symbol every few minutes,
// the searches of the page, the messages to Telegram. Each call waits its turn at netgate.h
// (Weather, Q Automate and the update call the internet too) and for memory to spare.
//
// On the screen (proc_nas.h, dashboard page 10): the symbol, its price, the change over
// the 24 candles drawn, and the candles. "Among the pages": one more page in the round
// (one symbol after the other); "Always": the screen shows only them, and stays on.
// Alerts (each symbol: above a price, below a price, a change of N %): once when crossed,
// again only after the price went back; to Telegram (a bot of the user's: token + chat).
//
// NVS "mkt": list (one symbol a line), scr, iv, ev, keep, tgt (bot token), tgc (chat id),
// tgn (chat name), tgo (Telegram on). Included by proc_nas.h after feats.h.
#pragma once
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <atomic>
#include "netgate.h"  // one HTTPS call at a time in all of QuasiOS, and only with memory to spare

namespace mkt {

static const int MAX = 8;          // symbols watched: 8 x every 2 min = a call every 15 s
static const int NC = 32;          // candles kept per symbol (the screen draws up to 26, the page all)
static const int WIN = 24;         // the change is over the last 24 candles
static const char *IVS[] = {"15m", "1h", "1d"}, *RANGES[] = {"1d", "5d", "3mo"}, *WINTXT[] = {"6h", "24h", "24d"};
static const uint8_t EVERY[] = {1, 2, 5, 15};   // refresh, minutes

struct Sym {
  String sym, label, name, cur, type;      // "BTC-USD", "BTC", "Bitcoin USD", "USD", "CRYPTOCURRENCY"
  float above = 0, below = 0, pct = 0;     // alerts (0 = none)
  uint8_t fired = 0;                       // 1 above, 2 below, 4 change: sent, until the price goes back
  float price = 0, chg = 0;                // the last price; the change in % over the last WIN candles
  uint8_t n = 0;                           // candles in o/h/l/c (oldest first)
  float o[NC], h[NC], l[NC], c[NC];
  uint32_t at = 0, tried = 0;              // millis of the data (0 = none yet), of the last call
  String err;
};
static std::vector<Sym> list;
static bool loaded = false;
static uint8_t scr = 1, iv = 1, ev = 1, keep = 1;   // screen 0 off 1 among the pages 2 always; candles; refresh; keep the screen on (always)
static String tgTok, tgChat, tgName;
static bool tgOn = false;
static int idx = 0;                        // the symbol on the screen
static uint32_t drawnStamp = 1;            // what the screen shows (repaint only when it changes)

struct Hist { String t; uint32_t at; };
static std::vector<Hist> hist;             // the last alerts, for the page (RAM only)
static std::vector<String> tgQueue;        // messages waiting for Telegram

// ---------------------------------------------------------------- saved settings
static String num(float v) {               // a price as text, as precise as it needs
  float a = fabsf(v);
  return String(v, a >= 1000 ? 2 : a >= 1 ? 3 : a >= 0.01f ? 5 : 8);
}
static void save() {
  String s;
  for (auto &x : list)
    s += x.sym + "\t" + x.label + "\t" + num(x.above) + "\t" + num(x.below) + "\t" + String(x.pct, 2) + "\t" + String(x.fired) + "\t" + x.name + "\t" + x.cur + "\t" + x.type + "\n";
  prefs.begin("mkt", false);
  prefs.putString("list", s);
  prefs.end();
}
static String field(const String &line, int k) {
  int a = 0;
  for (int i = 0; i < k; i++) { a = line.indexOf('\t', a); if (a < 0) return ""; a++; }
  int b = line.indexOf('\t', a);
  return b < 0 ? line.substring(a) : line.substring(a, b);
}
static String labelOf(const String &sym) {  // "BTC-USD" -> "BTC", "EURUSD=X" -> "EURUSD", "^GSPC" -> "GSPC"
  String l = sym;
  int d = l.indexOf('-'); if (d > 0) l = l.substring(0, d);
  d = l.indexOf('='); if (d > 0) l = l.substring(0, d);
  l.replace("^", "");
  int dot = l.indexOf('.'); if (dot > 0) l = l.substring(0, dot);
  return l.substring(0, 7);
}
static void load() {
  if (loaded) return;
  prefs.begin("mkt", true);
  bool had = prefs.isKey("list");
  String s = prefs.getString("list", "");
  scr = prefs.getUChar("scr", 1); iv = prefs.getUChar("iv", 1); ev = prefs.getUChar("ev", 1); keep = prefs.getUChar("keep", 1);
  tgTok = prefs.getString("tgt", ""); tgChat = prefs.getString("tgc", ""); tgName = prefs.getString("tgn", ""); tgOn = prefs.getBool("tgo", false);
  prefs.end();
  if (iv > 2) iv = 1;
  if (ev > 3) ev = 1;
  if (scr > 2) scr = 1;
  list.clear();
  if (!had) s = "BTC-USD\tBTC\t0\t0\t0\t0\tBitcoin USD\tUSD\tCRYPTOCURRENCY\n";   // the first time: Bitcoin
  int a = 0;
  while (a < (int)s.length() && (int)list.size() < MAX) {
    int b = s.indexOf('\n', a);
    if (b < 0) b = s.length();
    String line = s.substring(a, b);
    a = b + 1;
    if (!line.length()) continue;
    Sym x;
    x.sym = field(line, 0); x.label = field(line, 1);
    x.above = field(line, 2).toFloat(); x.below = field(line, 3).toFloat(); x.pct = field(line, 4).toFloat();
    x.fired = field(line, 5).toInt(); x.name = field(line, 6); x.cur = field(line, 7); x.type = field(line, 8);
    if (x.sym.length()) list.push_back(x);
  }
  loaded = true;
}
static Sym *bySym(const String &s) { for (auto &x : list) if (x.sym == s) return &x; return nullptr; }
static bool symOk(const String &s) {
  if (!s.length() || s.length() > 20) return false;
  for (char c : s) if (!isalnum((unsigned char)c) && !strchr(".-^=_", c)) return false;
  return true;
}
static bool online() { return netState == NET_STA && WiFi.isConnected(); }
static String qEnc(const String &s) {
  static const char *H = "0123456789ABCDEF";
  String o;
  for (uint8_t c : s) {
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
    else { o += '%'; o += H[c >> 4]; o += H[c & 15]; }
  }
  return o;
}

// ---------------------------------------------------------------- the calls, one at a time, in a task
enum { J_CHART, J_SEARCH, J_TGSEND, J_TGFIND };
struct Job {
  uint8_t kind;
  String url, key, body;                   // key: the symbol, the search, the message
  int code = 0;
  std::atomic<uint8_t> st{1};              // 1 running, 2 done, 3 nobody waits for it any more (the task frees it)
};
static Job *job = nullptr;
static uint32_t lastJob = 0;

static void jobTask(void *p) {
  Job *j = (Job *)p;
  {
    NetworkClientSecure *sc = new (std::nothrow) NetworkClientSecure();
    HTTPClient *h = new (std::nothrow) HTTPClient();
    if (sc && h) {
      sc->useBuiltinCACertBundle();            // the servers' certificates checked
      h->setConnectTimeout(6000);
      h->setTimeout(9000);
      h->setUserAgent("QuasiOS");
      h->setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
      if (h->begin(*sc, j->url)) {
        j->code = h->GET();
        if (j->code > 0) {
          int sz = h->getSize();
          if (sz > 48000) j->code = -100;      // far bigger than any answer expected
          else j->body = h->getString();
        }
        h->end();
      } else j->code = -101;
    } else j->code = -102;
    delete h;
    delete sc;
  }
  netgate::give(netgate::MKT);             // its memory is back: the next call may start
  uint8_t run = 1;
  if (!j->st.compare_exchange_strong(run, 2)) delete j;   // abandoned meanwhile
  vTaskDelete(nullptr);
}
static bool start(uint8_t kind, const String &url, const String &key) {
  if (job || !online() || !netgate::take(netgate::MKT)) return false;   // not now: asked again at the next tick
  Job *j = new (std::nothrow) Job();
  if (!j) { netgate::give(netgate::MKT); return false; }
  j->kind = kind; j->url = url; j->key = key;
  job = j;
  lastJob = millis();
  if (xTaskCreate(jobTask, "mkt", 10240, j, 1, nullptr) != pdPASS) { delete j; job = nullptr; netgate::give(netgate::MKT); return false; }
  return true;
}
static void abandon() {                     // the NAS stops: the task finishes alone
  if (!job) return;
  uint8_t run = 1;
  if (!job->st.compare_exchange_strong(run, 3)) delete job;   // it was already done
  job = nullptr;
}

// ---------------------------------------------------------------- reading Yahoo's answers
static String jStr(const String &j, const char *key, int from = 0) {   // "key":"value" (no escapes needed here)
  String k = String("\"") + key + "\":\"";
  int i = j.indexOf(k, from);
  if (i < 0) return "";
  i += k.length();
  int e = j.indexOf('"', i);
  return e < 0 ? String("") : j.substring(i, e);
}
static bool jNum(const String &j, const char *key, float &v, int from = 0) {   // "key":123.4
  String k = String("\"") + key + "\":";
  int i = j.indexOf(k, from);
  if (i < 0) return false;
  const char *p = j.c_str() + i + k.length();
  char *e;
  double d = strtod(p, &e);
  if (e == p) return false;
  v = (float)d;
  return true;
}
// The numbers of "key":[1.5,null,2,...] (null = NAN), at most `max` of the LAST ones.
static int jArr(const String &j, const char *key, std::vector<float> &out) {
  out.clear();
  String k = String("\"") + key + "\":[";
  int i = j.indexOf(k);
  if (i < 0) return 0;
  const char *p = j.c_str() + i + k.length();
  while (*p && *p != ']') {
    if (*p == ',' || *p == ' ') { p++; continue; }
    if (!strncmp(p, "null", 4)) { out.push_back(NAN); p += 4; continue; }
    char *e;
    double d = strtod(p, &e);
    if (e == p) break;
    out.push_back((float)d);
    p = e;
  }
  return out.size();
}
static String niceErr(const Job *j) {
  if (j->code == 404) return "not found";
  if (j->code == 429) return "too many requests: later";
  if (j->code < 0) return j->code == -100 ? "answer too big" : j->code <= -101 ? "can't reach the server" : HTTPClient::errorToString(j->code);
  String d = jStr(j->body, "description");
  return d.length() ? d.substring(0, 80) : "answered " + String(j->code);
}

static void alertsOf(Sym &x);
static void gotChart(Job *j) {
  Sym *x = bySym(j->key);
  if (!x) return;
  if (j->code != 200) { x->err = niceErr(j); return; }
  const String &b = j->body;
  float price;
  if (!jNum(b, "regularMarketPrice", price)) { x->err = "no price in the answer"; return; }
  std::vector<float> O, H, L, C;
  jArr(b, "open", O); jArr(b, "high", H); jArr(b, "low", L); jArr(b, "close", C);
  size_t m = min(min(O.size(), H.size()), min(L.size(), C.size()));
  int n = 0;
  float to[NC], th[NC], tl[NC], tc[NC];
  for (int i = (int)m - 1; i >= 0 && n < NC; i--) {           // the last NC whole candles, newest first
    if (isnan(O[i]) || isnan(H[i]) || isnan(L[i]) || isnan(C[i])) continue;
    to[n] = O[i]; th[n] = H[i]; tl[n] = L[i]; tc[n] = C[i]; n++;
  }
  for (int i = 0; i < n; i++) { x->o[i] = to[n - 1 - i]; x->h[i] = th[n - 1 - i]; x->l[i] = tl[n - 1 - i]; x->c[i] = tc[n - 1 - i]; }
  x->n = n;
  if (n) { x->c[n - 1] = price; x->h[n - 1] = max(x->h[n - 1], price); x->l[n - 1] = min(x->l[n - 1], price); }   // the last candle ends at the price now
  x->price = price;
  float base = n ? x->o[max(0, n - WIN)] : 0;
  x->chg = base > 0 ? (price - base) * 100 / base : 0;
  String cur = jStr(b, "currency");
  if (cur.length()) x->cur = cur;
  String nm = jStr(b, "shortName");
  if (!nm.length()) nm = jStr(b, "longName");
  if (nm.length() && !x->name.length()) x->name = nm.substring(0, 40);
  x->err = "";
  x->at = millis() | 1;
  alertsOf(*x);
}

// The search's answer, made small for the page: [{"s":symbol,"n":name,"t":quoteType,"x":exchange}]
static String found;                        // the last search, its answer
static String foundQ;
static uint8_t foundSt = 0;                 // 0 none, 1 searching, 2 done, 3 failed
static void gotSearch(Job *j) {
  if (j->code != 200) { foundSt = 3; found = niceErr(j); return; }
  const String &b = j->body;
  String out = "[";
  int n = 0, at = b.indexOf("\"quotes\":[");
  if (at >= 0) {
    at += 10;
    int depth = 0, s = -1;
    for (int i = at; i < (int)b.length() && n < 20; i++) {
      char ch = b[i];
      if (ch == '"') { i++; while (i < (int)b.length() && b[i] != '"') { if (b[i] == '\\') i++; i++; } continue; }   // skip strings
      if (ch == '{') { if (depth++ == 0) s = i; }
      else if (ch == '}') {
        if (--depth == 0 && s >= 0) {
          String o = b.substring(s, i + 1);
          String sym = jStr(o, "symbol"), t = jStr(o, "quoteType");
          if (sym.length() && symOk(sym) && o.indexOf("\"isYahooFinance\":true") >= 0) {
            String nm = jStr(o, "longname");
            if (!nm.length()) nm = jStr(o, "shortname");
            out += String(n++ ? "," : "") + "{\"s\":\"" + jsonEsc(sym) + "\",\"n\":\"" + jsonEsc(nm.substring(0, 50)) + "\",\"t\":\"" + jsonEsc(t) +
                   "\",\"x\":\"" + jsonEsc(jStr(o, "exchDisp").substring(0, 20)) + "\"}";
          }
        }
      } else if (ch == ']' && depth == 0) break;
    }
  }
  found = out + "]";
  foundSt = 2;
}

// Telegram
static String tgMsg;                        // the answer of the last test / find, for the page
static void gotTg(Job *j) {
  if (j->kind == J_TGFIND) {
    if (j->code != 200) { tgMsg = j->code == 401 || j->code == 404 ? "The bot's token is not right" : "Telegram: " + niceErr(j); return; }
    int at = j->body.lastIndexOf("\"chat\":{\"id\":");
    if (at < 0) { tgMsg = "No message found: send any message to your bot from Telegram, then press Find again"; return; }
    const char *p = j->body.c_str() + at + 13;
    char *e;
    long long id = strtoll(p, &e, 10);         // groups have negative ids
    if (e == p) { tgMsg = "Telegram's answer is not clear: try again"; return; }
    String nm = jStr(j->body, "title", at);
    if (!nm.length()) nm = jStr(j->body, "first_name", at);
    char buf[24];
    snprintf(buf, sizeof buf, "%lld", id);
    tgChat = buf;
    tgName = nm.substring(0, 40);
    prefs.begin("mkt", false); prefs.putString("tgc", tgChat); prefs.putString("tgn", tgName); prefs.end();
    tgMsg = "Found: " + (tgName.length() ? tgName : tgChat) + ". Now press Send a test.";
    return;
  }
  if (j->code == 200) { if (j->key == "test") tgMsg = "Sent: look at Telegram"; return; }
  String e = j->code == 401 || j->code == 404 ? String("the bot's token is not right") : j->code == 400 || j->code == 403 ? String("the chat is not right, or you didn't write to the bot first") : niceErr(j);
  if (j->key == "test") tgMsg = "Not sent: " + e;
  else hist.insert(hist.begin(), {"Telegram: not sent (" + e + ")", millis()});
}
static void tgSend(const String &text) {
  if (!tgOn || !tgTok.length() || !tgChat.length()) return;
  if (tgQueue.size() >= 6) tgQueue.erase(tgQueue.begin());
  tgQueue.push_back(text);
}

static String money(float v, const String &cur) {   // "97,432.12 USD"
  bool neg = v < 0;
  float a = fabsf(v);
  int dec = a >= 1000 ? 0 : a >= 1 ? 2 : a >= 0.01f ? 4 : 8;
  String s = String(a, dec);
  int dot = s.indexOf('.');
  int intEnd = dot < 0 ? s.length() : dot;
  for (int i = intEnd - 3; i > 0; i -= 3) s = s.substring(0, i) + "," + s.substring(i);
  return (neg ? "-" : "") + s + (cur.length() ? " " + cur : "");
}
static void alert(Sym &x, const String &what, bool withChg = true) {
  String t = x.label + " (" + x.sym + ") " + what + ": now " + money(x.price, x.cur);
  if (withChg) t += String(" (") + (x.chg >= 0 ? "+" : "") + String(x.chg, 2) + "% " + WINTXT[iv] + ")";
  hist.insert(hist.begin(), {t, millis()});
  if (hist.size() > 10) hist.pop_back();
  tgSend(String("\xE2\x82\xBF ") + t);       // the Bitcoin sign
  Serial.println("btc: " + t);
}
static void alertsOf(Sym &x) {
  uint8_t was = x.fired;
  if (x.above > 0) {
    if (x.price >= x.above && !(x.fired & 1)) { x.fired |= 1; alert(x, "is above " + money(x.above, x.cur)); }
    else if (x.price < x.above * 0.998f) x.fired &= ~1;
  }
  if (x.below > 0) {
    if (x.price <= x.below && !(x.fired & 2)) { x.fired |= 2; alert(x, "is below " + money(x.below, x.cur)); }
    else if (x.price > x.below * 1.002f) x.fired &= ~2;
  }
  if (x.pct > 0 && x.n) {
    if (fabsf(x.chg) >= x.pct && !(x.fired & 4)) { x.fired |= 4; alert(x, String(x.chg >= 0 ? "went up " : "went down ") + String(fabsf(x.chg), 1) + "% in " + WINTXT[iv], false); }
    else if (fabsf(x.chg) < x.pct / 2) x.fired &= ~4;
  }
  if (x.fired != was) save();
}

// ---------------------------------------------------------------- the loop (from the NAS)
static String searchQ;                      // a search the page asked for, not started yet
static bool tgFindAsked = false, tgTestAsked = false;
static uint32_t askedAt = 0;                // when the page asked (a search, a test): given up after 30 s
static void tick() {
  if (!feat::on(feat::MKT)) return;
  load();
  if (scr == 2 && keep && hasScreen) screenKeep();   // "always": a ticker, the screen stays on
  if (job && job->st.load() == 2) {
    Job *j = job;
    job = nullptr;
    if (j->kind == J_CHART) gotChart(j);
    else if (j->kind == J_SEARCH) gotSearch(j);
    else gotTg(j);
    delete j;
  }
  if (job || millis() - lastJob < 1500) return;
  if (!online()) return;
  const String api = "https://api.telegram.org/bot" + tgTok;
  bool late = millis() - askedAt > 30000;   // the page's request couldn't start for 30 s
  if (tgTestAsked) {
    if (start(J_TGSEND, api + "/sendMessage?chat_id=" + qEnc(tgChat) + "&text=" + qEnc("\xE2\x82\xBF QuasiPC: the alerts of BTC etc. arrive here."), "test")) { tgTestAsked = false; return; }
    if (late) { tgTestAsked = false; tgMsg = "Not sent: " + netgate::why() + ". Try again in a moment"; }
    return;
  }
  if (tgFindAsked) {
    if (start(J_TGFIND, api + "/getUpdates?offset=-10&limit=10", "")) { tgFindAsked = false; return; }
    if (late) { tgFindAsked = false; tgMsg = "Not done: " + netgate::why() + ". Try again in a moment"; }
    return;
  }
  if (tgQueue.size()) {
    String t = tgQueue.front();
    if (start(J_TGSEND, api + "/sendMessage?chat_id=" + qEnc(tgChat) + "&text=" + qEnc(t), "alert")) tgQueue.erase(tgQueue.begin());
    return;
  }
  if (searchQ.length()) {
    if (start(J_SEARCH, "https://query1.finance.yahoo.com/v1/finance/search?q=" + qEnc(searchQ) + "&quotesCount=20&newsCount=0&listsCount=0", searchQ)) { searchQ = ""; return; }
    if (late) { searchQ = ""; foundSt = 3; found = "can't search now (" + netgate::why() + "): try again"; }
    return;
  }
  uint32_t every = EVERY[ev] * 60000UL;
  Sym *due = nullptr;
  for (auto &x : list) if (!x.tried || millis() - x.tried >= (x.err.length() ? max(every, 120000UL) : every)) { due = &x; break; }
  if (!due || millis() - lastJob < 4000) return;   // and at least 4 s between two symbols
  if (start(J_CHART, String("https://query1.finance.yahoo.com/v8/finance/chart/") + qEnc(due->sym) + "?interval=" + IVS[iv] + "&range=" + RANGES[iv], due->sym))
    due->tried = millis() | 1;              // (not started: its turn, or memory, at the next tick)
}

// ---------------------------------------------------------------- on the screen (dashboard page 10)
static bool shown(const Sym &x) { return x.at && x.n; }
static bool pageOn() {                      // "among the pages", with something to show
  if (!feat::on(feat::MKT) || !hasScreen) return false;
  load();
  if (scr != 1) return false;
  for (auto &x : list) if (shown(x)) return true;
  return false;
}
static bool fixedOn() {                     // "always": only this on the screen
  if (!feat::on(feat::MKT) || !hasScreen) return false;
  load();
  return scr == 2 && list.size();
}
static void first() { idx = 0; while (idx < (int)list.size() && !shown(list[idx])) idx++; if (idx >= (int)list.size()) idx = 0; }
static bool next() {                        // the next symbol with data; false at the end of the list
  for (int i = idx + 1; i < (int)list.size(); i++) if (shown(list[i])) { idx = i; return true; }
  return false;
}
static bool nextWrap() {                    // "always": round and round (false: only one to show)
  int n = list.size();
  for (int s = 1; s < n; s++) { int i = (idx + s) % n; if (shown(list[i])) { idx = i; return true; } }
  return false;
}
static uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
static String screenPrice(float v) {         // short, for the screen: "97432", "184.32", "0.6432"
  float a = fabsf(v);
  return String(v, a >= 10000 ? 0 : a >= 100 ? 1 : a >= 1 ? 2 : 4);
}
static void draw(bool force) {
  int k = K();
  if (idx >= (int)list.size()) idx = 0;
  if (!list.size()) return;
  Sym &x = list[idx];
  uint32_t stamp = (x.at ^ (idx * 2654435761u)) | 1;
  if (!x.at) stamp = online() ? 2 : 3;
  if (!force && stamp == drawnStamp) return;
  drawnStamp = stamp;
  gfx->fillScreen(RGB565_BLACK);
  // the symbol, left; the price, right, as big as fits
  String lab = x.label.length() ? x.label : x.sym;
  int ls = 2 * k;
  gfx->setTextSize(ls);
  gfx->setTextColor(C_FG);
  gfx->setCursor(1, 1);
  gfx->print(lab);
  int labW = lab.length() * 6 * ls;
  if (!x.at) {
    gfx->setTextSize(k);
    gfx->setTextColor(C_DIM);
    gfx->setCursor(1, 22 * k);
    gfx->print(online() ? (x.err.length() ? x.err.substring(0, W / (6 * k)) : String("LOADING...")) : String("NEEDS THE HOME WI-FI"));
    return;
  }
  // the price, with its currency in front: "$97432", the euro and the pound drawn by hand (not in the font)
  String p = screenPrice(x.price);
  static const uint8_t EURO[7] = {0x07, 0x08, 0x1E, 0x08, 0x1E, 0x08, 0x07}, POUND[7] = {0x06, 0x09, 0x08, 0x1C, 0x08, 0x09, 0x1E};
  const uint8_t *glyph = x.cur == "EUR" ? EURO : x.cur == "GBP" ? POUND : nullptr;
  bool dollar = x.cur == "USD", sign = dollar || glyph;
  if (dollar) p = "$" + p;
  String pw = glyph ? " " + p : p;            // the width the sign takes
  int ps = max(1, fitSize(pw, W - labW - 6 * k, 3 * k));
  int px = W - (int)pw.length() * 6 * ps;
  gfx->setTextSize(ps);
  gfx->setTextColor(C_HI);
  if (glyph) {
    for (int r = 0; r < 7; r++)
      for (int c = 0; c < 5; c++)
        if (glyph[r] & (0x10 >> c)) gfx->fillRect(px + c * ps, 1 + r * ps, ps, ps, C_HI);
    px += 6 * ps;
  }
  gfx->setCursor(px, 1);
  gfx->print(p);
  int top = 1 + max(7 * ls, 7 * ps) + 3 * k;
  // the change, big under the symbol; on the right the window (or the currency, when it has no sign)
  bool up = x.chg >= 0;
  uint16_t cu = rgb(40, 210, 110), cd = rgb(240, 70, 70);
  String ch = String(up ? "+" : "") + String(x.chg, x.chg > -10 && x.chg < 10 ? 2 : 1) + "%";
  String info = sign ? String(WINTXT[iv]) : x.cur;
  int cs = 2 * k;
  if ((int)(ch.length() + info.length() + 1) * 6 * cs > W) cs = k;
  gfx->setTextSize(cs);
  gfx->setTextColor(up ? cu : cd);
  gfx->setCursor(1, top);
  gfx->print(ch);
  gfx->setTextColor(C_DIM);
  gfx->setCursor(W - (int)info.length() * 6 * cs, top);
  gfx->print(info);
  // the candles
  int y0 = top + 7 * cs + 4 * k, y1 = H - 1;
  int step = max(3 * k, 6 * k), show = min((int)x.n, (W - 2) / step);
  if (show < 1 || y1 - y0 < 8) return;
  int from = x.n - show;
  float lo = 1e30f, hi = -1e30f;
  for (int i = from; i < x.n; i++) { lo = min(lo, x.l[i]); hi = max(hi, x.h[i]); }
  if (hi <= lo) hi = lo + 1;
  auto Y = [&](float v) { return y1 - (int)lroundf((v - lo) * (y1 - y0) / (hi - lo)); };
  int x0 = W - show * step;
  for (int i = 0; i < show; i++) {
    int j = from + i, cx = x0 + i * step + step / 2;
    bool g = x.c[j] >= x.o[j];
    uint16_t col = g ? cu : cd;
    gfx->drawFastVLine(cx, Y(x.h[j]), max(1, Y(x.l[j]) - Y(x.h[j]) + 1), col);
    int a = Y(max(x.o[j], x.c[j])), b = Y(min(x.o[j], x.c[j]));
    int bw = max(1, step - 2 * k);
    gfx->fillRect(cx - bw / 2, a, bw, max(1, b - a + 1), col);
  }
}

// ---------------------------------------------------------------- the page and its API
#include "market_html.h"

static String symJson(const Sym &x) {
  String j = "{\"s\":\"" + jsonEsc(x.sym) + "\",\"l\":\"" + jsonEsc(x.label) + "\",\"n\":\"" + jsonEsc(x.name) + "\",\"c\":\"" + jsonEsc(x.cur) +
             "\",\"t\":\"" + jsonEsc(x.type) + "\",\"p\":" + num(x.price) + ",\"chg\":" + String(x.chg, 2) +
             ",\"ago\":" + String(x.at ? (millis() - x.at) / 1000 : -1) + ",\"err\":\"" + jsonEsc(x.err) + "\",\"a\":[" + num(x.above) + "," + num(x.below) + "," + String(x.pct, 2) +
             "],\"f\":" + String(x.fired) + ",\"k\":[";
  for (int i = 0; i < x.n; i++) j += String(i ? "," : "") + "[" + num(x.o[i]) + "," + num(x.h[i]) + "," + num(x.l[i]) + "," + num(x.c[i]) + "]";
  return j + "]}";
}
static String stateJson(bool admin) {
  String j = "{\"online\":" + String(online() ? "true" : "false") + ",\"lcd\":" + (hasScreen ? "true" : "false") + ",\"admin\":" + (admin ? "true" : "false") +
             ",\"scr\":" + String(scr) + ",\"iv\":" + String(iv) + ",\"ev\":" + String(ev) + ",\"keep\":" + String(keep) + ",\"max\":" + String(MAX) +
             ",\"win\":\"" + WINTXT[iv] + "\",\"list\":[";
  for (size_t i = 0; i < list.size(); i++) j += String(i ? "," : "") + symJson(list[i]);
  j += "],\"hist\":[";
  for (size_t i = 0; i < hist.size(); i++) j += String(i ? "," : "") + "{\"t\":\"" + jsonEsc(hist[i].t) + "\",\"ago\":" + String((millis() - hist[i].at) / 1000) + "}";
  j += "]";
  if (admin) {
    String tok = tgTok.length() > 10 ? tgTok.substring(0, tgTok.indexOf(':') > 0 ? tgTok.indexOf(':') : 4) + ":..." : String("");
    j += ",\"tg\":{\"on\":" + String(tgOn ? "true" : "false") + ",\"tok\":\"" + jsonEsc(tok) + "\",\"chat\":\"" + jsonEsc(tgChat) + "\",\"name\":\"" + jsonEsc(tgName) +
         "\",\"msg\":\"" + jsonEsc(tgMsg) + "\",\"busy\":" + (tgFindAsked || tgTestAsked || (job && job->kind >= J_TGSEND) ? "true" : "false") + "}";
    j += ",\"search\":{\"st\":" + String(foundSt) + ",\"q\":\"" + jsonEsc(foundQ) + "\",\"res\":" + (foundSt == 2 ? found : String("[]")) +
         ",\"err\":\"" + (foundSt == 3 ? jsonEsc(found) : String("")) + "\"}";
  }
  return j + "}";
}

static void routes() {
  server.on("/btc", [] { trackClient(); sendGz("text/html", MKT_PAGE_GZ, MKT_PAGE_GZ_LEN); });
  server.on("/api/btc", HTTP_GET, [] {
    if (!need(P_READ)) return;
    load();
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", stateJson(isMasterReq()));
  });
  server.on("/api/btc/set", HTTP_POST, [] {   // scr, iv, ev, keep
    if (!need(P_ADMIN)) return;
    load();
    bool ivChanged = false;
    if (server.hasArg("scr")) scr = constrain(server.arg("scr").toInt(), 0, 2);
    if (server.hasArg("iv")) { uint8_t v = constrain(server.arg("iv").toInt(), 0, 2); ivChanged = v != iv; iv = v; }
    if (server.hasArg("ev")) ev = constrain(server.arg("ev").toInt(), 0, 3);
    if (server.hasArg("keep")) keep = server.arg("keep") == "1";
    prefs.begin("mkt", false); prefs.putUChar("scr", scr); prefs.putUChar("iv", iv); prefs.putUChar("ev", ev); prefs.putUChar("keep", keep); prefs.end();
    if (ivChanged) for (auto &x : list) { x.at = 0; x.n = 0; x.tried = 0; x.fired &= ~4; }   // other candles: ask again
    drawnStamp = 1;
    server.send(200, "text/plain", "Saved");
  });
  server.on("/api/btc/add", HTTP_POST, [] {   // s, n (name), t (type)
    if (!need(P_ADMIN)) return;
    load();
    String s = server.arg("s");
    s.trim();
    s.toUpperCase();
    if (!symOk(s)) { server.send(400, "text/plain", "Not a symbol"); return; }
    if (bySym(s)) { server.send(409, "text/plain", s + " is already in the list"); return; }
    if ((int)list.size() >= MAX) { server.send(409, "text/plain", "At most " + String(MAX) + ": remove one first"); return; }
    Sym x;
    x.sym = s; x.label = labelOf(s); x.name = server.arg("n").substring(0, 40); x.type = server.arg("t").substring(0, 20);
    list.push_back(x);
    save();
    server.send(200, "text/plain", s + " added");
  });
  server.on("/api/btc/del", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    load();
    for (size_t i = 0; i < list.size(); i++) if (list[i].sym == server.arg("s")) { list.erase(list.begin() + i); break; }
    save();
    idx = 0; drawnStamp = 1;
    server.send(200, "text/plain", "Removed");
  });
  server.on("/api/btc/move", HTTP_POST, [] {   // s, d = -1 up / 1 down
    if (!need(P_ADMIN)) return;
    load();
    int d = server.arg("d").toInt() < 0 ? -1 : 1;
    for (int i = 0; i < (int)list.size(); i++)
      if (list[i].sym == server.arg("s")) { int t = i + d; if (t >= 0 && t < (int)list.size()) std::swap(list[i], list[t]); break; }
    save();
    drawnStamp = 1;
    server.send(200, "text/plain", "");
  });
  server.on("/api/btc/edit", HTTP_POST, [] {   // s, l (label), above, below, pct
    if (!need(P_ADMIN)) return;
    load();
    Sym *x = bySym(server.arg("s"));
    if (!x) { server.send(404, "text/plain", "Not in the list"); return; }
    if (server.hasArg("l")) {
      String l = server.arg("l");
      l.trim();
      String ok;
      for (char c : l) if (c >= 0x20 && c < 0x7f && ok.length() < 7) ok += c;   // the screen's font: plain characters
      x->label = ok.length() ? ok : labelOf(x->sym);
    }
    if (server.hasArg("above")) x->above = max(0.0f, server.arg("above").toFloat());
    if (server.hasArg("below")) x->below = max(0.0f, server.arg("below").toFloat());
    if (server.hasArg("pct")) x->pct = constrain(server.arg("pct").toFloat(), 0.0f, 100.0f);
    x->fired = 0;
    if (x->at) {                             // a limit already crossed when it is set: armed for the next crossing, no alert now
      if (x->above > 0 && x->price >= x->above) x->fired |= 1;
      if (x->below > 0 && x->price <= x->below) x->fired |= 2;
      if (x->pct > 0 && fabsf(x->chg) >= x->pct) x->fired |= 4;
    }
    save();
    drawnStamp = 1;
    server.send(200, "text/plain", "Saved");
  });
  server.on("/api/btc/search", HTTP_POST, [] {   // q
    if (!need(P_ADMIN)) return;
    String q = server.arg("q");
    q.trim();
    if (q.length() < 1 || q.length() > 40) { server.send(400, "text/plain", "Type what to look for"); return; }
    if (!online()) { server.send(409, "text/plain", "The board needs the home Wi-Fi to search"); return; }
    searchQ = q; foundQ = q; foundSt = 1; found = ""; askedAt = millis();
    server.send(200, "text/plain", "");
  });
  server.on("/api/btc/tg", HTTP_POST, [] {   // t (token, "" = keep), on, forget=1
    if (!need(P_ADMIN)) return;
    load();
    if (server.arg("forget") == "1") { tgTok = tgChat = tgName = ""; tgOn = false; tgMsg = ""; }
    String t = server.arg("t");
    t.trim();
    if (t.length()) {
      bool ok = t.length() >= 20 && t.length() <= 100 && t.indexOf(':') > 0;
      for (char c : t) if (!isalnum((unsigned char)c) && c != ':' && c != '_' && c != '-') ok = false;
      if (!ok) { server.send(400, "text/plain", "That doesn't look like a bot token (123456:ABC...)"); return; }
      if (t != tgTok) { tgChat = tgName = ""; }
      tgTok = t;
    }
    if (server.hasArg("on")) tgOn = server.arg("on") == "1";
    prefs.begin("mkt", false); prefs.putString("tgt", tgTok); prefs.putString("tgc", tgChat); prefs.putString("tgn", tgName); prefs.putBool("tgo", tgOn); prefs.end();
    server.send(200, "text/plain", "Saved");
  });
  server.on("/api/btc/tgfind", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    load();
    if (!tgTok.length()) { server.send(409, "text/plain", "Paste the bot's token first"); return; }
    if (!online()) { server.send(409, "text/plain", "The board needs the home Wi-Fi"); return; }
    tgFindAsked = true; tgMsg = "Looking..."; askedAt = millis();
    server.send(200, "text/plain", "");
  });
  server.on("/api/btc/tgtest", HTTP_POST, [] {
    if (!need(P_ADMIN)) return;
    load();
    if (!tgTok.length() || !tgChat.length()) { server.send(409, "text/plain", "The token and the chat first"); return; }
    if (!online()) { server.send(409, "text/plain", "The board needs the home Wi-Fi"); return; }
    tgTestAsked = true; tgMsg = "Sending..."; askedAt = millis();
    server.send(200, "text/plain", "");
  });
}

// The app was turned off, or the NAS stops: nothing left in memory but the settings (NVS).
static void stop() {
  abandon();
  list.clear(); list.shrink_to_fit();
  hist.clear(); hist.shrink_to_fit();
  tgQueue.clear(); tgQueue.shrink_to_fit();
  found = ""; foundQ = ""; foundSt = 0; searchQ = ""; tgMsg = "";
  tgFindAsked = tgTestAsked = false;
  loaded = false;
  idx = 0;
  drawnStamp = 1;
}

}  // namespace mkt
