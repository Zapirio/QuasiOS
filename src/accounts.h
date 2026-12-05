// Accounts and per-folder permissions.
//  - one master: full control (files and settings)
//  - users and the "guest" (whoever is not logged in) have a base permission
//    plus per-folder rules: the most specific rule for a path wins.
//    0 = can't see, 1 = can see, 2 = can see and modify.
//  - and the apps each may use (the master: all): an app that is running is used
//    only by who may (its page, its API; the files through it follow the folder rules).
// Passwords are stored as salted SHA-256. The web UI logs in with a session
// cookie; WebDAV clients use HTTP Basic.
// Included by main.cpp after `server` and `prefs` are declared.
#pragma once
#include <mbedtls/sha256.h>
#include <mbedtls/base64.h>
#include <vector>

enum Perm : uint8_t { P_NONE = 0, P_READ = 1, P_WRITE = 2, P_ADMIN = 3 };

struct Rule {
  uint8_t s;       // storage: 0 = microSD, 1 = internal
  String path;     // folder, "/" for the root
  uint8_t v;       // permission inside it
};
struct Account {
  String name, salt, hash;
  uint8_t perm;    // base permission (P_ADMIN = master)
  std::vector<Rule> rules;
  String apps = "";   // the apps it may use: "*" all, "" none, else "id,id" (ids of /os/procs: "clock", "@image-compressor")
};
static std::vector<Account> accounts;
static Account guest = {"", "", "", P_READ, {}};   // not logged in: view-only by default
static Account *authAcc = nullptr;                // account of the current request (nullptr = guest)
// The request comes from an isolated page (a script app's page: the browser
// sends "Origin: null"). It gets no rights at all, not even the guest's, not
// even before a master exists: script apps talk only to /app/api/* (token).
static bool isolatedReq = false;

static bool hasMaster() {
  for (auto &a : accounts) if (a.perm == P_ADMIN) return true;
  return false;
}

static String sha256Hex(const String &s) {
  uint8_t out[32];
  mbedtls_sha256((const uint8_t *)s.c_str(), s.length(), out, 0);
  char hex[65];
  for (int i = 0; i < 32; i++) sprintf(hex + 2 * i, "%02x", out[i]);
  return String(hex);
}

static String randHex(int bytes) {
  String o;
  for (int i = 0; i < bytes; i += 4) { char b[9]; snprintf(b, sizeof b, "%08lx", (unsigned long)esp_random()); o += b; }
  return o.substring(0, bytes * 2);
}

static bool validName(const String &n) {
  if (n.length() < 1 || n.length() > 24) return false;
  for (char c : n) if (!isalnum((unsigned char)c) && c != '.' && c != '_' && c != '-') return false;
  return true;
}

// Paths in the saved rules are escaped so they can't break the file format.
static String escRule(const String &s) {
  String o;
  for (uint8_t c : s) {
    if (c == '%' || c == '|' || c == '=' || c == '\t' || c == '\n') { char b[4]; snprintf(b, sizeof b, "%%%02X", c); o += b; }
    else o += (char)c;
  }
  return o;
}
static String unescRule(const String &s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    if (s[i] == '%' && i + 2 < s.length()) { char h[3] = {s[i + 1], s[i + 2], 0}; o += (char)strtol(h, nullptr, 16); i += 2; }
    else o += s[i];
  }
  return o;
}

static void parseRules(Account &a, const String &txt) {
  a.rules.clear();
  int st = 0;
  while (st < (int)txt.length()) {
    int e = txt.indexOf('|', st);
    if (e < 0) e = txt.length();
    String r = txt.substring(st, e);
    st = e + 1;
    int c = r.indexOf(':'), eq = r.lastIndexOf('=');
    if (c < 0 || eq < c) continue;
    a.rules.push_back({(uint8_t)r.substring(0, c).toInt(), unescRule(r.substring(c + 1, eq)), (uint8_t)r.substring(eq + 1).toInt()});
  }
}
static String rulesText(const Account &a) {
  String t;
  for (auto &r : a.rules) {
    if (t.length()) t += '|';
    t += String(r.s) + ":" + escRule(r.path) + "=" + String(r.v);
  }
  return t;
}

static void loadAccounts() {
  accounts.clear();
  guest = {"", "", "", P_READ, {}};
  prefs.begin("auth", true);
  String all = prefs.getString("acc", "");
  prefs.end();
  int start = 0;
  while (start < (int)all.length()) {
    int end = all.indexOf('\n', start);
    if (end < 0) end = all.length();
    String line = all.substring(start, end);
    start = end + 1;
    String f[6];
    int n = 0, p = 0;
    while (n < 6) {
      int t = line.indexOf('\t', p);
      f[n++] = line.substring(p, t < 0 ? line.length() : t);
      if (t < 0) break;
      p = t + 1;
    }
    if (n < 4) continue;
    Account a = {f[0], f[1], f[2], (uint8_t)f[3].toInt(), {}};
    if (n >= 5) parseRules(a, f[4]);
    // saved before the apps had permissions: the users keep using them, the guests don't
    a.apps = n >= 6 ? f[5] : (a.name == "*" ? String("") : String("*"));
    if (a.name == "*") { guest = a; guest.name = ""; }
    else accounts.push_back(a);
  }
}

static void saveAccounts() {
  String all = "*\t\t\t" + String(guest.perm) + "\t" + rulesText(guest) + "\t" + guest.apps + "\n";
  for (auto &a : accounts) all += a.name + "\t" + a.salt + "\t" + a.hash + "\t" + String(a.perm) + "\t" + rulesText(a) + "\t" + a.apps + "\n";
  prefs.begin("auth", false);
  prefs.putString("acc", all);
  prefs.end();
}

static Account *findAccount(const String &n) {
  if (n == "") return &guest;
  for (auto &a : accounts) if (a.name == n) return &a;
  return nullptr;
}

static void setPassword(Account &a, const String &pw) {
  a.salt = randHex(8);
  a.hash = sha256Hex(a.salt + pw);
}

// ---------- permission lookups ----------
static bool underPath(const String &path, const String &dir) {
  return dir == "/" || path == dir || path.startsWith(dir + "/");
}

static bool isMasterReq() { return !isolatedReq && (!hasMaster() || (authAcc && authAcc->perm == P_ADMIN)); }

// /.sys and what is inside (the system's: installed apps, the trash, paired boards, the
// vault...). The card doesn't tell "/.SYS" from "/.sys", and drops dots and spaces at the
// end of a name ("/.sys." is /.sys): all of them count.
static bool sysPath(const String &path) {
  int i = 0, n = path.length();
  while (i < n && path[i] == '/') i++;
  int e = path.indexOf('/', i);
  String first = path.substring(i, e < 0 ? n : e);
  while (first.length() > 1 && (first.endsWith(".") || first.endsWith(" "))) first.remove(first.length() - 1);
  first.toLowerCase();
  return first == ".sys";
}
// Permission of account `a` on storage `s`, path `path`: the most specific rule wins.
static uint8_t permOf(const Account *a, int s, const String &path) {
  if (!hasMaster()) return P_ADMIN;   // first start: open until a master exists
  if (a->perm == P_ADMIN) return P_ADMIN;
  if (sysPath(path)) return P_NONE;   // the system's folder: the master only (the apps reach their data themselves)
  uint8_t best = a->perm;
  int bestLen = -1;
  for (auto &r : a->rules)
    if (r.s == s && underPath(path, r.path) && (int)r.path.length() > bestLen) { best = r.v; bestLen = r.path.length(); }
  return best;
}
// The same for a given account (the key an app's page got: its files follow these rules).
static uint8_t levelOf(const Account *a) {   // its highest permission anywhere (like baseLevel)
  if (!hasMaster() || a->perm == P_ADMIN) return P_ADMIN;
  uint8_t m = a->perm;
  for (auto &r : a->rules) m = max(m, r.v);
  return m;
}
static bool seesOf(const Account *a, int s, const String &path) {   // canSee, for this account
  if (permOf(a, s, path) > 0) return true;
  for (auto &r : a->rules) if (r.s == s && r.v > 0 && r.path != path && underPath(r.path, path)) return true;
  return false;
}
// May this account use the app `id`? The master and, before a master exists, everyone.
static bool appAllowed(const Account *a, const String &id) {
  if (!hasMaster()) return true;
  if (!a) return false;
  if (a->perm == P_ADMIN || a->apps == "*") return true;
  return a->apps.length() && ("," + a->apps + ",").indexOf("," + id + ",") >= 0;
}
static bool validApps(const String &v) {   // "*", "" or ids separated by commas
  if (v == "*") return true;
  if (v.length() > 400) return false;
  for (char c : v) if (!isalnum((unsigned char)c) && c != ',' && c != '@' && c != '-' && c != '_' && c != '.') return false;
  return true;
}
static uint8_t permFor(int s, const String &path) { return isolatedReq ? 0 : permOf(authAcc ? authAcc : &guest, s, path); }

// True if something below `dir` is visible: lets users walk through a hidden
// folder to reach a subfolder they were given.
static bool visibleBelow(int s, const String &dir) {
  if (isMasterReq()) return true;
  const Account *a = authAcc ? authAcc : &guest;
  for (auto &r : a->rules) if (r.s == s && r.v > 0 && r.path != dir && underPath(r.path, dir)) return true;
  return false;
}
static bool canSee(int s, const String &path) { return permFor(s, path) > 0 || visibleBelow(s, path); }

// True if some folder below `dir` is NOT writable: deleting/moving `dir` would touch it.
static bool restrictedBelow(int s, const String &dir) {
  if (isMasterReq()) return false;
  const Account *a = authAcc ? authAcc : &guest;
  for (auto &r : a->rules) if (r.s == s && r.v < P_WRITE && r.path != dir && underPath(r.path, dir)) return true;
  return false;
}

// "Can use the NAS at all": logged in, or the guest can see something.
static uint8_t baseLevel() {
  if (isolatedReq) return 0;
  if (isMasterReq()) return P_ADMIN;
  const Account *a = authAcc ? authAcc : &guest;
  uint8_t m = a->perm;
  for (auto &r : a->rules) m = max(m, r.v);
  return m;
}

// ---------- sessions (web UI login) ----------
struct Session { String tok, user; uint32_t last; };
static Session sessions[8];

static String newSession(const String &user) {
  int slot = 0;
  for (int i = 0; i < 8; i++) {
    if (!sessions[i].tok.length()) { slot = i; break; }
    if (sessions[i].last < sessions[slot].last) slot = i;
  }
  sessions[slot] = {randHex(16), user, millis()};
  return sessions[slot].tok;
}
static void endSession(const String &tok) {
  for (auto &s : sessions) if (tok.length() && s.tok == tok) s = {"", "", 0};
}
static String cookieToken() {
  String c = "; " + server.header("Cookie");
  int i = c.indexOf("; sid=");   // exactly "sid", not e.g. "xsid"
  if (i < 0) return "";
  i += 2;
  int e = c.indexOf(';', i);
  return c.substring(i + 4, e < 0 ? c.length() : e);
}

// Devices that used the web UI / WebDAV recently (for the "N dispositivi" counter)
struct SeenClient { uint32_t ip; uint32_t at; char user[20]; };
static SeenClient seenClients[8];

// authed: called after checkAuth(), so the logged-in user of this request is known
static void trackClient(bool authed = false) {
  uint32_t ip = (uint32_t)server.client().remoteIP();
  int slot = 0;
  for (int i = 0; i < 8; i++) {
    if (seenClients[i].ip == ip) { slot = i; break; }
    if (seenClients[i].at < seenClients[slot].at) slot = i;
  }
  if (seenClients[slot].ip != ip) seenClients[slot].user[0] = 0;
  seenClients[slot].ip = ip;
  seenClients[slot].at = millis() | 1;
  if (authed) strlcpy(seenClients[slot].user, authAcc ? authAcc->name.c_str() : "", sizeof seenClients[slot].user);
}

static int recentClients() {
  int n = 0;
  for (auto &c : seenClients) if (c.at && millis() - c.at < 120000) n++;
  return n;
}

static Account *checkPassword(const String &user, const String &pw) {
  if (user == "") return nullptr;
  Account *a = findAccount(user);
  if (!a || a == &guest || sha256Hex(a->salt + pw) != a->hash) {
    delay(250);   // slows down password guessing
    return nullptr;
  }
  return a;
}

// Identifies the account of the current request: Basic header (WebDAV) or session cookie (web UI).
static void checkAuth() {
  authAcc = nullptr;
  isolatedReq = server.header("Origin") == "null";
  if (isolatedReq) return;
  String h = server.header("Authorization");
  if (h.startsWith("Basic ")) {
    String b64 = h.substring(6);
    b64.trim();
    uint8_t dec[192];
    size_t n = 0;
    if (mbedtls_base64_decode(dec, sizeof dec - 1, &n, (const uint8_t *)b64.c_str(), b64.length()) == 0) {
      dec[n] = 0;
      String up = (const char *)dec;
      int colon = up.indexOf(':');
      if (colon > 0) authAcc = checkPassword(up.substring(0, colon), up.substring(colon + 1));
    }
    return;
  }
  String tok = cookieToken();
  if (!tok.length()) return;
  for (auto &s : sessions) {
    if (s.tok == tok) {
      if (millis() - s.last > 7UL * 24 * 3600 * 1000) { s = {"", "", 0}; return; }   // 7 days idle
      Account *a = findAccount(s.user);
      if (a && a != &guest) { authAcc = a; s.last = millis(); }
      return;
    }
  }
}

// Refusal for the web UI: 401 = log in (no browser popup), 403 = logged in but not allowed.
static void deny() {
  if (authAcc) server.send(403, "text/plain", "You don't have permission for this");
  else server.send(401, "text/plain", "Log in to continue");
}

// Gate for handlers that are not about a specific path.
static bool need(uint8_t level) {
  checkAuth();
  trackClient(true);
  if (level == P_ADMIN ? isMasterReq() : baseLevel() >= level) return true;
  deny();
  return false;
}

// Gate for handlers that act on a path.
static bool needPath(int s, const String &path, uint8_t level) {
  checkAuth();
  trackClient(true);
  if (permFor(s, path) >= level) return true;
  deny();
  return false;
}
