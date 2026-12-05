-- Text to screen: what you type on the phone appears on the board's screen.
-- Colour (or rainbow), background, style (normal, bold, tall), size and motion:
-- still, scrolling left, scrolling up (credits), bounce, blink, typewriter.
-- The settings are kept in data/settings.json, so the text comes back next time.
-- The page shows the same text moving the same way (a preview, or the sign itself
-- on a board with no screen); "Full screen" makes any phone, tablet or TV the screen.
-- No frame buffer: the text is drawn with its background, moving by a few pixels,
-- and only the strip it leaves behind is cleared.

local STILL, LEFT, UP, BOUNCE, BLINK, TYPE, NANIM = 0, 1, 2, 3, 4, 5, 6
local NORMAL, BOLD, TALL = 0, 1, 2

local C = { t = "Hello from QuasiOS!", fg = "#ffffff", bg = "#000000", rb = 0, st = NORMAL, sz = 0, an = LEFT, sp = 2 }

-- ---------- layout (recomputed when something changes) ----------
local W, H = screen.width, screen.height
local glyphs = {}          -- the text, one screen character per entry
local line1 = {}           -- single-line motions: the text on one line
local lines = {}           -- multi-line motions: { {glyphs...}, ... }
local sx, sy, tw, th, bo = 1, 1, 0, 0, 0
local px, py, vx, vy, hue = 0, 0, 1, 1, 0
local t0, frameAt, dirty, blinkShown, stillDone = 0, 0, true, -1, false
local curX, curY = -1, -1  -- the typewriter's cursor
local FG, BG = 0, 0

local function rgbOf(h) local v = tonumber((h or ""):match("^#(%x%x%x%x%x%x)$") or "", 16) or 0 return v end
local function col(v) return screen.rgb((v >> 16) & 255, (v >> 8) & 255, v & 255) end
local function hueRGB(h)
  h = h % 360
  local x = (h % 60) * 255 // 60
  local s = h // 60
  if s == 0 then return 255, x, 0 elseif s == 1 then return 255 - x, 255, 0 elseif s == 2 then return 0, 255, x
  elseif s == 3 then return 0, 255 - x, 255 elseif s == 4 then return x, 0, 255 else return 255, 0, 255 - x end
end

local function toGlyphs(s)          -- one entry per character the screen shows (the system maps the accents)
  local out = {}
  local ok = pcall(function()
    for _, cp in utf8.codes(s) do
      if cp == 10 then out[#out + 1] = "\n" elseif cp >= 32 then out[#out + 1] = utf8.char(cp) end
    end
  end)
  if not ok then out = {} for i = 1, #s do local b = s:byte(i) if b == 10 then out[#out + 1] = "\n" elseif b >= 32 and b < 127 then out[#out + 1] = string.char(b) end end end
  return out
end

local function wrap(g, cols)       -- words onto lines of at most `cols` characters
  if cols < 1 then cols = 1 end
  local out, line, word = {}, {}, {}
  local function flushWord()
    while #word > cols do
      if #line > 0 then out[#out + 1] = line line = {} end
      out[#out + 1] = table.move(word, 1, cols, 1, {})
      word = table.move(word, cols + 1, #word, 1, {})
    end
    if #line > 0 and #line + 1 + #word > cols then out[#out + 1] = line line = {} end
    if #word > 0 then
      if #line > 0 then line[#line + 1] = " " end
      table.move(word, 1, #word, #line + 1, line)
    end
    word = {}
  end
  for _, c in ipairs(g) do
    if c == " " then flushWord()
    elseif c == "\n" then flushWord() out[#out + 1] = line line = {}
    else word[#word + 1] = c end
  end
  flushWord()
  if #line > 0 or #out == 0 then out[#out + 1] = line end
  return out
end

local function multiLine() return C.an == STILL or C.an == UP or C.an == BLINK or C.an == TYPE end
local function lineH() return 8 * sy + (sy > 1 and 2 or 1) end

local function layout()
  W, H = screen.width, screen.height
  glyphs = toGlyphs(C.t)
  FG, BG = col(rgbOf(C.fg)), col(rgbOf(C.bg))
  local maxSy = math.max(1, H // 8)
  if not multiLine() then
    line1 = {}
    for i, c in ipairs(glyphs) do line1[i] = c == "\n" and " " or c end
    local S = { 5, 2, 3, 5, 10 }   -- auto, S, M, L, XL
    sx = math.min(S[C.sz + 1], maxSy)
    sy = C.st == TALL and math.min(sx * 2, maxSy) or sx
    if C.st == TALL and sy == sx and sx > 1 then sx = math.max(1, sx // 2) end
    lines = {}
    tw = #line1 * 6 * sx
    th = 8 * sy
  else
    if C.sz == 0 and C.an ~= UP then          -- auto: the biggest that fits the screen
      sx = maxSy
      while sx >= 1 do
        sy = C.st == TALL and math.min(sx * 2, maxSy) or sx
        lines = wrap(glyphs, W // (6 * sx))
        if #lines * lineH() - (lineH() - 8 * sy) <= H then break end
        sx = sx - 1
      end
      if sx < 1 then sx = 1 end
    else
      local S = { 3, 1, 2, 3, 4 }
      sx = S[C.sz + 1]
    end
    sy = C.st == TALL and math.min(sx * 2, maxSy) or sx
    lines = wrap(glyphs, W // (6 * sx))
    tw = W
    th = #lines * lineH()
  end
  bo = C.st == BOLD and math.max(1, sx // 3) or 0
  blinkShown, stillDone, curX = -1, false, -1
  t0 = time.millis()
  if C.an == LEFT then px = W
  elseif C.an == UP then py = H
  elseif C.an == BOUNCE then px = math.max(0, (W - tw) // 2) py = (H - th) // 2 vx, vy = 1, 1 end
  dirty = true
end

-- One line of text (a list of characters), clipped to the screen, with its background.
-- Characters [from+1 .. from+to] count for the rainbow; only the first `to` are drawn.
local function drawStr(g, x, y, from, to)
  local cw = 6 * sx
  local n = math.min(#g, to or #g)
  local i0 = math.max(0, (-x) // cw)
  local i1 = math.min(n, (W - x + cw - 1) // cw)      -- past it: off the screen
  if C.rb == 0 then
    for a = i0, i1 - 1, 30 do                         -- in pieces: screen.text takes 120 bytes at a time
      local b = math.min(i1, a + 30)
      local s = table.concat(g, "", a + 1, b)
      screen.text(s, x + a * cw, y, sx, FG, BG, sy)
      if bo > 0 then screen.text(s, x + a * cw + bo, y, sx, FG, FG, sy) end   -- bold: the same again, shifted, no background
    end
  else
    for i = i0, i1 - 1 do
      local r, gg, b = hueRGB(hue + (from + i) * 24)
      local c = screen.rgb(r, gg, b)
      screen.text(g[i + 1], x + i * cw, y, sx, c, BG, sy)
      if bo > 0 then screen.text(g[i + 1], x + i * cw + bo, y, sx, c, c, sy) end
    end
  end
end

-- The lines, centred; only the first `upto` characters (typewriter).
local function drawBlock(y0, upto, clearMargins)
  local n, lh = 0, lineH()
  for l, s in ipairs(lines) do
    local y, w = y0 + (l - 1) * lh, #s * 6 * sx
    local x = (W - w) // 2
    if y + lh > 0 and y < H then
      if clearMargins then
        screen.fill(0, y, x, lh, BG)
        screen.fill(x + w, y, W - x - w, lh, BG)
      end
      local show = math.max(0, math.min(upto - n, #s))
      if show > 0 then drawStr(s, x, y, n, show) end
      if show < #s then screen.fill(x + show * 6 * sx, y, (#s - show) * 6 * sx, 8 * sy, BG) end
      screen.fill(x, y + 8 * sy, w, lh - 8 * sy, BG)   -- the gap under the line
    end
    n = n + #s
  end
end

local function totalChars() local n = 0 for _, s in ipairs(lines) do n = n + #s end return n end

local function frame()
  if not screen.on() then return end
  local now = time.millis()
  local t = now - t0
  local sp = C.sp == 1 and 1 or C.sp == 2 and 2 or 4
  if C.rb == 1 then hue = (hue + 4) % 360 end
  if dirty then screen.clear(BG) dirty = false end
  local cy = (H - th) // 2
  local an = C.an
  if an == STILL then
    if C.rb == 1 or not stillDone then drawBlock(cy + (lineH() - 8 * sy) // 2, 1 << 30, false) stillDone = true end
  elseif an == LEFT then
    px = px - sp
    if px < -(tw + bo) then px = W end
    local y = (H - 8 * sy) // 2
    drawStr(line1, px, y, 0)
    local right = px + tw + bo
    if right < W then screen.fill(math.max(0, right), y, sp + 1, 8 * sy, BG) end   -- what the text left behind
  elseif an == UP then
    py = py - (sp > 2 and 2 or 1)
    if py < -th then py = H end
    drawBlock(py, 1 << 30, true)
    local bottom = py + th
    if bottom < H then screen.fill(0, math.max(0, bottom), W, 3, BG) end
  elseif an == BOUNCE then
    local ox, oy, hit = px, py, false
    if tw + bo <= W then
      px = px + vx * sp
      if px < 0 then px = 0 vx = 1 hit = true end
      if px + tw + bo > W then px = W - tw - bo vx = -1 hit = true end
      py = py + vy * math.max(1, sp // 2)
      if py < 0 then py = 0 vy = 1 hit = true end
      if py + th > H then py = H - th vy = -1 hit = true end
    else                                           -- longer than the screen: back and forth
      px = px + vx * sp
      if px > 0 then px = 0 vx = -1 end
      if px < W - tw - bo then px = W - tw - bo vx = 1 end
      py = (H - th) // 2
    end
    if hit and C.rb == 1 then hue = (hue + 70) % 360 end   -- a new colour at each wall
    local w = math.min(tw + bo, W)                -- clear the strips the text moved away from
    if px > ox then screen.fill(ox, oy, px - ox, th, BG) end
    if px < ox then screen.fill(px + tw + bo, oy, ox - px, th, BG) end
    if py > oy then screen.fill(math.min(ox, px), oy, w + math.abs(px - ox), py - oy, BG) end
    if py < oy then screen.fill(math.min(ox, px), py + th, w + math.abs(px - ox), oy - py, BG) end
    drawStr(line1, px, py, 0)
  elseif an == BLINK then
    local per = C.sp == 1 and 900 or C.sp == 2 and 600 or 300
    local on = (t // per) % 2 == 0 and 1 or 0
    if on ~= blinkShown or (on == 1 and C.rb == 1) then
      if on == 1 then drawBlock(cy + (lineH() - 8 * sy) // 2, 1 << 30, false) else screen.clear(BG) end
      blinkShown = on
    end
  elseif an == TYPE then
    local per = C.sp == 1 and 140 or C.sp == 2 and 80 or 40
    local total, n = totalChars(), t // per
    if n > total + 2500 // per then t0 = now screen.clear(BG) n = 0 curX = -1 end   -- done + a pause: again
    local y0 = cy + (lineH() - 8 * sy) // 2
    drawBlock(y0, math.min(n, total), false)
    local left, l = math.min(n, total), 1                 -- the blinking cursor after the last character
    while l < #lines and left > #lines[l] do left = left - #lines[l] l = l + 1 end
    local s = lines[l] or {}
    local x, y = (W - #s * 6 * sx) // 2 + left * 6 * sx, y0 + (l - 1) * lineH()
    if curX >= 0 and (curX ~= x or curY ~= y) then screen.fill(curX, curY, math.max(2, sx), 8 * sy, BG) end
    if x < W then screen.fill(x, y, math.max(2, sx), 8 * sy, (now // 300) % 2 == 1 and FG or BG) end
    curX, curY = x, y
  end
end

-- ---------- settings ----------
local function hex(h, d) h = tostring(h or "") if h:match("^#%x%x%x%x%x%x$") then return h:lower() end return d end
local function clamp(v, a, b, d) v = math.tointeger(tonumber(v or "")) or d return math.max(a, math.min(b, v)) end
local function load()
  local s = files.read("settings.json")
  if not s then return end
  local ok, v = pcall(json.decode, s)
  if not ok or type(v) ~= "table" then return end
  if type(v.t) == "string" then C.t = v.t:sub(1, 1200) end
  C.fg, C.bg = hex(v.fg, C.fg), hex(v.bg, C.bg)
  C.rb = v.rb == 1 and 1 or 0
  C.st, C.sz, C.an, C.sp = clamp(v.st, 0, 2, 0), clamp(v.sz, 0, 4, 0), clamp(v.an, 0, NANIM - 1, LEFT), clamp(v.sp, 1, 3, 2)
end
local function save() files.write("settings.json", json.encode(C)) end
local function state()
  return { t = C.t, fg = C.fg, bg = C.bg, rb = C.rb, st = C.st, sz = C.sz, an = C.an, sp = C.sp, scr = screen.present and 1 or 0 }
end

function start()
  load()
  layout()
  web.on("/get", "read", function() return state() end)
  web.on("/set", "write", function(req)         -- the screen is for everybody: changing it needs "can edit"
    local a = req.args
    if a.t then C.t = (req.body or ""):sub(1, 1200) end   -- the text comes as the body (it can be long)
    C.fg, C.bg = hex(a.fg, C.fg), hex(a.bg, C.bg)
    if a.rb then C.rb = a.rb == "1" and 1 or 0 end
    if a.st then C.st = clamp(a.st, 0, 2, C.st) end
    if a.sz then C.sz = clamp(a.sz, 0, 4, C.sz) end
    if a.an then C.an = clamp(a.an, 0, NANIM - 1, C.an) end
    if a.sp then C.sp = clamp(a.sp, 1, 3, C.sp) end
    save()
    layout()
    return "On screen"
  end)
end

function tick()
  local ms = time.millis()
  if ms - frameAt < 30 then return end   -- ~33 frames a second
  frameAt = ms
  frame()
end

function button(ev)                       -- short press: the next motion
  if ev ~= "short" then return end
  C.an = (C.an + 1) % NANIM
  save()
  layout()
end

function redraw() layout() end
