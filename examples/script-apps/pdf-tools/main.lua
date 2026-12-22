-- PDF Tools: scan with the camera, compress, merge, choose pages, pictures or text to PDF, PDF to Word or Excel. The phone or PC that
-- opens the page does all the work (pt.js: pdf-lib, PDF.js, MozJPEG): the PDFs never reach
-- the board. The board serves the tools from the microSD, keeps the settings and the totals
-- (data/state.json) and shows the last result on its screen.
-- Copyright 2026 Zapirio. Licensed under the Apache License, Version 2.0.

local cfg, stats = {}, { jobs = 0, saved = 0 }   -- saved: KB taken away by compressing
local ready, startedAt = false, 0
local last = nil                                  -- { k = "scan" (n = pages) / "zip" / "merge" / "pages" / "topdf" / "office", a = KB after, b = KB before }

local function save() files.write("state.json", json.encode({ cfg = cfg, stats = stats })) end

local ACC
local function line(t, y, maxS, colour)
  local W = screen.width
  local s = math.max(1, math.min(maxS, (W - 4) // (#t * 6)))
  screen.text(t, (W - screen.textwidth(t, s)) // 2, y, s, colour, screen.BLACK)
  return 8 * s
end
local function size(kb)
  if kb >= 1024 * 100 then return string.format("%d MB", kb // 1024) end
  if kb >= 1024 then return string.format("%.1f MB", kb / 1024) end
  return string.format("%d KB", kb)
end

local WHAT = { zip = "COMPRESSED", merge = "MERGED", pages = "PAGES SAVED", topdf = "PDF MADE", office = "CONVERTED", scan = "SCAN SAVED" }

-- The Scan tab, step by step: the page tells what it is doing (/stage) and the screen shows a
-- little moving picture and the words. Each step stays at least a moment, or it couldn't be read.
local STEP = {
  photo  = { "TAKE A", "PHOTO" },     find   = { "FINDING", "THE PAGE" }, crop = { "CROPPING", "..." },
  filter = { "APPLYING", "FILTER" },  page   = { "PAGE", "READY" },       save = { "MAKING", "THE PDF" },
}
-- Only what moves is drawn again: a whole big screen takes too long for the web server.
local step, stepN, stepAt, drawnAt = nil, 0, 0, 0
local todo = 0                                  -- 2: clear the screen, 1: draw the step, 0: only move the picture
local was = nil                                 -- how far the moving picture had come
local queue = {}
local moving = false                            -- not on e-ink
local GREEN, GREY, PAPER, SHADE, INK

local function sheet(x, y, k, paper, ink)       -- 30 x 40: a page with some lines
  screen.fill(x, y, 30 * k, 40 * k, paper)
  screen.fill(x + 4 * k, y + 5 * k, 14 * k, 3 * k, ink)
  for i = 0, 4 do screen.fill(x + 4 * k, y + (12 + i * 5) * k, (i == 4 and 12 or 22) * k, 2 * k, ink) end
end
local function corners(x, y, k, d, colour)      -- around the sheet, d away from it
  local l, r, t, b = x + 3 * k - d, x + 37 * k + d, y + 3 * k - d, y + 47 * k + d
  for _, c in ipairs({ { l, t }, { r - 10 * k, t }, { l, b - 2 * k }, { r - 10 * k, b - 2 * k } }) do screen.fill(c[1], c[2], 10 * k, 2 * k, colour) end
  for _, c in ipairs({ { l, t }, { r - 2 * k, t }, { l, b - 10 * k }, { r - 2 * k, b - 10 * k } }) do screen.fill(c[1], c[2], 2 * k, 10 * k, colour) end
end
-- the picture, in a box of 40 x 50 (and 3 around). first: all of it; then only what changed.
-- t: ms since the step began
local function icon(what, x, y, k, t, first)
  if first then screen.fill(x - 3 * k, y - 3 * k, 46 * k, 56 * k, screen.BLACK); was = nil end
  if what == "photo" then                       -- a phone with a page in its viewfinder, and the flash
    local flash = t % 1800 > 1550
    if first then
      screen.fill(x + 6 * k, y, 28 * k, 50 * k, GREY)
      screen.circle(x + 20 * k, y + 45 * k, 3 * k, screen.WHITE, true)
    end
    if flash == was then return end
    was = flash
    screen.fill(x + 8 * k, y + 4 * k, 24 * k, 36 * k, flash and screen.WHITE or screen.BLACK)
    if not flash then
      screen.fill(x + 13 * k, y + 10 * k, 14 * k, 20 * k, PAPER)
      for i = 0, 3 do screen.fill(x + 15 * k, y + (13 + i * 4) * k, 10 * k, k, INK) end
    end
  elseif what == "find" then                    -- a magnifying glass over the page
    screen.fill(x + 35 * k, y + 5 * k, 8 * k, 43 * k, screen.BLACK)
    screen.fill(x + k, y + 5 * k, 4 * k, 40 * k, screen.BLACK)
    screen.fill(x + 5 * k, y + 45 * k, 30 * k, 4 * k, screen.BLACK)
    sheet(x + 5 * k, y + 5 * k, k, SHADE, INK)
    local a = t / 320
    local cx, cy = x + math.floor((20 + 9 * math.cos(a)) * k), y + math.floor((24 + 10 * math.sin(a)) * k)
    for r = 8 * k, 9 * k do screen.circle(cx, cy, r, ACC) end
    for i = 0, k do screen.line(cx + 6 * k + i, cy + 6 * k, cx + 12 * k + i, cy + 12 * k, ACC) end
  elseif what == "crop" then                    -- four corners closing on the page
    if first then sheet(x + 5 * k, y + 5 * k, k, SHADE, INK) end
    local d = math.floor(math.max(0, 5 - (t % 1400) / 120) * k)
    if d == was then return end
    if was then corners(x, y, k, was, screen.BLACK) end
    corners(x, y, k, d, ACC)
    was = d
  elseif what == "filter" then                  -- a light goes down the page: grey below, white above
    local v = math.min(40, t % 1500 // 30)
    if not was or v < was then
      sheet(x + 5 * k, y + 5 * k, k, SHADE, INK)
      screen.fill(x + 2 * k, y + 45 * k, 36 * k, 2 * k, screen.BLACK)
      was = 0
    else                                        -- the bar's ends, and the grey page under it
      screen.fill(x + 2 * k, y + (5 + was) * k, 3 * k, 2 * k, screen.BLACK)
      screen.fill(x + 35 * k, y + (5 + was) * k, 3 * k, 2 * k, screen.BLACK)
    end
    for i = was, v - 1 do                       -- the clean part, row by row, with its lines again
      screen.fill(x + 5 * k, y + (5 + i) * k, 30 * k, k, screen.WHITE)
      if i >= 5 and i < 8 then screen.fill(x + 9 * k, y + (5 + i) * k, 14 * k, k, screen.BLACK)
      elseif i >= 12 and i < 34 and (i - 12) % 5 < 2 then screen.fill(x + 9 * k, y + (5 + i) * k, (i >= 32 and 12 or 22) * k, k, screen.BLACK) end
    end
    screen.fill(x + 2 * k, y + (5 + v) * k, 36 * k, 2 * k, ACC)
    was = v
  elseif not first then return
  elseif what == "save" then                    -- the pages, one on the other
    sheet(x + 2 * k, y + 8 * k, k, SHADE, INK)
    sheet(x + 8 * k, y + 2 * k, k, screen.WHITE, INK)
    screen.fill(x + 4 * k, y + 28 * k, 24 * k, 12 * k, ACC)
    screen.text("PDF", x + 7 * k, y + 30 * k, k, screen.WHITE, ACC)
  else                                          -- ready: a green tick
    sheet(x + 5 * k, y + 2 * k, k, screen.WHITE, INK)
    screen.circle(x + 31 * k, y + 39 * k, 9 * k, GREEN, true)
    for i = 0, 2 * k do
      screen.line(x + 26 * k, y + 38 * k + i, x + 30 * k, y + 42 * k + i, screen.BLACK)
      screen.line(x + 30 * k, y + 42 * k + i, x + 36 * k, y + 35 * k + i, screen.BLACK)
    end
  end
end

local function drawStep(first)
  local W, H = screen.width, screen.height
  local t = time.millis() - stepAt
  drawnAt = time.millis()
  local wide = W >= H                           -- the picture on the left, the words on the right; else one above the other
  local k = wide and math.max(1, math.min(W // 160, H // 80)) or math.max(1, math.min(W // 80, H // 130))
  local x, y = wide and (W - 156 * k) // 2 + 2 * k or (W - 40 * k) // 2, (H - (wide and 50 or 100) * k) // 2
  icon(step, x, y, k, t, first)
  if not first then return end
  local a, b = STEP[step][1], STEP[step][2]
  local foot
  if step == "photo" then foot = stepN > 0 and (stepN .. (stepN == 1 and " PAGE" or " PAGES") .. " DONE") or "ON YOUR PHONE"
  elseif step == "page" then
    if stepN > 1 then a = stepN .. (stepN < 100 and " PAGES" or "") end
    foot = "NEXT, OR PDF"
  elseif step == "save" then foot = stepN .. (stepN == 1 and " PAGE" or " PAGES")
  else foot = "PAGE " .. stepN end
  local mut, cb = screen.rgb(140, 140, 160), step == "page" and GREEN or screen.FG
  if wide then                                  -- spaces to the full width: they cover the words before
    local pad = function(s, n) return s .. string.rep(" ", n - #s) end
    screen.text(pad(a, 8), x + 48 * k, y + 3 * k, 2 * k, screen.FG, screen.BLACK)
    screen.text(pad(b, 8), x + 48 * k, y + 22 * k, 2 * k, cb, screen.BLACK)
    screen.text(pad(foot, 14), x + 48 * k, y + 42 * k, k, mut, screen.BLACK)
  else
    y = y + 58 * k
    y = y + line(a, y, 2 * k, screen.FG) + 3 * k
    y = y + line(b, y, 2 * k, cb) + 6 * k
    line(foot, y, k, mut)
  end
end

local draw
local function setStep(k, n)                    -- nil: back to the usual screen
  if not k then step = nil; draw(); return end
  todo = (step and screen.width >= screen.height) and 1 or 2
  step, stepN, stepAt = k, n or 0, time.millis()
end

draw = function()
  if not screen.present or not screen.on() then return end
  ACC = ACC or screen.rgb(239, 68, 68)
  if step then
    GREEN, GREY, PAPER = screen.rgb(74, 222, 128), screen.rgb(110, 120, 140), screen.rgb(225, 225, 215)
    SHADE, INK = screen.rgb(150, 145, 130), screen.rgb(70, 70, 80)
    if todo == 2 then screen.clear(screen.BLACK) else drawStep(true) end     -- in two goes: each one stays short
    todo = todo - 1
    return
  end
  local H = screen.height
  local k = math.max(1, H // 80)
  screen.clear(screen.BLACK)
  local y = 3 * k
  y = y + line("PDF TOOLS", y, 2 * k, ACC) + 6 * k
  if not ready then
    line("LOADING...", y, 2 * k, screen.FG)
  elseif last then
    y = y + line(WHAT[last.k] or "DONE", y, 2 * k, screen.rgb(74, 222, 128)) + 4 * k
    if last.k == "zip" and last.b > 0 then
      line(size(last.b) .. " > " .. size(last.a), y, 2 * k, screen.FG)
    else
      local t = size(last.a)
      if (last.n or 0) > 0 then
        local p = last.n .. (last.n == 1 and " PAGE, " or " PAGES, ") .. t
        if screen.textwidth(p, 1) <= screen.width then t = p end
      end
      line(t, y, 2 * k, screen.FG)
    end
  else
    y = y + line("READY", y, 3 * k, screen.FG) + 3 * k
    line("OPEN IT ON THE PHONE", y, k, screen.FG)
  end
  if stats.jobs > 0 then
    line(stats.jobs .. " PDF" .. (stats.saved > 0 and ("  " .. size(stats.saved) .. " SAVED") or ""), H - 9 * k, k, screen.rgb(140, 140, 160))
  end
end

function start()
  if files.exists("state.json") then
    local ok, t = pcall(json.decode, files.read("state.json"))
    if ok and type(t) == "table" then
      if type(t.cfg) == "table" then cfg = t.cfg end
      if type(t.stats) == "table" then
        stats.jobs = math.tointeger(tonumber(t.stats.jobs) or 0) or 0
        stats.saved = math.tointeger(tonumber(t.stats.saved) or 0) or 0
      end
    end
  end
  startedAt = time.millis()
  moving = screen.present and screen.frame(true) and true or false   -- e-ink has no frame (or no memory for it: still pictures)
  screen.frame(false)
  draw()
  web.on("/get", "read", function()
    if not ready then ready = true; draw() end
    return { cfg = cfg, stats = stats }
  end)
  web.on("/set", "read", function(req)
    if #(req.body or "") > 2000 then return 400, "text/plain", "too big" end
    local ok, t = pcall(json.decode, req.body or "")
    if not ok or type(t) ~= "table" then return 400, "text/plain", "not JSON" end
    cfg = t; save()
    return { ok = true }
  end)
  -- the Scan tab: what it is doing now, and the page's number
  web.on("/stage", "read", function(req)
    local k, n = req.args.k, math.tointeger(tonumber(req.args.n) or 0)
    if (k ~= "idle" and not STEP[k]) or not n or n < 0 or n > 999 then return 400, "text/plain", "bad step" end
    ready = true
    if #queue >= 6 then table.remove(queue, 1) end
    queue[#queue + 1] = { k = k, n = n }
    return { ok = true }
  end)
  -- a PDF made: what, its size and (compressing) the size before, in KB. Only numbers.
  web.on("/done", "read", function(req)
    local k = req.args.k
    local a, b = math.tointeger(tonumber(req.args.a) or -1), math.tointeger(tonumber(req.args.b) or 0)
    if not WHAT[k] or not a or a < 0 or not b or b < 0 or a > 1e8 or b > 1e8 then return 400, "text/plain", "bad numbers" end
    stats.jobs = stats.jobs + 1
    if k == "zip" and b > a then stats.saved = stats.saved + (b - a) end
    last = { k = k, a = a, b = b, n = math.tointeger(tonumber(req.args.n) or 0) or 0 }
    ready = true
    save()
    if step or #queue > 0 then queue[#queue + 1] = { k = "idle", n = 0 } else draw() end
    return { stats = stats }
  end)
end

function tick(ms)
  local now = time.millis()
  if #queue > 0 and (not step or step == "photo" or step == "page" or now - stepAt > 800) then
    local q = table.remove(queue, 1)
    if q.k == "idle" then setStep(nil) else setStep(q.k, q.n) end
  elseif step then
    local still = step == "photo" or step == "page"
    if now - stepAt > (still and 600000 or 120000) then setStep(nil)      -- the phone went away
    elseif todo > 0 then draw()
    elseif now - drawnAt > 120 and screen.on() and moving then drawStep(false) end
  end
  if not ready and time.millis() - startedAt > 90000 then ready = true; draw() end
end

function redraw() if step then todo = 2 end draw() end

function stop() save() end
