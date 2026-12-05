-- Iron Gloves on the QuasiPC's screen (160x80; main.lua runs it, the phone is the joypad).
-- A boxing match on a rooftop at sunset, the boxers dark against the sky as in the spot.
-- A jab, B hook, down: guard, up: dodge, left/right: move. Two rounds won take the match
-- (or a knock-out); three opponents make you the champion, then they come back stronger.
GAME = { title = "IRON GLOVES", colour = { 255, 200, 30 } }
local rnd, abs = math.random, math.abs
local C = rgb
local function clamp(v, a, b) return v < a and a or v > b and b or v end
local FLOOR, LEFT, RIGHT, S = 68, 12, 148, 0.4
local FOES = {
  { name = "BRUNO", gloves = C(46, 106, 224), trunks = C(46, 106, 224), speed = 1.0, power = 1.0, attack = 0.044, react = 0.25, hp = 100, size = 1.0, line = "THE BRAWLER" },
  { name = "TANK IVAN", gloves = C(32, 192, 96), trunks = C(48, 160, 80), speed = 0.75, power = 1.45, attack = 0.036, react = 0.35, hp = 130, size = 1.12, line = "HITS LIKE A TRUCK" },
  { name = "KID VIPER", gloves = C(224, 64, 255), trunks = C(160, 64, 208), speed = 1.35, power = 0.9, attack = 0.068, react = 0.55, hp = 100, size = 0.95, line = "FAST HANDS" },
}
local MOVES = { jab = { hit = 3, ["end"] = 7, reach = 32, dmg = 4, cost = 5, guard = 0.12 },
                hook = { hit = 7, ["end"] = 14, reach = 29, dmg = 11, cost = 15, guard = 0.4 } }
local SKY = { C(26, 14, 46), C(44, 18, 64), C(78, 26, 74), C(122, 34, 72), C(168, 48, 64), C(210, 74, 52), C(240, 122, 52), C(255, 168, 72) }
local CITY, RING, RING2, ROPE, DARK, SHADE, RIM, GOLD = C(30, 12, 34), C(122, 64, 84), C(150, 86, 96), C(208, 42, 42), C(26, 16, 32), C(10, 4, 12), C(255, 154, 74), C(255, 208, 0)
local ME = { name = "YOU", gloves = C(255, 58, 46), trunks = C(224, 40, 40), speed = 1.1, power = 1, hp = 100, size = 1 }

local me, foe, foeN, loop, round, clock, state, tS, shake, msg, sparks, tt
local function fighter(x, dir, look) return { x = x, dir = dir, hp = look.hp, max = look.hp, st = 100, act = "idle", t = 0, look = look, flash = 0, rounds = 0, landed = false, guardT = 0, think = 0 } end
local function newMatch()
  local L, k = {}, 1 + loop * 0.25
  for a, b in pairs(FOES[foeN % #FOES + 1]) do L[a] = b end
  L.speed = L.speed * (1 + loop * 0.1); L.power = L.power * k; L.attack = L.attack * k
  L.react = math.min(0.85, L.react + loop * 0.15); L.hp = fl(L.hp * k)
  me, foe = fighter(52, 1, ME), fighter(108, -1, L)
  round, state, tS, clock = 1, "vs", 0, 60
end
local function newRound()
  for _, f in ipairs({ me, foe }) do f.hp = math.min(f.max, f.hp + f.max * 0.3); f.st = 100; f.act = "idle"; f.t = 0 end
  me.x, foe.x, clock, state, tS = 52, 108, 60, "round", 0
end
function GAME.reset() foeN, loop, shake, sparks, tt, msg = 0, 0, 0, {}, 0, nil; newMatch() end

local function act(f, a) if f.act ~= a then f.act, f.t, f.landed = a, 0, false end end
local function canAct(f) return f.act == "idle" or f.act == "guard" end
local function punch(f, kind)
  local m = MOVES[kind]
  if not canAct(f) or f.st < m.cost * 0.6 then return end
  f.st = f.st - m.cost; act(f, kind); sfx("w")
end
local function spark(x, y, c) for _ = 1, 6 do sparks[#sparks + 1] = { x = x, y = y, vx = rnd() * 2 - 1, vy = -rnd() * 1.5, c = c, t = 7 } end end
local function endMatch(won)
  if won then
    GAME.score = GAME.score + 2000 + (foe.hp <= 0 and 3000 or 0) + fl(me.hp * 20)
    foeN = foeN + 1
    if foeN % #FOES == 0 then state, tS = "champ", 0; GAME.score = GAME.score + 10000; sfx("p") else newMatch() end
  else GAME.over = true end
end
local function land(a, b)                                       -- a's blow reaches b?
  local m = MOVES[a.act]
  local d = (b.x - a.x) * a.dir
  if d < 0 or d > m.reach * a.look.size then return end         -- a miss: the air
  if b.act == "sway" and b.t < 8 then return end
  local dmg = m.dmg * a.look.power * (0.6 + 0.4 * a.st / 100)
  if b.act == "guard" then
    dmg = dmg * m.guard; b.st = math.max(0, b.st - m.cost * 0.8); b.x = b.x + a.dir * 2
    sfx("b"); spark(b.x - b.dir * 6, FLOOR - 22, C(170, 170, 255))
  else
    act(b, "hit"); b.x = b.x + a.dir * (a.act == "hook" and 7 or 3); b.flash = 4
    if a.act == "hook" then shake = 5; sfx("k") else sfx("h") end
    spark(b.x - b.dir * 5, FLOOR - 23 * b.look.size, a.act == "hook" and GOLD or WHITE)
  end
  b.hp = math.max(0, b.hp - dmg)
  if a == me then GAME.score = GAME.score + fl(dmg * 10 + 0.5) end
  if b.hp <= 0 then act(b, "down"); act(a, "win"); state, tS = "ko", 0; sfx("o") end
end
local function stepFighter(f, o)
  f.t = f.t + 1
  if f.flash > 0 then f.flash = f.flash - 1 end
  local m = MOVES[f.act]
  if m then
    if f.t == m.hit and not f.landed then f.landed = true; land(f, o) end
    if f.t >= m["end"] then act(f, "idle") end
  end
  if f.act == "hit" and f.t > 7 then act(f, "idle") end
  if f.act == "sway" and f.t > 11 then act(f, "idle") end
  if f.act == "idle" or f.act == "guard" then f.st = math.min(100, f.st + (f.act == "guard" and 0.3 or 0.64)) end
  if (o.x - f.x) * f.dir < 22 and o.act ~= "down" then f.x = o.x - f.dir * 22 end   -- keep apart, stay in the ring
  f.x = clamp(f.x, LEFT, RIGHT)
end
local function player()
  if me.act == "guard" and not key("down") then act(me, "idle") end
  if not canAct(me) then return end
  if hit("a") then return punch(me, "jab") end
  if hit("b") then return punch(me, "hook") end
  if hit("up") then act(me, "sway"); return end
  if key("down") then act(me, "guard"); return end
  local sp = 1.4 * me.look.speed
  if key("left") then me.x = me.x - sp end
  if key("right") then me.x = me.x + sp end
end
local function cpu()
  local f, L = foe, foe.look
  local d = f.x - me.x
  if f.act == "guard" then f.guardT = f.guardT - 1; if f.guardT <= 0 then act(f, "idle") end end
  if not canAct(f) then return end
  local coming = (me.act == "hook" and me.t < MOVES.hook.hit - 1) or (me.act == "jab" and me.t < 2)
  if coming and d < 35 and f.think <= 0 then                    -- it sees the blow coming: guard, or a dodge
    f.think = 10
    if rnd() < L.react then if rnd() < 0.7 then act(f, "guard"); f.guardT = 10 else act(f, "sway") end; return end
  end
  if f.think > 0 then f.think = f.think - 1 end
  local sp = 1.2 * L.speed
  if d > 31 then f.x = f.x - sp * (f.st > 30 and 1 or 0.5)
  elseif d < 24 and rnd() < 0.1 then f.x = f.x + sp * 3 end
  if d <= 32 and rnd() < L.attack * (0.5 + f.st / 100) then
    if f.st > 30 and rnd() < 0.3 then punch(f, "hook") else punch(f, "jab") end
  elseif f.st < 20 and rnd() < 0.04 then act(f, "guard"); f.guardT = 20 end
end

function GAME.step()
  tS, tt = tS + 1, tt + 1
  if shake > 0 then shake = shake - 1 end
  for i = #sparks, 1, -1 do local s = sparks[i]; s.x, s.y, s.vy, s.t = s.x + s.vx, s.y + s.vy, s.vy + 0.3, s.t - 1; if s.t <= 0 then table.remove(sparks, i) end end
  if state == "vs" then if tS > 75 or (tS > 15 and hit("a")) then newRound() end; return
  elseif state == "round" then
    if tS == 1 then sfx("b") end
    if tS == 35 then sfx("g") end
    if tS > 55 then state, tS = "fight", 0 end
  elseif state == "fight" then
    clock = clock - 1 / 30
    if clock <= 0 then                                          -- the bell: more strength left wins the round
      clock, state, tS = 0, "bell", 0; sfx("g")
      local w = me.hp / me.max >= foe.hp / foe.max and me or foe
      w.rounds = w.rounds + 1; msg = w == me and "YOU WIN THE ROUND" or "ROUND LOST"
    end
    player(); cpu()
  elseif state == "bell" then
    if tS > 65 then
      if me.rounds >= 2 or foe.rounds >= 2 or round >= 3 then endMatch(me.rounds > foe.rounds) else round = round + 1; newRound() end
    end
    return
  elseif state == "ko" then if tS > 100 then endMatch(foe.hp <= 0) end
  elseif state == "champ" then if tS > 120 or (tS > 30 and hit("a")) then loop = loop + 1; foeN = 0; newMatch() end; return end
  if state == "fight" or state == "ko" or state == "round" then stepFighter(me, foe); stepFighter(foe, me) end
end

-- ------------------------------------------------------------------ drawing
local function limb(c, x0, y0, x1, y1, x2, y2)                  -- two lines wide
  LN(x0, y0, x1, y1, c); LN(x0 + 1, y0, x1 + 1, y1, c); LN(x1, y1, x2, y2, c); LN(x1 + 1, y1, x2 + 1, y2, c)
end
local function boxer(f)                                         -- seen from the side, facing its opponent: a dark shape on the sunset
  local L, t = f.look, f.t
  local s, x0, d = S * (L.size or 1), f.x, f.dir
  local lean, bob = 0, 0
  if f.act == "idle" then bob = fl(math.sin(tt / 4 + f.x) * 0.6 + 0.5) end
  if f.act == "sway" then lean = -math.sin(math.min(1, t / 3) * 1.57) * 10 end
  if f.act == "hit" then lean = -7 + t * 0.9 end
  if f.act == "hook" then lean = t < MOVES.hook.hit and -4 or 6 end
  if f.act == "jab" and t >= 2 and t < 5 then lean = 4 end
  local function X(px, lean_) return x0 + d * (px + (lean_ and lean or 0)) * s end
  local function Y(py) return FLOOR + py * s + bob end
  local body = (f.flash > 0 and f.flash % 2 == 1) and WHITE or DARK
  if f.act == "down" then                                       -- flat on the canvas
    local k = math.min(1, t / 9)
    F(fl(X(-30 * k)) - (d < 0 and 16 or 0), FLOOR - 6 + fl(k * 3), 16, 4, body)
    CI(X(-34 * k) + d * 2, FLOOR - 4 + k * 2, 3, body)
    CI(X(10), FLOOR - 3, 2, L.gloves); return
  end
  local st = f.act == "idle" and math.sin(tt / 3.5 + f.x * 0.3) * 2 or 0
  limb(SHADE, X(-4), Y(-40), X(-12 + st), Y(-20), X(-16 + st), Y(-2))          -- legs
  limb(body, X(4), Y(-40), X(8 - st), Y(-20), X(12 - st), Y(-2))
  local rx, ry, fx, fy = 12, -70, 18, -74                       -- the gloves: far and near
  if f.act == "guard" then rx, ry, fx, fy = 12, -78, 16, -84 end
  if f.act == "jab" then local k = t < 2 and t / 2 or t < 5 and 1 or math.max(0, 1 - (t - 5) / 2); fx, fy = 18 + k * 30, -76 + k * 3 end
  if f.act == "hook" then
    if t < MOVES.hook.hit then local k = t / MOVES.hook.hit; rx, ry = 10 - k * 18, -66 + k * 6
    else local k = math.min(1, (t - MOVES.hook.hit) / 2); rx, ry = -8 + k * 46, -60 - k * 16 end
  end
  if f.act == "hit" then fx, fy, rx, ry = 12, -62, 6, -58 end
  if f.act == "sway" then fx, fy, rx, ry = 10, -82, 6, -76 end
  if f.act == "win" then fx, fy, rx, ry = 8, -108 - abs(math.sin(t / 4)) * 4, -4, -106 end
  limb(SHADE, X(-4, 1), Y(-66), X((rx - 4) / 2, 1), Y((ry - 66) / 2 + 7), X(rx, 1), Y(ry))   -- the far arm
  CI(X(rx, 1), Y(ry), 3, L.gloves)
  F(math.min(X(-11, 1), X(11, 1)), Y(-48), 22 * s, 14 * s, L.trunks)                  -- trunks, torso, head
  TRI(X(-9, 1), Y(-48), X(9, 1), Y(-48), X(12, 1), Y(-70), body)
  TRI(X(-9, 1), Y(-48), X(12, 1), Y(-70), X(-12, 1), Y(-70), body)
  LN(X(-13, 1), Y(-68), X(-10, 1), Y(-50), RIM)                                      -- the sunset on its back
  CI(X(1, 1), Y(-82), 7.5 * s, body)
  F(math.min(X(-2, 1), X(5, 1)), Y(-78), 7 * s, 7 * s, body)
  TRI(X(4, 1), Y(-84), X(11, 1), Y(-79), X(4, 1), Y(-76), body)
  if L == ME then F(math.min(X(-6, 1), X(8, 1)), Y(-89), 14 * s, 2, ME.trunks) end
  screen.pixel(fl(X(6, 1)), fl(Y(-85)), C(255, 232, 192))
  limb(body, X(6, 1), Y(-68), X((fx + 6) / 2, 1), Y((fy - 68) / 2 + 7), X(fx, 1), Y(fy))   -- the near arm
  CI(X(fx, 1), Y(fy), 3, L.gloves)
end
local function stage()
  for i = 0, 7 do F(0, i * 6, W, 6, SKY[i + 1]) end
  CI(118, 34, 9, C(255, 200, 100))
  local x, k = 0, 5
  while x < W do k = (k * 13 + 7) % 31; local bw, bh = 6 + k % 9, 2 + (k * 3) % 10; F(x, 44 - bh, bw, bh, CITY); if k % 3 == 0 then screen.pixel(x + 2, 44 - bh + 2, GOLD) end; x = x + bw end
  F(0, 44, W, 36, RING); F(0, 60, W, 20, RING2); F(0, 44, W, 1, ROPE); F(0, 52, W, 1, ROPE)
  F(4, 40, 2, 30, C(120, 120, 130)); F(154, 40, 2, 30, C(120, 120, 130))
end
local function bars()
  local function bar(x, f, right)
    local w, k, sk = 56, f.hp / f.max, f.st / 100
    F(x - 1, 1, w + 2, 5, BLACK); F(right and x + w - w * k or x, 2, w * k, 3, k < 0.25 and (tt // 4) % 2 == 0 and C(255, 64, 48) or GOLD)
    F(right and x + w - w * sk or x, 6, w * sk, 1, C(42, 140, 255))
    for i = 0, 1 do F(right and x + w - 4 - i * 6 or x + i * 6, 8, 3, 3, i < f.rounds and GOLD or C(68, 68, 68)) end
  end
  bar(2, me, false); bar(W - 58, foe, true)
  T(string.format("%02d", math.max(0, math.ceil(clock))), 74, 1, WHITE)
  TC(tostring(GAME.score), 10, GOLD)
end

function GAME.draw()
  stage()
  local fs = { foe, me }
  if me.act == "down" then fs = { me, foe } end
  for _, f in ipairs(fs) do boxer(f) end
  for _, s in ipairs(sparks) do screen.pixel(fl(s.x), fl(s.y), s.c) end
  F(0, 76, W, 4, C(26, 14, 30)); F(0, 75, W, 1, ROPE)
  bars()
  if state == "vs" then
    F(0, 22, W, 34, BLACK)
    TC("MATCH " .. (foeN % #FOES + 1) .. (loop > 0 and " LADDER " .. (loop + 1) or ""), 24, screen.DIM)
    T("YOU", 8, 36, C(255, 80, 64), 2); TC("VS", 36, GOLD)
    T(foe.look.name, W - 4 - screen.textwidth(foe.look.name), 37, C(96, 160, 255))
    TC(foe.look.line, 47, WHITE)
  elseif state == "round" then F(0, 26, W, 16, BLACK); TC(tS < 35 and "ROUND " .. round or "FIGHT!", 27, tS < 35 and WHITE or GOLD, 2)
  elseif state == "ko" and tS > 10 then F(0, 24, W, 18, BLACK); TC("K.O.", 26, C(255, 60, 40), 2)
  elseif state == "bell" and msg then F(0, 26, W, 12, BLACK); TC(msg, 28, msg == "ROUND LOST" and C(255, 80, 64) or GOLD)
  elseif state == "champ" then F(0, 18, W, 40, BLACK); TC("CHAMPION", 20, GOLD, 2); TC("BONUS 10000", 38, WHITE); TC("NOW THEY COME BACK STRONGER", 48, screen.DIM) end
end

function GAME.art(w, h)                                         -- the title, and the screen while it's played on the phone
  tt = tt or 0
  stage()
  F(0, h - 22, w, 22, BLACK)
  FLOOR = h - 23
  boxer({ x = 60, dir = 1, look = ME, act = "guard", t = 0, flash = 0 })
  boxer({ x = 100, dir = -1, look = FOES[1], act = "guard", t = 0, flash = 0 })
  FLOOR = 68
end
