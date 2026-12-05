#!/usr/bin/env python3
# Makes the still logos for e-ink screens: the last frame of every intro spot
# (scenes.py), reduced to the inks of the panel, in sd-card/.sys/eink/:
#   bw/    black and white          bwr/   + red
#   bwy/   + yellow                 bwry/  + red and yellow (4-colour panels)
# The board picks the folder that matches its panel (Settings > Panel) and shows
# one logo, fitted to the screen (src/eink.h).
#   python3 tools/logos/make_eink.py            all of them
#   python3 tools/logos/make_eink.py neon ufo   only those whose name contains a word
# Needs Pillow. A preview sheet goes to tools/logos/preview/eink.png.
#
# .qei format: "QEI1", u16 width, u16 height (little endian), then the rows,
# 4 pixels per byte, the first one in the top 2 bits: 0 white, 1 black,
# 2 red, 3 yellow. 400x200 = 20 KB. Black and white only: "QEB1", 8 pixels per
# byte, the first one in the top bit, 1 = black (10 KB).
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image, ImageEnhance
from qlg import DUR, MS
import scenes

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'sd-card', '.sys', 'eink')
PREV = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'preview')
SIZE = (400, 200)
INK = {0: (255, 255, 255), 1: (0, 0, 0), 2: (200, 0, 0), 3: (230, 200, 0)}   # code -> colour used to match
SETS = {'bw': [0, 1], 'bwr': [0, 1, 2], 'bwy': [0, 1, 3], 'bwry': [0, 1, 2, 3]}


def reduce(img, codes):
    """Floyd-Steinberg to the inks of one panel; returns (codes per pixel, preview image)."""
    pal = Image.new('P', (1, 1))
    flat = [c for k in codes for c in INK[k]]
    pal.putpalette(flat + [0, 0, 0] * (256 - len(codes)))
    q = img.quantize(palette=pal, dither=Image.Dither.FLOYDSTEINBERG)
    return [codes[i] for i in q.getdata()], q.convert('RGB')


def write(path, w, h, px, bits):
    data = bytearray((b'QEI1' if bits == 2 else b'QEB1') + struct.pack('<HH', w, h))
    rb = (w * bits + 7) // 8
    for y in range(h):
        row = bytearray(rb)
        for x in range(w):
            if bits == 2:
                row[x >> 2] |= px[y * w + x] << (6 - 2 * (x & 3))
            elif px[y * w + x]:
                row[x >> 3] |= 0x80 >> (x & 7)
        data += row
    with open(path, 'wb') as fh:
        fh.write(data)


want = sys.argv[1:]
for v in SETS:
    os.makedirs(os.path.join(OUT, v), exist_ok=True)
os.makedirs(PREV, exist_ok=True)
rows = []
for entry in scenes.SCENES:
    name, fn = entry[0], entry[1]
    if want and not any(w in name for w in want):
        continue
    last = fn((entry[2] if len(entry) > 2 else DUR) - MS / 1000).convert('RGB').resize(SIZE, Image.LANCZOS)
    last = ImageEnhance.Contrast(last).enhance(1.3)                    # inks are few: a little more contrast
    row = [last]
    for v, codes in SETS.items():
        px, prev = reduce(last, codes)
        write(os.path.join(OUT, v, name + '.qei'), SIZE[0], SIZE[1], px, 1 if v == 'bw' else 2)
        row.append(prev)
    rows.append(row)
    print('%-22s ok' % name)
if rows and not want:   # the preview sheet only when all of them were made
    w, h = SIZE[0] // 2, SIZE[1] // 2
    sh = Image.new('RGB', (5 * (w + 4), len(rows) * (h + 4)), (90, 90, 90))
    for r, row in enumerate(rows):
        for c, im in enumerate(row):
            sh.paste(im.resize((w, h), Image.NEAREST), (c * (w + 4), r * (h + 4)))
    sh.quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).save(os.path.join(PREV, 'eink.png'), optimize=True)   # palette PNG: ~1/3 the size
