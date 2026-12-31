# Helix AAC decoder (for QuasiOS's board radio)

The fixed-point HE-AAC decoder of the Helix DNA project (RealNetworks, 2005), used by
`src/audio.h` on the boards with `BOARD_RADIO` (the ESP32-S3) to play AAC internet radios.

- The decoder's files (`*.c`, `*.h` except the three below) are RealNetworks' code under the
  **RealNetworks Public Source License** (RPSL, `RPSL.txt`), taken as adapted for ESP32 in
  pschatzmann/arduino-libhelix (from earlephilhower/ESP8266Audio).
- `ConfigHelix.h`, `utils/helix_pgm.h`, `utils/helix_memory.h` and `helix_memory.c` are
  QuasiOS's own (Apache 2.0): the glue the decoder asks for.
- AAC is a patented format: for commercial products, the usual AAC licensing may apply.
