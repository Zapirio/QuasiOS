# QuasiOS

**A tiny operating system for a tiny computer you use from your phone's browser.**

QuasiOS runs on **QuasiPC**: an ESP32-C6 board with a 0.96" screen and a
microSD slot. Connect your phone to it and open a web page: the board is a
network drive (NAS) for your files, with a dozen built-in apps, apps written
by others in Lua and installed from the microSD, games, a home for other ESP32
boards, and a Bluetooth, Wi-Fi and home-network scanner. Nothing to install on the phone.

It is also a **Bitcoin, crypto and stock price ticker**: live prices and candles
on its little screen, price alerts on Telegram (see [BTC etc.](#-btc-etc-bitcoin-crypto-and-stock-prices)).

**[Install or update over USB, from the browser → zapirio.github.io/QuasiOS](https://zapirio.github.io/QuasiOS/)**
· [Installation guide](docs/INSTALL.md) · [Latest release](../../releases/latest)

👉 **[Get what you need](https://www.zapirio.com/esp32-shop/)**: the tested boards, the parts, the 3D-printed case
· ❤️ **[Support the project](https://brev.link/donation)**

---

## What it does

### 📈 BTC etc.: Bitcoin, crypto and stock prices
A desk ticker for the markets you follow, on the board's screen and on your phone:
- **Bitcoin and up to 8 symbols**: crypto (BTC, ETH, SOL...), stocks, ETFs,
  indices, currencies, commodities (gold, oil...). Search them by name on the
  page; prices from Yahoo Finance, no account or API key.
- **On the screen**: the symbol, the price with its currency ($, €, £), the
  change, and the **candles** (15-minute, hourly or daily). Shown among the other
  pages, or always, as a dedicated ticker that stays on.
- **Price alerts on Telegram**, with your own bot: above a price, below a price,
  or a move of N %. Sent once when crossed, again only after the price went back.
- Refreshed every 1, 2, 5 or 15 minutes; it runs inside the NAS, which keeps
  serving your files meanwhile. Needs the board on a Wi-Fi with internet.

### ⛅ Weather
The weather of your town on the board's screen, among the other pages or always:
the temperature, an icon, what the sky does, today's highest and lowest, and the
next 3 days on the page (on the screen today, tomorrow and the day after, one
at a time). From [Open-Meteo](https://open-meteo.com/), free, no account or key.
On your home Wi-Fi the board asks by itself; on its own hotspot, a phone with
the NAS open and mobile data gives it the weather. Its calls to the internet
take turns with BTC etc. and the others, one at a time, and only when the board
has memory to spare.

### 🚦 Traffic
How long your trip takes now, with the traffic: up to 2 routes (e.g. Home >
Work), on the board's screen with the minutes big (green, orange, red), the
minutes lost and the arrival time. Only in the days and hours you choose (e.g.
Monday-Friday 7:00-9:00): outside them it does nothing. From TomTom, with your
own free key ([developer.tomtom.com](https://developer.tomtom.com/), 2,500
calls a day free); the places are searched on OpenStreetMap by your phone.
Its calls take turns with the others, like Weather.

### 🔔 Notifications
The notifications of your phones, computers and boards on the board's screen
(a card for some seconds: who, the app, the title, the text) and the last 12
on a page only the master sees. Each phone or app gets its own secret link: on
Android, MacroDroid or Tasker send each notification to it; a computer or a
script just calls it; paired boards and computers use their key. Privacy
options (no text, or only "new notification") and quiet hours. Nothing goes to
the internet; kept in RAM only.

### The NAS (the home screen)
- **Your files on the network**: browse, upload, download, rename, move from
  the phone's browser; whole folders as ZIP; a trash that keeps deleted files
  30 days; Shred, for the files nobody must recover. A viewer for photos and
  videos with a slideshow (3 to 20 seconds a picture), also on the board's
  screen; any picture can be shown there.
- **Network drive** (WebDAV): open the board as a drive from Windows, macOS,
  Linux, Android, iOS.
- **Accounts**: one master, users and guests, with per-folder rules and per-app
  permissions.
- **Wi-Fi**: its own hotspot with a captive portal (the page opens by itself),
  up to 10 phones at once, or your home Wi-Fi, with the hotspot coming back if
  the home Wi-Fi is lost.
  Reachable at `http://quasipc.local`.
- **The apps page**: search, favourites at the top, and your own groups (name them,
  order them, move the apps between them), kept on each phone.
- **System**: the board at a glance, like a task manager: CPU and RAM (with
  their last minutes), temperature, microSD and internal memory, network and
  a speed test, who is connected, what runs now (the share of CPU of each app
  and each task) and what starts at the boot, the chip and the QuasiOS version.
- Inside the NAS, each one on or off (Settings):
  **Gallery** (photos by month, thumbnails, albums), **Music** (songs,
  albums, playlists, a player), **Share** (a clipboard, links for guests with
  a QR code on the screen), **Space** (what fills the card, duplicates; opened from System),
  **QuasiPets** (digital pets that live in the board), **Q Automate** (rules
  "when → do"; it also switches the lights and sockets of your home, Shelly, Tasmota and WLED,
  on the local Wi-Fi with no cloud: by hand, or "at 23:00 all off", "the oven socket on for 2 hours → notify"), **BTC etc.** (Bitcoin, crypto and stock prices, see
  above), **Weather**, **Traffic**, **Notifications** (see above), **Remote Stats** (a computer's CPU, RAM, GPU on the board's
  screen).

### Built-in apps
| App | What it does |
|---|---|
| ⏰ Clock | Timer and stopwatch on the phone and big on the screen; with a screen, also the clock |
| ✅ To Do | Things to do and lists to tick off; optional due dates, reminded on the home and on the screen until done |
| 📝 Noticine | Little notes with bold, italic, underline, strikethrough |
| 🧮 Numerini | Simple sums with a tag on every number: money, percentages, dates and times; saved as CSV |
| 📡 Blue Radar | Bluetooth LE devices (with an estimated distance) and Wi-Fi networks nearby, and a map of the devices on your home network; logs as CSV (QuasiOS-BT, loaded from the microSD) |
| 🌉 Wi-Fi Extender | Repeats your home Wi-Fi with the board's hotspot |
| 📲 Phone to SD | Copies photos, videos and any files from the phone to the microSD, checked one by one |
| 📦 Backup | The whole microSD in one ZIP, saved on your phone or computer: everything (notes, To Do, Vault and apps included) or only what is new; a download that breaks goes on from where it was; a reminder when the last backup gets old |
| 🔐 Vault | An encrypted folder on the microSD (AES-256): without the password nobody reads the files, not even their names |
| 🌐 ESP Server | Other ESP32 boards keep their logs, files and state here, over HTTP or ESP-NOW |

**Tools** (master only): **System** (see above), App Installer (a `.zip`, `.tar` or
`.tar.gz` from the phone or straight from the microSD), App Uninstaller, App Developer,
**Firmware Update**, **Screen Recorder** (the board's screen live in the
browser, screenshots and videos, whatever app is open), Terminal (the console in the browser), USB Transfer
(files over the USB cable from Chrome/Edge).

### Apps on the microSD (script apps)
Apps written in **Lua**, shared as a `.zip` and installed from the browser
(Apps > Tools > App Installer) without compiling anything. They run in a
sandbox with the permissions they ask for (files, network, Bluetooth, the
board's pins...). Examples in [`examples/script-apps/`](examples/script-apps),
also in every release as `quasios-script-apps.zip`:

- **Games**, early-90s style, played on the board's screen with the phone as
  joypad, or on the phone itself: Quasi Racer, Iron Gloves, Viking Fury,
  Ptero Hunt, Dino Dash. **Quiz Party**: a quiz for a group, everyone answers on
  their own phone while the question, the time and the scores are on the board's
  screen (or on a TV); it works on the board's hotspot with no internet, with
  ready quizzes in English and Italian or your own (text files in the folder
  Quiz Party, up to 40 questions and 30 players).
  Also **[Doom](https://github.com/Zapirio/QuasiOS-Doom)**, a separate project for the
  **ESP32-S3**: on the phone with two sticks, and on the board's screen at the same time.
- **File and Media**: **Radio** (tens of thousands of web radios by country, genre or name
  from radio-browser.info, favourites, a default one, a sleep timer; it plays on the phone or
  PC, or on the board's speakers and Bluetooth speakers, where the board itself plays MP3 and
  AAC; the board's screen shows what plays with moving sound waves, an e-ink the station's
  name and logo). **Playlists** (YouTube videos and playlists saved by link, played by
  YouTube's own player). **Voice Notes** (record with the phone, an audio file or the board's
  microphone, listen again; saved in /Voice notes on the microSD). **Vocalino** (voice
  commands in Italian or English, understood by Whisper on the phone or PC: nothing goes to a
  server; the phone's recorder, an audio file, the browser's microphone where allowed, or voice
  notes and texts to your own Telegram bot. Weather, Bitcoin and your stocks, time, the board's
  stats, a briefing of the day, your own commands ("protocols"), "metti la radio" (it opens
  Radio on that station) and "metti la playlist"; it reuses the place of Weather and the
  symbols of BTC etc. It looks things up on Wikipedia, and it can chat: with a tiny AI that
  runs on the phone or PC (Qwen 0.5B, free, offline after a 500 MB download, slow and a bit
  silly), or with Claude through your own API key. Answers aloud, and on the board's screen
  with Vocalino's eyes: they look around, show the time, and fall asleep when nobody is there).
  Also: **Image Compressor** (JPEG, PNG and WebP much smaller without visible loss:
  MozJPEG, WebP, OxiPNG; the phone or PC does the work, the board keeps the files).
- **Office**: **PDF Tools** (scan paper with the phone's camera: the page is found, cropped,
  made straight and cleaned by itself, and the board's screen follows step by step; compress, merge, keep or remove pages, pictures or text to
  PDF, PDF to Word or Excel, with OCR in Italian and English for scans), **AI Corrector**
  (cleans the invisible and odd characters AI tools leave in a text or a .docx),
  **Library** (a reading shelf on the microSD, like a read-it-later app: web pages saved with
  their pictures, PDFs, EPUB books, AI chats from ChatGPT and Claude, invoices or any file; tags,
  dates, favourites, recent, and a clean reader that remembers where you stopped),
  **QR-gen** (QR codes for links, e-mails, Telegram, WhatsApp).
- **Connections**: **Wake PC** (Wake-on-LAN), **BLE Scanner**.
- **Tools**: **Video Saver** (a video or its audio from YouTube, TikTok, OK.ru and other sites onto the
  board's SD or the computer; **computer only**: Windows, macOS or Linux run its helper
  with yt-dlp), **Pin Tester**, **Screen Tester**.
- **Basic**: **Text to screen**, **Counter** (the smallest example).

### No screen needed
Every app works from its web page alone: the screen is an extra. With a
screen: intro animations, a screen saver, clock and date pages, 180° rotation.
E-ink screens are supported too: SSD1680 (2.13" and 2.9", written and tested in
simulation) and JD79660 four-colour panels (the WeAct 1.54" 200x200, tested on a real panel).

### Install and update from one page
The [web installer](https://zapirio.github.io/QuasiOS/) (Chrome or Edge, USB
cable) installs QuasiOS on a new board or updates it, always with the latest
release. It reads the chip and its flash size from the board and picks the right
version by itself (QuasiPC or Spotpear ESP32-S3 0.96"); a board the release has
no version for is left untouched.

### Updates without a cable
After the first install, QuasiOS can also update itself over Wi-Fi: the
**Firmware Update** app finds new versions on this repository's Releases,
downloads them, checks them and installs them; the previous version is kept,
and the board goes back to it by itself if the new one can't start.
See [docs/INSTALL.md](docs/INSTALL.md#6-updating).

---

## Hardware

| | QuasiPC |
|---|---|
| Chip | ESP32-C6 (RISC-V, 160 MHz, 512 KB RAM), Wi-Fi 6, Bluetooth LE |
| Flash | 4 MB |
| Screen | 0.96" ST7735 SPI LCD, 160x80 (optional) |
| Storage | microSD (FAT32), on the same SPI bus as the screen |
| USB | USB-C, the chip's own USB serial |

Other boards: pins and features live in one profile, [`src/board.h`](src/board.h). Besides
QuasiPC there are profiles for the Spotpear ESP32-S3 0.96" LCD (4 MB flash, 2 MB PSRAM,
microSD on the board; in the releases too), for the Waveshare ESP32-S3-LCD-1.47 and for the classic
**ESP32 DevKit** (ESP-WROOM-32, 4 MB), here with a wired 1.54" four-colour e-ink
(WeAct, 200x200, JD79660) and a microSD breakout on the same SPI bus: SCK 18,
MOSI 23, MISO 19; e-ink CS 5, DC 16, RST 17, BUSY 4; microSD CS 13.
👉 **[Get what you need](https://www.zapirio.com/esp32-shop/)**: the boards QuasiOS is tested on, the parts and the 3D-printed case.

---

## How it works, in short

- **One process at a time.** The NAS is the default; opening an app switches
  live (about 2 seconds, the Wi-Fi stays up). If an app fails, holding BOOT for
  3 seconds brings back the NAS.
- **The flash** has a **loader** (factory partition, never rewritten) and one
  program slot. Bluetooth doesn't fit next to QuasiOS in 4 MB, so Blue Radar
  is a second firmware, **QuasiOS-BT**, kept on the microSD: the loader
  checks it (SHA-256) and copies it in when you open it, and copies QuasiOS
  back when you close it. The same loader installs updates and goes back to
  the previous version.
- **Everything the system keeps** is in a hidden `/.sys` folder on the card;
  settings and accounts are in the chip's NVS.

Details: [`src/README.h`](src/README.h).

---

## Documentation

| | |
|---|---|
| **Installing and updating** | [`docs/INSTALL.md`](docs/INSTALL.md), the [web installer](https://zapirio.github.io/QuasiOS/) ([`web/installer/`](web/installer)) |
| How it works, flash layout, building | [`src/README.h`](src/README.h) |
| The board's pins and features (adding a board) | [`src/board.h`](src/board.h) |
| Writing apps (built-in and script apps) | [`docs/APP_DEVELOPMENT.txt`](docs/APP_DEVELOPMENT.txt) |
| Script apps and QuasiOS-BT: design | [`docs/SCRIPT_APPS_DESIGN.md`](docs/SCRIPT_APPS_DESIGN.md) |
| Other ESP32 boards: the ESP Server API (HTTP, ESP-NOW) | [`docs/DEVICE_API.md`](docs/DEVICE_API.md), [`extras/NasLogger`](extras/NasLogger), [`extras/QuasiLink`](extras/QuasiLink) |
| A computer's stats on the screen | [`extras/QuasiStats`](extras/QuasiStats) |
| QuasiPets | [`docs/PET_DESIGN.md`](docs/PET_DESIGN.md) |
| What goes on the microSD | [`sd-card/README.md`](sd-card/README.md) |
| USB Transfer page | [`tools/usb-transfer/`](tools/usb-transfer) |

## Building

With [PlatformIO](https://platformio.org/):

```
pio run -e loader -t upload     # once per board: partition table and loader
pio run -t upload               # QuasiOS (it builds QuasiOS-BT first)
```

Then copy the contents of `sd-card/` to the microSD. Every build also fills
`release/` with the files of a release. More in [docs/INSTALL.md](docs/INSTALL.md#3-first-install-from-the-source-code)
and [`src/README.h`](src/README.h).

Or all of it in one go, `python3 tools/install.py`: it finds out which board is
connected, writes QuasiOS and puts the system files and every app on the microSD
in the board (Python needs `pyserial`; PlatformIO's own has it).

Useful tools, with QuasiOS running and the serial monitor closed:
- `python3 tools/app_install.py <app.zip or folder>`: installs a script app
  over USB, with the App Installer's own checks, on the microSD.
- `python3 tools/sd_send.py [<file> <path on the microSD>]`: sends a file to
  the card over USB (with no arguments, the new `quasios-bt.bin`).
- `python3 tools/games/make_games.py --send`: builds the games and installs
  them.

### Publishing a release (maintainers)
`python3 tools/build_all.py c6 s3mini` builds the boards of the release with one
build time (a release has one tag) and fills `release/`; publish it as a GitHub
release with `tools/release.py` (or `gh release create <tag> release/quasios* release/<board>/quasios*-<board>*`,
the tag being the first line of `release/TAG`). Publishing a release also
updates the web installer (`.github/workflows/pages.yml`, `tools/pages_site.py`). The boards look at the
repository named in [`src/release.h`](src/release.h). See
`docs/APP_DEVELOPMENT.txt`, section 14.

---

## Related projects

**[Doom for QuasiOS](https://github.com/Zapirio/QuasiOS-Doom)**, for the **ESP32-S3**
boards only (tested on the Waveshare ESP32-S3-LCD-1.47): Doom on the phone, held sideways
between two sticks, and on the board's screen at the same time. It is a script app
(`doom.zip`, installed with the App Installer; the firmware is not changed). The game's
data (a `.wad` file, e.g. the free shareware `doom1.wad` or Freedoom) is not included.

**[DogC](https://github.com/Zapirio/DogC)**, a little home-network guard device
that pairs with QuasiPC over ESP-NOW (NAS Backup) and shows up in QuasiPets, is a
separate open-source project: install it from the browser at
[zapirio.github.io/DogC](https://zapirio.github.io/DogC/). QuasiOS only contains the
shared link protocol
(`src/nas_link_proto.h`, also usable by any board through
[`extras/QuasiLink`](extras/QuasiLink)).

## Tested hardware and support

QuasiOS is free and open source.

👉 **[Get what you need](https://www.zapirio.com/esp32-shop/)**: the boards QuasiOS is tested on,
the parts and the 3D-printed case. Buying from its links helps the project at no extra cost to you.

❤️ **[Support the project](https://brev.link/donation)**: a donation keeps it going.

A star on the repository helps others find it too.

## License

The **code** is under the **Apache License 2.0** ([`LICENSE`](LICENSE)): you may
use, change, share and sell it, keeping the copyright and the
[`NOTICE`](NOTICE) file.

The **names** (QuasiPC, QuasiOS, QuasiPets, DogC...) and the **artwork** (intro
logos, QuasiPets characters) are **not** under the Apache License: © Zapirio,
all rights reserved. Free for personal and non-commercial use; selling boards
or devices with them, the official firmware included, needs a **commercial
license**: contact Zapirio. Your own version is free under Apache 2.0 with
its own name and artwork. Details and the list of files:
[`TRADEMARKS.md`](TRADEMARKS.md). Third-party components and their licenses:
[`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).

If you build on QuasiPC, please keep a link to the original project, its
[shop](https://www.zapirio.com/esp32-shop/) and its
[donations page](https://brev.link/donation): they keep it going.
