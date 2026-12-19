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

#if !defined(BOARD_QUASIPC_C6) && !defined(BOARD_WAVESHARE_S3_LCD147)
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

#else
#error "Unknown board: add its block to src/board.h"
#endif

// The screen's settings (Settings > Screen, saved in NVS "lcd"/"cfg2"): the same layout
// for QuasiOS and the loader. w/h are the native (portrait) size; offsets shift the
// visible window inside the controller RAM.
struct LcdCfg {
  uint8_t drv = LCD_DEF_DRV;   // 0 = ST7735, 1 = ST7789, 2 = e-ink (SSD1680, eink.h)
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
#if defined(BOARD_QUASIPC_C6)
  return SPI;
#else
  static SPIClass bus(HSPI);
  return bus;
#endif
}
// Starts the bus(es): the screen's, and the microSD's if it has its own
[[maybe_unused]] static void boardSpiBegin() {
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI);
  if (SD_OWN_BUS && !SD_NATIVE) sdSpi().begin(SD_SCK, SD_MISO, SD_MOSI);
}
// Mounts the microSD at `mp` (hz: the bus speed asked; the card may go slower)
[[maybe_unused]] static bool sdMount(uint32_t hz, const char *mp, uint8_t files) {
#if SD_NATIVE
  static bool pins = SD_MMC.setPins(SD_SCK, SD_MOSI, SD_MISO, SD_D1, SD_D2, SD_D3);
  (void)pins;
  if (SD_MMC.begin(mp, false, false, hz / 1000, files)) return true;      // 4 data lines
  SD_MMC.end();
  return SD_MMC.begin(mp, true, false, 4000, files);                      // 1 line, slowly: a card or slot that won't do 4
#else
  if (SD.begin(SD_CS, sdSpi(), hz, mp, files)) return true;
  SD.end();
  return SD.begin(SD_CS, sdSpi(), 4000000, mp, files);                    // some cards only answer slower
#endif
}
#endif
