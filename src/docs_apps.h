// The developer guide "How to make an app for QuasiOS", kept in flash gzip-compressed.
// Served at /os/docs/apps (Settings > Screen & board > System has the link) and
// copied by the NAS to the microSD as /docs/app-development.txt. The build writes
// it to docs/APP_DEVELOPMENT.txt in the project too (tools/gzpages.py): edit it
// HERE only.
#pragma once

static const char DOC_APPS[] PROGMEM = R"DOC(HOW TO MAKE AN APP FOR QuasiOS
==============================

QuasiOS runs on the QuasiPC board (ESP32-C6, small SPI LCD or e-ink screen,
microSD); other boards can be added with a profile (see 11).
It runs ONE process at a time. The default process is the NAS (named "QuasiOS");
every other process is an "app" that gets the board while it runs: its RAM,
the screen, the BOOT button, the web server on port 80.
A few system services stay on behind the app, small and outside your code:
the paired boards (ESP Server: their logs and files, HTTP and ESP-NOW), and,
behind apps that declare PF_BGFILES, the network drive (see 2).

The user opens apps from the NAS web page (Apps button). Opening or closing
an app normally happens live, in about 2 seconds, without a reboot: the Wi-Fi
stays up and phones stay connected.
Tapping an app's tile shows its card: icon, name, description (and, for
script apps, version, author and permissions) and only two buttons, Back and
Open. Nothing else: no "files" or "remove" button on the card, so don't write
help that sends the user there. The master has two tools for that, in
Apps > Tools:
  App Uninstaller  removes a script app (with its data, or keeping them)
  App Developer    opens the folder where each app keeps its data and files
                   (/.sys/apps/<id>/ ...): handy while making an app
Only the master sees /.sys (the system's folder): other users can't open an
app's data from the NAS or the network drive. Your app reaches its own files
itself (files.* in a script app, appFS()/appDir() in a built-in one).
Which apps a user may open is set by the master (Settings > Accounts, the
puzzle button next to each user): while your app runs, the others get a
lock page instead of it.


1. THE FILES
------------
  src/kernel.h      hardware and shared services (screen, storage, Wi-Fi,
                    accounts, web server, helpers)
  src/app_common.h  helpers for apps: web page shell, phone clock, LCD text
  src/os.h          the process table PROCS, boot, main loop, switching
  src/main.cpp      includes every process
  src/proc_*.h      one file per process (look at proc_clock.h)

To add an app:
  a) write src/proc_myapp.h with a namespace and the functions below;
  b) #include "proc_myapp.h" in main.cpp (before os.h);
  c) add a line to PROCS in os.h.


2. THE PROCESS TABLE ENTRY
--------------------------
  {"myapp", "My App", "&#127775;", "One or two sentences shown when the user taps the app.",
   2, "#ffffff", SVC_SD | SVC_MDNS, 2,
   myapp::start, myapp::tick, myapp::stop, myapp::redraw, nullptr, myapp::button,
   "Basic", 0, 0},

  id        short lowercase id, also used for its data folder and on the
            serial console ("run myapp")
  name      shown to the user
  icon      an HTML entity (emoji), shown on the tile
  desc      description, shown only after the user taps the tile
  theme     colour of the LCD for this app: index in THEMES (kernel.h);
            -1 = the user's own theme
  color     the same colour for the web page ("#rrggbb")
  needs     services the app uses (SVC_*, see 3)
  files     how many files the app keeps open at the same time
  start     called once: register the web routes, allocate, start hardware
  tick      called continuously from the main loop
  stop      called before another process starts: save, then FREE EVERYTHING
  redraw    repaint the LCD (after a theme / brightness change); may be null
  yieldScreen  the system is about to draw (test pattern): stop using the
            LCD; may be null
  button    BOOT button events (BTN_SHORT, BTN_LONG); may be null.
            Holding BOOT for 3 s always goes back to the NAS.
  cat       group on the apps page, shown in this order: Basic, Office,
            Connections, File management, Tools, then any new name (a new
            name makes a new group); Games always last
  hw        hardware the app can't work without (HW_*, see 4)
  flags     PF_BGFILES: the app is light and draws nothing all the time, so
            the network drive (WebDAV) and the download links can stay on
            behind it. During a long transfer tick() is still called every
            32 KB. Leave 0 for games, animations, anything timing-critical.
            PF_EINK: the app also draws on e-ink screens (see 4). Combine
            flags with |.


3. SERVICES (needs)
-------------------
  SVC_SD      microSD card
  SVC_LFS     internal flash file system (also the fallback without a card)
  SVC_MDNS    the board's name on the network (quasipc.local)
  SVC_NTP     clock from the internet (when on the home Wi-Fi)
  SVC_BLE     Bluetooth. The Bluetooth stack (~410 KB) is NOT inside
              QuasiOS: a Bluetooth app is built into QuasiOS-BT, a second
              firmware kept on the microSD (/.sys/runtime/quasios-bt.bin)
              that the loader copies into the program slot when the app
              opens (~20 s; see src/runtime.h and docs/SCRIPT_APPS_DESIGN.md).
              Today QuasiOS-BT holds Blue Radar only.
  SVC_OWNNET  the app sets up the Wi-Fi by itself (no hotspot, no captive
              portal from the system): also a reboot

Services are started when needed and stay on after a live switch.


4. HARDWARE (hw)
----------------
The same firmware runs on boards with or without a screen or a card. Declare
what the app really can't do without; the system checks it when the user
tries to open the app and tells them what is missing.
  HW_SDCARD   a microSD card must be in (e.g. Phone to SD, Vault)
  HW_SCREEN   the LCD must be connected: avoid it (see below)
  0           works anywhere
Every app works without a screen. The board's screen is an extra; the app's
web page must be enough to do everything: see it, change it, play it. A
part that only makes sense on the screen is either shown on the page
instead, or left out when there is no screen (hidden on the page, skipped
by the BOOT button), never left there doing nothing:
  Text to screen  shown on the page: the text moving as on the board, and
                  "Full screen" makes a phone, tablet or TV the sign
  Clock           the clock face (the time, big on the screen) is left out;
                  the timer and the stopwatch work on the page, the timer
                  rings on the phone
  Dino Dash       the game runs in the page, on a canvas
  the games       on the phone, or on the board's screen with the phone as
                  joypad (they ask; with no screen, the phone only)
  Blue Radar, Noticine...  only ever seen on the page
  the NAS page    the screen settings and "Show on the board screen" are
                  hidden
The same goes for the BOOT button: whatever it does, the page can do too.
Tell the page whether there is a screen (e.g. "scr":0 in the app's JSON,
from hasScreen) and let it take over. Drawing is harmless: with no screen
every call goes to a "null" display. Check hasScreen to skip work you don't
need. Test the app with the screen unplugged (or "lcd" off in the web
settings) before calling it done.

E-ink screens (einkMode is true). Nothing to do for most apps: the system
shows the app's name on the paper, and the app sees screenOn = false (and a
null display), so it skips its drawing. An app that wants the paper declares
PF_EINK in flags; then:
  * it draws as usual (same gfx calls, same W and H);
  * colours become inks: bright = black ink, dark = white paper (so the
    usual light-on-black drawing reads right), red-ish and yellow-ish = red
    or yellow ink if the panel has it, other colours = black;
  * the system refreshes the paper once the picture has stayed still for
    1.5 s, at most every 5 s (15 s with a colour panel): draw only when
    something changes, no animations;
  * a refresh takes seconds and the picture stays with no power.


5. RULES
--------
  * stop() must free everything start() allocated (malloc, new, vectors,
    open files, Bluetooth, timers). The next process starts in the same RAM.
    Web routes and handlers are freed by the system (the web server is
    rebuilt), so don't keep pointers to them.
  * Keep every tick() short (well under 50 ms): the web server and the
    Wi-Fi run in the same loop. Split long work into small steps.
  * Free heap with the NAS stopped: about 230 KB. Big buffers only while used.
  * Keep the app's own data in a hidden folder:
      appDir("myapp")  ->  /.sys/apps/myapp
      appMkdirs(dir), appCanSave(), appFS() (the card, or the internal
      memory without a card), mkdirs(fs, path)
    Files meant for the user (photos, exports) may go to a visible folder.
  * Settings: an NVS namespace of your own (prefs.begin("myapp", ...)).
  * Before writing a file the user sends (an upload), check that it fits:
    storeRoom(store, bytes) (false: answer 507 with roomMsg(bytes)). A card
    that fills up half-way leaves a broken upload and a confused user.
  * File dates: until the clock is set (clockValid()), the board dates the
    files from the last time it knew (app_common.h, "file dates without a
    clock"): they always grow, so "size + date" is a good key for a cache
    of a file (thumbnails, tags). Never use them for anything that needs
    the real time: check clockValid().
  * Everything the user sees is in English.


6. THE WEB PAGE
---------------
Register "/" for your page and /api/... routes for its data. Every page gets
the shared shell: a title bar with log in and a big "Close app" button,
toasts, dialogs and the phone's clock:

  <link rel="stylesheet" href="/os/app.css?1">
  <body style="--acc:#ffffff"> ... your page ...
  <script src="/os/app.js?1"></script>
  <script> shell('My App').then(load); </script>

  shell(name)          title bar; also sets the board clock from the phone
  post(url, quiet)     POST, shows the answer as a toast, null on error
  getj(url)            GET JSON (throws 'auth' if not allowed)
  dlg(title, html, okLabel)  in-page dialog; resolves to {inputId: value}
  toast(text, isError)
  esc(text)            escape text for HTML: ALWAYS use it on user data
  window.onLogin       called after the user logs in

Permissions, in every handler:
  if (!need(P_READ)) return;     // view
  if (!need(P_WRITE)) return;    // change things (the screen, files)
  if (!need(P_ADMIN)) return;    // the master only
need() answers 401/403 by itself.

Uploads: server.arg("plain") turns the body into text, so binary data needs
a RequestHandler with canRaw()/raw() (see PutHandler in proc_transfer.h).


7. THE SCREEN
-------------
  gfx (Arduino_GFX), W x H (160x80 on the usual panel), K() = 2 on panels
  150 px or taller.  Colours of the app's theme: C_HI, C_FG, C_MID, C_DIM.
  lcdStr(utf8)          text in the screen font (Italian accents included)
  lcdText(s, x, y, sx, sy, fg, bg)   text with its background (no flicker)
  lcdLine(s, y, colour) one centred line
  bigText(state, s, ...)  big text that repaints only the changed chars
  lcdRGB(0xRRGGBB)      a colour with the user's brightness and filter
  No frame buffer by default (RAM). For moving pictures use an
  Arduino_Canvas_Indexed(W, H, gfx) (W*H bytes) and flushIndexed(canvas).
  Respect screenOn: draw nothing while the screen is off. The screen saver
  counts from the last tap on a phone page: pages that load /os/app.js report
  taps by themselves (/os/tap.js: POST /os/tap with the phone's clock, at most
  every 4 s), so a dark screen wakes up and the board clock stays right.


8. SECURITY CHECKLIST
---------------------
  * Validate every argument on the board: names (no "/", "..", control
    chars), lengths, numbers, paths (safePath()).
  * Escape on the page: esc() for HTML, never put user text in onclick="..."
    strings (use indexes into an array).
  * Files written for spreadsheets (CSV): a cell must never start with
    = + - @ (see proc_numerini.h).
  * Never serve a user's file as text/html: use text/plain or a download.


9. SCRIPT APPS (NO COMPILING)
-----------------------------
Apps can also be written in Lua 5.4 and installed on the microSD, without
building the firmware. Full design: docs/SCRIPT_APPS_DESIGN.md; a complete
example: examples/script-apps/counter (with Bluetooth: ble-scanner; with the
board's pins: pin-tester and screen-tester; games: quasi-racer, iron-gloves,
viking-fury, ptero-hunt).
A game is played on the QuasiPC's screen or on the phone: the page asks
when it opens (only on the phone if the board has no screen). On the board
the game is Lua (board.lua: screen.frame/show for pictures without flicker,
30 steps a second) and the page is the joypad: it sends the keys held and
plays the sounds the board asks for. On the phone the game runs in the page,
on a <canvas>. Either way main.lua keeps the ten best scores (permission
"storage"). The four games share tools/games/retro.js (the page: screen,
joypad, sounds, high scores) and tools/games/main.lua (the board: the loop,
the joypad, initials and the table), copied into each one by
tools/games/make_games.py.

A script app is a folder (at most 64 files, 16 MB each, 32 MB in all):
  (QuasiOS 1.0.3 and older: 32 files, 1 MB each, 4 MB in all. The files
  stay on the microSD and go to the phone in pieces: big ones cost card
  space and loading time, not the board's RAM; the browser keeps them in
  its cache, and a file that didn't change is not sent again.)
  app.json    {"api":1, "id":"myapp", "name":"My App", "version":"1.0",
               "author":"...", "icon":"*", "color":"#33aaff", "category":"Basic",
               "description":"...", "hardware":[],
               "permissions":["screen","button","web","storage","wifi-scan",
                              "bluetooth","pins","files","lan","nas"]}
  main.lua    the script
  page.html   the phone page, plus .css .js .mjs .wasm .png .jpg .webp .svg
              .txt .lua .ttf .otf .woff2 .bin (.wasm: WebAssembly the page runs
              on the phone; fonts; .bin: data the page uses, e.g. a model)
  Workers     the page runs in a sandbox (its origin is "null"): a Worker
              must be a classic one made from a blob, and import()s the app's
              modules by their full address; a module Worker from a blob
              doesn't start there. E.g. (BASE = new URL('f/', location.href)):
                new Worker(URL.createObjectURL(new Blob(["import('" + BASE +
                  "work.mjs')"], {type: 'text/javascript'})))
              The files are served with CORS, so fetch(BASE + 'x.bin') and
              importScripts(BASE + 'x.js') work in it too. Examples:
              examples/script-apps/pdf-tools (PDF.js, Tesseract), image-compressor.
  "hardware"  what it can't work without: "sdcard", or "screen" (avoid it:
              as for the built-in apps, see 4, the page must do everything
              without a screen; screen.on() is false when there is none and
              drawing does nothing). The "screen" permission is only the
              right to draw, it doesn't make the screen needed.
  "icon"      an emoji ("🌦"), or the name of a picture among the app's files
              ("icon.png"): PNG, JPEG or WebP (not SVG), at most 32 KB, square,
              96-256 px. A missing or wrong picture shows 🧩. Example with a
              picture: examples/script-apps/ble-scanner.
To share it, zip the folder (e.g. counter.zip, like examples/script-apps/).
The user installs it from the NAS: Apps > Tools > App Installer > choose the
.zip (master only). The phone or computer opens the zip, shows the
permissions, and the board puts the app in /.sys/apps/<id>/ (an update keeps
the app's data). To remove it: Apps > Tools > App Uninstaller (master only;
the app's own card has only Back and Open).
Apps go on the microSD only (the internal memory is small): with no card
the installer refuses.
While developing, without Wi-Fi, from the computer's terminal over the USB
cable (QuasiOS running, the serial monitor closed):
  python3 tools/app_install.py myapp.zip       (or the folder: myapp)
It does what the App Installer does: the same checks, the files into the
upload folder /.sys/apps/.inst-<id>/, then the board's installer code
(console: appinst begin <id> ... appinst commit <id>) checks app.json and
the files, replaces the old version (its data/ stays) and approves the
permissions. Nothing is installed if a check fails. It takes the first
/dev/ttyACM* or ttyUSB*; --port to choose. The games all at once:
  python3 tools/games/make_games.py --send
After changing main.lua, install again; the app's Reload button runs the
new version.

The script defines (all optional):
  start()  tick(ms)  stop()  button("short"|"long")  redraw()
Always there:
  log(...) / print(...)   json.encode(t) json.decode(s)
  time.now() time.date([t]) time.millis() time.valid()   include("other.lua")
  sys.info()  {os, uptime (s), cpu (%), heap, heaptotal (bytes), rssi (dBm,
              0 off the home Wi-Fi), sdtotal, sdused (bytes, as the dashboard
              last counted them; 0 if not yet), mic (false: no microphone
              on the board yet)}
With a permission:
  screen   clear([c]) text(s,x,y[,size,color,bg]) textwidth(s[,size]) fill rect
           text(..., tall)       stretched upwards: size wide, tall high
                                 (as the dashboard's CPU and RAM figures);
                                 size and tall 1-32; bg = color: no
                                 background (drawn over what is there)
           width height present  the screen's size; present = false on a
                                 board with no screen
           line pixel circle(x,y,r,c[,filled]) rgb(r,g,b) on()
           light(percent 1-100)  the backlight while the app runs (the
                                 user's setting comes back when it closes)
           power(true|false)     the screen off (picture kept) and on
           frame(true|false)     drawing goes to a picture in RAM (W*H*2
                                 bytes) until show() puts it on the screen
                                 in one go: no flicker (games, animations);
                                 false if there's no memory for it
           show()                the picture of frame() onto the screen
           tri(x1,y1,x2,y2,x3,y3,c)  a filled triangle
           sprite(pixels, w, x, y, palette [, scale [, flip]])  pixel art:
                                 one character per pixel, w per row;
                                 palette = {r = colour, ...}, other
                                 characters see-through; flip = mirrored
           text(...) with bg the same as the colour: no background
           width height HI FG MID DIM BLACK WHITE
  button   button() is called
  web      web.on("/path", "read"|"write"|"master", function(req) ... end)
           req = {path, method, level, args = {...}, body}
           return a table (sent as JSON), a text, or status, type, body
  storage  files.read/write/append/remove/exists(name), files.list()
           (only its own data/ folder, 8 MB)
  wifi-scan  wifi.scan() then wifi.results() (nil while scanning)
  bluetooth  Bluetooth LE (the ble module):
           ble.scan([seconds 1-30, default 5], [active])  starts a scan
           ble.scanning()  true while it runs
           ble.results()   nil while scanning, then once the list:
                           {address, rssi, name?, txpower?, manufacturer? (hex),
                            uuid?} (at most 60)
           ble.advertise(name [, manufacturer data as hex, max 24 bytes])
                           the board becomes a beacon (max 20 characters)
           ble.stop()      stops scanning and advertising
           QuasiOS itself has no Bluetooth: an app with this permission runs
           on QuasiOS-BT, the Bluetooth firmware on the microSD. Opening and
           closing it takes about 20 s (the board copies QuasiOS-BT into the
           flash and back); everything else works the same. Connecting to
           devices (GATT) is not there yet.
  pins     the board's free pins (see 12):
           pins.list()                      the pins this app may use
           pins.mode(p, "in"|"pullup"|"pulldown"|"out")
           pins.write(p, 0|1|true|false)    pins.read(p) -> 0 or 1
           pins.adc(p)                      millivolts (pins with an ADC)
           pins.pwm(p, duty 0-255 [, Hz, default 1000])   pins.pwm(p): off
           pins.i2c(sda, scl [, kHz 10-400, default 100]) -> true if the
                                            lines are free (software I2C on
                                            any two free pins; external 4.7k
                                            pull-ups recommended)
           pins.i2cwrite(addr, bytes) -> true if the device answered
           pins.i2cread(addr, n [, bytes to send first, e.g. a register])
                                            -> a string of n bytes, or nil
           pins.i2cscan()                   the addresses that answer (~15 ms)
           pins.spi(sck, mosi)              software SPI, write only (mode 0,
                                            MSB first; send at most ~2 KB per
                                            call, the 50 ms limit)
           pins.spiwrite(bytes [, times])   sends the bytes (`times` over: a
                                            fill); drive CS and DC yourself
                                            with pins.write
           Bytes are Lua strings: string.char(0x02), b:byte(1).
           pins.adc() turns the pin into an analog input: don't use it on a
           pin you set as output or pull-up.
           Any other pin is an error. The pins go back to plain inputs, PWM
           and I2C off, when the app stops or fails.
  files    the page (not the script) reads and writes the user's files on
           the microSD, straight from the card (any size, not through the
           96 KB): everything but /.sys (the system, the apps, the Vault).
           Writing and deleting need the "can edit" level.
           qa.fs.list(dir)    [{n: name, d: 1 if a folder, s: size, t: time}]
           qa.fs.get(path)    the file, as a Blob
           qa.fs.put(path, Blob or bytes [, overwrite])  saves it (folders
                              made as needed; an existing file is an error
                              unless overwrite)
           qa.fs.rm(path)     deletes a file
           qa.openFolder(path)  closes the app and opens that folder in the
                              NAS (e.g. where the app saved its results)
           qa.openPage(path)  closes the app and opens a page of the NAS:
                              /music, /weather, /btc, /traffic, /notify,
                              /gallery or / (home) (any permission)
           qa.yt(op, args)    YouTube's own player (with its ads), shown by
                              the system page above the app: in the isolated
                              page it doesn't start. "load" {v: video id} or
                              {list: playlist id}, "play", "pause", "next",
                              "prev", "stop", "vol" {v: 0-100}. News in
                              qa.onyt = function(s) {...}: s.st (-1 not
                              started, 0 ended, 1 playing, 2 paused, 3
                              loading), s.title, s.author, s.v, s.t, s.d
                              (seconds), s.idx (in a playlist). Example:
                              examples/script-apps/vocalino
           qa.record(op)      the microphone of the phone / PC, through the
                              system page: "start", then "stop" -> the
                              audio (Blob, at most 1 min), "cancel". Only
                              where qa.canRecord: browsers give the mic
                              only to https pages, or with Chrome's flag
                              "Insecure origins treated as secure" set
                              for the QuasiPC's address
           qa.download(name, Blob or bytes)  saves a file on the phone / PC
                              that opened the page (in Downloads, or in
                              the folder of qa.pickFolder) -> {name,
                              where}; the browser may ask once to allow
                              several downloads
           qa.pickFolder()    the user picks a folder of this device for
                              qa.download -> its name (only where
                              qa.canPickFolder: Chrome / Edge on a
                              computer); qa.pickFolder(null): Downloads
           Heavy work belongs on the phone or PC that opened the page (example:
           examples/script-apps/image-compressor, WebAssembly encoders).
  lan      the home network, a little of it (example: examples/script-apps/
           wake-pc). Nothing here waits: the board does the work between
           calls.
           lan.wake(mac)   the Wake-on-LAN magic packet to that MAC address
                           -> true, or nil and why
           lan.up(ip)      true (it answers), false (no answer), nil (not
                           checked yet). Asking keeps the address checked
                           (one every 2 s, at most 16, forgotten 15 s after
                           the last question): call it again for news.
           lan.mac(ip)     the device's MAC address, or nil: then the board
                           pings it, ask again a moment later
           lan.macok(text) the MAC in the usual form, or nil if it isn't one
           lan.info()      {home = on the home Wi-Fi (false: its own
                           hotspot), ip, mask}
  nas      what the NAS apps know (while an app runs they are stopped):
           nas.place()     the place of Weather: {name, lat, lon, unit "C" or
                           "F"}, nil if none
           nas.symbols()   the symbols of BTC etc.: {{sym, label, name, cur,
                           type}, ...}
           nas.quote(sym)  a price (Yahoo Finance, asked by the board): nil
                           while it asks, call again a moment later; then
                           {price, prev (last close), cur, name, ago (s)};
                           nil, why if it failed. Kept 2 min, 8 symbols.
           No keys or passwords. Example: examples/script-apps/vocalino
The page runs isolated (no localStorage or cookies, no alert/prompt: keep
data with the script and "storage"); its own files are at f/<name> (e.g.
<script src="f/retro.js">). It loads /app/qa.js and calls its script with
  qa.get(path, args)  qa.post(path, body, args)  qa.toast(text, isError)
(path "/add" reaches web.on("/add", ...)); it may use /os/app.css.

Limits: 96 KB of RAM; each call must end within 50 ms (start and stop 500 ms,
loading main.lua 1 s). Long work (filling a big screen, waiting for a device):
run it in a coroutine and resume it from tick(), yielding every ~15 ms; a
yield costs microseconds (example: examples/script-apps/screen-tester). No io, os, debug, require, dofile, loadfile, string.dump
or bytecode. An error stops the app (not the board): the phone shows it, with
a Log panel and a Reload button; errors also go to /.sys/logs/<id>.log.


10. TRY IT
----------
  (Updating a board that is already in use, without the cable: see 14.)
  pio run -t upload
  serial console (115200): ps, mem, run myapp, exit, reboot
  "mem" shows the free heap; open and close your app a few times: the
  NAS's free heap must come back to the same number.
  Without a clock (as after a power cut, before a phone opens a page):
  "date clear" over USB, then "date $(date +%s)" to set it again from the
  PC; "ls -l" shows the files' dates.


11. BOARDS AND PROFILES
-----------------------
Everything QuasiOS knows about the board is in src/board.h, one block per
board: the pins (SPI bus, screen, microSD, BOOT button, backlight), the pins
left free for the user's wiring (offered in the web settings), and notes on
what the chip can or can't do. The loader reads the same file.
  QuasiPC (ESP32-C6): 4 MB flash, no PSRAM, USB as a serial port only,
  Bluetooth as a second firmware on the microSD (QuasiOS-BT).
To add a board: copy the QuasiPC block in board.h, give it its own
-DBOARD_<NAME>, fill in its pins; add a PlatformIO environment with its
"board =", the flag, and a partition table that fits its flash. Every chip
(C3, C6, S3, classic, P4...) needs its own build of the same sources.
Apps don't change: use W, H, hasScreen, sdOk and the HW_* checks, never pin
numbers.
Audio (the Music app, src/audio.h): the phone always decodes the music; to
play it on the board it sends plain PCM (16-bit stereo, 32 kHz) and the
board pushes it to an output ("sink": begin / write / end). Today:
  I2S: a speaker (MAX98357A) or a headphone jack (PCM5102) on three free
    pins, set in Music > Board audio. A board with one built in defines
    AUDIO_I2S_BCLK / AUDIO_I2S_WS / AUDIO_I2S_DOUT in its block of board.h:
    then it is there by default.
  Bluetooth speakers / headphones (A2DP source): only chips with Bluetooth
    Classic (the original ESP32); USB headphones (USB Audio Class host):
    only chips with USB OTG (S2, S3, P4). Their places are marked in
    aud::SINKS[]: a new sink is its driver only, the page lists it by itself.


12. CONTROL APPS (TOUCH SCREENS, SENSORS, BUTTONS)
-------------------------------------------------
QuasiOS is used from the phone. To use the board on its own instead, with a
touch screen, sensors or buttons wired to it, write an app that takes the
board over: there is no special mode, the app is the "control mode".
  * It comes back by itself: the board remembers the app that was open and
    opens it again at every power-on.
  * Nobody gets locked out: the web page still works while it runs (Close
    app on the phone); holding BOOT for 3 s goes back to the NAS; an app that
    fails to start 3 times in a row is closed and the NAS starts instead.
  * The hardware is the app's: QuasiOS doesn't know which sensors or touch
    screen are there, the app reads them.
Two ways:
  Script app (no compiling): the "pins" permission (see 9) gives digital
    pins, analog inputs, PWM and an I2C bus, on the pins the board leaves
    free. Most touch controllers (FT6236, CST816, GT911...) and sensors talk
    I2C: read them in tick() (every 20 ms at most, each call within 50 ms).
    Add "screen" to draw and "button" for the BOOT button.
  Built-in app (C++): any Arduino library, interrupts, SPI devices (e.g. a
    resistive XPT2046 touch: on QuasiPC it shares the SPI bus of the microSD
    and the screen). Use only the pins in FREE_PINS of src/board.h, set them
    back to inputs in stop(), and declare HW_SCREEN if it can't work without
    the screen.
Test it like any app: "mem" on the serial console, open and close it a few
times, unplug what it reads and check that it reports the problem instead of
hanging (an I2C device that holds the clock is given up after 20 ms).


13. APPS INSIDE THE NAS
-----------------------
Some apps don't take the board over: they run together with the NAS, which
keeps serving files, the network drive and the other phones while they are
open. Share, Space, Gallery, Music, QuasiPets, Q Automate, Remote Stats and BTC etc. are made this way. They
start OFF (src/feats.h): the master turns on the ones the house uses, and
while one is off a gate answers for its addresses (its page says it is off,
its API 409), so it costs neither memory nor time. Add a new one to
feat::LIST (its id, name, page and address prefixes) and give its tile
feat:'<id>'. Do the
same when the app is mostly a page over the user's files and the board only
has to list, store and hand them over.
  * Files: src/<name>.h with a namespace and src/<name>_html.h with its
    page (a raw string, compressed by tools/gzpages.py like the others).
    proc_nas.h includes it (next to gallery.h) and calls <name>::routes()
    in start(), <name>::tick() in tick(), and frees what it holds in stop().
  * The page: its own address (e.g. /gallery), the usual shell, with
    "#xbtn{display:none}" (there is no app to close) and a "<- NAS" link.
  * Its tile: an entry in APPL in src/index_html.h with link:'/<name>'
    (Apps opens the page instead of switching process).
  * Long work (walking the whole card): a little at every tick(), at most
    ~25 ms, keeping the open folder between calls (see gallery.h); the NAS
    must keep answering. Stop it when nobody asks for news for a while.
  * The heavy work goes to the phone (thumbnails, tags, checksums): the
    board stores the results in /.sys/<name>/... for everybody.
  * Rights: list only what the account may see (seesOf / permOf on every
    folder and file), never names starting with "." (the system's), and
    check needPath() again on every request for a file.
  * Per-account data (albums, playlists): a file named from a hash of the
    account's name, given back without what the account may not read any
    more.
  * Calls to the internet (BTC etc., Weather, Traffic, Q Automate, the update): in a
    task of their own (HTTPS takes a second or two: the NAS keeps answering),
    only on a Wi-Fi with internet, and only after netgate::take() (src/
    netgate.h): one HTTPS call at a time in all of QuasiOS, in turns, and only
    with a free block of 50 KB and 80 KB free in all; give() when it ends.
    Not now? Ask again at the next tick: nothing is lost.
  * RAM: the NAS and all of them share about 230 KB. Allocate big buffers
    only while used (Music's 128 KB audio buffer exists only while the
    board plays).


14. UPDATING QUASIOS
--------------------
Built-in apps are part of the firmware: to give them to a board, give it a
new QuasiOS. Over USB: pio run -t upload. Without the cable, from the
browser:
  1. Build: pio run. The build fills release/ (tools/mkupdate.py):
     quasios-<board>.bin, quasios-bt-<board>.bin (made together), the two
     in quasios-update-<board>.zip, and TAG (the version's name).
  2. Publish it: set UPDATE_REPO = "owner/repo" in src/release.h once (a
     public GitHub repository; build again after), then
       GITHUB_TOKEN=<token> python3 tools/release.py --notes "What's new"
     (a fine-grained token for that repository, "Contents: read and
     write"). Or on github.com: Releases > Draft a new release, tag = the
     first line of release/TAG, drop in the files of release/.
  3. The boards find it: Apps > Tools > Firmware Update (master). On a
     Wi-Fi with internet the board asks GitHub (HTTPS, certificate
     checked) once a day by itself and when the page asks, downloads it
     and the master taps Install; or, if the master chose so, it installs
     it by itself at night (3-5). Without internet: download the zip from
     the release page with the phone and choose it on the same page.
     The board checks the files before anything changes: a
     firmware for its chip, a QuasiOS made for this board (BOARD_ID in
     board.h, inside the file), not damaged (the SHA-256 at its end).
  4. Install and restart: about a minute (don't unplug it). The loader
     copies the new version; settings, accounts and files stay.
If the new version can't start (it crashes or freezes 3 times in its
first 45 s) the board goes back to the previous one by itself and says
so on the page. The page also goes back by hand. Only one previous
version is kept.
Rules for your code, so updates keep working:
  * Don't take more than 45 s to start, and don't restart on purpose in
    the first 45 s after an update (rt::updPending is true then): it
    counts as a failed start.
  * Settings in NVS and files on the card survive an update: read old
    settings with defaults (prefs.getX(key, default)), and if you change
    the meaning of a saved value, give it a new key.
  * A board flashed before December 2026 needs the new loader once, over
    USB: pio run -e loader -t upload.
  * Over USB without Wi-Fi: tools/sd_send.py the two files to
    /.sys/runtime/update.bin and update-bt.bin, then the console's
    "update check", "update apply", "update back".


15. Q AUTOMATE AND YOUR BOARDS
------------------------------
Q Automate (Apps > Tools, master, off until turned on) runs rules "when
-> do" inside the board. A board paired with the ESP Server (ESP-NOW or
the HTTP API) can start them:
  * its state (STATUS, /dev/status?s=): "A device changes its state";
  * values in the state's text, as name=value separated by spaces, commas
    or semicolons: s=ok t="temp=31.5 hum=40" -> "A device's value crosses
    a limit" (temp >30). It fires once when the limit is crossed, again
    only after the value went back;
  * a log (LOG, /dev/log): its first 200 characters are searched for the
    rule's words;
  * a file (FBEGIN..FEND, /dev/put): "A device sends a file";
  * silence: no frame from the board for N minutes, and its return.
Send a state when something changes, not many times a second: a rule
fires at most once every 5 s for the same device.
Commands and questions (off by default, twice: the board's Commands
permission in ESP Server, and Connections > "Commands and questions to
devices" in Q Automate):
  * "Send a command to a device": a name (light-on) and an optional text;
  * "Ask a device": a name (temp); the answer goes into the history and
    starts the rules "A device answers a question" (temp >30, or words in it).
The NAS keeps them until the board fetches them, or until they expire:
ESP-NOW boards are told at once (QuasiLink: q.onCommand, q.onQuestion,
q.loop()), HTTP boards ask every 30 s (NasLogger, /dev/poll). Details in
docs/DEVICE_API.md.

16. Q AUTOMATE AND THE INTERNET
-------------------------------
Two more Connections, off by default (nothing in memory while off):
  * Calls out: "Call outside" (HTTP or HTTPS, GET or POST), e.g. a
    webhook of a phone notification service. {device} and {text} in the
    address are filled in. One call at a time, the result in the history.
    Needs the board on a Wi-Fi network with internet.
  * Calls in: a secret address, http://<board>/hook/<key>/<name>?text=...
    starts the rules "A call from outside" (name, words in the text). At
    most one call a second; a new key cuts off the old one.
)DOC";
#include "gz/docs_apps.h"   // the same text gzip-compressed (tools/gzpages.py): only that one is kept in flash
