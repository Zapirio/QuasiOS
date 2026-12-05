-- Counter: an example of a QuasiOS script app.
-- The number is on the phone page and on the board's screen; it is kept in
-- data/count.txt so it survives a restart. Everything works from the page too,
-- so a board without a screen (or without the button) can use it all the same:
-- drawing with no screen does nothing.

local n = 0

local function draw()
  screen.clear()
  screen.text("COUNTER", 2, 2, 1, screen.MID)
  local s = tostring(n)
  local size = 5
  local w = screen.textwidth(s, size)
  screen.text(s, (screen.width - w) // 2, (screen.height - 7 * size) // 2 + 4, size, screen.HI)
end

local function save() files.write("count.txt", tostring(n)) end

function start()
  n = tonumber(files.read("count.txt") or "0") or 0
  draw()
  web.on("/get", "read", function(req) return { n = n } end)
  web.on("/add", "write", function(req)
    n = n + (tonumber(req.args.by) or 1)
    draw()
    save()
    return { n = n }
  end)
  web.on("/reset", "write", function(req)
    n = 0
    draw()
    save()
    return { n = n }
  end)
  log("counter starts at " .. n)
end

function button(ev)
  if ev == "short" then n = 0 draw() save() end
end

function redraw() draw() end   -- the theme or the screen changed

function stop() save() end
