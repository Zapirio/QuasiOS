-- AI Corrector: takes out of a text the characters AI tools leave in it (invisible ones,
-- odd spaces, typographic quotes and dashes, look-alike letters), as the AI Corrector
-- add-in for Word does. The phone or PC that opens the page does all the work (ac.js):
-- the text never reaches the board. The board keeps the settings and the totals
-- (data/state.json) and shows the last result on its screen.
-- Copyright 2026 Zapirio. Licensed under the Apache License, Version 2.0.

local cfg, stats = {}, { texts = 0, fixed = 0 }
local ready, startedAt = false, 0               -- LOADING until the page asks /get (or 90 s)
local last = nil                                 -- the last result: { n = changes, what = "TEXT" / "FILE" }

local function save() files.write("state.json", json.encode({ cfg = cfg, stats = stats })) end

-- ------------------------------------------------------------------ the screen
local ACC = nil
local function line(t, y, maxS, colour)          -- centred, as big as fits (at most maxS)
  local W = screen.width
  local s = math.max(1, math.min(maxS, (W - 4) // (#t * 6)))
  screen.text(t, (W - screen.textwidth(t, s)) // 2, y, s, colour, screen.BLACK)
  return 8 * s
end

local function short(n)
  if n >= 1000000 then return string.format("%.1fM", n / 1000000) end
  if n >= 10000 then return string.format("%dK", n // 1000) end
  return tostring(n)
end

local function draw()
  if not screen.present or not screen.on() then return end
  ACC = ACC or screen.rgb(167, 139, 250)
  local W, H = screen.width, screen.height
  local k = math.max(1, H // 80)
  screen.clear(screen.BLACK)
  local y = 3 * k
  y = y + line("AI CORRECTOR", y, 2 * k, ACC) + 6 * k
  if not ready then
    line("LOADING...", y, 2 * k, screen.FG)
  elseif last then
    if last.n > 0 then
      y = y + line(short(last.n) .. " FIXED", y, 3 * k, screen.rgb(74, 222, 128)) + 3 * k
      line("IN THE " .. last.what, y, k, screen.FG)
    else
      y = y + line("ALREADY CLEAN", y, 2 * k, screen.rgb(74, 222, 128)) + 3 * k
      line("NOTHING TO FIX", y, k, screen.FG)
    end
  else
    y = y + line("READY", y, 3 * k, screen.FG) + 3 * k
    line("PASTE A TEXT ON THE PHONE", y, k, screen.FG)
  end
  if stats.texts > 0 then
    line(short(stats.texts) .. " TEXTS  " .. short(stats.fixed) .. " FIXED", H - 9 * k, k, screen.rgb(140, 140, 160))
  end
end

-- ------------------------------------------------------------------ the app
function start()
  if files.exists("state.json") then
    local ok, t = pcall(json.decode, files.read("state.json"))
    if ok and type(t) == "table" then
      if type(t.cfg) == "table" then cfg = t.cfg end
      if type(t.stats) == "table" then
        stats.texts = math.tointeger(tonumber(t.stats.texts) or 0) or 0
        stats.fixed = math.tointeger(tonumber(t.stats.fixed) or 0) or 0
      end
    end
  end
  startedAt = time.millis()
  draw()
  web.on("/get", "read", function()
    if not ready then ready = true; draw() end
    return { cfg = cfg, stats = stats }
  end)
  -- the page's choices (only preferences: any user)
  web.on("/set", "read", function(req)
    if #(req.body or "") > 2000 then return 400, "text/plain", "too big" end
    local ok, t = pcall(json.decode, req.body or "")
    if not ok or type(t) ~= "table" then return 400, "text/plain", "not JSON" end
    cfg = t; save()
    return { ok = true }
  end)
  -- after a cleaning: how many changes (only the number: the text stays on the phone)
  web.on("/done", "read", function(req)
    local n = math.tointeger(tonumber(req.args.n) or -1)
    if not n or n < 0 or n > 1e9 then return 400, "text/plain", "bad number" end
    stats.texts = stats.texts + 1
    stats.fixed = stats.fixed + n
    last = { n = n, what = req.args.f == "1" and "FILE" or "TEXT" }
    ready = true
    save(); draw()
    return { stats = stats }
  end)
end

function tick(ms)
  if not ready and time.millis() - startedAt > 90000 then ready = true; draw() end
end

function redraw() draw() end

function stop() save() end
