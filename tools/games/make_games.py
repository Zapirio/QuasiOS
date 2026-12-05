#!/usr/bin/env python3
# Puts together the QuasiOS games (script apps, category "Games"):
#   examples/script-apps/<game>/   app.json, page.html (the game), board.lua (its title on the
#                                   board's screen), pictures (tools/games/make_art.py)
#   + tools/games/retro.js and tools/games/main.lua, the same in every game, copied in;
#   -> examples/script-apps/<game>.zip      to install from the NAS (App Installer)
#   python3 tools/games/make_games.py           all of them
#   python3 tools/games/make_games.py --send    also installs them on the board over USB, the way the
#                                               App Installer does (tools/app_install.py: microSD only)
import json, os, shutil, sys, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
APPS = os.path.join(ROOT, 'examples', 'script-apps')
GAMES = ['quasi-racer', 'iron-gloves', 'viking-fury', 'ptero-hunt']
SHARED = ['retro.js', 'main.lua']
send = '--send' in sys.argv

for g in GAMES:
    src = os.path.join(APPS, g)
    for f in SHARED:
        shutil.copy(os.path.join(HERE, f), os.path.join(src, f))
    man = json.load(open(os.path.join(src, 'app.json')))
    assert man['id'] == g and man['category'] == 'Games', g
    files = sorted(f for f in os.listdir(src) if os.path.isfile(os.path.join(src, f)) and not f.startswith('.'))
    total = sum(os.path.getsize(os.path.join(src, f)) for f in files)
    assert len(files) <= 32 and total <= 1 << 20, f'{g}: too big ({len(files)} files, {total} B)'
    with zipfile.ZipFile(os.path.join(APPS, g + '.zip'), 'w', zipfile.ZIP_DEFLATED) as z:
        for f in files:
            z.write(os.path.join(src, f), f'{g}/{f}')
    print(f'{g:14s} {len(files):2d} files {total / 1024:6.1f} KB')
if send:                                                    # onto the board, through the App Installer (tools/app_install.py)
    sys.path.insert(0, os.path.join(ROOT, 'tools'))
    from app_install import install
    from sd_send import open_port
    s = open_port()
    for g in GAMES:
        install(s, os.path.join(APPS, g + '.zip'))
