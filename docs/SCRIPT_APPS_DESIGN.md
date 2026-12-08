# Script apps for QuasiOS: design

Status: **steps 1, 2 and 3 done** (2026-11-28): the loader, the new flash
layout and QuasiOS-BT (Blue Radar and the script apps that use Bluetooth,
kept on the microSD) work and were tested on the board, including a refused
changed file, a power cut halfway through a copy, and the `ble` module
(the example `examples/script-apps/ble-scanner` found devices nearby).
Section 9 describes what was built. Not there yet: connecting to Bluetooth
devices (GATT) from a script.

**Step 1 done** (2026-11-26): the interpreter, the sandbox, the
frame page, installing from the NAS, the example `examples/script-apps/counter`.
Tested on the board: sandbox escapes (io, os, dofile, require, debug,
string.dump, bytecode, paths outside data/) are blocked, the RAM limit and the
time limits stop the app and never the board. The open questions in section 11
use the proposed defaults until the owner decides otherwise.
The part meant for app developers will also go into `docs/APP_DEVELOPMENT.txt`.

---

## 1. Goal

- **QuasiPC's own apps** (NAS, Clock, Numerini, Vault...) stay in the firmware:
  fast, complete, with access to everything.
- **Apps made by others** are folders on the microSD: a script, a web page and a
  description file. They are installed without rebuilding the firmware.
- A script can do **only what the system allows**: no accounts, passwords,
  Wi-Fi settings, Vault or other apps' files.
- Apps that use **Bluetooth** run on one shared firmware kept on the microSD
  (QuasiOS-BT), used by all of them (steps 2 and 3, section 9).

## 2. The three steps

| Step | What | Changes the flash layout? | Useful on its own? |
|---|---|---|---|
| **1** | Interpreter in QuasiOS, script apps without Bluetooth | No | Yes |
| **2** | Loader + new flash layout | Yes (the internal file memory is wiped, after being copied to the microSD) | Yes: about 1.1 MB free for QuasiOS |
| **3** | QuasiOS-BT on the microSD, Blue Radar rewritten as a script | No | Yes |

This document describes **step 1** in detail and steps 2 and 3 in short.

## 3. The language

Proposed: **Lua 5.4**.

| | Lua 5.4 | Berry |
|---|---|---|
| How well known | Very (games, mods, routers, editors) | Little (made for microcontrollers, used by Tasmota) |
| Flash (estimate) | 150-200 KB | 60-100 KB |
| RAM at start (estimate) | 20-30 KB | 5-10 KB |
| Documentation and tutorials | Plenty | Few |
| Syntax | `if x then ... end` | Python-like |

With about 430 KB free today, Lua fits. For a public project what counts is how
many people already know it: so Lua. Berry would be the right choice only if
the flash were very tight.

Lua is built with 32-bit integers and 32-bit floats (`LUA_32BITS`): the
ESP32-C6 has no floating-point unit, so this is faster and uses less RAM.
Integers (counters, times in seconds) stay exact up to about 2 billion; floats
have about 7 significant digits.

**Speed:** a script is 30-100 times slower than firmware code. Fine for user
interfaces, text, lists, clocks and simple games, because the drawing
functions are native and fast. Not for heavy maths or decoding audio/video.

## 4. An app on the microSD

```
/.sys/apps/<id>/
    app.json        description (required)
    main.lua        the script (required)
    page.html       the phone page (optional)
    *.lua *.css *.js *.png *.jpg *.webp *.svg *.txt   other files of the app (optional)
    data/           the app's data: the ONLY folder it can write to
```

- The folder is hidden inside `/.sys`, like the other system files.
- A script app's `id` can't be the same as a built-in app's: the system refuses
  to install it.
- Version 1: no subfolders other than `data/`; at most 64 files, 16 MB each,
  32 MB in all (`.wasm` and `.mjs` allowed: WebAssembly that the page runs on the
  phone or PC; since 1.0.4 also fonts, `.ttf` `.otf` `.woff2`, and `.bin` data such as a model). Until QuasiOS 1.0.3 the limit was 32 files, 1 MB each, 4 MB in all:
  raised in 1.0.4 for apps that carry big libraries or models (PDF Tools: pdf.js,
  OCR). The board writes and serves the files in pieces, so their size costs
  microSD space, not RAM.

### app.json

```json
{
  "api": 1,
  "id": "weather",
  "name": "Weather",
  "version": "1.0",
  "author": "Name Surname",
  "icon": "🌦",
  "color": "#33aaff",
  "category": "Basic",
  "description": "One or two sentences shown when the user taps the app.",
  "hardware": [],
  "permissions": ["screen", "button", "web", "storage"]
}
```

- `api`: the version of the system functions the script expects. If QuasiOS is
  older, the app does not open and the user is told why.
- `id`: 2-24 characters, lowercase letters, digits and `-`.
- `icon`: an emoji, or the name of a picture among the app's files (`"icon.png"`):
  PNG, JPEG or WebP, at most 32 KB, square (96-256 px). No SVG (it can carry
  scripts). The board checks the first bytes of the file and sends it with
  `X-Content-Type-Options: nosniff` and a sandbox policy; a missing or wrong
  picture shows 🧩.
- `hardware`: the same tags as the built-in apps (`screen`, `sdcard`), checked
  when the app is opened. Every app must work without a screen: its page does
  everything (shows what the screen would show, does what the BOOT button
  does), and the board's screen is an extra. So `screen` here is almost never
  right: the `screen` permission is only the right to draw, and with no screen
  `screen.on()` is false and drawing does nothing.
- `permissions`: what the app wants to use (section 6), shown to the user
  when it is installed.
- `bluetooth` among the permissions means: the app runs on QuasiOS-BT (step 3).

## 5. What a script can use

The script defines some functions and the system calls them:

```lua
function start() end          -- when the app opens
function tick(ms) end         -- all the time; ms = milliseconds since the last call
function stop() end           -- when the app closes: save your data
function button(ev) end       -- the BOOT button: "short" or "long"
function redraw() end         -- the theme or the screen changed: draw again
```

A `web.on` handler gets `req = {path, method, level, args = {...}, body}` and
returns a table (sent as JSON), a text, or `status, type, body`. The page
calls it through `/app/qa.js`: `qa.get(path, args)`, `qa.post(path, body,
args)`, `qa.toast(text, isError)`.

System modules, each one available only with its permission:

| Module | Functions (examples) | Permission |
|---|---|---|
| `screen` | `clear([c])`, `text(s, x, y[, size, color, bg])`, `textwidth(s[, size])`, `rect`, `fill`, `line`, `pixel`, `circle(x, y, r, c[, filled])`, `rgb(r,g,b)`, `on()`, `light(percent)`, `power(on)`, `width`, `height`, the theme colours `HI FG MID DIM BLACK WHITE` | `screen` |
| `web` | `on(path, level, fn)`: answers the page's requests; `level` = `"read"` or `"write"` | `web` |
| `files` | `read(name)`, `write(name, text)`, `append`, `list()`, `remove`; **only inside `data/`** | `storage` |
| `json` | `encode(t)`, `decode(s)` | always |
| `time` | `now()` (date and time, from the phone), `millis()`, `valid()` | always |
| `log` | `log(...)` (also `print`): a message on the serial console and on the app's log page | always |
| `include` | `include("other.lua")`: runs another file of the app, returns its result | always |
| `wifi` | `scan()` starts a scan, `results()` gives `{ssid, rssi, channel}` when ready (nil while scanning) | `wifi-scan` |
| `ble` | `scan([s], [active])`, `scanning()`, `results()` (`{address, rssi, name, txpower, manufacturer, uuid}`), `advertise(name, [hex])`, `stop()` | `bluetooth` (runs on QuasiOS-BT) |
| `pins` | `list()`, `mode(p, "in"/"pullup"/"pulldown"/"out")`, `write(p, v)`, `read(p)`, `adc(p)` (mV), `pwm(p, duty 0-255[, Hz])`, `i2c(sda, scl[, kHz])` (software I2C, up to 400), `i2cwrite(addr, bytes)`, `i2cread(addr, n[, bytes first])`, `i2cscan()`, `spi(sck, mosi)`, `spiwrite(bytes[, times])` (software SPI, write only); only the pins the board leaves free (`src/board.h`), all released when the app stops | `pins` |
| `lan` | `wake(mac)` (Wake-on-LAN), `up(ip)` (true / false / nil: checked in the background while asked), `mac(ip)` (from the ARP table, nil: ask again), `macok(text)`, `info()` → `{home, ip, mask}`; nothing waits (example: `examples/script-apps/wake-pc`) | `lan` |
| `qa.fs` (the page, not the script) | `list(dir)`, `get(path)` (a Blob), `put(path, data[, overwrite])`, `rm(path)`: the user's files on the microSD, straight from the card, never `/.sys`; writing needs "can edit". HTTP: `/app/fs/list?d=`, `/app/fs/get?p=`, `POST /app/fs/rm?p=`, `POST /app/fs/put/<token>/<size>/<0|1>/<path>` | `files` |

A complete example: a counter on the screen, with a button on the phone.

```lua
local n = 0

function start()
  n = tonumber(files.read("count.txt") or "0") or 0
  draw()
  web.on("/add", "write", function(req)
    n = n + 1
    draw()
    return 200, "application/json", json.encode({ n = n })
  end)
end

function draw()
  screen.clear()
  screen.text(tostring(n), 10, 20, 4, screen.HI)
end

function button(ev) if ev == "short" then n = 0 draw() end end
function stop() files.write("count.txt", tostring(n)) end
```

## 6. Security

Apps made by others are code nobody can vouch for. The rules:

**In the script**
- Lua without the `io`, `os`, `debug` and `package` modules: they would let a
  script read any file or get out of its cage. `load` takes text only, never
  precompiled bytecode (which can crash the interpreter).
- **RAM limit** per app: 96 KB. Over the limit, the app is stopped with a clear
  message, and the system is not affected.
- **Time limit:** every call (`tick`, a `web.on` handler...) must finish within
  50 ms, otherwise the app is stopped. So the Wi-Fi and the web server never
  freeze.
- Files: only in its own `data/` folder, up to 8 MB. Names are checked: no
  `..`, `/` or control characters.

**In the web page** (the most delicate part)

If another person's page ran like ours, its JavaScript could use the user's
login to call the system functions (settings, accounts...). To prevent that:
- The system serves a "frame" page of its own: title bar, the big "Close app"
  button, log in. Inside it, the app's page runs in an **isolated box**
  (`iframe sandbox` + the header `Content-Security-Policy: sandbox`).
- Inside the isolated box the page has no access to the login cookie and can't
  call `/os/*`: it can talk **only** to its script's routes, under
  `/app/api/*`, with a temporary token the frame hands to it.
- Every answer under `/app/` carries the same sandbox header: even if someone
  opens such a URL directly, it still runs isolated.
- The board refuses logged-in requests coming from an isolated page (the
  browser marks them `Origin: null`), except those to `/app/api/*`.
- The script's routes already get the user's level (guest, user, master):
  `level = "write"` means guests are turned away.

**At installation**
- Only the master can install or remove apps.
- Before installing, the page shows the name, the author and the permissions
  asked for, in plain words, e.g. "This app wants to: draw on the screen, keep
  its own files, scan Wi-Fi networks".

## 7. Installing an app

1. NAS -> Apps -> Tools -> **App Installer** -> choose the app's **.zip** file (or its
   folder, or its files) on the phone or the PC. The zip is opened by the phone's
   browser, so the board needs no unzip code and no extra RAM.
2. The board checks `app.json`, the names and the sizes, and shows the
   permissions; the master confirms.
3. The app appears with the others, in its category, with a small mark that
   tells it apart from the built-in ones.

Or: copy the folder into `/.sys/apps/` over the USB cable (USB Transfer) or with a
card reader on the PC. The first
time it is opened, the system checks it and asks to confirm the permissions.

Removing: NAS -> Apps -> Tools -> **App Uninstaller** (master only), choosing
whether to keep its data. The app's own card has only Back and Open; the
master's **App Developer** tool opens the folder of each app (`/.sys/apps/<id>/`).

## 8. Errors and developer tools

- A script error: the screen shows "app error" and the line, the phone shows
  the message, and the error goes to `/.sys/logs/<id>.log`. The system goes
  back to the NAS only when the user asks, so a developer sees the error.
- The app's frame has a **Log** panel: the `log()` messages and the errors,
  live, plus the RAM the app is using.
- **Reload** button: reloads the script without reinstalling it.
- Opening and closing live, without a reboot, like the built-in apps.

## 9. Steps 2 and 3, in short

### Step 2: loader and new flash layout (done)

| Area | Before | Now |
|---|---|---|
| Loader (`factory`, never rewritten) | - | 448 KB (it uses 367 KB) |
| Program slot (`app0`) | 2.75 MB | **3 MB**: QuasiOS 1.89 MB then (2.14 MB in December 2026, with Share, Space, Gallery and Music: about **1 MB free**) |
| Internal file memory | 1.1 MB | 448 KB |
| Settings, accounts (NVS) | unchanged | unchanged |

- QuasiOS keeps a copy of itself in `/.sys/runtime/quasios.bin`, written when
  Blue Radar opens for the first time with a new QuasiOS version; its SHA-256
  is kept in the internal NVS.
- Opening Blue Radar: about 19 s (QuasiOS checks quasios-bt.bin, saves itself
  if needed, restarts into the loader, which copies 1.7 MB). Closing: about 16 s.
- **Power lost halfway**: the slot is not valid, the chip starts the loader,
  which does the copy again (tested).
- **A file changed on the card** (even one byte, same size): refused, the board
  carries on with what it has (tested).
- Worst case (microSD lost while Blue Radar is open): Blue Radar keeps running
  and says it can't go back; QuasiOS can always be flashed again from a PC.
- The flash wears about 2 MB per switch: tens of thousands of switches.

### Step 3: QuasiOS-BT (done)

```
/.sys/runtime/
    quasios-bt.bin      QuasiOS-BT: Blue Radar + Bluetooth + Wi-Fi + web server (1.7 MB)
    quasios.bin         the copy of QuasiOS (the way back)
```

- Built from the same sources (`pio run -e bt`, `-DQUASIOS_BT`), with only Blue
  Radar in its table; any "close" goes back to QuasiOS through the loader.
- QuasiOS accepts only the quasios-bt.bin built together with it (fingerprint
  in `src/bt_hash.cpp`). It can be installed from the NAS page (Apps > Blue
  Radar) or copied to the card.
- Script apps with the `bluetooth` permission also run on QuasiOS-BT, which
  carries the Lua interpreter and the `ble` module: QuasiOS saves which app to
  start, hands over to the loader, and QuasiOS-BT starts that app instead of
  Blue Radar. Closing it goes back to QuasiOS (the NAS). Developers write the
  script and use `ble.*`: nothing to compile. Example: `examples/script-apps/ble-scanner`.
- `ble` today: scan (passive or active), results with name, signal, TX power,
  manufacturer data and service UUID; advertise as a beacon. Connecting to a
  device (GATT read/write/notify) is the next step.

## 10. Cost (measured)

| | Flash | RAM while a script app runs |
|---|---|---|
| Lua interpreter (built with `-Os`) | ~141 KB | ~12 KB at start |
| QuasiOS side (host, frame page, install) | ~55 KB | - |
| A script app (limit) | - | up to 96 KB (Counter: 14 KB) |
| Free heap with a script app running | - | ~210 KB |

The whole firmware is now built with `-Os`: the real image went from 2.96 MB
(with Lua, at the default optimisation) to **2.20 MB**, so about **670 KB stay
free** in the 2.75 MB slot even with Bluetooth inside. PlatformIO's "Flash: %"
leaves out `.eh_frame` (~300 KB): `tools/checksize.py` checks the real image.
(Before step 2. With step 2 QuasiOS has no Bluetooth: 1.89 MB in a 3 MB slot then, 2.14 MB in December 2026.)

## 11. Open questions (defaults in use until decided)

| # | Question | Default in use |
|---|---|---|
| 1 | Language: Lua or Berry? | Lua 5.4 |
| 2 | Where apps live: hidden `/.sys/apps/` or visible `/Apps/`? | `/.sys/apps/` |
| 3 | Who installs: only the master, or users too? | Only the master |
| 4 | Limits per app: 96 KB of RAM, 8 MB of files? | Yes |
| 5 | Access to the user's files: version 1 only `data/`; later a "read your files" permission, with confirmation? | The script: only `data/`. The page: the `files` permission (everything but `/.sys`), shown when installing |
| 6 | Internal file memory in step 2: keep ~0.3 MB, or none? | To decide at step 2 |
| 7 | A name for the app system (e.g. "QuasiApps") | "script apps" |
