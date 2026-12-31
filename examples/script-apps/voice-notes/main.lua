-- Voice Notes: voice notes recorded from the page (the phone's microphone, an audio file, or the
-- board's own microphone) and saved on the microSD in /Voice notes (the "files" permission: the page
-- writes them straight to the card). Here: what the screen shows, and the board's button.
-- The button: short = the page records 10 s with the board's microphone (if it has one; the page
-- asks here every second or two).
local st = { mode = "idle", text = "", n = 0 }     -- mode: idle | rec | play
local cmd, cmdSeq = "", 0
local dirty = true

-- The sound waves at the bottom (Settings > Screen > Sound waves: bars, a line, or off). When the
-- board plays they follow the real sound (sound.bars / sound.wave); when the phone plays, the board
-- doesn't hear it: they only move.
local heights, phase, lastStyle, vizAt = {}, 0, "", 0
local function waves(on, force)
  local W, H = screen.width, screen.height
  local K = screen.height >= 150 and 2 or 1
  local top, bottom = H - 22 * K, H - 2
  local maxh = bottom - top
  local style = sound.style()
  if style ~= lastStyle then lastStyle = style; force = true; heights = {}; screen.fill(0, top, W, maxh + 1, screen.BLACK) end
  if style == "off" then return end
  if style == "line" then
    local w = on and sound.wave(48) or nil
    screen.fill(0, top, W, maxh + 1, screen.BLACK)
    local mid, px, py = top + maxh // 2, nil, nil
    phase = phase + 0.7
    for i = 0, 47 do
      local v = 0
      if w then v = w[i + 1]
      elseif on then v = math.sin(i / 47 * 12.6 + phase) * (25 + math.random(0, 45)) end
      local x = 2 + i * (W - 4) // 47
      local y = mid - v * (maxh // 2 - 1) // 100
      if px then screen.line(px, py, x, y, on and screen.HI or screen.DIM) end
      px, py = x, y
    end
    return
  end
  local n = 12
  local bw = (W - 4) // n
  local real = on and sound.bars(n) or nil
  for i = 1, n do
    local h
    if real then h = math.max(2, math.min(maxh, ((heights[i] or 0) + real[i] * maxh // 100 * 2) // 3))
    elseif on then h = math.max(2, math.min(maxh, ((heights[i] or 0) + math.random(2, maxh)) // 2))
    else h = 2 end
    if force or h ~= heights[i] then
      heights[i] = h
      local x = 2 + (i - 1) * bw
      screen.fill(x, top, bw - 2, maxh - h, screen.BLACK)
      screen.fill(x, bottom - h, bw - 2, h, on and (h > maxh * 3 // 4 and screen.HI or screen.FG) or screen.DIM)
    end
  end
end
local function k() return screen.height >= 150 and 2 or 1 end
local function draw()
  if not screen.on() then return end
  local W, H, K = screen.width, screen.height, k()
  screen.clear(screen.BLACK)
  screen.text("VOICE NOTES", 1, 1, K, screen.DIM)
  local big = st.mode == "rec" and "REC" or st.mode == "play" and "PLAY" or tostring(st.n)
  local s = 5 * K
  while s > K and screen.textwidth(big, s) > W - 4 do s = s - 1 end
  local y = (H - 24 * K - 8 * s - 12 * K) // 2 + 6 * K
  if st.mode == "rec" then screen.circle(W // 2 - screen.textwidth(big, s) // 2 - 6 * K, y + 4 * s, 3 * K, screen.HI, true) end
  screen.text(big, (W - screen.textwidth(big, s)) // 2, y, s, st.mode == "idle" and screen.FG or screen.HI)
  local t = st.text ~= "" and st.text:upper() or (st.n == 1 and "NOTE" or "NOTES")
  t = t:sub(1, (W - 4) // (6 * K))
  screen.text(t, (W - screen.textwidth(t, K)) // 2, y + 8 * s + 4 * K, K, screen.DIM)
  waves(st.mode ~= "idle", true)
end

function start() draw() end
function redraw() draw() end
function tick(ms)
  if dirty then dirty = false; draw() return end
  if st.mode ~= "idle" and screen.on() then
    local t = time.millis()
    if t - vizAt > (sound.style() == "line" and 90 or 110) then vizAt = t; waves(true, false) end
  end
end
function button(kind)
  if kind == "short" then cmd = "rec"; cmdSeq = cmdSeq + 1 end
end

web.on("/state", "read", function(req)
  return { mic = sys.info().mic and true or false, cmd = cmd, seq = cmdSeq }
end)
web.on("/now", "read", function(req)              -- {mode, text, n}: for the screen
  local a = json.decode(req.body or "") or {}
  local m = ({ idle = 1, rec = 1, play = 1 })[a.mode] and a.mode or "idle"
  local t = tostring(a.text or ""):gsub("%c", " "):sub(1, 60)
  local n = math.floor(tonumber(a.n) or st.n)
  if m ~= st.mode or t ~= st.text or n ~= st.n then st.mode, st.text, st.n = m, t, n; dirty = true end
  return { ok = true }
end)
