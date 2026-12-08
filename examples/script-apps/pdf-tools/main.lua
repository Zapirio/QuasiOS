-- PDF Tools: compress, merge, choose pages, pictures or text to PDF, PDF to Word or Excel. The phone or PC that
-- opens the page does all the work (pt.js: pdf-lib, PDF.js, MozJPEG): the PDFs never reach
-- the board. The board serves the tools from the microSD, keeps the settings and the totals
-- (data/state.json) and shows the last result on its screen.
-- Copyright 2026 Zapirio. Licensed under the Apache License, Version 2.0.

local cfg, stats = {}, { jobs = 0, saved = 0 }   -- saved: KB taken away by compressing
local ready, startedAt = false, 0
local last = nil                                  -- { k = "zip" / "merge" / "pages" / "topdf" / "office", a = KB after, b = KB before }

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

local WHAT = { zip = "COMPRESSED", merge = "MERGED", pages = "PAGES SAVED", topdf = "PDF MADE", office = "CONVERTED" }
local function draw()
  if not screen.present or not screen.on() then return end
  ACC = ACC or screen.rgb(239, 68, 68)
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
      line(size(last.a), y, 2 * k, screen.FG)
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
  -- a PDF made: what, its size and (compressing) the size before, in KB. Only numbers.
  web.on("/done", "read", function(req)
    local k = req.args.k
    local a, b = math.tointeger(tonumber(req.args.a) or -1), math.tointeger(tonumber(req.args.b) or 0)
    if not WHAT[k] or not a or a < 0 or not b or b < 0 or a > 1e8 or b > 1e8 then return 400, "text/plain", "bad numbers" end
    stats.jobs = stats.jobs + 1
    if k == "zip" and b > a then stats.saved = stats.saved + (b - a) end
    last = { k = k, a = a, b = b }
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
