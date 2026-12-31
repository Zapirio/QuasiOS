// QuasiOS (Apache 2.0): the constant tables stay in flash on the ESP32 (no PROGMEM needed)
#pragma once
#ifndef PROGMEM
#define PROGMEM
#endif
#ifndef pgm_read_byte
#define pgm_read_byte(addr) (*(const unsigned char *)(addr))
#define pgm_read_word(addr) (*(const unsigned short *)(addr))
#endif
