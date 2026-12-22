-- Quiz Party: a quiz for a group. Everyone answers on their own phone (the app's page), the
-- question, the time and the scores are on the board's screen. It works on the board's own
-- hotspot too, with no internet. One phone is the host: it picks the quiz and starts it.
-- The board keeps the game (players, answers, scores, the time) and decides who was right and
-- how fast: the phones only show it. The questions of the game wait on the microSD (data/g<n>.json,
-- sent by the host a few at a time): only the one being asked is in memory. The quizzes made on
-- the page are text files in the user's "Quiz Party" folder, read and written by the page.
-- Copyright 2026 Zapirio. Licensed under the Apache License, Version 2.0.

local MAXP, MAXQ = 30, 40
local P, order, nextId = {}, {}, 1      -- players: P[id] = { id, name, key, score, ans, ms, gain, right, seen }
local host = nil                         -- { key, seen }
local G = { ph = "lobby", n = 0, loaded = 0, title = "", q = 0, at = 0, dur = 20000, auto = true, cur = nil }
-- ph: lobby | ready (3 s before a question) | ask | reveal | board | done
local counts, rightN, ranked = { 0, 0, 0, 0 }, 0, {}
local qr = nil                           -- the address to join, as a QR code: { n, rows, url }
local ver = 0
local W, H = 0, 0
local job, barAt, barW, drawnAns = nil, 0, -1, -1
local LETTER = { "A", "B", "C", "D" }
local COL                                -- the answers' colours (screen.rgb, made in start)

local function now() return time.millis() end
local function bump() ver = ver + 1 end
local function key()
  local t = {}
  for i = 1, 16 do t[i] = string.format("%x", math.random(0, 15)) end
  return table.concat(t)
end
local function clean(s, max)
  s = tostring(s or ""):gsub("[%c]", " "):gsub("^%s+", ""):gsub("%s+$", ""):gsub("%s+", " ")
  if utf8.len(s) == nil then s = s:gsub("[\128-\255]", "") end
  if utf8.len(s) > max then s = s:sub(1, utf8.offset(s, max + 1) - 1) end
  return s
end
local function active(p) return now() - p.seen < 20000 end   -- a phone that still asks

-- ------------------------------------------------------------------ the scores
local function rank()
  ranked = {}
  for _, id in ipairs(order) do ranked[#ranked + 1] = P[id] end
  table.sort(ranked, function(a, b) if a.score ~= b.score then return a.score > b.score end return a.id < b.id end)
  for i, p in ipairs(ranked) do p.rank = (i > 1 and ranked[i - 1].score == p.score) and ranked[i - 1].rank or i end
end
local function score()                   -- the end of a question: who was right, and how fast
  local q = G.cur
  counts, rightN = { 0, 0, 0, 0 }, 0
  for _, id in ipairs(order) do
    local p = P[id]
    p.gain, p.right = 0, false
    if p.ans then
      counts[p.ans] = counts[p.ans] + 1
      if p.ans == q.a then
        p.right = true
        p.gain = 500 + (500 * math.max(0, G.dur - p.ms)) // G.dur   -- 500 to 1000: the faster, the more
        p.score = p.score + p.gain
        rightN = rightN + 1
      end
    end
  end
  rank()
end

-- ------------------------------------------------------------------ the screen
local function wrap(t, cols)
  local out, cur = {}, ""
  for w in t:gmatch("%S+") do
    while (utf8.len(w) or #w) > cols do
      if cur ~= "" then out[#out + 1] = cur; cur = "" end
      local cut = utf8.offset(w, cols + 1) or (#w + 1)
      out[#out + 1] = w:sub(1, cut - 1); w = w:sub(cut)
    end
    if cur == "" then cur = w
    elseif (utf8.len(cur) or #cur) + 1 + (utf8.len(w) or #w) <= cols then cur = cur .. " " .. w
    else out[#out + 1] = cur; cur = w end
  end
  if cur ~= "" then out[#out + 1] = cur end
  return out
end
-- the biggest size at which the text fits in w x h; draws it centred (yields between lines)
local function block(t, x, y, w, h, maxS, colour, centre)
  local s, lines = maxS, nil
  while s >= 1 do
    lines = wrap(t, math.max(1, w // (6 * s)))
    if #lines * 9 * s <= h then break end
    s = s - 1
  end
  if s < 1 then s = 1; lines = wrap(t, math.max(1, w // 6)) end
  local top = y + math.max(0, (h - #lines * 9 * s) // 2)
  for i, l in ipairs(lines) do
    if (i - 1) * 9 * s + 8 * s > h then break end
    local lx = centre and x + (w - screen.textwidth(l, s)) // 2 or x
    screen.text(l, lx, top + (i - 1) * 9 * s, s, colour or screen.FG, screen.BLACK)
    coroutine.yield()
  end
end
local function centre(t, y, s, colour)
  while s > 1 and screen.textwidth(t, s) > W - 4 do s = s - 1 end
  screen.text(t, (W - screen.textwidth(t, s)) // 2, y, s, colour or screen.FG, screen.BLACK)
  return 8 * s
end
local function matrix(rows, n, x0, y0, s)  -- the QR (rows of hex, 4 modules a digit), black runs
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
    if y % 6 == 0 then coroutine.yield() end
  end
end
local function k() return math.max(1, math.min(W // 160, H // 80)) end
local ACC, MUT, GOOD
local function drawLobby()
  local s = k()
  local qx, y = 0, 3 * s
  if qr and H > W then                     -- an upright screen: the QR on top
    local m = math.max(1, math.min(W - 4, H // 2) // (qr.n + 2))
    local side = (qr.n + 2) * m
    screen.fill((W - side) // 2, 2, side, side, screen.WHITE)
    coroutine.yield()
    matrix(qr.rows, qr.n, (W - side) // 2 + m, 2 + m, m)
    y = side + 6
  elseif qr then
    local m = math.max(1, (H - 4) // (qr.n + 2))
    if (qr.n + 2) * m <= W // 2 + 10 then
      local side = (qr.n + 2) * m
      screen.fill(2, (H - side) // 2, side, side, screen.WHITE)
      coroutine.yield()
      matrix(qr.rows, qr.n, 2 + m, (H - side) // 2 + m, m)
      qx = side + 6
    end
  end
  local w = W - qx - 2
  local function t(txt, y, size, c)
    while size > 1 and screen.textwidth(txt, size) > w do size = size - 1 end
    screen.text(txt, qx + (w - screen.textwidth(txt, size)) // 2, y, size, c or screen.FG, screen.BLACK)
    return 9 * size
  end
  y = y + t("QUIZ PARTY", y, 2 * s, ACC) + 2 * s
  if qr then
    y = y + t("JOIN AT", y, s, MUT)
    y = y + t(qr.url, y, s, screen.FG) + 3 * s
  else
    y = y + t("OPEN THE BOARD'S", y, s, MUT)
    y = y + t("PAGE ON A PHONE", y, s, MUT) + 3 * s
  end
  local n = #order
  y = y + t(n == 1 and "1 PLAYER" or (n .. " PLAYERS"), y, 2 * s, screen.FG) + s
  local names = {}
  for i = math.max(1, n - 5), n do names[#names + 1] = P[order[i]].name end
  if #names > 0 then
    local lines = wrap(table.concat(names, ", "), math.max(1, w // (6 * s)))
    for i = 1, math.min(#lines, (H - y) // (9 * s)) do y = y + t(lines[i], y, s, MUT) end
  end
  if not host then t("NO HOST YET", H - 9 * s, s, MUT) end
end
local function answered()
  local a, n = 0, 0
  for _, id in ipairs(order) do local p = P[id]; if active(p) or p.ans then n = n + 1 end; if p.ans then a = a + 1 end end
  return a, n
end
local function drawTop(label)
  local s = k()
  screen.fill(0, 0, W, 9 * s + 2, screen.BLACK)
  screen.text(label, 2, 1, s, ACC, screen.BLACK)
  if G.ph == "ask" then
    local a, n = answered()
    local t = a .. "/" .. n
    screen.text(t, W - screen.textwidth(t, s) - 2, 1, s, MUT, screen.BLACK)
    drawnAns = a
  end
end
local function drawAsk()
  local s = k()
  local q = G.cur
  drawTop("Q" .. G.q .. "/" .. G.n)
  coroutine.yield()
  local top, bottom = 9 * s + 3, H - 4 * s - 3
  local opts = H >= 140 and #q.o > 0
  if opts then
    local oh = (bottom - top) // 2
    block(q.t, 2, top, W - 4, oh - 4, 3, screen.FG, true)
    local cw, ch = (W - 6) // 2, (bottom - top - oh - 2) // 2
    for i, o in ipairs(q.o) do
      local cx, cy = 2 + ((i - 1) % 2) * (cw + 2), top + oh + ((i - 1) // 2) * (ch + 2)
      screen.fill(cx, cy, cw, ch - 1, COL[i])
      local line = LETTER[i] .. " " .. o
      local fit = wrap(line, math.max(1, (cw - 4) // 6))
      for j = 1, math.min(#fit, (ch - 2) // 9) do screen.text(fit[j], cx + 3, cy + 2 + (j - 1) * 9, 1, screen.WHITE, COL[i]) end
      coroutine.yield()
    end
  else
    block(q.t, 2, top, W - 4, bottom - top - 2, 3, screen.FG, true)
  end
  barW = -1
end
local function drawBar()                 -- the time left, a bar at the bottom
  local s = k()
  local left = math.max(0, G.dur - (now() - G.at))
  local w = (W * left) // G.dur
  if w == barW then return end
  local hb = 4 * s
  if barW < 0 then screen.fill(0, H - hb, W, hb, screen.BLACK); barW = W end
  if w < barW then screen.fill(w, H - hb, barW - w, hb, screen.BLACK) end
  if barW == W and w > 0 then screen.fill(0, H - hb, w, hb, left < 5000 and screen.rgb(239, 68, 68) or ACC) end
  barW = w
end
local function drawReveal()
  local s = k()
  local q = G.cur
  drawTop("ANSWER")
  local y = 9 * s + 4
  local c = COL[q.a]
  local hh = H - y - 12 * s
  screen.fill(2, y, W - 4, hh, c)
  local lines = wrap(LETTER[q.a] .. "  " .. q.o[q.a], math.max(1, (W - 10) // (6 * 2 * s)))
  local ts = (#lines * 18 * s <= hh) and 2 * s or s
  lines = wrap(LETTER[q.a] .. "  " .. q.o[q.a], math.max(1, (W - 10) // (6 * ts)))
  local ty = y + math.max(2, (hh - #lines * 9 * ts) // 2)
  for i, l in ipairs(lines) do
    if ty + (i - 1) * 9 * ts + 8 * ts > y + hh then break end
    screen.text(l, (W - screen.textwidth(l, ts)) // 2, ty + (i - 1) * 9 * ts, ts, screen.WHITE, c)
  end
  coroutine.yield()
  local a = 0
  for i = 1, 4 do a = a + counts[i] end
  centre(rightN .. " OF " .. a .. " RIGHT", H - 10 * s, s, GOOD)
end
local function drawBoard(final)
  local s = k()
  local y = 2
  if final and ranked[1] then
    y = y + centre("THE WINNER", y, s, MUT) + 2 * s
    y = y + centre(ranked[1].name:upper(), y, 3 * s, ACC) + 4 * s
  else
    y = y + centre(G.q < G.n and ("SCORES AFTER " .. G.q .. "/" .. G.n) or "SCORES", y, s, MUT) + 3 * s
  end
  local rows = math.max(1, (H - y) // (10 * s))
  for i = final and 2 or 1, math.min(#ranked, (final and 1 or 0) + rows) do
    local p = ranked[i]
    local name = p.name:upper()
    local pts = tostring(p.score)
    local room = (W - 8 - screen.textwidth(pts, s) - 3 * 6 * s) // (6 * s)
    if (utf8.len(name) or #name) > room then name = name:sub(1, utf8.offset(name, math.max(1, room) + 1) - 1) end
    screen.text(p.rank .. " " .. name, 3, y, s, i == 1 and ACC or screen.FG, screen.BLACK)
    screen.text(pts, W - screen.textwidth(pts, s) - 3, y, s, screen.FG, screen.BLACK)
    y = y + 10 * s
    coroutine.yield()
  end
  if #ranked == 0 then centre("NO PLAYERS", H // 2, 2 * s, MUT) end
end
local function draw()
  if not screen.present then return end
  W, H = screen.width, screen.height
  job = coroutine.create(function()
    screen.clear(screen.BLACK)
    coroutine.yield()
    local s = k()
    if G.ph == "lobby" then drawLobby()
    elseif G.ph == "ready" then
      local y = (H - 30 * s) // 2
      y = y + centre("QUESTION " .. G.q .. "/" .. G.n, y, 2 * s, ACC) + 6 * s
      centre("GET READY!", y, 2 * s, screen.FG)
    elseif G.ph == "ask" then drawAsk()
    elseif G.ph == "reveal" then drawReveal()
    elseif G.ph == "board" then drawBoard(false)
    else drawBoard(true) end
  end)
end

-- ------------------------------------------------------------------ the game
local function phase(ph)
  G.ph = ph
  G.at = now()
  bump()
  draw()
end
local function ask(n)
  G.q = n
  local ok, q = pcall(json.decode, files.read("g" .. n .. ".json") or "")
  G.cur = ok and type(q) == "table" and q or { t = "(this question is missing)", o = { "-", "-" }, a = 1 }
  for _, id in ipairs(order) do P[id].ans, P[id].ms, P[id].gain, P[id].right = nil, nil, 0, false end
  phase("ready")
end
local function nextStep()                -- what comes after this phase
  if G.ph == "ready" then phase("ask")
  elseif G.ph == "ask" then score(); phase("reveal")
  elseif G.ph == "reveal" then phase("board")
  elseif G.ph == "board" then if G.q < G.n then ask(G.q + 1) else phase("done") end end
end
local function cleanQuiz(t)
  if type(t) ~= "table" or type(t.qs) ~= "table" then return nil, "no questions" end
  local qs = {}
  for _, q in ipairs(t.qs) do
    if type(q) == "table" and type(q.o) == "table" then
      local o = {}
      for j = 1, math.min(4, #q.o) do o[j] = clean(q.o[j], 80) end
      local a = math.tointeger(tonumber(q.a) or 0)
      local text = clean(q.t, 220)
      if #text > 0 and #o >= 2 and a and a >= 1 and a <= #o then
        local ok = true
        for j = 1, #o do if #o[j] == 0 then ok = false end end
        if ok then qs[#qs + 1] = { t = text, o = o, a = a } else return nil, "a question has an empty answer" end
      else return nil, "a question is not right: " .. text:sub(1, 40) end
    end
  end
  if #qs == 0 then return nil, "no questions" end
  return qs
end

-- ------------------------------------------------------------------ what the phones see
local function view(pid)
  local q = G.cur
  local v = { v = ver, ph = G.ph, title = G.title, q = G.q, n = G.n, dur = G.dur, auto = G.auto, host = host ~= nil,
              left = (G.ph == "ask") and math.max(0, G.dur - (now() - G.at)) or nil, players = #order }
  if G.ph == "ready" then v.left = math.max(0, 3000 - (now() - G.at)) end
  if q and (G.ph == "ask" or G.ph == "reveal") then v.text = q.t; v.opts = q.o end
  if G.ph == "ask" then v.answered = select(1, answered()) end
  if G.ph == "reveal" then v.ok = q.a; v.counts = counts; v.right = rightN end
  if G.ph == "lobby" or G.ph == "board" or G.ph == "done" or G.ph == "reveal" then
    local list = {}
    if G.ph == "lobby" then for _, id in ipairs(order) do list[#list + 1] = { id = id, n = P[id].name, on = active(P[id]) } end
    else for i = 1, math.min(#ranked, 10) do local p = ranked[i]; list[#list + 1] = { n = p.name, s = p.score, r = p.rank, g = p.gain } end end
    v.list = list
  end
  if qr then v.url = qr.url end
  local p = pid and P[pid]
  if p then
    p.seen = now()
    v.you = { name = p.name, score = p.score, rank = p.rank, ans = p.ans, gain = p.gain, right = p.right }
  end
  return v
end
local function isHost(k2) return host and k2 == host.key end

function start()
  W, H = screen.width or 0, screen.height or 0
  if screen.present then
    ACC, MUT, GOOD = screen.rgb(250, 204, 21), screen.rgb(150, 150, 170), screen.rgb(74, 222, 128)
    COL = { screen.rgb(139, 92, 246), screen.rgb(14, 165, 233), screen.rgb(234, 88, 12), screen.rgb(219, 39, 119) }
  else COL = {} end
  math.randomseed(now(), math.random(1, 1 << 30))
  if collectgarbage then pcall(collectgarbage, "incremental", 120, 200) end   -- tidy sooner: 30 phones make a lot of garbage
  draw()

  web.on("/state", "read", function(req)
    local id = math.tointeger(tonumber(req.args.p or ""))
    if id and P[id] and req.args.k ~= P[id].key then id = nil end
    if host and isHost(req.args.h) then host.seen = now() end
    return view(id)
  end)
  web.on("/join", "read", function(req)
    local ok, t = pcall(json.decode, req.body or "")
    local name = clean(ok and type(t) == "table" and t.name or "", 16)
    if #name == 0 then return 400, "text/plain", "Write your name" end
    for _, id in ipairs(order) do
      local p = P[id]
      if p.name:lower() == name:lower() then
        if active(p) and now() - p.seen < 8000 then return 409, "text/plain", "This name is taken: choose another one" end
        p.key = key(); p.seen = now()                 -- the same person, from a reloaded page
        bump()
        return { id = p.id, key = p.key, name = p.name }
      end
    end
    if #order >= MAXP then return 409, "text/plain", "The game is full (" .. MAXP .. " players)" end
    local p = { id = nextId, name = name, key = key(), score = 0, seen = now(), gain = 0, right = false, rank = #order + 1 }
    nextId = nextId + 1
    P[p.id] = p; order[#order + 1] = p.id
    rank(); bump()
    if G.ph == "lobby" then draw() end
    return { id = p.id, key = p.key, name = p.name }
  end)
  web.on("/answer", "read", function(req)
    local ok, t = pcall(json.decode, req.body or "")
    if not ok or type(t) ~= "table" then return 400, "text/plain", "bad answer" end
    local p = P[math.tointeger(tonumber(t.p) or 0) or 0]
    if not p or t.k ~= p.key then return 403, "text/plain", "Join the game first" end
    local a = math.tointeger(tonumber(t.a) or 0)
    local q = G.cur
    if G.ph ~= "ask" or not q then return 409, "text/plain", "Too late" end
    if p.ans then return { ans = p.ans } end
    if not a or a < 1 or a > #q.o then return 400, "text/plain", "bad answer" end
    p.ans, p.ms, p.seen = a, now() - G.at, now()
    bump()
    local all = true
    for _, id in ipairs(order) do local x = P[id]; if not x.ans and active(x) then all = false end end
    if all then G.allAt = now() end                 -- everyone answered: the answer is shown in a moment
    return { ans = a }
  end)
  web.on("/host", "read", function(req)            -- this phone runs the game (if nobody else does)
    local ok, t = pcall(json.decode, req.body or "")
    local mine = ok and type(t) == "table" and isHost(t.k)
    if host and not mine and now() - host.seen < 30000 and req.level ~= "master" then
      return 409, "text/plain", "Another phone is the host: it can let go, or wait 30 s after it closes the page"
    end
    if not mine then host = { key = key() } end
    host.seen = now()
    bump()
    if G.ph == "lobby" then draw() end
    return { key = host.key }
  end)
  web.on("/ctl", "read", function(req)             -- the host: start, next, end, again, auto, kick, qr, letgo
    local ok, t = pcall(json.decode, req.body or "")
    if not ok or type(t) ~= "table" then return 400, "text/plain", "bad request" end
    if not isHost(t.k) then return 403, "text/plain", "Only the host can do this" end
    host.seen = now()
    local op = t.op
    if op == "load" then                           -- {i, qs}: questions i, i+1... of the next game, onto the microSD
      if G.ph ~= "lobby" and G.ph ~= "done" then return 409, "text/plain", "A game is running" end
      local i = math.tointeger(tonumber(t.i) or 0)
      if not i or i < 1 or i > G.loaded + 1 then return 400, "text/plain", "bad load" end
      local qs, why = cleanQuiz(t)
      if not qs then return 400, "text/plain", why end
      if i + #qs - 1 > MAXQ then return 400, "text/plain", "At most " .. MAXQ .. " questions" end
      for j, q in ipairs(qs) do files.write("g" .. (i + j - 1) .. ".json", json.encode(q)) end
      G.loaded = i + #qs - 1
      return { loaded = G.loaded }
    elseif op == "start" then                      -- {n, title, dur, auto}: the questions loaded first
      local n = math.tointeger(tonumber(t.n) or 0)
      if not n or n < 1 or n > G.loaded then return 400, "text/plain", "Send the questions first" end
      G.n, G.title = n, clean(t.title, 40)
      G.dur = math.max(5, math.min(120, math.tointeger(tonumber(t.dur) or 20) or 20)) * 1000
      G.auto = t.auto ~= false
      for _, id in ipairs(order) do P[id].score, P[id].gain, P[id].right = 0, 0, false end
      rank(); ask(1)
    elseif op == "next" then
      if G.ph == "done" or G.ph == "lobby" then return 409, "text/plain", "No game running" end
      nextStep()
    elseif op == "end" then
      if G.ph ~= "lobby" and G.ph ~= "done" then rank(); phase("done") end
    elseif op == "lobby" then
      G.n, G.q, G.cur, G.loaded = 0, 0, nil, 0
      for _, id in ipairs(order) do P[id].score, P[id].ans, P[id].gain = 0, nil, 0 end
      rank(); phase("lobby")
    elseif op == "auto" then G.auto = t.on and true or false; bump()
    elseif op == "kick" then
      local id = math.tointeger(tonumber(t.p) or 0)
      if id and P[id] then
        P[id] = nil
        for i, x in ipairs(order) do if x == id then table.remove(order, i); break end end
        rank(); bump(); if G.ph == "lobby" then draw() end
      end
    elseif op == "qr" then                         -- the address to join, as a QR code the phone made
      local n = math.tointeger(tonumber(t.n) or 0)
      if not n or n < 21 or n > 57 or type(t.rows) ~= "table" or #t.rows ~= n then return 400, "text/plain", "bad QR" end
      for i = 1, n do if type(t.rows[i]) ~= "string" or #t.rows[i] ~= (n + 3) // 4 or t.rows[i]:find("[^0-9a-f]") then return 400, "text/plain", "bad QR" end end
      local url = clean(t.url, 40)
      if not qr or qr.url ~= url then qr = { n = n, rows = t.rows, url = url }; if G.ph == "lobby" then draw() end end
      bump()
    elseif op == "letgo" then host = nil; bump(); if G.ph == "lobby" then draw() end
    else return 400, "text/plain", "unknown" end
    return view(nil)
  end)
end

function tick(ms)
  local t = now()
  if G.ph == "ready" and t - G.at >= 3000 then phase("ask")
  elseif G.ph == "ask" and (t - G.at >= G.dur or (G.allAt and G.allAt >= G.at and t - G.allAt > 600)) then G.allAt = nil; score(); phase("reveal")
  elseif G.auto and G.ph == "reveal" and t - G.at >= 5000 then phase("board")
  elseif G.auto and G.ph == "board" and t - G.at >= 5000 then nextStep() end
  if job then
    local ok, err = coroutine.resume(job)
    if not ok then job = nil; log("drawing: " .. tostring(err))
    elseif coroutine.status(job) == "dead" then job = nil end
  elseif screen.present and G.ph == "ask" and screen.on() then
    if t - barAt > 150 then barAt = t; drawBar() end
    local a = answered()
    if a ~= drawnAns then drawTop("Q" .. G.q .. "/" .. G.n) end
  end
end

function button(ev)                      -- BOOT: the next step (handy when the host's phone is busy filming)
  if ev == "short" and G.ph ~= "lobby" and G.ph ~= "done" and G.n > 0 then nextStep() end
end

function redraw() draw() end

function stop() end
