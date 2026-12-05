// The board profile: everything QuasiOS needs to know about the board it runs on.
// Used by QuasiOS (kernel.h) and by the loader (loader/loader.cpp), so the two can
// never disagree on a pin.
//
// One block per board. The block is chosen with a build flag in platformio.ini
// (-DBOARD_<NAME>); without one, QuasiPC (ESP32-C6). To add a board:
//   1. copy the QuasiPC block, give it its own #elif defined(BOARD_<NAME>);
//   2. fill in the pins and the notes below (datasheet of the chip and of the board);
//   3. add a PlatformIO environment with its "board =", -DBOARD_<NAME> and a
//      partition table that fits its flash (partitions_quasi.csv is for 4 MB).
// What each board can or can't do beyond this (USB drive, Bluetooth built in,
// PSRAM...) is listed in its block as notes, and in docs/APP_DEVELOPMENT.txt.
#pragma once
#include <stdint.h>

#if !defined(BOARD_QUASIPC_C6)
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
static const int SD_CS = 4;
static const int PIN_BOOT = 9;                              // BOOT button, LOW when pressed
[[maybe_unused]] static const int8_t BL_PIN = 3;                             // the screen's backlight (-1: none / unknown)
[[maybe_unused]] static const bool BL_ACTIVE_LOW = false;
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

#else
#error "Unknown board: add its block to src/board.h"
#endif
