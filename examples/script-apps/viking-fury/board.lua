-- Viking Fury on the QuasiPC's screen (160x80; main.lua runs it, the phone is the joypad).
-- The viking of the spots walks right through five waves of goblins (some throw knives),
-- then the orc in armour. A: the hammer (the third blow in a row smashes), B: jump (A in
-- the air: a smash from above), up/down: along the path. A roast gives strength back.
GAME = { title = "VIKING FURY", colour = { 255, 122, 32 } }
local rnd, abs = math.random, math.abs
local function rf(a, b) return a + rnd() * (b - a) end
local function sgn(v) return v > 0 and 1 or v < 0 and -1 or 0 end
local function clamp(v, a, b) return v < a and a or v > b and b or v end
local C = rgb
local TOP, BOT, LEN = 54, 76, 760
local SKY = { C(58, 26, 42), C(90, 34, 48), C(138, 46, 46), C(184, 68, 44), C(216, 100, 46), C(236, 138, 58), C(244, 168, 80) }
local MT1, MT2, PATH, PATH2 = C(106, 42, 54), C(62, 26, 38), C(42, 26, 30), C(58, 36, 32)
local SKIN, FUR, FUR2, PANTS, BOOT, BEARD, IRON, HORN, GOLD = C(224, 160, 112), C(106, 68, 40), C(60, 38, 22), C(90, 58, 36), C(40, 26, 18), C(176, 72, 30), C(138, 138, 146), C(240, 232, 210), C(224, 176, 48)
local GOB, GOB2, RAG, ORC, ARM, ARM2 = C(106, 154, 74), C(70, 110, 50), C(110, 80, 50), C(96, 140, 70), C(120, 124, 136), C(80, 84, 96)
local RED = C(255, 48, 32)

local P, foes, shots, food, sparks, camX, lockX, waves, level, state, tS, lives, boss, combo, comboT, shake, goT

local function startLevel()
  P = { x = 30, y = 66, z = 0, vz = 0, dir = 1, hp = 100, act = "idle", t = 0, inv = 45, flash = 0, vx = 0 }
  foes, shots, food, sparks, camX, lockX, boss, combo, comboT, shake, goT = {}, {}, {}, {}, 0, nil, nil, 0, 0, 0, -99
  local function g(n, th) local l = {} for i = 1, n do l[i] = { thrower = i <= (th or 0) } end return l end
  waves = { { x = 0, list = g(3) }, { x = 140, list = g(4, 1) }, { x = 310, list = g(5, 1) }, { x = 480, list = g(6, 2) }, { x = LEN - W, list = g(2), boss = true } }
  state, tS = "play", 0
end
function GAME.reset() level, lives = 0, 3; startLevel() end

local function goblin(x, y, thrower)
  return { kind = "goblin", x = x, y = y, z = 0, vz = 0, dir = -1, hp = 3 + level, act = "walk", t = rnd(0, 15), cool = rnd(15, 45), thrower = thrower, flash = 0, vx = 0, side = rnd() < 0.5 and -1 or 1, delay = 0 }
end
local function orc(x)
  return { kind = "orc", x = x, y = 66, z = 0, vz = 0, dir = -1, hp = 50 + level * 15, max = 50 + level * 15, act = "walk", t = 0, cool = 30, flash = 0, vx = 0, called = false, flinch = 0, delay = 0 }
end
local function spawnWave(w)
  lockX = w.x
  for i, s in ipairs(w.list) do
    local left = i % 3 == 0 and not w.boss
    local f = goblin(left and w.x - 10 - i * 7 or w.x + W + 10 + i * 9, rf(TOP + 2, BOT - 2), s.thrower)
    f.delay = (i - 1) * 20
    foes[#foes + 1] = f
  end
  if w.boss then boss = orc(w.x + W + 20); foes[#foes + 1] = boss; state, tS = "bossin", 0; sfx("k") end
end
local function spark(x, y) for i = 1, 8 do sparks[#sparks + 1] = { x = x, y = y, vx = rf(-2, 2), vy = rf(-2.5, 0.5), t = 8, c = i % 2 == 0 and GOLD or WHITE } end end

local function hurt(e, dmg, dir, down)
  if e.act == "dead" then return end
  e.hp, e.flash, e.dir = e.hp - dmg, 5, -dir
  if e.kind == "orc" then
    GAME.score = GAME.score + 50
    if e.hp <= 0 then
      e.act, e.t, shake = "dead", 0, 15; GAME.score = GAME.score + 5000; state, tS = "won", 0; sfx("k")
      for _, g in ipairs(foes) do if g.kind == "goblin" and g.act ~= "dead" then g.act, g.t, g.vx, g.vz = "dead", 0, sgn(g.x - e.x) * 3, 3 end end
      return
    end
    e.flinch = e.flinch + 1
    if e.flinch % 3 == 0 or down then e.act, e.t, e.vx = "hurt", 0, dir * 2 end
    if not e.called and e.hp < e.max / 2 then
      e.called = true
      for i = 1, 2 + level do local f = goblin(camX + (i % 2 == 1 and -10 or W + 10), rf(TOP, BOT), i == 1); f.delay = i * 15; foes[#foes + 1] = f end
    end
    return
  end
  if e.hp <= 0 then
    e.act, e.t, e.vx, e.vz = "dead", 0, dir * 3.5, 3; GAME.score = GAME.score + 100 + combo * 20
    if rnd() < 0.12 then food[#food + 1] = { x = e.x, y = e.y, t = 0 } end
    return
  end
  e.act, e.t, e.vx = down and "down" or "hurt", 0, dir * (down and 3.5 or 1.6)
  if down then e.vz = 2.5 end
end
local function swingHits(range, dmg, down)
  local any = false
  for _, e in ipairs(foes) do
    if e.act ~= "dead" and e.delay <= 0 then
      local dx, dy = (e.x - P.x) * P.dir, abs(e.y - P.y)
      local reach = e.kind == "orc" and range + 6 or range
      if dx > -4 and dx < reach and dy < (e.kind == "orc" and 7 or 5) and e.z < 10 then
        hurt(e, dmg, P.dir, down); any = true; spark(e.x - P.dir * 3, e.y - (e.kind == "orc" and 20 or 9) - e.z)
      end
    end
  end
  if any then sfx("h"); shake = math.max(shake, down and 4 or 2) else sfx("w") end
end
local function hitPlayer(dmg, dir, down)
  if P.inv > 0 or P.act == "dead" then return end
  P.hp, P.flash, P.inv = P.hp - dmg, 6, down and 30 or 15
  shake = math.max(shake, 3); sfx("x")
  if P.hp <= 0 then P.hp, P.act, P.t, P.dir = 0, "dead", 0, -dir; return end
  P.act, P.t, P.vx = down and "down" or "hurt", 0, dir * (down and 3 or 1.5)
  if down then P.vz = 3 end
end

local function stepPlayer()
  local p = P
  p.t = p.t + 1
  if p.inv > 0 then p.inv = p.inv - 1 end
  if p.flash > 0 then p.flash = p.flash - 1 end
  if comboT > 0 then comboT = comboT - 1; if comboT == 0 then combo = 0 end end
  if p.z > 0 or p.vz ~= 0 then
    p.z, p.vz = p.z + p.vz, p.vz - 0.7
    if p.z <= 0 then p.z, p.vz = 0, 0; if p.act == "jump" or p.act == "jsmash" then p.act = "idle" end end
  end
  if p.act == "hurt" then p.x = p.x + p.vx; p.vx = p.vx * 0.7; if p.t > 8 then p.act = "idle" end end
  if p.act == "down" then p.x = p.x + p.vx; p.vx = p.vx * 0.8; if p.t > 25 then p.act, p.inv = "idle", 30 end end
  if p.act == "dead" then
    if p.t > 60 then
      lives = lives - 1
      if lives > 0 then
        p.hp, p.act, p.inv = 100, "idle", 75
        for _, e in ipairs(foes) do if abs(e.x - p.x) < 40 and e.kind == "goblin" then hurt(e, 1, sgn(e.x - p.x) ~= 0 and sgn(e.x - p.x) or 1, true) end end
      else GAME.over = true end
    end
    return
  end
  if p.act == "swing" or p.act == "smash" then
    local smash = p.act == "smash"
    if p.t == (smash and 7 or 4) then swingHits(smash and 25 or 20, smash and 2 or 1, smash) end
    if p.t >= (smash and 15 or 10) then p.act, comboT = "idle", 8 end
    return
  end
  if p.act == "jsmash" and p.t == 3 then swingHits(22, 2, true) end
  if p.act ~= "idle" and p.act ~= "walk" and p.act ~= "jump" then return end
  local mx, my = 0, 0
  if key("left") then mx = -1 end
  if key("right") then mx = 1 end
  if key("up") then my = -1 end
  if key("down") then my = 1 end
  if mx ~= 0 then p.dir = mx end
  p.x, p.y = p.x + mx * 1.6, clamp(p.y + my * 0.9, TOP, BOT)
  local lo, hi = (lockX or camX) + 6, lockX and lockX + W - 6 or math.min(LEN - 6, camX + W - 6)
  p.x = clamp(p.x, lo, hi)
  if p.z == 0 then p.act = (mx ~= 0 or my ~= 0) and "walk" or "idle" end
  if hit("b") and p.z == 0 then p.vz, p.act, p.t = 5.2, "jump", 0; sfx("j") end
  if hit("a") then
    if p.z > 0 then p.act, p.t = "jsmash", 0
    else
      combo = comboT > 0 and combo + 1 or 1
      p.act, p.t = combo >= 3 and "smash" or "swing", 0
      if combo >= 3 then combo = 0 end
    end
  end
  for i = #food, 1, -1 do                                         -- the roast: strength back
    local f = food[i]; f.t = f.t + 1
    if abs(f.x - p.x) < 7 and abs(f.y - p.y) < 5 then p.hp = math.min(100, p.hp + 35); GAME.score = GAME.score + 200; sfx("c"); table.remove(food, i)
    elseif f.t > 450 then table.remove(food, i) end
  end
end

local function stepOrc(e)
  local dx, dy = P.x - e.x, P.y - e.y
  if e.act == "hurt" then e.x = e.x + e.vx; e.vx = e.vx * 0.6; if e.t > 6 then e.act, e.cool = "walk", 10 end; return end
  if e.cool > 0 then e.cool = e.cool - 1 end
  if e.act == "walk" then
    e.dir = dx > 0 and 1 or -1
    if P.act ~= "dead" then
      if abs(dx) > 20 then e.x = e.x + sgn(dx) * (0.6 + level * 0.1) end
      if abs(dy) > 1 then e.y = e.y + sgn(dy) * 0.4 end
    end
    e.x = clamp(e.x, camX + 10, camX + W - 10)
    if e.cool == 0 and P.act ~= "dead" then
      if abs(dx) < 30 and abs(dy) < 6 then e.act, e.t = "raise", 0; sfx("g")
      elseif abs(dx) > 55 and rnd() < 0.04 then e.act, e.t = "crouch", 0; sfx("g") end
    end
  elseif e.act == "raise" then                                    -- the sword up: a moment to get away
    if e.t >= 17 - level * 2 then
      e.act, e.t = "slash", 0; sfx("w")
      if dx * e.dir > -5 and dx * e.dir < 35 and abs(dy) < 7 and P.z < 11 then hitPlayer(20 + level * 4, e.dir, true) end
    end
  elseif e.act == "slash" then if e.t > 11 then e.act, e.cool = "walk", 30 - level * 4 end
  elseif e.act == "crouch" then e.dir = dx > 0 and 1 or -1; if e.t > 15 then e.act, e.t = "charge", 0; e.y = e.y + sgn(dy) * math.min(abs(dy), 4) end
  elseif e.act == "charge" then                                   -- the run across the screen
    e.x = e.x + e.dir * (4 + level * 0.5)
    if abs(P.x - e.x) < 9 and abs(P.y - e.y) < 6 and P.z < 10 then hitPlayer(18 + level * 3, e.dir, true) end
    if e.x < camX + 8 or e.x > camX + W - 8 or e.t > 45 then e.act, e.cool, shake = "walk", 25, 4; sfx("x") end
  end
end
local function stepFoes()
  for i = #foes, 1, -1 do
    local e = foes[i]
    if e.delay > 0 then e.delay = e.delay - 1
    else
      e.t = e.t + 1
      if e.flash > 0 then e.flash = e.flash - 1 end
      if e.z > 0 or e.vz ~= 0 then e.z, e.vz = e.z + e.vz, e.vz - 0.6; if e.z <= 0 then e.z, e.vz = 0, 0 end end
      if e.act == "dead" then e.x = e.x + e.vx; e.vx = e.vx * 0.9
      elseif e.kind == "orc" then stepOrc(e)
      elseif e.act == "hurt" then e.x = e.x + e.vx; e.vx = e.vx * 0.7; if e.t > 7 then e.act, e.cool = "walk", math.max(e.cool, 15) end
      elseif e.act == "down" then e.x = e.x + e.vx; e.vx = e.vx * 0.8; if e.t > 25 then e.act, e.cool = "walk", 20 end
      elseif P.act == "dead" and e.act == "walk" then e.x = e.x + sgn(e.x - P.x) * 0.6
      else
        if e.cool > 0 then e.cool = e.cool - 1 end
        local dx, dy = P.x - e.x, P.y - e.y
        e.dir = dx > 0 and 1 or -1
        if e.act == "walk" then
          local want = e.thrower and 55 or 11                      -- where it wants to stand: beside you, or far to throw
          local s = sgn(dx); if s == 0 then s = e.side end
          local tx, sp = P.x - s * want, 0.75 + level * 0.1
          if abs(tx - e.x) > 2 then e.x = e.x + sgn(tx - e.x) * sp end
          if abs(dy) > 1 then e.y = e.y + sgn(dy) * sp * 0.4 end
          e.x = clamp(e.x, camX - 15, camX + W + 15)
          if e.cool == 0 and abs(dy) < 4 then
            if e.thrower and abs(dx) < 85 then e.act, e.t = "throw", 0
            elseif not e.thrower and abs(dx) < 15 then e.act, e.t = "wind", 0 end
          end
        elseif e.act == "wind" then                                -- the knife goes back... then forward
          if e.t == 8 then
            e.act, e.t = "stab", 0
            if abs(P.x - e.x) < 15 and abs(P.y - e.y) < 5 and P.z < 8 then hitPlayer(7 + level * 2, e.dir, false) end
          end
        elseif e.act == "stab" then if e.t > 5 then e.act, e.cool = "walk", rnd(25, 55) - level * 5 end
        elseif e.act == "throw" then
          if e.t == 10 then shots[#shots + 1] = { x = e.x + e.dir * 4, y = e.y, dir = e.dir, t = 0 }; sfx("w") end
          if e.t > 17 then e.act, e.cool = "walk", rnd(55, 85) - level * 7 end
        end
      end
    end
    if e.act == "dead" and e.kind == "goblin" and e.t > 25 then table.remove(foes, i) end
  end
  for i = #shots, 1, -1 do
    local s = shots[i]
    s.x, s.t = s.x + s.dir * 3.2, s.t + 1
    if abs(s.x - P.x) < 4 and abs(s.y - P.y) < 4 and P.z < 9 then hitPlayer(6 + level * 2, s.dir, false); table.remove(shots, i)
    elseif s.t > 60 then table.remove(shots, i) end
  end
end

function GAME.step()
  tS = tS + 1
  if shake > 0 then shake = shake - 1 end
  for i = #sparks, 1, -1 do local s = sparks[i]; s.x, s.y, s.vy, s.t = s.x + s.vx, s.y + s.vy, s.vy + 0.5, s.t - 1; if s.t <= 0 then table.remove(sparks, i) end end
  if state == "won" then
    stepFoes()
    if tS == 45 then sfx("p") end
    if tS > 165 or (tS > 60 and hit("a")) then level = level + 1; GAME.score = GAME.score + P.hp * 30 + lives * 1000; startLevel() end
    return
  end
  if state == "bossin" and tS > 50 then state = "play" end
  stepPlayer(); stepFoes()
  if not lockX then                                               -- walking on: the camera follows, the next wave
    local target = clamp(P.x - 65, 0, LEN - W)
    if target > camX then camX = camX + math.min(2, target - camX) end
    for _, w in ipairs(waves) do if not w.done and camX >= w.x - 1 then w.done = true; camX = w.x; spawnWave(w); break end end
  else
    local alive = false
    for _, f in ipairs(foes) do if f.act ~= "dead" then alive = true; break end end
    if not alive or (boss and boss.act == "dead") then lockX, goT = nil, tS; sfx("p") end
  end
end

-- ------------------------------------------------------------------ drawing
local function viking(p)
  local x, y, d = fl(p.x - camX), fl(p.y - p.z), p.dir
  local function R(dx, dy, w, h, c) if d > 0 then F(x + dx, y + dy, w, h, c) else F(x - dx - w + 1, y + dy, w, h, c) end end
  if p.act == "dead" or p.act == "down" then                      -- on the ground
    local lx = d > 0 and x - 10 or x - 1
    F(lx, y - 4, 12, 4, FUR); F(d > 0 and lx + 11 or lx - 4, y - 5, 4, 4, SKIN); F(d > 0 and lx + 12 or lx - 5, y - 6, 3, 2, IRON)
    return
  end
  local step = (p.act == "walk" and (p.t // 4) % 2 == 1) and 1 or 0
  R(-3, -5 + step, 3, 5 - step, PANTS); R(1, -5 + step * 0 - (1 - step), 3, 4 + step, PANTS)
  R(-4, -1, 4, 1, BOOT); R(1, -1, 4, 1, BOOT)
  R(-4, -13, 9, 8, p.flash > 0 and WHITE or FUR); R(-4, -13, 9, 2, FUR2); R(-1, -7, 3, 1, GOLD)
  R(-2, -19, 6, 6, SKIN); R(-1, -14, 6, 3, BEARD); R(2, -17, 1, 1, BLACK)
  R(-3, -21, 8, 3, IRON); R(-5, -24, 2, 4, HORN); R(5, -24, 2, 4, HORN)
  -- the arm and the hammer
  local ph = "up"
  if p.act == "swing" or p.act == "smash" then ph = p.t < (p.act == "smash" and 7 or 4) and "back" or "down"
  elseif p.act == "jsmash" then ph = "down" end
  if ph == "up" then R(4, -12, 2, 5, SKIN); R(5, -21, 1, 10, FUR2); R(3, -24, 5, 4, IRON)
  elseif ph == "back" then R(-6, -15, 3, 2, SKIN); R(-12, -16, 7, 1, FUR2); R(-14, -18, 4, 5, IRON)
  else R(4, -11, 5, 2, SKIN); R(8, -11, 8, 1, FUR2); R(14, -13, 5, 6, IRON) end
end
local function goblinDraw(e)
  local x, y, d = fl(e.x - camX), fl(e.y - e.z), e.dir
  local function R(dx, dy, w, h, c) if d > 0 then F(x + dx, y + dy, w, h, c) else F(x - dx - w + 1, y + dy, w, h, c) end end
  local g = e.flash > 0 and WHITE or GOB
  if e.act == "dead" or e.act == "down" then F(x - 6, y - 3, 12, 3, g); F(x - 6, y - 4, 4, 2, GOB2); return end
  local step = (e.t // 4) % 2
  R(-2, -4, 2, 4 - step, GOB2); R(1, -4 + step, 2, 4 - step, GOB2)
  R(-3, -10, 6, 6, RAG); R(-2, -15, 5, 5, g); R(-4, -14, 2, 1, g); R(3, -14, 2, 1, g); R(2, -13, 1, 1, RED)
  if e.act == "wind" then R(-5, -9, 3, 1, IRON) elseif e.act == "stab" then R(3, -9, 6, 1, IRON)
  elseif e.act == "throw" and e.t < 10 then R(-4, -14, 1, 4, IRON) else R(3, -10, 1, 3, IRON) end
end
local function orcDraw(e)
  local x, y, d = fl(e.x - camX), fl(e.y - e.z), e.dir
  local function R(dx, dy, w, h, c) if d > 0 then F(x + dx, y + dy, w, h, c) else F(x - dx - w + 1, y + dy, w, h, c) end end
  if e.act == "dead" then F(x - 14, y - 6, 28, 6, ARM2); F(x - 18, y - 7, 6, 5, ORC); return end
  local fl_ = e.flash > 0
  local cr = e.act == "crouch" and 3 or 0
  local step = e.act == "charge" and (e.t // 2) % 2 or (e.act == "walk" and (e.t // 5) % 2 or 0)
  R(-6, -8, 5, 8 - step, ARM2); R(2, -8 + step, 5, 8 - step, ARM2)
  R(-8, -24 + cr, 16, 16, fl_ and WHITE or ARM); R(-8, -24 + cr, 16, 3, ARM2); R(-10, -25 + cr, 5, 5, ARM2); R(6, -25 + cr, 5, 5, ARM2)
  R(-3, -15 + cr, 7, 2, GOLD)
  R(-3, -31 + cr, 8, 8, ORC); R(-4, -33 + cr, 10, 4, ARM2); R(2, -29 + cr, 2, 1, RED); R(4, -25 + cr, 1, 2, HORN); R(0, -25 + cr, 1, 2, HORN)
  if e.act == "raise" then R(-6, -40, 2, 16, IRON); R(-7, -42, 4, 3, GOLD); if (e.t // 2) % 2 == 0 then CI(d > 0 and x - 5 or x + 5, y - 38, 4, WHITE) end
  elseif e.act == "slash" then R(6, -14, 20, 3, IRON); R(4, -15, 3, 5, GOLD)
  else R(8, -22 + cr, 2, 18, IRON); R(7, -6 + cr, 4, 2, GOLD) end
end

function GAME.draw()
  local sx = shake > 0 and rnd(-1, 1) or 0
  for i = 0, 6 do F(0, i * 8, W, 8, SKY[i + 1]) end
  CI(118, 30, 9, C(255, 208, 120))
  local o1, o2 = fl(camX * 0.15), fl(camX * 0.3)
  for i = -1, 9 do local px = i * 20 - o1 % 20; local h = 10 + ((i + o1 // 20) * 7 % 5) * 3; TRI(px - 14, 50, px + 14, 50, px, 50 - h, MT1) end
  for i = -1, 9 do local px = i * 24 - o2 % 24; local h = 6 + ((i + o2 // 24) * 5 % 4) * 3; TRI(px - 16, 52, px + 16, 52, px + 3, 52 - h, MT2) end
  F(0, 50, W, 30, PATH); F(0, 50, W, 2, PATH2)
  for i = 0, 8 do F(i * 24 - fl(camX) % 24 + sx, 63 + (i % 2) * 8, 6, 1, PATH2) end
  for _, f in ipairs(food) do if f.t < 350 or (f.t // 4) % 2 == 0 then local x = fl(f.x - camX); F(x - 4, f.y - 4, 7, 4, C(138, 74, 32)); F(x + 3, f.y - 4, 3, 1, HORN) end end
  -- everyone, the farthest first
  local all = { P }
  for _, e in ipairs(foes) do if e.delay <= 0 then all[#all + 1] = e end end
  table.sort(all, function(a, b) return a.y < b.y end)
  for _, e in ipairs(all) do
    F(e.x - camX - 5, e.y - 1, 10, 2, C(26, 16, 18))
    if e == P then if not (P.inv > 0 and (P.inv // 2) % 2 == 0 and P.act ~= "dead") then viking(P) end
    elseif e.kind == "orc" then orcDraw(e) else goblinDraw(e) end
  end
  for _, s in ipairs(shots) do local x = fl(s.x - camX); if (s.t // 2) % 2 == 0 then F(x - 2, s.y - 8, 5, 1, IRON) else F(x, s.y - 10, 1, 5, IRON) end end
  for _, s in ipairs(sparks) do screen.pixel(fl(s.x - camX), fl(s.y), s.c) end
  -- strength, lives, score
  F(2, 2, 42, 5, BLACK); F(3, 3, fl(P.hp * 0.4), 3, P.hp < 30 and RED or C(255, 208, 0))
  for i = 1, lives - 1 do F(46 + i * 6, 2, 4, 4, SKIN); F(46 + i * 6, 5, 4, 2, BEARD) end
  local s = tostring(GAME.score); T(s, W - #s * 6 - 2, 1, WHITE)
  if boss and boss.act ~= "dead" and state ~= "bossin" then F(30, 74, 100, 4, BLACK); F(31, 75, fl(98 * math.max(0, boss.hp) / boss.max), 2, C(255, 80, 32)) end
  if not lockX and tS - goT < 90 and (tS // 8) % 2 == 0 and state == "play" then T("GO", W - 22, 30, GOLD, 2); TRI(W - 7, 31, W - 7, 43, W - 1, 37, GOLD) end
  if state == "bossin" and (tS // 5) % 2 == 0 then F(0, 26, W, 14, BLACK); TC("THE ORC IS COMING", 30, RED) end
  if state == "won" then F(0, 24, W, 20, BLACK); TC("VICTORY", 26, GOLD, 2) end
end

function GAME.art(w, h)                                         -- the title, and the screen while it's played on the phone
  local base = h - 22
  local bands = { { 58, 26, 42 }, { 138, 46, 46 }, { 216, 100, 46 }, { 244, 168, 80 } }
  for i, c in ipairs(bands) do screen.fill(0, (i - 1) * base // #bands, w, base // #bands + 1, rgb(c[1], c[2], c[3])) end
  for i = -1, 8 do local px = i * 22; TRI(px - 16, base, px + 16, base, px, base - 10 - (i * 7 % 5) * 3, MT2) end
  local save = camX; camX = 0
  viking({ x = w // 2 - 20, y = base, z = 0, dir = 1, act = "idle", t = 0, flash = 0 })
  goblinDraw({ x = w // 2 + 24, y = base, z = 0, dir = -1, act = "walk", t = 0, flash = 0 })
  orcDraw({ x = w // 2 + 50, y = base, z = 0, dir = -1, act = "walk", t = 0, flash = 0 })
  camX = save
end
