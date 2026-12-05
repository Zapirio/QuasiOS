// QuasiPets: digital pets that live inside the NAS (docs/PET_DESIGN.md).
//
// Slot 0 is always DogC: it can't die, it shows a paired DogC device.
// Two states only: online / unreachable (nlink::watch in nas_espnow.h: ESP-NOW
// ping first, HTTP as a backup). What the device says it is doing (STATUS:
// guarding, sniffing...) only picks the animation. Its link lives in
// the internal memory (NVS "pets"). Slots 1 and 2 hatch from eggs; their
// species are folders on the microSD:
//   /.sys/pets/species/<id>/pet.json    the rules (hidden from the player)
//   /.sys/pets/species/<id>/sprite.txt  the drawing (one character per pixel)
// The built-in species (pets_data.h) are written there when missing, never
// over an existing folder, so a user can make new animals from them.
// The pets themselves are saved in /.sys/pets/save.txt.
//
// Time passes only while the board is on and the pet is awake; asleep, a pet
// is frozen (only its energy comes back). One step per minute.
// On the board's screen (NAS idle screen, optional) one chosen pet replaces
// the CPU / RAM / storage pages: draw() paints a frame into the NAS animation
// canvas (anims.h, kind 3).
// Included by main.cpp after proc_script.h (it uses qs::JReader).
#pragma once
#include "pets_data.h"

namespace pets {

static const char *DIR = "/.sys/pets", *SPDIR = "/.sys/pets/species", *SAVE = "/.sys/pets/save.txt";
static const char *SHOP = "https://www.zapirio.com/esp32-shop/";

// ---------- bars, things to give, things to do ----------
enum { FOOD, HAPPY, ENERGY, CLEAN, HEALTH, NB };
static const char *const BARID[NB] = {"food", "happy", "energy", "clean", "health"};
enum Kind : uint8_t { DRINK, EAT, CARE, OTHER };
struct Item { const char *id, *label; uint8_t kind; int8_t e[NB]; };
// Base effects (food, happy, energy, clean, health): the species change them.
static const Item ITEMS[] = {
  {"water", "Water", DRINK, {5, 0, 0, 0, 3}},       {"coffee", "Coffee", DRINK, {0, 0, 25, 0, -3}},
  {"beer", "Beer", DRINK, {0, 10, -5, 0, -8}},      {"whiskey", "Whiskey", DRINK, {0, 15, -10, 0, -15}},
  {"meat", "Meat", EAT, {35, 0, 0, 0, 2}},          {"cereals", "Cereals", EAT, {25, 0, 0, 0, 1}},
  {"bread", "Bread", EAT, {20, 0, 0, 0, 0}},        {"birdseed", "Birdseed", EAT, {15, 0, 0, 0, 0}},
  {"banana", "Banana", EAT, {20, 5, 0, 0, 0}},      {"fruit", "Fruit", EAT, {20, 0, 0, 0, 3}},
  {"play", "Play", CARE, {-5, 20, -15, 0, 0}},      {"brush", "Brush", CARE, {0, 5, 0, 15, 0}},
  {"belly-rub", "Belly rub", CARE, {0, 15, 0, 0, 0}}, {"litter", "Clean the mess", CARE, {0, 0, 0, 25, 2}},
  {"bath", "Bath", CARE, {0, -5, 0, 40, 0}},        {"medicine", "Medicine", CARE, {0, -5, 0, 0, 30}},
  {"vitamins", "Vitamins", CARE, {0, 0, 0, 0, 8}},  {"talk", "Talk", CARE, {0, 5, 0, 0, 0}},
  {"cigarette", "Cigarette", OTHER, {0, 5, 0, 0, -20}}, {"punish", "Punish", OTHER, {0, -25, 0, 0, 0}},
  {"sleep", "Put to sleep", OTHER, {0, 0, 0, 0, 0}}, {"wake", "Wake up", OTHER, {0, 0, 0, 0, 0}},
};
static const int NITEMS = sizeof ITEMS / sizeof ITEMS[0];
static int itemIdx(const String &id) { for (int i = 0; i < NITEMS; i++) if (id == ITEMS[i].id) return i; return -1; }

// ---------- a species' rules (pet.json) ----------
enum : uint16_t { F_WAKES_ALONE = 1, F_NO_DRINK = 2, F_NO_FOOD_BAR = 4, F_NEEDS_OIL = 8, F_RELEASABLE = 16, F_FANCY = 32 };
struct Ovr { uint8_t item; bool refuse; int8_t bar; bool mul; float v; };
struct Rules {
  String id, name;
  float decay[4] = {1, 1, 1, 1}, minv[NB] = {0, 0, 0, 0, 0}, damage = 1, good = 1, bad = 1;
  uint16_t flags = 0;
  uint32_t adult = 2880;              // minutes awake before growing up
  std::vector<Ovr> ovr;
  bool ok = false;
};
static int barIdx(const String &k) { for (int i = 0; i < NB; i++) if (k == BARID[i]) return i; return -1; }
static bool readNumObj(qs::JReader &r, float *dst, int n) {   // {"food": 0.5, ...} -> dst[bar]
  r.ws();
  if (r.p >= r.end || *r.p != '{') return r.skip();
  r.p++;
  for (;;) {
    r.ws();
    if (r.p < r.end && *r.p == '}') { r.p++; return true; }
    String k;
    if (!r.str(k)) return false;
    r.ws();
    if (r.p >= r.end || *r.p++ != ':') return false;
    r.ws();
    double d;
    if (!r.num(d)) return false;
    int b = barIdx(k);
    if (b >= 0 && b < n) dst[b] = constrain((float)d, -100.0f, 100.0f);
    r.ws();
    if (r.p < r.end && *r.p == ',') r.p++;
  }
}
static bool parseRules(const String &json, Rules &R) {
  R = Rules();
  qs::JReader r(json.c_str(), json.length());
  r.ws();
  if (r.p >= r.end || *r.p != '{') return false;
  r.p++;
  for (;;) {
    r.ws();
    if (r.p < r.end && *r.p == '}') { r.p++; break; }
    String k, s;
    if (!r.str(k)) return false;
    r.ws();
    if (r.p >= r.end || *r.p++ != ':') return false;
    r.ws();
    double d;
    if (k == "id" || k == "name") { if (!r.str(s)) return false; (k == "id" ? R.id : R.name) = s.substring(0, 20); }
    else if (k == "adult" || k == "damage" || k == "good" || k == "bad") {
      if (!r.num(d)) return false;
      if (k == "adult") R.adult = constrain((long)d, 0L, 525600L);
      else (k == "damage" ? R.damage : k == "good" ? R.good : R.bad) = constrain((float)d, 0.0f, 10.0f);
    }
    else if (k == "decay") { if (!readNumObj(r, R.decay, 4)) return false; for (auto &v : R.decay) v = constrain(v, 0.0f, 10.0f); }
    else if (k == "min") { if (!readNumObj(r, R.minv, NB)) return false; for (auto &v : R.minv) v = constrain(v, 0.0f, 100.0f); }
    else if (k == "flags" && *r.p == '[') {
      r.p++;
      for (;;) {
        r.ws();
        if (r.p < r.end && *r.p == ']') { r.p++; break; }
        if (!r.str(s)) return false;
        if (s == "wakes-alone") R.flags |= F_WAKES_ALONE; else if (s == "no-drink") R.flags |= F_NO_DRINK;
        else if (s == "no-food-bar") R.flags |= F_NO_FOOD_BAR; else if (s == "needs-oil") R.flags |= F_NEEDS_OIL;
        else if (s == "releasable") R.flags |= F_RELEASABLE; else if (s == "fancy") R.flags |= F_FANCY;
        r.ws();
        if (r.p < r.end && *r.p == ',') r.p++;
      }
    } else if (k == "effects" && *r.p == '{') {
      r.p++;
      for (;;) {
        r.ws();
        if (r.p < r.end && *r.p == '}') { r.p++; break; }
        String item;
        if (!r.str(item)) return false;
        r.ws();
        if (r.p >= r.end || *r.p++ != ':') return false;
        r.ws();
        int it = itemIdx(item);
        if (r.p < r.end && *r.p == '"') {                 // "refuse"
          if (!r.str(s)) return false;
          if (it >= 0 && s == "refuse" && R.ovr.size() < 40) R.ovr.push_back({(uint8_t)it, true, -1, false, 0});
        } else if (r.p < r.end && *r.p == '{') {          // {"food": "x2", "health": -10}
          r.p++;
          for (;;) {
            r.ws();
            if (r.p < r.end && *r.p == '}') { r.p++; break; }
            String bk;
            if (!r.str(bk)) return false;
            r.ws();
            if (r.p >= r.end || *r.p++ != ':') return false;
            r.ws();
            int b = barIdx(bk);
            bool mul = false;
            float v = 0;
            if (r.p < r.end && *r.p == '"') { if (!r.str(s)) return false; mul = s.startsWith("x"); v = mul ? s.substring(1).toFloat() : s.toFloat(); }
            else { if (!r.num(d)) return false; v = d; }
            if (it >= 0 && b >= 0 && R.ovr.size() < 40) R.ovr.push_back({(uint8_t)it, false, (int8_t)b, mul, constrain(v, -100.0f, 100.0f)});
            r.ws();
            if (r.p < r.end && *r.p == ',') r.p++;
          }
        } else if (!r.skip()) return false;
        r.ws();
        if (r.p < r.end && *r.p == ',') r.p++;
      }
    } else if (!r.skip()) return false;
    r.ws();
    if (r.p < r.end && *r.p == ',') r.p++;
  }
  if (R.flags & F_NO_FOOD_BAR) R.minv[FOOD] = 100;
  R.ok = R.id.length() > 0;
  return R.ok;
}

// ---------- drawings (sprite.txt) ----------
struct Sprite {
  String key;                          // what is loaded ("" = nothing)
  uint8_t w = 0, h = 0, nf = 0, ncol = 0;
  uint32_t rgb[16];
  uint16_t eyes = 0;                   // bit i = colour i is an eye
  uint8_t px[4][24 * 24];              // colour index + 1 (0 = transparent)
};
static bool validSp(const String &id) {
  if (id.length() < 2 || id.length() > 16) return false;
  for (char c : id) if (!(islower((unsigned char)c) || isdigit((unsigned char)c) || c == '-')) return false;
  return true;
}
static bool parseSprite(const String &t, Sprite &S) {
  S.w = S.h = S.nf = S.ncol = 0; S.eyes = 0;
  char map[128] = {0};
  int row = -1, f = -1, i = 0;
  while (i < (int)t.length()) {
    int e = t.indexOf('\n', i);
    if (e < 0) e = t.length();
    String l = t.substring(i, e);
    i = e + 1;
    l.trim();
    if (!l.length() || l[0] == '#') continue;
    if (l.startsWith("size ")) { int sp = l.indexOf(' ', 5); S.w = constrain(l.substring(5, sp).toInt(), 1, 24); S.h = constrain(l.substring(sp + 1).toInt(), 1, 24); }
    else if (l.startsWith("color ") && l.length() >= 14 && S.ncol < 15) {
      char c = l[6];
      if ((uint8_t)c < 128 && c != '.') { map[(int)c] = ++S.ncol; S.rgb[S.ncol - 1] = strtoul(l.substring(8, 14).c_str(), nullptr, 16); if (l.endsWith(" eye")) S.eyes |= 1 << (S.ncol - 1); }
    }
    else if (l == "frame") { if (S.nf < 4 && S.w) { f = S.nf++; row = 0; memset(S.px[f], 0, sizeof S.px[f]); } else f = -1; }
    else if (f >= 0 && row < S.h) {
      for (int x = 0; x < S.w && x < (int)l.length(); x++) { uint8_t c = l[x]; S.px[f][row * S.w + x] = c < 128 ? map[c] : 0; }
      row++;
    }
  }
  return S.w && S.h && S.nf;
}

// ---------- the pets ----------
struct Pet {
  bool used = false;
  String sp, name, cause;
  uint8_t stage = 0;                   // 0 egg, 1 baby, 2 adult
  bool ghost = false, asleep = false, mess = false;
  float b[NB] = {70, 70, 80, 80, 100};
  uint32_t age = 0;                    // minutes awake (since the egg)
  uint32_t oilAt = 0, vitDay = 0;
  uint8_t vitN = 0;
  uint8_t rItem[6] = {0};              // what it had recently (for "too much of the same")
  uint32_t rAt[6] = {0};               // its age + 1 then (0 = empty)
};
static Pet P[3];                       // [0] unused (DogC has no bars), [1] [2]
static Rules R[3];
static std::vector<String> diary;      // the last things that happened
static String dogcDev;                  // the paired device that is the DogC pet ("" = none)
static int8_t lcdSlot = -1;            // the pet on the board's screen (-1 = the usual pages)
static uint32_t minuteAt = 0, saveAt = 0;
static bool dirty = false, ready = false;
static Sprite spr;                     // the drawing used by the screen

static String petName(int s) { return P[s].name.length() ? P[s].name : R[s].name; }
static void note(int s, const String &what) {
  String t;
  struct tm tm;
  if (clockValid() && getLocalTime(&tm, 0)) { char b[8]; snprintf(b, sizeof b, "%02d:%02d ", tm.tm_hour, tm.tm_min); t = b; }
  diary.push_back(t + (s ? petName(s) : String("DogC")) + " " + what);
  if (diary.size() > 12) diary.erase(diary.begin());
}
static void clampBars(int s) {
  Pet &p = P[s];
  for (int i = 0; i < NB; i++) p.b[i] = constrain(p.b[i], R[s].minv[i], 100.0f);
  if (p.ghost) for (int i = 0; i < NB; i++) if (i != HAPPY) p.b[i] = 0;
}

// ---------- files ----------
static bool sd() { return sdOk; }
static void installSpecies() {          // the built-in species, where missing
  if (!sd()) return;
  mkdirs(SD, SPDIR);
  for (auto &b : BUILTIN_SPECIES) {
    String d = String(SPDIR) + "/" + b.id;
    if (SD.exists(d + "/pet.json")) continue;
    mkdirs(SD, d);
    File f = SD.open(d + "/pet.json", "w"); if (f) { f.print(FPSTR(b.json)); f.close(); }
    f = SD.open(d + "/sprite.txt", "w"); if (f) { f.print(FPSTR(b.sprite)); f.close(); }
  }
}
static String readFile(const String &p, size_t max) {
  File f = SD.open(p, "r");
  String s;
  if (f && f.size() <= max) s = f.readString();
  if (f) f.close();
  return s;
}
static bool loadRules(const String &sp, Rules &r) {
  if (!validSp(sp) || !sd()) return false;
  return parseRules(readFile(String(SPDIR) + "/" + sp + "/pet.json", 4096), r) && (r.id = sp, true);
}
static String spriteText(const String &key) {   // egg, ghost, dogc: firmware; species: microSD
  if (key == "egg") return FPSTR(SP_EGG_SPRITE);
  if (key == "ghost") return FPSTR(SP_GHOST_SPRITE);
  if (key == "dogc") return FPSTR(SP_DOGC_SPRITE);
  if (!validSp(key) || !sd()) return "";
  return readFile(String(SPDIR) + "/" + key + "/sprite.txt", 8192);
}

static void save() {
  if (!sd()) return;
  mkdirs(SD, DIR);
  File f = SD.open(String(SAVE) + ".new", "w");
  if (!f) return;
  f.print("# QuasiPets save (written by the board)\nv=1\n");
  for (int s = 1; s <= 2; s++) {
    Pet &p = P[s];
    if (!p.used) continue;
    f.printf("[pet %d]\nsp=%s\nname=%s\ncause=%s\nstage=%d\nghost=%d\nasleep=%d\nmess=%d\nage=%lu\noil=%lu\nvit=%lu,%d\nb=%.2f,%.2f,%.2f,%.2f,%.2f\n",
             s, p.sp.c_str(), p.name.c_str(), p.cause.c_str(), p.stage, p.ghost, p.asleep, p.mess, (unsigned long)p.age, (unsigned long)p.oilAt,
             (unsigned long)p.vitDay, p.vitN, p.b[0], p.b[1], p.b[2], p.b[3], p.b[4]);
  }
  f.print("[diary]\n");
  for (auto &d : diary) { f.print(d); f.print('\n'); }
  f.close();
  SD.remove(SAVE);
  SD.rename(String(SAVE) + ".new", SAVE);
  dirty = false;
  saveAt = millis();
}
static void load() {
  for (int s = 1; s <= 2; s++) P[s] = Pet();
  diary.clear();
  String t = readFile(SAVE, 16384);
  int s = 0, i = 0;
  bool inDiary = false;
  while (i < (int)t.length()) {
    int e = t.indexOf('\n', i);
    if (e < 0) e = t.length();
    String l = t.substring(i, e);
    i = e + 1;
    if (l.startsWith("#")) continue;
    if (l.startsWith("[pet ")) { s = constrain(l.substring(5).toInt(), 1, 2); P[s] = Pet(); P[s].used = true; inDiary = false; continue; }
    if (l == "[diary]") { inDiary = true; s = 0; continue; }
    if (inDiary) { if (l.length() && diary.size() < 12) diary.push_back(l.substring(0, 120)); continue; }
    if (!s) continue;
    int eq = l.indexOf('=');
    if (eq < 0) continue;
    String k = l.substring(0, eq), v = l.substring(eq + 1);
    Pet &p = P[s];
    if (k == "sp") p.sp = v; else if (k == "name") p.name = v.substring(0, 16); else if (k == "cause") p.cause = v.substring(0, 16);
    else if (k == "stage") p.stage = constrain(v.toInt(), 0, 2); else if (k == "ghost") p.ghost = v == "1";
    else if (k == "asleep") p.asleep = v == "1"; else if (k == "mess") p.mess = v == "1";
    else if (k == "age") p.age = strtoul(v.c_str(), nullptr, 10); else if (k == "oil") p.oilAt = strtoul(v.c_str(), nullptr, 10);
    else if (k == "vit") { p.vitDay = strtoul(v.c_str(), nullptr, 10); p.vitN = v.substring(v.indexOf(',') + 1).toInt(); }
    else if (k == "b") { int a = 0; for (int j = 0; j < NB; j++) { int c = v.indexOf(',', a); p.b[j] = v.substring(a, c < 0 ? v.length() : c).toFloat(); a = c + 1; if (c < 0) break; } }
  }
  for (int k = 1; k <= 2; k++) {
    if (P[k].used && !loadRules(P[k].sp, R[k])) { R[k] = Rules(); R[k].name = P[k].sp; R[k].id = P[k].sp; }   // its species folder is gone: default rules
    if (P[k].used) clampBars(k);
  }
}

// ---------- what the pet is like right now ----------
static bool alive(int s) { return P[s].used && !P[s].ghost && P[s].stage > 0; }
static String status(int s) {
  if (s == 0) {
    if (!dogcDev.length()) return "not paired";
    if (!devs::byName(dogcDev)) return "device removed";
    return nlink::online() ? "online" : "unreachable";
  }
  Pet &p = P[s];
  if (!p.used) return "";
  if (p.ghost) return p.b[HAPPY] < 25 ? "lonely ghost" : p.b[HAPPY] > 75 ? "happy ghost" : "ghost";
  if (p.stage == 0) return "hatching...";
  if (p.asleep) return "sleeping";
  if (p.b[HEALTH] < 30) return "sick";
  if (!(R[s].flags & F_NO_FOOD_BAR) && p.b[FOOD] <= 0) return "starving";
  if (!(R[s].flags & F_NO_FOOD_BAR) && p.b[FOOD] < 25) return "hungry";
  if (p.mess) return "made a mess";
  if (p.b[CLEAN] < 25) return "dirty";
  if (p.b[ENERGY] < 20) return "tired";
  if (p.b[HAPPY] < 25) return "sad";
  if ((R[s].flags & F_NEEDS_OIL) && p.age - p.oilAt > 720) return "rusty";
  bool great = true;
  for (int i = 0; i < NB; i++) if (p.b[i] < 60) great = false;
  return great ? "happy" : "fine";
}
// What DogC's device says it is doing (only while online): picks the animation.
static String dogcActivity() {
  devs::Dev *d = dogcDev.length() ? devs::byName(dogcDev) : nullptr;
  return d && nlink::online() ? d->st : String();
}
static bool needsCare(int s) {
  String st = status(s);
  return alive(s) && st != "happy" && st != "fine" && st != "sleeping";
}

// ---------- one minute of life ----------
static void die(int s) {
  Pet &p = P[s];
  p.ghost = true; p.asleep = false; p.mess = false;
  p.cause = (!(R[s].flags & F_NO_FOOD_BAR) && p.b[FOOD] <= 0) ? "starved" : "sick";
  p.b[HAPPY] = 50;
  note(s, p.cause == "starved" ? "starved... and became a ghost" : "got too sick... and became a ghost");
  clampBars(s);
}
static void randomEvent(int s) {
  Pet &p = P[s];
  struct Ev { const char *sp, *text; int8_t bar, v; };
  static const Ev EV[] = {
    {"", "found a shiny pebble", HAPPY, 8}, {"", "caught a cold", HEALTH, -12}, {"", "chased its own tail", HAPPY, 6},
    {"", "rolled in the mud", CLEAN, -20}, {"", "found a snack under the sofa", FOOD, 10}, {"", "got scared by a noise", HAPPY, -8},
    {"bee", "visited a flower", FOOD, 15}, {"shark", "caught a fish", FOOD, 20}, {"robot", "found a loose screw", HAPPY, 10},
    {"robot", "had a short circuit", HEALTH, -10}, {"dino", "played its running game", HAPPY, 10}, {"cat", "knocked a glass off the table", HAPPY, 10},
    {"monkey", "stole a banana", FOOD, 15}, {"bird", "sang a song", HAPPY, 10}, {"spider", "spun a new web", HAPPY, 8},
    {"horse", "wants attention!", HAPPY, -10},
  };
  int n = sizeof EV / sizeof EV[0], pick = -1, seen = 0;
  for (int i = 0; i < n; i++) if (!EV[i].sp[0] || p.sp == EV[i].sp) if (esp_random() % ++seen == 0) pick = i;   // one at random
  if (pick < 0) return;
  const Ev &e = EV[pick];
  if (e.bar == FOOD && (R[s].flags & F_NO_FOOD_BAR)) return;
  p.b[e.bar] += e.v * (e.v < 0 ? R[s].bad : R[s].good);
  note(s, e.text);
  clampBars(s);
}
static void minute() {
  for (int s = 1; s <= 2; s++) {
    Pet &p = P[s];
    Rules &r = R[s];
    if (!p.used) continue;
    if (p.ghost) { p.b[HAPPY] -= 2.0f / 60; clampBars(s); if (esp_random() % 1440 == 0) { p.b[HAPPY] += 5; note(s, "said boo!"); } continue; }
    if (p.asleep) {                                   // frozen, only the energy comes back
      p.b[ENERGY] += 25.0f / 60;
      if ((r.flags & F_WAKES_ALONE) && p.b[ENERGY] >= 100) { p.asleep = false; note(s, "woke up by itself"); }
      clampBars(s);
      continue;
    }
    p.age++;
    if (p.stage == 0) { if (p.age >= 1) { p.stage = r.adult <= 1 ? 2 : 1; note(s, r.adult <= 1 ? "hatched, already grown up!" : "hatched!"); } continue; }
    if (p.stage == 1 && p.age >= r.adult) { p.stage = 2; note(s, "grew up!"); }
    float baby = p.stage == 1 ? 1.3f : 1.0f, bad = r.bad;
    if (!(r.flags & F_NO_FOOD_BAR)) p.b[FOOD] -= 6.0f / 60 * r.decay[0] * baby * bad;
    p.b[HAPPY] -= 5.0f / 60 * r.decay[1] * bad;
    p.b[ENERGY] -= 4.0f / 60 * r.decay[2] * bad;
    p.b[CLEAN] -= (3.0f + (p.mess ? 6 : 0)) / 60 * r.decay[3] * bad;
    int low = 0;
    for (int i = 0; i < HEALTH; i++) if (!(i == FOOD && (r.flags & F_NO_FOOD_BAR)) && p.b[i] < 20) low++;
    float dmg = 4.0f / 60 * low;
    if (!(r.flags & F_NO_FOOD_BAR) && p.b[FOOD] <= 0) dmg += 10.0f / 60;
    if ((r.flags & F_NEEDS_OIL) && p.age - p.oilAt > 720) dmg += 3.0f / 60;   // the robot rusts without beer or whiskey
    p.b[HEALTH] -= dmg * r.damage * baby * bad;
    bool fine = true;
    for (int i = 0; i < HEALTH; i++) if (p.b[i] < 50) fine = false;
    if (fine) p.b[HEALTH] += 1.0f / 60;
    clampBars(s);
    if (p.b[HEALTH] <= 0) { die(s); continue; }
    if (esp_random() % 150 == 0) randomEvent(s);
  }
  dirty = true;
}

// ---------- giving and doing ----------
static String act(int s, const String &id) {
  Pet &p = P[s];
  Rules &r = R[s];
  String nm = petName(s);
  int it = itemIdx(id);
  if (it < 0) return "?";
  const Item &I = ITEMS[it];
  if (p.ghost) {
    if (id != "play" && id != "belly-rub" && id != "talk") return "A ghost doesn't need that";
    p.b[HAPPY] += id == "talk" ? 8 : 15;
    clampBars(s); dirty = true;
    return nm + " floats around happily";
  }
  if (p.stage == 0) return "It's still an egg: wait a little";
  if (id == "wake") { if (!p.asleep) return nm + " is already awake"; p.asleep = false; note(s, "woke up"); dirty = true; return nm + " is awake"; }
  if (p.asleep) return "Shh, " + nm + " is sleeping";
  if (id == "sleep") {
    if (p.b[ENERGY] > 80) return nm + " is not tired";
    p.asleep = true; note(s, "went to sleep"); dirty = true;
    return nm + " is sleeping";
  }
  for (auto &o : r.ovr) if (o.item == it && o.refuse) return nm + " won't take it";
  if (I.kind == DRINK && (r.flags & F_NO_DRINK)) return nm + " doesn't drink";
  if (I.kind == EAT && (r.flags & F_NO_FOOD_BAR)) return nm + " doesn't eat";
  if (id == "litter" && !p.mess) return "Nothing to clean";
  if (id == "vitamins") {
    uint32_t day = p.age / 1440;
    if (p.vitDay != day) { p.vitDay = day; p.vitN = 0; }
    if (++p.vitN > 2) return nm + " has had enough vitamins today";
  }
  // too much of the same thing in the last hour
  int same = 0;
  for (int k = 0; k < 6; k++) if (p.rAt[k] && p.rItem[k] == it && p.age + 1 - p.rAt[k] < 60) same++;
  for (int k = 5; k > 0; k--) { p.rItem[k] = p.rItem[k - 1]; p.rAt[k] = p.rAt[k - 1]; }
  p.rItem[0] = it; p.rAt[0] = p.age + 1;
  float e[NB];
  for (int i = 0; i < NB; i++) e[i] = I.e[i];
  if (id == "medicine" && p.b[HEALTH] >= 60) { e[HEALTH] = -10; }   // too much medicine
  for (auto &o : r.ovr) if (o.item == it && !o.refuse && o.bar >= 0) e[o.bar] = o.mul ? e[o.bar] * o.v : o.v;
  float sum = 0;
  for (int i = 0; i < NB; i++) {
    float v = e[i] * (e[i] > 0 ? r.good : r.bad);
    if (v > 0 && same >= 2) v *= 0.5f;
    if (i == FOOD && (r.flags & F_NO_FOOD_BAR)) v = 0;
    p.b[i] += v;
    sum += v;
  }
  if (same >= 3) p.b[HAPPY] -= 5;
  if (id == "litter") p.mess = false;
  if ((r.flags & F_NEEDS_OIL) && (id == "beer" || id == "whiskey")) p.oilAt = p.age;
  if (I.kind == EAT && esp_random() % 10 < 3) { p.mess = true; note(s, "made a mess"); }
  clampBars(s);
  dirty = true;
  if (p.b[HEALTH] <= 0) { die(s); return nm + " couldn't take it..."; }
  if (same >= 3) return nm + " is bored of it";
  if (id == "punish") return nm + " is upset";
  if (id == "cigarette") return sum > 0 ? nm + " puffs happily" : nm + " coughs...";
  if (id == "medicine" && e[HEALTH] < 0) return nm + " didn't need it";
  return sum >= 20 ? nm + " loved it!" : sum > 0 ? nm + " liked it" : sum > -8 ? nm + " didn't mind" : nm + " didn't like it";
}

// ---------- the board's screen ----------
static bool lcdWanted() { return ready && hasScreen && lcdSlot >= 0 && lcdSlot <= 2 && (lcdSlot == 0 || P[lcdSlot].used); }
static bool dinoWantsToRun() {         // the dinosaur plays its game by itself now and then
  static uint32_t at = 0;
  if (lcdSlot < 1 || !alive(lcdSlot) || P[lcdSlot].asleep || P[lcdSlot].sp != "dino") return false;
  if (!at) at = millis();
  if (millis() - at < 90000) return false;
  at = millis();
  return true;
}
static void useSprite(const String &key) {
  if (spr.key == key) return;
  spr.key = key;
  if (!parseSprite(spriteText(key), spr)) { parseSprite(FPSTR(SP_EGG_SPRITE), spr); }
}
static void blit(Arduino_GFX *g, int x0, int y0, int sc, int frame, bool eyesShut, bool flip) {
  frame %= max(1, (int)spr.nf);
  for (int y = 0; y < spr.h; y++)
    for (int x = 0; x < spr.w; x++) {
      uint8_t c = spr.px[frame][y * spr.w + x];
      if (!c) continue;
      uint32_t rgb = spr.rgb[c - 1];
      if (eyesShut && (spr.eyes & (1 << (c - 1)))) {   // closed eyes: the colour above, a dark line at the bottom
        bool bottom = y + 1 >= spr.h || !(spr.eyes & (1 << (spr.px[frame][(y + 1) * spr.w + x] - 1))) || !spr.px[frame][(y + 1) * spr.w + x];
        uint8_t up = y ? spr.px[frame][(y - 1) * spr.w + x] : 0;
        rgb = bottom ? 0x101010 : (up && !(spr.eyes & (1 << (up - 1))) ? spr.rgb[up - 1] : 0x404040);
      }
      int dx = flip ? spr.w - 1 - x : x;
      g->fillRect(x0 + dx * sc, y0 + y * sc, sc, sc, lcdRGB(rgb));
    }
}
static void draw(Arduino_GFX *g, uint32_t t) {
  int W_ = g->width(), H_ = g->height(), k = H_ >= 150 ? 2 : 1, ground = H_ - 11 * k;
  g->fillScreen(RGB565_BLACK);
  int s = lcdSlot;
  String line;
  uint16_t lc = C_FG;
  if (s == 0) {                                      // ---- DogC
    String st = status(0), act = dogcActivity();
    if (!dogcDev.length()) {
      useSprite("egg");
      int sc = max(1, (ground - 4) / spr.h), x = (W_ - spr.w * sc) / 2;
      blit(g, x + ((t / 300) % 4 == 0 ? 1 : 0), ground - spr.h * sc, sc, (t / 1500) % 2, false, false);
      g->setTextSize(2 * k); g->setTextColor(lcdRGB(0x20F0FF)); g->setCursor(x + spr.w * sc / 2 - 5 * k, ground - spr.h * sc / 2 - 7 * k); g->print('?');
      line = "DogC: pair your device";
    } else {
      useSprite("dogc");
      int sc = max(1, (ground - 4) / spr.h), x = W_ / 4 - spr.w * sc / 2;
      if (st != "online") {                           // unreachable: lying still, a grey "?" above it
        blit(g, x, ground - spr.h * sc, sc, 1, true, false);
        g->setTextSize(k); g->setTextColor(C_DIM); g->setCursor(x + spr.w * sc, ground - spr.h * sc - 2 * k); g->print('?');
      } else if (act == "sniffing") {                 // nose down, the ground scrolls
        int shift = (int)((t / 30) % W_);
        for (int i = 0; i < W_; i += 6) g->drawPixel((i + W_ - shift) % W_, ground + 2, C_DIM);
        blit(g, x, ground - spr.h * sc, sc, 1, false, false);
      } else if (act == "checking" || act == "hunting") { // retro hunting scene: bushes, DogC jumps out of them
        int jump = (t / 40) % 60;
        int jy = jump < 20 ? jump * 2 : jump < 40 ? 40 - (jump - 20) * 2 : 0;
        blit(g, W_ / 2 - spr.w * sc / 2, ground - spr.h * sc - jy * k / 2 + spr.h * sc / 2, sc, 0, false, false);
        for (int bx = 0; bx < W_; bx += 14 * k) g->fillCircle(bx + 7 * k, ground, 8 * k, lcdRGB(0x207020));
      } else {                                        // guarding and anything else: on watch, radar arcs
        blit(g, x, ground - spr.h * sc, sc, 0, false, false);
        int r = (t / 25) % (W_ / 2);
        g->drawCircle(x + spr.w * sc, ground - spr.h * sc / 2, r, lcdRGB(0x20F0FF));
      }
      if (act == "alert" && (t / 300) % 2) g->drawRect(0, 0, W_, H_, lcdRGB(0xFF2020));
      line = "DogC: " + st;
      lc = st == "online" ? lcdRGB(0x20F0FF) : C_DIM;
    }
  } else {
    Pet &p = P[s];
    String key = p.ghost ? "ghost" : p.stage == 0 ? "egg" : p.sp;
    useSprite(key);
    bool fancy = (R[s].flags & F_FANCY) && !p.ghost && p.stage > 0;
    int sc = max(1, min((ground - 6) / spr.h, 4 * k));
    int pw = spr.w * sc, ph = spr.h * sc;
    int x = (W_ - pw) / 2, y = ground - ph, frame = (t / 600) % max(1, (int)spr.nf);
    bool flip = false;
    if (p.ghost) { y = ground - ph - 4 * k + (int)(sinf(t / 400.0f) * 3 * k); x += (int)(sinf(t / 1300.0f) * W_ / 5); }
    else if (p.stage == 0) { x += (t / 250) % 4 == 0 ? 1 : (t / 250) % 4 == 2 ? -1 : 0; frame = p.age >= 1 || (t / 1000) % 3 == 0 ? 1 : 0; }
    else if (fancy && !p.asleep) {                    // the horse gallops across the screen
      int span = W_ + pw;
      int pos = (t / 18) % (2 * span);
      flip = pos >= span;
      x = flip ? W_ - (pos - span) : pos - pw;
      frame = (t / 140) % max(1, (int)spr.nf);
      int shift = (int)((t / 20) % W_);
      for (int i = 0; i < W_; i += 9 * k) g->drawPixel((i + (flip ? shift : W_ - shift)) % W_, ground + 2, C_DIM);   // the ground runs by
    } else if (!p.asleep) {
      x += (int)(sinf(t / 1700.0f) * W_ / 6);
      flip = cosf(t / 1700.0f) < 0;
      if (status(s) == "happy") y -= ((t / 300) % 2) * 2 * k;
    }
    if (p.asleep) frame = 0;
    g->drawFastHLine(0, ground, W_, C_DIM);
    blit(g, x, y, sc, frame, p.asleep, flip);
    String st = status(s);
    if (p.asleep) {                                   // z Z rising
      g->setTextSize(k); g->setTextColor(C_MID);
      for (int i = 0; i < 2; i++) { int zy = (int)((t / 60 + i * 20) % 40); g->setCursor(x + pw + 2 + i * 6 * k, y + ph / 2 - zy * k / 2); g->print(i ? 'Z' : 'z'); }
    }
    if (p.mess) g->fillCircle(x + (flip ? -6 * k : pw + 6 * k), ground - 2 * k, 2 * k, lcdRGB(0x6a4020));
    if (st == "dirty" || p.mess) for (int i = 0; i < 2; i++) g->drawPixel(x + pw / 2 + (int)(cosf(t / 150.0f + i * 3) * pw / 2), y + (int)(sinf(t / 110.0f + i) * 5 * k), RGB565_WHITE);
    if (st == "sick" && (t / 500) % 2) { int cx = x + pw + 3 * k, cy = y + 3 * k; g->fillRect(cx - 3 * k, cy - k, 7 * k, 3 * k, lcdRGB(0x30D030)); g->fillRect(cx - k, cy - 3 * k, 3 * k, 7 * k, lcdRGB(0x30D030)); }
    if ((st == "hungry" || st == "starving") && (t / 700) % 2) { g->setTextSize(2 * k); g->setTextColor(lcdRGB(0xFF5050)); g->setCursor(x + pw, y); g->print('!'); }
    line = petName(s) + " - " + st;
    if (st == "sick" || st == "starving") lc = lcdRGB(0xFF6060);
  }
  lcdLine(lcdStr(line), H_ - 9 * k, lc);
}

// ---------- start, tick ----------
static void begin() {
  prefs.begin("pets", true);
  dogcDev = prefs.isKey("dogc") ? prefs.getString("dogc", "") : prefs.getString("dog", "");   // "dog": the key before the name DogC
  lcdSlot = prefs.getChar("lcd", -1);
  prefs.end();
  if (sd()) { installSpecies(); load(); }
  minuteAt = millis();
  ready = true;
}
static void tick() {
  if (!ready) return;
  nlink::watch(dogcDev);   // is DogC's device on?
  if (millis() - minuteAt >= 60000) { minuteAt += 60000; minute(); }
  if (dirty && sd() && millis() - saveAt > 600000) save();
}
static void savePrefs() {
  prefs.begin("pets", false);
  prefs.putString("dogc", dogcDev);
  prefs.putChar("lcd", lcdSlot);
  prefs.end();
}

#include "pets_html.h"

static bool okName(const String &n) {
  if (!n.length() || n.length() > 16) return false;
  for (char c : n) if (!(isalnum((unsigned char)c) || strchr(" '.-", c))) return false;
  return isalnum((unsigned char)n[0]);
}
static String barsJson(int s) {
  Pet &p = P[s];
  String j = "{";
  bool first = true;
  for (int i = 0; i < NB; i++) {
    if (p.ghost && i != HAPPY) continue;
    if (i == FOOD && (R[s].flags & F_NO_FOOD_BAR)) continue;
    j += String(first ? "" : ",") + "\"" + BARID[i] + "\":" + String((int)roundf(p.b[i]));
    first = false;
  }
  return j + "}";
}
static void sendState() {
  String j = "{\"sd\":" + String(sd() ? "true" : "false") + ",\"screen\":" + (hasScreen ? "true" : "false") + ",\"lcd\":" + String(lcdSlot) +
             ",\"shop\":\"" + SHOP + "\",\"admin\":" + (isMasterReq() ? "true" : "false") + ",\"slots\":[";
  // DogC
  String devList;
  for (auto &d : devs::list) devList += String(devList.length() ? "," : "") + "\"" + jsonEsc(d.name) + "\"";
  String text, seen;
  for (auto &d : devs::list) if (d.name == dogcDev) { text = d.stText; seen = d.stAt ? String((millis() - d.stAt) / 1000) : String("-1"); }
  j += "{\"slot\":0,\"kind\":\"dogc\",\"name\":\"DogC\",\"linked\":\"" + jsonEsc(dogcDev) + "\",\"status\":\"" + jsonEsc(status(0)) +
       "\",\"act\":\"" + jsonEsc(dogcActivity()) + "\",\"text\":\"" + jsonEsc(text) + "\",\"ago\":" + (seen.length() ? seen : String("-1")) + ",\"devices\":[" + devList + "]}";
  for (int s = 1; s <= 2; s++) {
    Pet &p = P[s];
    if (!p.used) { j += ",{\"slot\":" + String(s) + ",\"used\":false}"; continue; }
    j += ",{\"slot\":" + String(s) + ",\"used\":true,\"sp\":\"" + jsonEsc(p.sp) + "\",\"spName\":\"" + jsonEsc(R[s].name) +
         "\",\"name\":\"" + jsonEsc(petName(s)) + "\",\"stage\":" + String(p.stage) + ",\"ghost\":" + (p.ghost ? "true" : "false") +
         ",\"asleep\":" + (p.asleep ? "true" : "false") + ",\"mess\":" + (p.mess ? "true" : "false") + ",\"status\":\"" + jsonEsc(status(s)) +
         "\",\"cause\":\"" + jsonEsc(p.cause) + "\",\"release\":" + (p.ghost || (R[s].flags & F_RELEASABLE) ? "true" : "false") +
         ",\"bars\":" + barsJson(s) + "}";
  }
  j += "],\"species\":[";
  File d = sd() ? SD.open(SPDIR) : File();
  int n = 0;
  for (File f = d ? d.openNextFile() : File(); f && n < 24; f = d.openNextFile()) {
    String id = baseName(f.name());
    bool dir = f.isDirectory();
    f.close();
    if (!dir || !validSp(id) || id == "egg" || id == "ghost" || id == "dogc") continue;
    Rules r;
    if (!loadRules(id, r)) continue;
    bool taken = (P[1].used && P[1].sp == id) || (P[2].used && P[2].sp == id);
    j += String(n++ ? "," : "") + "{\"id\":\"" + id + "\",\"name\":\"" + jsonEsc(r.name.length() ? r.name : id) + "\",\"taken\":" + (taken ? "true" : "false") + "}";
  }
  if (d) d.close();
  j += "],\"items\":[";
  for (int i = 0; i < NITEMS; i++) j += String(i ? "," : "") + "{\"id\":\"" + ITEMS[i].id + "\",\"label\":\"" + ITEMS[i].label + "\",\"kind\":" + String(ITEMS[i].kind) + "}";
  j += "],\"diary\":[";
  for (size_t i = diary.size(); i-- > 0;) j += String(i + 1 < diary.size() ? "," : "") + "\"" + jsonEsc(diary[i]) + "\"";
  server.send(200, "application/json", j + "]}");
}
static int slotArg() { int s = server.arg("slot").toInt(); return server.arg("slot").length() && s >= 0 && s <= 2 ? s : -1; }

static void routes() {
  server.on("/pets", [] { trackClient(); sendGz("text/html", PAGE_GZ, PAGE_GZ_LEN); });
  server.on("/api/pets", HTTP_GET, [] { if (!need(P_READ)) return; sendState(); });
  server.on("/api/pets/alert", HTTP_GET, [] {      // the dot on the NAS page's Apps button
    checkAuth();
    bool a = baseLevel() >= P_READ && (needsCare(1) || needsCare(2));
    server.send(200, "application/json", a ? "{\"a\":true}" : "{\"a\":false}");
  });
  server.on("/api/pets/sprite", HTTP_GET, [] {
    if (!need(P_READ)) return;
    String t = spriteText(server.arg("sp"));
    if (!t.length()) { server.send(404, "text/plain", "No drawing"); return; }
    server.sendHeader("Cache-Control", "max-age=300");
    server.send(200, "text/plain; charset=utf-8", t);
  });
  server.on("/api/pets/hatch", HTTP_POST, [] {
    if (!need(P_WRITE)) return;
    int s = slotArg();
    String sp = server.arg("sp"), nm = server.arg("name");
    nm.trim();
    if (!sd()) { server.send(409, "text/plain", "QuasiPets needs a microSD card"); return; }
    if (s < 1 || P[s].used) { server.send(409, "text/plain", "This place is taken"); return; }
    if ((P[1].used && P[1].sp == sp) || (P[2].used && P[2].sp == sp)) { server.send(409, "text/plain", "You already have one: one of each kind"); return; }
    Rules r;
    if (!loadRules(sp, r)) { server.send(400, "text/plain", "Unknown kind of egg"); return; }
    if (nm.length() && !okName(nm)) { server.send(400, "text/plain", "Name: letters, digits, spaces, ' . - (max 16)"); return; }
    P[s] = Pet(); P[s].used = true; P[s].sp = sp; P[s].name = nm; R[s] = r;
    if (r.adult == 0) P[s].stage = 2;                 // born grown up (the robot)
    clampBars(s);
    note(s, r.adult == 0 ? "was switched on" : "is a new egg");
    save();
    server.send(200, "text/plain", r.adult == 0 ? petName(s) + " is ready!" : "The egg will hatch in a minute");
  });
  server.on("/api/pets/do", HTTP_POST, [] {
    if (!need(P_WRITE)) return;
    int s = slotArg();
    if (s < 1 || !P[s].used) { server.send(404, "text/plain", "No pet here"); return; }
    String msg = act(s, server.arg("item"));
    if (dirty) save();
    server.send(200, "text/plain", msg);
  });
  server.on("/api/pets/rename", HTTP_POST, [] {
    if (!need(P_WRITE)) return;
    int s = slotArg();
    String nm = server.arg("name");
    nm.trim();
    if (s < 1 || !P[s].used) { server.send(404, "text/plain", "No pet here"); return; }
    if (!okName(nm)) { server.send(400, "text/plain", "Name: letters, digits, spaces, ' . - (max 16)"); return; }
    P[s].name = nm;
    save();
    server.send(200, "text/plain", "Now it's called " + nm);
  });
  server.on("/api/pets/release", HTTP_POST, [] {
    if (!need(P_WRITE)) return;
    int s = slotArg();
    if (s < 1 || !P[s].used) { server.send(404, "text/plain", "No pet here"); return; }
    if (!P[s].ghost && !(R[s].flags & F_RELEASABLE)) { server.send(409, "text/plain", "Only ghosts (and robots) can be set free"); return; }
    String nm = petName(s);
    bool ghost = P[s].ghost;
    note(s, ghost ? "flew away, free at last" : "rolled away to new adventures");
    P[s] = Pet(); R[s] = Rules();
    if (lcdSlot == s) { lcdSlot = -1; savePrefs(); }
    save();
    server.send(200, "text/plain", nm + (ghost ? " is free now. Goodbye!" : " has gone. Goodbye!"));
  });
  server.on("/api/pets/lcd", HTTP_POST, [] {      // the pet on the board's screen (-1 = the usual pages)
    if (!need(P_WRITE)) return;
    int s = server.arg("slot").toInt();
    lcdSlot = constrain(s, -1, 2);
    savePrefs();
    server.send(200, "text/plain", lcdSlot < 0 ? "The board's screen shows the usual pages" : "On the board's screen now");
  });
  server.on("/api/pets/dogc", HTTP_POST, [] {       // which paired device is the DogC pet ("" = reset)
    if (!need(P_ADMIN)) return;
    String d = server.arg("dev");
    if (d.length()) {
      bool found = false;
      for (auto &x : devs::list) if (x.name == d) found = true;
      if (!found) { server.send(404, "text/plain", "No paired device with this name"); return; }
    }
    dogcDev = d;
    savePrefs();
    note(0, d.length() ? "is linked to " + d : "was unlinked");
    server.send(200, "text/plain", d.length() ? "DogC is now " + d : "DogC unlinked");
  });
}
static void stop() { if (ready && dirty) save(); ready = false; diary.clear(); diary.shrink_to_fit(); }

// Serial console (for testing and debugging):
//   pet                  the pets, their bars and status
//   pet hatch <slot> <species>   pet do <slot> <item>   pet release <slot>
//   pet time <minutes>   lets that many minutes pass at once
//   pet screen <slot>    the pet on the board's screen (-1 = the usual pages)
static void console(const String &line) {
  if (!ready) { con->println("pets: QuasiPets is off (the master turns it on in Apps), or the NAS isn't running"); return; }
  String a[4];
  int n = 0, i = 0;
  while (n < 4 && i < (int)line.length()) { int e = line.indexOf(' ', i); if (e < 0) e = line.length(); if (e > i) a[n++] = line.substring(i, e); i = e + 1; }
  int s = a[2].toInt();
  if (a[1] == "hatch" && s >= 1 && s <= 2 && !P[s].used) {
    Rules r;
    if (!loadRules(a[3], r)) { con->println("unknown species"); return; }
    P[s] = Pet(); P[s].used = true; P[s].sp = a[3]; R[s] = r;
    if (r.adult == 0) P[s].stage = 2;
    clampBars(s); note(s, "is a new egg (console)"); save();
  } else if (a[1] == "do" && s >= 1 && s <= 2 && P[s].used) {
    con->println(act(s, a[3]));
    save();
  } else if (a[1] == "release" && s >= 1 && s <= 2) {
    P[s] = Pet(); R[s] = Rules(); save();
  } else if (a[1] == "screen") {
    lcdSlot = constrain(a[2].toInt(), -1, 2); savePrefs();
  } else if (a[1] == "time") {
    for (int m = constrain(a[2].toInt(), 0, 100000); m > 0; m--) minute();
    save();
  }
  con->printf("pets: DogC %s (%s)  screen slot %d\n", dogcDev.length() ? dogcDev.c_str() : "-", status(0).c_str(), lcdSlot);
  for (int k = 1; k <= 2; k++) {
    Pet &p = P[k];
    if (!p.used) { con->printf("  %d: empty\n", k); continue; }
    con->printf("  %d: %s (%s) stage %d age %lu min  [%s]  food %.0f happy %.0f energy %.0f clean %.0f health %.0f%s\n", k, petName(k).c_str(), p.sp.c_str(),
                  p.stage, (unsigned long)p.age, status(k).c_str(), p.b[0], p.b[1], p.b[2], p.b[3], p.b[4], p.ghost ? " GHOST" : "");
  }
  for (size_t d = diary.size() > 4 ? diary.size() - 4 : 0; d < diary.size(); d++) con->printf("  diary: %s\n", diary[d].c_str());
}

}  // namespace pets
