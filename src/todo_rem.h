// The To Do reminders on the home: the items of the To Do lists (proc_checklist.h, files
// /.sys/checklists/*.md) that have a due date, aren't ticked and whose day to be reminded has
// come (todo_dates.h). They show with the app closed:
//  - on the board's screen: one more page in the round (dashboard page 13), one item at a
//    time, 5 s each: the item big, and when it's due ("TOMORROW", "OVERDUE: 2 DAYS AGO")
//    at the bottom, red when overdue, yellow today;
//  - on the phone: a card on the home page (/api/todo).
// The lists are read again every 5 minutes, when the day changes, when the To Do app saved
// and when files change (storeChanged): some 30 short lines in RAM at most.
// Included by proc_nas.h after traffic.h.
#pragma once
#include <algorithm>
#include "todo_dates.h"

namespace tdr {

struct Rem { String t, list; int32_t due; };
static const int MAXREM = 30;
static std::vector<Rem> rems;
static int32_t day = 0;                        // the day the reminders were picked for
static uint32_t scanAt = 0;
static bool dirty = true;
static uint8_t idx = 0;
static uint32_t drawnStamp = 1, gen = 2;       // gen: a new pick (the screen draws again)

// The Backup app (proc_backup.h): when the last backup is older than the days chosen there, one
// more reminder. Who never made one is not bothered.
static void backupDue() {
  prefs.begin("backup", true);
  uint32_t last = prefs.isKey("last") ? prefs.getUInt("last", 0) : 0;
  int every = prefs.isKey("every") ? prefs.getUShort("every", 30) : 30;
  prefs.end();
  struct tm t;
  time_t w = last;
  if (!last || !every || !localtime_r(&w, &t)) return;
  int32_t due = tdd::days(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday) + every;
  if (day >= due) rems.push_back({"Back up the microSD", "Backup", due});
}
static void scan() {
  dirty = false;
  scanAt = millis() | 1;
  day = tdd::today();
  rems.clear();
  gen++;
  if (!day || !appCanSave()) return;          // no date yet: nothing is due
  backupDue();
  File d = appFS().open("/.sys/checklists");
  if (!d) return;
  for (File f = d.openNextFile(); f; f = d.openNextFile()) {
    String n = baseName(f.name());
    if (!f.isDirectory() && n.endsWith(".md")) {
      n.remove(n.length() - 3);
      while (f.available() && (int)rems.size() < MAXREM) {
        String l = f.readStringUntil('\n');
        l.trim();
        if (l.length() < 6 || l[0] != '-' || l[2] != '[' || l[4] != ']' || l[3] != ' ') continue;   // to do, not ticked
        String t = l.substring(6);
        int32_t due, from;
        tdd::split(t, due, from);
        if (!due || day < tdd::showFrom(due, from) || !t.length()) continue;
        rems.push_back({t.substring(0, 80), n, due});
      }
    }
    f.close();
  }
  d.close();
  std::sort(rems.begin(), rems.end(), [](const Rem &a, const Rem &b) { return a.due < b.due; });   // the most urgent first
  if (idx >= rems.size()) idx = 0;
}
static void changed() { dirty = true; }
static uint32_t seenGen = 0;
static void tick() {
  bool files = seenGen != storeGen && millis() - scanAt > 10000UL;   // a file changed (the network drive, the explorer): at most every 10 s
  if (files || dirty || !scanAt || millis() - scanAt > 300000UL || (day != tdd::today())) { seenGen = storeGen; scan(); }
}
static void stop() { rems.clear(); rems.shrink_to_fit(); scanAt = 0; dirty = true; idx = 0; drawnStamp = 1; }

// ---------------------------------------------------------------- on the screen (dashboard page 13)
static bool pageOn() { return hasScreen && !rems.empty(); }
static void first() { idx = 0; }
static bool next() { if (idx + 1 < rems.size()) { idx++; return true; } return false; }   // false after the last
static bool nextWrap() { if (rems.size() < 2) return false; idx = (idx + 1) % rems.size(); return true; }

// The words of s in lines of at most cols characters; false if it doesn't all fit in
// maxLines (then the lines hold what fits, a word longer than a line cut)
static bool wrapLines(const String &s, int cols, String *out, int maxLines, int &n) {
  n = 0;
  String line;
  bool whole = true;
  int i = 0;
  while (i < (int)s.length()) {
    int j = s.indexOf(' ', i);
    if (j < 0) j = s.length();
    String w = s.substring(i, j);
    i = j + 1;
    if (!w.length()) continue;
    if ((int)w.length() > cols) { w = w.substring(0, cols); whole = false; }
    if (!line.length()) line = w;
    else if ((int)(line.length() + 1 + w.length()) <= cols) line += " " + w;
    else {
      if (n == maxLines) return false;
      out[n++] = line;
      line = w;
    }
  }
  if (line.length()) {
    if (n == maxLines) return false;
    out[n++] = line;
  }
  return whole;
}
static void draw(bool force) {
  if (rems.empty()) return;
  if (idx >= rems.size()) idx = 0;
  uint32_t stamp = gen * 64 + idx;
  if (!force && stamp == drawnStamp) return;
  drawnStamp = stamp;
  int k = K();
  const Rem &r = rems[idx];
  gfx->fillScreen(RGB565_BLACK);
  // on top: "TO DO", the list, how many
  String hd = "TO DO " + lcdStr(r.list), nn = rems.size() > 1 ? String(idx + 1) + "/" + String(rems.size()) : String("");
  hd.toUpperCase();
  int maxc = (W - 2 - (int)nn.length() * 6 * k) / (6 * k) - 1;
  if ((int)hd.length() > maxc) hd = hd.substring(0, max(0, maxc));
  lcdText(hd, 1, 1, k, k, C_DIM, RGB565_BLACK);
  if (nn.length()) lcdText(nn, W - (int)nn.length() * 6 * k - 1, 1, k, k, C_MID, RGB565_BLACK);
  // at the bottom: when, big, coloured
  int32_t d = r.due - day;
  String w = tdd::when(r.due, day);
  uint16_t wc = d < 0 ? RGB565_RED : d == 0 ? RGB565_YELLOW : C_FG;
  int sy = 2 * k, sx = max(1, min(sy, (W - 4) / max(1, (int)w.length() * 6)));
  gfx->setTextSize(sx, sy);
  gfx->setTextColor(wc);
  gfx->setCursor((W - (int)w.length() * 6 * sx) / 2, H - 8 * sy - 1);
  gfx->print(w);
  // in the middle: the item, as big as fits in up to 3 lines
  int top = 10 * k, bot = H - 8 * sy - 3 * k, avail = bot - top;
  String t = lcdStr(r.t), ln[3];
  int s = 3 * k, n = 0;
  for (; s > 1; s--) {                         // the biggest size where all of it fits
    int rows = min(3, avail / (9 * s));
    if (rows >= 1 && wrapLines(t, (W - 4) / (6 * s), ln, rows, n)) break;
  }
  if (s == 1) wrapLines(t, (W - 4) / 6, ln, min(3, max(1, avail / 9)), n);   // the smallest: what fits
  int y = top + (avail - n * 9 * s) / 2;
  for (int q = 0; q < n; q++, y += 9 * s)
    lcdText(ln[q], (W - (int)ln[q].length() * 6 * s) / 2, y, s, s, C_HI, RGB565_BLACK);
}

// ---------------------------------------------------------------- the phone's home (/api/todo)
static void routes() {
  server.on("/api/todo", HTTP_GET, [] {
    if (!need(P_READ)) return;
    tick();
    String j = "{\"today\":\"" + tdd::fmt(day) + "\",\"r\":[";
    for (size_t i = 0; i < rems.size(); i++)
      j += String(i ? "," : "") + "{\"t\":\"" + jsonEsc(rems[i].t) + "\",\"l\":\"" + jsonEsc(rems[i].list) + "\",\"du\":\"" + tdd::fmt(rems[i].due) +
           "\",\"w\":\"" + tdd::when(rems[i].due, day) + "\",\"d\":" + String(rems[i].due - day) + "}";
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", j + "]}");
  });
}

}  // namespace tdr

static void todoChanged() { tdr::changed(); }   // the To Do app saved a list
