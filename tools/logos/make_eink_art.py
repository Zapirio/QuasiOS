#!/usr/bin/env python3
# Still pictures made FOR e-ink, one per intro spot: drawn with the panel's inks only
# (white, black, red, yellow: flat areas, no dithering), square, at the panel's own size.
# The spots' last frames (make_eink.py) are 160x80 pictures full of shades: on paper
# they turn to noise, and a square panel shows them as a thin strip. These are
# drawn again, the same subject as the spot.
#
# Output: sd-card/.sys/eink/<bw|bwr|bwy|bwry>/<spot name>-sq.qei (200x200). On a
# square panel the board shows these instead of the spot's frame (src/eink.h).
# Panels with fewer inks get the same drawing with the missing inks swapped
# (INKMAP below: chosen per ink, not by colour distance).
#   python3 tools/logos/make_eink_art.py          all of them
#   python3 tools/logos/make_eink_art.py ufo      only those whose name contains a word
# Preview: tools/logos/preview/eink_art.png.
# The designs are (c) 2026 Zapirio, all rights reserved, as the spots (TRADEMARKS.md).
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image, ImageDraw
from qlg import F, fit, rnd

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
OUT = os.path.join(ROOT, 'sd-card', '.sys', 'eink')
PREV = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'preview')
N = 200                     # the picture, in panel pixels
K = 4                       # drawn K times bigger, then each KxK block takes its most used ink
WH, BK, RD, YE = 0, 1, 2, 3
RGB = {WH: (255, 255, 255), BK: (0, 0, 0), RD: (200, 20, 20), YE: (235, 200, 0)}
# what each ink becomes on a panel that lacks it
INKMAP = {'bwry': {WH: WH, BK: BK, RD: RD, YE: YE},
          'bwr': {WH: WH, BK: BK, RD: RD, YE: RD},
          'bwy': {WH: WH, BK: BK, RD: BK, YE: YE},
          'bw': {WH: WH, BK: BK, RD: BK, YE: WH}}


class Pic:
    """A drawing in panel units (0..200), on an index image K times bigger."""
    def __init__(self, bg):
        self.im = Image.new('P', (N * K, N * K), bg)
        self.d = ImageDraw.Draw(self.im)

    def p(self, pts):
        return [(x * K, y * K) for x, y in pts]

    def poly(self, pts, fill, outline=None, w=0):
        self.d.polygon(self.p(pts), fill=fill)
        if outline is not None:
            self.line(pts + [pts[0]], outline, w)

    def line(self, pts, ink, w):
        self.d.line(self.p(pts), fill=ink, width=max(1, int(w * K)), joint='curve')
        for x, y in pts[:: max(1, len(pts) - 1)]:            # round ends
            self.circle(x, y, w / 2, ink)

    def ell(self, x0, y0, x1, y1, fill, outline=None, w=0):
        self.d.ellipse((x0 * K, y0 * K, x1 * K, y1 * K), fill=fill, outline=outline, width=int(w * K) if outline is not None else 0)

    def circle(self, x, y, r, fill, outline=None, w=0):
        self.ell(x - r, y - r, x + r, y + r, fill, outline, w)

    def rect(self, x0, y0, x1, y1, fill):
        self.d.rectangle((x0 * K, y0 * K, x1 * K - 1, y1 * K - 1), fill=fill)

    def text(self, s, key, cx, cy, maxw, maxh, fill, stroke=0, sfill=None):
        f = fit(key, s, maxw * K, maxh * K, stroke * K)
        l, t, r, b = f.getbbox(s, stroke_width=int(stroke * K))
        self.d.text((cx * K - (l + r) / 2, cy * K - (t + b) / 2), s, font=f, fill=fill,
                    stroke_width=int(stroke * K), stroke_fill=sfill)

    def star(self, cx, cy, r, fill, outline=None, w=0, pts=4):
        v = []
        for k in range(pts * 2):
            a = -math.pi / 2 + k * math.pi / pts
            rr = r if k % 2 == 0 else r * 0.28
            v.append((cx + math.cos(a) * rr, cy + math.sin(a) * rr))
        self.poly(v, fill, outline, w)

    def codes(self):
        """The panel picture: each KxK block -> its most used ink (crisp edges, no stray colours)."""
        src = self.im.load()
        out = []
        for by in range(N):
            for bx in range(N):
                cnt = [0, 0, 0, 0]
                for y in range(by * K, by * K + K):
                    for x in range(bx * K, bx * K + K):
                        cnt[src[x, y] & 3] += 1
                out.append(cnt.index(max(cnt)))
        return out


def snow(pic, n, seed, y0, y1, ink, rmax=1.6):
    for k in range(n):
        x, y = rnd(seed + k * 3) * N, y0 + rnd(seed + k * 3 + 1) * (y1 - y0)
        pic.circle(x, y, 0.7 + rnd(seed + k * 3 + 2) * rmax, ink)


# ---------------------------------------------------------------- 12: the flying saucer
def ufo():
    """Night: the saucer has just set the letters down in its beam."""
    p = Pic(BK)
    for k in range(46):                                                   # stars
        x, y = rnd(k + 9100) * N, rnd(k + 9101) * 128
        p.circle(x, y, 0.6 + rnd(k + 9102) * 0.9, WH)
    for x, y, r in ((24, 22, 5), (176, 40, 4), (150, 12, 3), (38, 100, 3)):
        p.star(x, y, r, YE)
    p.circle(168, 104, 13, WH)                                            # a moon, bitten by the night
    p.circle(162, 99, 12, BK)
    p.poly([(90, 74), (110, 74), (176, 152), (24, 152)], YE)              # the beam
    for k in range(5):                                                    # its scan lines
        y = 92 + k * 12
        half = 10 + (y - 74) / 78 * 66
        p.line([(100 - half + 4, y), (100 + half - 4, y)], BK, 0.8)
    p.rect(0, 150, N, N, WH)                                              # the ground
    p.ell(14, 143, 186, 160, YE)                                          # the pool of light on it
    p.line([(0, 150), (14, 150)], BK, 1.2); p.line([(186, 150), (200, 150)], BK, 1.2)
    p.text('QUASI OS', 'black', 100, 176, 186, 34, BK)
    # the saucer
    p.ell(80, 30, 120, 66, WH, BK, 2.5)                                   # dome
    p.d.arc((86 * K, 36 * K, 110 * K, 60 * K), 200, 250, fill=BK, width=int(2 * K))   # its glint
    p.ell(44, 54, 156, 82, WH, BK, 3)                                     # disc
    p.ell(44, 64, 156, 82, BK)                                            # its dark underside
    p.line([(46, 66), (154, 66)], BK, 2)
    for i, x in enumerate((60, 80, 100, 120, 140)):                       # the lights
        p.circle(x, 73, 4.2, RD if i % 2 == 0 else YE)
    return p


# ---------------------------------------------------------------- 23: the pterodactyl's tattoo
def ptero():
    """Seen from above, wings open, the tattoo on its right wing."""
    p = Pic(WH)
    p.circle(172, 30, 20, RD)                                             # the sun
    for cx, cy, s in ((160, 150, 0.9), (34, 150, 0.75)):                  # clouds: lumps on a flat base
        lumps = [(-14, 4, 9), (-4, -2, 12), (9, 1, 10), (18, 6, 7)]
        for dx, dy, r in lumps:
            p.circle(cx + dx * s, cy + dy * s, r * s + 1.6, BK)
        for dx, dy, r in lumps:
            p.circle(cx + dx * s, cy + dy * s, r * s, WH)
        p.rect(cx - 26 * s, cy + 7 * s, cx + 28 * s, cy + 16 * s, WH)
        p.line([(cx - 22 * s, cy + 9 * s), (cx + 24 * s, cy + 9 * s)], BK, 1.6)
    k, cx, cy = 1.42, 72, 90                                              # the bird: units of the spot's drawing
    U = lambda pts: [(cx + x * k, cy + y * k) for x, y in pts]
    for sg in (-1, 1):
        lead = [(6, -8), (40, -21), (62, -18), (97, 6)]
        trail = [(84, 10), (70, 12), (56, 17), (40, 19), (24, 24), (9, 20)]
        p.poly(U([(sg * x, y) for x, y in lead + trail]), YE, BK, 1.6)   # membrane
        for j in range(5):                                                # its fibres
            x0 = 14 + j * 15
            p.line(U([(sg * x0, -12 - j * 1.5), (sg * (x0 + 2), 20 - j * 2)]), BK, 0.6)
        p.line(U([(sg * x, y) for x, y in lead]), BK, 4.2)                # the leading bone
        p.line(U([(sg * x, y) for x, y in lead]), WH, 2.0)
        for j in range(3):                                                # the fingers at the wrist
            p.line(U([(sg * 62, -18), (sg * (60 + j * 2.5), -24 - j * 0.6)]), BK, 1.0)
        p.line(U([(sg * 9, 20), (sg * 11, 29)]), BK, 1.6)                 # legs
    p.poly(U([(0, 20), (-1.5, 31), (1.5, 31)]), BK)                       # tail
    p.ell(cx - 7 * k, cy - 16 * k, cx + 7 * k, cy + 21 * k, RD, BK, 1.4)  # body
    p.line(U([(0, -13), (0, 18)]), BK, 1.2)
    p.poly(U([(-2.6, -14), (2.6, -14), (2, -30), (-2, -30)]), RD, BK, 1.2)   # neck
    p.poly(U([(0, -24), (-3, -33), (0, -31), (3, -33)]), BK)               # the crest, back over the neck
    p.poly(U([(-5.5, -28), (5.5, -28), (6, -35), (3, -41), (1, -55), (0, -60), (-1, -55), (-3, -41), (-6, -35)]), RD, BK, 1.2)   # head and beak
    p.line(U([(0, -42), (0, -57)]), BK, 0.7)                              # the beak's line
    for sg in (-1, 1):
        p.circle(cx + sg * 3.3 * k, cy - 34.4 * k, 1.3 * k, BK)
    p.text('QuasiOS', 'gothic', cx + 49 * k, cy + 2 * k, 52 * k, 15 * k, BK)   # the tattoo
    p.text('QUASI OS', 'black', 100, 184, 150, 24, BK)
    return p


# ---------------------------------------------------------------- 25: the cossack
def cossack():
    """The cossack in the snow, the sabre up, its tip shining."""
    p = Pic(YE)                                                           # a low winter sun: the sky
    p.rect(0, 150, N, N, WH)                                              # snow on the steppe
    p.line([(0, 150), (200, 150)], BK, 1.2)
    p.text('QUASI OS', 'black', 100, 20, 184, 30, BK)
    coat = BK
    p.poly([(22, 200), (178, 200), (160, 148), (124, 134), (76, 134), (40, 148)], coat)   # shoulders
    for side in (-1, 1):                                                  # gazyri: the cartridge loops
        for j in range(5):
            gx = 100 + side * (20 + j * 6)
            p.rect(gx - 2, 160 + j, gx + 2, 178 + j, WH)
            p.circle(gx, 159 + j, 2, YE)
    p.rect(90, 122, 110, 138, WH)                                         # neck
    p.line([(90, 122), (90, 138)], BK, 1.2); p.line([(110, 122), (110, 138)], BK, 1.2)
    p.ell(72, 70, 128, 132, WH, BK, 2)                                    # face
    for e in (-1, 1):
        p.circle(100 + e * 17, 112, 5.5, RD)                              # cheeks red with cold
    p.rect(86, 38, 114, 48, RD)                                           # the papakha: red top, black fur
    p.d.rounded_rectangle((66 * K, 44 * K, 134 * K, 78 * K), radius=6 * K, fill=BK)
    for r in range(3):                                                    # the fur's curls, in rows
        for j in range(7 - (r % 2)):
            x, y = 75 + j * 8.5 + (r % 2) * 4.2, 52 + r * 8
            p.d.arc(((x - 3) * K, (y - 3) * K, (x + 3) * K, (y + 3) * K), 200, 340, fill=WH, width=int(1.1 * K))
    for e in (-1, 1):
        p.poly([(100 + e * 5, 88), (100 + e * 21, 84), (100 + e * 21, 89), (100 + e * 5, 92)], BK)   # brows
        p.circle(100 + e * 12, 96, 2.2, BK)                               # eyes
    p.line([(100, 95), (96, 108), (103, 108)], BK, 1.4)                   # nose
    for e in (-1, 1):                                                     # the moustache, curled up
        p.poly([(100, 110), (100 + e * 11, 108), (100 + e * 24, 112), (100 + e * 35, 104), (100 + e * 39, 96),
                (100 + e * 36, 106), (100 + e * 24, 120), (100 + e * 9, 118), (100, 116)], BK)
    # the sabre, up from the right fist
    hx, hy, ang, L = 166, 162, -1.70, 104
    blade = [(hx + math.cos(ang) * L * v + math.cos(ang + math.pi / 2) * math.sin(v * math.pi) * 5,
              hy + math.sin(ang) * L * v + math.sin(ang + math.pi / 2) * math.sin(v * math.pi) * 5) for v in [i / 12 for i in range(13)]]
    p.line(blade, BK, 6)
    p.line(blade, WH, 3)
    p.line([(hx, hy), (hx - math.cos(ang) * 14, hy - math.sin(ang) * 14)], BK, 5)   # grip
    p.line([(150, 200), (hx, hy)], coat, 14)                              # arm
    p.circle(hx, hy, 6.5, WH, BK, 1.6)                                    # fist
    tx, ty = blade[-1]
    p.star(tx, ty, 17, WH, BK, 1.6)                                       # the glint
    p.star(tx - 13, ty + 14, 6, WH, BK, 1.2)
    snow(p, 34, 9400, 40, 146, WH, 1.4)
    return p


# ---------------------------------------------------------------- helpers for the others
def mask_text(s, key, maxw, maxh, stroke=0):
    """The text as an 'L' mask at K times the panel size (white = ink), tightly cropped."""
    f = fit(key, s, maxw * K, maxh * K, stroke * K)
    l, t, r, b = f.getbbox(s, stroke_width=int(stroke * K))
    m = Image.new('L', (r - l + 4, b - t + 4), 0)
    ImageDraw.Draw(m).text((2 - l, 2 - t), s, font=f, fill=255, stroke_width=int(stroke * K), stroke_fill=255)
    return m


def paste_mask(p, m, cx, cy, ink):
    p.im.paste(ink, (int(cx * K - m.width / 2), int(cy * K - m.height / 2)), m.point(lambda v: 255 if v > 127 else 0))


def rtext(p, s, key, cx, cy, maxw, maxh, ink, angle, stroke=0, sink=None):
    """Turned text (degrees, counter-clockwise), optionally with an outline of another ink."""
    if sink is not None:
        paste_mask(p, mask_text(s, key, maxw, maxh, stroke).rotate(angle, expand=True, resample=Image.BICUBIC), cx, cy, sink)
    m = mask_text(s, key, maxw, maxh, stroke)
    if sink is not None:                                  # the same box, without the outline
        f = fit(key, s, maxw * K, maxh * K, stroke * K)
        l, t, r, b = f.getbbox(s, stroke_width=int(stroke * K))
        m = Image.new('L', (r - l + 4, b - t + 4), 0)
        ImageDraw.Draw(m).text((2 - l, 2 - t), s, font=f, fill=255)
    paste_mask(p, m.rotate(angle, expand=True, resample=Image.BICUBIC), cx, cy, ink)


def fighter(p, x, y, face, pose, ink=BK):
    """A street fighter's silhouette, feet at y. pose: 'punch' or 'hit' (knocked back)."""
    lean = -face * 12 if pose == 'hit' else face * 2
    hx, hy = x + lean, y - 64
    p.line([(x - 4, y - 28), (x - 13, y)], ink, 6); p.line([(x + 4, y - 28), (x + 12, y - 1)], ink, 6)
    p.poly([(hx - 10, hy + 10), (hx + 10, hy + 10), (x + 7, y - 26), (x - 7, y - 26)], ink)
    p.circle(hx, hy, 8, ink)
    sx = hx + face * 6
    if pose == 'punch':
        p.line([(sx, hy + 14), (sx + face * 30, hy + 10)], ink, 5); p.circle(sx + face * 31, hy + 10, 5, ink)
        p.line([(hx - face * 6, hy + 14), (hx + face * 6, hy + 24), (hx + face * 12, hy + 10)], ink, 5)
    else:
        p.line([(sx, hy + 14), (sx - face * 20, hy - 6)], ink, 5); p.line([(hx - face * 6, hy + 14), (hx - face * 24, hy + 6)], ink, 5)


# ---------------------------------------------------------------- 01: street fight
def street_fight():
    p = Pic(RD)
    for k in range(3):                                                    # the sunset's bands
        p.rect(0, 64 + k * 8, N, 67 + k * 8, YE)
    x = 0
    for k in range(14):                                                   # the skyline, its windows
        w, h = 10 + rnd(k + 300) * 14, 14 + rnd(k + 301) * 30
        p.rect(x, 124 - h, x + w, 125, BK)
        for wy in range(int(130 - h), 120, 7):
            for wx in range(int(x + 3), int(x + w - 3), 5):
                if rnd(wx * 7 + wy) > 0.55:
                    p.rect(wx, wy, wx + 2, wy + 3, YE)
        x += w + 1
    p.rect(0, 124, N, N, WH)
    p.line([(0, 124), (N, 124)], BK, 1.5)
    for bx, full in ((8, 1.0), (108, 0.12)):                              # the health bars
        p.rect(bx - 1, 7, bx + 85, 17, BK)
        p.rect(bx + 1, 9, bx + 1 + 82 * full, 15, YE)
    fighter(p, 62, 196, 1, 'punch')
    fighter(p, 142, 196, -1, 'hit')
    p.star(118, 136, 11, YE, BK, 1.2, 6)                                  # the hit
    p.text('QUASI OS', 'fight', 100, 40, 190, 42, YE, 2.2, BK)
    p.text('K.O.', 'fight', 100, 112, 44, 16, YE, 1, BK)
    return p


# ---------------------------------------------------------------- 02: the imperial eagle
def imperial():
    p = Pic(BK)
    cx = 100
    for sg in (-1, 1):                                                    # the wings: feathers fanned up
        for j in range(7):
            a = math.radians(100 - j * 13) if sg > 0 else math.radians(80 + j * 13)
            a = math.pi - a if sg < 0 else a
            L = 54 - j * 3
            bx, by = cx + sg * 8, 50
            tip = (bx + sg * math.cos(math.radians(15 + j * 11)) * L, by - math.sin(math.radians(15 + j * 11)) * L + 10)
            p.poly([(bx, by - 3), (tip[0], tip[1]), (bx + sg * 6, by + 8)], YE, BK, 0.8)
    p.ell(cx - 10, 30, cx + 10, 66, YE, BK, 1.2)                          # body
    p.circle(cx, 26, 8, YE, BK, 1.2)                                      # head, beak
    p.poly([(cx + 6, 24), (cx + 15, 27), (cx + 6, 30)], YE, BK, 1)
    p.circle(cx + 2, 24, 1.5, BK)
    p.rect(cx - 2, 66, cx + 2, N, YE)                                     # the pole
    p.rect(22, 74, 178, 79, YE); p.circle(22, 76.5, 4, YE); p.circle(178, 76.5, 4, YE)
    p.rect(30, 80, 170, 168, RD)                                          # the banner
    p.rect(35, 85, 165, 87, YE); p.rect(35, 157, 165, 159, YE)
    for k in range(10):                                                   # its fringe
        x = 30 + k * 14
        p.poly([(x, 168), (x + 14, 168), (x + 7, 178)], YE)
    p.text('QUASI', 'roman', 100, 108, 120, 30, YE)
    p.text('OS', 'roman', 100, 136, 120, 26, YE)
    p.text('- IMPERIVM DIGITALE -', 'roman', 100, 151, 116, 8, YE)
    return p


# ---------------------------------------------------------------- 03: the poet and the quill
def poet_quill():
    p = Pic(WH)
    for k in range(14):                                                   # old parchment: a few stains
        p.circle(rnd(k + 700) * N, 70 + rnd(k + 701) * 120, 1 + rnd(k + 702) * 2, YE)
    p.text('Quasi OS', 'script', 100, 36, 186, 50, BK)
    p.d.arc((20 * K, 40 * K, 190 * K, 80 * K), 20, 160, fill=BK, width=int(1.4 * K))   # the flourish under it
    p.poly([(0, 200), (0, 150), (20, 132), (58, 128), (92, 146), (108, 200)], RD, BK, 1.4)   # shoulders in the red robe
    p.poly([(18, 160), (12, 96), (26, 72), (54, 66), (76, 78), (72, 150)], RD, BK, 1.6)       # the hood
    p.poly([(50, 82), (68, 80), (80, 96), (90, 110), (82, 114), (84, 124), (78, 128), (80, 136), (66, 146), (52, 140)], WH, BK, 1.4)   # face: nose, chin
    p.circle(72, 98, 1.8, BK)
    p.line([(64, 92), (74, 92)], BK, 1)
    for j in range(7):                                                    # the laurel
        x = 24 + j * 7
        p.ell(x, 66 - math.sin(j / 6 * math.pi) * 6, x + 8, 72 - math.sin(j / 6 * math.pi) * 6, YE, BK, 0.8)
    q0, q1 = (122, 186), (170, 104)                                       # the quill, writing
    p.poly([q0, (140, 140), q1, (156, 150)], WH, BK, 1.3)
    p.line([q0, q1], BK, 1)
    for k in range(6):
        v = 0.35 + k * 0.1
        x, y = q0[0] + (q1[0] - q0[0]) * v, q0[1] + (q1[1] - q0[1]) * v
        p.line([(x, y), (x + 10, y + 2)], BK, 0.6)
    p.line([(118, 192), (122, 186)], BK, 2)
    return p


# ---------------------------------------------------------------- 04: neon and the dancer
def neon_dancer():
    p = Pic(BK)
    for r in range(13):                                                   # the brick wall, barely there
        for c in range(7):
            x = c * 32 + (r % 2) * 16
            p.line([(x, r * 16), (x, r * 16 + 15)], RD, 0.5)
        p.line([(0, r * 16), (N, r * 16)], RD, 0.5)
    p.rect(14, 22, 186, 84, BK)
    p.text('QuasiOS', 'round', 100, 52, 168, 56, WH, 2.2, RD)
    p.rect(0, 186, N, N, BK); p.line([(10, 186), (190, 186)], RD, 2)
    x, y = 100, 186                                                       # the dancer, in neon tube
    for pts in ([(x, y - 46), (x - 6, y)], [(x, y - 46), (x + 30, y - 14)],               # legs, one kicking
                [(x, y - 46), (x - 2, y - 82)], [(x - 2, y - 78), (x - 18, y - 60)],     # body, arm on the hip
                [(x - 18, y - 60), (x - 8, y - 52)], [(x - 2, y - 78), (x + 8, y - 98), (x + 4, y - 116)]):   # the arm up
        p.line(pts, RD, 4); p.line(pts, WH, 1.4)
    p.circle(x - 2, y - 90, 7, BK, RD, 2.5)
    for k in range(5):                                                    # spiky hair
        a = math.radians(200 + k * 35)
        p.line([(x - 2 + math.cos(a) * 7, y - 90 + math.sin(a) * 7), (x - 2 + math.cos(a) * 12, y - 90 + math.sin(a) * 12)], RD, 2)
    return p


# ---------------------------------------------------------------- 05: military stencil
def military():
    p = Pic(YE)
    for k in range(26):                                                   # camouflage
        cx, cy, r = rnd(k + 500) * N, rnd(k + 501) * N, 10 + rnd(k + 502) * 16
        ink = BK if k % 2 else WH
        for j in range(3):
            p.circle(cx + (rnd(k * 5 + j) - 0.5) * r, cy + (rnd(k * 5 + j + 9) - 0.5) * r, r * 0.6, ink)
    p.rect(10, 36, 190, 146, BK)                                          # the stencilled plate
    p.rect(13, 39, 187, 143, WH)
    p.text('QUASI', 'black', 100, 70, 164, 46, BK)
    p.text('OS', 'black', 100, 118, 164, 44, BK)
    for x in range(22, 186, 15):                                          # stencil bridges and wear
        p.rect(x, 50, x + 1.6, 140, WH)
    for k in range(40):
        p.circle(16 + rnd(k + 550) * 168, 46 + rnd(k + 551) * 94, 0.8 + rnd(k + 552), WH)
    p.rect(0, 160, N, 182, BK)
    p.text('UNIT QPC-01', 'mono', 52, 171, 92, 12, WH)
    rtext(p, 'TOP SECRET', 'black', 140, 172, 70, 16, RD, 12)
    p.circle(178, 26, 13, WH, BK, 2)
    p.star(178, 26, 9, BK, pts=5)
    return p


# ---------------------------------------------------------------- 06: green and a bit high
def leaf(p, cx, cy, s, ink):
    for j, (a, L) in enumerate(((90, 1.0), (60, 0.85), (120, 0.85), (30, 0.62), (150, 0.62), (5, 0.36), (175, 0.36))):
        r = math.radians(a)
        tip = (cx + math.cos(r) * 60 * L * s, cy - math.sin(r) * 60 * L * s)
        n = (-math.sin(r), -math.cos(r))
        w = 9 * L * s
        pts = [(cx, cy)]
        for k in range(1, 8):                                             # serrated edges
            v = k / 8
            e = w * math.sin(v * math.pi) * (1.15 if k % 2 else 0.8)
            pts.append((cx + (tip[0] - cx) * v + n[0] * e, cy + (tip[1] - cy) * v + n[1] * e))
        pts.append(tip)
        for k in range(7, 0, -1):
            v = k / 8
            e = w * math.sin(v * math.pi) * (1.15 if k % 2 else 0.8)
            pts.append((cx + (tip[0] - cx) * v - n[0] * e, cy + (tip[1] - cy) * v - n[1] * e))
        p.poly(pts, ink)
        p.line([(cx, cy), tip], BK, 0.8)
    p.line([(cx, cy), (cx, cy + 40 * s)], ink, 2.5)


def green():
    p = Pic(BK)
    for k in range(9):                                                    # smoke rings drifting up
        cx, cy, r = 30 + rnd(k + 600) * 140, 10 + rnd(k + 601) * 70, 8 + rnd(k + 602) * 14
        p.d.arc(((cx - r) * K, (cy - r) * K, (cx + r) * K, (cy + r) * K), rnd(k) * 200, rnd(k) * 200 + 220, fill=WH, width=int(1.2 * K))
    p.text('Quasi OS', 'round', 100, 104, 186, 46, WH, 1.4, BK)
    leaf(p, 100, 66, 0.7, YE)
    p.text('~ chill mode on ~', 'round', 100, 150, 150, 14, YE)
    leaf(p, 24, 190, 0.45, YE); leaf(p, 176, 190, 0.45, YE)
    return p


# ---------------------------------------------------------------- 07: digital rain
def digital_rain():
    p = Pic(BK)
    chars = '01QUASIOS<>=+*:#'
    for c in range(18):
        x = 6 + c * 11
        top, n = rnd(c + 800) * 80 - 20, 5 + int(rnd(c + 801) * 12)
        for j in range(n):
            y = top + j * 11
            if 0 < y < 196:
                ch = chars[int(rnd(c * 31 + j) * len(chars))]
                p.text(ch, 'mono', x, y, 8, 9, YE if j == n - 1 else WH)
    p.rect(8, 64, 192, 146, BK)
    p.text('QUASI', 'mono', 100, 86, 176, 38, WH, 1.5, YE)
    p.text('OS', 'mono', 100, 128, 176, 34, WH, 1.5, YE)
    return p


# ---------------------------------------------------------------- 08: bitcoin
def bitcoin():
    p = Pic(BK)
    for k in range(22):                                                   # the candles, going up
        x = 8 + k * 8.5
        mid = 168 - k * 4.2 + (rnd(k + 850) - 0.5) * 14
        up = rnd(k + 851) > 0.25
        h = 6 + rnd(k + 852) * 10
        p.line([(x, mid - h - 4), (x, mid + h + 4)], WH, 0.8)
        p.rect(x - 2.5, mid - h, x + 2.5, mid + h, WH if up else RD)
    p.circle(62, 64, 44, YE, BK, 3)                                       # the coin
    p.circle(62, 64, 35, YE, BK, 1.5)
    p.text('B', 'black', 62, 64, 40, 46, BK)
    for dx in (-5, 4):
        p.rect(62 + dx, 34, 62 + dx + 3, 42, BK); p.rect(62 + dx, 86, 62 + dx + 3, 94, BK)
    p.text('QuasiOS', 'round', 138, 132, 116, 34, YE, 1.6, BK)
    p.text('HODL', 'mono', 150, 162, 60, 16, WH)
    return p


# ---------------------------------------------------------------- 09: the giant penguin
def penguin_kaiju():
    p = Pic(BK)
    for k in range(30):
        p.circle(rnd(k + 900) * N, rnd(k + 901) * 60, 0.7, WH)
    x = 0
    for k in range(12):                                                   # the city, one block on fire
        w, h = 12 + rnd(k + 910) * 10, 30 + rnd(k + 911) * 46
        p.rect(x, 200 - h, x + w, N, BK)
        p.line([(x, 200 - h), (x + w, 200 - h)], WH, 0.8); p.line([(x, 200 - h), (x, 200)], WH, 0.8)
        for wy in range(int(206 - h), 196, 7):
            for wx in range(int(x + 3), int(x + w - 2), 5):
                if rnd(wx * 3 + wy * 5) > 0.5:
                    p.rect(wx, wy, wx + 2, wy + 3, YE)
        x += w + 2
    bx, by = 34, 150                                                      # the laser hits here
    px_, py_ = 150, 112                                                   # the penguin
    p.ell(px_ - 38, py_ - 46, px_ + 38, 210, BK, WH, 2)
    p.ell(px_ - 26, py_ - 6, px_ + 26, 206, WH)
    p.circle(px_, py_ - 58, 26, BK, WH, 2)
    for e in (-1, 1):
        p.circle(px_ + e * 10, py_ - 62, 7, WH); p.circle(px_ + e * 10, py_ - 62, 3, BK)
    p.poly([(px_ - 7, py_ - 50), (px_ + 7, py_ - 50), (px_, py_ - 40)], YE)
    for e in (-1, 1):                                                     # flippers up
        p.poly([(px_ + e * 34, py_ - 20), (px_ + e * 56, py_ - 52), (px_ + e * 40, py_ + 10)], BK, WH, 1.6)
    for e in (-1, 1):                                                     # the lasers from its eyes
        p.line([(px_ + e * 10, py_ - 62), (bx, by)], RD, 2.6); p.line([(px_ + e * 10, py_ - 62), (bx, by)], YE, 0.8)
    p.star(bx, by, 16, YE, RD, 1.5, 6)
    p.text('QUASI', 'fight', 56, 26, 104, 34, YE, 1.6, RD)
    p.text('OS', 'fight', 56, 60, 104, 32, YE, 1.6, RD)
    return p


# ---------------------------------------------------------------- 10: synthwave
def synthwave():
    p = Pic(BK)
    cx, cy, r = 100, 108, 46                                              # the striped sun
    p.circle(cx, cy, r, YE)
    p.d.pieslice(((cx - r) * K, (cy - r) * K, (cx + r) * K, (cy + r) * K), 0, 180, fill=RD)
    for k in range(5):
        y = cy - 6 + k * 8
        p.rect(cx - r, y, cx + r, y + 1.5 + k * 0.7, BK)
    for k in range(9):                                                    # mountains
        x0 = k * 25 - 10
        p.poly([(x0, 128), (x0 + 14, 112 - rnd(k + 1000) * 12), (x0 + 30, 128)], BK, RD, 1.2)
    p.rect(0, 128, N, N, BK)
    p.line([(0, 128), (N, 128)], RD, 1.6)
    for k in range(1, 8):                                                 # the grid floor
        y = 128 + (k / 7) ** 1.8 * 72
        p.line([(0, y), (N, y)], RD, 1.0)
    for k in range(-8, 9):
        p.line([(100 + k * 6, 128), (100 + k * 40, 200)], RD, 1.0)
    p.text('QUASI OS', 'scifi', 100, 34, 188, 34, WH, 1.6, RD)
    return p


# ---------------------------------------------------------------- 11: black hole
def black_hole():
    p = Pic(BK)
    cx, cy = 100, 82
    for k in range(60):                                                   # light pulled in: streaks
        a = rnd(k + 1100) * 2 * math.pi
        r0 = 40 + rnd(k + 1101) * 50
        r1 = r0 + 6 + rnd(k + 1102) * 22
        p.line([(cx + math.cos(a) * r0, cy + math.sin(a) * r0 * 0.8), (cx + math.cos(a) * r1, cy + math.sin(a) * r1 * 0.8)], WH, 0.6)
    p.ell(cx - 78, cy - 18, cx + 78, cy + 18, RD)                         # the disc of matter
    p.ell(cx - 60, cy - 12, cx + 60, cy + 12, YE)
    for k in range(70):
        a, rr = rnd(k + 1150) * 2 * math.pi, 0.55 + rnd(k + 1151) * 0.5
        p.circle(cx + math.cos(a) * 78 * rr, cy + math.sin(a) * 18 * rr, 0.8 + rnd(k + 1152), WH if k % 3 else RD)
    p.circle(cx, cy, 26, WH)                                              # the photon ring, the hole
    p.circle(cx, cy, 23, BK)
    p.d.chord(((cx - 60) * K, (cy - 9) * K, (cx + 60) * K, (cy + 14) * K), 20, 160, fill=YE)   # the front of the disc
    p.text('QUASI OS', 'scifi', 100, 158, 188, 30, WH, 1.2, BK)
    return p


# ---------------------------------------------------------------- 13: hologram
def hologram():
    p = Pic(BK)
    p.poly([(20, 22), (180, 22), (112, 178), (88, 178)], BK)
    for t in range(0, 101, 4):                                            # the light cone, dotted
        v = t / 100
        p.circle(20 + (88 - 20) * v, 22 + 156 * v, 0.7, WH); p.circle(180 - (180 - 112) * v, 22 + 156 * v, 0.7, WH)
    p.ell(60, 172, 140, 186, BK, WH, 1.6)                                 # the projector
    p.ell(74, 175, 126, 183, YE)
    p.text('QUASI OS', 'scifi', 100, 74, 190, 34, WH, 1.4, YE)
    for k in range(12):                                                   # scan lines through the letters
        p.rect(0, 58 + k * 3, N, 58.8 + k * 3, BK)
    p.text('> SYSTEM ONLINE', 'mono', 100, 112, 140, 12, YE)
    return p


# ---------------------------------------------------------------- 14: viking runes
def viking_runes():
    p = Pic(WH)
    for k in range(120):                                                  # the stone's grain
        p.circle(rnd(k + 1400) * N, rnd(k + 1401) * N, 0.5 + rnd(k + 1402) * 1.3, BK)
    for k in range(6):
        x = rnd(k + 1410) * N
        p.line([(x, 40 + rnd(k) * 20), (x + 14, 60 + rnd(k) * 30), (x + 8, 90)], BK, 0.7)
    for y in (16, 184):                                                   # rows of runes
        p.rect(0, y - 11, N, y + 11, BK)
        p.text('ᚠᚢᚦᚨᚱᚲ·ᚷᚹᚺᚾᛁᛃ·ᛇᛈᛉᛊᛏᛒ', 'runic', 100, y, 190, 16, WH)
    p.rect(14, 56, 186, 140, WH)
    p.text('ᚲᚢᚨᛊᛁ ᛟᛊ', 'runic', 100, 76, 160, 28, RD)
    p.text('QUASI OS', 'roman', 100, 114, 180, 38, BK)
    p.rect(30, 138, 170, 141, RD)
    return p


# ---------------------------------------------------------------- 15: silicon chip
def silicon_chip():
    p = Pic(BK)
    for k in range(26):                                                   # traces with their pads
        y = rnd(k + 1500) * N
        x0 = rnd(k + 1501) * 60 if k % 2 else 140 + rnd(k + 1501) * 60
        x1 = x0 + (40 if k % 2 else -40)
        p.line([(x0, y), (x1, y), (x1 + (10 if k % 2 else -10), y + 10)], WH, 0.8)
        p.circle(x0, y, 1.8, YE)
    p.rect(30, 52, 170, 148, BK)
    for k in range(9):                                                    # the pins
        x = 40 + k * 15
        p.rect(x, 40, x + 6, 52, WH); p.rect(x, 148, x + 6, 160, WH)
    p.rect(30, 52, 170, 148, WH)
    p.rect(34, 56, 166, 144, BK)
    p.rect(44, 66, 156, 134, RD)                                          # the die
    p.text('QuasiOS', 'scifi', 100, 92, 104, 28, WH)
    p.text('POWERED CORE', 'mono', 100, 118, 96, 10, YE)
    return p


# ---------------------------------------------------------------- 16: the green alien
def green_alien():
    p = Pic(BK)
    for k in range(40):
        p.circle(rnd(k + 1600) * N, rnd(k + 1601) * N, 0.6 + rnd(k + 1602) * 0.6, WH)
    p.text('QuasiOS', 'scifi', 100, 26, 180, 30, YE)
    p.text('we come in peace', 'mono', 100, 52, 130, 10, WH)
    p.poly([(40, 200), (60, 168), (140, 168), (160, 200)], WH)            # suit, shoulders
    p.poly([(54, 200), (68, 174), (132, 174), (146, 200)], BK)
    p.rect(90, 150, 110, 172, YE)
    p.poly([(100, 64), (140, 74), (156, 104), (138, 140), (112, 160), (88, 160), (62, 140), (44, 104), (60, 74)], YE, BK, 2)   # the head
    for e in (-1, 1):                                                     # the almond eyes
        cx = 100 + e * 24
        th = e * 0.45                                                     # slanted up and out
        pts = [(cx + 17 * math.cos(a) * math.cos(th) - 8 * math.sin(a) * math.sin(th),
                114 + 17 * math.cos(a) * math.sin(th) + 8 * math.sin(a) * math.cos(th)) for a in [i / 24 * 2 * math.pi for i in range(24)]]
        p.poly(pts, BK)
        p.circle(cx - e * 6, 110, 2.6, WH)
    p.line([(94, 146), (106, 146)], BK, 1.4)
    return p


# ---------------------------------------------------------------- 17: the barbarian
def barbarian():
    p = Pic(RD)
    p.circle(152, 96, 22, YE)
    p.poly([(0, 120), (40, 80), (70, 106), (110, 70), (150, 110), (180, 86), (200, 104), (200, 200), (0, 200)], BK)
    p.text('QuasiOS', 'roman', 100, 30, 184, 44, WH, 2, BK)
    cx = 100                                                              # waist up, from the front
    p.poly([(cx - 58, 200), (cx - 54, 130), (cx - 34, 112), (cx + 34, 112), (cx + 54, 130), (cx + 58, 200)], WH, BK, 2)
    p.line([(cx, 128), (cx, 186)], BK, 1.4)                               # chest and belly lines
    p.d.arc(((cx - 30) * K, 118 * K, (cx - 2) * K, 146 * K), 20, 160, fill=BK, width=int(1.4 * K))
    p.d.arc(((cx + 2) * K, 118 * K, (cx + 30) * K, 146 * K), 20, 160, fill=BK, width=int(1.4 * K))
    for j in range(3):
        y = 154 + j * 11
        p.line([(cx - 14, y), (cx - 3, y)], BK, 1.2); p.line([(cx + 3, y), (cx + 14, y)], BK, 1.2)
    p.rect(cx - 52, 190, cx + 52, 200, YE); p.circle(cx, 195, 6, YE, BK, 1.4)   # the belt
    p.rect(cx - 9, 98, cx + 9, 114, WH); p.line([(cx - 9, 98), (cx - 9, 114)], BK, 1.2); p.line([(cx + 9, 98), (cx + 9, 114)], BK, 1.2)
    p.poly([(cx - 30, 120), (cx - 26, 64), (cx, 54), (cx + 26, 64), (cx + 30, 120), (cx + 18, 90), (cx - 18, 90)], BK)   # long hair
    p.ell(cx - 18, 60, cx + 18, 102, WH, BK, 1.6)                         # face
    p.rect(cx - 14, 74, cx + 14, 77, BK)                                  # angry brows
    for e in (-1, 1):
        p.circle(cx + e * 7, 81, 1.8, BK)
    p.poly([(cx - 16, 88), (cx + 16, 88), (cx + 10, 128), (cx, 134), (cx - 10, 128)], BK)   # the beard
    p.line([(cx - 40, 132), (cx - 30, 150)], RD, 2.4)                    # the graze on the arm
    return p


# ---------------------------------------------------------------- 18: lightning splits a rock
def lightning_rock():
    p = Pic(BK)
    for k in range(70):                                                   # rain
        x, y = rnd(k + 1800) * 220, rnd(k + 1801) * N
        p.line([(x, y), (x - 4, y + 10)], WH, 0.6)
    p.rect(0, 176, N, N, BK); p.line([(0, 176), (N, 176)], WH, 1)
    p.poly([(22, 178), (30, 128), (58, 108), (92, 112), (96, 150), (88, 178)], WH, BK, 1.6)    # the rock, in two
    p.poly([(108, 178), (104, 150), (110, 112), (146, 108), (172, 126), (180, 178)], WH, BK, 1.6)
    for x0, y0 in ((40, 140), (60, 160), (130, 130), (150, 158)):
        p.line([(x0, y0), (x0 + 8, y0 + 6), (x0 + 4, y0 + 12)], BK, 0.8)
    bolt = [(118, 0), (94, 40), (110, 44), (88, 86), (104, 90), (98, 140)]
    p.line(bolt, YE, 5); p.line(bolt, WH, 1.6)
    p.text('QUASI OS', 'black', 100, 100, 188, 40, WH, 2.4, YE)
    return p


# ---------------------------------------------------------------- 19: the giant oyster
def fish(p, x, y, s, d):
    p.ell(x - 9 * s, y - 5 * s, x + 9 * s, y + 5 * s, YE, BK, 0.8)
    p.poly([(x - d * 8 * s, y), (x - d * 15 * s, y - 5 * s), (x - d * 15 * s, y + 5 * s)], YE, BK, 0.8)
    p.line([(x - d * 2 * s, y - 4 * s), (x - d * 2 * s, y + 4 * s)], BK, 1.2 * s)
    p.circle(x + d * 5 * s, y - 1 * s, 1 * s, BK)


def oyster():
    p = Pic(BK)
    for k in range(5):                                                    # light from the surface
        x = 20 + k * 40
        p.poly([(x, 0), (x + 10, 0), (x + 40, 160), (x + 30, 160)], BK, WH, 0.4)
    for k in range(26):                                                   # bubbles
        p.circle(rnd(k + 1900) * N, rnd(k + 1901) * 160, 1 + rnd(k + 1902) * 2.5, BK, WH, 0.7)
    p.rect(0, 172, N, N, WH)
    for k in range(9):                                                    # sea grass
        x = 8 + k * 23
        p.line([(x, 178), (x + 4, 160), (x - 2, 146), (x + 3, 132)], YE, 1.6)
    p.text('QuasiOS', 'round', 100, 44, 180, 46, WH, 1.6, BK)
    fish(p, 40, 84, 1.0, 1); fish(p, 164, 92, 1.2, -1); fish(p, 120, 72, 0.7, 1)
    p.d.chord((56 * K, 150 * K, 144 * K, 196 * K), 180, 360, fill=WH, outline=BK, width=int(1.6 * K))   # the open shell
    p.poly([(56, 172), (70, 118), (100, 104), (130, 118), (144, 172)], WH, BK, 1.6)
    for k in range(5):
        p.line([(100, 170), (66 + k * 17, 124 + abs(k - 2) * 6)], BK, 0.7)
    p.ell(58, 162, 142, 184, WH, BK, 1.6)
    p.circle(100, 168, 8, WH, BK, 1.4)                                    # the pearl
    p.circle(97, 165, 2.2, YE)
    return p


# ---------------------------------------------------------------- 20: the reaper
def reaper():
    p = Pic(RD)
    p.circle(160, 40, 22, WH)
    for x, y, r in ((152, 34, 4), (166, 48, 3), (168, 32, 2.5)):
        p.circle(x, y, r, YE)
    p.text('QUASI', 'roman', 140, 88, 108, 30, WH, 1.8, BK)
    p.text('OS', 'roman', 140, 118, 108, 26, WH, 1.8, BK)
    for k in range(52):                                                   # the wheat
        x = 78 + k * 2.3
        h = 34 + rnd(k + 2000) * 14
        p.line([(x, 200), (x + 1, 200 - h)], YE, 1)
        p.ell(x - 1.2, 200 - h - 6, x + 2.4, 200 - h + 1, YE)
    p.poly([(10, 200), (20, 110), (34, 76), (52, 70), (70, 84), (80, 130), (92, 200)], BK)   # the robe, the hood
    p.ell(38, 86, 62, 112, WH)                                            # the skull
    for e in (-1, 1):
        p.circle(50 + e * 5, 96, 3, BK)
    p.poly([(48, 103), (52, 103), (50, 99)], BK)
    for k in range(4):
        p.line([(44 + k * 4, 107), (44 + k * 4, 111)], BK, 0.8)
    p.line([(62, 170), (40, 40)], WH, 2)                                  # the scythe
    p.poly([(40, 40), (90, 30), (120, 48), (80, 40), (42, 46)], WH, BK, 1)
    p.circle(66, 140, 4, WH)                                              # the bony hand
    return p


# ---------------------------------------------------------------- 21: the plague doctors
def plague_doc(p, x, y, s, d):
    p.poly([(x - 12 * s, y), (x - 8 * s, y - 52 * s), (x + 8 * s, y - 52 * s), (x + 14 * s, y)], BK)
    p.circle(x, y - 60 * s, 9 * s, BK)
    p.rect(x - 9 * s, y - 84 * s, x + 9 * s, y - 66 * s, BK); p.rect(x - 15 * s, y - 68 * s, x + 15 * s, y - 64 * s, BK)
    p.poly([(x + d * 6 * s, y - 64 * s), (x + d * 30 * s, y - 50 * s), (x + d * 6 * s, y - 54 * s)], YE, BK, 0.8)
    p.circle(x + d * 3 * s, y - 62 * s, 2.5 * s, WH)
    p.line([(x + d * 10 * s, y - 40 * s), (x + d * 18 * s, y)], BK, 1.6)


def plague():
    p = Pic(WH)
    for r in range(13):                                                   # the stone wall
        p.line([(0, r * 16), (N, r * 16)], BK, 0.8)
        for c in range(8):
            x = c * 28 + (r % 2) * 14
            p.line([(x, r * 16), (x, r * 16 + 16)], BK, 0.8)
    p.rect(30, 18, 170, 172, RD)                                          # the door
    for x in range(30, 171, 20):
        p.line([(x, 18), (x, 172)], BK, 1)
    for y in (40, 150):
        p.rect(30, y, 170, y + 5, BK)
    p.text('QuasiOS', 'fight', 100, 86, 136, 40, YE, 1.4, BK)
    for k in range(11):                                                   # it drips
        x = 42 + k * 11.5
        L = 6 + rnd(k + 2100) * 16
        p.line([(x, 100), (x, 100 + L)], YE, 2.2); p.circle(x, 100 + L, 2, YE)
    p.rect(0, 172, N, N, BK)
    p.text('the plague of good software', 'script', 100, 188, 170, 12, WH)
    plague_doc(p, 18, 172, 1.0, 1); plague_doc(p, 182, 172, 1.0, -1)
    return p


# ---------------------------------------------------------------- 22: the tiger in the tall grass
def jungle_tiger():
    p = Pic(BK)
    p.text('QuasiOS', 'black', 100, 42, 180, 44, YE, 2, RD)
    for k in range(3):                                                    # the claw marks
        p.line([(120 + k * 14, 8), (64 + k * 14, 80)], YE, 1.6)
    p.rect(0, 92, N, N, YE)
    cx, cy = 100, 150                                                     # the tiger, peeking out
    p.poly([(cx - 46, 200), (cx - 44, 140), (cx - 30, 112), (cx + 30, 112), (cx + 44, 140), (cx + 46, 200)], YE, BK, 1.6)
    for e in (-1, 1):
        p.circle(cx + e * 32, 112, 10, YE, BK, 1.6); p.circle(cx + e * 32, 112, 4.5, BK)
    p.ell(cx - 24, 150, cx + 24, 196, WH, BK, 1.2)                        # the muzzle
    p.poly([(cx - 7, 156), (cx + 7, 156), (cx, 164)], BK)
    p.line([(cx, 164), (cx, 172)], BK, 1.2)
    for e in (-1, 1):
        p.d.arc(((cx + (0 if e > 0 else -14)) * K, 166 * K, (cx + (14 if e > 0 else 0)) * K, 180 * K), 0, 180, fill=BK, width=int(1.2 * K))
        p.ell(cx + e * 18 - 6, 134, cx + e * 18 + 6, 144, WH, BK, 1)    # eyes
        p.ell(cx + e * 18 - 1.5, 135, cx + e * 18 + 1.5, 143, BK)
        for j in range(3):                                                # the stripes
            y = 124 + j * 10
            p.poly([(cx + e * 44, y), (cx + e * 28, y + 3), (cx + e * 44, y + 6)], BK)
        p.poly([(cx + e * 4, 116), (cx + e * 10, 116), (cx + e * 6, 130)], BK)
    for k in range(34):                                                   # the grass in front
        x = rnd(k + 2200) * N
        h = 30 + rnd(k + 2201) * 70
        lean = (rnd(k + 2202) - 0.5) * 20
        if abs(x - cx) < 52:
            h = min(h, 18)
        p.poly([(x - 3, 200), (x + lean, 200 - h), (x + 3, 200)], BK)
    return p


# ---------------------------------------------------------------- 24: the boss and his cat
def boss_cat():
    p = Pic(WH)
    p.text('QuasiOS', 'round', 100, 30, 170, 40, BK)
    cx, cy = 100, 118                                                     # the cat's eye, very close
    p.d.chord(((cx - 92) * K, (cy - 120) * K, (cx + 92) * K, (cy + 46) * K), 25, 155, fill=YE, outline=BK, width=int(3 * K))
    p.d.chord(((cx - 92) * K, (cy - 46) * K, (cx + 92) * K, (cy + 120) * K), 205, 335, fill=YE, outline=BK, width=int(3 * K))
    for k in range(16):                                                   # the iris' rays
        a = k / 16 * 2 * math.pi
        p.line([(cx + math.cos(a) * 14, cy + math.sin(a) * 10), (cx + math.cos(a) * 60, cy + math.sin(a) * 30)], BK, 0.5)
    p.poly([(cx, cy - 44), (cx + 9, cy), (cx, cy + 44), (cx - 9, cy)], BK)   # the slit
    p.circle(cx + 30, cy - 12, 4, WH)
    p.text('the boss is watching', 'script', 100, 184, 150, 16, RD)
    return p


# ---------------------------------------------------------------- 26: warriors of the savanna
def shield(p, cx, cy, rx, ry, seed, text=None):
    p.line([(cx, cy - ry - 8), (cx, cy + ry + 8)], BK, 2)
    p.ell(cx - rx, cy - ry, cx + rx, cy + ry, WH, BK, 1.4)
    for k in range(6):
        a, rr = rnd(seed + k) * 2 * math.pi, rnd(seed + k + 7) * 0.6
        x, y = cx + math.cos(a) * rx * rr, cy + math.sin(a) * ry * rr
        if text and abs(y - cy) < ry * 0.3:
            continue
        p.ell(x - rx * 0.22, y - ry * 0.16, x + rx * 0.22, y + ry * 0.18, BK)
    if text:
        p.text(text, 'round', cx, cy, rx * 1.7, ry * 0.36, RD, 1.2, WH)


def warriors():
    p = Pic(YE)
    p.circle(150, 64, 30, WH)
    p.rect(0, 150, N, N, WH)
    p.line([(0, 150), (N, 150)], BK, 1)
    for k, x in enumerate((14, 44, 156, 186)):                            # warriors at the sides
        p.line([(x + 10, 60), (x + 10, 180)], BK, 1.4)
        p.poly([(x + 8, 52), (x + 12, 52), (x + 10, 40)], WH, BK, 0.8)
        p.circle(x, 98, 8, BK)
        p.poly([(x - 10, 180), (x - 8, 106), (x + 8, 106), (x + 10, 180)], RD)
        shield(p, x, 138, 13, 22, 2600 + k * 11)
    shield(p, 100, 110, 50, 78, 2700, 'QuasiOS')                          # the big shield in the middle
    return p


# ---------------------------------------------------------------- 27: the camel in the desert
def camel_shape(p, x, y, s, ink):
    p.ell(x - 20 * s, y - 40 * s, x + 18 * s, y - 22 * s, ink)
    p.circle(x - 2 * s, y - 40 * s, 8 * s, ink)
    p.line([(x + 14 * s, y - 32 * s), (x + 24 * s, y - 50 * s), (x + 30 * s, y - 50 * s)], ink, 4 * s)
    for dx in (-16, -10, 10, 15):
        p.line([(x + dx * s, y - 26 * s), (x + dx * s + 1, y)], ink, 2.4 * s)


def desert():
    p = Pic(YE)
    p.circle(150, 52, 22, WH)
    p.rect(0, 96, N, N, WH)
    p.d.chord((-60 * K, 84 * K, 140 * K, 130 * K), 180, 360, fill=YE)     # a dune
    for k in range(9):                                                    # ripples in the sand
        y = 120 + k * 9
        p.d.arc((-20 * K, y * K, 220 * K, (y + 14) * K), 200, 340, fill=YE, width=int(0.8 * K))
    camel_shape(p, 124, 100, 0.6, BK)
    for k in range(14):                                                   # its footprints, down to the letters
        v = k / 13
        p.circle(120 - v * 80 + (k % 2) * 3, 104 + v * 52, 1.3, BK)
    p.text('QuasiOS', 'round', 100, 168, 176, 40, BK)
    return p


# ---------------------------------------------------------------- 28: the viking ship
def longship(p, x, y, s, sail=True):
    p.poly([(x - 34 * s, y - 8 * s), (x + 34 * s, y - 8 * s), (x + 26 * s, y), (x - 26 * s, y)], BK, WH, 1.2 * s)
    p.line([(x - 34 * s, y - 8 * s), (x - 40 * s, y - 18 * s)], BK, 2 * s); p.line([(x + 34 * s, y - 8 * s), (x + 40 * s, y - 18 * s)], BK, 2 * s)
    p.rect(x - 1 * s, y - 56 * s, x + 1 * s, y - 8 * s, BK)
    if sail:
        p.rect(x - 24 * s, y - 52 * s, x + 24 * s, y - 16 * s, WH)
        for k in range(4):
            p.rect(x - 24 * s + k * 12 * s, y - 52 * s, x - 18 * s + k * 12 * s, y - 16 * s, RD)
        p.line([(x - 24 * s, y - 52 * s), (x + 24 * s, y - 52 * s)], BK, 1.2 * s)
    for k in range(7):
        p.circle(x - 24 * s + k * 8 * s, y - 6 * s, 2.4 * s, YE)


def viking_ship():
    p = Pic(YE)
    for k, ink in enumerate((RD, YE, RD, YE, RD)):                        # the dawn, in bands
        p.rect(0, 44 + k * 10, N, 48 + k * 10 + k, ink)
    p.rect(0, 0, N, 44, RD)
    p.text('QuasiOS', 'gothic', 100, 26, 170, 40, YE, 1.4, BK)
    p.circle(100, 112, 16, WH)
    p.rect(0, 112, N, N, BK)
    for k in range(40):                                                   # the sea
        x, y = rnd(k + 2800) * N, 116 + rnd(k + 2801) * 84
        p.line([(x, y), (x + 6 + (y - 112) / 6, y)], WH, 0.7)
    for k in range(8):                                                    # the sun's path on the water
        p.rect(94 - k, 116 + k * 10, 106 + k, 118 + k * 10, YE)
    longship(p, 40, 120, 0.5); longship(p, 160, 120, 0.5)
    longship(p, 100, 176, 1.2)
    return p


# ---------------------------------------------------------------- 29: the banner on black
def banner():
    p = Pic(BK)
    def warped(stroke):
        m = mask_text('QUASI OS', 'scifi', 300, 60, stroke)
        w, h = m.size
        out = (N * K, N * K)
        dst = [(10 * K, 120 * K), (190 * K, 40 * K), (190 * K, 86 * K), (10 * K, 176 * K)]   # crooked, going away
        dst = [(x, y) for x, y in ((10 * K, 108 * K), (192 * K, 52 * K), (192 * K, 88 * K), (10 * K, 178 * K))]
        src = [(0, 0), (w, 0), (w, h), (0, h)]
        import scenes
        c = scenes.persp_coeffs(dst, src)
        return m.transform(out, Image.PERSPECTIVE, c, Image.BICUBIC)
    for stroke, ink in ((3, YE), (0, WH)):
        m = warped(stroke)
        p.im.paste(ink, (0, 0), m.point(lambda v: 255 if v > 127 else 0))
    for k in range(30):
        p.circle(rnd(k + 2900) * N, rnd(k + 2901) * 40, 0.6, WH)
    return p


# ---------------------------------------------------------------- 30: the mannequins
def mannequins():
    p = Pic(BK)
    p.text('QuasiOS', 'round', 100, 34, 170, 40, WH)
    p.poly([(84, 160), (116, 160), (176, 200), (24, 200)], WH)            # the light on the floor
    p.rect(80, 70, 120, 160, WH)                                          # the open door
    p.rect(77, 67, 123, 70, YE)
    x, y = 108, 160                                                       # the tall mannequin, black against the light
    p.circle(x, y - 70, 7, BK)
    p.poly([(x - 8, y - 62), (x + 8, y - 62), (x + 6, y - 30), (x - 6, y - 30)], BK)
    p.line([(x - 4, y - 30), (x - 5, y)], BK, 4); p.line([(x + 4, y - 30), (x + 5, y)], BK, 4)
    p.line([(x - 8, y - 60), (x - 10, y - 34)], BK, 3); p.line([(x + 8, y - 60), (x + 10, y - 34)], BK, 3)
    gx = 92                                                               # the girl in the yellow raincoat, his hand in hers
    p.poly([(gx - 9, y - 6), (gx - 6, y - 40), (gx + 6, y - 40), (gx + 9, y - 6)], YE, BK, 1)
    p.circle(gx, y - 46, 8, YE, BK, 1)
    p.circle(gx, y - 45, 4.5, WH)
    p.line([(gx - 3, y - 6), (gx - 3, y)], BK, 2.4); p.line([(gx + 3, y - 6), (gx + 3, y)], BK, 2.4)
    p.line([(gx + 6, y - 34), (x - 10, y - 34)], BK, 2)
    return p


# ---------------------------------------------------------------- 31: the harlequin and the tomatoes
def harlequin():
    p = Pic(BK)
    m = mask_text('Quasi OS', 'black', 186, 50)                           # the title, made of tomatoes
    src = m.load()
    step = 4.2
    y = 0.0
    while y < m.height / K:
        x = 0.0
        while x < m.width / K:
            if src[int(x * K), int(y * K)] > 128:
                p.circle(100 - m.width / K / 2 + x, 34 - m.height / K / 2 + y, 2.1, RD)
            x += step
        y += step
    p.rect(0, 66, 26, N, RD); p.rect(174, 66, N, N, RD)                  # the curtains
    for x in (6, 14, 20, 180, 188, 194):
        p.line([(x, 66), (x, 200)], BK, 0.8)
    p.rect(0, 66, N, 74, RD)
    p.rect(0, 180, N, N, YE)                                              # the stage
    for x in range(0, N, 20):
        p.line([(x, 180), (x - 10, 200)], BK, 0.6)
    cx, hy = 100, 144                                                     # the harlequin
    for e in (-1, 1):
        p.line([(cx + e * 6, hy), (cx + e * 12, 180)], RD if e < 0 else YE, 6)
    p.poly([(cx - 18, hy + 2), (cx - 16, 100), (cx + 16, 100), (cx + 18, hy + 2)], WH)
    for r in range(4):                                                    # the diamonds
        for c in range(4):
            dx, dy = cx - 13 + c * 9, 104 + r * 10
            p.poly([(dx, dy - 5), (dx + 4.5, dy), (dx, dy + 5), (dx - 4.5, dy)], RD if (r + c) % 2 else YE)
    for e in (-1, 1):
        p.line([(cx + e * 16, 104), (cx + e * 30, 84)], RD if e < 0 else YE, 4)   # arms up
    p.circle(cx, 88, 11, WH, BK, 1)                                       # face, mask
    p.rect(cx - 10, 84, cx + 10, 89, BK)
    p.d.arc(((cx - 5) * K, 89 * K, (cx + 5) * K, 96 * K), 20, 160, fill=RD, width=int(1.2 * K))
    for e in (-1, 1):                                                     # the two-pointed hat and its bells
        p.poly([(cx - 10, 80), (cx + 10, 80), (cx + e * 24, 62)], RD if e < 0 else YE, BK, 0.8)
        p.circle(cx + e * 24, 62, 3, YE, BK, 0.8)
    for x0, y0, r in ((60, 160, 5), (146, 150, 4), (128, 186, 6), (70, 190, 4)):   # splats
        for k in range(7):
            a = k / 7 * 2 * math.pi
            p.circle(x0 + math.cos(a) * r, y0 + math.sin(a) * r * 0.6, r * 0.45, RD)
        p.circle(x0, y0, r * 0.8, RD)
    return p


ART = [('01-street-fight', street_fight), ('02-imperial-eagle', imperial), ('03-poet-quill', poet_quill),
       ('04-neon-dancer', neon_dancer), ('05-military', military), ('06-green', green), ('07-digital-rain', digital_rain),
       ('08-bitcoin', bitcoin), ('09-penguin-kaiju', penguin_kaiju), ('10-synthwave', synthwave), ('11-black-hole', black_hole),
       ('12-flying-saucer', ufo), ('13-hologram', hologram), ('14-viking-runes', viking_runes), ('15-silicon-chip', silicon_chip),
       ('16-green-alien', green_alien), ('17-barbarian', barbarian), ('18-lightning-rock', lightning_rock),
       ('19-giant-oyster', oyster), ('20-grim-reaper', reaper), ('21-plague-doctors', plague), ('22-jungle-tiger', jungle_tiger),
       ('23-dinosaurs', ptero), ('24-boss-and-cat', boss_cat), ('25-cossack', cossack), ('26-warriors', warriors),
       ('27-desert-camel', desert), ('28-viking-ship', viking_ship), ('29-banner', banner), ('30-mannequins', mannequins),
       ('31-harlequin', harlequin)]


def write(path, px, bits):
    import struct
    data = bytearray((b'QEI1' if bits == 2 else b'QEB1') + struct.pack('<HH', N, N))
    rb = (N * bits + 7) // 8
    for y in range(N):
        row = bytearray(rb)
        for x in range(N):
            c = px[y * N + x]
            if bits == 2:
                row[x >> 2] |= c << (6 - 2 * (x & 3))
            elif c:
                row[x >> 3] |= 0x80 >> (x & 7)
        data += row
    with open(path, 'wb') as fh:
        fh.write(data)


def main():
    want = sys.argv[1:]
    rows = []
    for name, fn in ART:
        if want and not any(w in name for w in want):
            continue
        px = fn().codes()
        row = []
        for v, m in INKMAP.items():
            os.makedirs(os.path.join(OUT, v), exist_ok=True)
            q = [m[c] for c in px]
            write(os.path.join(OUT, v, name + '-sq.qei'), q, 1 if v == 'bw' else 2)
            im = Image.new('RGB', (N, N))
            im.putdata([RGB[c] for c in q])
            row.append(im)
        rows.append(row)
        print('%-22s ok' % name)
    if rows:
        os.makedirs(PREV, exist_ok=True)
        sh = Image.new('RGB', (4 * (N + 6), len(rows) * (N + 6)), (90, 90, 90))
        for r, row in enumerate(rows):
            for c, im in enumerate(row):
                sh.paste(im, (c * (N + 6), r * (N + 6)))
        sh.save(os.path.join(PREV, 'eink_art.png'), optimize=True)


if __name__ == '__main__':
    main()
