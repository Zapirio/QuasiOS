#!/usr/bin/env python3
# Makes the intro logos for the microSD: sd-card/.sys/logos/*.qlg
# (copy the folder to the card, or add the files from the NAS: Screen > Intro logos).
#   python3 tools/logos/make_logos.py            all of them
#   python3 tools/logos/make_logos.py neon ufo   only those whose name contains a word
# Needs Pillow. Previews (GIF and a contact sheet) go to tools/logos/preview/.
import os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image
from qlg import *
import scenes

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'sd-card', '.sys', 'logos')
PREV = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'preview')
os.makedirs(OUT, exist_ok=True); os.makedirs(PREV, exist_ok=True)
want = sys.argv[1:]
sheet_rows = []
for entry in scenes.SCENES:                  # (name, function[, seconds]): DUR when not given
    name, fn = entry[0], entry[1]
    nf = round((entry[2] if len(entry) > 2 else DUR) * 1000 / MS)
    if want and not any(w in name for w in want):
        continue
    t0 = time.time()
    frames = [fn(i * MS / 1000) for i in range(nf)]
    q, size = write_qlg(os.path.join(OUT, name + '.qlg'), frames)
    rgb = [f.convert('RGB').resize((SW * 2, SH * 2), Image.NEAREST) for f in q]   # 2x: the previews stay light
    rgb[0].save(os.path.join(PREV, name + '.gif'), save_all=True, append_images=rgb[1:], duration=MS, loop=0)
    sheet_rows.append((name, [q[int(len(q) * p)].convert('RGB') for p in (0.25, 0.5, 0.75, 0.99)]))
    print(f'{name:22s} {size / 1024:6.1f} KB  {time.time() - t0:4.1f} s')
if sheet_rows and not want:   # the contact sheet only when all of them were made
    sh = Image.new('RGB', (4 * (SW * 2 + 4), len(sheet_rows) * (SH * 2 + 4)), (40, 40, 40))
    for r, (n, fr) in enumerate(sheet_rows):
        for c, f in enumerate(fr):
            sh.paste(f.resize((SW * 2, SH * 2), Image.NEAREST), (c * (SW * 2 + 4), r * (SH * 2 + 4)))
    sh.quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).save(os.path.join(PREV, 'sheet.png'), optimize=True)   # palette PNG: ~1/4 the size
