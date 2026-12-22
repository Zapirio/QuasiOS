// The dates of the To Do items (proc_checklist.h) and the reminders on the home (todo_rem.h).
// They live at the end of the item's line in the list's Markdown file, with the marks of
// Obsidian's Tasks plugin, so the file stays readable and editable anywhere:
//   - [ ] Pay the rent 📅 2026-12-24 🛫 2026-12-21
// 📅 = the due date, 🛫 = from when the reminder shows (none: from the due day itself).
// A date is a day number (days since 1 Jan 1970); 0 = no date.
#pragma once

namespace tdd {

static const char *DUE = "\xF0\x9F\x93\x85";    // 📅
static const char *FROM = "\xF0\x9F\x9B\xAB";   // 🛫

static int32_t days(int y, int m, int d) {      // the civil calendar -> day number
  y -= m <= 2;
  int era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int32_t)doe - 719468;
}
static String fmt(int32_t z) {                  // day number -> "2026-12-24"
  if (!z) return "";
  z += 719468;
  int era = (z >= 0 ? z : z - 146096) / 146097;
  unsigned doe = (unsigned)(z - era * 146097);
  unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int y = (int)yoe + era * 400;
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  unsigned mp = (5 * doy + 2) / 153;
  unsigned d = doy - (153 * mp + 2) / 5 + 1;
  unsigned m = mp < 10 ? mp + 3 : mp - 9;
  y += m <= 2;
  char b[12];
  snprintf(b, sizeof b, "%04d-%02u-%02u", y, m, d);
  return b;
}
static int32_t parse(const String &s) {         // "2026-12-24" -> day number (0: not a date)
  if (s.length() != 10 || s[4] != '-' || s[7] != '-') return 0;
  int y = s.substring(0, 4).toInt(), m = s.substring(5, 7).toInt(), d = s.substring(8, 10).toInt();
  if (y < 2000 || y > 2200 || m < 1 || m > 12 || d < 1 || d > 31) return 0;
  return days(y, m, d);
}
static int32_t today() {                        // 0 while the board doesn't know the date
  struct tm t;
  if (!clockValid() || !getLocalTime(&t, 0)) return 0;
  return days(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
}

// "Pay the rent 📅 2026-12-24 🛫 2026-12-21" -> "Pay the rent", due, from (only marks at the end)
static void split(String &t, int32_t &due, int32_t &from) {
  due = from = 0;
  for (int pass = 0; pass < 2; pass++) {
    int i = t.lastIndexOf(DUE), j = t.lastIndexOf(FROM), k = max(i, j);
    if (k < 0) break;
    String v = t.substring(k + 4);
    v.trim();
    int32_t z = parse(v);
    if (!z) break;
    (k == i ? due : from) = z;
    t = t.substring(0, k);
    t.trim();
  }
  if (!due) from = 0;                           // a start without a due date means nothing here
}
static String join(const String &t, int32_t due, int32_t from) {
  String s = t;
  if (due) s += String(" ") + DUE + " " + fmt(due);
  if (due && from && from != due) s += String(" ") + FROM + " " + fmt(from);
  return s;
}
// Shown from (on the home, on the screen): the start, or the due day itself
static int32_t showFrom(int32_t due, int32_t from) { return from && from < due ? from : due; }
// "IN 3 DAYS", "TOMORROW", "TODAY", "OVERDUE: YESTERDAY", "OVERDUE: 2 DAYS AGO"
static String when(int32_t due, int32_t now) {
  int32_t d = due - now;
  if (d > 1) return "IN " + String(d) + " DAYS";
  if (d == 1) return "TOMORROW";
  if (d == 0) return "TODAY";
  if (d == -1) return "OVERDUE: YESTERDAY";
  return "OVERDUE: " + String(-d) + " DAYS AGO";
}

}  // namespace tdd
