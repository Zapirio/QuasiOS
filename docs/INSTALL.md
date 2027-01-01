# Installing and updating QuasiOS

This page covers:

1. [What you need](#1-what-you-need)
2. [First install, without building anything](#2-first-install-without-building-anything): the [web installer](https://zapirio.github.io/QuasiOS/), or the files of the Releases page
3. [First install from the source code](#3-first-install-from-the-source-code) (PlatformIO)
4. [Prepare the microSD](#4-prepare-the-microsd)
5. [First start](#5-first-start)
6. [Updating](#6-updating): over USB with the web installer, or with the board's own **Firmware Update** app
7. [Going back to the previous version](#7-going-back-to-the-previous-version)
8. [Troubleshooting](#8-troubleshooting)

> **The easy way: [the web installer](https://zapirio.github.io/QuasiOS/)**
> (Chrome or Edge on a computer). Plug the board in with a USB cable and press
> **Connect**: the page sees what's on the board and offers **Install** (a new
> board) or **Update** (QuasiOS already on it), always with the latest release.
> Nothing to install on the computer.

You only need a USB cable for the **first** install. After that, QuasiOS can
also update itself from the browser, over Wi-Fi.

---

## 1. What you need

- A **QuasiPC**, or the same hardware: an **ESP32-C6** board with **4 MB of
  flash**, a 0.96" ST7735 SPI LCD (160x80) and a microSD slot on the same SPI
  bus. The screen is optional: every app also works from its web page.
- Or a **Spotpear ESP32-S3 0.96" LCD**: ESP32-S3, 4 MB flash, 2 MB PSRAM, the
  same 0.96" screen and a microSD slot on the board. It is in the releases:
  the web installer recognises it; its files are named `spotpear-s3-lcd096`.
- Or a **Waveshare ESP32-S3-LCD-1.47** (or 1.47B): ESP32-S3, 16 MB flash, 8 MB
  PSRAM, 1.47" screen and microSD on the board. Built from the same sources
  with the `_s3` environments (below); its files are named `ws-s3-lcd147`.
  Other boards can be added with a profile in `src/board.h`.
- A **microSD** card (FAT32). Most features work without one, but the network
  drive, the apps on the card, Blue Radar and the updates need it.
- A **USB-C cable** that carries data (not a charge-only one).
- A computer for the first install:
  - **no software**: Chrome or Edge on Windows, macOS, Linux or ChromeOS
    ([the web installer](https://zapirio.github.io/QuasiOS/)), or
  - Python with **esptool** (`pip install esptool`), or
  - **PlatformIO** if you want to build it yourself.

Linux: if the board's port (`/dev/ttyACM0`) can't be opened, add yourself to the
`dialout` group (`sudo usermod -aG dialout $USER`, then log out and in).

---

## 2. First install, without building anything

Open the project's **[Releases](../../../releases/latest)** page and download, for
your board (`quasipc-c6` for QuasiPC):

| File | What it is | When |
|---|---|---|
| `quasios-usb-quasipc-c6.zip` | everything to write over USB: bootloader, partition table, loader, QuasiOS | **first install** |
| `quasios-sdcard-quasipc-c6.zip` | what goes on the microSD (Blue Radar's firmware, the intro logos) | **first install** |
| `quasios-script-apps.zip` | the example apps and the games, for the App Installer | optional |
| `quasios-update-quasipc-c6.zip` | an update, to install from the browser | updates without internet |
| `quasios-quasipc-c6.bin`, `quasios-bt-quasipc-c6.bin` | the same update, downloaded by the board itself | the board uses them |

Unzip `quasios-usb-quasipc-c6.zip`. It holds five files and where they go:

| Address | File |
|---|---|
| `0x0` | `bootloader.bin` |
| `0x8000` | `partitions.bin` |
| `0xe000` | `boot_app0.bin` |
| `0x10000` | `loader.bin` |
| `0x80000` | `quasios.bin` |

Plug the board into the computer, then use **one** of the ways below.

### a) The QuasiOS web installer (Chrome or Edge, nothing to install)

Open **<https://zapirio.github.io/QuasiOS/>**, press **Connect**, choose the
board's port and press **Install**. The page reads the chip and the size of its
flash, picks the version for that board (if there is none it stops, and writes
nothing), downloads the latest release by itself, writes it, checks it, restarts the board and then sets up the whole
microSD: Blue Radar, the intro logos and the other files of the card, and
**all the games and apps** (installed with the App Installer). You can skip
[section 4](#4-prepare-the-microsd), except formatting the card.

### b) Espressif's web flasher, with the files of the zip

1. Open Espressif's web flasher: <https://espressif.github.io/esptool-js/>
2. Baud rate 460800, **Connect**, choose the board's port (USB JTAG/serial
   debug unit, or similar).
3. Add the five files with the addresses of the table above (**Add File**
   for each line).
4. **Program**. When it's done, press the board's **RESET** button or unplug
   and plug it back in.

### c) With esptool (a terminal)

From the unzipped folder:

```
esptool.py --chip esp32c6 --baud 460800 write_flash \
  0x0 bootloader.bin 0x8000 partitions.bin 0xe000 boot_app0.bin \
  0x10000 loader.bin 0x80000 quasios.bin
```

(for the Spotpear ESP32-S3: `--chip esp32s3`, same addresses; or run `flash.sh` on Linux/macOS, `flash.bat` on Windows; add the port if
esptool doesn't find it, e.g. `./flash.sh /dev/ttyACM0` or `flash.bat COM5`).
Newer esptool versions are called `esptool` instead of `esptool.py`.

If the board isn't found: hold **BOOT**, press and release **RESET**, release
**BOOT**, and try again.

What gets written: only the program side of the flash. The board's settings
and its internal memory for files are not touched (on a new board they are
simply empty).

Then [prepare the microSD](#4-prepare-the-microsd).

---

## 3. First install from the source code

With [PlatformIO](https://platformio.org/) (the VS Code extension, or the
`pio` command line):

```
git clone https://github.com/Zapirio/QuasiOS.git
cd QuasiOS
pio run -e loader -t upload     # once per board: partition table + loader
pio run -t upload               # QuasiOS (it builds QuasiOS-BT first)
python3 tools/sd_setup.py       # the microSD: system files + all the games and apps
```

Or in one go, `python3 tools/install.py`: it recognises the connected board and
does all three.

For the Spotpear ESP32-S3 0.96" the same with `_s3mini` (`--board s3mini`), for the
Waveshare ESP32-S3-LCD-1.47 with `_s3`:

```
pio run -e loader_s3 -t upload
pio run -e quasios_s3 -t upload
python3 tools/sd_setup.py --board s3    # the microSD, with its own QuasiOS-BT
```

Its build files go to `release/ws-s3-lcd147/` and `.pio/sdcard_s3/` (the
microSD's `quasios-bt.bin`); the rest of the card is the same `sd-card/`.

The first build downloads the ESP32 toolchain and takes a while.
Every build also leaves in `release/` the same files that are published on
the Releases page.

`tools/sd_setup.py` (QuasiOS running, a microSD in the board) copies
`sd-card/` to the card with the Blue Radar firmware of this build, then
installs every game and app of `examples/script-apps/` through the board's
App Installer (an app already there is installed again, its data stays).
`--files-only` / `--apps-only` do one of the two. Later, when only Blue Radar's
firmware changed, `python3 tools/sd_send.py` is enough.

---

## 4. Prepare the microSD

1. Format it as **FAT32** (cards up to 32 GB usually are already).
2. Unzip `quasios-sdcard-quasipc-c6.zip` (or take the `sd-card/` folder of
   the source code) and copy its **contents** to the root of the card.
   It contains a hidden folder, `.sys`: show hidden files to see it.

   | On the card | What | Needed |
   |---|---|---|
   | `.sys/runtime/quasios-bt.bin` | QuasiOS-BT: Blue Radar and the Bluetooth apps | to open Blue Radar |
   | `.sys/logos/*.qlg` | more intro animations | no |
   | `.sys/eink/...` | the same logos for e-ink screens | only with an e-ink screen |

3. Put the card in the board and power it.
4. Install the games and apps: NAS page > Apps > Tools > App Installer, one
   `.zip` of `quasios-script-apps.zip` at a time (or `python3 tools/sd_setup.py
   --apps-only` over USB). The web installer and `sd_setup.py` do all of this
   for you.

`quasios-bt.bin` must come from the same release (or build) as the QuasiOS on
the board: any other one is refused, and only Blue Radar won't open. Updates
from the browser bring their own, so you never have to copy it again.

The apps and games are **not** copied by hand: install them with the App
Installer (next section).

---

## 5. First start

1. The board plays an intro and starts its own Wi-Fi hotspot:
   **`QuasiPC-XXXX`**, password **`QuasiQuasi`** (up to 10 phones at once;
   for more, put the board on your home Wi-Fi).
2. Connect your phone to it. The page usually opens by itself; if not, open
   **http://quasipc.local** or **http://192.168.4.1**.
3. **Settings > Users**: create the **master** account. Until it exists,
   anyone connected to the board has full access.
4. **Settings > Wi-Fi**: change the hotspot's password, or join your home
   Wi-Fi. The board then is at http://quasipc.local on your network; many
   Android phones and some Wi-Fi repeaters don't find `.local` names: then use
   its IP address, shown on the board's screen (and on the web installer page
   when the board is plugged in). If the home Wi-Fi can't be reached, the
   hotspot comes back and the board keeps trying.
5. Apps: **Apps** on the main page. To add the example apps and games:
   **Apps > Tools > App Installer**, choose one of the `.zip` files of
   `quasios-script-apps.zip` (unzip that one first, not the apps inside it).
   From a computer over USB: `python3 tools/app_install.py <app.zip>`.

---

## 6. Updating

Updates are done from the browser, with the **Firmware Update** app
(**Apps > Tools > Firmware Update**, master only). The update goes through the
microSD, so a card must be in the board.

### a) Over USB, with the web installer

Open **<https://zapirio.github.io/QuasiOS/>** in Chrome or Edge, plug the
board in, press **Connect** and then **Update**. The page copies the new
version to the microSD over the cable and the board installs it with its own
updater, the same as below: checked, the previous version kept, back to it by
itself if the new one can't start. About 2 minutes. Without a microSD in the
board, the page offers **Install** instead (settings and files stay).

### b) From GitHub by itself (the board on a Wi-Fi with internet)

When the board is connected to your home Wi-Fi, it asks this project's GitHub
Releases for the latest version, once a day and whenever you open the page.

1. Open **Apps > Tools > Firmware Update**. If a newer version exists, the
   page shows it with a link to its notes.
2. **Download it**: the board downloads QuasiOS and QuasiOS-BT (Blue Radar) a
   piece at a time; the NAS keeps working meanwhile.
3. **Install**: the board checks the files, restarts into its loader and
   copies the new version (**about a minute: don't unplug it**).

On the same page, *Look for new versions by itself*: **No**, **Once a day, and
tell me here** (the default), or **Once a day, and install them at night (3-5)**.

The board talks only to GitHub, over HTTPS with the certificate checked, and
without any account.

### c) From a file (the board without internet)

1. On the [Releases](../../../releases/latest) page, download
   `quasios-update-quasipc-c6.zip` with your phone or computer.
2. Connect to the board, open **Apps > Tools > Firmware Update**, and choose
   the zip under **Install from a file** (or the two files `quasios.bin` and
   `quasios-bt.bin` inside it).
3. **Install**.

### d) Over USB, from a terminal

- From the source code: `pio run -t upload`, then `python3 tools/sd_send.py`
  if the build ends with **"QuasiOS-BT CHANGED"**.
- Without PlatformIO: write only `quasios.bin` (from `quasios-usb-*.zip`) at
  `0x80000` with esptool or the web flasher, then put the new
  `.sys/runtime/quasios-bt.bin` on the card.

### What an update checks and keeps

- Before anything changes, the board checks both files: a firmware for its
  chip, a QuasiOS made for this board (`quasipc-c6`), complete and undamaged
  (SHA-256).
- **Settings, accounts and files are not touched.**
- The version you had stays on the microSD
  (`/.sys/runtime/quasios-prev.bin`).

---

## 7. Going back to the previous version

- **By itself**: if the new version can't start (it crashes or freezes 3 times
  in its first 45 seconds), the loader puts the previous one back, and the
  Firmware Update page tells you so.
- **By hand**: Apps > Tools > Firmware Update > **Go back**.

Only one previous version is kept.

---

## 8. Troubleshooting

| What you see | What to do |
|---|---|
| "This board needs the loader first" on the update page | the board was flashed before the loader existed: **Install** once with [the web installer](https://zapirio.github.io/QuasiOS/) (or `pio run -e loader -t upload`) |
| The web installer can't connect | close any serial monitor or other tab using the port; another data cable; for **Install**, hold BOOT, press and release RESET, release BOOT, then Connect again |
| "The update goes through the microSD" | put a microSD in the board |
| The board doesn't join the home Wi-Fi | Settings > Wi-Fi says why (wrong password, network not found, weak signal) and has **Try again now**; it also retries by itself every 1-2 minutes while the backup hotspot is on |
| "The board is not on a Wi-Fi with internet" | join your home Wi-Fi (Settings > Wi-Fi), or use [the web installer](https://zapirio.github.io/QuasiOS/) or [an update file](#c-from-a-file-the-board-without-internet) |
| Blue Radar refuses to open | `quasios-bt.bin` on the card is not the one of this version: copy it from the release's `quasios-sdcard` zip, or NAS page > Apps > Blue Radar > Install |
| The board isn't found over USB | another data cable; close any serial monitor; BOOT + RESET as above; on Linux, the `dialout` group |
| `quasipc.local` doesn't open | use the board's IP address: 192.168.4.1 on its hotspot; on your Wi-Fi it's on the board's screen, in your router's list of devices, and on the [web installer](https://zapirio.github.io/QuasiOS/) page when the board is plugged in |
| Back to the board's own hotspot | Settings > Wi-Fi > Hotspot > Save and reboot (the home Wi-Fi stays saved for later) |
| Stuck in an app | hold the **BOOT** button for 3 seconds: the board goes back to the NAS |
| Forgot the master password | there is no back door. Over USB, `esptool.py --chip esp32c6 erase_region 0x9000 0x5000` erases the board's **settings** (accounts, Wi-Fi, app settings) and leaves the files: the board starts as new. Files in the Vault stay locked without their password. |

More: the project's [README](../README.md), `src/README.h` (how the flash
and the loader work) and `docs/APP_DEVELOPMENT.txt`, section 14 (how updates
are built and published).
