-- Ptero Hunt on the QuasiPC's screen (160x80; main.lua runs it, the phone is the joypad).
-- The pterodactyl with the QuasiOS tattoo on its wing: bite (A) the birds, the flying fish,
-- the flying lizards and the small pterosaurs before hunger wins; dodge the giant bats and
-- the big flying dinosaurs (B: a dash). Three hearts. Day, sunset, night, dawn.
GAME = { title = "PTERO HUNT", colour = { 230, 110, 50 } }
local rnd = math.random
local function rf(a, b) return a + rnd() * (b - a) end
local function C(r, g, b) return rgb(r, g, b) end
local BODY, WING, WING2, BEAK, CREST, INK = C(196, 114, 62), C(170, 92, 52), C(120, 62, 40), C(236, 176, 96), C(214, 64, 40), C(30, 40, 90)

-- ------------------------------------------------------------------ drawing the creatures
local function ptero(x, y, flap, bite, s, body, wing, tattoo)   -- facing right; s = size
  local up = math.sin(flap) * 9 * s
  TRI(x - 3 * s, y - s, x + 4 * s, y - s, x - 2 * s, y - 2 * s - up * 0.8, wing == WING and WING2 or wing)  -- far wing
  F(x - 7 * s, y - 2 * s, 15 * s, 4 * s, body)                    -- body
  LN(x - 7 * s, y, x - 12 * s, y + 1 * s, body)                   -- tail
  F(x + 7 * s, y - 4 * s, 5 * s, 4 * s, body)                     -- head
  TRI(x + 8 * s, y - 4 * s, x + 10 * s, y - 4 * s, x + 2 * s, y - 8 * s, CREST)
  TRI(x + 11 * s, y - 4 * s, x + 11 * s, y - 1 * s, x + 20 * s, y - 2 * s, BEAK)
  if bite then TRI(x + 11 * s, y - 1 * s, x + 11 * s, y + 1 * s, x + 18 * s, y + 4 * s, BEAK) end
  screen.pixel(fl(x + 10 * s), fl(y - 3 * s), BLACK)
  TRI(x - 4 * s, y, x + 6 * s, y, x - 1 * s, y - up - 2 * s, wing)  -- near wing
  if tattoo then                                                  -- the QuasiOS tattoo
    local tx, ty = fl(x - 1), fl(y - up * 0.45 - 2)
    F(tx - 2, ty - 1, 4, 3, INK); screen.pixel(tx - 1, ty, C(120, 200, 255))
  end
end
local KIND = {
  bird   = { r = 4, food = 16, pts = 100 }, fish = { r = 3, food = 20, pts = 150 }, lizard = { r = 3, food = 12, pts = 120 },
  minip  = { r = 5, food = 24, pts = 200 }, bat = { r = 6, bad = true }, quetz = { r = 9, bad = true },
}
local function mob(m, t)
  local x, y, k = m.x, m.y, m.kind
  if k == "bird" then
    local w = (t // 4 + m.ph) % 2 == 0 and -3 or 2
    F(x - 3, y - 1, 6, 3, C(150, 110, 70)); F(x - 5, y - 1, 2, 2, C(214, 160, 90))
    LN(x - 1, y, x - 4, y + w, C(110, 80, 50)); LN(x + 1, y, x + 4, y + w, C(110, 80, 50))
  elseif k == "fish" then
    F(x - 3, y - 1, 7, 3, C(160, 200, 240)); TRI(x + 3, y, x + 6, y - 3, x + 6, y + 3, C(110, 150, 210))
    LN(x - 1, y - 2, x + 2, y - 5, C(200, 230, 255)); screen.pixel(fl(x - 2), fl(y - 1), BLACK)
  elseif k == "lizard" then
    local w = (t // 3) % 2 == 0 and -3 or 1
    F(x - 4, y, 9, 2, C(90, 170, 70)); LN(x + 4, y + 1, x + 8, y + 2, C(90, 170, 70))
    TRI(x - 2, y, x + 2, y, x, y + w - 1, C(230, 200, 60))
  elseif k == "minip" then
    ptero(x, y, t / 3 + m.ph, false, 0.45, C(110, 150, 90), C(80, 120, 70), false)
  elseif k == "bat" then
    local w = (t // 2 + m.ph) % 2 == 0 and -5 or 3
    local c = C(70, 40, 90)
    TRI(x, y - 1, x - 12, y + w, x - 4, y + 2, c); TRI(x, y - 1, x + 12, y + w, x + 4, y + 2, c)
    CI(x, y, 3, c); screen.pixel(fl(x - 1), fl(y - 1), C(255, 40, 40)); screen.pixel(fl(x + 1), fl(y - 1), C(255, 40, 40))
  else                                                            -- quetzalcoatlus: big and grey
    local fx = -1                                                 -- it flies left: drawn mirrored by hand
    local up = math.sin(t / 8 + m.ph) * 12
    local c, cw = C(120, 130, 150), C(90, 98, 120)
    TRI(x + 4, y - 1, x - 6, y - 1, x + 3, y - 3 - up, cw)
    F(x - 10, y - 3, 22, 5, c); F(x - 16, y - 6, 7, 5, c)
    TRI(x - 16, y - 6, x - 16, y - 2, x - 30, y - 3, C(200, 190, 150)); TRI(x - 12, y - 6, x - 9, y - 6, x - 2, y - 12, C(160, 60, 50))
    TRI(x + 6, y, x - 8, y, x, y - up - 3, c)
    screen.pixel(fl(x - 14), fl(y - 5), C(255, 200, 0))
  end
end

-- ------------------------------------------------------------------ the world
local PH = {   -- sky top, sky bottom, land, sea
  { { 58, 122, 208 }, { 168, 212, 244 }, { 30, 90, 42 }, { 42, 106, 176 } },
  { { 90, 42, 106 }, { 244, 144, 74 }, { 58, 58, 30 }, { 106, 58, 90 } },
  { { 6, 10, 30 }, { 26, 36, 72 }, { 10, 26, 18 }, { 10, 26, 58 } },
  { { 90, 106, 176 }, { 244, 180, 160 }, { 42, 74, 42 }, { 74, 106, 160 } },
}
local me, mobs, bits, pops, dist, hunger, hearts, speed, spawnT, tt, end_
local function phase() return (dist / 1200) % 4 end
local function overSea() return ((dist + 300) // 750) % 2 == 1 end
local function lerp3(x, y, k) return { x[1] + (y[1] - x[1]) * k, x[2] + (y[2] - x[2]) * k, x[3] + (y[3] - x[3]) * k } end
local function col(i)                                           -- {r, g, b} of the time of day
  local ph = phase(); local a = fl(ph); local k = math.max(0, (ph - a - 0.7) / 0.3)
  return lerp3(PH[a + 1][i], PH[(a + 1) % 4 + 1][i], k)
end
local function rc(c) return rgb(fl(c[1]), fl(c[2]), fl(c[3])) end

function GAME.reset()
  me = { x = 34, y = 36, bite = 0, dash = 0, inv = 45, flap = 0 }
  mobs, bits, pops, dist, hunger, hearts, speed, spawnT, tt, end_ = {}, {}, {}, 0, 100, 3, 0.8, {}, 0, nil
end
local function spawn(kind)
  local m = { kind = kind, x = W + 16, y = rf(12, 62), t = 0, ph = rnd(0, 5), vx = 0, vy = 0 }
  if kind == "bird" then m.vx = -rf(0.6, 1.4)
  elseif kind == "minip" then m.vx = -rf(1.2, 2)
  elseif kind == "lizard" then m.y = rf(8, 30); m.vx = -rf(0.8, 1.4); m.vy = rf(0.25, 0.5)
  elseif kind == "fish" then m.x = rf(60, W + 20); m.y = 78; m.vx = -rf(1.5, 2.5); m.vy = -rf(3.0, 3.6)
  elseif kind == "bat" then m.vx = -rf(1.2, 2.2)
  else m.vx = -rf(0.5, 0.9); m.y = rf(16, 50); m.warn = 40 end
  mobs[#mobs + 1] = m
end
local function every(kind, frames)
  spawnT[kind] = (spawnT[kind] or rnd(0, fl(frames))) - 1
  if spawnT[kind] <= 0 then spawnT[kind] = frames * rf(0.6, 1.4); spawn(kind) end
end
local function burst(x, y, n, c) for _ = 1, n do bits[#bits + 1] = { x = x, y = y, vx = rf(-1.5, 1.5), vy = rf(-2, 0.5), t = 14, c = c } end end

function GAME.step()
  tt = tt + 1
  for i = #bits, 1, -1 do local b = bits[i]; b.x, b.y, b.vy, b.t = b.x + b.vx, b.y + b.vy, b.vy + 0.2, b.t - 1; if b.t <= 0 then table.remove(bits, i) end end
  for i = #pops, 1, -1 do local p = pops[i]; p.y, p.t = p.y - 0.4, p.t - 1; if p.t <= 0 then table.remove(pops, i) end end
  if end_ then                                                    -- falling: the end
    me.y = me.y + 1.2; dist = dist + speed * 0.5; end_ = end_ + 1
    if end_ > 45 then GAME.over = true end
    return
  end
  local sp = me.dash > 0 and 3.4 or 2
  if key("up") then me.y = me.y - sp * 0.8 end
  if key("down") then me.y = me.y + sp * 0.8 end
  if key("left") then me.x = me.x - sp * 0.8 end
  if key("right") then me.x = me.x + sp * 0.8 end
  if me.dash > 0 then me.dash = me.dash - 1; me.x = me.x + 1.2 end
  me.x = math.max(12, math.min(104, me.x)); me.y = math.max(12, math.min(70, me.y))
  if me.bite > 0 then me.bite = me.bite - 1 end
  if me.inv > 0 then me.inv = me.inv - 1 end
  if hit("a") and me.bite == 0 then me.bite = 8; sfx("w") end
  if hit("b") and me.dash == 0 then me.dash = 10; me.inv = math.max(me.inv, 11); sfx("d") end
  me.flap = me.flap + (key("up") and 0.7 or 0.45)
  speed = 0.8 + math.min(1, dist / 6000)
  dist = dist + speed
  hunger = hunger - 0.1 - math.min(0.08, dist / 150000)
  local ph = phase()
  local night, k = ph > 1.6 and ph < 3.1, 1 + math.min(1.5, dist / 8000)
  every("bird", 35 / k); every("lizard", 65 / k); every("minip", 100 / k)
  if overSea() then every("fish", 28) end
  every("bat", (night and 35 or 130) / k); every("quetz", 210 / k)
  local bx, by = me.x + 18, me.y - 1                              -- the beak
  for i = #mobs, 1, -1 do
    local m = mobs[i]
    m.t = m.t + 1
    if m.warn and m.warn > 0 then m.warn = m.warn - 1
    else
      m.x = m.x + m.vx - speed * 0.6
      local kd = m.kind
      if kd == "bird" then m.y = m.y + math.sin(m.t / 6 + m.ph) * 0.6
      elseif kd == "minip" then m.y = m.y + math.sin(m.t / 10 + m.ph) * 0.5
      elseif kd == "lizard" then m.y = m.y + m.vy
      elseif kd == "fish" then m.y = m.y + m.vy; m.vy = m.vy + 0.14; if m.y > 80 and m.vy > 0 then m.dead = true end
      elseif kd == "bat" then m.y = m.y + math.sin(m.t / 3 + m.ph) * 1.6 + (me.y > m.y and 0.3 or -0.3)
      else m.y = m.y + math.sin(m.t / 15 + m.ph) * 0.3 end
      local K = KIND[kd]
      if K.bad then
        local dx, dy = m.x - me.x, (m.y - me.y) * 1.3
        if me.inv == 0 and dx * dx + dy * dy < (K.r + 6) ^ 2 then
          hearts = hearts - 1; me.inv = 50; sfx("x"); burst(me.x, me.y, 10, BODY)
          if hearts <= 0 then end_ = 0; sfx("o") end
        end
      elseif me.bite > 2 then
        local dx, dy = m.x - bx, m.y - by
        if dx * dx + dy * dy < (K.r + 5) ^ 2 then                   -- a bite: eaten
          m.dead = true; hunger = math.min(100, hunger + K.food); GAME.score = GAME.score + K.pts
          pops[#pops + 1] = { x = m.x, y = m.y, t = 20, s = "+" .. K.pts }
          sfx("c"); burst(m.x, m.y, 6, kd == "fish" and C(160, 200, 240) or C(240, 224, 192))
        end
      end
    end
    if m.dead or m.x < -34 or m.y > 84 then table.remove(mobs, i) end
  end
  GAME.score = GAME.score + (tt % 10 == 0 and 1 or 0)
  if hunger <= 0 then hunger = 0; end_ = 0; sfx("o") end
end

local hillsF, hillsN = {}, {}
for i = 0, 40 do hillsF[i] = 6 + (i * 37 % 11); hillsN[i] = 3 + (i * 53 % 7) end
function GAME.draw()
  local top, low = col(1), col(2)
  for i = 0, 5 do F(0, i * 8, W, 8, rc(lerp3(top, low, i / 5))) end
  local ph = phase()
  if ph > 1.7 and ph < 3.2 then for i = 0, 13 do screen.pixel((i * 47 + fl(dist / 20)) % W, (i * 23) % 34, WHITE) end
    CI(130, 10, 5, C(230, 230, 210))
  else CI(30 + fl(ph * 25) % 120, 10 + fl(math.abs(ph - 1) * 6), 5, C(255, 224, 120)) end
  -- the far hills, then the jungle or the sea, scrolling
  local land, sea = rc(col(3)), rc(col(4))
  local far = rc(lerp3(col(3), low, 0.55))
  local off3, o4 = fl(dist * 0.3) % 20, fl(dist * 0.3) // 20
  F(0, 50, W, 30, far)
  for i = 0, 9 do local h = 6 + hillsF[(i + o4) % 41]; local x = i * 20 - off3; TRI(x - 16, 51, x + 16, 51, x, 50 - h, far) end
  if overSea() then
    F(0, 66, W, 14, sea)
    local wv = fl(dist) % 8
    for x = -8, W, 8 do F(x - wv, 67, 4, 1, WHITE) end
  else
    local off2, o3 = fl(dist * 0.7) % 6, fl(dist * 0.7) // 6
    F(0, 70, W, 10, land)
    for i = 0, 27 do CI(i * 6 - off2, 70 - hillsN[(i + o3) % 41] // 2, 5, land) end
  end
  for _, m in ipairs(mobs) do
    if m.warn and m.warn > 0 then if (m.warn // 5) % 2 == 0 then T("!", W - 8, m.y - 4, C(255, 60, 40)) end
    else mob(m, tt) end
  end
  if not (me.inv > 0 and (tt // 2) % 2 == 0) or end_ then
    ptero(me.x, me.y, me.flap, me.bite > 0, 1, BODY, WING, true)
  end
  if me.dash > 0 then for i = 1, 3 do LN(me.x - 10 - i * 4, me.y - 3 + i * 2, me.x - 16 - i * 4, me.y - 3 + i * 2, WHITE) end end
  for _, b in ipairs(bits) do screen.pixel(fl(b.x), fl(b.y), b.c) end
  for _, p in ipairs(pops) do T(p.s, p.x - 8, p.y - 6, C(255, 230, 80)) end
  -- hunger, hearts, score
  F(2, 2, 42, 5, BLACK); F(3, 3, fl(hunger * 0.4), 3, hunger < 25 and (tt // 4) % 2 == 0 and C(255, 64, 48) or C(255, 208, 0))
  for i = 1, hearts do local hx = 48 + i * 7; CI(hx, 4, 2, C(240, 40, 60)); CI(hx + 3, 4, 2, C(240, 40, 60)); TRI(hx - 2, 5, hx + 5, 5, hx + 1, 8, C(240, 40, 60)) end
  local s = tostring(GAME.score)
  T(s, W - #s * 6 - 2, 1, WHITE)
  if end_ then TC(hunger <= 0 and "TOO HUNGRY TO FLY" or "HIT ONE TOO MANY", 56, WHITE) end
end

function GAME.art(w, h)                                         -- the title, and the screen while it's played on the phone
  local base = h - 22
  screen.fill(0, 0, w, base, rgb(70, 130, 210))
  screen.fill(0, base // 2, w, base - base // 2, rgb(140, 190, 240))
  local leaf = rgb(30, 90, 42)
  for x = 0, w, 9 do screen.circle(x, base + 2, 6 + (x * 3) % 4, leaf, true) end
  local cx, cy = w // 2 - 6, base // 2 + 6
  ptero(cx, cy, 1.2, false, 1.4, BODY, WING, false)
  screen.text("QuasiOS", cx - 22, cy - 22, 1, INK, INK)
end
