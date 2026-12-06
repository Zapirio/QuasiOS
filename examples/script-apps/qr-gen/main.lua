-- QR-gen: QR codes for links, e-mails, Telegram and WhatsApp.
-- The phone or PC that opens the page makes the code (qr.js) and the picture; the board
-- only keeps the form and the recent codes (data/state.json) and, if it has a screen,
-- shows the last code on it, black on white, as big as it fits: scan it from the board.
-- The BOOT button (short) shows / hides the code on the screen.
-- Copyright 2026 Zapirio. Licensed under the Apache License, Version 2.0.

local S = { form = {}, recent = {}, qr = nil }   -- qr = { n = size, rows = { hex, ... }, what = "LINK" }
local showQr = true
local job = nil                                   -- the drawing, a slice at every tick

local function save() files.write("state.json", json.encode(S)) end

-- ------------------------------------------------------------------ the screen
local function words(lines)
  local W, H = screen.width, screen.height
  screen.clear(screen.BLACK)
  local long = 0
  for _, l in ipairs(lines) do long = math.max(long, #l) end
  local sx = math.max(1, (W - 4) // (long * 6))
  local sy = math.max(1, math.min(sx * 2, (H - 4) // (#lines * 9)))
  local y = (H - (#lines * 9 - 2) * sy) // 2
  for i, l in ipairs(lines) do
    screen.text(l, (W - screen.textwidth(l, sx)) // 2, y + (i - 1) * 9 * sy, sx, screen.FG, screen.BLACK, sy)
  end
end

-- Draws a matrix (rows of hex, 4 modules per digit): n x n modules of s pixels from x0, y0,
-- runs of dark modules one fill each; corner squares in `finder` colour if given (the logo).
-- Yields every ~15 ms (it runs in a coroutine: a big code on a big screen takes longer).
local function matrix(rows, n, x0, y0, s, finder)
  local t0 = time.millis()
  for y = 1, n do
    local row, bits = rows[y] or "", {}
    for i = 1, #row do
      local v = tonumber(row:sub(i, i), 16) or 0
      for b = 3, 0, -1 do bits[#bits + 1] = (v >> b) & 1 end
    end
    local x = 0
    while x < n do
      if bits[x + 1] == 1 then
        local e = x
        while e < n and bits[e + 1] == 1 do e = e + 1 end
        screen.fill(x0 + x * s, y0 + (y - 1) * s, (e - x) * s, s, screen.BLACK)
        x = e
      else x = x + 1 end
    end
    if time.millis() - t0 > 15 then coroutine.yield(); t0 = time.millis() end
  end
  if finder then                                 -- the three corner squares in colour, as in the icon
    for _, c in ipairs({ { 0, 0 }, { n - 7, 0 }, { 0, n - 7 } }) do
      local X, Y = x0 + c[1] * s, y0 + c[2] * s
      screen.fill(X, Y, 7 * s, 7 * s, finder)
      screen.fill(X + s, Y + s, 5 * s, 5 * s, screen.WHITE)
      screen.fill(X + 2 * s, Y + 2 * s, 3 * s, 3 * s, finder)
    end
  end
end

-- The app's logo (the icon: a QR code that reads "QR-gen") with a word under it.
local LOGO = { "fecbf8", "824a08", "baaae8", "ba92e8", "bae2e8", "820208", "feabf8", "006000", "f2a4e8", "99e930", "becff8",
               "7c6c00", "6e9480", "008438", "fe46c0", "821fe8", "ba73f8", "ba8450", "ba9440", "82db08", "feb9a0" }
local function drawLogo(word)
  local W, H = screen.width, screen.height
  screen.clear(screen.BLACK)
  local sx = math.max(1, math.min(3, (W - 4) // (#word * 6)))   -- the word: at most size 3
  local th = 7 * sx
  local s = math.max(1, math.min((H - th - 4 - 6) // 23, (W - 4) // 23))
  local side = 23 * s                            -- 21 modules and a light one around
  local y0 = (H - side - 4 - th) // 2
  local x0 = (W - side) // 2
  screen.fill(x0, y0, side, side, screen.WHITE)
  matrix(LOGO, 21, x0 + s, y0 + s, s, screen.rgb(34, 197, 94))
  screen.text(word, (W - screen.textwidth(word, sx)) // 2, y0 + side + 4, sx, screen.FG, screen.BLACK)
end

-- The code: white screen, black modules, centred, the biggest whole scale with at least
-- one light module around it (two when there is room).
local function drawQr()
  local W, H, q = screen.width, screen.height, S.qr
  local n = q.n
  local s = math.min(W, H) // (n + 4)
  if s < 1 then s = math.min(W, H) // (n + 2) end
  if s < 1 then words({ "TOO BIG", "FOR THE SCREEN" }); return end
  screen.clear(screen.WHITE)
  matrix(q.rows, n, (W - n * s) // 2, (H - n * s) // 2, s)
end

-- LOADING until the phone's page has loaded (it asks /get), or 90 s without a page
local ready, startedAt = false, 0

local function draw()
  if not screen.on() then job = nil; return end
  if not ready then job = coroutine.create(function() drawLogo("LOADING...") end)
  elseif S.qr and showQr then job = coroutine.create(drawQr)
  else job = coroutine.create(function() drawLogo(S.qr and "BUTTON: SHOW" or "READY") end) end
end

-- ------------------------------------------------------------------ checks of what the page sends
local function cleanForm(t)
  if type(t) ~= "table" then return nil end
  local out = {}
  for k, v in pairs(t) do
    if type(k) == "string" and #k <= 20 and (type(v) == "string" or type(v) == "number" or type(v) == "boolean") then
      out[k] = type(v) == "string" and v:sub(1, 1500) or v
    end
  end
  return out
end

local function cleanQr(t)
  if type(t) ~= "table" then return nil end
  local n = math.tointeger(tonumber(t.n) or 0)
  if not n or n < 21 or n > 177 or (n - 17) % 4 ~= 0 or type(t.rows) ~= "table" or #t.rows ~= n then return nil end
  local need = (n + 3) // 4
  for i = 1, n do
    local r = t.rows[i]
    if type(r) ~= "string" or #r ~= need or r:find("[^0-9a-fA-F]") then return nil end
  end
  return { n = n, rows = t.rows, what = tostring(t.what or ""):sub(1, 12) }
end

-- ------------------------------------------------------------------ the app
function start()
  if files.exists("state.json") then
    local ok, t = pcall(json.decode, files.read("state.json"))
    if ok and type(t) == "table" then
      S.form = cleanForm(t.form) or {}
      S.recent = type(t.recent) == "table" and t.recent or {}
      S.qr = cleanQr(t.qr)
    end
  end
  startedAt = time.millis()
  draw()
  web.on("/get", "read", function()
    if not ready then ready = true; draw() end
    return { form = S.form, recent = S.recent, scr = screen.present and 1 or 0, shown = (S.qr and showQr) and 1 or 0 }
  end)
  -- the form as it is now (any user: it is only what was typed last)
  web.on("/form", "read", function(req)
    if #(req.body or "") > 8000 then return 400, "text/plain", "too big" end
    local ok, t = pcall(json.decode, req.body or "")
    local f = ok and cleanForm(t)
    if not f then return 400, "text/plain", "not a form" end
    S.form = f; save()
    return { ok = true }
  end)
  -- a code the user kept: the recent list (the last 12, newest first)
  web.on("/keep", "read", function(req)
    if #(req.body or "") > 4000 then return 400, "text/plain", "too big" end
    local ok, t = pcall(json.decode, req.body or "")
    if not ok or type(t) ~= "table" or type(t.kind) ~= "string" then return 400, "text/plain", "not a code" end
    local item = { kind = t.kind:sub(1, 12), label = tostring(t.label or ""):sub(1, 80), form = cleanForm(t.form) or {}, at = time.now() }
    for i = #S.recent, 1, -1 do
      local r = S.recent[i]
      if r.kind == item.kind and r.label == item.label then table.remove(S.recent, i) end
    end
    table.insert(S.recent, 1, item)
    while #S.recent > 12 do table.remove(S.recent) end
    save()
    return { recent = S.recent }
  end)
  web.on("/forget", "write", function(req)
    local i = tonumber(req.args.i)
    if i and S.recent[i] then table.remove(S.recent, i); save() end
    return { recent = S.recent }
  end)
  -- the code onto the board's screen: { n, rows = { hex per row }, what }; {} clears it
  web.on("/show", "read", function(req)
    if #(req.body or "") > 40000 then return 400, "text/plain", "too big" end
    local ok, t = pcall(json.decode, req.body or "")
    if not ok then return 400, "text/plain", "not JSON" end
    if type(t) == "table" and t.n == nil then showQr = false; draw(); return { shown = 0 } end
    local q = cleanQr(t)
    if not q then return 400, "text/plain", "not a QR code" end
    S.qr = q; showQr = true; ready = true; save(); draw()
    return { shown = 1, fits = (math.min(screen.width, screen.height) // (q.n + 2)) >= 1 and 1 or 0 }
  end)
end

function tick(ms)
  if not ready and time.millis() - startedAt > 90000 then ready = true; draw() end
  if not job then return end
  local ok, err = coroutine.resume(job)
  if not ok then job = nil; log("drawing: " .. tostring(err))
  elseif coroutine.status(job) == "dead" then job = nil end
end

function button(ev)
  if ev == "short" then
    if ready then showQr = not showQr end
    ready = true; draw()
  end
end

function redraw() draw() end

function stop() save() end
