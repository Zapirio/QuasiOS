// What the NAS apps know, for script apps with the "nas" permission (proc_script.h: nas.*).
// While a script app runs the NAS is stopped, and Weather and BTC etc. with it: an app like
// Vocalino reads here the settings the user already made there, and asks the prices itself.
//   nas.place()    the place of Weather: {name, lat, lon, unit = "C" | "F"}, or nil if none
//   nas.symbols()  the symbols of BTC etc.: {{sym, label, name, cur, type}, ...} (Bitcoin if
//                  never set)
//   nas.quote(sym) a price from Yahoo Finance (as BTC etc. does), asked by the board: nil while
//                  it asks (call again a moment later), then {price, prev (the last close),
//                  cur, name, ago (s)}; nil, why if it failed. Kept 2 minutes; at most 8
//                  symbols; one call at a time for all QuasiOS (netgate.h).
// No keys, passwords or Telegram details: those stay with their apps.
// Included by proc_script.h; tick() and stop() are called by it.
#pragma once
#include <Preferences.h>
#include "netgate.h"

namespace nasd {

struct Q {
  String sym, name, cur, err;
  double price = 0, prev = 0;
  uint32_t at = 0, asked = 0, tried = 0;   // millis: the price (0 none), the last question, the last call
};
static std::vector<Q> qs;
static netgate::Job *job = nullptr;
static String jobSym;

static bool okSym(const String &s) {
  if (!s.length() || s.length() > 20) return false;
  for (char c : s) if (!isalnum((unsigned char)c) && !strchr(".^=-", c)) return false;
  return true;
}
static String enc(const String &s) {         // ^ and = in a URL
  String o;
  for (char c : s) { if (c == '^') o += "%5E"; else if (c == '=') o += "%3D"; else o += c; }
  return o;
}
static double numAfter(const String &b, const char *k, bool &ok) {
  int i = b.indexOf(k);
  ok = i >= 0;
  return ok ? atof(b.c_str() + i + strlen(k)) : 0;
}
static String strAfter(const String &b, const char *k) {
  int i = b.indexOf(k);
  if (i < 0) return "";
  i += strlen(k);
  int e = b.indexOf('"', i);
  return e < 0 ? "" : b.substring(i, min(e, i + 60));
}
static Q *find(const String &s) {
  for (auto &q : qs) if (q.sym == s) return &q;
  return nullptr;
}

static void tick() {
  uint32_t now = millis();
  if (job) {
    if (!netgate::done(job)) return;
    Q *q = find(jobSym);
    if (q) {
      bool ok = false;
      double p = job->code == 200 ? numAfter(job->body, "\"regularMarketPrice\":", ok) : 0;
      if (ok) {
        bool k2;
        q->price = p;
        q->prev = numAfter(job->body, "\"chartPreviousClose\":", k2);
        q->cur = strAfter(job->body, "\"currency\":\"");
        q->name = strAfter(job->body, "\"shortName\":\"");
        q->at = now | 1;
        q->err = "";
      } else q->err = job->code == 200 ? "no price for " + q->sym : netgate::errText(job->code, "Yahoo Finance");
    }
    netgate::drop(job);
    return;
  }
  for (size_t i = 0; i < qs.size(); i++) {   // forgotten 10 minutes after the last question
    if (now - qs[i].asked > 600000) { qs.erase(qs.begin() + i); return; }
  }
  for (auto &q : qs) {                       // one asked lately, with no fresh price: call
    if (now - q.asked > 20000) continue;
    if (q.at && now - q.at < 120000) continue;
    if (q.tried && now - q.tried < 10000) continue;
    job = netgate::get(netgate::APPS, "https://query1.finance.yahoo.com/v8/finance/chart/" + enc(q.sym) + "?interval=1d&range=1d", 6144);
    if (job) { jobSym = q.sym; q.tried = now | 1; }
    return;                                  // not now: again at the next tick
  }
}
static void stop() {
  if (job) netgate::drop(job);
  qs.clear(); qs.shrink_to_fit();
}

// ---------- the Lua functions
static int lPlace(lua_State *l) {
  Preferences p;
  String n, la, lo;
  uint8_t u = 0;
  if (p.begin("wx", true)) { n = p.getString("n", ""); la = p.getString("la", ""); lo = p.getString("lo", ""); u = p.getUChar("unit", 0); p.end(); }
  if (!n.length() || !la.length() || !lo.length()) { lua_pushnil(l); return 1; }
  lua_createtable(l, 0, 4);
  lua_pushstring(l, n.c_str()); lua_setfield(l, -2, "name");
  lua_pushnumber(l, atof(la.c_str())); lua_setfield(l, -2, "lat");
  lua_pushnumber(l, atof(lo.c_str())); lua_setfield(l, -2, "lon");
  lua_pushstring(l, u == 1 ? "F" : "C"); lua_setfield(l, -2, "unit");
  return 1;
}
static String field(const String &line, int k) {   // the k-th of the tab-separated fields (market.h's list)
  int a = 0;
  for (int i = 0; i < k; i++) { a = line.indexOf('\t', a); if (a < 0) return ""; a++; }
  int b = line.indexOf('\t', a);
  return b < 0 ? line.substring(a) : line.substring(a, b);
}
static int lSymbols(lua_State *l) {
  Preferences p;
  bool had = false;
  String s;
  if (p.begin("mkt", true)) { had = p.isKey("list"); s = p.getString("list", ""); p.end(); }
  if (!had) s = "BTC-USD\tBTC\t0\t0\t0\t0\tBitcoin USD\tUSD\tCRYPTOCURRENCY\n";   // as BTC etc. starts
  lua_newtable(l);
  int a = 0, n = 0;
  while (a < (int)s.length() && n < 8) {
    int b = s.indexOf('\n', a);
    if (b < 0) b = s.length();
    String line = s.substring(a, b);
    a = b + 1;
    String sym = field(line, 0);
    if (!okSym(sym)) continue;
    lua_createtable(l, 0, 5);
    lua_pushstring(l, sym.c_str()); lua_setfield(l, -2, "sym");
    lua_pushstring(l, field(line, 1).c_str()); lua_setfield(l, -2, "label");
    lua_pushstring(l, field(line, 6).c_str()); lua_setfield(l, -2, "name");
    lua_pushstring(l, field(line, 7).c_str()); lua_setfield(l, -2, "cur");
    lua_pushstring(l, field(line, 8).c_str()); lua_setfield(l, -2, "type");
    lua_rawseti(l, -2, ++n);
  }
  return 1;
}
static int lQuote(lua_State *l) {
  String s = luaL_checkstring(l, 1);
  s.toUpperCase();
  if (!okSym(s)) return luaL_error(l, "nas.quote: not a symbol (e.g. AAPL, BTC-USD, ^GSPC)");
  Q *q = find(s);
  if (!q) {
    if (qs.size() >= 8) {                    // the one asked longest ago leaves
      size_t o = 0;
      for (size_t i = 1; i < qs.size(); i++) if (qs[i].asked < qs[o].asked && qs[i].sym != jobSym) o = i;
      qs.erase(qs.begin() + o);
    }
    qs.push_back(Q());
    q = &qs.back();
    q->sym = s;
  }
  q->asked = millis();
  if (q->at) {
    lua_createtable(l, 0, 5);
    lua_pushnumber(l, q->price); lua_setfield(l, -2, "price");
    lua_pushnumber(l, q->prev); lua_setfield(l, -2, "prev");
    lua_pushstring(l, q->cur.c_str()); lua_setfield(l, -2, "cur");
    lua_pushstring(l, q->name.c_str()); lua_setfield(l, -2, "name");
    lua_pushinteger(l, (millis() - q->at) / 1000); lua_setfield(l, -2, "ago");
    return 1;
  }
  lua_pushnil(l);
  if (q->err.length() && !(job && jobSym == s)) { lua_pushstring(l, q->err.c_str()); return 2; }
  return 1;
}

}  // namespace nasd
