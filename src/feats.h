// The apps that live inside the NAS and that not everybody needs (Gallery, Music, Share,
// Space, QuasiPets, Q Automate, Remote Stats, BTC etc., Weather): always listed in Apps, but OFF until the master turns them on, so a
// board uses no memory and no time for apps nobody opens.
// While one is off a gate answers for it, ahead of its own handlers: its page says it is
// off (with "Turn it on" for the master), its API answers 409, the guests' links of Share
// stop. Turning one on works at once (QuasiPets wakes up: its pets didn't age meanwhile).
// NVS "feat"/"on": one bit per app (the first 8; "on2": the next 8). /api/feat (GET: the list) and /api/feat?id=&on= (POST, master).
// Included by proc_nas.h before the apps.
#pragma once

namespace pets { static void begin(); static void stop(); }
namespace rst { static void stop(); }
namespace mkt { static void stop(); }
namespace wth { static void stop(); }
namespace trf { static void stop(); }
namespace ntf { static void stop(); }

namespace feat {

struct F { const char *id, *name, *pre[5]; };
static const F LIST[] = {
  {"gallery", "Gallery", {"/gallery", "/api/gal/", nullptr}},
  {"music", "Music", {"/music", "/api/mus/", nullptr}},
  {"share", "Share", {"/share", "/api/clip", "/api/share", "/S/", "/s/"}},
  {"space", "Space", {"/space", "/api/space/", nullptr}},
  {"pets", "QuasiPets", {"/pets", "/api/pets", nullptr}},
  {"auto", "Q Automate", {"/auto", "/api/auto", nullptr}},
  {"rstat", "Remote Stats", {"/rstat", "/api/rstat", nullptr}},
  {"btc", "BTC etc.", {"/btc", "/api/btc", nullptr}},
  {"weather", "Weather", {"/weather", "/api/wx", nullptr}},
  {"traffic", "Traffic", {"/traffic", "/api/trf", nullptr}},
  {"notify", "Notifications", {"/notify", "/api/ntf", "/n/", nullptr}},
};
static const int N = sizeof LIST / sizeof LIST[0];
enum { GALLERY, MUSIC, SHARE, SPACE, PETS, AUTO, RSTAT, MKT, WX, TRF, NTF };   // one bit each: 16 at most
static uint16_t mask = 0;
static bool loaded = false;

static void load() {
  if (loaded) return;
  prefs.begin("feat", true);
  mask = prefs.getUChar("on", 0) | (uint16_t)prefs.getUChar("on2", 0) << 8;   // (8 apps fitted "on" until 1.0.3)
  prefs.end();
  loaded = true;
}
static bool on(int i) { load(); return mask & (1 << i); }
static int find(const String &id) { for (int i = 0; i < N; i++) if (id == LIST[i].id) return i; return -1; }
static int ofUri(const String &uri) {
  for (int i = 0; i < N; i++)
    for (const char *p : LIST[i].pre)
      if (p && uri.startsWith(p)) return i;
  return -1;
}

static const char OFF_PAGE[] PROGMEM =   // small, filled in at each request: not gzipped (tools/gzpages.py)
  R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>%N%</title><link rel="stylesheet" href="/os/app.css?1">
<style>#xbtn{display:none!important}.card{background:var(--card);border-radius:14px;padding:16px;margin:12px 0;max-width:560px}</style></head>
<body><a href="/" style="color:var(--mut);text-decoration:none">&#8592; NAS</a>
<div class="card"><h2>%N% is off</h2><p>Apps that not everybody uses start off, so the board keeps its memory for the rest. The master turns them on from Apps.</p>
<div class="btns" id="b"></div></div>
<script src="/os/app.js?1"></script><script>
async function go(){const r=await fetch('/api/feat?id=%I%&on=1',{method:'POST'});if(r.ok)location.reload();else toast(await r.text(),1)}
function draw(){fetch('/api/me').then(r=>r.json()).then(j=>{document.getElementById('b').innerHTML=j.admin?'<button class="btn pri" onclick="go()">Turn it on</button>':'<p class="mut">Ask the master to turn it on.</p>'})}
window.onLogin=draw;shell('%N%').then(draw);
</script></body></html>)HTML";

class Gate : public RequestHandler {
 public:
  bool canHandle(WebServer &, HTTPMethod, const String &uri) override { int i = ofUri(uri); return i >= 0 && !on(i); }
  bool canRaw(WebServer &s, const String &uri) override { return canHandle(s, s.method(), uri); }
  void raw(WebServer &, const String &, HTTPRaw &) override {}   // the upload is dropped
  bool handle(WebServer &s, HTTPMethod, const String &uri) override {
    int i = ofUri(uri);
    if (uri.startsWith("/api/")) { s.send(409, "text/plain", String(LIST[i].name) + " is off: the master turns it on in Apps"); return true; }
    if (uri == LIST[i].pre[0]) {
      String p = FPSTR(OFF_PAGE);
      p.replace("%N%", LIST[i].name);
      p.replace("%I%", LIST[i].id);
      s.sendHeader("Cache-Control", "no-store");
      s.send(200, "text/html", p);
      return true;
    }
    s.send(404, "text/plain", String(LIST[i].name) + " is off");   // the guests' links of Share
    return true;
  }
};

static void set(int i, bool v) {
  load();
  if (on(i) == v) return;
  mask = v ? mask | (1 << i) : mask & ~(1 << i);
  prefs.begin("feat", false); prefs.putUChar("on", mask & 0xFF); prefs.putUChar("on2", mask >> 8); prefs.end();
  if (i == PETS) { if (v) pets::begin(); else pets::stop(); }
  if (i == RSTAT && !v) rst::stop();
  if (i == MKT && !v) mkt::stop();
  if (i == WX && !v) wth::stop();
  if (i == TRF && !v) trf::stop();
  if (i == NTF && !v) ntf::stop();
}

static void routes() {
  load();
  server.addHandler(new Gate());
  server.on("/api/feat", [] {
    if (server.method() == HTTP_POST) {
      if (!need(P_ADMIN)) return;
      int i = find(server.arg("id"));
      if (i < 0) { server.send(404, "text/plain", "No such app"); return; }
      set(i, server.arg("on") == "1");
      server.send(200, "text/plain", String(LIST[i].name) + (on(i) ? " is on" : " is off"));
      return;
    }
    String j = "{";
    for (int i = 0; i < N; i++) j += String(i ? "," : "") + "\"" + LIST[i].id + "\":" + (on(i) ? "true" : "false");
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", j + "}");
  });
}

}  // namespace feat
