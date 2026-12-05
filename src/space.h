// "Space", part of the NAS (it runs together with it, like Share and QuasiPets):
// what fills the microSD (or the internal memory). The board only walks the folders,
// a little at every loop (the NAS keeps answering), and writes the list of the files
// it found (size, date, path) to /.sys/space/<store>.tsv. The phone does the rest:
// the folders' totals, the biggest files, the kinds (photos, videos...), and the
// duplicates (same size, then the same content: it reads them through /raw and
// compares their checksums). Deleting goes through the NAS (/api/del, to the Trash
// or for good) with its usual checks.
// The walk sees what the account that started it may see (its folder rules), never
// the hidden names (/.sys...). One walk at a time.
// Included by proc_nas.h, before the NAS process.
#pragma once

namespace spc {

static const char *DIR = "/.sys/space";
static String outPath(int s) { return String(DIR) + "/" + String(s) + ".tsv"; }

static bool run = false;
static int st = 0;                        // the store being walked
static String user;                       // whose rights ("*" = not logged in)
static std::vector<String> todo;          // folders still to open
static File dir, out;
static String cur;                        // the folder being read
static uint32_t nFiles = 0, at = 0, lastAsk = 0;
static uint64_t nBytes = 0, trash = 0;
static String doneUser;                   // the last finished walk: whose, which store
static int doneStore = -1;

static const Account *acc() { return user == "*" ? &guest : findAccount(user); }
static void finish(bool ok) {
  if (dir) dir.close();
  if (out) out.close();
  todo.clear(); todo.shrink_to_fit();
  run = false;
  cur = "";
  if (ok) { doneUser = user; doneStore = st; at = clockValid() ? (uint32_t)time(nullptr) : 0; }
  else appFS().remove(outPath(st));
}
static uint64_t dirBytes(fs::FS *fsys, const String &p, int depth) {   // the Trash's size (master)
  uint64_t n = 0;
  File d = fsys->open(p);
  if (!d || !d.isDirectory()) return 0;
  for (File c = d.openNextFile(); c; c = d.openNextFile()) {
    if (c.isDirectory()) { if (depth < 12) n += dirBytes(fsys, String(c.path()), depth + 1); }
    else n += c.size();
    c.close();
  }
  d.close();
  return n;
}
static void start(int s) {
  if (run) finish(false);
  st = s;
  user = authAcc ? authAcc->name : String("*");
  mkdirs(appFS(), DIR);
  out = appFS().open(outPath(s), "w");
  if (!out) return;
  todo.clear();
  todo.push_back("/");
  nFiles = 0; nBytes = 0; trash = 0;
  run = true;
  lastAsk = millis();
  doneStore = -1;
  if (isMasterReq()) trash = dirBytes(store(s), "/.sys/trash", 0);
}
// A little of the walk: at most ~25 ms per loop.
static void tick() {
  if (!run) return;
  if (millis() - lastAsk > 600000) { finish(false); return; }   // nobody looks any more (10 min): stop
  fs::FS *fsys = store(st);
  const Account *a = acc();
  if (!fsys || !a || !out) { finish(false); return; }
  uint32_t t0 = millis();
  while (millis() - t0 < 25) {
    if (!dir) {
      if (todo.empty()) { finish(true); return; }
      cur = todo.back();
      todo.pop_back();
      dir = fsys->open(cur);
      if (!dir || !dir.isDirectory()) { if (dir) dir.close(); continue; }
    }
    File c = dir.openNextFile();
    if (!c) { dir.close(); continue; }
    String n = baseName(c.name()), p = (cur == "/" ? "" : cur) + "/" + n;
    bool isDir = c.isDirectory();
    uint32_t size = isDir ? 0 : c.size();
    time_t mt = isDir ? 0 : c.getLastWrite();
    c.close();
    if (!n.length() || n[0] == '.' || n.indexOf('\t') >= 0 || n.indexOf('\n') >= 0) continue;   // hidden: the system's
    if (isDir) {
      if (todo.size() < 4000 && seesOf(a, st, p)) todo.push_back(p);
      continue;
    }
    uint8_t lv = permOf(a, st, p);
    if (lv < P_READ) continue;
    out.printf("%lu\t%lu\t%d\t", (unsigned long)size, (unsigned long)mt, lv >= P_WRITE ? 1 : 0);
    out.print(p);
    out.print('\n');
    nFiles++;
    nBytes += size;
  }
}

#include "space_html.h"

static void routes() {
  server.on("/space", [] { trackClient(); sendGz("text/html", SPACE_PAGE_GZ, SPACE_PAGE_GZ_LEN); });
  server.on("/api/space/scan", HTTP_POST, [] {
    if (!need(P_READ)) return;
    int s = server.arg("s").toInt() == 1 ? 1 : 0;
    if (!store(s)) { server.send(409, "text/plain", s ? "No internal memory" : "No microSD in the board"); return; }
    if (!appCanSave()) { server.send(507, "text/plain", "Nowhere to write the list"); return; }
    String me = authAcc ? authAcc->name : String("*");
    if (run && user != me && !isMasterReq() && millis() - lastAsk < 60000) {
      server.send(409, "text/plain", "Someone else is looking at the space now: try again in a minute"); return;
    }
    start(s);
    server.send(run ? 200 : 507, "text/plain", run ? "Looking..." : "Can't write on the card");
  });
  server.on("/api/space/state", HTTP_GET, [] {
    if (!need(P_READ)) return;
    String me = authAcc ? authAcc->name : String("*");
    bool mine = (run ? user : doneUser) == me;
    if (run && mine) lastAsk = millis();
    int s = server.arg("s").toInt() == 1 ? 1 : 0;
    uint64_t tot = 0, used = 0;
    storeUsage(s, tot, used);
    server.send(200, "application/json", "{\"run\":" + String(run && mine ? 1 : 0) + ",\"busy\":" + String(run && !mine ? 1 : 0) +
                ",\"files\":" + String(nFiles) + ",\"bytes\":" + String((double)nBytes, 0) + ",\"cur\":\"" + jsonEsc(mine ? cur : String("")) +
                "\",\"ready\":" + String(!run && doneUser == me && doneStore == s ? 1 : 0) + ",\"at\":" + String(at) +
                ",\"tot\":" + String((double)tot, 0) + ",\"used\":" + String((double)used, 0) +
                ",\"trash\":" + String((double)(isMasterReq() ? trash : 0), 0) + "}");
  });
  server.on("/api/space/list", HTTP_GET, [] {   // the list of the last walk: only to whom made it
    if (!need(P_READ)) return;
    String me = authAcc ? authAcc->name : String("*");
    int s = server.arg("s").toInt() == 1 ? 1 : 0;
    if (run || doneUser != me || doneStore != s) { server.send(409, "text/plain", "Look at the space first"); return; }
    File f = appFS().open(outPath(s), "r");
    if (!f) { server.send(404, "text/plain", "Look at the space first"); return; }
    server.sendHeader("Cache-Control", "no-store");
    server.streamFile(f, "text/plain; charset=utf-8");
    f.close();
  });
}

}  // namespace spc
