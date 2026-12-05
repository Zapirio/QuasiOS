-- BLE Scanner: an example of a script app that uses Bluetooth (the ble module).
-- Apps with the "bluetooth" permission run on QuasiOS-BT: opening and closing
-- them takes about 20 seconds (the board loads QuasiOS-BT from the microSD).

local devices = {}       -- the last scan, strongest first
local scans = 0
local beacon = false
local nextScan = 0

local function draw()
  screen.clear()
  screen.text("BLE  " .. #devices .. " devices", 2, 2, 1, screen.HI)
  if beacon then screen.text("beacon on", screen.width - screen.textwidth("beacon on", 1) - 2, 2, 1, screen.MID) end
  for i = 1, math.min(#devices, (screen.height - 14) // 10) do
    local d = devices[i]
    local label = d.name or d.address
    screen.text(string.format("%4d %s", d.rssi, label):sub(1, screen.width // 6), 2, 4 + i * 10, 1, i == 1 and screen.FG or screen.MID)
  end
end

function start()
  ble.scan(5)
  draw()
  web.on("/list", "read", function(req)
    return { scans = scans, scanning = ble.scanning(), beacon = beacon, devices = devices }
  end)
  web.on("/beacon", "write", function(req)
    if req.args.on == "1" then
      ble.advertise(req.args.name ~= "" and req.args.name or "QuasiPC", "ffff5150")   -- 0xffff = test id, then "QP"
      beacon = true
    else
      ble.stop()
      beacon = false
    end
    draw()
    return { beacon = beacon }
  end)
end

function tick(ms)
  local r = ble.results()
  if r then                            -- a scan finished
    table.sort(r, function(a, b) return a.rssi > b.rssi end)
    devices = r
    scans = scans + 1
    nextScan = time.millis() + 3000
    draw()
    log("scan " .. scans .. ": " .. #r .. " devices")
  end
  if not ble.scanning() and nextScan > 0 and time.millis() > nextScan then
    nextScan = 0
    ble.scan(5)
  end
end

function redraw() draw() end
function stop() ble.stop() end
