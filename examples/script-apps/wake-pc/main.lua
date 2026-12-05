-- Wake PC: turns on the computers of the home network (Wake-on-LAN).
-- The list (name, MAC, IP) is the master's, in data/pcs.json; waking needs "can edit".
-- The board does the network part (the "lan" permission): lan.wake(mac) sends the magic
-- packet, lan.up(ip) says whether the PC answers (checked in the background while the
-- page asks), lan.mac(ip) reads a PC's MAC address once it has answered.

local MAX = 16
local pcs = {}            -- { n = name, mac = "AA:BB:...", ip = "192.168.1.20" or "" }
local last = ""           -- what the screen says under the title

local function save() files.write("pcs.json", json.encode(pcs)) end

local function draw()
  if not screen.on() then return end
  local W, H = screen.width, screen.height
  local k = H >= 150 and 2 or 1
  screen.clear(screen.BLACK)
  local t = "WAKE PC"
  local sz = 3 * k
  while sz > 1 and screen.textwidth(t, sz) > W - 4 do sz = sz - 1 end
  screen.text(t, (W - screen.textwidth(t, sz)) // 2, H // 2 - 9 * sz, sz, screen.HI)
  local sub = #pcs == 0 and "open it on your phone" or (#pcs .. (#pcs == 1 and " PC" or " PCs"))
  screen.text(sub, (W - screen.textwidth(sub, k)) // 2, H // 2 + 2 * k, k, screen.MID)
  if last ~= "" then
    local s = last
    while #s > 1 and screen.textwidth(s, k) > W - 4 do s = s:sub(1, -2) end
    screen.text(s, (W - screen.textwidth(s, k)) // 2, H // 2 + 14 * k, k, screen.FG)
  end
end

local function clean(s, max) s = tostring(s or ""):gsub("[%c]", " "):gsub("^%s+", ""):gsub("%s+$", "") return s:sub(1, max) end
local function okIp(s)
  if s == "" then return true end
  local a, b, c, d = s:match("^(%d+)%.(%d+)%.(%d+)%.(%d+)$")
  if not a then return false end
  for _, x in ipairs({ a, b, c, d }) do if tonumber(x) > 255 then return false end end
  return true
end

local function list(req)
  local out, can = {}, req.level ~= "read"
  if can then
    for i, p in ipairs(pcs) do
      local up = -1
      if p.ip ~= "" then local u = lan.up(p.ip) if u ~= nil then up = u and 1 or 0 end end
      out[i] = { n = p.n, mac = p.mac, ip = p.ip, up = up }
    end
  end
  return { master = req.level == "master", wake = can, home = lan.info().home, pcs = out }
end

function start()
  local t = files.read("pcs.json")
  if t then
    local ok, v = pcall(json.decode, t)
    if ok and type(v) == "table" then for _, p in ipairs(v) do if #pcs < MAX and p.n and p.mac then pcs[#pcs + 1] = { n = p.n, mac = p.mac, ip = p.ip or "" } end end end
  end
  draw()

  web.on("/list", "read", list)

  web.on("/wake", "write", function(req)
    local p = pcs[tonumber(req.args.i or "")]
    if not p then return 404, nil, "No such PC" end
    local ok, e = lan.wake(p.mac)
    if not ok then return 500, nil, "Couldn't send: " .. tostring(e) end
    last = "woke " .. p.n
    draw()
    log("wake-up sent to " .. p.n)
    return "Wake-up sent to " .. p.n
  end)

  web.on("/set", "master", function(req)          -- add (i=0) / change / remove (del=1)
    local a, i = req.args, tonumber(req.args.i or "") or 0
    if a.del == "1" then
      if not pcs[i] then return 404, nil, "No such PC" end
      table.remove(pcs, i)
    else
      local n, ip, mac = clean(a.n, 40), clean(a.ip, 15), lan.macok(a.mac or "")
      if n == "" then return 400, nil, "Give it a name (up to 40 letters)" end
      if not mac then return 400, nil, "The MAC address is like 1A:2B:3C:4D:5E:6F" end
      if not okIp(ip) then return 400, nil, "The IP address is like 192.168.1.20 (or leave it empty)" end
      local p = { n = n, mac = mac, ip = ip }
      if pcs[i] then pcs[i] = p
      elseif #pcs >= MAX then return 409, nil, "At most " .. MAX .. " PCs"
      else pcs[#pcs + 1] = p end
    end
    save()
    draw()
    return list(req)
  end)

  web.on("/mac", "master", function(req)          -- the MAC from the IP (the PC must be on); ask again until it comes
    local ip = clean(req.args.ip, 15)
    if ip == "" or not okIp(ip) then return 400, nil, "Type the PC's IP address first" end
    local m = lan.mac(ip)
    if not m then return 202, nil, "" end
    return m
  end)
end

function redraw() draw() end
