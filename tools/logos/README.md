# QuasiOS intro logos on the microSD

The board plays an intro at every power-on and reboot (not when a restart only
opens another app), and every other time between the home-screen pages. It
picks at random among the 5 built into the firmware (`src/logo.h`) and the
`.qlg` files in `/.sys/logos/` on the microSD. Logos on the card cost nothing
in flash.

The logo designs (`scenes.py`, the `.qlg` files, the previews) are © Zapirio,
all rights reserved, not under the Apache License (`TRADEMARKS.md`). The
format and the tools (`qlg.py`, `make_logos.py`) are Apache 2.0: make your
own logos with them.

- **Install**: copy `sd-card/.sys/logos/` to the card (the `.sys` folder is
  hidden on most PCs), or NAS page -> Screen -> Intro logos -> Add logos.
- **Try one**: NAS page -> Screen -> Intro logos, tap its name.
- **Make or change them**: `python3 tools/logos/make_logos.py [names]`
  (needs Pillow and the free fonts listed in `qlg.py`). Each scene is a
  function in `scenes.py` that draws one frame at time t; previews go to
  `tools/logos/preview/`.
- **Format** (`.qlg`): 160x80, 20 fps, up to 256 colours, frames packed as
  runs. The details are in `src/logo.h` (namespace `qlg`). A logo smaller than
  the screen is centred and enlarged by a whole factor.
- **E-ink** (`make_eink.py`): the last frame of every spot as a still picture
  for e-ink screens, reduced to their inks (black/white, + red, + yellow, all
  four), in `sd-card/.sys/eink/`. Format `.qei` (2 bits per pixel), described in
  the script and in `src/eink.h`.
