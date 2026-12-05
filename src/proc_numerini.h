// App "Numerini" of QuasiOS: tiny calculations, a bit like a spreadsheet
// in miniature. Each number has a type (number, currency, percentage, date,
// time, plus the durations and day counts that come out of subtractions) and
// an optional short tag; the user taps numbers in the list to get a result
// (+ - x / of two, or a total of several), which is recomputed when a number
// changes. The phone does the maths;
// the board keeps the sheets as CSV files and shows the last line on screen.
//
// CSV, /.sys/numerini/<sheet>.csv:   Value,Tag,Formula
//   700.00 EUR,affitto,        (currencies by ISO code; old files with € $ £ still read)
//   10%,tasse cedolare,
//   70.00 EUR,tasse da pagare,[affitto] * [tasse cedolare]
//   12.00 EUR,,#1 / 12            (no tag: the cell is empty, formulas use #line)
// No quotes are ever needed: tags can't contain commas or quotes.
//
// Injection: tags allow only letters, digits, spaces and . _ ' - (first char a
// letter or digit, max 20 characters); a cell can therefore never start with
// = + - @ (spreadsheet formulas) nor contain < > (HTML). The board checks
// every saved sheet again (check()), the page checks every file it reads (a
// CSV made elsewhere: bad lines are skipped and the user is told), and the
// page always shows text as text.
// Included by main.cpp after app_common.h.
#pragma once
#include <algorithm>

namespace nm {

static const char *DIR = "/.sys/numerini";
static const size_t MAXBODY = 24 * 1024;
static const int MAXROWS = 300;

static String pathOf(const String &n) { return String(DIR) + "/" + n + ".csv"; }
static bool validSheet(const String &n) {
  if (!n.length() || n.length() > 32 || !isalnum((unsigned char)n[0])) return false;
  for (char c : n) if (!isalnum((unsigned char)c) && c != ' ' && c != '-' && c != '_' && (uint8_t)c < 0x80) return false;
  return true;
}

// ---- what a saved sheet may contain (the page writes exactly this) ----
static int cps(const String &s) { int n = 0; for (char c : s) n += ((uint8_t)c & 0xC0) != 0x80; return n; }   // characters, not bytes
static bool cleanChars(const String &s) {
  for (char c : s) if ((uint8_t)c < 0x20 || strchr("\"<>=@;`\\|{}", c)) return false;
  return true;
}
static bool tagOk(const String &t) {
  if (!t.length()) return true;   // the tag is optional
  if (cps(t) > 20) return false;
  uint8_t c0 = t[0];
  if (!(isalnum(c0) || c0 >= 0xC0)) return false;   // starts with a letter or digit (accented letters too)
  for (char c : t) if (!(isalnum((unsigned char)c) || (uint8_t)c >= 0x80 || strchr(" ._'-", c))) return false;
  for (int i = 0; i + 2 < (int)t.length(); i++) {   // no direction-changing characters (they hide what a name really says)
    uint8_t a = t[i], b = t[i + 1], c = t[i + 2];
    if (a == 0xE2 && ((b == 0x80 && ((c >= 0xAA && c <= 0xAE) || c == 0x8E || c == 0x8F)) || (b == 0x81 && c >= 0xA6 && c <= 0xA9))) return false;
  }
  return true;
}
static bool valueOk(const String &v) {
  if (v == "error") return true;
  if (!v.length() || v.length() > 32) return false;
  int i = v[0] == '-' ? 1 : 0;
  if (i >= (int)v.length() || !isdigit((unsigned char)v[i])) return false;   // a number, never a formula
  for (char c : v) if (!(isdigit((unsigned char)c) || isupper((unsigned char)c) || (uint8_t)c >= 0x80 || strchr(".-:% hdays$", c))) return false;   // A-Z: currency codes (700.00 USD)
  return true;
}
static bool formulaOk(const String &f) {
  if (!f.length()) return true;
  if (f.length() > 600 || !(f[0] == '[' || f[0] == '#' || f.startsWith("sum [") || f.startsWith("sum #"))) return false;
  return cleanChars(f);
}
static String check(const String &csv, int &rows) {   // "" = fine, else what is wrong
  rows = 0;
  int st = 0, line = 0;
  while (st < (int)csv.length()) {
    int e = csv.indexOf('\n', st);
    if (e < 0) e = csv.length();
    String l = csv.substring(st, e);
    st = e + 1;
    line++;
    if (l.endsWith("\r")) l.remove(l.length() - 1);
    if (line == 1) { if (l != "Value,Tag,Formula") return "bad header"; continue; }
    if (!l.length()) continue;
    int a = l.indexOf(','), b = a < 0 ? -1 : l.indexOf(',', a + 1);
    if (a < 0 || b < 0 || l.indexOf(',', b + 1) >= 0) return "line " + String(line) + ": needs 3 fields";
    String v = l.substring(0, a), t = l.substring(a + 1, b), f = l.substring(b + 1);
    if (!valueOk(v)) return "line " + String(line) + ": bad value";
    if (!tagOk(t)) return "line " + String(line) + ": bad tag";
    if (!formulaOk(f)) return "line " + String(line) + ": bad formula";
    if (++rows > MAXROWS) return "too many lines (max 300)";
  }
  return "";
}

// ---- the screen: the sheet's last line, big ----
static String cur, lcdVal, lcdTag;
static int nrows = 0;
static bool full = true;
static uint32_t drawAt = 0;
static void draw() {
  if (!hasScreen || !screenOn || !full) return;
  full = false;
  int k = K();
  gfx->fillScreen(RGB565_BLACK);
  String h = "NUMERINI" + String(cur.length() ? "  " + lcdStr(cur) : String(""));
  lcdText(h.substring(0, W / (6 * k)), 1, 1, k, k, C_MID, RGB565_BLACK);
  gfx->drawFastHLine(0, 10 * k, W, C_DIM);
  if (!lcdVal.length()) { lcdLine(cur.length() ? "empty sheet" : "open the app", H / 2 - 4 * k, C_FG); return; }
  String v = lcdStr(lcdVal), t = lcdStr(lcdTag);
  int sx = constrain(W / max(1, (int)v.length() * 6), k, 4 * k), sy = min(sx * 3 / 2, 5 * k);
  lcdText(v, (W - (int)v.length() * 6 * sx) / 2, 14 * k + (H - 36 * k - 8 * sy) / 2, sx, sy, C_HI, RGB565_BLACK);
  lcdLine(t, H - 20 * k, C_FG);
  lcdLine(String(nrows) + (nrows == 1 ? " number" : " numbers"), H - 9 * k, C_DIM);
}

#include "numerini_html.h"

static void listSheets(std::vector<String> &out) {
  out.clear();
  File d = appCanSave() ? appFS().open(DIR) : File();
  for (File f = d ? d.openNextFile() : File(); f && out.size() < 60; f = d.openNextFile()) {
    String n = baseName(f.name());
    if (!f.isDirectory() && n.endsWith(".csv") && validSheet(n.substring(0, n.length() - 4))) out.push_back(n.substring(0, n.length() - 4));
    f.close();
  }
  if (d) d.close();
  std::sort(out.begin(), out.end(), [](const String &a, const String &b) { return a.compareTo(b) < 0; });
}

static void start() {
  cur = lcdVal = lcdTag = "";
  nrows = 0;
  if (appCanSave()) mkdirs(appFS(), DIR);
  server.on("/", [] { trackClient(); sendGz("text/html", PAGE_GZ, PAGE_GZ_LEN); });
  server.on("/api/num/list", HTTP_GET, [] {
    if (!need(P_READ)) return;
    std::vector<String> l;
    listSheets(l);
    String j = "[";
    for (size_t i = 0; i < l.size(); i++) j += (i ? ",\"" : "\"") + jsonEsc(l[i]) + "\"";
    server.send(200, "application/json", j + "]");
  });
  server.on("/api/num/get", HTTP_GET, [] {
    if (!need(P_READ)) return;
    String s = server.arg("s");
    File f = validSheet(s) && appCanSave() ? appFS().open(pathOf(s), "r") : File();
    if (!f) { server.send(404, "text/plain", "Sheet not found"); return; }
    if (f.size() > MAXBODY * 2) { f.close(); server.send(413, "text/plain", "This file is too big for Numerini"); return; }
    if (server.arg("dl") == "1") server.sendHeader("Content-Disposition", "attachment; filename=\"" + s + ".csv\"");
    server.sendHeader("X-Content-Type-Options", "nosniff");
    server.streamFile(f, "text/csv; charset=utf-8");   // never shown as a web page
    f.close();
  });
  server.on("/api/num/save", HTTP_POST, [] {
    if (!need(P_WRITE)) return;
    if (!appCanSave()) { server.send(409, "text/plain", "No microSD and no internal memory: nowhere to save"); return; }
    String s = server.arg("s");
    const String &body = server.arg("plain");
    if (!validSheet(s)) { server.send(400, "text/plain", "Sheet name: letters, digits, spaces, - and _ (max 32)"); return; }
    if (body.length() > MAXBODY) { server.send(413, "text/plain", "The sheet is too long"); return; }
    int rows;
    String bad = check(body, rows);
    if (bad.length()) { server.send(400, "text/plain", "Not saved: " + bad); return; }
    String tmp = pathOf(s) + ".new";
    File f = appFS().open(tmp, "w");
    size_t w = f ? f.print(body) : 0;
    if (f) f.close();
    if (w != body.length()) { appFS().remove(tmp); server.send(507, "text/plain", "Can't write on the card (full?)"); return; }
    appFS().remove(pathOf(s));
    if (!appFS().rename(tmp, pathOf(s))) { server.send(507, "text/plain", "Can't save the sheet on the card"); return; }   // the data stays in the .new file
    storeChanged();
    cur = s; nrows = rows;
    lcdVal = server.arg("lv").substring(0, 24);   // the last line, as the phone shows it
    lcdTag = server.arg("lt").substring(0, 40);
    full = true;
    server.send(200, "text/plain", "");
  });
  server.on("/api/num/show", HTTP_POST, [] {      // the sheet the phone has open
    if (!need(P_READ)) return;
    cur = validSheet(server.arg("s")) ? server.arg("s") : String("");
    nrows = constrain(server.arg("n").toInt(), 0, MAXROWS);
    lcdVal = server.arg("lv").substring(0, 24);
    lcdTag = server.arg("lt").substring(0, 40);
    full = true;
    server.send(200, "text/plain", "");
  });
  server.on("/api/num/del", HTTP_POST, [] {
    if (!need(P_WRITE)) return;
    String s = server.arg("s");
    if (!validSheet(s) || !appCanSave() || !appFS().remove(pathOf(s))) { server.send(404, "text/plain", "Sheet not found"); return; }
    storeChanged();
    if (s == cur) { cur = lcdVal = lcdTag = ""; nrows = 0; full = true; }
    server.send(200, "text/plain", "Sheet deleted");
  });
  server.on("/api/num/ren", HTTP_POST, [] {
    if (!need(P_WRITE)) return;
    String s = server.arg("s"), to = server.arg("to");
    to.trim();
    if (!validSheet(s) || !validSheet(to)) { server.send(400, "text/plain", "Sheet name: letters, digits, spaces, - and _ (max 32)"); return; }
    if (s == to) { server.send(200, "text/plain", "Renamed"); return; }
    bool caseOnly = s.equalsIgnoreCase(to);   // the card doesn't tell "Bills" from "bills": go through another name
    if (!appCanSave() || (!caseOnly && appFS().exists(pathOf(to)))) { server.send(409, "text/plain", "A sheet with this name exists"); return; }
    String tmp = String(DIR) + "/.ren.tmp";
    if (caseOnly) appFS().remove(tmp);
    if (caseOnly ? !(appFS().rename(pathOf(s), tmp) && appFS().rename(tmp, pathOf(to))) : !appFS().rename(pathOf(s), pathOf(to))) {
      server.send(404, "text/plain", "Sheet not found"); return;
    }
    if (s == cur) { cur = to; full = true; }
    server.send(200, "text/plain", "Renamed");
  });
  full = true;
}

static void tick() { if (millis() - drawAt >= 200) { drawAt = millis(); draw(); } }
static void stop() { cur = lcdVal = lcdTag = ""; }
static void redraw() { full = true; }

}  // namespace nm
