// App "Checklist" of QuasiOS: lists of things to do (the shopping!) made on
// the phone; the board's screen shows the items one at a time: the ones still
// to do stay longer, the ticked ones pass by quickly, struck through.
// The BOOT button ticks the item on screen (short press) or skips it (long).
// Lists are plain Markdown files on the microSD, /.sys/checklists/<name>.md:
//   - [ ] milk
//   - [x] bread
// so they can be read and edited from the NAS as well.
// Included by main.cpp after app_common.h.
#pragma once
#include <algorithm>

namespace ck {

struct Item { String t; bool done; };
static std::vector<Item> items;
static String cur;                       // name of the open list
static const char *DIR = "/.sys/checklists";
static const int MAXITEMS = 100, MAXLEN = 80;

static String pathOf(const String &n) { return String(DIR) + "/" + n + ".md"; }
static bool validList(const String &n) {
  if (!n.length() || n.length() > 32 || n[0] == '.' || n[0] == ' ') return false;
  for (char c : n) if (!isalnum((unsigned char)c) && c != ' ' && c != '-' && c != '_' && (uint8_t)c < 0x80) return false;
  return true;
}

static void save() {
  if (!appCanSave() || !cur.length()) return;
  File f = appFS().open(pathOf(cur), "w");
  if (!f) return;
  f.print("# " + cur + "\n\n");
  for (auto &i : items) f.print(String(i.done ? "- [x] " : "- [ ] ") + i.t + "\n");
  f.close();
}

static void loadList(const String &n) {
  items.clear();
  cur = n;
  File f = appCanSave() ? appFS().open(pathOf(n), "r") : File();
  while (f && f.available() && (int)items.size() < MAXITEMS) {
    String l = f.readStringUntil('\n');
    l.trim();
    if (l.length() < 6 || l[0] != '-' || l[2] != '[' || l[4] != ']') continue;   // only "- [ ] ..." lines
    items.push_back({l.substring(6).substring(0, MAXLEN), l[3] == 'x' || l[3] == 'X'});
  }
  if (f) f.close();
  prefs.begin("ck", false);
  prefs.putString("cur", cur);
  prefs.end();
}

static void listNames(std::vector<String> &out) {
  out.clear();
  if (!appCanSave()) return;
  File d = appFS().open(DIR);
  if (!d) return;
  for (File f = d.openNextFile(); f; f = d.openNextFile()) {
    String n = baseName(f.name());
    if (!f.isDirectory() && n.endsWith(".md") && out.size() < 40) out.push_back(n.substring(0, n.length() - 3));
    f.close();
  }
  d.close();
  std::sort(out.begin(), out.end(), [](const String &a, const String &b) { return a.compareTo(b) < 0; });
}

// ---------- screen: the items pass by one at a time ----------
enum Phase { ENTER, HOLD, SCROLL, END };
static int show = -1;                   // index on screen
static Phase ph = ENTER;
static uint32_t phAt = 0, frameAt = 0;
static int y = 0, x = 0, sxi = 3, twi = 0, lastBar = -1;
static String txt;                      // item on screen, screen font
static bool full = true;
static int todo() { int n = 0; for (auto &i : items) n += !i.done; return n; }

static int bodyTop() { return 10 * K() + 1; }

static void header() {
  int k = K(), n = todo();
  String l;
  if (items.empty()) l = cur.length() ? cur : String("Checklist");
  else if (n) l = String(n) + " to do of " + String(items.size());
  else l = "all done!";
  String r = show >= 0 && show < (int)items.size() ? String(show + 1) + "/" + items.size() : String("");
  gfx->fillRect(0, 0, W, 9 * k, RGB565_BLACK);
  lcdText(lcdStr(l), 1, 0, k, k, C_FG, RGB565_BLACK);
  lcdText(r, W - r.length() * 6 * k - 1, 0, k, k, C_MID, RGB565_BLACK);
  gfx->drawFastHLine(0, 9 * k, W, C_DIM);
}

static void message(const String &a, const String &b) {
  gfx->fillRect(0, bodyTop(), W, H - bodyTop(), RGB565_BLACK);
  int k = K(), sx = fitSize(a, W - 4, 3 * k);
  lcdText(a, (W - a.length() * 6 * sx) / 2, bodyTop() + 8 * k, sx, sx, C_HI, RGB565_BLACK);
  lcdLine(b, H - 10 * k, C_MID);
}

static void nextItem(int from) {
  if (items.empty()) { show = -1; return; }
  show = (from + 1) % items.size();
  Item &it = items[show];
  txt = lcdStr(it.t);
  int k = K(), body = H - bodyTop();
  sxi = constrain(W / max(1, (int)txt.length() * 6), 2 * k, min(5 * k, body / 9));   // big, at least 2: long ones scroll
  twi = txt.length() * 6 * sxi;
  x = twi <= W ? (W - twi) / 2 : 2;
  y = H;                                 // slides in from the bottom
  ph = ENTER;
  phAt = millis();
  gfx->fillRect(0, bodyTop() + 1, W, H - bodyTop() - 1, RGB565_BLACK);
  header();
}

static void drawItem(int oldY) {
  Item &it = items[show];
  uint16_t c = it.done ? C_MID : C_HI;
  int h = 8 * sxi;
  if (oldY > y) gfx->fillRect(0, y + h, W, oldY - y, RGB565_BLACK);   // what it left below
  lcdText(txt, x, y, sxi, sxi, c, RGB565_BLACK);
  int right = x + twi;
  if (right < W) gfx->fillRect(max(0, right), y, 4, h, RGB565_BLACK);
  if (it.done) {                                                       // struck through
    int sx0 = max(0, x - 2), sx1 = min(W, right + 1);
    gfx->fillRect(sx0, y + 3 * sxi, sx1 - sx0, max(1, sxi / 2 + 1), C_FG);
  }
}

static void frame() {
  if (!hasScreen || !screenOn) return;
  if (full) {
    full = false;
    gfx->fillScreen(RGB565_BLACK);
    if (show < 0 || show >= (int)items.size()) show = -1;   // also redraws the "empty" / "all done" pages
    header();
    if (show >= 0) nextItem(show - 1);                      // the same item again
  }
  if (items.empty()) {
    static uint32_t at = 0;
    if (show != -2 || millis() - at > 5000) { show = -2; at = millis(); header(); message(cur.length() ? "EMPTY" : "NO LIST", "add items from the phone"); }
    return;
  }
  if (!todo()) {                                                      // everything ticked
    static uint32_t at = 0;
    if (show != -3) { show = -3; at = 0; header(); }
    if (millis() - at > 600) {
      at = millis();
      static bool b = false;
      b = !b;
      message(b ? "ALL DONE!" : "ALL DONE", String(items.size()) + " items ticked");
    }
    return;
  }
  if (show < 0) { nextItem(-1); return; }
  bool done = items[show].done;
  uint32_t t = millis() - phAt;
  int body = H - bodyTop(), yc = bodyTop() + (body - 8 * sxi) / 2;
  if (ph == ENTER) {
    int oldY = y;
    int step = max(1, (y - yc) / (done ? 2 : 4));                     // eases in; ticked ones are quicker
    y = max(yc, y - step);
    drawItem(oldY);
    if (y == yc) { ph = HOLD; phAt = millis(); }
  } else if (ph == HOLD) {
    if (t > (twi > W ? 700u : done ? 900u : 3000u)) { ph = twi > W ? SCROLL : END; phAt = millis(); }
  } else if (ph == SCROLL) {
    x -= done ? 4 : 2;
    drawItem(y);
    if (x + twi <= W - 2) { ph = END; phAt = millis(); }
  } else if (t > (done ? 300u : 1200u)) {
    nextItem(show);
  }
}

// ---------- phone page ----------
static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Checklist</title>
<link rel="stylesheet" href="/os/app.css?1"><style>
.bar{display:flex;gap:8px;align-items:center}.bar select{flex:1}
.it{display:flex;align-items:center;gap:12px;padding:14px 12px;border-bottom:1px solid var(--line);cursor:pointer;user-select:none;font-size:1.1em}
.it:last-child{border:0}.it .ck{width:26px;height:26px;border-radius:13px;border:2px solid var(--acc);flex-shrink:0;display:flex;align-items:center;justify-content:center;color:#000;font-size:.8em}
.it.d .ck{background:var(--acc)}.it.d .tx{text-decoration:line-through;color:var(--mut)}.it .tx{flex:1;word-break:break-word}
.it .x{background:none;border:0;color:var(--mut);font-size:1.2em;cursor:pointer;padding:0 4px}.it.on{box-shadow:inset 3px 0 var(--acc)}
.list{background:var(--card);border-radius:14px;overflow:hidden}.add{display:flex;gap:8px;margin:10px 0}.add input{flex:1}
.empty{padding:30px;text-align:center;color:var(--mut)}
</style></head>
<body style="--acc:#ffd400"><div class="wrap">
<div class="bar"><select id="ls" onchange="op('open&l='+enc(this.value))"></select><button class="ib" onclick="newList()" title="New list">+</button><button class="ib" onclick="menu()" title="More">&#8943;</button></div>
<div class="add"><input id="nt" maxlength="80" placeholder="Add an item..." enterkeyhint="done"><button class="btn pri" onclick="add()">Add</button></div>
<div class="list" id="items"></div>
<p class="mut" style="font-size:.8em">Tap an item to tick it. On the board: short press = tick the item on screen, long press = skip it.</p>
</div>
<script src="/os/app.js?1"></script><script>
let D={lists:[],items:[]};
async function op(o){const r=await post('/api/ck?op='+o,1);await poll();return r}
async function poll(){try{D=await getj('/api/ck')}catch(e){$('items').innerHTML='<div class="empty">Log in to see the lists</div>';return}
 $('ls').innerHTML=D.lists.length?D.lists.map(n=>`<option${n==D.cur?' selected':''}>${esc(n)}</option>`).join(''):'<option>No lists yet</option>';
 const row=(x,i)=>`<div class="it${x.d?' d':''}${i==D.show?' on':''}" onclick="op('tog&i=${i}&t='+enc(D.items[${i}].t))"><span class="ck">${x.d?'&#10003;':''}</span><span class="tx">${esc(x.t)}</span><button class="x" onclick="event.stopPropagation();op('rm&i=${i}&t='+enc(D.items[${i}].t))">&#10005;</button></div>`;
 const td=D.items.map((x,i)=>[x,i]).filter(a=>!a[0].d),dn=D.items.map((x,i)=>[x,i]).filter(a=>a[0].d);
 $('items').innerHTML=!D.cur?'<div class="empty">Create a list with +</div>':!D.items.length?'<div class="empty">Empty list: add the first item above</div>':
  td.map(a=>row(a[0],a[1])).join('')+dn.map(a=>row(a[0],a[1])).join('')}
async function add(){const t=$('nt').value.trim();if(!t)return;if(!D.cur)await op('new&l=Shopping');$('nt').value='';await op('add&t='+enc(t));$('nt').focus()}
$('nt').onkeydown=e=>{if(e.key=='Enter')add()};
async function newList(){const v=await dlg('New list','<div class="field">Name<input id="n" maxlength="32" placeholder="Shopping"></div>','Create');if(v&&v.n.trim())op('new&l='+enc(v.n.trim()))}
async function menu(){if(!D.cur)return;const v=await dlg(D.cur,`<div class="field">What to do<select id="a"><option value="reset">Untick everything (use it again)</option><option value="clr">Remove the ticked items</option><option value="ren">Rename the list</option><option value="del">Delete the list</option></select></div><div class="field">New name (for rename)<input id="n" maxlength="32" value="${esc(D.cur)}"></div>`,'Do it');
 if(!v)return;if(v.a=='del'&&!await dlg('Delete "'+D.cur+'"?','<p class="mut">The list and its file are deleted.</p>','Delete'))return;
 op(v.a+(v.a=='ren'?'&l='+enc(v.n.trim()):''))}
window.onLogin=poll;shell('Checklist').then(poll);setInterval(poll,2500);
</script></body></html>)HTML";
#include "gz/proc_checklist.h"   // the same pages, gzip-compressed (tools/gzpages.py)

static void start() {
  if (appCanSave()) mkdirs(appFS(), DIR);
  prefs.begin("ck", true);
  String last = prefs.isKey("cur") ? prefs.getString("cur", "") : String("");
  prefs.end();
  if (last.length() && appCanSave() && appFS().exists(pathOf(last))) loadList(last);
  else {
    std::vector<String> l;
    listNames(l);
    if (!l.empty()) loadList(l[0]);
  }
  server.on("/", [] { sendGz("text/html", PAGE_GZ, PAGE_GZ_LEN); });
  server.on("/api/ck", HTTP_GET, [] {
    if (!need(P_READ)) return;
    std::vector<String> l;
    listNames(l);
    String j = "{\"cur\":\"" + jsonEsc(cur) + "\",\"show\":" + String(show) + ",\"lists\":[";
    for (size_t i = 0; i < l.size(); i++) j += (i ? ",\"" : "\"") + jsonEsc(l[i]) + "\"";
    j += "],\"items\":[";
    for (size_t i = 0; i < items.size(); i++) j += String(i ? "," : "") + "{\"t\":\"" + jsonEsc(items[i].t) + "\",\"d\":" + (items[i].done ? "1" : "0") + "}";
    server.send(200, "application/json", j + "]}");
  });
  server.on("/api/ck", HTTP_POST, [] {
    if (!need(P_WRITE)) return;
    if (!appCanSave()) { server.send(409, "text/plain", "No microSD and no internal memory: nowhere to save"); return; }
    String op = server.arg("op"), l = server.arg("l"), t = server.arg("t");
    l.trim(); t.trim();
    int i = server.hasArg("i") ? server.arg("i").toInt() : -1;
    bool okI = i >= 0 && i < (int)items.size();
    if ((op == "tog" || op == "rm") && server.hasArg("t") && (!okI || items[i].t != t.substring(0, MAXLEN))) {
      server.send(409, "text/plain", "The list just changed: try again"); return;   // another phone moved the items
    }
    if (op == "open") {
      if (!validList(l) || !appFS().exists(pathOf(l))) { server.send(404, "text/plain", "List not found"); return; }
      loadList(l);
    } else if (op == "new") {
      if (!validList(l)) { server.send(400, "text/plain", "Name: letters, digits, spaces, - and _ (max 32)"); return; }
      if (!appFS().exists(pathOf(l))) { items.clear(); cur = l; save(); }
      loadList(l);
    } else if (!cur.length()) {
      server.send(400, "text/plain", "Create a list first"); return;
    } else if (op == "add") {
      if (!t.length()) { server.send(400, "text/plain", "Empty item"); return; }
      if ((int)items.size() >= MAXITEMS) { server.send(400, "text/plain", "The list is full (100 items)"); return; }
      t.replace("\n", " ");
      items.push_back({t.substring(0, MAXLEN), false});
    } else if (op == "tog" && okI) items[i].done = !items[i].done;
    else if (op == "rm" && okI) items.erase(items.begin() + i);
    else if (op == "clr") { for (size_t k = items.size(); k-- > 0;) if (items[k].done) items.erase(items.begin() + k); }
    else if (op == "reset") { for (auto &x : items) x.done = false; }
    else if (op == "ren") {
      if (!validList(l)) { server.send(400, "text/plain", "Name: letters, digits, spaces, - and _ (max 32)"); return; }
      if (l == cur) { server.send(200, "text/plain", ""); return; }
      bool caseOnly = l.equalsIgnoreCase(cur);   // the card doesn't tell "Shop" from "shop": go through another name
      if (!caseOnly && appFS().exists(pathOf(l))) { server.send(400, "text/plain", "A list with this name exists"); return; }
      String tmp = String(DIR) + "/.ren.tmp";
      if (caseOnly) appFS().remove(tmp);
      if (caseOnly ? !(appFS().rename(pathOf(cur), tmp) && appFS().rename(tmp, pathOf(l))) : !appFS().rename(pathOf(cur), pathOf(l))) {
        server.send(500, "text/plain", "Can't rename the list"); return;
      }
      cur = l;
      prefs.begin("ck", false); prefs.putString("cur", cur); prefs.end();
    } else if (op == "del") {
      appFS().remove(pathOf(cur));
      std::vector<String> n;
      listNames(n);
      items.clear(); cur = "";
      if (!n.empty()) loadList(n[0]);
      full = true;
      server.send(200, "text/plain", "List deleted");
      return;
    } else { server.send(400, "text/plain", "Unknown request"); return; }
    save();
    storeChanged();
    full = true;                      // start the screen again from the first item
    if (op == "tog" || op == "add") full = false, header();
    if (show >= (int)items.size()) show = -1;
    server.send(200, "text/plain", "");
  });
  full = true;
}

static void tick() {
  if (millis() - frameAt < 30) return;
  frameAt = millis();
  frame();
}
static void stop() { items.clear(); items.shrink_to_fit(); show = -1; }
static void redraw() { full = true; }
static void button(BtnEvent e) {
  if (show < 0 || show >= (int)items.size()) return;
  if (e == BTN_SHORT) { items[show].done = !items[show].done; save(); drawItem(y); header(); }
  ph = END;
  phAt = millis() - 2000;              // go on to the next one right away
}

}  // namespace ck
