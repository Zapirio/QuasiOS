-- Image Compressor: the board only keeps the settings and the total saved.
-- The work (decoding, MozJPEG / WebP / OxiPNG) runs on the phone or PC that opens the page,
-- and the pictures go straight between the microSD and that device (the "files" permission).
-- The board's screen (if any) says "READY TO COMPRESS", then "COMPRESSING", then what was saved
-- with a bar like the dashboard's CPU and RAM pages.
local cfg, stats = {}, { files = 0, kb = 0 }

local function save() files.write("state.json", json.encode({ cfg = cfg, stats = stats })) end

-- ------------------------------------------------------------------ the screen
local view = "load"          -- load (the page is starting) | no (this device can't) | idle (ready) | run (a batch) | done (its result)
local R = { i = 0, n = 0, name = "", p = 0, b = 0, a = 0, ready = 0, readyKb = 0 }
local seenAt, dirty = 0, true

-- The 16-segment bar of the dashboard (proc_nas.h drawBar), across the screen.
local function bar(y, h, pct)
  local segs, W = 16, screen.width
  local sw = (W - 2) // segs
  local lit = math.max(0, math.min(segs, (pct * segs + 50) // 100))
  for i = 0, segs - 1 do
    screen.fill(1 + i * sw, y, sw - 2, h, i < lit and (pct >= 90 and screen.HI or screen.FG) or screen.DIM)
  end
end

local function draw()
  if not screen.on() then return end
  local W, H = screen.width, screen.height
  screen.clear(screen.BLACK)
  if view == "done" and R.err then   -- nothing could be done: a warning sign and ERROR
    local k = H >= 150 and 2 or 1
    local th = H - 8 * k                       -- the triangle, as tall as the screen
    local tw = th * 9 // 8
    local tx, ty = 4 * k, 4 * k
    screen.tri(tx + tw // 2, ty, tx, ty + th, tx + tw, ty + th, screen.HI)
    local bw, bx = math.max(2, tw // 9), tx + tw // 2
    screen.fill(bx - bw // 2, ty + th * 3 // 10, bw, th * 2 // 5, screen.BLACK)     -- the "!"
    screen.fill(bx - bw // 2, ty + th * 3 // 4, bw, bw, screen.BLACK)
    local x0 = tx + tw + 6 * k
    local sx = math.max(1, (W - x0 - 2) // (5 * 6))
    local sy = math.max(sx, math.min(sx * 3, th * 2 // 3 // 7))
    screen.text("ERROR", x0, (H - 7 * sy) // 2, sx, screen.HI, screen.BLACK, sy)
    return
  end
  if view == "done" then   -- the dashboard's CPU and RAM page (proc_nas.h drawDash), the same sizes
    local pct = R.b > 0 and math.floor(100 * (R.b - R.a) / R.b + 0.5) or 0
    local val = pct >= 100 and "MAX" or pct .. "%"
    local k = H >= 150 and 2 or 1
    local TS, TY = 4 * k, 6 * k                -- 4 wide, 6 tall ("SAVED" is longer than "CPU": narrower if both don't fit)
    while TS > 1 and screen.textwidth("SAVED" .. val, TS) + 4 * k + 1 > W do TS = TS - 1 end
    local bottom = 2 * k + 7 * TY              -- the text, from the top down to here
    local labW = screen.textwidth("SAVED", TS)
    screen.text("SAVED", 1, bottom - 7 * TY, TS, screen.FG, screen.BLACK, TY)
    local x0, sz = labW + 4 * k, TS            -- the value: right-aligned, narrower if it doesn't fit
    while sz > 1 and screen.textwidth(val, sz) > W - x0 do sz = sz - 1 end
    screen.text(val, W - screen.textwidth(val, sz), bottom - 7 * TY, sz, screen.FG, screen.BLACK, TY)
    local barY = bottom + 7 * k
    bar(barY, H - 2 * k - barY, pct)
    return
  end
  -- otherwise the words, as big as the screen takes
  local lines = view == "run" and { "COMPRESSING" } or view == "load" and { "LOADING" }
             or view == "no" and { "USE ANOTHER", "DEVICE" } or { "READY TO", "COMPRESS" }
  local long = 0
  for _, l in ipairs(lines) do long = math.max(long, #l) end
  local sx = math.max(1, (W - 4) // (long * 6))
  local sy = math.max(1, math.min(sx * 2, (H - 4) // (#lines * 9)))
  local y = (H - (#lines * 9 - 2) * sy) // 2
  for i, l in ipairs(lines) do
    screen.text(l, (W - screen.textwidth(l, sx)) // 2, y + (i - 1) * 9 * sy, sx, screen.FG, screen.BLACK, sy)
  end
end

local show = draw          -- drawn straight on the screen, only when something changes: no frame in RAM

-- ------------------------------------------------------------------ the app
function start()
  seenAt = time.millis()
  if files.exists("state.json") then
    local ok, t = pcall(json.decode, files.read("state.json"))
    if ok and type(t) == "table" then
      if type(t.cfg) == "table" then cfg = t.cfg end
      if type(t.stats) == "table" then stats = t.stats end
    end
  end
  show()
  web.on("/get", "read", function() return { cfg = cfg, stats = stats } end)
  web.on("/set", "read", function(req)       -- the page's choices (any user: they are only preferences)
    if #(req.body or "") > 2000 then return 400, "text/plain", "too big" end
    local ok, t = pcall(json.decode, req.body or "")
    if not ok or type(t) ~= "table" then return 400, "text/plain", "not JSON" end
    cfg = t; save()
    return { ok = true }
  end)
  web.on("/done", "write", function(req)     -- after a batch: how many pictures, how many KB saved
    local n, kb = tonumber(req.args.n) or 0, tonumber(req.args.kb) or 0
    if n > 0 and n < 100000 and kb >= 0 and kb < 1e8 then
      stats.files = (stats.files or 0) + math.floor(n)
      stats.kb = (stats.kb or 0) + math.floor(kb)
      save()
    end
    return stats
  end)
  -- What the page is doing, for the screen: k = ready (pictures chosen) | start | file | end.
  web.on("/show", "read", function(req)
    local a, num = req.args, function(v, d) v = tonumber(v); return v and v == v and math.floor(v) or d end
    if a.k == "load" or a.k == "up" or a.k == "no" then   -- the page: starting / ready / this device can't
      if view == "run" then return { ok = true } end     -- another page is compressing: that goes on showing
      view = a.k == "up" and "idle" or a.k
    elseif a.k == "ready" then
      R.ready, R.readyKb = math.max(0, num(a.n, 0)), math.max(0, num(a.kb, 0))
      if view ~= "idle" then return { ok = true } end
    elseif a.k == "start" then
      view = "run"; R.i, R.n, R.name, R.p, R.b, R.a, R.err = 0, math.max(1, num(a.n, 1)), "", 0, 0, 0, false
    elseif a.k == "file" or a.k == "end" then
      view = a.k == "end" and "done" or "run"
      R.i, R.n = math.max(0, num(a.i, R.i)), math.max(1, num(a.n, R.n))
      R.name = tostring(a.name or ""):sub(1, 60)
      R.p = math.max(-2, math.min(100, num(a.p, 0)))
      R.b, R.a = math.max(0, num(a.b, 0)), math.max(0, num(a.a, 0))
      if a.k == "end" then R.ready = 0; R.err = num(a.ok, 1) == 0 and num(a.f, 0) > 0 end
    else return 400, "text/plain", "k?" end
    seenAt = time.millis(); dirty = true
    return { ok = true }
  end)
end

function tick(ms)
  -- a result stays 30 s; a batch the page stopped telling about (closed) ends after 60 s
  -- LOADING ends after 90 s if the page went away before it was ready
  if (view == "done" and time.millis() - seenAt > 30000) or (view == "run" and time.millis() - seenAt > 60000)
     or ((view == "load" or view == "no") and time.millis() - seenAt > 90000) then
    view = "idle"; dirty = true
  end
  if dirty then dirty = false; show() end
end

function redraw() show() end
