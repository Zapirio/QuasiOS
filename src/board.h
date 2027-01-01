// The board profile: everything QuasiOS needs to know about the board it runs on.
// Used by QuasiOS (kernel.h) and by the loader (loader/loader.cpp), so the two can
// never disagree on a pin.
//
// One block per board. The block is chosen with a build flag in platformio.ini
// (-DBOARD_<NAME>); without one, QuasiPC (ESP32-C6). To add a board:
//   1. copy the QuasiPC block, give it its own #elif defined(BOARD_<NAME>);
//   2. fill in the pins and the notes below (datasheet of the chip and of the board);
//   3. add its PlatformIO environments (quasios_<x>, bt_<x>, loader_<x>, see
//      platformio.ini) with its "board =", -DBOARD_<NAME> and a partition table
//      that fits its flash (partitions_quasi.csv is for 4 MB).
// What each board can or can't do beyond this (USB drive, Bluetooth built in,
// PSRAM...) is listed in its block as notes, and in docs/APP_DEVELOPMENT.txt.
//
// Each block gives:
//   BOARD_NAME, BOARD_ID      shown on the pages / inside the firmware (updates for
//                             another board are refused)
//   PIN_SCK/MOSI/MISO         the screen's SPI bus (MISO -1: none)
//   LCD_CS, LCD_DC, LCD_RST   the screen
//   SD_SCK/MOSI/MISO, SD_CS   the microSD (SPI mode). On the screen's bus (the same
//                             pins) or on a bus of its own: sdSpi() below
//   SD_NATIVE, SD_D1..D3      true: the slot is wired for the SD bus (SD_MMC, 4 bits):
//                             SCK = CLK, MOSI = CMD, MISO = D0. Mounted by sdMount()
//   PIN_BOOT                  the BOOT button, LOW when pressed
//   BL_PIN, BL_ACTIVE_LOW     the screen's backlight (-1: none / unknown)
//   SCREEN_ON_BOARD           true: the screen is soldered on, no need to look for it
//   LCD_DEF_*                 the screen's settings until the user changes them
//   FREE_PINS                 the pins offered to the user (backlight of another
//                             screen, I2S audio, the Lua module pins)
#pragma once
#include <stdint.h>

#if !defined(BOARD_QUASIPC_C6) && !defined(BOARD_WAVESHARE_S3_LCD147) && !defined(BOARD_ESP32_DEVKIT) && !defined(BOARD_S3_DEVKIT) && !defined(BOARD_SPOTPEAR_S3_LCD096)
#define BOARD_QUASIPC_C6        // the default board
#endif

#if defined(BOARD_QUASIPC_C6)
// QuasiPC: ESP32-C6 (RISC-V, 512 KB RAM, no PSRAM), 4 MB flash, 0.96" ST7735 LCD, microSD.
//  - USB: a fixed serial port (the chip's USB-Serial-JTAG): no USB drive, so the
//    USB Transfer page talks over serial (usbxfer.h).
//  - Bluetooth: does not fit next to QuasiOS in 4 MB / 512 KB: it lives on the
//    microSD as a second firmware, QuasiOS-BT, copied in by the loader.
//  - Screen and microSD share one SPI bus.
[[maybe_unused]] static const char *BOARD_NAME = "QuasiPC (ESP32-C6)";
#define BOARD_ID "quasipc-c6"   // inside the firmware: an update made for another board is refused
static const int PIN_SCK = 7, PIN_MOSI = 6, PIN_MISO = 5;   // the SPI bus (screen + microSD)
static const int LCD_CS = 14, LCD_DC = 15, LCD_RST = 21;    // the screen (also an e-ink panel)
static const int SD_SCK = PIN_SCK, SD_MOSI = PIN_MOSI, SD_MISO = PIN_MISO;   // the screen's bus
static const int SD_CS = 4;
#define SD_NATIVE 0
static const int PIN_BOOT = 9;                              // BOOT button, LOW when pressed
[[maybe_unused]] static const int8_t BL_PIN = 3;                             // the screen's backlight (-1: none / unknown)
[[maybe_unused]] static const bool BL_ACTIVE_LOW = false;
// A screen can be wired or not: QuasiOS asks the bus at boot (kernel.h detectPanel)
static const bool SCREEN_ON_BOARD = false;
// The common 0.96" 80x160 IPS ST7735, landscape
#define LCD_DEF_DRV 0
#define LCD_DEF_W 80
#define LCD_DEF_H 160
#define LCD_DEF_C1 26
#define LCD_DEF_R1 1
#define LCD_DEF_C2 26
#define LCD_DEF_R2 1
#define LCD_DEF_ROT 3
// Pins free for the user's wiring (backlight of another screen, BUSY of an e-ink...),
// offered in the web settings. Not here: the pins above, USB (12, 13), the serial
// console (16, 17), the flash (24-30) and the strapping pins that must stay as they are.
[[maybe_unused]] static const uint8_t FREE_PINS[] = {0, 1, 2, 3, 8, 10, 11, 18, 19, 20, 22, 23};
// Audio (the Music page, audio.h): no speaker on this board. An I2S module can be
// wired to three free pins (MAX98357A + speaker, or PCM5102 + headphone jack) and
// chosen in Music > Board audio. No Bluetooth Classic (no BT speakers) and no USB host
// (no USB headphones) on the C6.
// A board with audio built in adds here:
//   #define AUDIO_I2S_BCLK 26      // its I2S pins: then "Speaker on the board" is there
//   #define AUDIO_I2S_WS   25      // by default (the pins can still be changed)
//   #define AUDIO_I2S_DOUT 22
//   #define AUDIO_I2S_DIN  34      // a microphone on the same clock (INMP441...)
// (AUDIO_SUG_* instead: only the pins the form offers first, nothing on by default)
// and, for the outputs audio.h only marks today, an ESP32 with Bluetooth Classic or
// a chip with USB OTG adds its sink to aud::SINKS[].

#elif defined(BOARD_WAVESHARE_S3_LCD147)
// Waveshare ESP32-S3-LCD-1.47B: ESP32-S3 (dual core 240 MHz, 512 KB RAM + 8 MB octal
// PSRAM), 16 MB flash, 1.47" ST7789 LCD 172x320 (IPS), microSD slot, RGB LED (GPIO38),
// QMI8658 motion sensor, battery connector with charger.
// Pins: docs.waveshare.com/ESP32-S3-LCD-1.47B (LCD and TF card tables).
//  - USB: the chip's USB-Serial-JTAG, as on QuasiPC (USB Transfer over serial). The S3
//    also has USB OTG (a USB drive would be possible): not used yet.
//  - Bluetooth: the same way as QuasiPC (QuasiOS-BT on the microSD, the loader), so the
//    two boards behave alike; the flash would have room for it built in.
//  - The screen has a bus of its own (it only listens: no MISO); the microSD slot is
//    wired for the SD bus (SD_MMC, 4 bits), used that way. (In SPI mode on the same pins
//    it read the card once after power-on, then not any more: the card answers
//    reliably only on its own bus.)
[[maybe_unused]] static const char *BOARD_NAME = "Waveshare ESP32-S3-LCD-1.47";
#define BOARD_ID "ws-s3-lcd147"
#define BOARD_RADIO   // the board decodes internet radios itself (MP3, audio.h): room and PSRAM for it
static const int PIN_SCK = 40, PIN_MOSI = 45, PIN_MISO = -1;   // the screen's SPI bus
static const int LCD_CS = 42, LCD_DC = 41, LCD_RST = 39;
static const int SD_SCK = 14, SD_MOSI = 15, SD_MISO = 16;      // CLK, CMD, D0
static const int SD_CS = 21;                                   // D3
static const int SD_D1 = 18, SD_D2 = 17, SD_D3 = 21;
#define SD_NATIVE 1
static const int PIN_BOOT = 0;
[[maybe_unused]] static const int8_t BL_PIN = 46;
[[maybe_unused]] static const bool BL_ACTIVE_LOW = false;
static const bool SCREEN_ON_BOARD = true;
// 172 columns in the middle of the controller's 240: 34 on each side. Landscape (320x172).
#define LCD_DEF_DRV 1
#define LCD_DEF_W 172
#define LCD_DEF_H 320
#define LCD_DEF_C1 34
#define LCD_DEF_R1 0
#define LCD_DEF_C2 34
#define LCD_DEF_R2 0
#define LCD_DEF_ROT 1
// Free for the user: the pins on the board's edge that nothing on it uses. Not here:
// the screen (39-42, 45, 46), the microSD (14-18, 21), the RGB LED (38), USB (19, 20),
// the serial console (43, 44), the flash and PSRAM (26-37), BOOT (0), strapping (3).
[[maybe_unused]] static const uint8_t FREE_PINS[] = {1, 2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13};
// Audio: no speaker on this board (an I2S module on three free pins, as on QuasiPC).

#elif defined(BOARD_ESP32_DEVKIT)
// ESP32 DevKit (the classic ESP32, ESP-WROOM-32 / ESP-32D, 38 pins, e.g. HW-394): dual core
// Xtensa 240 MHz, 520 KB RAM, no PSRAM, 4 MB flash, USB through a CH340 / CP2102 chip (UART0).
// No screen and no microSD on the board: here wired to a WeAct 1.54" e-ink 200x200 with
// four colours (GDEM0154F51H, controller JD79660) and an SD breakout, on one SPI bus.
//  - USB: a USB-serial chip on UART0 (no USB of the chip's own): the console and the
//    USB Transfer page work as on QuasiPC, at the serial port's speed.
//  - Bluetooth (Classic and LE): the same way as QuasiPC (QuasiOS-BT on the microSD,
//    copied in by the loader): QuasiOS and Bluetooth don't fit together in 4 MB.
//  - Strapping pins left alone: 0 (BOOT), 2 (LED), 5 (here the e-ink's CS: it idles high,
//    as it must at boot), 12 (flash voltage: never pulled up), 15.
[[maybe_unused]] static const char *BOARD_NAME = "ESP32 DevKit";
#define BOARD_ID "esp32-devkit"
static const int PIN_SCK = 18, PIN_MOSI = 23, PIN_MISO = 19;   // VSPI: screen + microSD
static const int LCD_CS = 5, LCD_DC = 16, LCD_RST = 17;        // the e-ink (BUSY: 4, below)
static const int SD_SCK = PIN_SCK, SD_MOSI = PIN_MOSI, SD_MISO = PIN_MISO;   // the screen's bus
static const int SD_CS = 13;
#define SD_NATIVE 0
static const int PIN_BOOT = 0;
[[maybe_unused]] static const int8_t BL_PIN = -1;              // e-ink: no backlight
[[maybe_unused]] static const bool BL_ACTIVE_LOW = false;
static const bool SCREEN_ON_BOARD = false;
// The e-ink until the user changes it: 200x200, four colours (red and yellow), BUSY on 4
#define LCD_DEF_DRV 2
#define LCD_DEF_W 200
#define LCD_DEF_H 200
#define LCD_DEF_C1 0
#define LCD_DEF_R1 0
#define LCD_DEF_C2 0
#define LCD_DEF_R2 0
#define LCD_DEF_ROT 1
#define LCD_DEF_EBSY 4
#define LCD_DEF_EIK 3
// Free for the user: not the bus and the screen (4, 5, 13, 16-19, 23), the serial console
// (1, 3), the flash (6-11), the strapping pins (0, 2, 12, 15); 34-39 are inputs only.
[[maybe_unused]] static const uint8_t FREE_PINS[] = {14, 21, 22, 25, 26, 27, 32, 33};
// Audio: none on the board, and off until the master sets it up (Music > Board audio): a
// speaker and a microphone are only for the apps that use them. The pins the form offers
// first, as wired on the test board: MAX98357A (BCLK 26, LRC 25, DIN 22) and INMP441 on the
// same clock (SCK 26, WS 25, SD 34: an input-only pin is enough for the mic's data).
// The classic ESP32 has Bluetooth Classic (A2DP speakers): not used yet.
#define AUDIO_SUG_BCLK 26
#define AUDIO_SUG_WS 25
#define AUDIO_SUG_DOUT 22
#define AUDIO_SUG_DIN 34
#define IN_ONLY_PINS {34, 35, 36, 39}   // inputs only: offered for a microphone's data

#elif defined(BOARD_S3_DEVKIT)
// ESP32-S3 DevKitC-1 (and its clones) with an ESP32-S3-N16R8: dual core 240 MHz, 512 KB RAM
// + 8 MB octal PSRAM, 16 MB flash, two USB-C (USB: the chip's own; COM: a USB-serial chip).
// No screen and no microSD on the board: here a WeAct 1.54" e-ink 200x200 four colours
// (JD79660) and an SD breakout on one SPI bus, the pins in a row on the board's lower edge.
//  - USB: the chip's USB-Serial-JTAG on the "USB" connector, as on the Waveshare S3.
//  - Bluetooth: as on the other boards (QuasiOS-BT on the microSD, the loader).
//  - Not used: the octal PSRAM (35-37), USB (19, 20), the serial console (43, 44),
//    BOOT (0) and the strapping pins (3, 45, 46). 38 or 48 is the RGB LED on some boards.
[[maybe_unused]] static const char *BOARD_NAME = "ESP32-S3 DevKit";
#define BOARD_ID "esp32s3-devkit"
#define BOARD_RADIO   // the board decodes internet radios itself (MP3, audio.h): room and PSRAM for it
static const int PIN_SCK = 12, PIN_MOSI = 11, PIN_MISO = 13;   // screen + microSD
static const int LCD_CS = 10, LCD_DC = 9, LCD_RST = 8;         // the e-ink (BUSY: 18, below)
static const int SD_SCK = PIN_SCK, SD_MOSI = PIN_MOSI, SD_MISO = PIN_MISO;   // the screen's bus
static const int SD_CS = 17;
#define SD_NATIVE 0
static const int PIN_BOOT = 0;
[[maybe_unused]] static const int8_t BL_PIN = -1;              // e-ink: no backlight
[[maybe_unused]] static const bool BL_ACTIVE_LOW = false;
static const bool SCREEN_ON_BOARD = false;
#define LCD_DEF_DRV 2
#define LCD_DEF_W 200
#define LCD_DEF_H 200
#define LCD_DEF_C1 0
#define LCD_DEF_R1 0
#define LCD_DEF_C2 0
#define LCD_DEF_R2 0
#define LCD_DEF_ROT 1
#define LCD_DEF_EBSY 18
#define LCD_DEF_EIK 3
// Free for the user (the plan of this build: audio 4-7, the P4 on 39/40, the battery on 1, 2 and 42).
[[maybe_unused]] static const uint8_t FREE_PINS[] = {1, 2, 4, 5, 6, 7, 21, 38, 39, 40, 41, 42, 47, 48};
// A QuasiOS Companion (a classic ESP32, companion.h): its RX2 (16) on our 15, its TX2 (17) on our 16;
// for Bluetooth speakers it also listens to the audio clock (BCLK 4, LRC 5) and to a data pin of
// its own, 14 (its GPIO35): while the Bluetooth speaker plays, the board's speaker stays quiet.
#define COMPANION_TX 15
#define COMPANION_RX 16
#define COMPANION_I2S 14
// The RGB LED on the board (a WS2812): GPIO48 on this DevKitC-1 (v1.0; GPIO38 on v1.1)
#define RGB_LED_PINS {48}
// One USB port feeds the S3, the e-ink, the amplifier and the Companion: Wi-Fi at 15 dBm
// (not ~20), so its peaks don't make the 5 V sag. Still: a 470-1000 uF capacitor on 5V-GND.
#define WIFI_TX_POWER WIFI_POWER_15dBm
// Audio: off until set up (Settings > Board audio); the pins offered first: MAX98357A
// (BCLK 4, LRC 5, DIN 6) and INMP441 on the same clock (SD 7).
#define AUDIO_SUG_BCLK 4
#define AUDIO_SUG_WS 5
#define AUDIO_SUG_DOUT 6
#define AUDIO_SUG_DIN 7

#elif defined(BOARD_SPOTPEAR_S3_LCD096)
// Spotpear ESP32-S3 with a 0.96" LCD and a microSD slot: ESP32-S3FH4R2 (dual core 240 MHz,
// 512 KB RAM + 2 MB quad PSRAM and 4 MB flash in the chip), ST7735 80x160 (IPS), USB-C.
// Pins: read in the board's factory test firmware (no wiki page found for it).
//  - USB: the chip's USB-Serial-JTAG, as on the other S3 boards.
//  - Flash: 4 MB, so QuasiPC's layout (partitions_quasi.csv) and QuasiOS-BT on the microSD.
//  - The screen has a bus of its own (no MISO); the microSD is used on the SD bus (SD_MMC, 1
//    bit). In SPI mode, on the same pins, it stopped in the middle of long writes and answered
//    no more until the power was cut (as on the Waveshare S3).
[[maybe_unused]] static const char *BOARD_NAME = "Spotpear ESP32-S3 0.96";
#define BOARD_ID "spotpear-s3-lcd096"
#define BOARD_RADIO   // the board decodes internet radios itself (MP3, audio.h): it has the PSRAM for it
static const int PIN_SCK = 5, PIN_MOSI = 4, PIN_MISO = -1;     // the screen's SPI bus
static const int LCD_CS = 8, LCD_DC = 6, LCD_RST = 7;
static const int SD_SCK = 13, SD_MOSI = 12, SD_MISO = 14;      // the microSD's
static const int SD_CS = 11;                                   // D3
static const int SD_D1 = -1, SD_D2 = -1, SD_D3 = 11;           // not read in the factory firmware: 1 data line
#define SD_NATIVE 1
static const int PIN_BOOT = 0;
[[maybe_unused]] static const int8_t BL_PIN = 3;
[[maybe_unused]] static const bool BL_ACTIVE_LOW = false;
static const bool SCREEN_ON_BOARD = true;
// 80x160, landscape: 26 and 1 are the offsets of the factory firmware
#define LCD_DEF_DRV 0
#define LCD_DEF_W 80
#define LCD_DEF_H 160
#define LCD_DEF_C1 26
#define LCD_DEF_R1 1
#define LCD_DEF_C2 26
#define LCD_DEF_R2 1
#define LCD_DEF_ROT 1
// Free for the user: the pins the factory test toggles on the board's edge, without the
// serial console (43, 44) and the strapping pin 45.
[[maybe_unused]] static const uint8_t FREE_PINS[] = {1, 2, 15, 16, 17, 18};
// Audio: no speaker on this board (an I2S module on three free pins, as on QuasiPC).

#else
#error "Unknown board: add its block to src/board.h"
#endif

#ifndef IN_ONLY_PINS
#define IN_ONLY_PINS {}   // pins that can only read (offered for a microphone's data, not as outputs)
#endif
#ifndef LCD_DEF_EBSY
#define LCD_DEF_EBSY -1   // e-ink BUSY pin until the user picks one (-1: none)
#endif
#ifndef LCD_DEF_EIK
#define LCD_DEF_EIK 0     // e-ink inks besides black: bit 0 red, bit 1 yellow
#endif

// The screen's settings (Settings > Screen, saved in NVS "lcd"/"cfg2"): the same layout
// for QuasiOS and the loader. w/h are the native (portrait) size; offsets shift the
// visible window inside the controller RAM.
struct LcdCfg {
  uint8_t drv = LCD_DEF_DRV;   // 0 = ST7735, 1 = ST7789, 2 = e-ink (SSD1680 or JD79660, eink.h)
  uint16_t w = LCD_DEF_W, h = LCD_DEF_H;
  uint8_t c1 = LCD_DEF_C1, r1 = LCD_DEF_R1, c2 = LCD_DEF_C2, r2 = LCD_DEF_R2;
  uint8_t rot = LCD_DEF_ROT;   // landscape: 1 or 3 (upside down)
  bool ips = true;             // colour inversion
  bool bgr = true;             // red/blue swap (ST7735 only)
};

#ifdef ARDUINO
#include <SPI.h>
#if SD_NATIVE
#include <SD_MMC.h>
#define SD SD_MMC     // the whole system says "SD": here it is the SD bus (after <SD.h>, so only the name changes)
#endif
// The microSD's SPI bus: the screen's (SPI) when they share the pins, otherwise a
// second controller of the chip.
static const bool SD_OWN_BUS = SD_SCK != PIN_SCK || SD_MOSI != PIN_MOSI || SD_MISO != PIN_MISO;
[[maybe_unused]] static SPIClass &sdSpi() {
  if (!SD_OWN_BUS) return SPI;
  static SPIClass bus(HSPI);
  return bus;
}
// Starts the bus(es): the screen's, and the microSD's if it has its own
[[maybe_unused]] static void boardSpiBegin() {
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI);
  if (SD_OWN_BUS && !SD_NATIVE) sdSpi().begin(SD_SCK, SD_MISO, SD_MOSI);
}
// Mounts the microSD at `mp` (hz: the bus speed asked; the card may go slower)
[[maybe_unused]] static bool sdMount(uint32_t hz, const char *mp, uint8_t files) {
#if SD_NATIVE
  if (SD_D1 < 0) {                                                        // one data line wired (D3 kept high: the SD bus)
    pinMode(SD_D3, OUTPUT); digitalWrite(SD_D3, HIGH);
    static bool one = SD_MMC.setPins(SD_SCK, SD_MOSI, SD_MISO);
    (void)one;
    if (SD_MMC.begin(mp, true, false, hz / 1000, files)) return true;
    SD_MMC.end();
    return SD_MMC.begin(mp, true, false, 4000, files);
  }
  static bool pins = SD_MMC.setPins(SD_SCK, SD_MOSI, SD_MISO, SD_D1, SD_D2, SD_D3);
  (void)pins;
  if (SD_MMC.begin(mp, false, false, hz / 1000, files)) return true;      // 4 data lines
  SD_MMC.end();
  return SD_MMC.begin(mp, true, false, 4000, files);                      // 1 line, slowly: a card or slot that won't do 4
#else
  if (SD.begin(SD_CS, sdSpi(), hz, mp, files)) return true;
  SD.end();
  if (SD.begin(SD_CS, sdSpi(), 4000000, mp, files)) return true;          // some cards only answer slower
  // A reset that didn't cut the power (a flash, the watchdog, the reset button) can leave the
  // card in the middle of a transfer: it doesn't answer until it is woken. Slowly: a long run
  // of clocks (it finishes what it was sending), STOP_TRANSMISSION, then the card is tried again.
  for (int attempt = 0; attempt < 3; attempt++) {
    SD.end();
    pinMode(LCD_CS, OUTPUT); digitalWrite(LCD_CS, HIGH);                  // the screen, on the same bus: away
    pinMode(SD_CS, OUTPUT);
    SPIClass &b = sdSpi();
    b.beginTransaction(SPISettings(400000, MSBFIRST, SPI_MODE0));
    digitalWrite(SD_CS, HIGH);
    for (int i = 0; i < 20; i++) b.transfer(0xFF);
    digitalWrite(SD_CS, LOW);
    for (int i = 0; i < 2048; i++) b.transfer(0xFF);
    const uint8_t stop[] = {0x4C, 0, 0, 0, 0, 0x61};                    // CMD12
    for (uint8_t c : stop) b.transfer(c);
    for (int i = 0; i < 64 && b.transfer(0xFF) != 0xFF; i++) {}
    digitalWrite(SD_CS, HIGH);
    for (int i = 0; i < 20; i++) b.transfer(0xFF);
    b.endTransaction();
    delay(50 + attempt * 100);
    if (SD.begin(SD_CS, sdSpi(), 4000000, mp, files)) { Serial.printf("microSD: woken (try %d)\n", attempt + 1); return true; }
  }
  return false;
#endif
}
#endif
