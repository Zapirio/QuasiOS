// "Weather", part of the NAS (it runs together with it, like BTC etc.): the weather now and the
// next days for a place, on the board's screen and on its page. Off until the master turns it
// on (feats.h).
//
// Where it comes from: Open-Meteo (open-meteo.com: free, no account, no key; data CC BY 4.0).
// Two ways, the same answer read the same way:
//  - the board asks by itself, over HTTPS, when it is on a Wi-Fi with internet (Network). The
//    call waits its turn at netgate.h: one HTTPS call at a time in all of QuasiOS (BTC etc.,
//    Q Automate, the update), and only with memory to spare (a free block of 50 KB for TLS and
//    80 KB in all), so it can't take the memory the NAS and its pages need;
//  - without internet (the board's own hotspot, or its calls failing): a phone or computer that
//    has a page of the NAS open, and internet of its own (e.g. mobile data), asks Open-Meteo and
//    gives the answer to the board (/api/wx/need, /api/wx/feed). The board checks it (the place,
//    the size) and keeps only the numbers.
// The place is chosen on the page (Open-Meteo's search, asked by the phone): the board stores
// its name and coordinates only.
//
// On the screen (proc_nas.h, dashboard page 11): one day at a time, 5 s each: TODAY (the
// temperature now, what the sky does, highest and lowest), TOMORROW and the day after, by its
// name (highest, lowest, the chance of rain), each with an icon drawn by hand and the place. "Among the
// pages": one more page in the round; "Always": the screen shows only it (with BTC etc. also
// "always": one after the other).
// RAM: some 100 bytes of numbers; while the board asks, the TLS (~45 KB) and the answer
// (~2 KB) for a few seconds, then nothing.
//
// NVS "wx": n (place), la, lo (coordinates), scr (0 off 1 among the pages 2 always), keep,
// ev (refresh every 15 / 30 / 60 min), unit (0 Celsius, 1 Fahrenheit).
// Included by proc_nas.h after market.h.
#pragma once
#include "netgate.h"

namespace wth {

static const uint8_t EVERY[] = {15, 30, 60};   // minutes between two readings
static const int ND = 4;                       // days: today and the next 3

struct Day { int16_t code = -1; float hi = NAN, lo = NAN; int8_t rain = -1; uint8_t wd = 0; };   // wd: 0 = Sunday
struct Now {
  float t = NAN, feel = NAN, wind = NAN;
  int8_t hum = -1;
  int16_t code = -1;
  bool day = true;
  Day d[ND];
  uint8_t nd = 0;
  uint32_t at = 0;                             // millis of the data (0 = none yet)
  uint8_t src = 0;                             // 0 the board asked, 1 a phone gave it
};
static Now cur;
static String place, la, lo;
static uint8_t scr = 1, keep = 1, ev = 1, unit = 0;
static bool loaded = false;
static String err;                             // the last failure, for the page and the screen
static uint8_t fails = 0;                      // failures in a row of the board's own calls
static uint32_t tried = 0, fedAt = 0;          // the last call started; the last answer given by a phone
static uint32_t drawnStamp = 1;

static bool online() { return netState == NET_STA && WiFi.isConnected(); }
static uint32_t everyMs() { return EVERY[ev] * 60000UL; }
static bool stale() { return !cur.at || millis() - cur.at >= everyMs(); }

// ---------------------------------------------------------------- settings
static void load() {
  if (loaded) return;
  prefs.begin("wx", true);
  place = prefs.getString("n", ""); la = prefs.getString("la", ""); lo = prefs.getString("lo", "");
  scr = prefs.getUChar("scr", 1); keep = prefs.getUChar("keep", 1); ev = prefs.getUChar("ev", 1); unit = prefs.getUChar("unit", 0);
  prefs.end();
  if (scr > 2) scr = 1;
  if (ev > 2) ev = 1;
  if (unit > 1) unit = 0;
  loaded = true;
}
static void save() {
  prefs.begin("wx", false);
  prefs.putString("n", place); prefs.putString("la", la); prefs.putString("lo", lo);
  prefs.putUChar("scr", scr); prefs.putUChar("keep", keep); prefs.putUChar("ev", ev); prefs.putUChar("unit", unit);
  prefs.end();
}
static bool coordOk(const String &s, float lim) {   // "-12.3456": a number, within +-lim
  if (!s.length() || s.length() > 12) return false;
  for (char c : s) if (!isdigit((unsigned char)c) && c != '.' && c != '-') return false;
  float v = s.toFloat();
  return v >= -lim && v <= lim;
}
static String url() {
  return "https://api.open-meteo.com/v1/forecast?latitude=" + la + "&longitude=" + lo +
         "&current=temperature_2m,relative_humidity_2m,apparent_temperature,is_day,weather_code,wind_speed_10m"
         "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max"
         "&timezone=auto&forecast_days=" + String(ND) + (unit ? "&temperature_unit=fahrenheit" : "");
}

// ---------------------------------------------------------------- reading Open-Meteo's answer
// "key": number, looked for between from and to (null or missing: false)
static bool num(const String &j, const char *key, float &v, int from, int to) {
  String k = String("\"") + key + "\":";
  int i = j.indexOf(k, from);
  if (i < 0 || i > to) return false;
  const char *p = j.c_str() + i + k.length();
  char *e;
  double d = strtod(p, &e);
  if (e == p) return false;
  v = (float)d;
  return true;
}
// "key":[1.5,null,...] between from and to: up to max numbers (null = NAN)
static int arr(const String &j, const char *key, float *out, int max, int from, int to) {
  String k = String("\"") + key + "\":[";
  int i = j.indexOf(k, from);
  if (i < 0 || i > to) return 0;
  const char *p = j.c_str() + i + k.length();
  int n = 0;
  while (*p && *p != ']' && n < max) {
    if (*p == ',' || *p == ' ') { p++; continue; }
    if (!strncmp(p, "null", 4)) { out[n++] = NAN; p += 4; continue; }
    char *e;
    double d = strtod(p, &e);
    if (e == p) break;
    out[n++] = (float)d;
    p = e;
  }
  return n;
}
static uint8_t weekday(int y, int m, int d) {  // 0 = Sunday (Sakamoto)
  static const int T[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 3) y--;
  return (y + y / 4 - y / 100 + y / 400 + T[(m - 1) % 12] + d) % 7;
}
// The answer -> cur (only if it is whole and for this place); false with the reason in e.
static bool parse(const String &b, String &e) {
  float v;
  if (!num(b, "latitude", v, 0, b.length()) || fabsf(v - la.toFloat()) > 0.6f) { e = "the answer is not for this place"; return false; }
  if (!num(b, "longitude", v, 0, b.length()) || fabsf(v - lo.toFloat()) > 0.6f) { e = "the answer is not for this place"; return false; }
  int c = b.indexOf("\"current\":{"), ce = c < 0 ? -1 : b.indexOf('}', c);
  int d = b.indexOf("\"daily\":{"), de = d < 0 ? -1 : b.indexOf('}', d);
  if (c < 0 || ce < 0 || d < 0 || de < 0) { e = "the answer has no weather in it"; return false; }
  Now n;
  if (!num(b, "temperature_2m", n.t, c, ce)) { e = "the answer has no temperature"; return false; }
  num(b, "apparent_temperature", n.feel, c, ce);
  num(b, "wind_speed_10m", n.wind, c, ce);
  if (num(b, "relative_humidity_2m", v, c, ce)) n.hum = constrain((int)lroundf(v), 0, 100);
  if (num(b, "weather_code", v, c, ce)) n.code = (int16_t)v;
  if (num(b, "is_day", v, c, ce)) n.day = v > 0.5f;
  float code[ND], hi[ND], lw[ND], rain[ND];
  int k = arr(b, "weather_code", code, ND, d, de);
  arr(b, "temperature_2m_max", hi, ND, d, de);
  arr(b, "temperature_2m_min", lw, ND, d, de);
  int nr = arr(b, "precipitation_probability_max", rain, ND, d, de);
  int t = b.indexOf("\"time\":[", d);              // the days' dates: their names
  for (int i = 0; i < k; i++) {
    n.d[i].code = isnan(code[i]) ? -1 : (int16_t)code[i];
    n.d[i].hi = hi[i]; n.d[i].lo = lw[i];
    n.d[i].rain = i < nr && !isnan(rain[i]) ? (int8_t)constrain((int)rain[i], 0, 100) : -1;
  }
  // the dates: "time":["2026-12-08","2026-12-09",...]
  if (t >= 0 && t < de) {
    int p = t + 8;
    for (int i = 0; i < k; i++) {
      int a = b.indexOf('"', p);
      if (a < 0 || a > de) break;
      String s = b.substring(a + 1, a + 11);
      if (s.length() == 10 && s[4] == '-' && s[7] == '-') n.d[i].wd = weekday(s.substring(0, 4).toInt(), s.substring(5, 7).toInt(), s.substring(8, 10).toInt());
      int z = b.indexOf('"', a + 1);
      if (z < 0) break;
      p = z + 1;
    }
  }
  n.nd = k;
  n.at = millis() | 1;
  cur = n;
  return true;
}

// ---------------------------------------------------------------- the board's own call (netgate.h: a task)
static netgate::Job *job = nullptr;
static void abandon() { netgate::drop(job); }
static void got(netgate::Job *j) {
  String e;
  if (j->code == 200 && parse(j->body, e)) { cur.src = 0; err = ""; fails = 0; return; }
  if (j->code != 200) e = netgate::errText(j->code, "Open-Meteo");
  err = e;
  if (fails < 10) fails++;
}

// ---------------------------------------------------------------- the loop (from the NAS)
static void tick() {
  if (!feat::on(feat::WX)) return;
  load();
  if (scr == 2 && keep && hasScreen && place.length()) screenKeep();   // "always": the screen stays on
  if (netgate::done(job)) { got(job); delete job; job = nullptr; }
  if (job || !place.length() || !online() || !stale()) return;
  uint32_t wait = fails ? min(120000UL * fails, 600000UL) : 60000UL;   // after a failure: 2, 4, ... up to 10 minutes
  if (tried && millis() - tried < wait) return;
  if ((job = netgate::get(netgate::WX, url(), 12000))) tried = millis() | 1;   // (not now: its turn, or memory, at the next tick)
}
// A phone may give the weather: when the board has none fresh and can't ask by itself.
static bool needFeed() {
  return feat::on(feat::WX) && place.length() && !job && stale() && (!online() || fails >= 2) && (!fedAt || millis() - fedAt > 60000);
}

// ---------------------------------------------------------------- on the screen (dashboard page 11)
static uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
enum { I_SUN, I_PART, I_CLOUD, I_FOG, I_DRIZZLE, I_RAIN, I_SNOW, I_STORM };
static uint8_t kindOf(int c) {                 // WMO weather codes
  if (c < 0) return I_CLOUD;
  if (c == 0) return I_SUN;
  if (c <= 2) return I_PART;
  if (c == 3) return I_CLOUD;
  if (c == 45 || c == 48) return I_FOG;
  if (c >= 51 && c <= 57) return I_DRIZZLE;
  if ((c >= 61 && c <= 67) || (c >= 80 && c <= 82)) return I_RAIN;
  if ((c >= 71 && c <= 77) || c == 85 || c == 86) return I_SNOW;
  if (c >= 95) return I_STORM;
  return I_CLOUD;
}
static const char *label(int c) {
  switch (c) {
    case 0: return "CLEAR";
    case 1: return "MOSTLY CLEAR";
    case 2: return "PARTLY CLOUDY";
    case 3: return "CLOUDY";
    case 45: case 48: return "FOG";
    case 51: case 53: case 55: return "DRIZZLE";
    case 56: case 57: return "FREEZING DRIZZLE";
    case 61: return "LIGHT RAIN";
    case 63: return "RAIN";
    case 65: return "HEAVY RAIN";
    case 66: case 67: return "FREEZING RAIN";
    case 71: return "LIGHT SNOW";
    case 73: return "SNOW";
    case 75: return "HEAVY SNOW";
    case 77: return "SNOW GRAINS";
    case 80: case 81: return "SHOWERS";
    case 82: return "HEAVY SHOWERS";
    case 85: case 86: return "SNOW SHOWERS";
    case 95: return "THUNDERSTORM";
    case 96: case 99: return "STORM, HAIL";
  }
  return "";
}
static void sun(int cx, int cy, int s) {
  uint16_t c = rgb(250, 200, 40);
  gfx->fillCircle(cx, cy, max(2, s * 22 / 100), c);
  int r1 = s * 31 / 100, r2 = s * 45 / 100;
  for (int i = 0; i < 8; i++) {
    float a = i * PI / 4;
    int x1 = cx + cosf(a) * r1, y1 = cy + sinf(a) * r1, x2 = cx + cosf(a) * r2, y2 = cy + sinf(a) * r2;
    gfx->drawLine(x1, y1, x2, y2, c);
    if (s >= 36) { gfx->drawLine(x1 + 1, y1, x2 + 1, y2, c); gfx->drawLine(x1, y1 + 1, x2, y2 + 1, c); }
  }
}
static void moon(int cx, int cy, int s) {
  int r = max(3, s * 30 / 100);
  gfx->fillCircle(cx, cy, r, rgb(230, 230, 190));
  gfx->fillCircle(cx + r * 55 / 100, cy - r * 35 / 100, r * 85 / 100, RGB565_BLACK);
}
static void cloud(int cx, int cy, int s, uint16_t c) {   // about s wide, s/2 high, centred
  gfx->fillCircle(cx - s * 20 / 100, cy + s * 2 / 100, s * 17 / 100, c);
  gfx->fillCircle(cx + s * 4 / 100, cy - s * 8 / 100, s * 23 / 100, c);
  gfx->fillCircle(cx + s * 25 / 100, cy + s * 4 / 100, s * 15 / 100, c);
  gfx->fillRoundRect(cx - s * 37 / 100, cy + s * 2 / 100, s * 77 / 100, max(2, s * 17 / 100), s * 8 / 100, c);
}
static void icon(uint8_t kind, int cx, int cy, int s, bool night) {   // in a square of side s
  uint16_t light = rgb(215, 220, 230), dark = rgb(130, 136, 150), blue = rgb(80, 160, 255);
  switch (kind) {
    case I_SUN: night ? moon(cx, cy, s) : sun(cx, cy, s); break;
    case I_PART:
      if (night) moon(cx - s * 14 / 100, cy - s * 14 / 100, s * 70 / 100); else sun(cx - s * 14 / 100, cy - s * 14 / 100, s * 70 / 100);
      cloud(cx + s * 8 / 100, cy + s * 12 / 100, s * 75 / 100, light);
      break;
    case I_CLOUD:
      cloud(cx + s * 12 / 100, cy - s * 10 / 100, s * 60 / 100, dark);
      cloud(cx - s * 2 / 100, cy + s * 6 / 100, s * 85 / 100, light);
      break;
    case I_FOG:
      for (int i = 0; i < 4; i++)
        gfx->fillRoundRect(cx - s * 40 / 100 + (i & 1) * s * 6 / 100, cy - s * 26 / 100 + i * s * 16 / 100, s * 74 / 100, max(2, s * 7 / 100), max(1, s * 3 / 100), light);
      break;
    default: {                                  // something falls from a cloud
      cloud(cx, cy - s * 12 / 100, s * 85 / 100, kind == I_STORM || kind == I_RAIN ? dark : light);
      int y0 = cy + s * 16 / 100;
      if (kind == I_SNOW) {
        int r = max(1, s * 3 / 100);
        for (int i = 0; i < 3; i++) for (int j = 0; j < 2; j++) gfx->fillCircle(cx - s * 20 / 100 + i * s * 20 / 100 + j * s * 8 / 100, y0 + j * s * 14 / 100, r, RGB565_WHITE);
      } else if (kind == I_STORM) {
        uint16_t y = rgb(250, 200, 40);
        gfx->fillTriangle(cx + s * 4 / 100, y0 - s * 4 / 100, cx - s * 10 / 100, y0 + s * 16 / 100, cx + s * 2 / 100, y0 + s * 16 / 100, y);
        gfx->fillTriangle(cx - s * 2 / 100, y0 + s * 12 / 100, cx + s * 9 / 100, y0 + s * 12 / 100, cx - s * 6 / 100, y0 + s * 32 / 100, y);
      } else {
        int len = kind == I_DRIZZLE ? s * 9 / 100 : s * 18 / 100;
        for (int i = 0; i < 3; i++) {
          int x = cx - s * 18 / 100 + i * s * 18 / 100;
          gfx->drawLine(x, y0, x - s * 6 / 100, y0 + len, blue);
          if (s >= 36) gfx->drawLine(x + 1, y0, x + 1 - s * 6 / 100, y0 + len, blue);
        }
      }
    }
  }
}
static String deg(float v) { return isnan(v) ? String("--") : String((int)lroundf(v)); }
static bool pageOn() {                         // "among the pages", with something to show
  if (!feat::on(feat::WX) || !hasScreen) return false;
  load();
  return scr == 1 && place.length() && cur.at;
}
static bool fixedOn() {                        // "always": only this on the screen
  if (!feat::on(feat::WX) || !hasScreen) return false;
  load();
  return scr == 2 && place.length();
}
static void printAt(const String &s, int x, int y, int size, uint16_t c) { gfx->setTextSize(size); gfx->setTextColor(c); gfx->setCursor(x, y); gfx->print(s); }
// The screen shows one day at a time, 5 s each (proc_nas.h turns them like Traffic's routes):
// TODAY (the weather now), TOMORROW, then the day after by its name (SATURDAY).
static uint8_t idx = 0;                        // 0 today, 1 tomorrow, 2 the day after
static int pages() { return cur.at ? max(1, min(3, (int)cur.nd)) : 1; }
static void first() { idx = 0; }
static bool next() { if (idx + 1 < pages()) { idx++; return true; } return false; }   // false after the last
static bool nextWrap() { if (pages() < 2) return false; idx = (idx + 1) % pages(); return true; }
static void draw(bool force) {
  int k = K();
  if (idx >= pages()) idx = 0;
  bool old = cur.at && millis() - cur.at > 2 * everyMs() + 600000UL;   // no new reading for a while
  uint32_t stamp = cur.at ? ((cur.at | 1) ^ (old ? 0x40000000u : 0)) + ((uint32_t)idx << 28) : (online() ? 2 : 4) + (err.length() ? 8 : 0);
  if (!force && stamp == drawnStamp) return;
  drawnStamp = stamp;
  gfx->fillScreen(RGB565_BLACK);
  // on top: the place, small and dim (and OLD when no new reading came for a while)
  static const char *WD[] = {"SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY"};
  String day = !cur.at ? String("WEATHER") : idx == 0 ? String("TODAY") : idx == 1 ? String("TOMORROW") : String(WD[cur.d[idx].wd % 7]);
  String tag = old ? String(" OLD") : String("");
  String nm = lcdStr(place.length() ? place : String("WEATHER"));
  nm.toUpperCase();
  int maxc = max(1, (W - 2) / (6 * k) - (int)tag.length());
  if ((int)nm.length() > maxc) nm = nm.substring(0, maxc);
  printAt(nm, 1, 1, k, C_DIM);
  if (tag.length()) printAt(tag, 1 + nm.length() * 6 * k, 1, k, rgb(240, 160, 60));
  int top = 10 * k;
  if (!cur.at) {                               // nothing to show yet: why
    String a = !place.length() ? "CHOOSE A PLACE" : online() ? (err.length() ? "NOT READ" : "LOADING...") : "NO INTERNET";
    String b = !place.length() ? "ON THE WEATHER PAGE" : online() ? lcdStr(err) : "OPEN THE NAS ON A PHONE";
    b.toUpperCase();
    int s = max(1, fitSize(a, W - 4, 2 * k));
    printAt(a, 2, top + 4 * k, s, C_FG);
    printAt(b.substring(0, (W - 4) / (6 * k)), 2, top + 4 * k + 9 * s, k, C_DIM);
    return;
  }
  const Day &dd = cur.d[idx];
  // the icon, left, as big as the screen allows: from under the place down to the bottom
  // (today: the sky now, by day or night; the other days: the day's sky)
  int a = max(16, min(H - top, W * 45 / 100));
  icon(kindOf(idx ? dd.code : cur.code), 1 + a / 2, top + (H - top) / 2, a, idx == 0 && !cur.day);
  int rx = a + 3 * k, rw = W - rx - 1;
  // the day, at the bottom of what's left on the right, centred: as tall as 2 lines, and as
  // wide as fits (a long name gets narrower letters, never smaller ones)
  int sy = 2 * k, sx = max(1, min(sy, rw / max(1, (int)day.length() * 6)));
  int dayH = 8 * sy;
  gfx->setTextSize(sx, sy);
  gfx->setTextColor(C_HI);
  gfx->setCursor(rx + (rw - (int)day.length() * 6 * sx) / 2, H - dayH - 1);
  gfx->print(day);
  int mainH = H - top - dayH - 3 * k;
  // the big number: today the temperature now, the other days the highest
  String t = deg(idx ? dd.hi : cur.t);
  int ts = fitSize(t + " ", rw, 7 * k);
  ts = max(1, min(ts, (mainH * 55 / 100) / 7));
  printAt(t, rx, top, ts, C_HI);
  int dx = rx + t.length() * 6 * ts + max(2, ts / 2), dr = max(2, ts);
  gfx->drawCircle(dx + dr, top + dr, dr, C_HI);
  if (dr >= 3) gfx->drawCircle(dx + dr, top + dr, dr - 1, C_HI);
  int y = top + 7 * ts + 3 * k;
  // what the sky does
  String l = label(idx ? dd.code : cur.code);
  int ls = max(1, min(k, fitSize(l, rw, k)));
  if (l.length() && y + 8 * ls <= top + mainH) { printAt(l.substring(0, rw / (6 * ls)), rx, y, ls, C_FG); y += 9 * ls + k; }
  // today: highest and lowest; the other days: the lowest. Then the chance of rain, if any
  String hl = idx ? "LOW " + deg(dd.lo) : "H" + deg(dd.hi) + " L" + deg(dd.lo);
  String rn = dd.rain >= 10 ? "RAIN " + String(dd.rain) + "%" : String("");
  if (rn.length() && (int)(hl.length() + 1 + rn.length()) * 6 * k <= rw) { hl += " " + rn; rn = ""; }
  if (y + 8 * k <= top + mainH) { printAt(hl, rx, y, k, C_DIM); y += 9 * k; }
  if (rn.length() && y + 8 * k <= top + mainH) printAt(rn, rx, y, k, rgb(80, 160, 255));
}

// ---------------------------------------------------------------- the page and its API
#include "weather_html.h"

static String stateJson(bool admin) {
  String j = "{\"online\":" + String(online() ? "true" : "false") + ",\"lcd\":" + (hasScreen ? "true" : "false") + ",\"admin\":" + (admin ? "true" : "false") +
             ",\"place\":\"" + jsonEsc(place) + "\",\"la\":\"" + jsonEsc(la) + "\",\"lo\":\"" + jsonEsc(lo) + "\",\"scr\":" + String(scr) + ",\"keep\":" + String(keep) +
             ",\"ev\":" + String(ev) + ",\"unit\":" + String(unit) + ",\"err\":\"" + jsonEsc(err) + "\",\"wait\":\"" + jsonEsc(job || !online() || !stale() ? String("") : netgate::why()) +
             "\",\"need\":" + (needFeed() ? "true" : "false");
  if (cur.at) {
    auto f = [](float v) { return isnan(v) ? String("null") : String(v, 1); };
    j += ",\"now\":{\"t\":" + f(cur.t) + ",\"feel\":" + f(cur.feel) + ",\"wind\":" + f(cur.wind) + ",\"hum\":" + String(cur.hum) + ",\"code\":" + String(cur.code) +
         ",\"day\":" + (cur.day ? "true" : "false") + ",\"ago\":" + String((millis() - cur.at) / 1000) + ",\"src\":" + String(cur.src) + ",\"d\":[";
    for (int i = 0; i < cur.nd; i++)
      j += String(i ? "," : "") + "{\"c\":" + String(cur.d[i].code) + ",\"hi\":" + f(cur.d[i].hi) + ",\"lo\":" + f(cur.d[i].lo) + ",\"r\":" + String(cur.d[i].rain) + ",\"wd\":" + String(cur.d[i].wd) + "}";
    j += "]}";
  }
  return j + "}";
}
static void routes() {
  server.on("/weather", [] { trackClient(); sendGz("text/html", WX_PAGE_GZ, WX_PAGE_GZ_LEN); });
  server.on("/api/wx", HTTP_GET, [] {
    if (!need(P_READ)) return;
    load();
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", stateJson(isMasterReq()));
  });
  server.on("/api/wx/set", HTTP_POST, [] {     // n, la, lo (the place); scr, keep, ev, unit
    if (!need(P_ADMIN)) return;
    load();
    bool again = false;
    if (server.hasArg("la") || server.hasArg("lo")) {
      String a = server.arg("la"), b = server.arg("lo"), n = server.arg("n");
      a.trim(); b.trim(); n.trim();
      if (!coordOk(a, 90) || !coordOk(b, 180) || !n.length() || n.length() > 60) { server.send(400, "text/plain", "That place is not right"); return; }
      place = n; la = a; lo = b; again = true;
    }
    if (server.hasArg("scr")) scr = constrain(server.arg("scr").toInt(), 0, 2);
    if (server.hasArg("keep")) keep = server.arg("keep") == "1";
    if (server.hasArg("ev")) ev = constrain(server.arg("ev").toInt(), 0, 2);
    if (server.hasArg("unit")) { uint8_t u = server.arg("unit") == "1"; again |= u != unit; unit = u; }
    save();
    if (again) { abandon(); cur = Now(); err = ""; fails = 0; tried = 0; fedAt = 0; }   // another place or unit: asked again now
    drawnStamp = 1;
    server.send(200, "text/plain", "Saved");
  });
  // A phone that has internet gives the weather when the board can't ask by itself.
  server.on("/api/wx/need", HTTP_GET, [] {
    if (!need(P_READ)) return;
    load();
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", needFeed() ? "{\"url\":\"" + jsonEsc(url()) + "\"}" : String("{}"));
  });
  server.on("/api/wx/feed", HTTP_POST, [] {
    if (!need(P_READ)) return;
    load();
    if (!needFeed()) { server.send(409, "text/plain", "Not needed now"); return; }
    const String &b = server.arg("plain");
    if (b.length() < 50 || b.length() > 12000) { server.send(400, "text/plain", "Not an answer of Open-Meteo"); return; }
    String e;
    fedAt = millis() | 1;
    if (!parse(b, e)) { server.send(400, "text/plain", "Not used: " + e); return; }
    cur.src = 1;
    err = "";
    server.send(200, "text/plain", "Thanks: the board has the weather");
  });
}

// The app was turned off, or the NAS stops: nothing left in memory but the settings (NVS).
static void stop() {
  abandon();
  cur = Now();
  err = ""; place = ""; la = ""; lo = "";
  fails = 0; tried = 0; fedAt = 0;
  loaded = false;
  drawnStamp = 1;
}

}  // namespace wth
