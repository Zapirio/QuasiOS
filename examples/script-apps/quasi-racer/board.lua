-- Quasi Racer on the QuasiPC's screen (160x80; main.lua runs it, the phone is the joypad).
-- The road in pseudo-3D, one screen row at a time. Choose the car (faster at the top, takes
-- the knocks) or the bike (quicker off the line, turns tighter, falls when it hits something).
-- A or up: gas, B or down: brake. Reach the checkpoint and the finish before the time runs out.
GAME = { title = "QUASI RACER", colour = { 255, 160, 40 } }
local rnd, abs = math.random, math.abs
local C = rgb
local function clamp(v, a, b) return v < a and a or v > b and b or v end
local HZ, ROWS, ZK, RWS = 30, 50, 60, 76        -- horizon, road rows, distance of row d = ZK / d (segments), road half-width at the bottom
local STAGE_LEN, CHECK_AT, RUMBLE = 2600, 1300, 3
local PAL = {
  { name = "SUNSET COAST", sky = { C(28, 11, 60), C(74, 20, 88), C(140, 31, 94), C(214, 54, 90), C(255, 106, 61), C(255, 162, 74) }, sun = C(255, 210, 90),
    far = C(90, 26, 80), grass = { C(42, 122, 58), C(37, 112, 58) }, road = { C(85, 80, 90), C(77, 72, 82) }, rumble = { C(232, 232, 232), C(208, 38, 42) }, lane = C(238, 238, 238),
    prop = { C(40, 90, 40), C(120, 80, 40) } },
  { name = "NEON CITY", sky = { C(2, 2, 8), C(6, 6, 26), C(12, 10, 44), C(24, 16, 62), C(42, 20, 80), C(60, 22, 96) },
    far = C(18, 12, 40), grass = { C(22, 22, 28), C(18, 18, 24) }, road = { C(44, 44, 54), C(40, 40, 48) }, rumble = { C(255, 42, 154), C(32, 224, 255) }, lane = C(255, 216, 74),
    prop = { C(90, 90, 110), C(255, 230, 120) } },
  { name = "DESERT DAWN", sky = { C(58, 106, 176), C(92, 138, 196), C(140, 176, 212), C(200, 200, 192), C(240, 200, 144), C(255, 176, 112) }, sun = C(255, 240, 176),
    far = C(176, 104, 74), grass = { C(226, 180, 106), C(214, 168, 96) }, road = { C(106, 90, 82), C(98, 84, 76) }, rumble = { C(255, 255, 255), C(58, 58, 58) }, lane = C(255, 255, 255),
    prop = { C(60, 140, 70), C(140, 110, 80) } },
}
local CARS = { C(216, 48, 48), C(46, 106, 224), C(240, 192, 32), C(48, 176, 80), C(230, 230, 230), C(160, 64, 208), C(255, 122, 32) }
local VEH = { car = { max = 62, acc = 13, steer = 2.1, offMax = 18, w = 0.28, crash = 0.35 },
              bike = { max = 58, acc = 19, steer = 2.7, offMax = 15, w = 0.13, crash = 0 } }

local secs, P, stage, cars, seed                                 -- the track: sections {from, enter, hold, leave, curve}
local function rand() seed = (seed * 16807) % 2147483647; return seed / 2147483647 end
local function build(s)
  stage, P, seed, secs = s, PAL[s % #PAL + 1], 1234 + s * 77, {}
  local at = 60
  local function add(e, h, l, c) secs[#secs + 1] = { at, e, h, l, c }; at = at + e + h + l end
  while at < STAGE_LEN + 120 do
    local k, side = rand(), rand() < 0.5 and -1 or 1
    if k < 0.25 then add(20, 40 + fl(rand() * 60), 20, 0)
    elseif k < 0.7 then add(25, 30 + fl(rand() * 70), 25, side * (2 + rand() * 4))
    elseif k < 0.85 then add(20, 30, 20, side * 3); add(20, 30, 20, -side * 3)
    else add(30, 40, 30, side * 1.5) end
  end
  cars = {}
  for _ = 1, 24 + s * 5 do
    cars[#cars + 1] = { z = 40 + rand() * (STAGE_LEN - 60), off = ({ -0.66, 0, 0.66 })[fl(rand() * 3) + 1] + (rand() - 0.5) * 0.2,
      speed = 16 + rand() * 18 + s * 3, col = CARS[fl(rand() * #CARS) + 1], bike = rand() < 0.2, rel = 0 }
  end
end
local cur = 1
local function curve(z)                                          -- the curve at segment z
  z = z % (STAGE_LEN + 120)
  if z < 60 then return 0 end
  if cur > #secs or z < secs[cur][1] then cur = 1 end
  while cur < #secs and z >= secs[cur + 1][1] do cur = cur + 1 end
  local s = secs[cur]
  local k = z - s[1]
  if k < s[2] then local q = k / s[2]; return s[5] * q * q end
  k = k - s[2]
  if k < s[3] then return s[5] end
  k = k - s[3]
  if k < s[4] then return s[5] * (0.5 + 0.5 * math.cos(k / s[4] * math.pi)) end
  return 0
end

local veh, V = "car", VEH.car
local pos, px, speed, time, state, tS, shake, fall, banner, bannerT, checked, steerVis, bgX
function GAME.reset()
  build(0); pos, px, speed, time, state, tS, shake, fall, banner, bannerT, checked, steerVis, bgX = 0, 0, 0, 50, "choose", 0, 0, 0, nil, 0, false, 0, 0
end
local function crash(hard)
  shake = 9; sfx("x")
  if veh == "bike" or hard then fall = veh == "bike" and 35 or 15; speed = speed * V.crash else speed = speed * 0.5 end
end
local function prop(i)                                           -- what stands by the road at segment i: side offset, kind (nil: nothing)
  if i % 4 ~= 0 then return nil end
  local h = (i * 7919 + 13) % 1000
  if h < 350 then return nil end
  return (h % 2 == 0 and -1 or 1) * (1.35 + (h % 7) / 10), h % 3
end

function GAME.step()
  tS = tS + 1
  if bannerT > 0 then bannerT = bannerT - 1 end
  if shake > 0 then shake = shake - 1 end
  if state == "choose" then
    if hit("left") or hit("right") then veh = veh == "car" and "bike" or "car"; sfx("b") end
    if hit("a") then V = VEH[veh]; state, tS = "count", 0; sfx("b") end
    pos = pos + 0.2
    return
  end
  local dt, sp = 1 / 30, speed / V.max
  if state == "count" then
    if tS % 30 == 1 and tS < 90 then sfx("b") end
    if tS == 90 then state, banner, bannerT = "race", "GO!", 25; sfx("g") end
  end
  local racing = state == "race"
  local gas = racing and (key("a") or key("up"))
  local brake = key("b") or key("down")
  local st = 0
  if racing and fall <= 0 then if key("left") then st = -1 end; if key("right") then st = 1 end end
  local c = curve(pos + 1)
  local dx = dt * V.steer * math.max(sp, 0.15)
  px = px + st * dx - dx * sp * c * 0.32
  steerVis = steerVis + (st - steerVis) * 0.3
  if fall > 0 then fall = fall - 1; speed = math.max(0, speed - 60 * dt); if fall == 0 then px = clamp(px, -0.8, 0.8) end
  elseif gas then speed = speed + V.acc * dt * (1 - sp * 0.55)
  elseif brake then speed = speed - V.max * dt
  else speed = speed - V.max * dt / 5 end
  if abs(px) > 1 and speed > V.offMax then speed = speed - V.max * dt * 1.2 end            -- off the road
  if abs(px) > 1 and fall <= 0 then                                                        -- what stands by the road stops you
    local off = prop(fl(pos + 1))
    if off and abs(px - off) < 0.25 + V.w then crash(true); px = off > 0 and off - 0.6 or off + 0.6 end
  end
  for _, k in ipairs(cars) do                                                              -- traffic
    k.z = k.z + k.speed * dt
    if k.z >= STAGE_LEN then k.z = k.z - (STAGE_LEN - 40) end
    local rel = k.z - (pos + 1)
    if fall <= 0 and rel > -0.3 and rel < 0.6 and speed > k.speed and abs(px - k.off) < ((k.bike and 0.13 or 0.28) + V.w) / 2 + 0.05 then
      crash(false); speed = k.speed * 0.6; pos = k.z - 1.7; rel = k.z - (pos + 1)
    end
    if k.rel > 0 and rel <= 0 and rel > -5 and racing then GAME.score = GAME.score + 300; sfx("c") end
    k.rel = rel
  end
  px = clamp(px, -2.6, 2.6)
  speed = clamp(speed, 0, V.max)
  pos = pos + speed * dt
  bgX = bgX + c * sp * 0.6
  if racing then
    GAME.score = GAME.score + fl(speed * dt * 4 + 0.5)
    time = time - dt
    if not checked and pos + 1 >= CHECK_AT then checked = true; time = time + 30; banner, bannerT = "CHECKPOINT +30", 45; sfx("p") end
    if pos + 1 >= STAGE_LEN then
      GAME.score = GAME.score + 5000 + fl(time) * 100; sfx("p")
      build(stage + 1); pos, checked, time = 0, false, time + 35
      banner, bannerT = "STAGE " .. (stage + 1) .. " " .. P.name, 75
    end
    if time <= 0 then time, state, tS = 0, "over", 0; sfx("o") end
  end
  if state == "over" and tS > 60 then GAME.over = true end
  HUM = fl((veh == "car" and 55 or 75) + sp * (veh == "car" and 170 or 230))
end

-- ------------------------------------------------------------------ drawing
local cxs, hws = {}, {}
local function vehicle(x, y, s, col, bike, lean, me)             -- from behind; s = size (1 at the bottom of the screen)
  if bike then
    local w = math.max(2, 6 * s)
    F(x - w / 2, y - 7 * s, w, 7 * s, BLACK)                     -- the wheel and the rider
    F(x - w * 0.8 + lean * 2 * s, y - 15 * s, w * 1.6, 8 * s, col)
    CI(x + lean * 3 * s, y - 17 * s, 3 * s, me and WHITE or C(40, 40, 40))
    if s > 0.5 then F(x - 1, y - 6 * s, 2, 2, C(255, 40, 40)) end
  else
    local w = 28 * s
    F(x - w / 2, y - 9 * s, w, 7 * s, col)                       -- the body
    F(x - w * 0.35, y - 14 * s, w * 0.7, 5 * s, col)             -- the roof
    if s > 0.3 then F(x - w * 0.28, y - 13 * s, w * 0.56, 3 * s, C(90, 120, 160)) end
    F(x - w / 2 + 1, y - 3 * s, 6 * s, 3 * s, BLACK); F(x + w / 2 - 6 * s - 1, y - 3 * s, 6 * s, 3 * s, BLACK)
    if s > 0.3 then F(x - w / 2 + 1, y - 7 * s, 4 * s, 2 * s, C(255, 60, 40)); F(x + w / 2 - 4 * s - 1, y - 7 * s, 4 * s, 2 * s, C(255, 60, 40)) end
  end
end
local function propDraw(x, y, s, kind, side)
  if s < 0.06 then return end
  local p = P.prop
  if P.name == "NEON CITY" then                                  -- street lamps
    F(x, y - 30 * s, math.max(1, 2 * s), 30 * s, p[1]); F(x - side * 6 * s, y - 30 * s, 6 * s + 1, math.max(1, 2 * s), p[1]); F(x - side * 6 * s, y - 28 * s, 3 * s + 1, math.max(1, 2 * s), p[2])
  elseif P.name == "DESERT DAWN" then                            -- cactus, rock
    if kind == 0 then F(x - 4 * s, y - 8 * s, 10 * s, 8 * s, p[2])
    else F(x - 2 * s, y - 22 * s, 4 * s + 1, 22 * s, p[1]); F(x - 7 * s, y - 15 * s, 3 * s + 1, 8 * s, p[1]); F(x + 4 * s, y - 18 * s, 3 * s + 1, 8 * s, p[1]) end
  else                                                           -- palms
    F(x - s, y - 30 * s, math.max(1, 3 * s), 30 * s, p[2])
    TRI(x - 12 * s, y - 26 * s, x + s, y - 32 * s, x - 2 * s, y - 28 * s, p[1]); TRI(x + 13 * s, y - 26 * s, x + s, y - 32 * s, x + 2 * s, y - 28 * s, p[1])
    TRI(x - 8 * s, y - 22 * s, x, y - 32 * s, x + 8 * s, y - 22 * s, p[1])
  end
end
function GAME.draw()
  local sx = shake > 0 and rnd(-2, 2) or 0
  for i = 1, 6 do F(0, (i - 1) * 5, W, 5, P.sky[i]) end
  if P.sun then CI(80 - fl(bgX * 4) % 220 + 110, 22, 9, P.sun) end
  local o = fl(bgX * 8)
  for i = -1, 9 do                                               -- the far hills (or the skyline), sliding with the curves
    local x = i * 20 - o % 20
    local h = 4 + ((i + o // 20) * 7 % 5) * 2
    if P.name == "NEON CITY" then F(x, HZ - h - 4, 16, h + 4, P.far); if (i + o // 20) % 2 == 0 then screen.pixel(fl(x + 4), HZ - h, C(255, 208, 96)) end
    else TRI(x - 14, HZ, x + 14, HZ, x + 2, HZ - h - 3, P.far) end
  end
  -- the road: first where it goes (from the bottom row up), then the grass in bands, then the road row by row
  local sf, x, dx, zPrev = screen.fill, 0, 0, ZK / ROWS
  local stripes = {}
  for d = ROWS, 1, -1 do
    local z = ZK / d
    local c = curve(pos + z)
    dx = dx + c * 0.008 * (z - zPrev); x = x + dx * (z - zPrev); zPrev = z
    local hw = RWS * d / ROWS
    cxs[d], hws[d], stripes[d] = 80 + sx + (x - px) * hw, hw, fl((pos + z) / RUMBLE) % 2 + 1
  end
  local top = 1
  for d = 2, ROWS + 1 do
    if d > ROWS or stripes[d] ~= stripes[top] then sf(0, HZ + top - 1, W, d - top, P.grass[stripes[top]]); top = d end
  end
  for d = 1, ROWS do
    local cx, hw, stripe, y = cxs[d], hws[d], stripes[d], HZ + d - 1
    local rw, l, r = hw // 7 + 1, (cx - hw) // 1, (cx + hw) // 1
    sf(l - rw, y, r - l + rw * 2, 1, P.rumble[stripe]); sf(l, y, r - l, 1, P.road[stripe])
    if stripe == 2 and d > 3 then local lw, k = hw // 30 + 1, hw / 3; sf((cx - k) // 1, y, lw, 1, P.lane); sf((cx + k) // 1, y, lw, 1, P.lane) end
  end
  -- what stands by the road and the traffic, the farthest first
  local function rowOf(z) local d = fl(ZK / z + 0.5); if d < 1 or d > ROWS then return nil end; return d end
  local at = {}
  for _, k in ipairs(cars) do local i = fl(k.z); if i > pos + 1 and i < pos + ZK then at[i] = at[i] or {}; table.insert(at[i], k) end end
  for i = fl(pos + ZK - 1), fl(pos + 2), -1 do
    local off, kind = prop(i)
    local d = off and rowOf(i - pos)
    if d then propDraw(cxs[d] + off * hws[d], HZ + d, hws[d] / RWS, kind, off > 0 and 1 or -1) end
    for _, k in ipairs(at[i] or {}) do
      local dc = rowOf(k.z - pos)
      if dc and k.z - pos > 1.3 then vehicle(cxs[dc] + k.off * hws[dc], HZ + dc, hws[dc] / RWS, k.col, k.bike, 0) end
    end
  end
  -- the player
  local lean = fall > 0 and (fall // 3 % 2 == 0 and 2 or -2) or steerVis
  vehicle(80 + sx + steerVis * 2, 79, 1, veh == "car" and C(220, 40, 40) or C(240, 200, 40), veh == "bike", lean, true)
  if veh == "car" and fall > 0 and (tS // 2) % 2 == 0 then CI(80 + rnd(-6, 6), 66, 4, C(140, 140, 140)) end
  -- time, score, speed
  if state == "choose" then
    F(0, 10, W, 26, BLACK)
    TC("CHOOSE", 12, screen.DIM)
    T("CAR", 44, 22, veh == "car" and C(255, 208, 0) or screen.DIM, 1); T("BIKE", 96, 22, veh == "bike" and C(255, 208, 0) or screen.DIM, 1)
    if (tS // 8) % 2 == 0 then T(">", veh == "car" and 36 or 88, 22, C(255, 208, 0)) end
    return
  end
  local tm = tostring(math.max(0, math.ceil(time)))
  T(tm, (W - #tm * 12) // 2, 1, time < 10 and (tS // 4) % 2 == 0 and C(255, 60, 40) or C(255, 208, 0), 2)
  T(tostring(GAME.score), 2, 1, WHITE)
  local kmh = tostring(fl(speed / V.max * (veh == "car" and 290 or 270)))
  T(kmh, W - 2 - #kmh * 6 - 18, 1, WHITE); T("KM", W - 14, 1, screen.DIM)
  local togo = fl(math.max(0, (checked and STAGE_LEN or CHECK_AT) - pos) / 10)
  F(W - 30, 10, 28, 2, BLACK); F(W - 30, 10, 28 - math.min(28, togo * 28 // 130), 2, C(60, 200, 255))
  if state == "count" then local n = 3 - tS // 30; if n > 0 then TC(tostring(n), 30, WHITE, 3) end end
  if bannerT > 0 and banner then F(0, 34, W, 11, BLACK); TC(banner, 36, C(255, 208, 0)) end
  if state == "over" then F(0, 30, W, 14, BLACK); TC("TIME OVER", 32, C(255, 60, 40), 2) end
end

function GAME.art(w, h)                                         -- the title, and the screen while it's played on the phone
  local bands = { { 40, 12, 70 }, { 120, 30, 90 }, { 210, 60, 90 }, { 255, 120, 60 }, { 255, 170, 80 } }
  local hz = h // 2 + 4
  for i, c in ipairs(bands) do screen.fill(0, (i - 1) * hz // #bands, w, hz // #bands + 1, rgb(c[1], c[2], c[3])) end
  screen.circle(w // 2, hz - 2, 12, rgb(255, 214, 90), true)
  screen.fill(0, hz, w, h - hz, rgb(40, 120, 60))
  for y = hz, h - 1 do                                          -- the road, wider as it comes closer
    local k = (y - hz) / (h - hz)
    local half = fl(4 + k * w * 0.45)
    screen.fill(w // 2 - half, y, half * 2, 1, rgb(80, 76, 86))
    if (y // 3) % 2 == 0 then screen.fill(w // 2 - half - 2, y, 3, 1, rgb(220, 40, 40)); screen.fill(w // 2 + half - 1, y, 3, 1, rgb(220, 40, 40)) end
  end
  vehicle(w // 2, h - 22, 1, rgb(220, 40, 40), false, 0, true)
end
