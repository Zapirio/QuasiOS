# The QuasiOS games

Four script apps (category "Games"), early-90s style: **Quasi Racer**,
**Iron Gloves**, **Viking Fury**, **Ptero Hunt**. Each one lives in
`examples/script-apps/<game>/`:

| File | What |
|---|---|
| `page.html` | the game on the phone, on a 320x200 canvas (and the joypad when it's played on the board) |
| `board.lua` | the game on the QuasiPC's screen (160x80, Lua) and its title picture |
| `app.json` | name, icon, permissions (`screen`, `web`, `storage`) |
| `*.png` | titles and big words, made by `make_art.py` |
| `retro.js`, `main.lua` | copied in from here, the same in every game |

Shared, in this folder:
- `retro.js`: the screen (320x200, a 5x7 pixel font, gradient titles), the
  joypad on the phone and the keys on a computer, chiptune sounds, the high
  scores (initials, the table).
- `main.lua`: the board's side. Played on the QuasiPC: the game's loop (30
  steps a second, drawn with `screen.frame`/`screen.show`), the joypad from
  the phone (`/pad`: the keys held; it answers with the sounds to play), the
  title, game over, initials and the table. Played on the phone: the title,
  the record and the live score on the board's screen. Both: the ten best
  scores in `data/scores.json` on the microSD.

When a game opens, the page asks where to play (if the board has a screen);
"Play on" under the joypad changes it.
- `make_art.py`: the pictures, with the fonts of the intro spots
  (`tools/logos/qlg.py`).
- `make_games.py`: copies the shared files into each game, makes the `.zip`
  (App Installer); with `--send` also installs them on the board's microSD
  over USB, the way the App Installer does (`tools/app_install.py`, the
  first `/dev/ttyACM*` or `ttyUSB*`).

```
python3 tools/games/make_art.py          # after changing a title
python3 tools/games/make_games.py --send # assemble and install on the board
```

