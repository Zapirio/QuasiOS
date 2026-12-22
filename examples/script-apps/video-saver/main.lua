-- Video Saver: saves a video or its audio from YouTube, TikTok, OK.ru (and the other sites yt-dlp knows) on the
-- QuasiPC's microSD or on the computer. The board only keeps the list of the links asked
-- ("jobs") and how they are going: the work is done by a COMPUTER (Windows, macOS, Linux) that
-- runs the helper quasi_saver.py with yt-dlp. The helper logs in like a person, takes this app's
-- key (/app/token), asks the next job here (/h/next), tells how it goes (/h/up) and puts the
-- file straight on the microSD (/app/fs/put): the file never passes through this script.
-- Phones and tablets can open the page and add links, but only a computer saves them.
local jobs, nextId = {}, 1
local helper = { at = -1, name = "", ver = "", ytdlp = "", ffmpeg = false }
local MAXJ = 20

local function now() return time.millis() end
local function save()   -- the links still to do survive a restart of the app
  local keep = {}
  for _, j in ipairs(jobs) do
    if j.st == "wait" or j.st == "work" then
      keep[#keep + 1] = { id = j.id, url = j.url, kind = j.kind, q = j.q, fmt = j.fmt, dest = j.dest, dir = j.dir }
    end
  end
  files.write("jobs.json", json.encode({ next = nextId, jobs = keep }))
end
local function find(id)
  for i, j in ipairs(jobs) do if j.id == id then return j, i end end
end
local function helperOn() return helper.at >= 0 and now() - helper.at < 15000 end

-- ------------------------------------------------------------------ the screen
local dirty, shown = true, ""
local function draw()
  if not screen.on() then return end
  local W, H = screen.width, screen.height
  local k = H >= 150 and 2 or 1
  local cur
  for _, j in ipairs(jobs) do if j.st == "work" then cur = j break end end
  local waiting = 0
  for _, j in ipairs(jobs) do if j.st == "wait" then waiting = waiting + 1 end end
  local line1, line2, pct
  if cur then
    line1 = (cur.step == "up" and "TO THE SD" or cur.step == "conv" and "CONVERTING" or "DOWNLOADING")
    line2 = (cur.title ~= "" and cur.title or cur.url):upper()
    pct = cur.p or 0
  elseif not helperOn() then
    line1, line2 = "NO COMPUTER", "START QUASI_SAVER.PY ON A PC"
  else
    line1, line2 = "READY", (helper.name ~= "" and ("PC: " .. helper.name:upper()) or "")
  end
  local key = line1 .. "|" .. line2 .. "|" .. tostring(pct) .. "|" .. waiting
  if key == shown and not dirty then return end
  shown, dirty = key, false
  screen.clear(screen.BLACK)
  screen.text("VIDEO SAVER", 1, 1, k, screen.DIM)
  if waiting > 0 then
    local w = "+" .. waiting
    screen.text(w, W - screen.textwidth(w, k) - 1, 1, k, screen.DIM)
  end
  local s = 3 * k
  while s > 1 and screen.textwidth(line1, s) > W - 4 do s = s - 1 end
  screen.text(line1, 2, 12 * k, s, screen.FG)
  local cols = (W - 4) // (6 * k)
  screen.text(line2:sub(1, cols), 2, 12 * k + 8 * s + 4 * k, k, screen.DIM)
  if pct then
    local y, h = H - 10 * k, 8 * k
    screen.rect(1, y, W - 2, h, screen.DIM)
    screen.fill(2, y + 1, math.floor((W - 4) * math.min(100, pct) / 100), h - 2, screen.FG)
  end
end

-- ------------------------------------------------------------------ the app
function start()
  local s = files.exists("jobs.json") and json.decode(files.read("jobs.json") or "")
  if type(s) == "table" then
    nextId = tonumber(s.next) or 1
    for _, j in ipairs(s.jobs or {}) do
      j.st, j.p, j.step, j.title, j.err, j.out = "wait", 0, "", "", "", ""   -- one at work when the app stopped: again
      jobs[#jobs + 1] = j
    end
  end
  dirty = true
  draw()
end

function tick(ms)
  -- a job "at work" whose computer went silent goes back in the queue
  for _, j in ipairs(jobs) do
    if j.st == "work" and now() - (j.at or 0) > 120000 then j.st, j.p, j.step = "wait", 0, ""; dirty = true end
  end
  draw()
end
function redraw() dirty = true; draw() end

local function view(j)
  return { id = j.id, url = j.url, kind = j.kind, q = j.q, fmt = j.fmt, dest = j.dest, dir = j.dir, st = j.st,
           step = j.step, p = j.p, title = j.title, err = j.err, out = j.out, size = j.size }
end

-- the page
web.on("/state", "read", function(req)
  local list = {}
  for i = #jobs, 1, -1 do list[#list + 1] = view(jobs[i]) end
  return { helper = { on = helperOn(), name = helper.name, ver = helper.ver, ytdlp = helper.ytdlp, ffmpeg = helper.ffmpeg,
                      ago = helper.at >= 0 and (now() - helper.at) // 1000 or -1 },
           jobs = list }
end)

web.on("/add", "write", function(req)
  local a = json.decode(req.body or "") or {}
  local url = tostring(a.url or ""):gsub("^%s+", ""):gsub("%s+$", "")
  if not url:match("^https?://[%w%.%-]+") or #url > 500 then return 400, "text/plain", "Paste a link that starts with https://" end
  local kind = a.kind == "audio" and "audio" or "video"
  local q = tostring(a.q or "720")
  if not ({ best = 1, ["2160"] = 1, ["1440"] = 1, ["1080"] = 1, ["720"] = 1, ["480"] = 1, ["360"] = 1 })[q] then q = "720" end
  local fmt = kind == "audio" and (a.fmt == "m4a" and "m4a" or "mp3") or "mp4"
  local dest = a.dest == "pc" and "pc" or "sd"
  local dir = tostring(a.dir or "")
  if dest == "sd" then
    if dir == "" then dir = kind == "audio" and "/Music" or "/Videos" end
    if not dir:match("^/") or dir:find("%.%.") or dir:match("^/%.sys") or #dir > 120 then return 400, "text/plain", "The folder on the SD is not right" end
  end
  local n = 0
  for _, j in ipairs(jobs) do if j.st == "wait" or j.st == "work" then n = n + 1 end end
  if n >= MAXJ then return 409, "text/plain", "There are already " .. MAXJ .. " links waiting" end
  -- finished ones beyond the last 20 leave the list
  while #jobs >= 40 do
    local gone = false
    for i, j in ipairs(jobs) do if j.st ~= "wait" and j.st ~= "work" then table.remove(jobs, i) gone = true break end end
    if not gone then break end
  end
  jobs[#jobs + 1] = { id = nextId, url = url, kind = kind, q = q, fmt = fmt, dest = dest, dir = dir, st = "wait", p = 0, step = "",
                      title = "", err = "", out = "" }
  nextId = nextId + 1
  save()
  dirty = true
  return { ok = true }
end)

web.on("/cancel", "write", function(req)
  local j = find(tonumber(req.args.id or "") or -1)
  if not j then return 404, "text/plain", "Not in the list" end
  if j.st == "wait" or j.st == "work" then j.st, j.err = "stop", "Stopped" end
  save()
  dirty = true
  return { ok = true }
end)

web.on("/clear", "write", function(req)   -- the finished ones leave the list
  local keep = {}
  for _, j in ipairs(jobs) do if j.st == "wait" or j.st == "work" then keep[#keep + 1] = j end end
  jobs = keep
  return { ok = true }
end)

-- the computer's helper (quasi_saver.py)
web.on("/h/next", "write", function(req)
  local a = req.args
  helper.at, helper.name, helper.ver = now(), tostring(a.name or ""):sub(1, 32), tostring(a.v or ""):sub(1, 12)
  helper.ytdlp, helper.ffmpeg = tostring(a.yd or ""):sub(1, 16), a.ff == "1"
  if a.busy == "1" then return { none = true } end
  for _, j in ipairs(jobs) do
    if j.st == "wait" then
      j.st, j.at, j.p, j.step, j.err = "work", now(), 0, "dl", ""
      dirty = true
      return view(j)
    end
  end
  return { none = true }   -- (an empty table would be sent as [])
end)

web.on("/h/up", "write", function(req)
  local a = json.decode(req.body or "") or {}
  helper.at = now()
  local j = find(tonumber(a.id) or -1)
  if not j then return { cancel = true } end
  if j.st ~= "work" then return { cancel = true } end   -- stopped from the page
  j.at = now()
  if a.title then j.title = tostring(a.title):sub(1, 120) end
  if a.step then j.step = tostring(a.step):sub(1, 8) end
  if a.p then j.p = math.max(0, math.min(100, math.floor(tonumber(a.p) or 0))) end
  if a.size then j.size = tonumber(a.size) end
  if a.done then j.st, j.out, j.p = "done", tostring(a.out or ""):sub(1, 240), 100; save() end
  if a.err then j.st, j.err = "err", tostring(a.err):sub(1, 200); save() end
  dirty = true
  return { ok = true }
end)
