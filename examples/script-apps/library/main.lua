-- Library: a reading shelf on the microSD (articles with their pictures, PDFs, books, AI chats,
-- any file). The phone, tablet or computer that opens the page does all the work (lib.js):
-- the files go straight between the page and /Library on the card, never through this script.
-- The board only shows on its screen how many things are on the shelf and what is being read.
-- Copyright 2026 Zapirio. Licensed under the Apache License, Version 2.0.

local count, unread, reading, kind = -1, 0, nil, nil
local seenAt = 0                                 -- the last word from the page (a phone that goes away)
local dirty = true
local ACC, MUT

local KIND = { article = "ARTICLE", pdf = "PDF", book = "BOOK", chat = "AI CHAT", image = "PICTURE", file = "FILE" }

local function line(t, y, maxS, colour)
  local W = screen.width
  local s = math.max(1, math.min(maxS, (W - 4) // math.max(1, utf8.len(t) or #t) // 6))
  screen.text(t, (W - screen.textwidth(t, s)) // 2, y, s, colour, screen.BLACK)
  return 8 * s
end

-- a title onto at most `rows` lines of `cols` characters (the system maps the accents)
local function wrap(t, cols, rows)
  local out, cur = {}, ""
  for w in t:gmatch("%S+") do
    if utf8.len(w) and utf8.len(w) > cols then w = w:sub(1, utf8.offset(w, cols + 1) - 1) end
    if cur == "" then cur = w
    elseif (utf8.len(cur) or #cur) + 1 + (utf8.len(w) or #w) <= cols then cur = cur .. " " .. w
    else out[#out + 1] = cur; cur = w end
    if #out == rows then break end
  end
  if #out < rows and cur ~= "" then out[#out + 1] = cur
  elseif #out == rows and cur ~= "" and out[rows] ~= cur then out[rows] = out[rows]:gsub("...$", "...") end
  return out
end

local function draw()
  dirty = false
  if not screen.present then return end
  local W, H = screen.width, screen.height
  local k = math.max(1, math.min(W // 80, H // 60))
  ACC = ACC or screen.rgb(167, 139, 250)
  MUT = MUT or screen.rgb(140, 140, 160)
  screen.clear(screen.BLACK)
  if reading then
    local y = 3 * k
    y = y + line("READING " .. (KIND[kind] and ("- " .. KIND[kind]) or ""), y, k, ACC) + 3 * k
    local s = (H > 100 and W > 200) and 2 or 1
    local rows = wrap(reading, (W - 4) // (6 * s), math.max(1, (H - y - 2) // (9 * s)))
    for _, r in ipairs(rows) do y = y + line(r, y, s, screen.FG) + s end
  else
    local y = math.max(2, (H - 8 * 2 * k - 10 * k - 8 * k) // 2)
    y = y + line("LIBRARY", y, 2 * k, ACC) + 3 * k
    if count < 0 then
      line("OPEN THE PAGE", y, k, MUT)
    else
      y = y + line(count == 1 and "1 THING" or (count .. " THINGS"), y, 2 * k, screen.FG) + 2 * k
      if unread > 0 then line(unread .. " NOT READ YET", y, k, MUT) end
    end
  end
end

function start()
  draw()
  -- what the page shows now: { n = things on the shelf, u = not read yet, t = title being read, k = its kind }
  web.on("/now", "read", function(req)
    if #(req.body or "") > 1000 then return 400, "text/plain", "too big" end
    local ok, t = pcall(json.decode, req.body or "")
    if not ok or type(t) ~= "table" then return 400, "text/plain", "not JSON" end
    local n, u = math.tointeger(tonumber(t.n) or -1), math.tointeger(tonumber(t.u) or 0)
    if n and n >= 0 and n < 1e6 then count = n end
    if u and u >= 0 and u < 1e6 then unread = u end
    if type(t.t) == "string" and #t.t > 0 then
      reading = t.t:sub(1, 160):gsub("[%c]", " ")
      kind = type(t.k) == "string" and t.k or nil
    else reading = nil end
    seenAt = time.millis()
    dirty = true
    return { ok = true }
  end)
end

function tick(ms)
  -- a phone that went away while reading: back to the shelf after 30 minutes
  if reading and time.millis() - seenAt > 1800000 then reading = nil; dirty = true end
  if dirty and screen.on() then draw() end
end

function redraw() draw() end

function stop() end
