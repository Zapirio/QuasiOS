-- Screen Tester: tries a screen wired to the board's free pins, or the board's own
-- screen. The phone page chooses the screen and its pins; every test draws the same
-- kind of picture: a frame on the edges, the top left corner marked (red on colour
-- screens), the bottom right marked (green), colour bars. So one look tells if the
-- size, the offsets, the colours and the wiring are right.
--
-- Screens: OLED SSD1306 / SH1106 and character LCDs 16x2 / 20x4 (PCF8574 backpack)
-- on I2C; TFT ST7735, ST7789, ILI9341, GC9A01 and e-ink SSD1680 on SPI; LED matrix
-- MAX7219 and 4-digit TM1637. An example of the "pins" permission (software I2C and
-- SPI: docs/APP_DEVELOPMENT.txt, sections 9 and 12).
-- Long work (filling a TFT, waiting for an e-ink) runs in a coroutine, a slice at
-- every tick: each call of a script app must end within 50 ms.

local B = string.char
local job, t0 = nil, 0
local msg, busy = "Choose a screen and its pins, then Test.", false
-- After a test: how to dim and switch off the screen just tested (each kind its own way).
-- light(percent) and power(on); nil when that screen can't do it.
local ctl = nil

local function slice() if time.millis() - t0 > 15 then coroutine.yield() end end
local function sleep(ms) local e = time.millis() + ms; repeat coroutine.yield() until time.millis() >= e end
local function say(s) msg = s; log(s) end
local function pinOut(p, v) if p then pins.mode(p, "out"); pins.write(p, v) end end

-- ---------------------------------------------------------------- the board's own screen
local function ownScreen()
  if not screen.on() then error("the board's screen is off or not there") end
  local w, h = screen.width, screen.height
  local red, green, blue, white = screen.rgb(255, 0, 0), screen.rgb(0, 255, 0), screen.rgb(0, 0, 255), screen.rgb(255, 255, 255)
  screen.clear(screen.BLACK)
  local bw = w // 4
  for i, c in ipairs({ red, green, blue, white }) do screen.fill((i - 1) * bw, h // 3, bw, h // 3, c) end
  screen.rect(0, 0, w, h, white)
  screen.fill(0, 0, 6, 6, red)
  screen.fill(w - 6, h - 6, 6, 6, green)
  screen.text(w .. "x" .. h, 9, 3, 1, white)
  ctl = { light = screen.light, power = screen.power }
  return "The board's screen: frame on every edge, red square top left, green bottom right, bars red-green-blue-white."
end

-- ---------------------------------------------------------------- I2C: OLED SSD1306 / SH1106
local function oled(o)
  if not pins.i2c(o.sda, o.scl, 400) then error("the I2C lines are low: check the wires (and the pull-ups)") end
  local a = o.addr
  if not a then
    for _, x in ipairs(pins.i2cscan()) do if x == 0x3C or x == 0x3D then a = x end end
    if not a then error("no OLED answers at 0x3C or 0x3D: swap SDA and SCL, or check the power") end
  end
  local w, h, sh = 128, o.h, o.kind == "sh1106"
  local function cmd(...) if not pins.i2cwrite(a, B(0x00, ...)) then error("the OLED stopped answering") end end
  cmd(0xAE, 0xD5, 0x80, 0xA8, h - 1, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0x20, 0x02, 0xA1, 0xC8,
      0xDA, h == 64 and 0x12 or 0x02, 0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF)
  local function on(x, y)
    if x == 0 or y == 0 or x == w - 1 or y == h - 1 then return true end          -- frame
    if x < 12 and y < 12 then return true end                                    -- top left: filled
    if x >= w - 16 and y >= h - 16 then return (x // 4 + y // 4) % 2 == 0 end     -- bottom right: checks
    return x * h // w == y or (w - 1 - x) * h // w == y                          -- the two diagonals
  end
  for page = 0, h // 8 - 1 do
    local col = sh and 2 or 0                                                     -- SH1106: 132 columns, 2 hidden
    cmd(0xB0 + page, col & 15, 0x10 + (col >> 4))
    for x0 = 0, w - 1, 16 do                                                      -- 16 columns at a time: little memory
      local bytes = { 0x40 }
      for x = x0, x0 + 15 do
        local b = 0
        for bit = 0, 7 do if on(x, page * 8 + bit) then b = b | (1 << bit) end end
        bytes[#bytes + 1] = b
      end
      pins.i2cwrite(a, B(table.unpack(bytes)))
      slice()
    end
    slice()
  end
  ctl = { light = function(p) cmd(0x81, math.max(1, p * 255 // 100)) end,   -- contrast
          power = function(on) cmd(on and 0xAF or 0xAE) end }
  return string.format("OLED at 0x%02X: frame on every edge, filled square top left, checks bottom right, two diagonals. "
    .. "Shifted by 2 pixels or garbage on one side: it's the other chip (SSD1306 / SH1106). Half the picture: 128x32 / 128x64.", a)
end

-- ---------------------------------------------------------------- I2C: character LCD with a PCF8574 backpack
local function charLcd(o)
  if not pins.i2c(o.sda, o.scl, 100) then error("the I2C lines are low: check the wires") end
  local a = o.addr
  if not a then
    for _, x in ipairs(pins.i2cscan()) do if (x >= 0x20 and x <= 0x27) or (x >= 0x38 and x <= 0x3F) then a = x end end
    if not a then error("no backpack answers (0x20-0x27, 0x38-0x3F): check the wires and the power (5 V)") end
  end
  local BL, EN, disp = 0x08, 0x04, 0x0C
  if not pins.i2cwrite(a, B(BL)) then error(string.format("nothing answers at 0x%02X: check the address, the wires and the power (5 V)", a)) end
  local function nib(n, rs) local v = (n << 4) | BL | rs; pins.i2cwrite(a, B(v | EN, v)) end
  local function byte(b, rs) nib(b >> 4, rs); nib(b & 15, rs) end
  sleep(50)
  for _ = 1, 3 do nib(0x3, 0); sleep(5) end
  nib(0x2, 0)
  for _, c in ipairs({ 0x28, 0x0C, 0x06, 0x01 }) do byte(c, 0) end
  sleep(3)
  local cols, rows = o.cols, o.rows
  local text = { "QuasiPC  Screen Tester", string.format("%dx%d at 0x%02X", cols, rows, a), "line 3 OK", "line 4 OK" }
  local start = { 0x00, 0x40, cols, 0x40 + cols }
  for r = 1, rows do
    byte(0x80 | start[r], 0)
    local s = (text[r] .. string.rep(" ", cols)):sub(1, cols)
    for i = 1, #s do byte(s:byte(i), 1) end
  end
  ctl = { light = function(p) BL = p > 0 and 0x08 or 0; pins.i2cwrite(a, B(BL)) end,   -- the backpack: light on or off, no dimming
          power = function(on) disp = on and 0x0C or 0x08; byte(disp, 0); BL = on and 0x08 or 0; pins.i2cwrite(a, B(BL)) end,
          onoff = true }
  return "Character LCD: the text on every line. Light on but no text: turn the contrast screw on the backpack."
end

-- ---------------------------------------------------------------- SPI: colour TFTs
local GC9A01 =   -- its long start-up sequence (the controller needs it): command and data bytes, in hex
  "EF EB14 FE EF EB14 8440 85FF 86FF 87FF 880A 8921 8A00 8B80 8C01 8D01 8EFF 8FFF B60020 9008080808 "
  .. "BD06 BC00 FF600104 C313 C413 C922 BE11 E1100E DF210C02 F045090808262A F143707236376F F245090808262A "
  .. "F343707236376F ED1B0B AE77 CD63 700707040E0F09070803 E834 62180D71ED7070180F71EF7070 "
  .. "63181171F17070181371F37070 642829F101F10007 663C00CD67454510000000 67003C0000000154103298 "
  .. "7410858000004E00 983E07 35"

local function tft(o)
  pins.spi(o.sck, o.mosi)
  pinOut(o.cs, 1); pinOut(o.dc, 1); pinOut(o.bl, 1)                               -- backlight on (if it has a pin)
  local function cmd(c, ...)
    pins.write(o.dc, 0); pins.write(o.cs, 0); pins.spiwrite(B(c))
    if select("#", ...) > 0 then pins.write(o.dc, 1); pins.spiwrite(B(...)) end
    pins.write(o.cs, 1)
  end
  if o.rst then pinOut(o.rst, 0); sleep(20); pins.write(o.rst, 1); sleep(150) end
  cmd(0x01); sleep(150)                                                           -- software reset
  if o.kind == "gc9a01" then
    for c in GC9A01:gmatch("%x+") do
      local t = {}
      for h in c:gmatch("%x%x") do t[#t + 1] = tonumber(h, 16) end
      cmd(table.unpack(t))
    end
  end
  cmd(0x11); sleep(150)                                                           -- out of sleep
  cmd(0x3A, 0x55)                                                                 -- 16 bits per pixel
  cmd(0x36, o.bgr and 0x08 or 0x00)                                               -- portrait; red/blue order
  cmd(o.inv and 0x21 or 0x20)                                                     -- colour inversion
  cmd(0x13); cmd(0x29); sleep(20)                                                 -- normal mode, display on
  local w, h, cx, ry = o.w, o.h, o.cx, o.ry
  local function win(x, y, ww, hh)
    local x0, y0, x1, y1 = x + cx, y + ry, x + cx + ww - 1, y + ry + hh - 1
    cmd(0x2A, x0 >> 8, x0 & 255, x1 >> 8, x1 & 255)
    cmd(0x2B, y0 >> 8, y0 & 255, y1 >> 8, y1 & 255)
    pins.write(o.dc, 0); pins.write(o.cs, 0); pins.spiwrite(B(0x2C)); pins.write(o.dc, 1)
  end
  local function px(c) return B(c >> 8, c & 255) end
  local function fill(x, y, ww, hh, c)
    win(x, y, ww, hh)
    local p, left = px(c), ww * hh
    while left > 0 do local n = math.min(left, 500); pins.spiwrite(p, n); left = left - n; slice() end
    pins.write(o.cs, 1)
  end
  -- bars red, green, blue, white, black (a row is the same all the way down)
  local cols, row = { 0xF800, 0x07E0, 0x001F, 0xFFFF, 0x0000 }, {}
  for x = 0, w - 1 do row[#row + 1] = px(cols[x * 5 // w + 1]) end
  row = table.concat(row)
  win(0, 0, w, h)
  local per = math.max(1, 1000 // #row)
  local y = 0
  while y < h do local n = math.min(per, h - y); pins.spiwrite(row, n); y = y + n; slice() end
  pins.write(o.cs, 1)
  fill(0, 0, w, 2, 0xFFFF); fill(0, h - 2, w, 2, 0xFFFF); fill(0, 0, 2, h, 0xFFFF); fill(w - 2, 0, 2, h, 0xFFFF)
  fill(4, 4, 16, 16, 0xF800)                                                      -- red top left
  fill(w - 20, h - 20, 16, 16, 0x07E0)                                            -- green bottom right
  local level = 100
  ctl = { light = o.bl and function(p) level = p; pins.pwm(o.bl, p * 255 // 100) end or nil,   -- PWM on the backlight pin
          power = function(on)
            cmd(on and 0x29 or 0x28)                                              -- display on / off
            if o.bl then pins.pwm(o.bl, on and level * 255 // 100 or 0) end
          end }
  return "TFT " .. w .. "x" .. h .. ": white frame on every edge, red square top left, green bottom right, bars red-green-blue-white-black. "
    .. "Red looks blue: tick Red/blue swapped. Colours negative: change Invert. Frame cut or garbage on one side: another size or offset."
end

-- ---------------------------------------------------------------- SPI: e-ink SSD1680
local function eink(o)
  pins.spi(o.sck, o.mosi)
  pinOut(o.cs, 1); pinOut(o.dc, 1)
  if o.busy then pins.mode(o.busy, "in") end
  local function cmd(c, ...)
    pins.write(o.dc, 0); pins.write(o.cs, 0); pins.spiwrite(B(c))
    if select("#", ...) > 0 then pins.write(o.dc, 1); pins.spiwrite(B(...)) end
    pins.write(o.cs, 1)
  end
  local function wait(limit)
    local e = time.millis() + limit
    if not o.busy then sleep(limit); return end
    repeat coroutine.yield() until pins.read(o.busy) == 0 or time.millis() > e
    if pins.read(o.busy) ~= 0 then error("BUSY stays high: check the BUSY pin (or leave it empty)") end
  end
  local w, h = o.w, o.h                                                           -- native: w is the short side
  local stride = (w + 7) // 8
  if o.rst then pinOut(o.rst, 0); sleep(10); pins.write(o.rst, 1); sleep(10) end
  wait(1000)
  cmd(0x12); wait(1000)
  cmd(0x01, (h - 1) & 255, (h - 1) >> 8, 0x00)
  cmd(0x11, 0x03)
  cmd(0x44, 0x00, stride - 1)
  cmd(0x45, 0x00, 0x00, (h - 1) & 255, (h - 1) >> 8)
  cmd(0x3C, 0x05); cmd(0x21, 0x00, 0x80); cmd(0x18, 0x80)
  -- the picture is made and sent one row at a time: no big string in memory (a script app has 96 KB)
  local function row(y, colour)                                                  -- 1 = white in the black RAM, 1 = red in the red RAM
    local bytes = {}
    for xb = 0, stride - 1 do
      local b = 0
      for bit = 0, 7 do
        local x = xb * 8 + bit
        local v
        if colour then v = x >= w - 22 and y >= h - 22 and x < w - 2 and y < h - 2
        else v = not (x < 2 or y < 2 or x >= w - 2 or y >= h - 2 or (x < 20 and y < 20) or (y > h // 2 and (y // 8) % 2 == 0)) end
        if v then b = b | (0x80 >> bit) end
      end
      bytes[xb + 1] = b
    end
    return B(table.unpack(bytes))
  end
  local function plane(ram, colour)
    cmd(0x4E, 0x00); cmd(0x4F, 0x00, 0x00)
    pins.write(o.dc, 0); pins.write(o.cs, 0); pins.spiwrite(B(ram)); pins.write(o.dc, 1)
    for y = 0, h - 1 do pins.spiwrite(row(y, colour)); slice() end
    pins.write(o.cs, 1)
  end
  plane(0x24, false)
  plane(0x26, o.red)                                                              -- black/white panels: the same picture again
  cmd(0x22, 0xF7); cmd(0x20)
  say("e-ink: refreshing (a few seconds" .. (o.red and ", up to 20 with red" or "") .. ")...")
  wait(o.red and 25000 or 6000)
  cmd(0x10, 0x01)                                                                 -- deep sleep: the picture stays
  ctl = { note = "E-ink has no light, and keeps its picture with no power: nothing to dim or switch off." }
  return "e-ink " .. w .. "x" .. h .. ": black frame, black square at one corner, stripes on half the screen"
    .. (o.red and ", a red square at the opposite corner" or "") .. ". Mirrored: fine, the system can turn it. Nothing at all: check BUSY and RST."
end

-- ---------------------------------------------------------------- LED matrix MAX7219, 4 digits TM1637
local function max7219(o)
  pins.spi(o.clk, o.din)
  pinOut(o.cs, 1)
  local function reg(r, v) pins.write(o.cs, 0); pins.spiwrite(B(r, v)); pins.write(o.cs, 1) end
  reg(0x0F, 1); sleep(800); reg(0x0F, 0)                                          -- display test: every LED on
  reg(0x09, 0); reg(0x0B, 7); reg(0x0A, 4); reg(0x0C, 1)
  local rows = { 0xFF, 0xC3, 0xA5, 0x99, 0x99, 0xA5, 0xC3, 0xFF }                  -- frame and two diagonals
  for r = 1, 8 do reg(r, rows[r]) end
  ctl = { light = function(p) reg(0x0A, p * 15 // 100) end, power = function(on) reg(0x0C, on and 1 or 0) end }
  return "LED matrix: first every LED for a moment, then a frame with two diagonals. Nothing: DIN, CLK and CS swapped, or 5 V missing."
end

local function tm1637(o)
  local c, d = o.clk, o.dio
  pinOut(c, 1); pinOut(d, 1)
  local function startb() pins.write(d, 1); pins.write(c, 1); pins.write(d, 0) end
  local function stopb() pins.write(c, 0); pins.write(d, 0); pins.write(c, 1); pins.write(d, 1) end
  local function put(b)
    for i = 0, 7 do pins.write(c, 0); pins.write(d, (b >> i) & 1); pins.write(c, 1) end
    pins.write(c, 0); pins.mode(d, "pullup"); pins.write(c, 1)
    local ack = pins.read(d) == 0
    pins.write(c, 0); pins.mode(d, "out")
    return ack
  end
  local function show(segs)
    startb(); local ok = put(0x40); stopb()
    startb(); put(0xC0); for _, s in ipairs(segs) do put(s) end; stopb()
    startb(); put(0x8F); stopb()
    return ok
  end
  if not show({ 0xFF, 0xFF, 0xFF, 0xFF }) then error("the TM1637 doesn't answer: CLK and DIO swapped, or no power") end
  sleep(800)
  show({ 0x06, 0x5B, 0x4F, 0x66 })                                                -- 1 2 3 4
  local level, lit = 7, true
  local function control() startb(); put(lit and (0x88 | level) or 0x80); stopb() end
  ctl = { light = function(p) level = p * 7 // 100; control() end, power = function(on) lit = on; control() end }
  return "4 digits: first 8.8.8.8, then 1234. Dim or flickering: power it from 5 V."
end

-- ---------------------------------------------------------------- the phone
local TESTS = { own = ownScreen, oled = oled, lcd = charLcd, tft = tft, eink = eink, max7219 = max7219, tm1637 = tm1637 }

local function opts(a)
  local o = {}
  for k, v in pairs(a) do o[k] = tonumber(v) or v end
  for _, k in ipairs({ "bgr", "inv", "red" }) do o[k] = a[k] == "1" end
  o.addr = a.addr and a.addr ~= "" and tonumber((a.addr:gsub("^0[xX]", "")), 16) or nil
  for k, v in pairs(o) do if v == "" then o[k] = nil end end
  return o
end

function start()
  web.on("/pins", "read", function() return { pins = pins.list() } end)
  web.on("/status", "read", function()
    return { busy = busy, msg = msg, light = ctl and ctl.light ~= nil, power = ctl and ctl.power ~= nil,
             onoff = ctl and ctl.onoff, note = ctl and ctl.note }
  end)
  local function control(fn, ...)
    if busy then return 409, "text/plain", "Wait: a test is running" end
    if not ctl or not ctl[fn] then return 400, "text/plain", "This screen can't do that" end
    local ok, e = pcall(ctl[fn], ...)
    if not ok then return 500, "text/plain", tostring(e) end
    return { ok = true }
  end
  web.on("/light", "write", function(req) return control("light", math.max(0, math.min(100, tonumber(req.args.v) or 100))) end)
  web.on("/power", "write", function(req) return control("power", req.args.on == "1") end)
  web.on("/scan", "write", function(req)
    local a = opts(req.args)
    local ok, e = pcall(pins.i2c, a.sda, a.scl, 100)
    if not ok then return 400, "text/plain", tostring(e) end
    if not e then return 400, "text/plain", "the I2C lines are low: check the wires" end
    local hex = {}
    for _, x in ipairs(pins.i2cscan()) do hex[#hex + 1] = string.format("0x%02X", x) end
    return { found = hex }
  end)
  web.on("/test", "write", function(req)
    local o = opts(req.args)
    local fn = TESTS[o.type]
    if not fn then return 400, "text/plain", "unknown screen" end
    busy = true
    ctl = nil
    say("Testing...")
    job = coroutine.create(function() return fn(o) end)
    return { ok = true }
  end)
  web.on("/stop", "write", function() job = nil; busy = false; say("Stopped."); return { ok = true } end)
  screen.clear(screen.BLACK)
  screen.text("SCREEN TESTER", 2, 2, 1, screen.HI)
  screen.text("open it on the phone", 2, 16, 1, screen.FG)
end

function tick()
  if not job then return end
  t0 = time.millis()
  local ok, res = coroutine.resume(job)
  if not ok then job = nil; busy = false; ctl = nil; say("Error: " .. tostring(res))
  elseif coroutine.status(job) == "dead" then job = nil; busy = false; say(res or "Done.") end
end
