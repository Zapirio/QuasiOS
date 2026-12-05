-- Dino Dash: a little brontosaurus runs on the board's screen and jumps over rocks;
-- the JUMP button is on the phone (the board's button jumps too). It starts slow and
-- speeds up gently. The best score is kept in data/best.txt.
-- With no screen on the board the game runs in the page instead (the same dinosaur,
-- rocks and speeds, on a canvas) and the board keeps the best score.
-- Drawn into a picture in RAM (screen.frame) so the moving picture doesn't flicker.

local READY, PLAY, OVER = 0, 1, 2
local st = READY
local W, H = screen.width, screen.height
local K = H >= 150 and 2 or 1
local hasFrame = false
local frameAt, overAt, jumpAskedAt = 0, 0, 0
local score, best = 0, 0
local SPEED0, SPEEDMAX, GRAV, JUMPV = 1.8, 3.6, 0.36, 5.3
local speed, dy, vy, groundOff, hillOff = SPEED0, 0, 0, 0, 0
local rocks = { { x = 0, kind = 0 }, { x = 0, kind = 0 }, { x = 0, kind = 0 } }   -- kind: 0 small, 1 tall, 2 double
local RW, RH = { [0] = 9, 7, 19 }, { [0] = 6, 11, 6 }

-- 16x10 body + 2 rows of legs: "#" body, "." eye
local BODY = table.concat({
  "            ### ",
  "           #####",
  "           #.###",
  "           ##   ",
  "          ###   ",
  "    #########   ",
  "  ############  ",
  " #############  ",
  "##   #########  ",
  "#     #######   ",
})
local LEGS = {
  [0] = "      ##   ##         #     #   ",
  "       ## ##            # #     ",
  "      ##  ##         #      #   ",   -- in the air
}

local function groundY() return H - 10 * K end
local function dinoX() return 12 * K end

local function saveBest() files.write("best.txt", tostring(best)) end

local function farthest() local f = 0 for _, r in ipairs(rocks) do f = math.max(f, r.x) end return f end
local function placeRock(r)
  -- gap: longer than a jump at the current speed, plus some luck
  local air = 2 * JUMPV / GRAV                      -- frames in the air
  local minGap = speed * air * K + 40 * K
  r.x = math.max(W + 10, farthest() + minGap + math.random(0, 89) * K)
  r.kind = score < 150 and math.random(0, 1) or math.random(0, 2)
end

local function reset()
  score, speed, dy, vy = 0, SPEED0, 0, 0
  for _, r in ipairs(rocks) do r.x = 0 end
  for _, r in ipairs(rocks) do placeRock(r) end
end

local function jump()
  local now = time.millis()
  if st == READY then reset() st = PLAY return end
  if st == OVER then if now - overAt > 700 then reset() st = PLAY end return end
  if dy <= 0.01 then vy = JUMPV * K else jumpAskedAt = now end   -- just before landing: jump on landing
end

local function step()
  if st ~= PLAY then return end
  dy = dy + vy
  vy = vy - GRAV * K
  if dy <= 0 then
    dy, vy = 0, 0
    if jumpAskedAt > 0 and time.millis() - jumpAskedAt < 150 then vy = JUMPV * K end
    jumpAskedAt = 0
  end
  for _, r in ipairs(rocks) do r.x = r.x - speed * K if r.x < -25 * K then placeRock(r) end end
  groundOff = (groundOff + speed * K) % (20 * K)
  hillOff = (hillOff + speed * 0.25 * K) % (90 * K)
  score = score + 1
  speed = math.min(SPEEDMAX, SPEED0 + score / 900)
  -- collision: the body box against each rock (a little forgiving)
  local g = groundY()
  local bx0, bx1 = dinoX() + 2 * K, dinoX() + 14 * K
  local by1 = g - math.floor(dy)
  local by0 = by1 - 10 * K
  for _, r in ipairs(rocks) do
    local rx = math.floor(r.x)
    local rx0, rx1, ry0 = rx + K, rx + (RW[r.kind] - 1) * K, g - RH[r.kind] * K
    if bx1 > rx0 and bx0 < rx1 and by1 > ry0 + K and by0 < g then
      st = OVER
      overAt = time.millis()
      if score // 3 > best then best = score // 3 saveBest() end
    end
  end
end

local function drawRock(x, kind)
  local g = groundY()
  local function one(x0, w, h)
    screen.fill(x0, g - h * K, w * K, h * K + 1, screen.FG)
    screen.fill(x0 + K, g - h * K + K, (w - 3) * K, 1, screen.HI)            -- light on top
    screen.fill(x0 + (w - 3) * K, g - (h - 2) * K, K, (h - 3) * K, screen.MID)
  end
  if kind == 0 then one(x, 9, 6) elseif kind == 1 then one(x, 7, 11) else one(x, 9, 6) one(x + 10 * K, 9, 5) end
end

local PAL_BODY, PAL_LEGS
local function draw()
  if not hasFrame or not screen.on() then return end
  local g = groundY()
  screen.clear(screen.BLACK)
  -- far away: volcanoes (slow), with a puff of smoke
  local puff = (time.millis() // 300) % 4
  local x = -math.floor(hillOff)
  while x < W + 90 * K do
    screen.tri(x, g, x + 30 * K, g - 26 * K, x + 60 * K, g, screen.DIM)
    screen.fill(x + 26 * K, g - 27 * K, 9 * K, 2 * K, screen.BLACK)          -- crater
    screen.circle(x + 31 * K + puff * K, g - (30 + puff * 3) * K, (2 + puff // 2) * K, screen.DIM, true)
    x = x + 90 * K
  end
  -- ground
  screen.fill(0, g, W, 1, screen.MID)
  x = -math.floor(groundOff)
  while x < W do
    screen.fill(x + 4 * K, g + 3 * K, 1, 1, screen.DIM)
    screen.fill(x + 12 * K, g + 6 * K, 3 * K, 1, screen.DIM)
    x = x + 20 * K
  end
  for _, r in ipairs(rocks) do if r.x < W then drawRock(math.floor(r.x), r.kind) end end
  -- the runner
  local y = g - 12 * K - math.floor(dy) + 1
  local legs = dy > 0 and 2 or (st == PLAY and (score // 5) % 2 or 0)
  screen.sprite(BODY, 16, dinoX(), y, PAL_BODY, K)
  screen.sprite(LEGS[legs], 16, dinoX(), y + 10 * K, PAL_LEGS, K)
  -- score
  local sc = string.format("HI %05d  %05d", best, score // 3)
  screen.text(sc, W - screen.textwidth(sc, K) - 2, 2, K, screen.MID, screen.MID)
  if st ~= PLAY then
    local a = st == READY and "DINO DASH" or "GAME OVER"
    local b = st == READY and "tap JUMP on the phone" or "JUMP = play again"
    local s2 = 2 * K
    screen.text(a, (W - screen.textwidth(a, s2)) // 2, 14 * K, s2, screen.HI, screen.HI)
    screen.text(b, (W - screen.textwidth(b, K)) // 2, 33 * K, K, screen.FG, screen.FG)
  end
  screen.show()
end

local function colors()
  PAL_BODY = { ["#"] = screen.HI, ["."] = screen.BLACK }
  PAL_LEGS = { ["#"] = screen.HI }
end

function start()
  collectgarbage("incremental", 110, 400)   -- collect early and in small steps: a game makes garbage every frame
  best = math.tointeger(tonumber(files.read("best.txt") or "0")) or 0
  colors()
  reset()
  if screen.present then hasFrame = screen.frame(true) end
  if screen.present and not hasFrame then log("no memory for the frame: the game runs in the page") end
  web.on("/jump", "read", function() jump() return "" end)
  web.on("/game", "read", function()
    return { st = st, sc = score // 3, best = best, scr = hasFrame and 1 or 0 }
  end)
  web.on("/best", "read", function(req)      -- played in the page (no screen on the board): its best score
    local s = math.tointeger(tonumber(req.args.s or "")) or 0
    if s > best and s < 10000000 then best = s saveBest() end
    return ""
  end)
  draw()
end

function tick()
  if not hasFrame then return end           -- the game runs in the page
  local ms = time.millis()
  if ms - frameAt < 33 then return end      -- 30 frames a second, fixed steps
  frameAt = (ms - frameAt > 100) and ms or frameAt + 33
  step()
  draw()
end

function button(ev) if ev == "short" then jump() end end
function redraw() colors() draw() end
function stop() screen.frame(false) end
