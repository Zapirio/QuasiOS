-- The board's side of a QuasiOS game (the same file in every game: tools/games/make_games.py).
-- Two ways to play, chosen on the phone when the game opens:
--   * on the QuasiPC's screen: the game runs here (board.lua), the phone is the joypad (/pad)
--     and plays the sounds;
--   * on the phone (no screen on the board, or the player prefers it): the game runs in
--     page.html; the board shows the title, the record and the live score.
-- Both keep the ten best scores in data/scores.json (microSD).
-- board.lua sets GAME = {title, colour = {r, g, b}, art(w, h), reset(), step(), draw()}:
--   step() 30 times a second: key("a") held, hit("a") pressed in this step (left right up
--   down a b); it keeps GAME.score and sets GAME.over = true at the end. sfx("h") plays a
--   sound on the phone (see retro.js), HUM = the engine's pitch in Hz (0: silent).
--   F fill, T text, TC centred text, CI filled circle, TRI triangle: the drawing helpers.
fl, rgb = math.floor, screen.rgb
W, H = screen.width, screen.height
BLACK, WHITE = screen.BLACK, screen.rgb(255, 255, 255)
function F(x, y, w, h, c) screen.fill(fl(x), fl(y), fl(w + 0.5), fl(h + 0.5), c) end
function T(s, x, y, c, size) return screen.text(s, fl(x), fl(y), size or 1, c, c) end      -- no background
function TC(s, y, c, size) return T(s, (W - screen.textwidth(s, size or 1)) // 2, y, c, size) end
function CI(x, y, r, c) screen.circle(fl(x), fl(y), fl(r + 0.5), c, true) end
function TRI(a, b, c, d, e, f, col) screen.tri(fl(a), fl(b), fl(c), fl(d), fl(e), fl(f), col) end
function LN(a, b, c, d, col) screen.line(fl(a), fl(b), fl(c), fl(d), col) end
local BIT = { left = 1, right = 2, up = 4, down = 8, a = 16, b = 32, start = 64 }
local raw, latch, now, prev, padAt = 0, 0, 0, 0, 0
function key(k) return now & BIT[k] ~= 0 end
function hit(k) return now & BIT[k] ~= 0 and prev & BIT[k] == 0 end
local ev = ""
function sfx(c) if #ev < 24 then ev = ev .. c end end
HUM = 0

include("board.lua")
local ACC = rgb(GAME.colour[1], GAME.colour[2], GAME.colour[3])
local GOLD = rgb(255, 208, 0)

-- ------------------------------------------------------------------ the scores
local list, last = {}, "AAA"
local live, playing, liveAt = 0, false, 0

local function load()
  if not files.exists("scores.json") then return end
  local ok, t = pcall(json.decode, files.read("scores.json"))
  if ok and type(t) == "table" then list = type(t.list) == "table" and t.list or {}; last = t.last or last end
end
local function addScore(n, s)          -- returns the rank (0: not in the table)
  table.insert(list, { n = n, s = s })
  table.sort(list, function(a, b) return a.s > b.s end)
  while #list > 10 do table.remove(list) end
  local rank = 0
  for i, r in ipairs(list) do if r.n == n and r.s == s then rank = i; break end end
  last = n
  files.write("scores.json", json.encode({ list = list, last = last }))
  return rank
end
local function enters(s) return s > 0 and (#list < 10 or s > list[#list].s) end

-- ------------------------------------------------------------------ played on the phone: the idle screen
local mode = "phone"                   -- "board" while the game runs on this screen
local function bottom()                -- the last lines: the live score, or the record
  local y = H - 20
  screen.fill(0, y - 2, W, 22, BLACK)
  if playing then
    screen.text("PLAYING", 2, y + 4, 1, screen.FG)
    screen.text(tostring(live), W - screen.textwidth(tostring(live), 2) - 2, y + 2, 2, ACC)
  elseif list[1] then
    screen.text("RECORD " .. list[1].n .. " " .. list[1].s, 2, y, 1, ACC)
    screen.text("open it on the phone", 2, y + 10, 1, screen.DIM)
  else
    screen.text("open it on the phone", 2, y + 10, 1, screen.FG)
  end
end
local function idle()
  if mode ~= "phone" or not screen.on() then return end
  screen.clear(BLACK)
  if GAME.art then GAME.art(W, H) end
  screen.text(GAME.title, 2, 2, 1, ACC)
  bottom()
end

-- ------------------------------------------------------------------ played on this screen
local st, t = "title", 0               -- title, play, over, name, table
local ABC = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 "
local name, pos, rank = {}, 1, 0
local frameAt = 0

local function boardOn()
  if mode == "board" then return true end
  if not screen.frame(true) then return false end
  screen.power(true)
  mode, st, t, raw, latch, now, prev, HUM, padAt = "board", "title", 0, 0, 0, 0, 0, 0, time.millis()
  return true
end
local function boardOff()
  if mode ~= "board" then return end
  screen.frame(false)
  mode, HUM = "phone", 0
  idle()
end

local function tableScreen(title)
  screen.clear(BLACK)
  TC(title, 1, GOLD)
  if not list[1] then TC("NO SCORES YET", 36, screen.DIM) end
  for i = 1, math.min(10, #list) do
    local r = list[i]
    local x, y = i <= 5 and 2 or 82, 13 + ((i - 1) % 5) * 12
    local me = st == "table" and r.n == last and r.s == GAME.score and (t // 6) % 2 == 0
    local c = me and GOLD or (i == 1 and WHITE or screen.FG)
    T(i .. "." .. r.n, x, y, c)
    T(tostring(r.s), x + 76 - screen.textwidth(tostring(r.s)), y, c)
  end
end

local function titleScreen()
  if (t // 150) % 2 == 1 and list[1] then tableScreen("BEST PLAYERS"); return end
  screen.clear(BLACK)
  GAME.art(W, H)
  F(0, H - 21, W, 21, BLACK)
  T(GAME.title, 2, 2, ACC)
  if (t // 15) % 2 == 0 then TC("PRESS A", H - 19, WHITE) end
  if list[1] then TC("HI " .. list[1].n .. " " .. list[1].s, H - 9, ACC) end
end

local function step()
  t = t + 1
  local go = hit("a") or hit("start")
  if st == "title" then
    if go then GAME.score, GAME.over = 0, false; GAME.reset(); st, t = "play", 0; sfx("s") end
  elseif st == "play" then
    GAME.step()
    if GAME.over then st, t, HUM = "over", 0, 0; sfx("o") end
  elseif st == "over" then
    if t > 75 then
      if enters(GAME.score) then
        st, t, pos = "name", 0, 1
        for i = 1, 3 do name[i] = last:sub(i, i) ~= "" and last:sub(i, i) or "A" end
        sfx("r")
      else st, t = "table", 0 end
    end
  elseif st == "name" then
    local i = ABC:find(name[pos], 1, true) or 1
    if hit("up") then name[pos] = ABC:sub(i % #ABC + 1, i % #ABC + 1); sfx("b") end
    if hit("down") then local j = (i - 2) % #ABC + 1; name[pos] = ABC:sub(j, j); sfx("b") end
    if hit("left") and pos > 1 then pos = pos - 1; sfx("b") end
    if hit("right") or hit("a") or hit("start") then
      pos = pos + 1; sfx("b")
      if pos > 3 then
        local n = (table.concat(name):gsub("%s+$", ""))
        rank = addScore(n ~= "" and n or "AAA", GAME.score)
        st, t = "table", 0; sfx("p")
      end
    end
  elseif st == "table" then
    if t > 30 and go or t > 300 then st, t = "title", 0 end
  end
end

local function draw()
  if st == "title" then titleScreen()
  elseif st == "play" then GAME.draw()
  elseif st == "over" then
    GAME.draw()
    F(20, 28, W - 40, 22, BLACK)
    TC("GAME OVER", 31, rgb(255, 60, 40), 2)
  elseif st == "name" then
    screen.clear(BLACK)
    TC("NEW RECORD", 2, GOLD, 2)
    TC("SCORE " .. GAME.score, 22, WHITE)
    for i = 1, 3 do
      local x = W // 2 - 34 + (i - 1) * 24
      T(name[i], x, 36, i == pos and GOLD or WHITE, 3)
      if i == pos and (t // 8) % 2 == 0 then F(x, 60, 15, 2, GOLD) end
    end
    TC("UP/DOWN LETTER  A NEXT", 70, screen.DIM)
  else tableScreen("SCORE " .. GAME.score) end
end

function start()
  collectgarbage("incremental", 110, 400)   -- collect early and in small steps: the app has 96 KB, a game makes garbage every frame
  load()
  local has = screen.frame(true)       -- a screen that can show a game (and the memory for it)
  screen.frame(false)
  web.on("/info", "read", function() return { screen = has, mode = mode, title = GAME.title } end)
  web.on("/mode", "read", function(req)
    if req.args.m == "board" then return { ok = boardOn() } end
    boardOff(); return { ok = true }
  end)
  web.on("/pad", "read", function(req)  -- the phone's joypad: the keys held, as bits
    local k = fl(tonumber(req.args.k) or 0) & 127
    if mode ~= "board" and not boardOn() then return 409, "text/plain", "no screen" end
    latch = latch | (k & ~raw)          -- a press shorter than a frame still counts
    raw, padAt = k, time.millis()
    local e = ev; ev = ""
    return { st = st, s = GAME.score or 0, e = e, hum = st == "play" and fl(HUM) or 0, hi = list[1] and list[1].s or 0 }
  end)
  web.on("/scores", "read", function() return { list = list, last = last } end)
  web.on("/score", "read", function(req)
    local n = tostring(req.args.n or ""):upper():gsub("[^A-Z0-9 ]", ""):sub(1, 3)
    local s = fl(tonumber(req.args.s) or -1)
    if #n == 0 or s < 0 or s > 99999999 then return 400, "text/plain", "a name of 1-3 letters and a score" end
    local r = addScore(n, s)
    playing = false
    idle()
    return { rank = r, list = list }
  end)
  web.on("/live", "read", function(req)            -- the score while playing on the phone, about once a second
    live = fl(tonumber(req.args.s) or 0)
    playing = req.args.p == "1"
    liveAt = time.millis()
    if mode == "phone" and screen.on() then bottom() end
    return { ok = true }
  end)
  idle()
end

function tick()
  local ms = time.millis()
  if mode ~= "board" then
    if playing and ms - liveAt > 5000 then playing = false; if screen.on() then bottom() end end   -- the phone went away
    return
  end
  if ms - frameAt < 33 then return end
  frameAt = ms - frameAt > 100 and ms or frameAt + 33
  if ms - padAt > 1500 then raw = 0 end  -- the joypad went quiet: no key stays held
  if ms - padAt > 60000 then boardOff(); return end   -- nobody for a minute (the page closed): back to the title picture
  prev, now, latch = now, raw | latch, 0
  step()
  draw()
  screen.show()
end

function stop() screen.frame(false) end
function redraw() if mode == "phone" then idle() end end
