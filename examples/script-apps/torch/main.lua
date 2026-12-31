-- Torch: the board's RGB LED (a WS2812, e.g. on the ESP32-S3 DevKit) as a torch.
-- The light runs here, on the board: the page only changes the settings, so it goes on
-- with the phone's screen off or the page closed. Kept in data/torch.json.
--   modes: steady, blink (on / off times), breathe (a slow rise and fall), cycle (a list
--   of colours, each held for a while, with a transition between them)
--   fade: the transition when it turns on or off and when the colour changes
--   timer: off by itself after some minutes (0 = never)
--   profiles: the settings under a name
-- The board's button: short = on / off, long = the next profile.

local S = {                      -- the settings
  on = false, mode = "steady",
  color = { 255, 255, 255 }, bright = 100,
  colors = { { 255, 0, 0 }, { 0, 255, 0 }, { 0, 0, 255 } }, hold = 5, fade = 1,
  blinkOn = 500, blinkOff = 500, breath = 4, timer = 0,
}
local profiles = {}              -- { {name = "...", s = {...}}, ... }
local onAt = 0                   -- when it was turned on (the timer)
local phase, phaseAt = 1, 0      -- blink / cycle: where it is
local lastOut = nil
local curProf = 0                -- the profile last loaded (the long press goes to the next)

local function clamp(v, a, b) v = tonumber(v) or a; if v < a then return a elseif v > b then return b end return v end
local function copy(t) return json.decode(json.encode(t)) end

-- brightness 1-100 to the eye (gamma 2.2), applied to a colour
local function scaled(c, k)
  local g = (clamp(S.bright, 1, 100) / 100) ^ 2.2 * (k or 1)
  local function ch(v) if v <= 0 then return 0 end return math.max(1, math.floor(v * g + 0.5)) end   -- a lit channel stays lit
  return ch(c[1]), ch(c[2]), ch(c[3])
end

local function draw()
  if not screen.present then return end
  screen.clear(screen.BLACK)
  local r, g, b = scaled(S.color)
  local w, h = screen.width, screen.height
  local rad = math.min(w, h) // 3
  if S.on then
    screen.circle(w // 2, h // 2 - 6, rad, screen.rgb(S.color[1], S.color[2], S.color[3]), true)
  else
    screen.circle(w // 2, h // 2 - 6, rad, screen.DIM, false)
  end
  local t = S.on and (S.mode:upper() .. " " .. S.bright .. "%") or "OFF"
  screen.text(t, (w - screen.textwidth(t, 2)) // 2, h - 20, 2, S.on and screen.HI or screen.MID)
end

local function save() files.write("torch.json", json.encode({ s = S, profiles = profiles })) end

local function out(r, g, b, ms)
  local key = r .. "," .. g .. "," .. b
  if key == lastOut and not ms then return end
  lastOut = key
  if ms and ms > 0 then led.fade(r, g, b, ms) else led.set(r, g, b) end
end

-- a new state: from the start of its pattern, with the transition
local function apply()
  phase, phaseAt = 1, time.millis()
  lastOut = nil
  local f = math.floor(clamp(S.fade, 0, 30) * 1000)
  if not S.on then out(0, 0, 0, f) draw() return end
  if S.mode == "cycle" and #S.colors > 0 then
    local r, g, b = scaled(S.colors[1]); out(r, g, b, f)
  else
    local r, g, b = scaled(S.color); out(r, g, b, f)
  end
  draw()
end

function tick(ms)
  if not S.on then return end
  local now = time.millis()
  if S.timer > 0 and now - onAt > S.timer * 60000 then S.on = false apply() save() return end
  local t = now - phaseAt
  if S.mode == "blink" then
    local len = phase == 1 and S.blinkOn or S.blinkOff
    if t >= len then
      phase = 3 - phase; phaseAt = now
      local soft = math.min(200, math.floor(len / 4))     -- a short edge, not a hard switch
      if phase == 1 then local r, g, b = scaled(S.color) out(r, g, b, soft) else out(0, 0, 0, soft) end
    end
  elseif S.mode == "breathe" then
    local p = math.max(1, S.breath) * 1000
    local k = 0.08 + 0.92 * (0.5 - 0.5 * math.cos(2 * math.pi * ((now % p) / p)))
    local r, g, b = scaled(S.color, k)
    out(r, g, b)
  elseif S.mode == "cycle" and #S.colors > 0 then
    if t >= (clamp(S.hold, 0.2, 3600) + clamp(S.fade, 0, 30)) * 1000 then
      phase = phase % #S.colors + 1; phaseAt = now
      local r, g, b = scaled(S.colors[phase])
      out(r, g, b, math.floor(clamp(S.fade, 0, 30) * 1000))
    end
  end
end

-- settings from the page: only the known keys, in range
local function merge(n)
  if type(n) ~= "table" then return end
  if n.on ~= nil then
    local was = S.on
    S.on = n.on and true or false
    if S.on and not was then onAt = time.millis() end
  end
  if n.mode == "steady" or n.mode == "blink" or n.mode == "breathe" or n.mode == "cycle" then S.mode = n.mode end
  local function rgb(c) return { math.floor(clamp(c[1], 0, 255)), math.floor(clamp(c[2], 0, 255)), math.floor(clamp(c[3], 0, 255)) } end
  if type(n.color) == "table" and #n.color == 3 then S.color = rgb(n.color) end
  if type(n.colors) == "table" then
    local l = {}
    for i = 1, math.min(#n.colors, 12) do if type(n.colors[i]) == "table" and #n.colors[i] == 3 then l[#l + 1] = rgb(n.colors[i]) end end
    S.colors = l
  end
  if n.bright then S.bright = math.floor(clamp(n.bright, 1, 100)) end
  if n.hold then S.hold = clamp(n.hold, 0.2, 3600) end
  if n.fade then S.fade = clamp(n.fade, 0, 30) end
  if n.blinkOn then S.blinkOn = math.floor(clamp(n.blinkOn, 50, 10000)) end
  if n.blinkOff then S.blinkOff = math.floor(clamp(n.blinkOff, 50, 10000)) end
  if n.breath then S.breath = clamp(n.breath, 1, 60) end
  if n.timer then S.timer = clamp(n.timer, 0, 600); onAt = time.millis() end
end

local function state()
  local names = {}
  for i, p in ipairs(profiles) do names[i] = p.name end
  return { s = S, profiles = names, led = led.available() }
end

local function findProfile(name)
  for i, p in ipairs(profiles) do if p.name == name then return i end end
end

function start()
  local d = files.exists("torch.json") and json.decode(files.read("torch.json") or "")
  if type(d) == "table" then
    if type(d.s) == "table" then merge(d.s) end
    if type(d.profiles) == "table" then profiles = d.profiles end
  end
  S.on = false                                -- it starts off: the user turns it on
  apply()
  web.on("/state", "read", function() return state() end)
  web.on("/set", "write", function(req)
    local n = json.decode(req.body or "")
    local was = json.encode({ S.on, S.mode, S.color, S.bright, S.colors })
    merge(n)
    -- a change of the light itself: again from the start; the rest (times) as it goes
    if json.encode({ S.on, S.mode, S.color, S.bright, S.colors }) ~= was then apply() else draw() end
    save()
    return state()
  end)
  web.on("/profile", "write", function(req)
    local n = json.decode(req.body or "") or {}
    local name = tostring(n.name or ""):sub(1, 32)
    if name == "" then return 400, "text/plain", "A name, please" end
    local i = findProfile(name)
    if n.op == "save" then
      local s = copy(S); s.on = nil
      if i then profiles[i].s = s
      elseif #profiles >= 20 then return 400, "text/plain", "20 profiles at most: delete one first"
      else profiles[#profiles + 1] = { name = name, s = s } end
    elseif n.op == "load" then
      if not i then return 404, "text/plain", "No such profile" end
      merge(profiles[i].s); S.on = true; onAt = time.millis(); curProf = i; apply()
    elseif n.op == "delete" then
      if i then table.remove(profiles, i); if curProf >= i then curProf = math.max(0, curProf - 1) end end
    end
    save()
    return state()
  end)
  if not led.available() then log("this board has no RGB LED") end
end

function button(ev)
  if ev == "short" then
    S.on = not S.on
    if S.on then onAt = time.millis() end
    apply() save()
  elseif ev == "long" and #profiles > 0 then
    curProf = curProf % #profiles + 1
    merge(profiles[curProf].s); S.on = true; onAt = time.millis(); apply() save()
  end
end

function redraw() draw() end

function stop() save() end
