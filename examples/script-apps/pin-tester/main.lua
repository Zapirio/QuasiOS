-- Pin Tester: a bench tool for whoever builds an app that drives hardware.
-- From the phone, every free pin of the board can be:
--   an input (plain, pull-up, pull-down): its level, how many times it changed,
--     when it changed last (buttons, switches, sensors with a digital output);
--   an output: 0 / 1, a pulse of N ms (a relay, a reset line), blinking;
--   PWM: duty and frequency (an LED's brightness, a motor, a buzzer);
--   an analog input (the pins with an ADC): millivolts, min and max.
-- "Find a wire": every pin not in use gets a pull-up; touch a wire to GND and the
-- pin it goes to lights up, on the phone and on the board's screen.
-- I2C: find the devices on two pins, read and write their registers.
-- The board's screen shows the map of the pins, live.
-- When the app closes, QuasiOS puts every pin back to a plain input.
-- docs/APP_DEVELOPMENT.txt, sections 9 and 12.

local P = {}          -- pin -> its state (see fresh())
local LIST = {}       -- the free pins, in order
local bus = nil       -- {sda, scl, khz, found = {addresses}}
local finding, found, foundAt = false, nil, 0
local dirty, drawn, drawAt = true, {}, 0
local adcAt = 0

local function now() return time.millis() end
local function fresh(p, adc)
  return { pin = p, adc = adc, mode = "", val = -1, edges = 0, last = 0,
           duty = 50, freq = 1000, period = 500, nextAt = 0, pulseEnd = 0,
           mv = -1, mvmin = -1, mvmax = -1 }
end

-- ---------------------------------------------------------------- setting a pin
local function release(s)
  if s.mode == "pwm" then pins.pwm(s.pin) end
  if s.mode ~= "" then pins.mode(s.pin, "in") end
  if s.mode == "i2c" then bus = nil end
  s.mode, s.val, s.pulseEnd, s.mv, s.mvmin, s.mvmax = "", -1, 0, -1, -1, -1
end

local function freeBus(s)       -- a pin of the I2C bus taken for something else: the bus is gone
  if bus and (s.pin == bus.sda or s.pin == bus.scl) then
    for _, q in ipairs({ bus.sda, bus.scl }) do P[q].mode = ""; pins.mode(q, "in") end
    bus = nil
  end
end

local function setMode(s, m, a)
  freeBus(s)
  if s.mode == "pwm" and m ~= "pwm" then pins.pwm(s.pin) end
  if m == "" then release(s)
  elseif m == "in" or m == "pullup" or m == "pulldown" then
    pins.mode(s.pin, m); s.val = pins.read(s.pin)
  elseif m == "out" or m == "blink" then
    pins.mode(s.pin, "out")
    s.val = (a.v == "1") and 1 or 0
    if m == "blink" then s.period = math.floor(math.max(20, math.min(60000, tonumber(a.period) or s.period))); s.nextAt = now() + s.period // 2 end
    pins.write(s.pin, s.val)
  elseif m == "pwm" then
    s.duty = math.floor(math.max(0, math.min(100, tonumber(a.duty) or s.duty)))
    s.freq = math.floor(math.max(1, math.min(40000, tonumber(a.freq) or s.freq)))
    pins.pwm(s.pin, (s.duty * 255 + 50) // 100, s.freq)
  elseif m == "adc" then
    if not s.adc then error("GPIO" .. s.pin .. " has no analog input") end
    s.mv = pins.adc(s.pin); s.mvmin, s.mvmax = s.mv, s.mv
  else error("unknown mode " .. tostring(m)) end
  if s.mode ~= m then s.edges, s.last = 0, now() end
  s.mode = m
  dirty = true
end

local function stopFinding()
  if not finding then return end
  finding = false
  for _, p in ipairs(LIST) do local s = P[p]; if s.mode == "find" then pins.mode(p, "in"); s.mode, s.val = "", -1 end end
  dirty = true
end

-- ---------------------------------------------------------------- the board's screen
-- A grid with one cell per pin: its number, its mode, its value. Only the cells
-- that changed are drawn again.
local C = {}
local function colours()
  C.bg = screen.BLACK; C.fg = screen.FG; C.dim = screen.DIM; C.hi = screen.HI
  C.on = screen.rgb(40, 200, 90); C.off = screen.rgb(30, 40, 50)
  C.pwm = screen.rgb(255, 170, 30); C.adc = screen.rgb(60, 150, 255)
  C.i2c = screen.rgb(200, 110, 255); C.find = screen.rgb(255, 60, 60)
end
local ABBR = { [""] = "--", ["in"] = "IN", pullup = "PU", pulldown = "PD", out = "OUT",
               blink = "BLK", pwm = "PWM", adc = "ADC", i2c = "I2C", find = "?" }

local function cell(s)          -- what a cell shows: mode, value, colours
  local m, v, bg, fg = ABBR[s.mode] or "?", "", C.bg, C.fg
  if s.mode == "" then fg = C.dim
  elseif s.mode == "pwm" then v = s.duty .. "%"; bg = C.pwm; fg = C.bg
  elseif s.mode == "adc" then v = string.format("%.2f", s.mv / 1000); bg = C.adc; fg = C.bg
  elseif s.mode == "i2c" then v = (bus and s.pin == bus.sda) and "SDA" or "SCL"; bg = C.i2c; fg = C.bg
  elseif s.mode == "find" then
    if found == s.pin and now() - foundAt < 3000 then v = "GND"; bg = C.find; fg = C.bg else v = "" ; fg = C.dim end
  else v = tostring(s.val); if s.val == 1 then bg = C.on; fg = C.bg else bg = C.off end end
  return m, v, bg, fg
end

local function layout()
  local n, w, h = #LIST, screen.width, screen.height
  local cols = math.max(1, math.min(n, math.ceil(math.sqrt(n * w / (h - 11)))))
  local rows = math.ceil(n / cols)
  return cols, w // cols, (h - 11) // rows
end

local function draw(all)
  if not screen.on() then return end
  if all then
    screen.clear(C.bg)
    screen.text("PIN TESTER", 1, 1, 1, C.hi)
    drawn = {}
  end
  local cols, cw, ch = layout()
  for i, p in ipairs(LIST) do
    local s = P[p]
    local m, v, bg, fg = cell(s)
    local key = m .. "|" .. v .. "|" .. bg
    if drawn[p] ~= key then
      drawn[p] = key
      local x, y = ((i - 1) % cols) * cw, 11 + ((i - 1) // cols) * ch
      screen.fill(x + 1, y + 1, cw - 2, ch - 2, bg)
      screen.rect(x, y, cw, ch, (found == p and finding) and C.find or C.dim)
      local tx = function(t, ty, c) screen.text(t, x + (cw - screen.textwidth(t)) // 2, y + ty, 1, c, bg) end
      local gap = math.max(1, (ch - 24) // 4)
      tx(tostring(p), gap, (s.mode == "" and C.dim) or (bg == C.bg and C.hi or fg))
      tx(m, gap * 2 + 8, fg)
      if v ~= "" then tx(v, gap * 3 + 16, fg) end
    end
  end
  local msg = finding and (found and "GND: GPIO " .. found or "FIND: TOUCH GND") or (bus and ("I2C: " .. #bus.found .. " FOUND") or "")
  if drawn.msg ~= msg then
    drawn.msg = msg
    screen.fill(64, 0, screen.width - 64, 10, C.bg)
    screen.text(msg, screen.width - screen.textwidth(msg) - 1, 1, 1, finding and C.find or C.fg)
  end
end

-- ---------------------------------------------------------------- the phone
local function state()
  local out, t = {}, now()
  for _, p in ipairs(LIST) do
    local s = P[p]
    out[#out + 1] = { pin = p, adc = s.adc, mode = s.mode, val = s.val, edges = s.edges,
                      ago = s.last > 0 and (t - s.last) or -1, duty = s.duty, freq = s.freq, period = s.period,
                      mv = s.mv, mvmin = s.mvmin, mvmax = s.mvmax, pulsing = s.pulseEnd > 0 }
  end
  return { pins = out, i2c = bus, finding = finding, found = found or -1, foundAgo = found and (t - foundAt) or -1 }
end

local function pin(req)
  local s = P[tonumber(req.args.pin) or -1]
  if not s then error("not a free pin: " .. tostring(req.args.pin)) end
  return s
end

local function route(path, fn)   -- errors go back to the phone as a message, the app goes on
  web.on(path, "write", function(req)
    local ok, r = pcall(fn, req)
    if not ok then return 400, "text/plain", (tostring(r):gsub("^[^:]*:%d+: ", "")) end
    return r or state()
  end)
end

local function hex(s) local t = {}; for i = 1, #s do t[i] = string.format("%02X", s:byte(i)) end; return table.concat(t, " ") end
local function unhex(h)
  h = (h or ""):gsub("0[xX]", ""):gsub("[%s,]", "")
  if #h % 2 == 1 or h:find("[^%x]") then error("bytes in hex, e.g. 0A FF 3C") end
  return (h:gsub("%x%x", function(b) return string.char(tonumber(b, 16)) end))
end
local function addr(req)
  local a = tonumber(((req.args.addr or ""):gsub("^0[xX]", "")), 16)
  if not a or a < 1 or a > 126 then error("the address in hex, e.g. 3C") end
  return a
end
local function needBus() if not bus then error("start the I2C bus first (Find devices)") end end

function start()
  colours()
  LIST = pins.list()
  for _, p in ipairs(LIST) do
    local adc = pcall(pins.adc, p)          -- only to know if it has an ADC: the pin goes back to an input
    if adc then pins.mode(p, "in") end
    P[p] = fresh(p, adc)
  end

  web.on("/pins", "read", function() return state() end)
  route("/set", function(req) stopFinding(); setMode(pin(req), req.args.mode or "", req.args) end)
  route("/toggle", function(req)
    local s = pin(req)
    if s.mode ~= "out" then setMode(s, "out", { v = "1" }) else s.val = 1 - s.val; pins.write(s.pin, s.val) end
    s.edges, s.last, dirty = s.edges + 1, now(), true
  end)
  route("/pulse", function(req)                      -- a pulse: the opposite level for N ms, then back
    local s = pin(req)
    if s.mode ~= "out" then setMode(s, "out", { v = "0" }) end
    local ms = math.max(1, math.min(10000, tonumber(req.args.ms) or 100))
    s.val = 1 - s.val; pins.write(s.pin, s.val)
    s.pulseEnd, s.last, dirty = now() + ms, now(), true
  end)
  route("/zero", function(req)                       -- counters, min and max from zero
    local s = pin(req)
    s.edges, s.last = 0, 0
    if s.mode == "adc" then s.mvmin, s.mvmax = s.mv, s.mv end
  end)
  route("/release", function()
    stopFinding()
    for _, p in ipairs(LIST) do release(P[p]) end
    found, dirty = nil, true
  end)
  route("/find", function(req)
    if req.args.on == "1" then
      finding, found = true, nil
      for _, p in ipairs(LIST) do
        local s = P[p]
        if s.mode == "" then pins.mode(p, "pullup"); s.mode, s.val = "find", pins.read(p) end
      end
      dirty = true
    else stopFinding() end
  end)
  route("/i2c", function(req)
    stopFinding()
    local sda, scl = tonumber(req.args.sda), tonumber(req.args.scl)
    local khz = math.max(50, math.min(400, tonumber(req.args.khz) or 100))   -- below 50 kHz the scan takes too long
    if not P[sda] or not P[scl] or sda == scl then error("choose two different free pins") end
    if bus then for _, q in ipairs({ bus.sda, bus.scl }) do P[q].mode = "" end; bus = nil end
    for _, q in ipairs({ sda, scl }) do local s = P[q]; if s.mode ~= "" then release(s) end end
    if not pins.i2c(sda, scl, khz) then
      pins.mode(sda, "in"); pins.mode(scl, "in")
      error("SDA or SCL stays low: no pull-ups (4.7k to 3.3 V), the wires swapped, or a device holding the bus")
    end
    P[sda].mode, P[scl].mode = "i2c", "i2c"
    bus = { sda = sda, scl = scl, khz = khz, found = pins.i2cscan() }
    dirty = true
  end)
  route("/i2cread", function(req)
    needBus()
    local a, n = addr(req), math.max(1, math.min(32, tonumber(req.args.n) or 1))
    local reg = (req.args.reg or "") ~= "" and unhex(req.args.reg) or nil
    local b = pins.i2cread(a, n, reg)
    if not b then error(string.format("0x%02X doesn't answer", a)) end
    local dec = {}; for i = 1, #b do dec[i] = b:byte(i) end
    return { hex = hex(b), dec = dec }
  end)
  route("/i2cwrite", function(req)
    needBus()
    local a = addr(req)
    local b = unhex(req.args.bytes)
    if #b == 0 then error("nothing to write") end
    if not pins.i2cwrite(a, b) then error(string.format("0x%02X didn't take it (no ACK)", a)) end
    return { ok = true, sent = hex(b) }
  end)
  draw(true)
end

function tick()
  local t = now()
  local readAdc = t - adcAt >= 100
  if readAdc then adcAt = t end
  for _, p in ipairs(LIST) do
    local s = P[p]
    local m = s.mode
    if m == "in" or m == "pullup" or m == "pulldown" or m == "find" then
      local v = pins.read(p)
      if v ~= s.val then
        if s.val >= 0 then s.edges = s.edges + 1 end
        s.val, s.last, dirty = v, t, true
        if m == "find" and v == 0 then found, foundAt = p, t end
      end
    elseif m == "blink" and t >= s.nextAt then
      s.val = 1 - s.val; pins.write(p, s.val)
      s.nextAt, s.edges, s.last, dirty = t + s.period // 2, s.edges + 1, t, true
    elseif m == "out" and s.pulseEnd > 0 and t >= s.pulseEnd then
      s.val = 1 - s.val; pins.write(p, s.val)
      s.pulseEnd, s.last, dirty = 0, t, true
    elseif m == "adc" and readAdc then
      local mv = pins.adc(p)
      if mv < s.mvmin then s.mvmin = mv end
      if mv > s.mvmax then s.mvmax = mv end
      if math.abs(mv - s.mv) >= 10 then dirty = true end
      s.mv = mv
    end
  end
  if finding and found and t - foundAt > 3000 and t - foundAt < 3100 then dirty = true end   -- the red cell goes back
  if dirty and t - drawAt >= 80 then dirty, drawAt = false, t; draw(false) end
end

function redraw() colours(); draw(true) end
