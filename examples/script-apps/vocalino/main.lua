-- Vocalino: voice and sound. Now: the web radio, and YouTube (videos and playlists saved here,
-- played by YouTube's own player, which the system page shows above the app: qa.yt).
-- The radio plays on the phone or computer that opens the page (and on its Bluetooth speakers):
-- the board keeps the favourites and the default station, and shows on its screen what plays,
-- with bars that move. Its button: short = play / pause, long = the next favourite (the page
-- does it: it asks here every second or two).
-- The list of the radios is radio-browser.info's (free, made by its users), asked by the page.
-- The voice: the page understands it (Whisper, a small AI that runs on the phone or PC) and does
-- what it asks; here: the settings, the user's own commands, the Telegram bot (its key only for
-- the master), and Vocalino's eyes on the screen while it listens, thinks and answers.
local fav, def, vol = {}, "", 80
local yt, ytSeq = {}, 1                            -- YouTube: {id, v (video), list (playlist), name}
local now = { name = "", info = "", st = "off", src = "radio" }   -- st: off | load | play | pause | err
local MAXYT = 100
local cmd, cmdSeq = "", 0
local MAXFAV = 50
-- the voice
local vc = { lang = "it", model = "tiny", speak = true, place = { name = "", lat = 0, lon = 0 }, cmds = {},
             chat = "off", cmodel = "claude-opus-5-5", web = false }   -- chat: off | local | claude
local CMODELS = { ["claude-opus-5-5"] = 1, ["claude-sonnet-5-5"] = 1, ["claude-haiku-5-5"] = 1 }
local ai = { key = "" }                                     -- the Claude API key (only the master's page gets it)
local tg = { token = "", on = false, chats = {} }           -- chats: {id (text), name}
local lease = { id = "", at = -100000 }                     -- the page that talks with Telegram (only one)
local face = { mode = "idle", text = "", at = -100000 }     -- idle | listen | think | talk
local MAXCMD = 20
local function str(x, n) return tostring(x or ""):gsub("[%c]", " "):sub(1, n) end
local function saveV() files.write("voice.json", json.encode({ vc = vc, tg = tg, ai = ai })) end

local function save() files.write("radio.json", json.encode({ fav = fav, def = def, vol = vol })) end
local function saveYt() files.write("youtube.json", json.encode({ seq = ytSeq, list = yt })) end
local function okV(v) return type(v) == "string" and #v == 11 and v:match("^[%w_%-]+$") ~= nil end
local function okL(l) return type(l) == "string" and #l >= 10 and #l <= 64 and l:match("^[%w_%-]+$") ~= nil end
local function ytFind(id) for i, x in ipairs(yt) do if x.id == id then return x, i end end end
local function station(s)                          -- only what is needed, cut to size
  if type(s) ~= "table" then return nil end
  local u = tostring(s.url or "")
  if not u:match("^https?://") or #u > 400 then return nil end
  return { id = tostring(s.id or ""):sub(1, 40), name = tostring(s.name or "?"):sub(1, 80), url = u,
           icon = tostring(s.icon or ""):sub(1, 300), cc = tostring(s.cc or ""):sub(1, 2),
           tags = tostring(s.tags or ""):sub(1, 60), codec = tostring(s.codec or ""):sub(1, 10),
           kbps = tonumber(s.kbps) or 0, hls = s.hls and true or false }
end

-- ------------------------------------------------------------------ the screen
local dirty, barsAt, heights, barsAll = true, 0, {}, false
local function k() return screen.height >= 150 and 2 or 1 end
local function bars(force)
  local W, H, K = screen.width, screen.height, k()
  local n = 12
  local bw = (W - 4) // n
  local top, bottom = H - 22 * K, H - 2
  local maxh = bottom - top
  for i = 1, n do
    local h
    if now.st == "play" then
      local old = heights[i] or 0
      h = math.max(2, math.min(maxh, (old + math.random(2, maxh)) // 2))
    else
      h = 2
    end
    if force or h ~= heights[i] then
      heights[i] = h
      local x = 2 + (i - 1) * bw
      screen.fill(x, top, bw - 2, maxh - h, screen.BLACK)
      screen.fill(x, bottom - h, bw - 2, h, now.st == "play" and (h > maxh * 3 // 4 and screen.HI or screen.FG) or screen.DIM)
    end
  end
end
local function draw()
  if not screen.on() then return end
  local W, H, K = screen.width, screen.height, k()
  screen.clear(screen.BLACK)
  screen.text("VOCALINO", 1, 1, K, screen.DIM)
  local tag = ({ play = now.src == "yt" and "PLAYING" or "LIVE", pause = "PAUSED", load = "TUNING...", err = "NO SIGNAL", off = "RADIO" })[now.st] or "RADIO"
  screen.text(tag, W - screen.textwidth(tag, K) - 1, 1, K, now.st == "play" and screen.HI or screen.DIM)
  local name = now.name ~= "" and now.name:upper() or "OPEN THE PAGE"
  local info = now.name ~= "" and now.info:upper() or "ON A PHONE OR PC"
  local s = 3 * K
  while s > K and screen.textwidth(name, s) > W - 4 do s = s - 1 end
  local cols = (W - 4) // (6 * s)
  screen.text(name:sub(1, cols), 2, 11 * K, s, screen.FG)
  local y = 11 * K + 8 * s + 2 * K
  if #name > cols and y + 8 * s < H - 24 * K then   -- a long name: a second line
    screen.text(name:sub(cols + 1, 2 * cols), 2, y, s, screen.FG)
    y = y + 8 * s + 2 * K
  end
  screen.text(info:sub(1, (W - 4) // (6 * K)), 2, y, K, screen.DIM)
  barsAll = true    -- the bars in the next call (big letters are slow: ~20 ms)
end

-- Vocalino's face: two eyes (they blink; they look up while it thinks) and what it says. It is
-- also the home screen when nothing plays: it looks around, shows the time and what is paused,
-- and falls asleep after 10 minutes with nobody (eyes shut); a word or the button wakes it.
local blinkAt, blinking, faceShown, looked, textDirty, textAt, faceMode = 0, false, false, 0, false, 0, ""
local gaze, gazeAt, lastAct, asleep, pageAt, shownMin, wasAns = 0, 0, 0, false, -100000, -1, false
local DAYS = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" }
local MONTHS = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" }
local function act() lastAct = time.millis(); if asleep then asleep = false; dirty = true end end
-- The screen is drawn a piece at a time (each call must stay well under 50 ms): the whole face
-- in 3 calls when the mode changes, the text strip alone when only the words change (4 times a
-- second at most), the eyes alone when they blink or move.
local function answering() return face.mode ~= "idle" or time.millis() - face.at < 15000 end
local function faceOn() return answering() or not (now.st == "play" or now.st == "load") end
local function eye(cx, cy, w, h, c)
  local r = math.min(w, h) // 2
  if h <= 2 * r + 1 and w <= 2 * r + 1 then screen.circle(cx, cy, r, c, true) return end
  local x, y = cx - w // 2, cy - h // 2
  screen.fill(x + r, y, w - 2 * r, h, c)
  screen.fill(x, y + r, w, h - 2 * r, c)
  screen.circle(x + r, y + r, r, c, true); screen.circle(x + w - r - 1, y + r, r, c, true)
  screen.circle(x + r, y + h - r - 1, r, c, true); screen.circle(x + w - r - 1, y + h - r - 1, r, c, true)
end
local function eyes()
  local W, H, K = screen.width, screen.height, k()
  local top, bot = 10 * K, H - 26 * K
  local cy, w, h = (top + bot) // 2, W // 6, (bot - top) * 3 // 4
  local bw = w * 2                                -- only around the eyes is cleaned (the screen is slow)
  screen.fill(W // 2 - W // 5 - bw // 2, top, bw, bot - top, screen.BLACK)
  screen.fill(W // 2 + W // 5 - bw // 2, top, bw, bot - top, screen.BLACK)
  local c = face.mode == "listen" and screen.HI or screen.FG
  local dx, dy = 0, 0
  if asleep then                                   -- shut: two lines
    screen.fill(W // 2 - W // 5 - w // 2, cy + h // 4, w, 3 * K, screen.DIM)
    screen.fill(W // 2 + W // 5 - w // 2, cy + h // 4, w, 3 * K, screen.DIM)
    return
  end
  if face.mode == "idle" then dx = gaze * w // 3 end
  if face.mode == "think" then dx, dy = (looked % 3 - 1) * w // 4, -h // 6 end
  if face.mode == "listen" then w, h = w * 6 // 5, math.min(bot - top - 2, h * 6 // 5) end
  if blinking then h = 4 * K end
  eye(W // 2 - W // 5 + dx, cy + dy, w, h, c)
  eye(W // 2 + W // 5 + dx, cy + dy, w, h, c)
end
local function faceText()
  local W, H, K = screen.width, screen.height, k()
  local cols = (W - 4) // (6 * K)
  local t = face.text:upper()
  if not answering() then                          -- at home: the time, and what is ready or paused
    local d = time.valid() and time.date() or nil
    local l1 = d and string.format("%02d:%02d %s %d %s", d.hour, d.min, DAYS[d.wday] or "", d.day, MONTHS[d.month] or "") or ""
    shownMin = d and d.min or -1
    local l2 = now.name ~= "" and now.name:upper() .. (now.st == "pause" and " (PAUSED)" or now.st == "err" and " (NO SIGNAL)" or "")
      or (time.millis() - pageAt < 10000 and "SAY OR WRITE A COMMAND" or "OPEN THE PAGE ON A PHONE")
    t = l1 .. string.rep(" ", math.max(1, cols - #l1)) .. l2
  end
  local y = H - 24 * K
  screen.fill(0, y, W, H - y, screen.BLACK)
  for i = 0, 1 do                                  -- two lines, broken between words
    if t == "" then break end
    local line = t:sub(1, cols)
    if #t > cols then
      local cut = line:match("^.*() ")
      if cut and cut > cols // 2 then line = t:sub(1, cut - 1) end
    end
    t = t:sub(#line + 1):gsub("^ +", "")
    if i == 1 and t ~= "" then line = line:sub(1, cols - 3) .. "..." end
    screen.text(line, 2, y + i * 11 * K, K, screen.FG)
  end
end
local function faceDraw()
  local W, K = screen.width, k()
  screen.clear(screen.BLACK)
  screen.text("VOCALINO", 1, 1, K, screen.DIM)
  local tag = asleep and "Z z z" or ({ listen = "LISTENING", think = "THINKING...", talk = "" })[face.mode] or ""
  if tag ~= "" then screen.text(tag, W - screen.textwidth(tag, K) - 1, 1, K, face.mode == "listen" and screen.HI or screen.DIM) end
  faceMode = face.mode
end

function start()
  lastAct = time.millis()
  -- the garbage is collected often, a little at a time: the app stays well under its 96 KB
  -- (by default Lua lets it grow to twice what is used, then a long collection: with a
  -- redraw in the same call it could pass the 50 ms)
  collectgarbage("incremental", 120, 300)
  local s = files.exists("radio.json") and json.decode(files.read("radio.json") or "")
  if type(s) == "table" then
    for _, x in ipairs(s.fav or {}) do local st = station(x) if st then fav[#fav + 1] = st end end
    def = tostring(s.def or "")
    vol = tonumber(s.vol) or 80
  end
  for _, f in ipairs(fav) do if f.id == def then now.name, now.info = f.name, "PRESS PLAY ON THE PAGE" end end
  local y = files.exists("youtube.json") and json.decode(files.read("youtube.json") or "")
  if type(y) == "table" then
    ytSeq = tonumber(y.seq) or 1
    for _, x in ipairs(y.list or {}) do
      if type(x) == "table" and (okV(x.v) or okL(x.list)) then
        yt[#yt + 1] = { id = tonumber(x.id) or 0, v = okV(x.v) and x.v or "", list = okL(x.list) and x.list or "", name = tostring(x.name or ""):sub(1, 120) }
      end
    end
  end
  local v = files.exists("voice.json") and json.decode(files.read("voice.json") or "")
  if type(v) == "table" then
    if type(v.vc) == "table" then
      vc.lang = v.vc.lang == "en" and "en" or "it"
      vc.model = v.vc.model == "base" and "base" or "tiny"
      vc.speak = v.vc.speak ~= false
      vc.chat = ({ off = 1, ["local"] = 1, claude = 1 })[v.vc.chat] and v.vc.chat or "off"
      vc.cmodel = CMODELS[v.vc.cmodel] and v.vc.cmodel or "claude-opus-5-5"
      vc.web = v.vc.web and true or false
      if type(v.vc.place) == "table" then vc.place = { name = str(v.vc.place.name, 60), lat = tonumber(v.vc.place.lat) or 0, lon = tonumber(v.vc.place.lon) or 0 } end
      for _, c in ipairs(type(v.vc.cmds) == "table" and v.vc.cmds or {}) do
        if type(c) == "table" and #vc.cmds < MAXCMD then vc.cmds[#vc.cmds + 1] = { when = str(c.when, 60), say = str(c.say, 200), run = str(c.run, 200) } end
      end
    end
    if type(v.ai) == "table" then ai.key = str(v.ai.key, 200) end
    if type(v.tg) == "table" then
      tg.token, tg.on = str(v.tg.token, 80), v.tg.on and true or false
      for _, c in ipairs(type(v.tg.chats) == "table" and v.tg.chats or {}) do
        if type(c) == "table" and #tg.chats < 5 then tg.chats[#tg.chats + 1] = { id = str(c.id, 20), name = str(c.name, 40) } end
      end
    end
  end
  draw()
end
local step = 0    -- the face is drawn in 3 ticks: frame and title, eyes, text
local function anyDraw()
  if faceOn() then faceShown = true; faceDraw(); step = 1 else faceShown = false; step = 0; draw() end
end
function redraw() anyDraw() end
function tick(ms)
  local t = time.millis()
  if face.mode ~= "idle" and t - face.at > 120000 then face.mode = "idle"; dirty = true end   -- the page went away
  if faceShown ~= faceOn() or (faceShown and face.mode ~= faceMode) then dirty = true end
  local an = answering()
  if an ~= wasAns then wasAns = an; textDirty = true end        -- the answer's 15 s are over: the clock again
  if dirty then dirty = false; textDirty = false; anyDraw() return end
  if collectgarbage("count") > 72 then collectgarbage() return end   -- ~1 ms: RAM stays far from the 96 KB
  if not screen.on() then return end
  if barsAll then barsAll = false; if not faceShown then bars(true) end return end
  if step == 1 then step = 2; eyes() return end
  if step == 2 then step = 0; textAt = t; faceText() return end
  if faceShown and textDirty and t - textAt > 250 then textDirty = false; textAt = t; faceText() return end
  if faceShown and not asleep and face.mode == "idle" and not answering() then
    if t - lastAct > 600000 then asleep = true; dirty = true return end
    local d = time.valid() and time.date() or nil
    if d and d.min ~= shownMin then textDirty = true end   -- the clock
    if not blinking and t - gazeAt > 5000 + (looked % 5) * 900 then   -- it looks around
      gazeAt = t; looked = looked + 1; gaze = gaze ~= 0 and 0 or (looked % 2 == 0 and 1 or -1); eyes() return
    end
  end
  if faceShown and asleep then return end
  if faceShown then
    if face.mode == "think" and t - barsAt > 400 then barsAt = t; looked = looked + 1; eyes()
    elseif not blinking and t - blinkAt > 3500 + (looked % 4) * 700 and face.mode ~= "think" then blinking, blinkAt = true, t; looked = looked + 1; eyes()
    elseif blinking and t - blinkAt > 140 then blinking = false; eyes() end
  elseif now.st == "play" and t - barsAt > 110 then barsAt = t; bars(false) end
end
function button(kind)
  act()
  cmd = kind == "long" and "next" or "toggle"
  cmdSeq = cmdSeq + 1
end

-- ------------------------------------------------------------------ for the page
web.on("/state", "read", function(req)
  pageAt = time.millis()
  return { fav = fav, def = def, vol = vol, cmd = cmd, seq = cmdSeq, yt = yt }
end)
web.on("/now", "read", function(req)              -- what plays, for the screen
  local a = json.decode(req.body or "") or {}
  local st = tostring(a.st or "off")
  if not ({ off = 1, load = 1, play = 1, pause = 1, err = 1 })[st] then st = "off" end
  local name, info = tostring(a.name or ""):sub(1, 80), tostring(a.info or ""):sub(1, 60)
  local src = a.src == "yt" and "yt" or "radio"
  pageAt = time.millis()
  if name ~= now.name or info ~= now.info or st ~= now.st or src ~= now.src then
    if st ~= now.st then act() end
    now.name, now.info, now.st, now.src = name, info, st, src
    dirty = true
  end
  return { ok = true }
end)
web.on("/fav", "write", function(req)             -- {station} adds it, {id, del = true} removes it
  local a = json.decode(req.body or "") or {}
  if a.del then
    for i, f in ipairs(fav) do if f.id == a.id then table.remove(fav, i) break end end
    if def == a.id then def = "" end
  else
    local st = station(a.station)
    if not st then return 400, "text/plain", "Not a radio" end
    for _, f in ipairs(fav) do if f.id == st.id then return { ok = true } end end
    if #fav >= MAXFAV then return 409, "text/plain", "At most " .. MAXFAV .. " favourites" end
    fav[#fav + 1] = st
    if def == "" then def = st.id end
  end
  save()
  return { ok = true }
end)
web.on("/def", "write", function(req)             -- {id}: the radio that is ready when the app opens
  local a = json.decode(req.body or "") or {}
  def = tostring(a.id or "")
  save()
  return { ok = true }
end)
web.on("/move", "write", function(req)            -- {id, by = -1 | 1}: the order of the favourites
  local a = json.decode(req.body or "") or {}
  for i, f in ipairs(fav) do
    if f.id == a.id then
      local j = i + (tonumber(a.by) or 0)
      if j >= 1 and j <= #fav then fav[i], fav[j] = fav[j], fav[i] end
      break
    end
  end
  save()
  return { ok = true }
end)
web.on("/vol", "read", function(req)
  local v = tonumber((json.decode(req.body or "") or {}).v)
  if v then vol = math.max(0, math.min(100, math.floor(v))); save() end
  return { ok = true }
end)

-- YouTube: what is saved (the page plays it with YouTube's player)
web.on("/ytadd", "write", function(req)           -- {v, list, name}
  local a = json.decode(req.body or "") or {}
  local v, l = okV(a.v) and a.v or "", okL(a.list) and a.list or ""
  if v == "" and l == "" then return 400, "text/plain", "Not a YouTube link" end
  for _, x in ipairs(yt) do if x.v == v and x.list == l then return 409, "text/plain", "Already in the list" end end
  if #yt >= MAXYT then return 409, "text/plain", "At most " .. MAXYT .. " links" end
  yt[#yt + 1] = { id = ytSeq, v = v, list = l, name = tostring(a.name or ""):sub(1, 120) }
  ytSeq = ytSeq + 1
  saveYt()
  return { ok = true }
end)
web.on("/ytdel", "write", function(req)           -- {id}
  local _, i = ytFind(tonumber((json.decode(req.body or "") or {}).id) or -1)
  if i then table.remove(yt, i); saveYt() end
  return { ok = true }
end)
web.on("/ytmove", "write", function(req)          -- {id, by}
  local a = json.decode(req.body or "") or {}
  local _, i = ytFind(tonumber(a.id) or -1)
  local j = i and i + (tonumber(a.by) or 0)
  if j and j >= 1 and j <= #yt then yt[i], yt[j] = yt[j], yt[i]; saveYt() end
  return { ok = true }
end)
web.on("/ytname", "read", function(req)           -- {id, name}: the title YouTube's player told (once)
  local a = json.decode(req.body or "") or {}
  local x = ytFind(tonumber(a.id) or -1)
  if x and x.name == "" then x.name = tostring(a.name or ""):sub(1, 120); saveYt() end
  return { ok = true }
end)

-- ------------------------------------------------------------------ the voice
local function vview() return { lang = vc.lang, model = vc.model, speak = vc.speak, place = vc.place, cmds = vc.cmds,
                                 chat = vc.chat, cmodel = vc.cmodel, web = vc.web } end
web.on("/vstate", "read", function(req)            -- the settings (not Telegram's key), and the board
  local i = sys.info()
  return { vc = vview(), mic = i.mic and true or false, tg = { on = tg.on, set = tg.token ~= "", chats = #tg.chats }, ai = { set = ai.key ~= "" } }
end)
web.on("/vset", "write", function(req)             -- {lang, model, speak, place}
  local a = json.decode(req.body or "") or {}
  if a.lang then vc.lang = a.lang == "en" and "en" or "it" end
  if a.model then vc.model = a.model == "base" and "base" or "tiny" end
  if a.speak ~= nil then vc.speak = a.speak and true or false end
  if a.chat and ({ off = 1, ["local"] = 1, claude = 1 })[a.chat] then vc.chat = a.chat end
  if a.cmodel and CMODELS[a.cmodel] then vc.cmodel = a.cmodel end
  if a.web ~= nil then vc.web = a.web and true or false end
  if type(a.place) == "table" then
    local lat, lon = tonumber(a.place.lat) or 0, tonumber(a.place.lon) or 0
    if math.abs(lat) > 90 or math.abs(lon) > 180 then return 400, "text/plain", "Not a place" end
    vc.place = { name = str(a.place.name, 60), lat = lat, lon = lon }
  end
  saveV()
  return { ok = true }
end)
web.on("/vcmd", "write", function(req)             -- {when, say, run} adds one, {del = i} removes it
  local a = json.decode(req.body or "") or {}
  if a.del then
    local i = tonumber(a.del)
    if i and vc.cmds[i] then table.remove(vc.cmds, i) end
  else
    local w = str(a.when, 60):lower():gsub("^%s+", ""):gsub("%s+$", "")
    if #w < 2 then return 400, "text/plain", "Write what you will say" end
    if str(a.say, 200) == "" and str(a.run, 200) == "" then return 400, "text/plain", "Write what Vocalino answers or does" end
    if #vc.cmds >= MAXCMD then return 409, "text/plain", "At most " .. MAXCMD .. " commands" end
    vc.cmds[#vc.cmds + 1] = { when = w, say = str(a.say, 200), run = str(a.run, 200) }
  end
  saveV()
  return { ok = true }
end)
web.on("/face", "read", function(req)              -- {mode, text}: Vocalino's eyes on the screen
  local a = json.decode(req.body or "") or {}
  local m = ({ idle = 1, listen = 1, think = 1, talk = 1 })[a.mode] and a.mode or "idle"
  if m ~= "idle" then act() end
  local t = a.text and str(a.text, 120) or face.text
  if m ~= face.mode or t ~= face.text or m ~= "idle" then
    if t ~= face.text then textDirty = true end
    if m ~= face.mode and not faceShown then dirty = true end   -- (a new mode while the face is shown: tick sees it)
    face.mode, face.text = m, t
    face.at = time.millis()
  end
  return { ok = true }
end)
web.on("/stats", "read", function(req) return sys.info() end)
-- Telegram: the bot's key stays here, and only the master's page gets it (that page talks with Telegram)
web.on("/tg", "master", function(req)              -- {token, on, addchat = {id, name}, delchat = id}
  local a = json.decode(req.body or "") or {}
  local ch = false
  if a.token ~= nil then
    local t = str(a.token, 80)
    if t ~= "" and not t:match("^%d+:[%w_%-]+$") then return 400, "text/plain", "That is not a bot's key (it looks like 123456:ABC-...)" end
    if t ~= tg.token then tg.token, tg.chats, ch = t, {}, true end
  end
  if a.on ~= nil then tg.on, ch = a.on and true or false, true end
  if type(a.addchat) == "table" then
    local id = str(a.addchat.id, 20)
    if not id:match("^%-?%d+$") then return 400, "text/plain", "Not a chat" end
    local have = false
    for _, c in ipairs(tg.chats) do if c.id == id then have = true end end
    if not have then
      if #tg.chats >= 5 then return 409, "text/plain", "At most 5 chats" end
      tg.chats[#tg.chats + 1] = { id = id, name = str(a.addchat.name, 40) }; ch = true
    end
  end
  if a.delchat then
    for i, c in ipairs(tg.chats) do if c.id == tostring(a.delchat) then table.remove(tg.chats, i); ch = true break end end
  end
  if ch then saveV() end
  return { token = tg.token, on = tg.on, chats = tg.chats }
end)
web.on("/lease", "master", function(req)           -- {id}: one page only talks with Telegram (40 s, renewed)
  local id = str((json.decode(req.body or "") or {}).id, 20)
  local t = time.millis()
  if lease.id == id or t - lease.at > 40000 then lease.id, lease.at = id, t; return { ok = true } end
  return { ok = false, ago = (t - lease.at) // 1000 }
end)

-- what the NAS apps know (the "nas" permission, QuasiOS 1.0.4): Weather's place, BTC etc.'s symbols
web.on("/nas", "read", function(req)
  if not nas then return { none = true } end
  return { place = nas.place() or { name = "" }, symbols = nas.symbols() }
end)
web.on("/quote", "read", function(req)            -- {syms = {...}}: the prices; {wait = true} while the board asks
  if not nas then return 501, "text/plain", "This QuasiOS can't ask prices: update it" end
  local a = json.decode(req.body or "") or {}
  local out = {}
  for i, sym in ipairs(type(a.syms) == "table" and a.syms or {}) do
    if i > 8 then break end
    local ok, q, why = pcall(nas.quote, tostring(sym))
    out[#out + 1] = ok and q and { sym = sym, price = q.price, prev = q.prev, cur = q.cur, name = q.name, ago = q.ago }
                    or { sym = sym, wait = ok and not why or nil, err = (not ok and tostring(q)) or why }
  end
  return { q = out }
end)

-- Claude (Anthropic's API) with the user's own key: it stays here, only the master's page gets it
web.on("/ai", "master", function(req)              -- {key}: sets it ("" removes it); {} reads it
  local a = json.decode(req.body or "") or {}
  if a.key ~= nil then
    local k = str(a.key, 200)
    if k ~= "" and not k:match("^sk%-ant%-[%w_%-]+$") then return 400, "text/plain", "That is not an Anthropic API key (it starts with sk-ant-)" end
    ai.key = k
    saveV()
  end
  return { key = ai.key }
end)
