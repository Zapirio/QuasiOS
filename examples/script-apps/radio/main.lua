-- Radio: the web radio. It plays on the phone or computer that opens the page (and its Bluetooth
-- speakers), or on the board (Settings > Sound: the board's speakers, a Bluetooth speaker through
-- the QuasiOS Companion): there the board plays MP3 and AAC radios itself (qa.sound.radio).
-- Here: the favourites and the default station, and on the screen what plays, with bars that move.
-- Its button: short = play / pause, long = the next favourite (the page does it: it asks here
-- every second or two).
-- The list of the radios is radio-browser.info's (free, made by its users), asked by the page.
-- Vocalino opens it with a request (qa.openApp("radio", '{"play":"..."}')): the page plays it.
local fav, def, vol = {}, "", 80
local now = { name = "", info = "", st = "off" }   -- st: off | load | play | pause | err
local cmd, cmdSeq = "", 0
local MAXFAV = 50

local function save() files.write("radio.json", json.encode({ fav = fav, def = def, vol = vol })) end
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
-- (on an e-ink: the station's name and logo, screen.paper, sent by the page: /paper)
local dirty, barsAt, heights, barsAll = true, 0, {}, false
local phase, lastStyle = 0, ""
local function k() return screen.height >= 150 and 2 or 1 end
-- The sound waves (Settings > Screen > Sound waves: bars, a line, or off). When the board plays
-- (its speakers, a Bluetooth speaker) they follow the real sound (sound.bars / sound.wave); when the
-- phone plays, the board doesn't hear it: they only move.
local function bars(force)
  local W, H = screen.width, screen.height
  local K = k()
  local top, bottom = H - 22 * K, H - 2
  local maxh = bottom - top
  local style = sound.style()
  if style ~= lastStyle then lastStyle = style; force = true; heights = {}; screen.fill(0, top, W, maxh + 1, screen.BLACK) end
  if style == "off" then if force then screen.fill(0, top, W, maxh + 1, screen.BLACK) end return end
  local on = now.st == "play"
  if style == "line" then
    local w = on and sound.wave(48) or nil
    screen.fill(0, top, W, maxh + 1, screen.BLACK)
    local mid, px, py = top + maxh // 2, nil, nil
    phase = phase + 0.7
    for i = 0, 47 do
      local v = 0
      if w then v = w[i + 1]
      elseif on then v = math.sin(i / 47 * 12.6 + phase) * (25 + math.random(0, 45)) end
      local x = 2 + i * (W - 4) // 47
      local y = mid - v * (maxh // 2 - 1) // 100
      if px then screen.line(px, py, x, y, on and screen.HI or screen.DIM) end
      px, py = x, y
    end
    return
  end
  local n = 12
  local bw = (W - 4) // n
  local real = on and sound.bars(n) or nil
  for i = 1, n do
    local h
    if real then h = math.max(2, math.min(maxh, ((heights[i] or 0) + real[i] * maxh // 100 * 2) // 3))
    elseif on then
      local old = heights[i] or 0
      h = math.max(2, math.min(maxh, (old + math.random(2, maxh)) // 2))
    else
      h = 2
    end
    if force or h ~= heights[i] then
      heights[i] = h
      local x = 2 + (i - 1) * bw
      screen.fill(x, top, bw - 2, maxh - h, screen.BLACK)
      screen.fill(x, bottom - h, bw - 2, h, on and (h > maxh * 3 // 4 and screen.HI or screen.FG) or screen.DIM)
    end
  end
end
local function draw()
  if not screen.on() then return end
  local W, H, K = screen.width, screen.height, k()
  screen.clear(screen.BLACK)
  screen.text("RADIO", 1, 1, K, screen.DIM)
  local tag = ({ play = "LIVE", pause = "PAUSED", load = "TUNING...", err = "NO SIGNAL", off = "" })[now.st] or ""
  if tag ~= "" then screen.text(tag, W - screen.textwidth(tag, K) - 1, 1, K, now.st == "play" and screen.HI or screen.DIM) end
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

function start()
  local s = files.exists("radio.json") and json.decode(files.read("radio.json") or "")
  if type(s) == "table" then
    for _, x in ipairs(s.fav or {}) do local st = station(x) if st then fav[#fav + 1] = st end end
    def = tostring(s.def or "")
    vol = tonumber(s.vol) or 80
  end
  for _, f in ipairs(fav) do if f.id == def then now.name, now.info = f.name, "PRESS PLAY ON THE PAGE" end end
  draw()
end
function redraw() draw() end
function tick(ms)
  if dirty then dirty = false; draw() return end
  if not screen.on() then return end
  if barsAll then barsAll = false; bars(true) return end
  local t = time.millis()
  if now.st == "play" and t - barsAt > (sound.style() == "line" and 90 or 110) then barsAt = t; bars(false) end
end
function button(kind)
  cmd = kind == "long" and "next" or "toggle"
  cmdSeq = cmdSeq + 1
end

-- ------------------------------------------------------------------ for the page
web.on("/state", "read", function(req)
  return { fav = fav, def = def, vol = vol, cmd = cmd, seq = cmdSeq, eink = screen.kind == "eink" }
end)
-- the e-ink: {name, info, hex, w, h}: the station's name, and its logo in black and white (hex, 1 bit
-- a pixel, rows of (w+7)/8 bytes), made by the page from the logo (qa.img)
local paperWas = ""
web.on("/paper", "read", function(req)
  local a = json.decode(req.body or "") or {}
  local name, info = tostring(a.name or ""):sub(1, 40), tostring(a.info or ""):sub(1, 60)
  local hex, w, h = tostring(a.hex or ""), math.floor(tonumber(a.w) or 0), math.floor(tonumber(a.h) or 0)
  local key = name .. "|" .. info .. "|" .. #hex
  if key == paperWas then return { ok = true } end   -- the same: no 12 s refresh again
  paperWas = key
  local bits = nil
  if w > 0 and h > 0 and w <= 160 and h <= 160 and #hex == ((w + 7) // 8) * h * 2 and hex:match("^%x+$") then
    bits = hex:gsub("%x%x", function(c) return string.char(tonumber(c, 16)) end)
  else w, h = 0, 0 end
  return { ok = screen.paper(name, info, bits, w, h) }
end)
web.on("/now", "read", function(req)              -- what plays, for the screen
  local a = json.decode(req.body or "") or {}
  local st = tostring(a.st or "off")
  if not ({ off = 1, load = 1, play = 1, pause = 1, err = 1 })[st] then st = "off" end
  local name, info = tostring(a.name or ""):sub(1, 80), tostring(a.info or ""):sub(1, 60)
  if name ~= now.name or info ~= now.info or st ~= now.st then
    now.name, now.info, now.st = name, info, st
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
