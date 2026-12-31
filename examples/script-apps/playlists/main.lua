-- Playlists: YouTube videos and playlists saved here, played by YouTube's own player, which the
-- system page shows above the app (qa.yt). The board keeps the list and shows on its screen what
-- plays. Its button: short = play / pause, long = the next one (the page does it: it asks here
-- every second or two).
-- Vocalino opens it with a request (qa.openApp("playlists", '{"play":"..."}')): the page plays it.
local yt, ytSeq = {}, 1                            -- {id, v (video), list (playlist), name}
local now = { name = "", info = "", st = "off" }   -- st: off | load | play | pause
local cmd, cmdSeq = "", 0
local MAXYT = 100

local function saveYt() files.write("youtube.json", json.encode({ seq = ytSeq, list = yt })) end
local function okV(v) return type(v) == "string" and #v == 11 and v:match("^[%w_%-]+$") ~= nil end
local function okL(l) return type(l) == "string" and #l >= 10 and #l <= 64 and l:match("^[%w_%-]+$") ~= nil end
local function ytFind(id) for i, x in ipairs(yt) do if x.id == id then return x, i end end end

-- ------------------------------------------------------------------ the screen
local dirty = true
-- The sound waves at the bottom (Settings > Screen > Sound waves: bars, a line, or off). When the
-- board plays they follow the real sound (sound.bars / sound.wave); when the phone plays, the board
-- doesn't hear it: they only move.
local heights, phase, lastStyle, vizAt = {}, 0, "", 0
local function waves(on, force)
  local W, H = screen.width, screen.height
  local K = screen.height >= 150 and 2 or 1
  local top, bottom = H - 22 * K, H - 2
  local maxh = bottom - top
  local style = sound.style()
  if style ~= lastStyle then lastStyle = style; force = true; heights = {}; screen.fill(0, top, W, maxh + 1, screen.BLACK) end
  if style == "off" then return end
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
    elseif on then h = math.max(2, math.min(maxh, ((heights[i] or 0) + math.random(2, maxh)) // 2))
    else h = 2 end
    if force or h ~= heights[i] then
      heights[i] = h
      local x = 2 + (i - 1) * bw
      screen.fill(x, top, bw - 2, maxh - h, screen.BLACK)
      screen.fill(x, bottom - h, bw - 2, h, on and (h > maxh * 3 // 4 and screen.HI or screen.FG) or screen.DIM)
    end
  end
end
local function k() return screen.height >= 150 and 2 or 1 end
local function draw()
  if not screen.on() then return end
  local W, H, K = screen.width, screen.height, k()
  screen.clear(screen.BLACK)
  screen.text("PLAYLISTS", 1, 1, K, screen.DIM)
  local tag = ({ play = "PLAYING", pause = "PAUSED", load = "LOADING..." })[now.st] or ""
  if tag ~= "" then screen.text(tag, W - screen.textwidth(tag, K) - 1, 1, K, now.st == "play" and screen.HI or screen.DIM) end
  local name = now.name ~= "" and now.name:upper() or "OPEN THE PAGE"
  local info = now.name ~= "" and now.info:upper() or "ON A PHONE OR PC"
  local s = 2 * K
  local cols = (W - 4) // (6 * s)
  local y = 12 * K
  for i = 0, 2 do                                  -- up to three lines of the title
    local line = name:sub(i * cols + 1, (i + 1) * cols)
    if line == "" or y + 8 * s > H - 36 * K then break end
    screen.text(line, 2, y, s, screen.FG)
    y = y + 8 * s + 2 * K
  end
  screen.text(info:sub(1, (W - 4) // (6 * K)), 2, H - 33 * K, K, screen.DIM)
  waves(now.st == "play", true)
end

function start()
  local y = files.exists("youtube.json") and json.decode(files.read("youtube.json") or "")
  if type(y) == "table" then
    ytSeq = tonumber(y.seq) or 1
    for _, x in ipairs(y.list or {}) do
      if type(x) == "table" and (okV(x.v) or okL(x.list)) then
        yt[#yt + 1] = { id = tonumber(x.id) or 0, v = okV(x.v) and x.v or "", list = okL(x.list) and x.list or "", name = tostring(x.name or ""):sub(1, 120) }
      end
    end
  end
  draw()
end
function redraw() draw() end
function tick(ms)
  if dirty then dirty = false; draw() return end
  if now.st == "play" and screen.on() then
    local t = time.millis()
    if t - vizAt > (sound.style() == "line" and 90 or 110) then vizAt = t; waves(true, false) end
  end
end
function button(kind)
  cmd = kind == "long" and "next" or "toggle"
  cmdSeq = cmdSeq + 1
end

-- ------------------------------------------------------------------ for the page
web.on("/state", "read", function(req)
  return { yt = yt, cmd = cmd, seq = cmdSeq }
end)
web.on("/now", "read", function(req)              -- what plays, for the screen
  local a = json.decode(req.body or "") or {}
  local st = tostring(a.st or "off")
  if not ({ off = 1, load = 1, play = 1, pause = 1 })[st] then st = "off" end
  local name, info = tostring(a.name or ""):sub(1, 80), tostring(a.info or ""):sub(1, 60)
  if name ~= now.name or info ~= now.info or st ~= now.st then
    now.name, now.info, now.st = name, info, st
    dirty = true
  end
  return { ok = true }
end)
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
