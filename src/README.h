/*
  QuasiPC - README  (comments only: this file is not compiled)
  =============================================================

  QuasiPC is an ESP32-C6 board with a small SPI LCD (0.96" ST7735, 160x80)
  and a microSD slot, running QuasiOS: a tiny operating system that runs one
  process at a time and is used from a phone's web browser.

  FLASH LAYOUT AND FIRMWARES (partitions_quasi.csv, platformio.ini)
  -----------------------------------------------------------------
    0x010000  factory  the loader (src/loader/), 448 KB, never rewritten
    0x080000  app0     the program slot, 3 MB: QuasiOS, or QuasiOS-BT
    0x380000  spiffs   the internal memory for files, 448 KB
  QuasiOS has no Bluetooth. Blue Radar, and the script apps that ask for the
  "bluetooth" permission (Lua module ble), run on QuasiOS-BT, built from
  the same sources (environment "bt", -DQUASIOS_BT) and kept on the microSD
  in /.sys/runtime/quasios-bt.bin. Opening it: QuasiOS checks the file against
  the SHA-256 built into it (src/bt_hash.cpp, made by tools/btruntime.py),
  saves a copy of itself to /.sys/runtime/quasios.bin, and restarts into the
  loader, which copies the file into the slot (~20 s each way). The
  fingerprints stay in the internal NVS: a file changed on the card is
  refused. Power lost during a copy: the loader starts over. (src/runtime.h)

  UPDATING: quasios-bt.bin changes only when a file of the bt build changes:
  main.cpp board.h kernel.h eink.h os.h accounts.h runtime.h netinfo.h
  app_common.h proc_blueradar.h proc_script.h script_html.h
  term_html.h, lib/lua, the [common]/[env:bt] options of platformio.ini, the
  framework (a line added to one of them, even inside #ifndef QUASIOS_BT,
  moves the line numbers built into it, so the file changes too; and each
  build carries its date and time, FW_BUILD in runtime.h, so a clean rebuild
  makes a new file as well). Everything
  else (NAS, QuasiPets, ESP Server, the other apps) is QuasiOS only. When it
  changes, every build ends with "QuasiOS-BT CHANGED" until the new file is
  on the card: python3 tools/sd_send.py (USB) clears it. An update from the
  browser carries its own QuasiOS-BT (below): then nothing to do.

  UPDATES FROM THE BROWSER (no cable): every build of QuasiOS also fills
  release/ (tools/mkupdate.py): quasios-<board>.bin, quasios-bt-<board>.bin,
  quasios-update-<board>.zip (the two, for choosing by hand) and TAG.
  python3 tools/release.py publishes them as a GitHub release of the
  repository in src/release.h (UPDATE_REPO; public; a token in GITHUB_TOKEN).
  The boards on a Wi-Fi with internet ask GitHub for the latest release (HTTPS,
  certificates checked), once a day by themselves and from the page, and
  download it in pieces; the master installs it (or lets the board do it at
  night). Without internet: the zip, chosen on the same page, NAS > Apps >
  Tools > Firmware Update (src/fwupdate.h, update_html.h). The board checks
  both files (rt::verifyFw: an image for this chip, the identity card FW_MARK
  of a QuasiOS for this board, the SHA-256 at its end), keeps the running
  version as /.sys/runtime/quasios-prev.bin, and restarts into the loader,
  which copies the new one ("UPDATING"). The new version leaves the loader as
  the chip's start for its first 45 s: if it restarts before (crash, freeze)
  the loader starts it again, and after 3 failed starts copies the previous
  version back ("GOING BACK"), which says so on the page. Going back by hand:
  the same page. Over USB without Wi-Fi: rx the two files to
  /.sys/runtime/update.bin and update-bt.bin (tools/sd_send.py), then the
  console's "update check" / "update apply" / "update back".
  Needs the loader of December 2026 or later (it knows "upd" and
  quasios-prev.bin): boards flashed before need "pio run -e loader -t upload"
  once. With an older loader an update still installs, without the going back
  by itself.

  Flashing a new board (USB):
    pio run -e loader -t upload     once: partition table + loader
    pio run -t upload               QuasiOS (builds QuasiOS-BT first)
    python3 tools/sd_setup.py       the microSD: sd-card/ + this build's QuasiOS-BT,
                                    then every game and app (examples/script-apps)
  A QuasiOS install always ends with the microSD set up and all the games and
  apps installed (the web installer does the same; an update adds the missing ones).
  Other boards (src/board.h): the same with the board's suffix, e.g. the
  Waveshare ESP32-S3-LCD-1.47: -e loader_s3, -e quasios_s3 (16 MB layout:
  partitions_quasi_s3.csv), python3 tools/sd_setup.py --board s3; the classic
  ESP32 DevKit (wired e-ink and microSD): -e loader_esp32, -e quasios_esp32,
  python3 tools/sd_setup.py --board esp32 (slower: a 115200 baud USB-serial). Where each
  board's files go: tools/boards.py.

  HOW IT WORKS
  ------------
  Boot (os.h, osBoot): screen check and driver, storage (microSD, internal
  flash), accounts, Wi-Fi, name on the network (quasipc.local), clock, then
  the process saved as "running" (the NAS by default). At power-on and at
  every reboot an intro logo plays (logo.h): 5 built in, plus the .qlg
  animations in /.sys/logos on the microSD (tools/logos), drawn from a
  shuffled deck kept in NVS; they also show among the NAS idle pages.

  Main loop (os.h, osTick): serial console, web server, captive DNS, Wi-Fi
  watchdog, BOOT button, CPU meter, then the running process's tick().

  Processes: a table (PROCS in os.h). The NAS ("QuasiOS", proc_nas.h) is
  the default one; the others are apps grouped in categories on the apps
  page. Switching is live (the old process frees its memory, the web server
  is rebuilt, the new one starts, the Wi-Fi stays up); the Wi-Fi Extender
  (it sets up the Wi-Fi itself) reboots the board, and Bluetooth apps
  switch firmware through the loader (above). If a process
  fails to start 3 times, or BOOT is held for 3 s, the board goes back to the
  NAS. Each app declares the hardware it needs (microSD): the system checks
  it before opening the app. No app needs the screen: each one works from its
  web page alone (Text to screen, Clock, Dino Dash and the games show on the
  phone what the screen would show); see docs/APP_DEVELOPMENT.txt, 4.

  Screen light: which GPIO really turns it off depends on the board, the
  screen and the wiring (QuasiPC's board: GPIO3, active high). On other
  hardware, try the free pins in Settings > Screen > Backlight pin: see the memo
  at blPin in kernel.h. The screen turns itself off after a while (Screen >
  Turn off after; Auto = never with a computer on the USB, 1 min otherwise).

  Network (kernel.h): either the board's own hotspot (default, with a
  captive portal so phones open the page by themselves; up to 10 phones at
  once, AP_MAX_STA) or the home Wi-Fi, with the hotspot coming back if the
  home Wi-Fi is lost.

  ESP Server (nas_devices.h, nas_espnow.h, nas_link_proto.h): other ESP32
  boards keep their logs, files and state on QuasiPC, read shared files and
  (Commands permission, off by default) take commands and questions from Q
  Automation, over HTTP or ESP-NOW, each with its own permissions; off until the master
  turns it on (Apps > ESP Server). docs/DEVICE_API.md; client libraries
  extras/NasLogger (HTTP) and extras/QuasiLink (ESP-NOW).

  USB Transfer (usbxfer.h, usb_html.h): files over the USB cable, from a
  page opened in Chrome/Edge on a computer (Web Serial; tools/usb-transfer/).

  Terminal (os.h runCommand, term_html.h): the console commands (ls, cd,
  cat, cp, mv, rm, df, mem, wifi, ps, run...) on the USB serial and in the
  web page /term (master only, in NAS > Apps > Tools). Built into the
  firmware on purpose: on the microSD anyone with the card could change it.

  Accounts (accounts.h): one master, users and guests, per-folder rules;
  the web pages use a session cookie, the network drive (WebDAV) uses Basic.

  Storage: the user's files are on the microSD (and the internal memory).
  Everything the system and the apps keep for themselves is in the hidden
  folder /.sys (apps, checklists, notes, numerini, vault, devices).

  FILES
  -----
    main.cpp           includes everything: setup() / loop() (QuasiOS, or
                       QuasiOS-BT with -DQUASIOS_BT)
    loader/loader.cpp  the loader (factory slot)
    runtime.h          QuasiOS <-> QuasiOS-BT through the loader; bt_stub.h,
                       bt_hash.cpp (generated) go with it
    sdpages.h          the pages of Music, Gallery, Phone to SD and Vault: not in the
                       flash but at the end of quasios-bt.bin on the microSD (packed by
                       tools/sdpages.py, which btcopy.py and btruntime.py call)
    usbxfer.h          USB Transfer protocol (+ usb_html.h page)
    board.h            the board profile: pins and what the board can do (one
                       block per board; the loader uses it too)
    kernel.h           hardware, screen, themes, storage, Wi-Fi, captive DNS
    eink.h             e-ink screens: canvas, SSD1680 driver, what the paper shows
    accounts.h         accounts, passwords, sessions, permissions
    app_common.h       shared app web shell (/os/app.css, /os/app.js), LCD
                       text helpers, phone clock, fast frame-buffer flush
    os.h               process table, boot, loop, switching, system API
                       (/os/*), settings API, serial console
    logo.h, anims.h    QuasiOS intros, idle animations
    netinfo.h          clients on the hotspot, device names, ARP
    proc_nas.h         the NAS (+ index_html.h page, webdav.h, nas_devices.h
                       and nas_espnow.h for paired ESP32 boards). Deleting from
                       the page moves into /.sys/trash (30 days); "Download as
                       ZIP" is built while sent (zipfmt.h, tested by
                       tools/test_zip.cpp); thumbnails are made by the phone
    proc_*.h           the apps (some with their page in *_html.h)
    proc_script.h      script apps: Lua apps made by others, kept on the microSD
                       (+ script_html.h; the interpreter is in lib/lua); up to 40 pages
                       open at once (MAX_TOKENS: a game for a group, one phone each)
    share.h            Share, inside the NAS: the board (clipboard), links for guests
                       with their QR on the screen, the Wi-Fi QR (+ share_html.h)
    gallery.h          Gallery, inside the NAS: photos by month, thumbnails made by the
                       phone and kept in /.sys/thumbs, albums (+ gallery_html.h)
    autom.h            Q Automate (off until the master turns it on): rules "when ->
                       do", checked once a second from osTick whatever app runs; the
                       device events come in through autom::event(); Connections (NVS
                       "auto", all off by default): commands/questions to boards (the
                       mailbox in nas_devices.h), HTTP/HTTPS calls out (one task at a
                       time), calls in on /hook/<key>/<name>, Home (+ autom_html.h, page /auto)
    autom_home.h       Q Automate's connection Home: Shelly (Gen1, Gen2+), Tasmota, WLED on
                       the home network only (plain http), switched by hand on /auto or by the
                       rules; their states asked only while the page looks or a rule waits;
                       -DHOME_SELFTEST: the board pretends to be those devices (127.0.0.1)
    feats.h            which apps inside the NAS are on (Gallery, Music, Share, Space,
                       QuasiPets, Q Automate: off until the master turns them on); a gate answers
                       for those that are off
    lan.h              the "lan" permission of script apps: Wake-on-LAN, is a device
                       on (ping / TCP), the MAC from the IP (ARP). Wake PC is a script
                       app: examples/script-apps/wake-pc
    nasdata.h          the "nas" permission of script apps: the place of Weather, the
                       symbols of BTC etc. (from their settings), prices from Yahoo
                       Finance asked by the board (netgate). Used by Vocalino
    (Wake PC, Text to screen and Dino Dash are script apps on the microSD, not in the
     firmware: examples/script-apps/wake-pc, text-to-screen, dino-dash; install them
     with the App Installer or tools/app_install.py)
    release.h          where updates are published: UPDATE_REPO = "owner/repo" on GitHub
    music.h            Music, inside the NAS: songs / albums / artists / folders, tags and
                       covers read by the phone (/.sys/mtags), playlists, the player,
                       the BOOT button as pause / next (+ music_html.h)
    market.h           BTC etc., inside the NAS: prices and candles from Yahoo Finance (one
                       HTTPS call at a time, in a task), on the screen (dashboard page 10,
                       or always), alerts on Telegram (+ market_html.h)
    weather.h          Weather, inside the NAS: now and the next days from Open-Meteo,
                       on the screen (dashboard page 11, or always); on the hotspot a
                       phone with the NAS open gives it (+ weather_html.h)
    traffic.h          Traffic, inside the NAS: trip times with the traffic from TomTom
                       (the user's key), up to 2 routes, only in the hours chosen; on the
                       screen (dashboard page 12, or always) (+ traffic_html.h)
    shred.h            Shredder (Files > Shred, the Vault's originals): files of the microSD
                       written over in place with random bytes, then deleted; a piece per
                       loop, taken up again after a power cut (/.sys/shred); checked on
                       the board by shred_selftest.h (-DSHRED_SELFTEST)
    proc_backup.h      app Backup: the whole microSD in one ZIP made while it is downloaded
                       (+ backup_html.h). bkzip.h: that ZIP, any size (ZIP64), the same bytes
                       every time, so a broken download goes on (tools/test_bkzip.cpp checks
                       it on a computer; backup_selftest.h on the board). The list of the
                       files, with their CRC: /.sys/backup/index.bin
    todo_rem.h         To Do reminders, inside the NAS: the due items of the To Do lists, on
                       the screen (dashboard page 13) and on the phone's home (/api/todo);
                       todo_dates.h: the dates in the lists' lines (shared with the app)
    notify.h           Notifications, inside the NAS: of phones (a secret link each: /n/<key>),
                       computers and paired boards (/dev/notify), a card on the screen,
                       the last 12 on /notify for the master (+ notify_html.h)
    netgate.h          one HTTPS call at a time in all of QuasiOS (BTC etc., Weather,
                       Traffic, Q Automate, the update), only with memory to spare; the
                       small GETs in a task (Job) for Weather and Traffic
    certs.h            whom those calls trust: ~17 common roots built in (gz/certs.h, from
                       tools/certs.py), the whole list on the microSD (/.sys/certs/roots.bin,
                       one root read when a site needs it); in place of the framework's list
    fwupdate.h         Firmware Update, inside the NAS (master): a new QuasiOS from the
                       browser, checked, installed through the loader (+ update_html.h;
                       the how is in runtime.h)
    audio.h            the board's audio outputs for Music: the phone decodes and sends
                       PCM; an I2S speaker / jack today, the places for Bluetooth A2DP
                       (ESP32 classic) and USB audio (S2/S3/P4); pins in board.h or set
                       in the page
    sys_html.h         System: the board's statistics, like a task manager (/system,
                       /api/sys in os.h; the time of each job: sysmon in kernel.h)
    space.h            Space, inside the NAS: what fills the card; the board lists the
                       files, the phone sums them up and finds duplicates (+ space_html.h)
    pets.h             QuasiPets: digital pets living inside the NAS (+ pets_html.h,
                       pets_data.h made by tools/pets/make_pets.py)
    gz/                the web pages, gzip-compressed (made by tools/gzpages.py)

  MAKING AN APP
  -------------
  Read docs/APP_DEVELOPMENT.txt in the project (on GitHub too). It is not in
  the firmware: the NAS page (Settings > System) opens it from the microSD
  (/docs/app-development.txt) or from GitHub, and saves it on the card.
  Apps can also be Lua scripts on the microSD, shared as a .zip and installed
  from the NAS page (Apps > Tools > App Installer) without compiling:
  docs/SCRIPT_APPS_DESIGN.md, examples/script-apps/ (counter; ble-scanner:
  Bluetooth and a picture as icon; pin-tester: the board's free pins and
  I2C, the base for control apps; screen-tester: OLED, LCD, TFT, e-ink, LED
  screens on the free pins, with brightness and on/off; the games
  quasi-racer, iron-gloves, viking-fury, ptero-hunt: played on the board's
  screen (the phone as joypad) or in the phone's page, high scores on the board, shared code in tools/games/; each also as a
  .zip). From the computer, over USB, the way the App Installer does
  (microSD only): python3 tools/app_install.py <app.zip or folder>; all the
  games: python3 tools/games/make_games.py --send.

  BUILD
  -----
  PlatformIO, board adafruit_feather_esp32c6, partitions_quasi.csv (see the
  flash layout above):  pio run -t upload  (environment quasios; it builds
  the bt environment first). The loader: pio run -e loader -t upload.
  Everything is built with -Os (size): the flash is the tight resource.
  tools/gzpages.py compresses the web pages before each build and
  tools/jscheck.py checks their JavaScript (with gjs, if installed);
  tools/checksize.py stops the build if the REAL image doesn't fit its
  partition (PlatformIO's "Flash: %" leaves out ~300 KB of .eh_frame).
  Serial console at 115200: the terminal commands (help lists them).

  LICENSE
  -------
  Apache License 2.0 (LICENSE, NOTICE). The names QuasiPC / QuasiOS and their
  logos are not licensed with the code: TRADEMARKS.md. Third-party
  components: THIRD_PARTY_NOTICES.md.
*/
