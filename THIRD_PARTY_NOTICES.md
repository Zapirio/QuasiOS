# Third-party software and assets

QuasiPC / QuasiOS includes or is built with the components below. Their
licenses allow publishing this project and distributing the firmware, with
the conditions noted. Firmware images (`firmware.bin`, `quasios-bt.bin`) must
be distributed together with this file and the source code of this project.

## Built into the firmware

| Component | Where | License | Conditions |
|---|---|---|---|
| Arduino core for ESP32 (Espressif) | framework | LGPL-2.1-or-later | Statically linked: the full source of this project is published, so users can rebuild and relink the firmware. Keep it that way for every binary you distribute. |
| ESP-IDF (Espressif): FreeRTOS, lwIP, mbedTLS, Bluetooth stack, drivers | framework | Apache-2.0 (FreeRTOS: MIT; lwIP: BSD-3-Clause; newlib: BSD-style) | Keep their notices; Apache-2.0: include the license text with binaries. |
| Lua 5.4.7 | `lib/lua` | MIT, Copyright (C) 1994-2024 Lua.org, PUC-Rio | Keep the copyright notice (it is in `lua.h`). |
| GFX Library for Arduino (Arduino_GFX), moononournation | PlatformIO library | BSD (license.txt: Copyright (c) 2012 Adafruit Industries; based on Adafruit GFX) | Keep the copyright notice and disclaimer. |
| JPEGDEC, BitBank Software | PlatformIO library | Apache-2.0, Copyright 2020 BitBank Software | Include the license text with binaries. |
| U8g2, olikraus (only the font `u8g2_font_6x10_tf`) | PlatformIO library | Library: BSD-2-Clause. The 6x10 font comes from the X11 "misc-fixed" fonts: public domain. | Keep the BSD notice. |
| bb_spi_lcd, BitBank Software | downloaded as a dependency of Arduino_GFX, not linked | Apache-2.0 | none (not in the firmware) |

## Inside the example script apps (`examples/script-apps/`)

| Component | Where | License | Conditions |
|---|---|---|---|
| jSquash (@jsquash/jpeg 1.6.0, @jsquash/webp 1.5.0, @jsquash/oxipng 2.3.0), built from Squoosh: MozJPEG, libwebp, oxipng | `image-compressor/` (`*_enc.js/.wasm`, `squoosh_oxipng*`) | Apache-2.0 | Unchanged; the license texts are in `image-compressor/licenses.txt`, shipped inside the app. |
| UPNG.js 2.1.0 (Photopea), pako_deflate 1.0.11 | `image-compressor/upng.js` | MIT | Keep the notices (`licenses.txt`). |
| pdf-lib 1.17.1, @pdf-lib/fontkit 1.1.1; PDF.js (pdfjs-dist 6.5.438) with OpenJPEG, qcms, PDFium JBIG2; @jsquash/jpeg 1.6.0 (MozJPEG); DejaVu fonts 2.37; Tesseract.js 7.0.0, tesseract.js-core 6.1.2 (Tesseract, Leptonica) and the English and Italian models | `pdf-tools/` | MIT; Apache-2.0 (OpenJPEG BSD-2-Clause, qcms MIT, JBIG2 BSD-3-Clause); Apache-2.0 (MozJPEG IJG, BSD-3-Clause, zlib); Bitstream Vera licence; Apache-2.0 (Leptonica BSD-2-Clause) | Unchanged; the license texts are in `pdf-tools/licenses.txt`, shipped inside the app. |
| Mozilla Readability 0.6.0; PDF.js (pdfjs-dist 6.5.438) with OpenJPEG, qcms, PDFium JBIG2 | `library/` | Apache-2.0 (OpenJPEG BSD-2-Clause, qcms MIT, JBIG2 BSD-3-Clause) | Unchanged; the license texts are in `library/licenses.txt`, shipped inside the app. |

## The web installer (`web/installer/`, on GitHub Pages)

| Component | Where | License | Conditions |
|---|---|---|---|
| esptool-js 0.7.1 (Espressif), with pako 2.1 and atob-lite 2.0 inlined | `web/installer/esptool-js/bundle.js` | Apache-2.0 (pako, atob-lite: MIT) | Unchanged; licenses in `web/installer/esptool-js/` (LICENSE, LICENSE-pako, LICENSE-atob-lite.md). |

## Used only on the computer, to build things

| Component | Used by | License |
|---|---|---|
| PlatformIO, esptool | building and flashing | Apache-2.0 / GPL-2.0 (tools only, not distributed with the firmware) |
| Python, Pillow | `tools/logos`, `tools/pets` | PSF / MIT-CMU (HPND) |
| pyserial | test and copy scripts | BSD-3-Clause |

## Fonts used to draw the intro logos (`tools/logos`, output in `sd-card/.sys/logos`)

The `.qlg` files contain only pictures drawn with these fonts, not the
fonts: all their licenses allow this.

Roboto (Apache-2.0), Inter, Lato, Michroma, Noto Sans Runic, UnifrakturCook (SIL OFL 1.1),
DejaVu (Bitstream Vera license), Droid Sans Fallback (Apache-2.0),
URW base35: C059, Z003, URW Gothic (AGPL-3.0 with font exception).
The fonts themselves are not part of this project: `make_logos.py` uses the
ones installed on the computer.

## Artwork

The logos, the QuasiPets sprites, the screen animations and the icons of the
pages are original drawings made for this project. The intro logos and the
QuasiPets characters are © Zapirio, all rights reserved, and not under the
Apache License (`TRADEMARKS.md`). Emoji are drawn by the
viewer's own device fonts. The Bitcoin sign (₿) is public domain. Names of
services in the page footer (YouTube, Telegram, GitHub) are plain text links.
