# The intro scenes. Each function draws the frame at time t (seconds, 0..5, or the
# length given as the third item of its SCENES entry)
# at 640x320 (P(x) turns screen pixels into drawing pixels). All own drawings.
# The logo designs are (c) 2026 Zapirio, all rights reserved: NOT under the Apache License
# (free for personal and non-commercial use; commercial use needs a license, TRADEMARKS.md).
import math
from PIL import Image, ImageDraw, ImageFilter, ImageChops
from qlg import *

WORD = 'QUASI OS'


# ---------------------------------------------------------------- street fight
def fighter(d, x, y, face, punch=0.0, knock=0.0, col=(12, 8, 24)):
    """A fighter's silhouette, feet at (x, y) screen px; face = +1 looks right."""
    def p(dx, dy):
        return (P(x + dx * face), P(y + dy))
    lean = -knock * 6
    hip = (lean * 0.4, -15)
    sh = (lean + 1, -28)
    w = P(3.4)
    line(d, [p(-5, 0), p(-3, -8), p(hip[0] - 1.5, hip[1])], col, w)          # back leg
    line(d, [p(6, 0), p(5, -8), p(hip[0] + 1.5, hip[1])], col, w)            # front leg
    line(d, [p(*hip), p(*sh)], col, P(6.5))                                  # body
    line(d, [p(sh[0], sh[1] + 1), p(sh[0] - 3, -21), p(sh[0] + 4, -25)], col, P(2.8))   # guard arm
    fx = 6 + 13 * punch
    line(d, [p(sh[0] + 1, sh[1]), p(sh[0] + 3 + 6 * punch, -24 + 2 * punch), p(sh[0] + fx, -28 + 1 * punch)], col, P(3))
    circle(d, *p(sh[0] + fx, -28 + punch), P(2.4), fill=col)                   # fist
    circle(d, *p(sh[0] + 0.5 - knock * 2, -33.5), P(3.8), fill=col)            # head
    line(d, [p(sh[0] - 2, -35), p(sh[0] - 7 - knock * 3, -33 + math.sin(knock * 9) * 2)], (200, 20, 30), P(1.2))   # headband tail


def street_fight(t):
    img = vgrad([(0, (40, 8, 60)), (0.55, (200, 60, 50)), (0.72, (255, 150, 40)), (0.73, (40, 20, 40)), (1, (20, 10, 25))])
    d = ImageDraw.Draw(img)
    for i in range(14):                                                       # skyline
        x0 = i * 12 - 2; h = 8 + rnd(i) * 14
        d.rectangle((P(x0), P(58 - h), P(x0 + 10), P(58)), fill=(60, 20, 55))
    # health bars
    hp2 = 1 - 0.95 * ease(phase(t, 2.15, 2.5))
    for side in (0, 1):
        x0 = 4 if side == 0 else 88
        d.rectangle((P(x0), P(3), P(x0 + 68), P(8)), fill=(20, 0, 0), outline=(255, 255, 255), width=P(0.6))
        v = 1.0 if side == 0 else hp2
        if side == 0:
            d.rectangle((P(x0 + 0.6), P(3.6), P(x0 + 0.6 + 66.8 * v), P(7.4)), fill=(255, 210, 0))
        else:
            d.rectangle((P(x0 + 67.4 - 66.8 * v), P(3.6), P(x0 + 67.4), P(7.4)), fill=(255, 210, 0))
    # the fighters: a step in, a punch, the other one flies away
    pt = phase(t, 1.95, 2.15) if t < 2.3 else 1 - phase(t, 2.3, 2.8)
    kn = ease(phase(t, 2.15, 2.9))
    fighter(d, 52 + 6 * ease(phase(t, 1.5, 2.0)), 74, 1, punch=pt)
    fighter(d, 106 + 26 * kn, 74 - 10 * math.sin(math.pi * kn), -1, knock=kn)
    if 2.12 < t < 2.45:                                                       # the hit
        cx, cy, r = P(98), P(46), P(4 + 30 * phase(t, 2.12, 2.45))
        pts = []
        for k in range(16):
            a = k * math.pi / 8
            rr = r if k % 2 == 0 else r * 0.45
            pts.append((cx + math.cos(a) * rr, cy + math.sin(a) * rr))
        d.polygon(pts, fill=(255, 255, 200))
    fire = [(0, (255, 250, 160)), (0.45, (255, 200, 0)), (1, (230, 60, 0))]
    if 0.15 < t < 1.25:
        s = 0.6 + 0.4 * ease(phase(t, 0.15, 0.45))
        title(img, 'ROUND 1', 'fight', P(80), P(36), P(120), P(30), fire, outline=(0, 0, 0), ow=1.2, scale=s)
    elif 1.3 < t < 2.0:
        s = 1.4 - 0.4 * ease(phase(t, 1.3, 1.5))
        title(img, 'FIGHT!', 'fight', P(80), P(36), P(110), P(34), [(0, (255, 255, 255)), (0.5, (255, 80, 40)), (1, (160, 0, 0))], outline=(0, 0, 0), ow=1.2, scale=s)
    if t > 2.6:
        a = phase(t, 2.6, 2.8)
        s = 1.6 - 0.6 * ease(phase(t, 2.6, 2.85))
        title(img, WORD, 'fight', P(80), P(30), P(150), P(30), fire, outline=(0, 0, 0), ow=1.3, shadow=(120, 0, 0), sd=(P(1), P(1.5)), alpha=a, scale=s)
        if t > 3.3:
            title(img, 'K.O.', 'fight', P(80), P(52), P(40), P(10), (255, 255, 255), outline=(170, 0, 0), ow=0.8, alpha=phase(t, 3.3, 3.5))
    if 2.12 < t < 2.2:
        img = Image.blend(img, Image.new('RGB', img.size, (255, 255, 255)), 0.6)
    if 2.15 < t < 2.5:
        img = shake(img, P(2) * (1 if int(t * 40) % 2 else -1), 0)
    return img


# ---------------------------------------------------------------- the eagle and the banner
GOLD = [(0, (255, 240, 170)), (0.45, (230, 180, 60)), (0.55, (190, 130, 30)), (1, (250, 210, 110))]


def eagle(img, cx, cy, wing, a=1.0):
    """A golden eagle with open wings, centre (cx, cy) in screen px; wing 0 (down) .. 1 (up)."""
    lay = Image.new('L', img.size, 0)
    d = ImageDraw.Draw(lay)
    sh = 1  # silhouette
    for side in (-1, 1):
        for k in range(6):                                                    # feathers, fanned
            ang = math.radians(-12 - 26 * wing + k * (14 + 6 * (1 - wing)))
            length = 34 - k * 3.2
            bx, by = cx + side * 4, cy - 3
            tip = (bx + side * math.cos(ang) * length, by + math.sin(ang) * length * 0.95)
            base1 = (bx + side * 1, by - 2 + k * 1.2)
            base2 = (bx + side * 3, by + 3 + k * 1.4)
            d.polygon([(P(base1[0]), P(base1[1])), (P(tip[0]), P(tip[1])), (P(base2[0]), P(base2[1]))], fill=255)
    d.ellipse((P(cx - 5), P(cy - 7), P(cx + 5), P(cy + 7)), fill=255)        # body
    d.polygon([(P(cx - 4), P(cy + 4)), (P(cx + 4), P(cy + 4)), (P(cx + 7), P(cy + 13)), (P(cx - 7), P(cy + 13))], fill=255)   # tail
    d.ellipse((P(cx - 6.5), P(cy - 13), P(cx - 0.5), P(cy - 6)), fill=255)    # head (looks left)
    d.polygon([(P(cx - 6), P(cy - 10.5)), (P(cx - 10.5), P(cy - 9)), (P(cx - 6), P(cy - 7.5))], fill=255)   # beak
    gold = vgrad(GOLD)
    edge = lay.filter(ImageFilter.MaxFilter(5))
    paste(img, (90, 50, 10), edge, 0, 0, a)
    paste(img, gold, lay, 0, 0, a)
    dd = ImageDraw.Draw(img)
    if a > 0.5:
        circle(dd, P(cx - 4.5), P(cy - 10), P(0.7), fill=(60, 20, 0))
        for k in range(5):                                                    # feather lines on the body
            dd.line((P(cx - 3 + k * 1.5), P(cy - 2), P(cx - 3 + k * 1.5), P(cy + 10)), fill=(160, 110, 30), width=2)


def roman(t):
    img = vgrad([(0, (20, 0, 0)), (1, (50, 5, 5))])
    d = ImageDraw.Draw(img)
    d.rectangle((P(78.6), P(28), P(81.4), P(80)), fill=(120, 80, 30))       # the pole
    un = ease(phase(t, 0.5, 1.6))                                            # the banner unrolls
    bh = 44 * un
    if bh > 1:
        ban = Image.new('RGB', (P(104), P(48)), (150, 10, 15))
        bd = ImageDraw.Draw(ban)
        bd.rectangle((P(1.5), P(1.5), P(102.5), P(44)), outline=(230, 180, 60), width=P(1))
        for k in range(14):                                                   # gold fringe
            x = P(3 + k * 7.2)
            bd.polygon([(x, P(44)), (x + P(6), P(44)), (x + P(3), P(47.5))], fill=(230, 180, 60))
        if t > 1.2:
            ta = phase(t, 1.2, 1.9)
            f, box, m = title(ban, 'QUASI OS', 'roman', P(52), P(21), P(94), P(24), GOLD, outline=(70, 30, 5), ow=0.6, alpha=ta)
            sh = phase(t, 2.6, 3.6)                                          # a shine runs over the letters
            if 0 < sh < 1:
                band = Image.new('L', m.size, 0)
                bx = int(-m.width * 0.3 + sh * m.width * 1.6)
                ImageDraw.Draw(band).polygon([(bx, 0), (bx + P(5), 0), (bx - P(3), m.height), (bx - P(8), m.height)], fill=200)
                paste(ban, (255, 255, 230), ImageChops.multiply(band, m), box[0], box[1])
            title(ban, '· IMPERIVM · DIGITALE ·', 'roman', P(52), P(37.5), P(70), P(5), (230, 180, 60), alpha=phase(t, 2.0, 2.6))
        ban = ban.crop((0, 0, ban.width, max(1, P(bh + 3.5))))
        wave = Image.new('RGB', ban.size, (0, 0, 0))                          # it waves a little
        msk = Image.new('L', ban.size, 0)
        for x in range(0, ban.width, 4):
            dy = int(math.sin(x / P(14) + t * 5) * P(0.8))
            wave.paste(ban.crop((x, 0, x + 4, ban.height)), (x, dy))
            msk.paste(255, (x, dy, x + 4, dy + ban.height))
        img.paste(wave, (P(28), P(31)), msk)
    d = ImageDraw.Draw(img)
    d.rectangle((P(26), P(29), P(134), P(31.5)), fill=(230, 180, 60))       # the crossbar
    circle(d, P(26), P(30.2), P(2), fill=(250, 210, 110)); circle(d, P(134), P(30.2), P(2), fill=(250, 210, 110))
    ea = phase(t, 0.0, 0.5)
    eagle(img, 80, 16, ease(phase(t, 0.2, 1.4)), ea)
    if 3.6 < t < 4.4:                                                        # a glint on the eagle
        g = 1 - abs(t - 4.0) / 0.4
        dd = ImageDraw.Draw(img)
        cx, cy, r = P(96), P(8), P(5 * g)
        dd.line((cx - r, cy, cx + r, cy), fill=(255, 255, 230), width=P(0.7))
        dd.line((cx, cy - r, cx, cy + r), fill=(255, 255, 230), width=P(0.7))
    return img


# ---------------------------------------------------------------- the poet and the quill
def parchment():
    img = vgrad([(0, (238, 222, 178)), (1, (222, 200, 150))])
    d = ImageDraw.Draw(img)
    for i in range(70):                                                       # stains
        x, y, r = rnd(i) * W, rnd(i + 99) * H, P(2 + rnd(i + 7) * 9)
        circle(d, x, y, r, fill=mix((238, 222, 178), (200, 170, 115), 0.25 + rnd(i + 3) * 0.3))
    img = img.filter(ImageFilter.GaussianBlur(P(2.5)))
    v = Image.new('L', img.size, 0)
    ImageDraw.Draw(v).rectangle((P(6), P(6), W - P(6), H - P(6)), fill=255)
    v = v.filter(ImageFilter.GaussianBlur(P(8)))
    return Image.composite(img, Image.new('RGB', img.size, (140, 100, 55)), v)


PARCH = None


def poet(img, ox, oy):
    """A medieval poet in profile (looks right): hood, laurel crown, the strong nose and chin."""
    d = ImageDraw.Draw(img)
    def Q(pts):
        return [(P(ox + x), P(oy + y)) for x, y in pts]
    ink = (60, 30, 15)
    robe = Q([(0, 80), (3, 68), (14, 61), (30, 60), (42, 63), (52, 70), (56, 80)])
    d.polygon(robe, fill=(150, 25, 25), outline=ink, width=P(0.6))
    hood = Q([(36, 12), (34, 4), (26, 1), (16, 3), (8, 12), (5, 28), (6, 46), (11, 58), (23, 62), (32, 58), (33, 47), (32, 30), (34, 20)])
    d.polygon(hood, fill=(175, 30, 30), outline=ink, width=P(0.6))
    cap = Q([(34, 11), (38, 12), (37, 30), (35, 47), (31, 56), (30, 52), (32, 40), (33, 25)])
    d.polygon(cap, fill=(240, 232, 210), outline=ink, width=P(0.4))       # the white cap under the hood
    face = Q([(37, 10), (44, 12), (47.5, 18), (48.5, 24), (55, 32), (55.5, 34), (51, 35), (49.5, 35.5), (50.5, 38),
              (49, 40), (50.5, 42), (49.5, 44.5), (51.5, 48), (48.5, 51.5), (42, 53), (35, 54), (36, 40), (36, 24)])
    d.polygon(face, fill=(232, 196, 160), outline=ink, width=P(0.6))
    d.ellipse(Q([(43.6, 21.2), (46.4, 23.0)]), fill=(255, 250, 240), outline=ink, width=P(0.4))   # eye
    circle(d, P(ox + 45.6), P(oy + 22.1), P(0.6), fill=ink)
    d.line(Q([(42.5, 19.6), (47, 19.2)]), fill=ink, width=P(0.7))           # brow
    d.line(Q([(48.6, 40.2), (46.5, 40.5)]), fill=ink, width=P(0.4))         # mouth
    d.line(Q([(42, 30), (40.5, 37)]), fill=(200, 160, 125), width=P(0.6))   # cheek
    for k in range(9):                                                        # laurel crown, along the hood
        a = math.radians(200 + k * 17)
        cx, cy = ox + 22 + math.cos(a) * 15, oy + 16 + math.sin(a) * 12
        leaf = rot([(cx - 3.2, cy), (cx, cy - 1.3), (cx + 3.2, cy), (cx, cy + 1.3)], cx, cy, a + math.pi / 2 + (0.5 if k % 2 else -0.5))
        d.polygon([(P(x), P(y)) for x, y in leaf], fill=(70, 120, 40), outline=(30, 60, 20))


def quill_scene(t):
    global PARCH
    if PARCH is None:
        PARCH = parchment()
    img = PARCH.copy()
    poet(img, 2, 2)
    f = F('script', P(30))
    m = text_mask('Quasi OS', f)
    x0, y0 = P(100) - m.width // 2, P(38) - m.height // 2
    wr = ease(phase(t, 0.6, 3.4))                                            # writing, left to right
    rx = int(m.width * wr)
    clip = Image.new('L', m.size, 0)
    ImageDraw.Draw(clip).rectangle((0, 0, rx, m.height), fill=255)
    paste(img, (50, 25, 12), ImageChops.multiply(m, clip), x0, y0)
    d = ImageDraw.Draw(img)
    if t > 3.4:                                                              # the flourish under it
        u = ease(phase(t, 3.4, 3.9))
        pts = [(x0 + P(4) + i / 20 * (m.width - P(8)) * u, y0 + m.height + P(1.5) + math.sin(i / 20 * math.pi * u) * P(-1.5)) for i in range(21)]
        d.line(pts, fill=(50, 25, 12), width=P(0.6))
    # the quill: tip on the pen point, feather up to the right
    if t < 4.2:
        col = 0
        for yy in range(m.height - 1, -1, -1):
            if rx < m.width and m.getpixel((min(rx, m.width - 1), yy)) > 100:
                col = yy; break
        tx = x0 + rx if wr < 1 else x0 + m.width + P(2)
        ty = y0 + (col if col else m.height * 0.6) + math.sin(t * 25) * P(0.6)
        if t > 3.9:
            ty -= P(30) * ease(phase(t, 3.9, 4.2))
        ang = math.radians(-58)
        L = P(34)
        ex, ey = tx + math.cos(ang) * L, ty + math.sin(ang) * L
        d.line((tx, ty, ex, ey), fill=(90, 70, 50), width=P(0.5))
        vane = []
        for i in range(13):
            p = i / 12
            px, py = lerp(tx, ex, 0.25 + 0.75 * p), lerp(ty, ey, 0.25 + 0.75 * p)
            w = P(4.5) * math.sin(math.pi * p) ** 0.7
            vane.append((px - math.sin(ang) * w * 0.4, py + math.cos(ang) * w * 0.4 - w * 0.2))
        for i in range(12, -1, -1):
            p = i / 12
            px, py = lerp(tx, ex, 0.25 + 0.75 * p), lerp(ty, ey, 0.25 + 0.75 * p)
            w = P(4.5) * math.sin(math.pi * p) ** 0.7
            vane.append((px + math.sin(ang) * w, py - math.cos(ang) * w))
        d.polygon(vane, fill=(250, 248, 240), outline=(120, 110, 100))
        d.line((tx, ty, lerp(tx, ex, 0.25), lerp(ty, ey, 0.25)), fill=(40, 25, 15), width=P(0.8))
    return img


# ---------------------------------------------------------------- neon and the robot dancer
def brick_dark():
    img = Image.new('RGB', (W, H), (18, 10, 22))
    d = ImageDraw.Draw(img)
    bh, bw = P(6), P(15)
    for r in range(0, H // bh + 1):
        off = bw // 2 if r % 2 else 0
        for c in range(-1, W // bw + 1):
            x, y = c * bw + off, r * bh
            v = rnd(r * 31 + c * 7) * 8
            d.rectangle((x + 2, y + 2, x + bw - 2, y + bh - 2), fill=(int(30 + v), int(17 + v / 2), int(36 + v)))
    return img


BRICK = None


def neon(t):
    global BRICK
    if BRICK is None:
        BRICK = brick_dark()
    img = BRICK.copy()
    # flicker on, then steady with a rare blink
    on = 1.0
    if t < 1.4:
        on = 1.0 if rnd(int(t * 30)) > 0.55 - t * 0.3 else 0.12
    elif 3.2 < t < 3.35:
        on = 0.25
    pink, core = (255, 40, 170), (255, 210, 240)
    f = fit('lato', 'QuasiOS', P(106), P(30))
    ring = text_mask('QuasiOS', f)
    m = ring
    x, y = P(103) - m.width // 2, P(40) - m.height // 2
    glow(img, ring, x, y, pink, P(3.5), 2.2 * on)
    paste(img, mix((60, 20, 50), pink, on), ring, x, y)
    paste(img, core, ring.filter(ImageFilter.MinFilter(9)), x, y, on)
    # the robot dancer: a pink silhouette that kicks one leg up
    lay = Image.new('L', img.size, 0)
    d = ImageDraw.Draw(lay)
    cx, gy = 22, 76
    hipy = gy - 30
    k = max(0.0, math.sin(t * 4.5)) if t > 1.2 else 0.0
    kick = math.radians(10 + 110 * k)
    sw = math.sin(t * 4.5) * 1.2 if t > 1.2 else 0
    def p(x, y):
        return (P(x), P(y))
    line(d, [p(cx - 1.5, hipy), p(cx - 2.5, hipy + 14), p(cx - 2, gy)], 255, P(3))          # standing leg
    knee = (cx + 1.5 + math.sin(kick) * 14, hipy + math.cos(kick) * 14)
    foot = (knee[0] + math.sin(kick * 0.9) * 13, knee[1] + math.cos(kick * 0.9) * 13)
    line(d, [p(cx + 1.5, hipy), p(*knee), p(*foot)], 255, P(3))                          # kicking leg
    d.polygon([p(cx - 5, hipy + 2), p(cx + 5, hipy + 2), p(cx + 3 + sw, hipy - 8), p(cx + 4.5 + sw, hipy - 17), p(cx - 4.5 + sw, hipy - 17), p(cx - 3 + sw, hipy - 8)], fill=255)   # torso
    line(d, [p(cx + sw, hipy - 17), p(cx + sw, hipy - 20)], 255, P(1.6))                  # neck
    d.ellipse((P(cx - 3 + sw), P(hipy - 27), P(cx + 3 + sw), P(hipy - 19.5)), fill=255)    # head
    for i in range(5):                                                       # a crown of rays (the robot's helmet)
        a = math.radians(-160 + i * 35)
        line(d, [p(cx + sw + math.cos(a) * 3, hipy - 23.5 + math.sin(a) * 3.5), p(cx + sw + math.cos(a) * 5.5, hipy - 23.5 + math.sin(a) * 6)], 255, P(0.8))
    line(d, [p(cx - 4 + sw, hipy - 16), p(cx - 8, hipy - 9), p(cx - 4, hipy - 4)], 255, P(1.8))   # hand on the hip
    up = math.sin(t * 4.5 + 1) * 6 if t > 1.2 else 0
    line(d, [p(cx + 4 + sw, hipy - 16), p(cx + 9, hipy - 22 - up / 2), p(cx + 10, hipy - 30 - up)], 255, P(1.8))   # waving arm
    don = 1.0 if t > 0.9 else (0.1 if rnd(int(t * 30) + 500) < 0.5 else 0.8)
    edge = ImageChops.subtract(lay.filter(ImageFilter.MaxFilter(5)), lay)
    glow(img, lay, 0, 0, pink, P(2.5), 1.6 * don)
    paste(img, mix((40, 10, 30), (130, 20, 90), don), lay, 0, 0)
    paste(img, mix((60, 20, 50), (255, 120, 210), don), edge, 0, 0)
    ImageDraw.Draw(img).line((P(4), P(77), P(40), P(77)), fill=mix((40, 10, 30), (255, 90, 200), don), width=P(0.8))   # the stage
    return img


# ---------------------------------------------------------------- military stencil
def camo():
    img = Image.new('RGB', (W, H), (88, 96, 56))
    for col, n, sz, seed in (((62, 72, 40), 26, 16, 1), ((124, 112, 72), 18, 12, 2), ((40, 44, 28), 16, 9, 3)):
        m = Image.new('L', (W, H), 0)
        d = ImageDraw.Draw(m)
        for i in range(n):
            x, y = rnd(seed * 1000 + i) * W, rnd(seed * 2000 + i) * H
            for j in range(4):
                circle(d, x + (rnd(i * 10 + j + seed) - 0.5) * P(sz), y + (rnd(i * 20 + j + seed) - 0.5) * P(sz * 0.7), P(sz * (0.35 + rnd(i + j * 3) * 0.3)), fill=255)
        m = m.filter(ImageFilter.GaussianBlur(P(1.5))).point(lambda v: 255 if v > 120 else 0)
        img.paste(col, (0, 0, W, H), m)
    return img


CAMO = None


def military(t):
    global CAMO
    if CAMO is None:
        CAMO = camo()
    img = CAMO.copy()
    d = ImageDraw.Draw(img)
    # a dark plate for the letters
    d.rectangle((P(4), P(14), P(156), P(56)), fill=(205, 195, 150))
    d.rectangle((P(5.5), P(15.5), P(154.5), P(54.5)), outline=(40, 40, 25), width=P(0.6))
    # stencil letters, sprayed one at a time
    f = fit('cond', WORD, P(140), P(30))
    xs = P(80) - text_mask(WORD, f).width // 2
    ink = (30, 32, 20)
    x = xs
    l0, t0, r0, b0 = f.getbbox(WORD)
    for i, ch in enumerate(WORD):
        adv = f.getlength(ch)
        if ch != ' ' and t > 0.4 + i * 0.22:
            m = text_mask(ch, f)
            l, tt, r, b = f.getbbox(ch)
            md = ImageDraw.Draw(m)
            if ch in 'QOAUS':                                               # the stencil bridges
                cx = m.width // 2
                md.rectangle((cx - P(0.7), 0, cx + P(0.7), m.height * (0.22 if ch == 'A' else 0.3)), fill=0)
                if ch in 'QOUS':
                    md.rectangle((cx - P(0.7), m.height * 0.72, cx + P(0.7), m.height), fill=0)
            for k in range(30):                                             # worn paint
                hx, hy = rnd(i * 77 + k) * m.width, rnd(i * 91 + k) * m.height
                circle(md, hx, hy, P(0.35 + rnd(k + i) * 0.5), fill=0)
            a = phase(t, 0.4 + i * 0.22, 0.55 + i * 0.22)
            paste(img, ink, m, x + l, P(35) - (b0 - t0) // 2 + (tt - t0), a)
        x += adv
    # the star badge
    if t > 2.3:
        a = phase(t, 2.3, 2.6)
        cx, cy, r = P(146), P(66), P(8)
        circle(d, cx, cy, r, fill=mix((88, 96, 56), (235, 235, 225), a))
        pts = []
        for k in range(10):
            rr = r * (0.85 if k % 2 == 0 else 0.34)
            ang = -math.pi / 2 + k * math.pi / 5
            pts.append((cx + math.cos(ang) * rr, cy + math.sin(ang) * rr))
        d.polygon(pts, fill=mix((88, 96, 56), (40, 50, 30), a))
        title(img, 'UNIT QPC-01', 'mono', P(30), P(66), P(50), P(6), (235, 230, 200), alpha=a)
    # the red stamp slams down
    if t > 3.1:
        s = 1.8 - 0.8 * ease(phase(t, 3.1, 3.3))
        st = Image.new('RGBA', (P(80), P(30)), (0, 0, 0, 0))
        sd = ImageDraw.Draw(st)
        sd.rectangle((P(2), P(4), P(78), P(26)), outline=(220, 30, 30, 255), width=P(1.2))
        fm = fit('cond', 'TOP SECRET', P(70), P(17))
        mm = text_mask('TOP SECRET', fm)
        st.paste((220, 30, 30, 255), (P(40) - mm.width // 2, P(15) - mm.height // 2, P(40) - mm.width // 2 + mm.width, P(15) - mm.height // 2 + mm.height), mm)
        st = st.rotate(14, expand=True, resample=Image.BICUBIC)
        st = st.resize((int(st.width * s), int(st.height * s)))
        alpha = st.split()[3].point(lambda v: int(v * 0.85 * phase(t, 3.1, 3.2)))
        st2 = st.resize((int(st.width * 0.62), int(st.height * 0.62)))
        alpha = alpha.resize(st2.size)
        img.paste(st2.convert('RGB'), (P(108) - st2.width // 2, P(66) - st2.height // 2), alpha)
        if 3.3 < t < 3.55:
            img = shake(img, 0, P(1.5) * (1 if int(t * 50) % 2 else -1))
    return img


# ---------------------------------------------------------------- green and a bit high
def leaf(d, cx, cy, size, ang, col, vein):
    for k, (a, L) in enumerate(((0, 1.0), (-0.45, 0.85), (0.45, 0.85), (-0.95, 0.62), (0.95, 0.62), (-1.45, 0.35), (1.45, 0.35))):
        aa = ang + a
        Lp = size * L
        tipx, tipy = cx + math.sin(aa) * Lp, cy - math.cos(aa) * Lp
        w = size * 0.16 * L
        pts = []
        for i in range(13):                                                   # one serrated leaflet
            p = i / 12
            ww = w * math.sin(math.pi * p) ** 0.8 * (1.15 if i % 2 else 0.85)
            px, py = cx + math.sin(aa) * Lp * p, cy - math.cos(aa) * Lp * p
            pts.append((px + math.cos(aa) * ww, py + math.sin(aa) * ww))
        for i in range(12, -1, -1):
            p = i / 12
            ww = w * math.sin(math.pi * p) ** 0.8 * (1.15 if i % 2 else 0.85)
            px, py = cx + math.sin(aa) * Lp * p, cy - math.cos(aa) * Lp * p
            pts.append((px - math.cos(aa) * ww, py - math.sin(aa) * ww))
        d.polygon(pts, fill=col)
        d.line((cx, cy, tipx, tipy), fill=vein, width=max(1, int(size / 40)))
    d.line((cx, cy, cx - math.sin(ang) * size * -0.05, cy + size * 0.45), fill=vein, width=max(2, int(size / 25)))


def green(t):
    img = Image.new('RGB', (W, H), (6, 22, 10))
    gl = Image.new('L', (W, H), 0)
    circle(ImageDraw.Draw(gl), P(60), P(40), P(60), fill=255)
    img.paste((26, 70, 30), (0, 0, W, H), gl.filter(ImageFilter.GaussianBlur(P(18))))
    d = ImageDraw.Draw(img)
    sway = math.sin(t * 1.6) * 0.18
    leaf(d, P(26), P(58), P(30), sway, (70, 175, 60), (150, 225, 120))
    # smoke rising, wavy
    sm = Image.new('L', (W, H), 0)
    sd = ImageDraw.Draw(sm)
    for i in range(16):
        life = (t * 0.35 + rnd(i)) % 1.0
        x = P(30 + rnd(i + 40) * 100) + math.sin(life * 6 + i) * P(6)
        y = P(85) - life * P(95)
        circle(sd, x, y, P(4 + life * 10), fill=int(110 * math.sin(math.pi * life)))
    sm = sm.filter(ImageFilter.GaussianBlur(P(4)))
    img.paste((190, 215, 190), (0, 0, W, H), sm)
    # wobbly text, seen double
    a = phase(t, 0.6, 1.4)
    f = fit('lato', 'Quasi OS', P(100), P(28))
    txt = 'Quasi OS'
    total = f.getlength(txt)
    x = P(102) - total / 2
    lime = [(0, (230, 255, 120)), (1, (80, 200, 60))]
    for i, ch in enumerate(txt):
        adv = f.getlength(ch)
        if ch != ' ':
            m = text_mask(ch, f, P(0.6))
            m = m.rotate(math.sin(t * 2.2 + i) * 9, expand=True, resample=Image.BICUBIC)
            yy = P(38) - m.height / 2 + math.sin(t * 2.6 + i * 0.9) * P(3)
            dbl = P(1.5 + 1.5 * math.sin(t * 1.3))
            paste(img, (255, 80, 120), m, x + dbl, yy, a * 0.35)
            paste(img, (20, 40, 15), m, x, yy, a)
            inner = m.filter(ImageFilter.MinFilter(5))
            paste(img, vgrad(lime, m.width, m.height), inner, x, yy, a)
        x += adv
    if t > 2.5:
        title(img, '~ chill mode on ~', 'lato', P(102), P(64), P(70), P(8), (200, 240, 170), alpha=phase(t, 2.5, 3.0))
    return img


# ---------------------------------------------------------------- digital rain
RAIN_CH = 'ｱｲｳｴｵｶｷｸｹｺｻｼｽｾｿﾀﾁﾂﾃﾄ0123456789'


def matrix(t):
    img = Image.new('RGB', (W, H), (0, 0, 0))
    d = ImageDraw.Draw(img)
    try:
        fnt = ImageFont.truetype('/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf', P(5.2))
    except Exception:
        fnt = F('mono', P(5.2))
    cw, chh = P(5), P(5.6)
    cols = W // cw
    word = Image.new('L', (W, H), 0)
    ff = fit('mono', WORD, P(150), P(28))
    wm = text_mask(WORD, ff)
    word.paste(wm, (W // 2 - wm.width // 2, P(38) - wm.height // 2))
    lock = phase(t, 2.2, 3.4)
    for c in range(cols):
        sp = 22 + rnd(c) * 30
        head = (t * sp + rnd(c + 50) * 90) % 110 - 10
        for r in range(int(H / chh) + 1):
            y = r * chh
            dist = head - r * chh / S
            ch = RAIN_CH[int(rnd(c * 131 + r * 7 + int(t * 8 + rnd(c) * 5)) * len(RAIN_CH))]
            inword = word.getpixel((min(W - 1, c * cw + cw // 2), min(H - 1, int(y + chh / 2)))) > 120
            if inword and lock > 0:
                col = mix((0, 140, 40), (210, 255, 220), lock)
            elif 0 <= dist < 1:
                col = (220, 255, 220)
            elif 0 <= dist < 28:
                col = mix((0, 255, 70), (0, 40, 10), dist / 28)
                col = mix(col, (0, 20, 5), lock * 0.7)
            else:
                continue
            d.text((c * cw, y), ch, font=fnt, fill=col)
    if t > 3.0:
        a = phase(t, 3.0, 3.6)
        x, y = W // 2 - wm.width // 2, P(38) - wm.height // 2
        dark = Image.new('L', (W, H), 0)
        dark.paste(wm, (x, y))
        glow(img, wm, x, y, (0, 255, 80), P(3), 1.4 * a)
        paste(img, (0, 0, 0), wm.filter(ImageFilter.MaxFilter(5)), x, y, a * 0.8)
        paste(img, [(0, (230, 255, 230)), (1, (40, 255, 90))], wm, x, y, a)
    return img


from PIL import ImageFont  # noqa: E402  (used by matrix)


# ---------------------------------------------------------------- the coin
def coin(img, cx, cy, r, spin):
    """A gold coin with the bitcoin sign; spin = angle (the coin turns around its vertical axis)."""
    sx = abs(math.cos(spin))
    lay = Image.new('RGB', (2 * r + 4, 2 * r + 4), (0, 0, 0))
    m = Image.new('L', lay.size, 0)
    d = ImageDraw.Draw(lay); md = ImageDraw.Draw(m)
    c = r + 2
    circle(md, c, c, r, fill=255)
    circle(d, c, c, r, fill=(200, 140, 20))
    circle(d, c, c, r * 0.86, fill=(247, 170, 30))
    circle(d, c, c, r * 0.86, outline=(255, 215, 110), width=max(2, r // 18))
    f = F('sans', int(r * 1.25))
    bm = text_mask('B', f)
    bx, by = c - bm.width // 2, c - bm.height // 2
    for dx in (-bm.width * 0.18, bm.width * 0.12):                            # the two strokes through the B
        d.rectangle((bx + bm.width * 0.35 + dx, by - r * 0.14, bx + bm.width * 0.35 + dx + r * 0.1, by + bm.height + r * 0.14), fill=(255, 250, 235))
    lay.paste((255, 250, 235), (bx, by, bx + bm.width, by + bm.height), bm)
    w = max(2, int(lay.width * sx))
    lay = lay.resize((w, lay.height)); m = m.resize((w, m.height))
    if sx < 0.5:
        lay = Image.blend(lay, Image.new('RGB', lay.size, (170, 110, 15)), 0.5 - sx)
    img.paste(lay, (int(cx - w / 2), int(cy - lay.height / 2)), m)


def bitcoin(t):
    img = vgrad([(0, (4, 8, 22)), (1, (12, 20, 40))])
    d = ImageDraw.Draw(img)
    for i in range(1, 8):
        d.line((0, P(i * 10), W, P(i * 10)), fill=(20, 32, 55), width=1)
    # the chart climbs
    prog = phase(t, 0.0, 3.0)
    n = 30
    price = 60.0
    for i in range(n):
        if i / n > prog:
            break
        o = price
        price -= 1.5 + rnd(i) * 2.2 - (2.8 if rnd(i + 9) < 0.25 else 0)
        price = max(8, price)
        up = price < o
        x = P(4 + i * 5.2)
        col = (40, 220, 110) if up else (240, 70, 70)
        d.line((x + P(1.4), P(min(o, price) - 2 - rnd(i + 3) * 3), x + P(1.4), P(max(o, price) + 2 + rnd(i + 4) * 3)), fill=col, width=P(0.4))
        d.rectangle((x, P(min(o, price)), x + P(2.8), P(max(o, price)) + 1), fill=col)
    # the coin: spins in, then sits on the left
    cx = P(lerp(80, 26, ease(phase(t, 2.2, 3.0))))
    cy = P(40) + math.sin(t * 3) * P(1)
    spin = t * 7 if t < 2.4 else 2.4 * 7 + (t - 2.4) * 7 * (1 - ease(phase(t, 2.4, 3.2)))
    sr = P(lerp(10, 19, ease(phase(t, 0, 0.8))))
    glow_m = Image.new('L', (sr * 2, sr * 2), 0)
    circle(ImageDraw.Draw(glow_m), sr, sr, sr, fill=255)
    glow(img, glow_m, cx - sr, cy - sr, (255, 170, 30), P(4), 0.6)
    coin(img, cx, cy, sr, spin)
    if t > 2.9:
        a = phase(t, 2.9, 3.5)
        title(img, 'QuasiOS', 'lato', P(100), P(36), P(100), P(28), [(0, (255, 235, 150)), (0.5, (250, 175, 40)), (1, (200, 120, 10))],
              outline=(40, 20, 0), ow=0.8, alpha=a, glowc=(255, 160, 20), gr=P(2.5), gs=0.8)
        title(img, 'HODL', 'mono', P(100), P(57), P(30), P(7), (40, 220, 110), alpha=phase(t, 3.6, 4.0))
    return img


# ---------------------------------------------------------------- the giant penguin
def city_base(t):
    img = vgrad([(0, (6, 6, 30)), (0.7, (40, 20, 70)), (1, (90, 40, 80))])
    d = ImageDraw.Draw(img)
    circle(d, P(130), P(12), P(6), fill=(235, 235, 210))
    for i in range(30):
        d.point((rnd(i) * W, rnd(i + 70) * H * 0.5), fill=(200, 200, 230))
    return img


def penguin(d, cx, by, s, eye_on):
    """A big penguin (own drawing): centre x, bottom y (screen px), size factor."""
    def p(x, y):
        return (P(cx + x * s), P(by + y * s))
    d.ellipse((*p(-14, -52), *p(14, 0)), fill=(18, 18, 26))                   # body
    d.ellipse((*p(-9.5, -38), *p(9.5, -1)), fill=(240, 240, 235))             # belly
    d.ellipse((*p(-11, -64), *p(11, -42)), fill=(18, 18, 26))                 # head
    d.ellipse((*p(-8, -58), *p(-1, -48)), fill=(240, 240, 235))               # eye patches
    d.ellipse((*p(1, -58), *p(8, -48)), fill=(240, 240, 235))
    pc = (255, 40, 30) if eye_on else (20, 20, 30)
    d.ellipse((*p(-5.5, -55), *p(-2.5, -51)), fill=pc)
    d.ellipse((*p(2.5, -55), *p(5.5, -51)), fill=pc)
    d.polygon([p(-5, -48), p(5, -48), p(0, -41)], fill=(255, 175, 20))       # beak, open: it roars
    d.polygon([p(-4, -46), p(4, -46), p(0, -43)], fill=(150, 20, 20))
    d.polygon([p(-13, -40), p(-26, -54), p(-12, -30)], fill=(18, 18, 26))     # flippers up
    d.polygon([p(13, -40), p(26, -54), p(12, -30)], fill=(18, 18, 26))
    d.ellipse((*p(-12, -3), *p(-2, 2)), fill=(255, 160, 20))                 # feet
    d.ellipse((*p(2, -3), *p(12, 2)), fill=(255, 160, 20))
    return p(-4, -53), p(4, -53)


def kaiju(t):
    img = city_base(t)
    d = ImageDraw.Draw(img)
    # buildings; those hit by the laser lose their top
    builds = []
    for i in range(11):
        x0 = i * 9.5 - 2
        h = 18 + rnd(i + 3) * 26
        builds.append((x0, h))
    laser_on = 1.6 < t < 3.5
    tgt = lerp(4, 84, ease(phase(t, 1.7, 3.3)))                               # where the beams land (x)
    for i, (x0, h) in enumerate(builds):
        hit_at = 1.7 + (x0 + 4 - 4) / 80 * 1.6
        dmg = ease(phase(t, hit_at, hit_at + 0.4)) if x0 < 86 else 0
        hh = h * (1 - 0.55 * dmg)
        top = 78 - hh
        d.rectangle((P(x0), P(top), P(x0 + 8.5), P(80)), fill=(28, 22, 46))
        for wy in range(int(top) + 3, 76, 4):                                 # windows
            for wx in range(int(x0) + 1, int(x0 + 7), 3):
                if rnd(wx * 13 + wy * 7) > 0.45:
                    d.rectangle((P(wx), P(wy), P(wx + 1.4), P(wy + 1.6)), fill=(255, 210, 90) if dmg < 0.5 else (90, 50, 30))
        if dmg > 0:                                                         # broken edge
            d.polygon([(P(x0), P(top)), (P(x0 + 3), P(top - 2.5)), (P(x0 + 5), P(top - 0.5)), (P(x0 + 8.5), P(top - 3)), (P(x0 + 8.5), P(top))], fill=(28, 22, 46))
    # the penguin rises from behind the city
    rise = ease(phase(t, 0.2, 1.3))
    stomp = P(1.5) if 1.25 < t < 1.5 and int(t * 40) % 2 else 0
    eyes = penguin(d, 122, 80 + (1 - rise) * 70, 1.15, t > 1.4)
    # lasers
    if laser_on:
        tx, ty = P(tgt), P(62 + math.sin(t * 9) * 3)
        lay = Image.new('L', img.size, 0)
        ld = ImageDraw.Draw(lay)
        for e in eyes:
            ld.line((e[0], e[1], tx, ty), fill=255, width=P(1.4))
        glow(img, lay, 0, 0, (255, 30, 20), P(2), 1.8)
        paste(img, (255, 230, 220), lay, 0, 0)
        for k in range(3):                                                    # fire where it hits
            rr = P(3 + rnd(int(t * 20) + k) * 4)
            circle(d, tx + P(rnd(k + int(t * 15)) * 6 - 3), ty + P(rnd(k + 7 + int(t * 15)) * 4 - 2), rr, fill=(255, 150 + k * 40, 30))
    # smoke over the ruins
    if t > 2.0:
        sm = Image.new('L', img.size, 0)
        sd = ImageDraw.Draw(sm)
        for i in range(12):
            life = (t * 0.5 + rnd(i)) % 1.0
            x = P(4 + rnd(i + 5) * 80 * phase(t, 1.8, 3.3))
            circle(sd, x + math.sin(life * 5) * P(3), P(62) - life * P(40), P(3 + life * 7), fill=int(150 * math.sin(math.pi * life)))
        img.paste((70, 60, 70), (0, 0, W, H), sm.filter(ImageFilter.GaussianBlur(P(2.5))))
    if t > 3.4:
        a = phase(t, 3.4, 3.9)
        title(img, 'QUASI OS', 'fight', P(52), P(18), P(98), P(22), [(0, (255, 250, 170)), (0.5, (255, 140, 0)), (1, (200, 20, 0))],
              outline=(30, 0, 0), ow=1.0, alpha=a, glowc=(255, 80, 0), gr=P(2.5))
    if stomp:
        img = shake(img, 0, stomp)
    return img


# ---------------------------------------------------------------- synthwave
def synthwave(t):
    img = vgrad([(0, (20, 0, 50)), (0.6, (150, 20, 120)), (0.62, (10, 0, 25)), (1, (25, 0, 45))])
    d = ImageDraw.Draw(img)
    hz = P(49.5)
    # the sun, striped
    sun = Image.new('L', (W, H), 0)
    circle(ImageDraw.Draw(sun), P(80), P(40), P(22), fill=255)
    sd = ImageDraw.Draw(sun)
    for k in range(6):
        y = P(34 + k * 3.2 + (t * 3) % 3.2)
        sd.rectangle((0, y, W, y + P(0.4 + k * 0.35)), fill=0)
    sun.paste(0, (0, hz, W, H))
    img.paste(vgrad([(0, (255, 240, 100)), (0.6, (255, 90, 120)), (1, (230, 30, 150))]), (0, 0), sun)
    for i in range(7):                                                        # mountains
        x = P(i * 26 - 6); hh = P(5 + rnd(i) * 7)
        d.polygon([(x, hz), (x + P(13), hz - hh), (x + P(26), hz)], fill=(50, 0, 70))
    d.rectangle((0, hz, W, H), fill=(15, 0, 30))
    # the grid running towards us
    for k in range(-12, 13):
        d.line((P(80) + k * P(4), hz, P(80) + k * P(28), H), fill=(255, 40, 200), width=2)
    for j in range(12):
        z = (j + (t * 2.2) % 1) / 12
        y = hz + (H - hz) * z * z
        d.line((0, y, W, y), fill=(255, 40, 200), width=2)
    chrome = [(0, (120, 200, 255)), (0.48, (240, 250, 255)), (0.5, (60, 20, 120)), (0.7, (255, 120, 220)), (1, (255, 230, 250))]
    drop = 1 - ease(phase(t, 0.6, 1.3))
    bounce = math.sin(phase(t, 1.3, 1.7) * math.pi) * P(2)
    if t > 0.6:
        title(img, 'QUASI OS', 'scifi', P(80), P(26) - drop * P(40) - bounce, P(152), P(20), chrome, outline=(30, 0, 50), ow=0.6,
              glowc=(255, 60, 220), gr=P(3), gs=0.9)
    return img


# ---------------------------------------------------------------- black hole
STARS = [(rnd(i) * 160, rnd(i + 300) * 80, rnd(i + 600)) for i in range(70)]


def blackhole(t):
    img = Image.new('RGB', (W, H), (2, 2, 8))
    d = ImageDraw.Draw(img)
    cx, cy = P(80), P(40)
    for x, y, b in STARS:                                                    # stars falling in
        dx, dy = x - 80, y - 40
        r = math.hypot(dx, dy)
        pull = max(0.0, r - t * 6 * (1 + b))
        k = pull / max(1e-3, r)
        sx, sy = 80 + dx * k, 40 + dy * k
        if pull > 6:
            d.line((P(sx), P(sy), P(sx + dx * 0.04 * t), P(sy + dy * 0.04 * t)), fill=mix((60, 60, 90), (230, 230, 255), b), width=2)
    # the disc: many small arcs turning
    disk = Image.new('RGB', (W, H), (0, 0, 0))
    m = Image.new('L', (W, H), 0)
    dd, md = ImageDraw.Draw(disk), ImageDraw.Draw(m)
    for i in range(260):
        rr = 13 + rnd(i) * 30
        a = rnd(i + 900) * 6.283 + t * (60 / rr)
        x, y = 80 + math.cos(a) * rr, 40 + math.sin(a) * rr * 0.28
        col = mix((255, 240, 200), (200, 60, 10), (rr - 13) / 30)
        s = P(0.9)
        dd.ellipse((P(x) - s, P(y) - s * 0.6, P(x) + s, P(y) + s * 0.6), fill=col)
        md.ellipse((P(x) - s, P(y) - s * 0.6, P(x) + s, P(y) + s * 0.6), fill=255)
    m = m.filter(ImageFilter.GaussianBlur(P(0.6)))
    img.paste(disk.filter(ImageFilter.GaussianBlur(P(0.6))), (0, 0), m)
    glw = Image.new('L', (P(28), P(28)), 0)
    circle(ImageDraw.Draw(glw), P(14), P(14), P(12), fill=255)
    glow(img, glw, cx - P(14), cy - P(14), (255, 150, 60), P(4), 0.8)
    circle(d, cx, cy, P(10.5), fill=(0, 0, 0))
    circle(d, cx, cy, P(11), outline=(255, 220, 170), width=P(0.6))
    # the front half of the disc passes in front of the hole
    front = m.copy()
    ImageDraw.Draw(front).rectangle((0, 0, W, cy), fill=0)
    img.paste(disk, (0, 0), front)
    # letters fly out of the hole on a spiral to their places
    f = fit('scifi', WORD, P(150), P(18))
    full = text_mask(WORD, f)
    x0, y0 = W // 2 - full.width // 2, P(66) - full.height // 2
    x = x0
    for i, ch in enumerate(WORD):
        adv = f.getlength(ch)
        if ch != ' ':
            p = ease(phase(t, 1.2 + i * 0.18, 2.4 + i * 0.18))
            if p > 0:
                m1 = text_mask(ch, f)
                tx, ty = x + m1.width / 2, y0 + full.height / 2
                ang = (1 - p) * 4.0
                rr = (1 - p) * P(12)
                px = lerp(cx, tx, p) + math.cos(ang) * rr
                py = lerp(cy, ty, p) + math.sin(ang) * rr
                sc = 0.2 + 0.8 * p
                m2 = m1.resize((max(1, int(m1.width * sc)), max(1, int(m1.height * sc))))
                glow(img, m2, px - m2.width / 2, py - m2.height / 2, (255, 140, 40), P(1.5), 1.0)
                paste(img, (255, 245, 225), m2, px - m2.width / 2, py - m2.height / 2)
        x += adv
    return img


# ---------------------------------------------------------------- the flying saucer
def ufo(t):
    img = vgrad([(0, (2, 4, 20)), (0.75, (14, 24, 60)), (0.76, (8, 22, 12)), (1, (4, 14, 6))])
    d = ImageDraw.Draw(img)
    for x, y, b in STARS[:50]:
        d.point((P(x), P(y * 0.7)), fill=mix((80, 80, 120), (255, 255, 255), b))
    f = fit('black', WORD, P(150), P(22))
    full = text_mask(WORD, f)
    x0, y0 = W // 2 - full.width // 2, P(58) - full.height // 2
    # the saucer flies in, drops the letters one by one, then leaves
    if t < 1.0:
        ux = lerp(-30, 18, ease(phase(t, 0, 1.0)))
    elif t < 3.4:
        ux = lerp(18, 142, phase(t, 1.0, 3.4))
    else:
        ux = 142 + (t - 3.4) * 70
    uy = 13 - max(0, t - 3.4) * 35 + math.sin(t * 5) * 0.8
    beam_on = 1.0 < t < 3.4
    if beam_on:
        bm = Image.new('L', (W, H), 0)
        ImageDraw.Draw(bm).polygon([(P(ux - 4), P(uy + 3)), (P(ux + 4), P(uy + 3)), (P(ux + 13), P(72)), (P(ux - 13), P(72))], fill=90)
        img.paste((140, 255, 170), (0, 0, W, H), bm.filter(ImageFilter.GaussianBlur(P(1))))
    x = x0
    for i, ch in enumerate(WORD):
        adv = f.getlength(ch)
        if ch != ' ':
            m = text_mask(ch, f)
            mx = x + m.width / 2
            # when the saucer passes over this letter it lowers it to the ground
            pass_t = 1.0 + (mx / S - 18) / 124 * 2.4
            p = ease(phase(t, pass_t - 0.15, pass_t + 0.35))
            if p > 0:
                yy = lerp(P(uy + 4), y0, p)
                sc = 0.3 + 0.7 * p
                m2 = m.resize((max(1, int(m.width * sc)), max(1, int(m.height * sc))))
                glow(img, m2, mx - m2.width / 2, yy, (120, 255, 160), P(2), 0.9 * (1 - 0.6 * p) + 0.3)
                paste(img, [(0, (240, 255, 240)), (1, (110, 230, 140))], m2, mx - m2.width / 2, yy)
        x += adv
    # the saucer
    sx, sy = P(ux), P(uy)
    d.ellipse((sx - P(5), sy - P(6), sx + P(5), sy + P(1)), fill=(150, 220, 255))      # dome
    d.ellipse((sx - P(13), sy - P(2), sx + P(13), sy + P(4)), fill=(170, 175, 190))
    d.ellipse((sx - P(13), sy - P(0.5), sx + P(13), sy + P(4)), fill=(110, 115, 130))
    for k in range(5):
        on = (int(t * 8) + k) % 5 == 0
        circle(d, sx + P(-10 + k * 5), sy + P(2), P(0.9), fill=(255, 240, 80) if on else (120, 90, 40))
    return img


# ---------------------------------------------------------------- hologram
def hologram(t):
    img = vgrad([(0, (0, 4, 10)), (1, (0, 14, 22))])
    d = ImageDraw.Draw(img)
    for i in range(0, 160, 10):                                              # floor lines
        d.line((P(80), P(74), P(i), P(80)), fill=(0, 50, 70), width=1)
    d.ellipse((P(60), P(71), P(100), P(77)), fill=(20, 60, 80), outline=(80, 220, 255), width=P(0.5))
    cone = Image.new('L', (W, H), 0)
    ImageDraw.Draw(cone).polygon([(P(62), P(74)), (P(98), P(74)), (P(150), P(8)), (P(10), P(8))], fill=40)
    img.paste((80, 220, 255), (0, 0, W, H), cone.filter(ImageFilter.GaussianBlur(P(2))))
    f = fit('scifi', WORD, P(146), P(22))
    m = text_mask(WORD, f)
    on = ease(phase(t, 0.4, 1.4))
    stab = 1 - phase(t, 2.6, 3.4)                                            # the glitches calm down
    x0, y0 = W // 2 - m.width // 2, P(34) - m.height // 2
    if on > 0:
        lay = Image.new('L', (W, H), 0)
        lay.paste(m, (x0, y0))
        # cut in strips, some shifted sideways
        out = Image.new('L', (W, H), 0)
        sh = P(2.5)
        for y in range(0, H, sh):
            r = rnd(y * 3 + int(t * 12))
            dx = int((r - 0.5) * P(14) * stab) if r > 0.7 else 0
            out.paste(lay.crop((0, y, W, y + sh)), (dx, y))
        for y in range(0, H, P(1.5)):                                       # scan lines
            ImageDraw.Draw(out).line((0, y, W, y), fill=0, width=1)
        a = on * (0.75 + 0.25 * math.sin(t * 30) if t < 3 else 1)
        rs = int(P(1.5) * stab)
        paste(img, (255, 40, 90), out, -rs, 0, a * 0.6)                      # colour split
        paste(img, (40, 120, 255), out, rs, 0, a * 0.6)
        glow(img, out, 0, 0, (60, 220, 255), P(2.5), 1.2 * a)
        paste(img, (190, 250, 255), out, 0, 0, a)
    if t > 3.4:
        title(img, '> SYSTEM ONLINE_' if int(t * 3) % 2 else '> SYSTEM ONLINE', 'mono', P(80), P(56), P(80), P(6), (80, 230, 255), alpha=phase(t, 3.4, 3.7))
    return img


SCENES = [
    ('01-street-fight', street_fight),
    ('02-imperial-eagle', roman),
    ('03-poet-quill', quill_scene),
    ('04-neon-dancer', neon),
    ('05-military', military),
    ('06-green', green),
    ('07-digital-rain', matrix),
    ('08-bitcoin', bitcoin),
    ('09-penguin-kaiju', kaiju),
    ('10-synthwave', synthwave),
    ('11-black-hole', blackhole),
    ('12-flying-saucer', ufo),
    ('13-hologram', hologram),
]


# ---------------------------------------------------------------- viking runes
RUNES = 'ᚠᚢᚦᚨᚱᚲᚷᚹᚺᚾᛁᛃᛇᛈᛉᛊᛏᛒᛖᛗᛚᛜᛞᛟ'


def stone():
    img = vgrad([(0, (70, 72, 74)), (1, (40, 42, 46))])
    d = ImageDraw.Draw(img)
    for i in range(160):
        x, y = rnd(i) * W, rnd(i + 400) * H
        circle(d, x, y, P(0.5 + rnd(i + 7) * 2.5), fill=mix((40, 42, 46), (100, 102, 104), rnd(i + 11)))
    img = img.filter(ImageFilter.GaussianBlur(P(0.8)))
    d = ImageDraw.Draw(img)
    for i in range(6):                                                        # cracks
        x, y = rnd(i + 50) * W, rnd(i + 60) * H
        pts = [(x, y)]
        for k in range(5):
            x += (rnd(i * 9 + k) - 0.5) * P(14); y += (rnd(i * 7 + k) - 0.3) * P(8)
            pts.append((x, y))
        d.line(pts, fill=(28, 28, 30), width=2)
    return img


STONE = None


def runes(t):
    global STONE
    if STONE is None:
        STONE = stone()
    img = STONE.copy()
    rf = F('runic', P(7))
    # a band of runes around the edge, carved, then they glow one by one
    d = ImageDraw.Draw(img)
    lay = Image.new('L', (W, H), 0)
    ld = ImageDraw.Draw(lay)
    n = 20
    for i in range(n):
        ch = RUNES[i % len(RUNES)]
        x = P(4 + i * 7.9)
        ld.text((x, P(1)), ch, font=rf, fill=255)
        ld.text((x, P(71)), RUNES[(i * 7 + 3) % len(RUNES)], font=rf, fill=255)
    paste(img, (25, 25, 28), lay, 0, 0)                                      # carved (dark)
    lit = phase(t, 0.3, 2.3)
    band = Image.new('L', (W, H), 0)
    ImageDraw.Draw(band).rectangle((0, 0, int(W * lit), H), fill=255)
    lm = ImageChops.multiply(lay, band)
    glow(img, lm, 0, 0, (60, 200, 255), P(2), 1.5)
    paste(img, (190, 240, 255), lm, 0, 0)
    # the name, in runes first, then the runes turn into letters
    f = fit('roman', 'QUASI OS', P(140), P(26))
    rw = 'ᚲᚢᚨᛊᛁ ᛟᛊ'                                                           # QUASI OS written with runes
    rr = fit('runic', rw, P(140), P(28))
    swap = phase(t, 2.6, 3.2)
    if t > 1.0:
        a = phase(t, 1.0, 1.6)
        if swap < 1:
            m = text_mask(rw, rr)
            x, y = W // 2 - m.width // 2, P(37) - m.height // 2
            glow(img, m, x, y, (60, 200, 255), P(3), 1.4 * a * (1 - swap))
            paste(img, (220, 250, 255), m, x, y, a * (1 - swap))
        if swap > 0:
            title(img, 'QUASI OS', 'roman', P(80), P(37), P(140), P(26), [(0, (230, 230, 225)), (1, (150, 150, 150))],
                  outline=(20, 20, 24), ow=0.8, glowc=(60, 200, 255), gr=P(3), gs=1.2 * swap, alpha=swap)
    if t > 3.6:                                                               # an axe-cut line under it
        u = ease(phase(t, 3.6, 3.9))
        d = ImageDraw.Draw(img)
        d.line((P(80 - 60 * u), P(54), P(80 + 60 * u), P(54)), fill=(60, 200, 255), width=P(0.6))
    return img


# ---------------------------------------------------------------- silicon chip
def chip(t):
    img = Image.new('RGB', (W, H), (4, 18, 40))
    d = ImageDraw.Draw(img)
    # circuit traces lighting up towards the chip
    cx, cy = P(80), P(40)
    for i in range(28):
        side = i % 4
        k = i // 4
        if side == 0: x, y = 0, P(8 + k * 10)
        elif side == 1: x, y = W, P(6 + k * 10)
        elif side == 2: x, y = P(10 + k * 21), 0
        else: x, y = P(18 + k * 21), H
        mx = x if side in (2, 3) else (P(20 + rnd(i) * 30) if side == 0 else W - P(20 + rnd(i) * 30))
        my = y if side in (0, 1) else (P(10 + rnd(i) * 10) if side == 2 else H - P(10 + rnd(i) * 10))
        ex = min(max(mx, cx - P(30)), cx + P(30)); ey = min(max(my, cy - P(18)), cy + P(18))
        pts = [(x, y), (mx, my), (ex, ey)]
        d.line(pts, fill=(20, 70, 110), width=P(0.6))
        circle(d, ex, ey, P(0.9), fill=(20, 70, 110))
        # a pulse running along it
        p = (t * 0.9 + rnd(i + 30)) % 1.0
        seg = pts[0:2] if p < 0.5 else pts[1:3]
        q = (p % 0.5) * 2
        px, py = lerp(seg[0][0], seg[1][0], q), lerp(seg[0][1], seg[1][1], q)
        circle(d, px, py, P(1.1), fill=(120, 230, 255))
    # the chip
    up = ease(phase(t, 0.3, 1.2))
    s = 0.6 + 0.4 * up
    cw, ch = P(120 * s), P(52 * s)
    for k in range(9):                                                         # pins
        for sgn in (-1, 1):
            x = cx - cw / 2 + (k + 0.5) * cw / 9
            y1, y2 = cy + sgn * ch / 2, cy + sgn * (ch / 2 + P(4 * s))
            d.rectangle((x - P(1.2 * s), min(y1, y2), x + P(1.2 * s), max(y1, y2)), fill=(200, 200, 205))
    d.rounded_rectangle((cx - cw / 2, cy - ch / 2, cx + cw / 2, cy + ch / 2), radius=P(2), fill=(30, 32, 38), outline=(110, 115, 125), width=P(0.6))
    die = Image.new('RGB', (int(cw * 0.86), int(ch * 0.78)), (0, 0, 0))
    dd = ImageDraw.Draw(die)
    for i in range(die.height):                                               # the die: shiny silicon
        dd.line((0, i, die.width, i), fill=mix((60, 70, 140), (170, 120, 220), abs(math.sin(i / die.height * 3 + t))))
    for i in range(14):
        x = rnd(i) * die.width; y = rnd(i + 20) * die.height
        dd.rectangle((x, y, x + P(3), y + P(2)), outline=(220, 220, 255), width=1)
    img.paste(die, (int(cx - die.width / 2), int(cy - die.height / 2)))
    if t > 1.4:
        a = phase(t, 1.4, 2.0)
        title(img, 'QuasiOS', 'scifi', cx, cy - P(4), cw * 0.86, ch * 0.5, (255, 255, 255), outline=(20, 20, 60), ow=0.6, alpha=a,
              glowc=(120, 230, 255), gr=P(2), gs=0.8)
        title(img, 'POWERED CORE', 'mono', cx, cy + P(13), cw * 0.6, P(6), (220, 245, 255), alpha=phase(t, 2.0, 2.4))
    sh = phase(t, 2.6, 3.4)                                                   # a light sweeps over the chip
    if 0 < sh < 1:
        band = Image.new('L', (W, H), 0)
        bx = cx - cw / 2 + sh * cw * 1.4 - cw * 0.2
        ImageDraw.Draw(band).polygon([(bx, cy - ch / 2), (bx + P(6), cy - ch / 2), (bx - P(4), cy + ch / 2), (bx - P(10), cy + ch / 2)], fill=110)
        img.paste((255, 255, 255), (0, 0, W, H), band)
    return img


SCENES += [('14-viking-runes', runes), ('15-silicon-chip', chip)]


# ================================================================ more spots (2026-11-30)
def Q(pts):
    """Screen-pixel points -> drawing points."""
    return [(P(x), P(y)) for x, y in pts]


def ell(cx, cy, rx, ry, a=0.0, a0=0.0, a1=2 * math.pi, n=32):
    """Points of an ellipse (or an arc of it), turned by a, in drawing pixels."""
    pts = []
    for k in range(n + 1):
        u = a0 + (a1 - a0) * k / n
        x, y = rx * math.cos(u), ry * math.sin(u)
        pts.append((P(cx + x * math.cos(a) - y * math.sin(a)), P(cy + x * math.sin(a) + y * math.cos(a))))
    return pts


# ---------------------------------------------------------------- 16 green alien
def alien(t):
    img = vgrad([(0, (8, 2, 26)), (1, (2, 22, 18))])
    d = ImageDraw.Draw(img)
    for x, y, b in STARS:
        tw = 0.55 + 0.45 * math.sin(t * 4 + x)
        d.point((P(x), P(y)), fill=mix((30, 50, 50), (200, 255, 210), b * tw))
    rise = ease(phase(t, 0.1, 1.2))
    ax, ay = 34, lerp(112, 40, rise)
    # a soft green halo
    hm = Image.new('L', (W, H), 0)
    circle(ImageDraw.Draw(hm), P(ax), P(ay), P(26), fill=120)
    img.paste((60, 255, 120), (0, 0, W, H), hm.filter(ImageFilter.GaussianBlur(P(8))))
    d = ImageDraw.Draw(img)
    skin, dark = (110, 225, 90), (40, 120, 40)
    d.polygon(Q([(ax - 14, ay + 24), (ax + 14, ay + 24), (ax + 22, ay + 46), (ax - 22, ay + 46)]), fill=(30, 40, 60))   # shoulders
    d.rectangle((P(ax - 3), P(ay + 14), P(ax + 3), P(ay + 25)), fill=dark)                                            # neck
    d.polygon(ell(ax, ay, 17.5, 20.5, a0=math.pi, a1=2 * math.pi) + Q([(ax + 15, ay + 4), (ax + 4, ay + 19), (ax - 4, ay + 19), (ax - 15, ay + 4)]), fill=dark)
    d.polygon(ell(ax, ay, 16.5, 19.5, a0=math.pi, a1=2 * math.pi) + Q([(ax + 14, ay + 4), (ax + 3.5, ay + 18), (ax - 3.5, ay + 18), (ax - 14, ay + 4)]), fill=skin)
    d.ellipse((P(ax - 11), P(ay - 17), P(ax - 1), P(ay - 9)), fill=(170, 250, 150))                                  # shine
    blink = 1.85 < t < 2.0 or 3.9 < t < 4.02
    look = 0.0 if t < 1.4 else (math.sin((t - 1.4) * 6) * 1.2 if t < 2.3 else 1.6)
    for side, ang in ((-1, 0.45), (1, -0.45)):
        ex, ey = ax + side * 7.5, ay + 2
        if blink:
            d.line(Q([(ex - 6, ey), (ex + 6, ey)]), fill=dark, width=P(1.2))
            continue
        d.polygon(ell(ex, ey, 7.5, 4.3, ang), fill=(6, 6, 12))
        d.ellipse((P(ex - 3.2 + look), P(ey - 2.4), P(ex - 0.6 + look), P(ey - 0.4)), fill=(235, 255, 245))       # big glossy eyes
        circle(d, P(ex + 2.2 + look * 0.6), P(ey + 1.3), P(0.6), fill=(160, 200, 220))
    d.line(Q([(ax - 2, ay + 13), (ax + 2, ay + 13.4)]), fill=dark, width=P(0.7))
    # the name, typed letter by letter, the alien looks at it
    txt = 'QuasiOS'
    f = fit('scifi', txt, P(98), P(22))
    full = text_mask(txt, f)
    x0, y0 = P(106) - full.width // 2, P(36) - full.height // 2
    n = int(len(txt) * phase(t, 2.2, 3.0) + 0.999) if t > 2.2 else 0
    if n:
        m = full.crop((0, 0, min(full.width, int(f.getlength(txt[:n])) + P(1)), full.height))
        glow(img, m, x0, y0, (70, 255, 120), P(3), 1.1)
        paste(img, [(0, (220, 255, 200)), (1, (60, 210, 70))], m, x0, y0)
        if n < len(txt) and int(t * 8) % 2:
            d = ImageDraw.Draw(img)
            cx = x0 + m.width + P(1)
            d.rectangle((cx, y0, cx + P(2), y0 + full.height), fill=(150, 255, 160))
    if t > 3.4:
        title(img, 'we come in peace', 'mono', P(106), P(56), P(80), P(6), (140, 230, 150), alpha=phase(t, 3.4, 3.8))
    return img


# ---------------------------------------------------------------- 18 lightning splits a rock
ROCK = None
ROCK_PTS = [(36, 70), (40, 44), (52, 26), (70, 18), (92, 17), (110, 26), (122, 42), (126, 70)]
CRACK = [(80, 14), (77, 26), (83, 36), (78, 47), (84, 58), (80, 72)]


def rock_layers():
    global ROCK
    if ROCK is None:
        tex = vgrad([(0, (150, 150, 160)), (0.5, (100, 100, 112)), (1, (55, 55, 66))])
        td = ImageDraw.Draw(tex)
        for k in range(60):                                                 # speckles and cracks of the stone
            x, y = P(36 + rnd(k) * 90), P(18 + rnd(k + 70) * 52)
            td.ellipse((x, y, x + P(1 + rnd(k + 5) * 2), y + P(1 + rnd(k + 6))), fill=mix((70, 70, 80), (170, 170, 180), rnd(k + 9)))
        for k in range(6):
            x, y = 42 + rnd(k + 90) * 76, 26 + rnd(k + 91) * 36
            line(td, Q([(x, y), (x + 5, y + 3), (x + 8, y + 9)]), (60, 60, 70), P(0.5))
        m = Image.new('L', (W, H), 0)
        ImageDraw.Draw(m).polygon(Q(ROCK_PTS), fill=255)
        left = Image.new('L', (W, H), 0)
        ImageDraw.Draw(left).polygon(Q([(0, 0)] + CRACK + [(0, 80)]), fill=255)
        ROCK = (tex, ImageChops.multiply(m, left), ImageChops.subtract(m, left))
    return ROCK


def lightning(t):
    img = vgrad([(0, (14, 16, 30)), (0.7, (40, 44, 66)), (0.71, (20, 26, 22)), (1, (10, 14, 12))])
    cl = Image.new('L', (W, H), 0)
    cd = ImageDraw.Draw(cl)
    for k in range(9):                                                      # clouds drifting
        x = (rnd(k) * 200 + t * 6 * (1 + rnd(k + 3))) % 200 - 20
        circle(cd, P(x), P(4 + rnd(k + 1) * 10), P(12 + rnd(k + 2) * 10), fill=150)
    img.paste((70, 74, 96), (0, 0, W, H), cl.filter(ImageFilter.GaussianBlur(P(4))))
    strike = 1.4
    flash = 1.0 if strike < t < strike + 0.07 else (0.5 if strike + 0.14 < t < strike + 0.2 else 0)
    tex, lm, rm = rock_layers()
    sep = ease(phase(t, strike + 0.08, strike + 0.9))
    for mask, sgn in ((lm, -1), (rm, 1)):
        ang = sgn * -9 * sep
        tx = int(P(16 * sep) * sgn)
        tm = mask.rotate(ang, resample=Image.BICUBIC, center=(P(80), P(70)), translate=(tx, P(2 * sep)))
        tt = tex.rotate(ang, resample=Image.BICUBIC, center=(P(80), P(70)), translate=(tx, P(2 * sep)))
        img.paste(tt, (0, 0), tm)
    d = ImageDraw.Draw(img)
    if t > strike + 0.05:                                                   # glowing inside of the crack
        gm = Image.new('L', (W, H), 0)
        line(ImageDraw.Draw(gm), Q(CRACK), int(220 * (1 - phase(t, strike + 0.3, strike + 1.0))), P(1 + 3 * sep))
        img.paste((120, 220, 255), (0, 0, W, H), gm.filter(ImageFilter.GaussianBlur(P(1.5))))
    for k in range(40):                                                     # rain
        x = (rnd(k) * 180 - t * 60 * (1 + rnd(k + 1))) % 180
        y = (rnd(k + 50) * 90 + t * 160 * (1 + rnd(k + 2) * 0.5)) % 90 - 5
        d.line((P(x), P(y), P(x - 1.5), P(y + 5)), fill=(120, 130, 160), width=P(0.4))
    if strike - 0.05 < t < strike + 0.22:                                   # the bolt
        pts = [(78 + (rnd(i * 7 + int(t * 20)) - 0.5) * 14 if 0 < i < 7 else 80, i * 3.0) for i in range(8)]
        bm = Image.new('L', (W, H), 0)
        line(ImageDraw.Draw(bm), Q(pts), 255, P(1.4))
        glow(img, bm, 0, 0, (140, 200, 255), P(4), 1.6)
        paste(img, (255, 255, 255), bm, 0, 0)
    if t > strike + 0.4:                                                    # the name bursts out of the rock
        a = phase(t, strike + 0.4, strike + 0.8)
        s = 0.25 + 0.75 * ease(phase(t, strike + 0.4, strike + 0.95))
        title(img, WORD, 'black', P(80), P(38), P(150), P(26), [(0, (255, 255, 255)), (0.5, (150, 220, 255)), (1, (60, 130, 255))],
              outline=(10, 20, 60), ow=1.0, glowc=(100, 190, 255), gr=P(4), gs=1.1 * a, alpha=a, scale=s)
    if flash:
        img = Image.blend(img, Image.new('RGB', img.size, (230, 240, 255)), 0.75 * flash)
    if strike < t < strike + 0.5:
        img = shake(img, P(1.5) * (1 if int(t * 40) % 2 else -1), 0)
    return img


# ---------------------------------------------------------------- 19 the giant oyster
def fish(d, x, y, s, dirn, col, stripe):
    body = ell(x, y, 6 * s, 3.2 * s)
    tail = Q([(x - dirn * 5 * s, y), (x - dirn * 10 * s, y - 3.5 * s), (x - dirn * 10 * s, y + 3.5 * s)])
    d.polygon(tail, fill=col)
    d.polygon(body, fill=col)
    d.line(Q([(x + dirn * 1.5 * s, y - 3 * s), (x + dirn * 1.5 * s, y + 3 * s)]), fill=stripe, width=P(1.1 * s))
    circle(d, P(x + dirn * 3.8 * s), P(y - 0.8 * s), P(0.7 * s), fill=(10, 10, 20))


def oyster(t):
    img = vgrad([(0, (20, 110, 160)), (0.55, (8, 50, 100)), (0.8, (4, 24, 60)), (0.81, (120, 105, 70)), (1, (80, 66, 44))])
    rays = Image.new('L', (W, H), 0)
    rd = ImageDraw.Draw(rays)
    for k in range(5):                                                      # light from the surface
        x = 20 + k * 32 + math.sin(t * 0.8 + k) * 6
        rd.polygon(Q([(x - 4, 0), (x + 4, 0), (x + 18, 70), (x + 6, 70)]), fill=50)
    img.paste((170, 230, 255), (0, 0, W, H), rays.filter(ImageFilter.GaussianBlur(P(3))))
    d = ImageDraw.Draw(img)
    for k in range(9):                                                      # seaweed
        bx = 6 + k * 19 + rnd(k) * 6
        pts = [(bx + math.sin(t * 1.6 + k + j * 0.6) * j * 0.5, 80 - j * 4) for j in range(6 + int(rnd(k + 1) * 4))]
        line(d, Q(pts), (30, 120 + int(rnd(k + 2) * 60), 60), P(1.4))
    swim = [(0.0, 26, 1.0, 1, (255, 150, 30), (255, 255, 255), 34), (0.6, 46, 0.7, -1, (255, 220, 40), (40, 90, 200), 28),
            (1.3, 18, 0.55, 1, (90, 200, 255), (20, 40, 90), 40), (2.2, 40, 0.8, -1, (240, 90, 120), (255, 230, 120), 30),
            (3.0, 22, 0.6, 1, (255, 150, 30), (255, 255, 255), 36)]
    for st, fy, fs, dirn, col, stc, speed in swim:                          # fish passing by
        u = t - st
        if u < 0:
            continue
        x = -14 + u * speed if dirn > 0 else 174 - u * speed
        fish(d, x, fy + math.sin(u * 3 + st) * 1.5, fs, dirn, col, stc)
    # the oyster: the top shell opens on its hinge
    op = ease(phase(t, 1.8, 2.7))
    ox, oy = 80, 69
    inner = Image.new('L', (W, H), 0)
    if op > 0:
        top = rot(ell(ox, oy, 26, 9, a0=math.pi, a1=2 * math.pi), P(ox - 26), P(oy), -0.75 * op)
        ImageDraw.Draw(inner).polygon(top + ell(ox, oy, 26, 7, a0=0, a1=math.pi)[::-1], fill=255)
        img.paste((255, 190, 200), (0, 0, W, H), inner.filter(ImageFilter.GaussianBlur(P(1))))
        d = ImageDraw.Draw(img)
        pm = Image.new('L', (W, H), 0)
        circle(ImageDraw.Draw(pm), P(ox + 2), P(oy - 3), P(4), fill=255)
        glow(img, pm, 0, 0, (255, 250, 230), P(5), 1.3 * op)
        paste(img, (250, 250, 255), pm, 0, 0)
        d = ImageDraw.Draw(img)
    bottom = ell(ox, oy, 27, 9, a0=0, a1=math.pi)
    d.polygon(bottom, fill=(110, 100, 92))
    for k in range(7):
        a = 0.35 + k * 0.4
        d.line((P(ox - 26 + 2), P(oy), P(ox + math.cos(a) * 26), P(oy + math.sin(a) * 8.6)), fill=(80, 72, 66), width=P(0.6))
    top = ell(ox, oy, 27, 10, a0=math.pi, a1=2 * math.pi)
    top = rot(top, P(ox - 27), P(oy), -0.75 * op)
    d.polygon(top, fill=(150, 138, 125))
    for k in range(6):                                                      # ridges of the shell
        a = math.pi + 0.45 + k * 0.42
        p1 = rot([(P(ox - 25), P(oy)), (P(ox + math.cos(a) * 26), P(oy + math.sin(a) * 9.5))], P(ox - 27), P(oy), -0.75 * op)
        d.line(p1, fill=(110, 100, 92), width=P(0.6))
    for k in range(14):                                                     # bubbles
        life = (t * 0.45 + rnd(k)) % 1.0
        bx = 10 + rnd(k + 20) * 140 + math.sin(life * 9 + k) * 2
        by = 78 - life * 90
        r = 0.8 + rnd(k + 3) * 1.6
        d.ellipse((P(bx - r), P(by - r), P(bx + r), P(by + r)), outline=(200, 240, 255), width=P(0.4))
        circle(d, P(bx - r * 0.35), P(by - r * 0.35), P(r * 0.25), fill=(240, 255, 255))
    if t > 2.5:                                                             # the name rises from the pearl
        a = phase(t, 2.5, 3.0)
        y = lerp(60, 30, ease(phase(t, 2.5, 3.3)))
        s = 0.3 + 0.7 * ease(phase(t, 2.5, 3.3))
        title(img, 'QuasiOS', 'round', P(80), P(y), P(120), P(26), [(0, (255, 255, 255)), (0.6, (230, 235, 255)), (1, (200, 170, 220))],
              outline=(40, 40, 90), ow=0.8, glowc=(255, 245, 230), gr=P(4), gs=0.9 * a, alpha=a, scale=s)
    return img


# ---------------------------------------------------------------- 20 the reaper
def reaper(t):
    img = vgrad([(0, (6, 0, 6)), (0.6, (50, 6, 14)), (1, (20, 6, 8))])
    mm = Image.new('L', (W, H), 0)
    circle(ImageDraw.Draw(mm), P(132), P(18), P(11), fill=255)
    glow(img, mm, 0, 0, (255, 220, 200), P(6), 0.6)
    paste(img, (235, 225, 210), mm, 0, 0)
    d = ImageDraw.Draw(img)
    for k in range(5):
        circle(d, P(128 + rnd(k) * 9), P(13 + rnd(k + 1) * 10), P(1 + rnd(k + 2) * 1.6), fill=(210, 200, 186))
    # the wheat: the scythe cuts it from left to right
    cut0, cut1, cuty = 2.3, 2.55, 60
    for k in range(46):
        x = 44 + k * 2.6 + rnd(k) * 1.5
        top = 47 + rnd(k + 1) * 6
        sw = math.sin(t * 2 + x * 0.2) * 1.2
        tc = cut0 + (x - 44) / 120 * (cut1 - cut0)
        col = mix((200, 150, 40), (240, 200, 90), rnd(k + 2))
        if t < tc:
            line(d, Q([(x, 80), (x + sw, top)]), col, P(0.7))
            d.ellipse((P(x + sw - 1), P(top - 4), P(x + sw + 1), P(top + 1)), fill=col)
        else:
            line(d, Q([(x, 80), (x, cuty)]), col, P(0.7))
            fall = phase(t, tc, tc + 0.8)
            if fall < 1:
                cx, cy = x + 6 * fall, cuty - (cuty - top) / 2 + 22 * fall * fall
                a = 1.6 * fall
                seg = rot([(P(x), P(cuty)), (P(x), P(top))], P(x), P(cuty), a)
                dx, dy = P(cx - x), P(cy - (cuty - (cuty - top) / 2))
                seg = [(p[0] + dx, p[1] + dy) for p in seg]
                d.line(seg, fill=col, width=P(0.7))
                circle(d, seg[1][0], seg[1][1], P(1.2), fill=col)
    # the reaper: black robe, a skull in the hood
    rx, ry = 30, 28
    d.polygon(Q([(rx - 9, ry - 4), (rx + 9, ry - 4), (rx + 17, 80), (rx - 17, 80)]), fill=(10, 8, 12))
    d.polygon(ell(rx, ry, 9.5, 11, a0=math.pi, a1=2 * math.pi) + Q([(rx + 9.5, ry + 6), (rx - 9.5, ry + 6)]), fill=(16, 12, 18))
    laugh = 0.8 < t < 2.1
    jaw = abs(math.sin(t * 16)) * 2.2 if laugh else 0.3
    d.ellipse((P(rx - 5), P(ry - 6), P(rx + 5), P(ry + 4)), fill=(225, 220, 205))           # skull
    d.rectangle((P(rx - 3.4), P(ry + 2 + jaw), P(rx + 3.4), P(ry + 5 + jaw)), fill=(225, 220, 205))   # jaw
    for k in range(4):
        d.line(Q([(rx - 2.4 + k * 1.6, ry + 2 + jaw), (rx - 2.4 + k * 1.6, ry + 4 + jaw)]), fill=(40, 30, 30), width=P(0.4))
    for side in (-1, 1):                                                    # eye sockets, red embers
        d.ellipse((P(rx + side * 2.2 - 1.6), P(ry - 2.6), P(rx + side * 2.2 + 1.6), P(ry + 0.4)), fill=(10, 0, 0))
        em = Image.new('L', (W, H), 0)
        circle(ImageDraw.Draw(em), P(rx + side * 2.2), P(ry - 1.1), P(0.7), fill=255)
        glow(img, em, 0, 0, (255, 30, 20), P(1.5), 1.5 if laugh else 0.9)
        d = ImageDraw.Draw(img)
        circle(d, P(rx + side * 2.2), P(ry - 1.1), P(0.6), fill=(255, 80, 40))
    d.polygon(Q([(rx, ry + 0.2), (rx - 0.9, ry + 1.8), (rx + 0.9, ry + 1.8)]), fill=(30, 20, 20))
    if laugh:
        for k in range(3):
            st = 0.9 + k * 0.35
            if t > st:
                u = t - st
                title(img, 'HA', 'roman', P(50 + k * 14), P(24 - u * 8), P(14), P(8), (200, 20, 30), alpha=clamp(1.4 - u), scale=0.8 + 0.2 * k)
        d = ImageDraw.Draw(img)
    # the scythe: raised high, then one sweep
    sw = ease(phase(t, 2.2, 2.5))
    ang = lerp(-2.1, 0.35, sw)
    hx, hy = rx + 9, 44
    L = 40
    ex, ey = hx + math.cos(ang) * L * 0.75, hy + math.sin(ang) * L * 0.75
    bx, by = hx - math.cos(ang) * L * 0.25, hy - math.sin(ang) * L * 0.25
    d.line(Q([(bx, by), (ex, ey)]), fill=(90, 60, 30), width=P(1.6))
    nx, ny = math.cos(ang + 1.9), math.sin(ang + 1.9)                     # the blade, bent towards the cut
    blade = [(ex, ey)]
    for k in range(1, 9):
        u = k / 8
        cu = math.sin(u * math.pi) * 5
        blade.append((ex + nx * 26 * u - math.sin(ang + 1.9) * -cu, ey + ny * 26 * u + math.cos(ang + 1.9) * -cu))
    blade += [(ex + nx * 26 * u * 0.9, ey + ny * 26 * u * 0.9 + 2) for u in (0.9, 0.5, 0.1)]
    d.polygon(Q(blade), fill=(200, 205, 215))
    circle(d, P(hx), P(hy), P(1.8), fill=(225, 220, 205))                  # bony hand
    if 2.25 < t < 2.6:                                                      # the swoosh
        sm = Image.new('L', (W, H), 0)
        ImageDraw.Draw(sm).arc((P(30), P(40), P(170), P(78)), 120 - 100 * phase(t, 2.25, 2.55), 170, fill=200, width=P(2))
        img.paste((255, 255, 255), (0, 0, W, H), sm.filter(ImageFilter.GaussianBlur(P(1))))
    if t > 2.8:
        a = phase(t, 2.8, 3.3)
        title(img, WORD, 'roman', P(100), P(30), P(100), P(24), [(0, (255, 250, 235)), (1, (190, 180, 160))],
              outline=(120, 0, 10), ow=0.9, glowc=(255, 30, 30), gr=P(3), gs=0.8 * a, alpha=a, scale=0.85 + 0.15 * ease(a))
    return img


# ---------------------------------------------------------------- 21 the plague spreaders
def plague_doctor(d, x, y, step):
    bob = abs(math.sin(step * math.pi)) * 1.0
    y -= bob
    black, beak = (16, 14, 18), (205, 195, 165)
    d.polygon(Q([(x - 9, y + bob), (x + 8, y + bob), (x + 5, y - 30), (x - 5, y - 30)]), fill=black)    # cloak
    d.ellipse((P(x - 7), P(y - 33), P(x + 7), P(y - 25)), fill=black)                                       # shoulder cape
    circle(d, P(x + 1), P(y - 34), P(4.6), fill=(46, 38, 32))                                               # leather hood
    d.polygon(Q([(x + 3.5, y - 36.5), (x + 9, y - 34.5), (x + 16, y - 29.5), (x + 9, y - 31.5), (x + 3.5, y - 31.5)]), fill=beak)   # the beak
    d.line(Q([(x + 4, y - 34), (x + 12, y - 31.5)]), fill=(150, 140, 115), width=P(0.4))
    circle(d, P(x + 3.2), P(y - 35.6), P(1.4), fill=(30, 20, 20))
    circle(d, P(x + 3.2), P(y - 35.6), P(0.9), fill=(220, 60, 40))                                          # glass eye
    d.ellipse((P(x - 7.5), P(y - 40), P(x + 9.5), P(y - 37.6)), fill=black)                                 # hat brim
    d.rectangle((P(x - 3.4), P(y - 46.5), P(x + 5), P(y - 39)), fill=black)
    cx = x + 10 + math.sin(step * math.pi * 2) * 1.5
    d.line(Q([(x + 6, y - 22), (cx, y + bob)]), fill=(110, 80, 45), width=P(0.8))                          # cane


def plague(t):
    img = vgrad([(0, (10, 12, 22)), (1, (28, 26, 32))])
    d = ImageDraw.Draw(img)
    for row in range(0, 84, 6):                                             # stone wall
        off = 6 if (row // 6) % 2 else 0
        for col in range(-12, 170, 12):
            c = mix((44, 42, 48), (66, 62, 68), rnd(row * 31 + col))
            d.rectangle((P(col + off), P(row), P(col + off + 11.4), P(row + 5.4)), fill=c)
    d.rectangle((P(36), P(6), P(144), P(76)), fill=(26, 20, 16))            # the gate
    for k in range(10):
        c = mix((80, 52, 30), (104, 70, 42), rnd(k + 300))
        d.rectangle((P(38 + k * 10.6), P(8), P(38 + k * 10.6 + 10), P(76)), fill=c)
    for yy in (18, 62):
        d.rectangle((P(38), P(yy), P(142), P(yy + 2.5)), fill=(40, 38, 42))
        for k in range(6):
            circle(d, P(44 + k * 19), P(yy + 1.25), P(0.8), fill=(110, 105, 100))
    circle(d, P(90), P(42), P(2.6), outline=(120, 115, 100), width=P(0.6))
    d.line(Q([(90, 8), (90, 76)]), fill=(26, 20, 16), width=P(0.8))
    # the name smeared on the gate: it appears where the first one has passed
    x1 = lerp(-18, 186, phase(t, 0, 3.9))
    f = fit('fight', 'QuasiOS', P(96), P(30))
    m = text_mask('QuasiOS', f)
    mx, my = P(90) - m.width // 2, P(40) - m.height // 2
    reveal = clamp((P(x1 - 4) - mx) / max(1, m.width))
    if reveal > 0:
        r = m.crop((0, 0, int(m.width * reveal), m.height))
        rough = r.filter(ImageFilter.GaussianBlur(P(0.7))).point(lambda v: 255 if v > 110 else 0)
        paste(img, (90, 100, 20), rough, mx + P(0.8), my + P(0.8), 0.7)
        paste(img, (200, 210, 60), rough, mx, my, 0.92)
        d = ImageDraw.Draw(img)
        for k in range(14):                                                 # drips
            u = rnd(k + 500)
            if u > reveal:
                continue
            dx = mx + u * m.width
            top = my + m.height * (0.55 + 0.4 * rnd(k + 501))
            ln = P(2 + 9 * rnd(k + 502)) * phase(t, 1.0 + u * 2.5, 2.5 + u * 2.5)
            if ln > 0:
                d.line((dx, top, dx, top + ln), fill=(185, 195, 55), width=P(0.7))
                circle(d, dx, top + ln, P(0.6), fill=(185, 195, 55))
    fog = Image.new('L', (W, H), 0)
    fd = ImageDraw.Draw(fog)
    for k in range(10):
        x = (rnd(k) * 200 + t * 10 * (1 + rnd(k + 1))) % 200 - 20
        fd.ellipse((P(x - 18), P(66 + rnd(k + 2) * 8), P(x + 18), P(80 + rnd(k + 3) * 6)), fill=70)
    plague_doctor(d, x1, 77, t * 1.6)
    plague_doctor(d, x1 - 28, 77, t * 1.6 + 0.5)
    img.paste((150, 150, 165), (0, 0, W, H), fog.filter(ImageFilter.GaussianBlur(P(4))))
    if t > 4.0:
        title(img, 'the plague of good software', 'script', P(90), P(72), P(110), P(7), (220, 220, 160), alpha=phase(t, 4.0, 4.4))
    return img


# ---------------------------------------------------------------- 22 jungle: elephant, boy, tiger
def elephant(d, x, y, step):
    g, gd = (122, 120, 130), (86, 84, 96)
    for k, off in enumerate((0, 0.5, 0.25, 0.75)):                         # legs, walking
        lx = x - 14 + k * 8 + (k > 1) * 2
        lift = max(0, math.sin((step + off) * math.pi * 2)) * 2.2
        swing = math.cos((step + off) * math.pi * 2) * 1.5
        d.rounded_rectangle((P(lx - 2.6 + swing), P(y - 14), P(lx + 2.6 + swing), P(y - lift)), radius=P(1.2), fill=gd if k % 2 else g)
    d.ellipse((P(x - 21), P(y - 31), P(x + 15), P(y - 10)), fill=g)        # body
    d.line(Q([(x - 20, y - 22), (x - 24, y - 14 + math.sin(step * 6) * 1)]), fill=gd, width=P(0.8))   # tail
    d.polygon(Q([(x - 10, y - 30), (x + 6, y - 31), (x + 8, y - 21), (x - 12, y - 20)]), fill=(170, 30, 40))   # blanket
    d.line(Q([(x - 12, y - 20.5), (x + 8, y - 21.5)]), fill=(240, 190, 50), width=P(0.9))
    circle(d, P(x + 17), P(y - 26), P(9), fill=g)                           # head
    d.ellipse((P(x + 7), P(y - 33), P(x + 17), P(y - 17)), fill=gd)        # ear
    sw = math.sin(step * math.pi * 2) * 2
    line(d, Q([(x + 24, y - 23), (x + 27, y - 14), (x + 27 + sw, y - 6), (x + 30 + sw, y - 4)]), g, P(3.4))   # trunk
    d.arc((P(x + 20), P(y - 22), P(x + 28), P(y - 14)), 20, 120, fill=(245, 240, 225), width=P(1.1))           # tusk
    circle(d, P(x + 21), P(y - 28), P(0.8), fill=(20, 20, 25))
    bx, by = x + 9, y - 34                                                 # the boy on its neck
    d.rounded_rectangle((P(bx - 2.2), P(by - 4), P(bx + 2.2), P(by + 2)), radius=P(1), fill=(240, 140, 40))
    d.line(Q([(bx + 1, by + 1), (bx + 4, by + 5)]), fill=(150, 95, 60), width=P(1.1))
    circle(d, P(bx + 0.3), P(by - 6), P(2.1), fill=(160, 105, 65))
    d.ellipse((P(bx - 2.8), P(by - 10.5), P(bx + 3.2), P(by - 6.4)), fill=(250, 245, 235))   # turban
    circle(d, P(bx + 0.6), P(by - 8.6), P(0.7), fill=(220, 40, 60))
    d.line(Q([(bx + 2, by - 2), (bx + 7, by - 6)]), fill=(120, 80, 40), width=P(0.6))       # his stick


SCENES += [('16-green-alien', alien), ('17-barbarian', lambda t: barbarian_spot(t), 7.0), ('18-lightning-rock', lightning), ('19-giant-oyster', oyster),
           ('20-grim-reaper', reaper), ('21-plague-doctors', plague), ('22-jungle-tiger', lambda t: tiger_spot(t), 6.0)]


# ---------------------------------------------------------------- 23 dinosaurs (camera moves)
def raptor(d, x, y, s, step, col, dk):
    """A running raptor facing right, feet at (x, y): muscled legs, sickle claw, striped back."""
    belly = mix(col, (235, 220, 180), 0.45)
    u = step * math.pi * 2
    jaw = 0.5 + 0.5 * math.sin(u * 0.5)
    for k in (0.5, 0.0):                                                   # far leg first
        v = u + k * math.pi * 2
        hip = (x - 2 * s, y - 13 * s)
        knee = (x + 2.5 * s + math.sin(v) * 2.5 * s, y - 8 * s)
        ankle = (x - 1 * s + math.sin(v) * 4 * s, y - 3.5 * s - max(0, math.cos(v)) * 2 * s)
        toe = (ankle[0] + 4 * s, y - max(0, math.cos(v)) * 2.5 * s)
        c = dk if k else col
        d.polygon(ell(hip[0] + 1.5 * s, hip[1] + 2 * s, 3.6 * s, 4.2 * s, 0.5), fill=c)          # thigh
        line(d, Q([knee, ankle, toe]), c, P(1.4 * s))
        d.polygon(Q([(ankle[0] + 1.6 * s, ankle[1] + 1.5 * s), (ankle[0] + 3 * s, ankle[1] - 0.5 * s), (ankle[0] + 2.2 * s, ankle[1] + 1.8 * s)]), fill=(30, 25, 20))   # sickle claw
    sway = math.sin(u) * 1.2 * s
    d.polygon(Q([(x - 5 * s, y - 17 * s), (x - 25 * s, y - 18 * s + sway), (x - 5 * s, y - 12 * s)]), fill=col)     # tail
    d.polygon(Q([(x - 6 * s, y - 16.5 * s), (x - 1 * s, y - 19 * s), (x + 6 * s, y - 19.5 * s), (x + 8 * s, y - 16 * s),
                 (x + 5 * s, y - 12.5 * s), (x - 2 * s, y - 11.5 * s), (x - 6 * s, y - 13 * s)]), fill=col)           # body
    d.polygon(Q([(x + 6 * s, y - 15 * s), (x + 4 * s, y - 12.8 * s), (x - 2 * s, y - 12 * s), (x - 1 * s, y - 13.6 * s)]), fill=belly)
    d.polygon(Q([(x + 5 * s, y - 19.5 * s), (x + 9 * s, y - 24 * s), (x + 12 * s, y - 24 * s), (x + 9.5 * s, y - 19 * s), (x + 8 * s, y - 16 * s)]), fill=col)   # neck
    d.polygon(Q([(x + 9 * s, y - 25 * s), (x + 13 * s, y - 27 * s), (x + 18.5 * s, y - 25.2 * s), (x + 19 * s, y - 24 * s), (x + 11 * s, y - 23 * s)]), fill=col)   # skull
    d.polygon(rot(Q([(x + 11 * s, y - 23 * s), (x + 18 * s, y - 23.8 * s), (x + 17 * s, y - 22.6 * s), (x + 11 * s, y - 21.6 * s)]), P(x + 11 * s), P(y - 23 * s), 0.25 * jaw), fill=dk)   # jaw
    circle(d, P(x + 13.2 * s), P(y - 25.4 * s), P(0.9 * s), fill=(250, 200, 40))
    d.line(Q([(x + 13.2 * s, y - 26.2 * s), (x + 13.2 * s, y - 24.6 * s)]), fill=(10, 10, 10), width=P(0.3 * s))   # slit pupil
    d.line(Q([(x + 11.8 * s, y - 26.6 * s), (x + 14.8 * s, y - 26.4 * s)]), fill=dk, width=P(0.6 * s))   # brow
    for k in range(4):                                                     # stripes
        d.line(Q([(x - 4 * s + k * 2.8 * s, y - 18.6 * s), (x - 2.6 * s + k * 2.8 * s, y - 15 * s)]), fill=dk, width=P(0.7 * s))
    line(d, Q([(x + 6.5 * s, y - 16 * s), (x + 8.5 * s, y - 13.5 * s), (x + 10.5 * s, y - 14.5 * s)]), dk, P(0.9 * s))   # folded arm


def trex(d, x, y, roar):
    """The T-rex coming in from the right, facing left: (x, y) = the tip of its snout."""
    g, gd, gl, belly = (88, 104, 62), (52, 64, 40), (120, 136, 84), (160, 150, 104)
    d.polygon(Q([(x + 38, y + 4), (x + 62, y - 6), (x + 110, y + 10), (x + 120, y + 80), (x + 40, y + 80), (x + 44, y + 30)]), fill=gd)   # neck, body
    d.polygon(Q([(x + 44, y + 28), (x + 60, y + 40), (x + 58, y + 80), (x + 42, y + 80)]), fill=belly)
    for k in range(26):                                                    # scales
        sx, sy = x + 48 + rnd(k + 1900) * 60, y + rnd(k + 1901) * 70
        circle(d, P(sx), P(sy), P(0.9 + rnd(k + 1902)), fill=(42, 52, 32))
    line(d, Q([(x + 50, y + 34), (x + 44, y + 40), (x + 40, y + 38)]), g, P(2.2))   # the little arm
    line(d, Q([(x + 40, y + 38), (x + 37, y + 40)]), (40, 30, 25), P(0.8))
    hinge = (x + 40, y + 9)
    op = 0.55 * roar
    lower = rot(Q([(x + 5, y + 9), (x + 41, y + 9), (x + 43, y + 15), (x + 30, y + 19), (x + 9, y + 15)]), P(hinge[0]), P(hinge[1]), -op)
    d.polygon([(P(x + 3), P(y + 6)), (P(x + 40), P(y + 8))] + [lower[1], lower[0]], fill=(110, 20, 28))   # inside of the mouth
    for k in range(9):                                                     # lower teeth, on the jaw that opens
        tx = x + 8 + k * 3.6
        tooth = rot(Q([(tx, y + 9.5), (tx + 1.4, y + 9.5), (tx + 0.7, y + 6.8)]), P(hinge[0]), P(hinge[1]), -op)
        d.polygon(tooth, fill=(240, 235, 215))
    d.polygon(lower, fill=g)
    d.polygon(Q([(x, y + 1), (x + 4, y - 4), (x + 16, y - 7), (x + 28, y - 11), (x + 36, y - 12), (x + 46, y - 6), (x + 47, y + 4),
                 (x + 42, y + 9), (x + 3, y + 7)]), fill=g)                 # the skull
    d.polygon(Q([(x + 6, y - 3), (x + 20, y - 7), (x + 30, y - 10), (x + 36, y - 10), (x + 30, y - 6), (x + 14, y - 2)]), fill=gl)   # light on top
    for k in range(10):                                                    # upper teeth
        tx = x + 4 + k * 3.7
        d.polygon(Q([(tx, y + 6.5), (tx + 1.6, y + 6.8), (tx + 0.9, y + 10)]), fill=(245, 240, 222))
    d.ellipse((P(x + 3), P(y - 2), P(x + 6), P(y + 0.6)), fill=(30, 30, 24))   # nostril
    d.polygon(Q([(x + 26, y - 9), (x + 34, y - 12.5), (x + 37, y - 9), (x + 30, y - 7.5)]), fill=gd)   # brow ridge
    d.ellipse((P(x + 28.5), P(y - 7.5), P(x + 32.5), P(y - 4.5)), fill=(240, 150, 30))
    d.ellipse((P(x + 30.2), P(y - 7.3), P(x + 31), P(y - 4.7)), fill=(10, 10, 10))
    if roar > 0.4:                                                         # spit flying
        for k in range(6):
            r = rnd(k + int(roar * 30))
            d.line(Q([(x - 2, y + 9), (x - 8 - r * 14, y + 4 + (rnd(k + 9) - 0.5) * 16)]), fill=(230, 240, 235), width=P(0.4))


def ptero(d, x, y, s, flap):
    """A pterodactyl flying to the right: membrane wings on a long finger bone, a crest."""
    br, dk, mem = (190, 112, 60), (120, 64, 36), (215, 140, 85)
    for sgn, c in ((-1, dk), (1, mem)):                                    # far wing, near wing
        lift = math.sin(flap + (0.3 if sgn < 0 else 0)) * 13 * s
        sh = (x + 1 * s, y - 1 * s)
        elbow = (x - 2 * s, y - 4 * s - lift * 0.45)
        tip = (x - 10 * s, y - 3 * s - lift)
        d.polygon(Q([sh, elbow, tip, (x - 6 * s, y + 1 * s), (x - 2 * s, y + 1.5 * s)]), fill=c)
        d.line(Q([sh, elbow, tip]), fill=dk, width=P(0.9 * s))
    d.polygon(ell(x, y, 6.5 * s, 2.3 * s), fill=br)                        # body
    line(d, Q([(x - 5 * s, y + 1 * s), (x - 9 * s, y + 3 * s)]), dk, P(0.8 * s))   # trailing legs
    d.polygon(Q([(x + 5 * s, y - 2 * s), (x + 9 * s, y - 3 * s), (x + 19 * s, y - 1 * s), (x + 9 * s, y + 0.5 * s), (x + 5 * s, y + 1 * s)]), fill=br)   # head, beak
    d.polygon(Q([(x + 7 * s, y - 2.6 * s), (x + 0.5 * s, y - 7.5 * s), (x + 5 * s, y - 2.4 * s)]), fill=(200, 60, 40))   # crest
    circle(d, P(x + 8.5 * s), P(y - 1.6 * s), P(0.55 * s), fill=(20, 10, 5))


def dino_sky(t, w=W):
    img = vgrad([(0, (70, 140, 230)), (1, (190, 225, 255))], w, H)
    cl = Image.new('L', (w, H), 0)
    cd = ImageDraw.Draw(cl)
    for k in range(12):
        cx = (rnd(k + 900) * w / S * 1.3 + t * 5) % (w / S * 1.3) - 20
        cy = 10 + rnd(k + 901) * 50
        for j in range(4):
            circle(cd, P(cx + j * 6 - 9), P(cy + (j % 2) * 2), P(5 + rnd(k * 4 + j) * 4), fill=230)
    img.paste((255, 255, 255), (0, 0, w, H), cl.filter(ImageFilter.GaussianBlur(P(1.5))))
    return img


def dino_ground(t):
    thuds = [1.05, 1.4, 1.75, 2.05]                                         # the T-rex's steps
    q = sum(max(0, 1 - abs(t - th) / 0.12) for th in thuds)
    img = vgrad([(0, (70, 130, 90)), (0.6, (34, 86, 50)), (0.8, (22, 62, 36)), (0.81, (90, 72, 44)), (1, (64, 50, 30))])
    d = ImageDraw.Draw(img)
    for k in range(12):                                                    # jungle trees, shaking at every step
        x = k * 15 + rnd(k + 700) * 8 + math.sin(t * 40 + k) * 0.8 * q
        d.rectangle((P(x - 1.6), P(26), P(x + 1.6), P(66)), fill=(58, 46, 28))
        circle(d, P(x), P(20 + rnd(k + 701) * 10), P(11 + rnd(k + 702) * 6), fill=mix((24, 82, 40), (46, 118, 56), rnd(k + 703)))
    for k in range(10):                                                    # leaves falling once the ground shakes
        st = 1.05 + rnd(k + 740) * 0.8
        if t > st:
            u = t - st
            lx, ly = rnd(k + 741) * 160 + math.sin(u * 5 + k) * 4, 12 + u * 30
            d.polygon(ell(lx, ly, 1.6, 0.8, u * 4 + k), fill=(80, 150, 60))
    pdl = (46, 74)                                                         # a puddle: rings at every step
    d.ellipse((P(pdl[0] - 14), P(pdl[1] - 2.5), P(pdl[0] + 14), P(pdl[1] + 2.5)), fill=(70, 100, 110))
    for th in thuds:
        if 0 < t - th < 0.6:
            r = (t - th) / 0.6
            d.ellipse((P(pdl[0] - 13 * r), P(pdl[1] - 2.2 * r), P(pdl[0] + 13 * r), P(pdl[1] + 2.2 * r)), outline=(170, 200, 205), width=P(0.4))
    for k in range(3):                                                     # raptors running past, big
        st = k * 0.25
        u = t - st
        if 0 < u < 1.4:
            raptor(d, -30 + u * 150, 76 - k * 3, 1.55 - k * 0.2, u * 2.6, mix((150, 118, 70), (122, 128, 78), k / 2), (66, 48, 28))
    if t > 1.3:                                                            # the T-rex comes in from the right
        roar = 0 if t < 1.85 else abs(math.sin((t - 1.85) * 5))
        trex(d, lerp(178, 96, ease(phase(t, 1.3, 1.85))), 20, roar)
    for k in range(10):                                                    # ferns in front
        leaf(d, P(k * 17 + rnd(k + 720) * 6), P(84), P(15 + rnd(k + 721) * 6), -0.6 + rnd(k + 722) * 1.2, (30, 100, 40), (80, 160, 80))
    if 1.9 < t < 2.4:
        title(img, 'ROAAAR!', 'fight', P(48), P(14), P(60), P(13), (255, 240, 200), outline=(80, 20, 10), ow=0.6, alpha=clamp((2.4 - t) * 4))
    if q:
        img = shake(img, P(1.8 * q) * (1 if int(t * 30) % 2 else -1), P(1.4 * q))
    return img


TATTOO = 'QuasiOS'          # the pterodactyl's tattoo: old-school blackletter, like the early 1900s
SPR = 12                    # the top view sprite: 1 unit = SPR pixels, 200 x 120 units
_TOP = {}


def ptero_top():
    """The pterodactyl seen from above, head up, wings open, the tattoo on its right wing. RGBA, made once."""
    if 'img' in _TOP:
        return _TOP['img'], _TOP['tat']
    u = SPR
    w, h = 200 * u, 120 * u
    cx, cy = w / 2, h / 2 + 4 * u
    U = lambda pts: [(cx + x * u, cy + y * u) for x, y in pts]
    img = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    bone, br, dk = (238, 218, 186), (196, 114, 62), (128, 66, 36)
    for sg in (-1, 1):                                                     # wings: leading bone forward, membrane back to the ankle
        lead = [(6, -8), (40, -21), (62, -18), (97, 6)]
        trail = [(84, 10), (70, 12), (56, 17), (40, 19), (24, 24), (9, 20)]
        poly = U([(sg * x, y) for x, y in lead + trail])
        m = Image.new('L', (w, h), 0)
        ImageDraw.Draw(m).polygon(poly, fill=255)
        img.paste(vgrad([(0, (232, 162, 100)), (0.5, (222, 148, 88)), (1, (170, 92, 50))], w, h).convert('RGBA'), (0, 0), m)
        for k in range(5):                                                 # the stiffening fibres of the membrane
            x0 = 14 + k * 15
            d.line(U([(sg * x0, -12 - k * 1.5), (sg * (x0 + 2), 20 - k * 2)]), fill=(186, 108, 62), width=int(0.5 * u))
        d.line(U([(sg * x, y) for x, y in lead]), fill=bone, width=int(2.6 * u), joint='curve')
        d.line(U([(sg * x, y + 1.4) for x, y in lead[1:]]), fill=dk, width=int(0.6 * u))
        for k in range(3):                                                 # the small fingers at the wrist
            d.line(U([(sg * 62, -18), (sg * (60 + k * 2.5), -23 - k * 0.5)]), fill=dk, width=int(0.7 * u))
        d.line(U([(sg * 9, 20), (sg * 11, 29)]), fill=dk, width=int(1.2 * u))   # hind legs
    d.polygon(U([(0, 20), (-1, 30), (1, 30)]), fill=dk)                    # tail
    d.ellipse((cx - 7 * u, cy - 16 * u, cx + 7 * u, cy + 21 * u), fill=br)   # body
    d.line(U([(0, -14), (0, 18)]), fill=(150, 80, 42), width=int(1.4 * u))   # the dark line along the back
    d.polygon(U([(-2.6, -14), (2.6, -14), (2, -30), (-2, -30)]), fill=br)  # neck
    d.polygon(U([(-4, -29), (4, -29), (3.5, -36), (1.2, -56), (0, -62), (-1.2, -56), (-3.5, -36)]), fill=br)   # head and beak
    d.line(U([(0, -34), (0, -60)]), fill=(232, 150, 90), width=int(0.8 * u))
    d.polygon(U([(-1, -31), (1, -31), (0.6, -18), (-0.6, -18)]), fill=(205, 60, 40))   # the crest, seen from above
    for sg in (-1, 1):
        d.ellipse((cx + (sg * 3.3 - 1.1) * u, cy - 35.5 * u, cx + (sg * 3.3 + 1.1) * u, cy - 33.3 * u), fill=(30, 15, 8))
    # the tattoo: black ink in the membrane, a little spread out, fading at the edges of the letters
    tx, ty = cx + 46 * u, cy + 1 * u
    f = fit('gothic', TATTOO, 56 * u, 16 * u)
    tm = text_mask(TATTOO, f)
    ink = Image.new('L', (w, h), 0)
    ink.paste(tm, (int(tx - tm.width / 2), int(ty - tm.height / 2)))
    ink = ImageChops.multiply(ink.filter(ImageFilter.GaussianBlur(u * 0.25)), img.getchannel('A'))
    img.paste((22, 16, 20, 255), (0, 0), ink.point(lambda v: int(v * 0.93)))
    _TOP['img'], _TOP['tat'] = img, (tx, ty)
    return img, (tx, ty)


def place(sprite, ax, ay, s, th, sx=1.0):
    """The sprite turned by th (0 = head up, pi/2 = to the right), squeezed across by sx (banking),
    scaled by s (drawing px per sprite px), its centre on (ax, ay) in drawing px. Returns W x H RGBA."""
    c, sn = math.cos(th), math.sin(th)
    Cx, Cy = sprite.width / 2, sprite.height / 2 + 4 * SPR
    a, b = c / (s * sx), sn / (s * sx)
    dd, e = -sn / s, c / s
    data = (a, b, Cx - a * ax - b * ay, dd, e, Cy - dd * ax - e * ay)
    return sprite.transform((W, H), Image.AFFINE, data, resample=Image.BICUBIC)


def canopy(ox, oy, z):
    """The jungle from high above, moved by (ox, oy) screen px, z = how close."""
    img = Image.new('RGB', (W, H), (26, 70, 34))
    d = ImageDraw.Draw(img)
    tw, th = 240, 140                                                      # the pattern repeats every tw x th
    for k in range(90):
        x = (rnd(k + 3000) * tw + ox) % tw - 40
        y = (rnd(k + 3001) * th + oy) % th - 30
        r = 5 + rnd(k + 3002) * 7
        col = mix((24, 74, 36), (70, 132, 56), rnd(k + 3003))
        for X in (x, x + tw):
            if -15 < X < 175 and -15 < y < 95:
                sx, sy = 80 + (X - 80) * z, 40 + (y - 40) * z
                circle(d, P(sx), P(sy), P(r * z), fill=col)
                circle(d, P(sx - r * 0.3 * z), P(sy - r * 0.3 * z), P(r * 0.45 * z), fill=mix(col, (120, 170, 80), 0.4))
    rv = [(-20 + i * 5, 40 + math.sin(i * 0.38 + ox * 0.05) * 14 + ((oy % th) - 70) * 0.6) for i in range(42)]   # a river
    d.line([(P(80 + (x - 80) * z), P(40 + (y - 40) * z)) for x, y in rv], fill=(70, 120, 140), width=P(4 * z), joint='curve')
    return img


def dino_top(t):
    """From above: the pterodactyl turns to its left over the jungle, then the camera dives onto its wing."""
    spr, (tx, ty) = ptero_top()
    turn = ease(phase(t, 3.45, 4.15))
    th = (1 - turn) * math.pi / 2                                          # flying right -> flying up the screen
    sx = 1 - 0.35 * math.sin(turn * math.pi)                               # it banks into the turn
    s0 = P(132) / (194 * SPR)                                              # the wingspan fills most of the screen
    zin = ease(phase(t, 3.4, 3.75))
    zt = ease(phase(t, 4.15, 4.75))                                         # the dive onto the tattoo
    s = s0 * (0.55 + 0.45 * zin) * (3.0 ** zt)
    vx, vy = (tx - spr.width / 2) * sx, ty - (spr.height / 2 + 4 * SPR)    # the tattoo from the body, in sprite px
    c, sn = math.cos(th), math.sin(th)
    rx, ry = (c * vx - sn * vy) * s, (sn * vx + c * vy) * s
    ax, ay = P(80) - rx * zt, P(42) - ry * zt
    # the ground runs the other way, slower as the camera comes down to the wing
    n = 24
    ox = oy = 0.0
    for i in range(n):
        tt = 3.3 + (t - 3.3) * (i + 0.5) / n
        tu = ease(phase(tt, 3.45, 4.15))
        a = (1 - tu) * math.pi / 2
        ox -= math.sin(a) * 120 * (t - 3.3) / n
        oy += math.cos(a) * 120 * (t - 3.3) / n
    img = canopy(ox, oy, 1 + zt * 0.6)
    shadow = place(spr, ax + P(10), ay + P(12), s * 0.96, th, sx).getchannel('A')
    img.paste((10, 30, 14), (0, 0), shadow.point(lambda v: v * 45 // 100))
    lay = place(spr, ax, ay, s, th, sx)
    img.paste(lay.convert('RGB'), (0, 0), lay.getchannel('A'))
    return img


def star(d, cx, cy, r, rot=0.0):
    """A twinkle: four long rays, four short ones, a warm glow and a white core."""
    if r <= 0.3:
        return
    circle(d, P(cx), P(cy), P(r * 0.26), fill=(255, 214, 90))
    pts = []
    for k in range(16):
        a = rot + k * math.pi / 8
        rr = (r, r * 0.22, r * 0.5, r * 0.22)[k % 4]
        pts.append((cx + math.cos(a) * rr, cy + math.sin(a) * rr))
    d.polygon(Q(pts), fill=(255, 226, 80))
    circle(d, P(cx), P(cy), P(r * 0.22), fill=(255, 255, 255))


def dino_close(t):
    """Close up of the pterodactyl's head and neck in flight: it looks at you and winks."""
    img = dino_sky(t * 6, W)                                              # clouds rushing past: it is flying
    d = ImageDraw.Draw(img)
    for k in range(8):                                                     # wind streaks
        y = 8 + rnd(k + 2100) * 64
        x = (rnd(k + 2101) * 200 - t * 220) % 200 - 20
        d.line((P(x), P(y), P(x + 18), P(y)), fill=(235, 245, 255), width=P(0.5))
    br, dk, lt = (196, 114, 62), (128, 66, 36), (226, 150, 90)
    flap = math.sin(t * 7)
    d.polygon(Q([(30, 80), (70, 52), (100, 56 + flap * 6), (160, 64 + flap * 14), (160, 80)]), fill=dk)   # the near wing beating below
    line(d, Q([(56, 60), (70, 52), (100, 56 + flap * 6), (160, 64 + flap * 14)]), lt, P(1.6))   # its leading bone
    for k in range(3):
        d.line(Q([(84 + k * 22, 54 + flap * 4), (74 + k * 24, 80)]), fill=(110, 56, 30), width=P(0.5))
    d.polygon(Q([(-6, 80), (34, 80), (66, 52), (54, 44)]), fill=br)        # neck
    d.line(Q([(8, 80), (56, 46)]), fill=lt, width=P(1.2))
    d.polygon(Q([(56, 38), (36, 14), (30, 16), (52, 44)]), fill=(205, 60, 40))   # crest
    d.line(Q([(54, 36), (36, 16)]), fill=(240, 120, 70), width=P(0.8))
    head = [(50, 44), (58, 35), (72, 32), (90, 35), (150, 45), (152, 47), (96, 50), (80, 54), (64, 55), (54, 51)]
    d.polygon(Q(head), fill=br)
    d.polygon(Q([(62, 37), (74, 34), (92, 37), (140, 45), (92, 40), (72, 38)]), fill=lt)   # light on the top
    d.line(Q([(86, 48), (148, 46)]), fill=dk, width=P(0.8))                # the beak's line
    circle(d, P(102), P(42), P(0.9), fill=dk)                              # nostril
    ex, ey = 72, 42                                                        # the eye, looking at you
    d.ellipse((P(ex - 6), P(ey - 5), P(ex + 6), P(ey + 5)), fill=(60, 30, 15))
    for r in range(5, 1, -1):
        circle(d, P(ex), P(ey), P(r), fill=mix((250, 210, 60), (215, 110, 20), (r - 1) / 4))
    circle(d, P(ex), P(ey), P(1.8), fill=(8, 6, 4))
    circle(d, P(ex - 1.4), P(ey - 1.4), P(0.8), fill=(255, 255, 250))
    # the wink: a quick close, the eye held shut in a smiling crease while a star twinkles, then it opens
    if t < 3.42 or t > 4.04:
        wink = 0.0
    elif t < 3.50:
        wink = ease(phase(t, 3.42, 3.50))
    elif t < 3.95:
        wink = 1.0
    else:
        wink = 1 - ease(phase(t, 3.95, 4.04))
    if 0 < wink < 1:                                                       # the lid coming down (or going up)
        side = ey - 5.5 + 7 * wink
        mid = side + 1.5 * wink
        d.polygon(Q([(ex - 7, ey - 6.5), (ex + 7, ey - 6.5), (ex + 7, side), (ex, mid), (ex - 7, side)]), fill=br)
        d.line(Q([(ex - 6.5, side), (ex, mid), (ex + 6.5, side)]), fill=dk, width=P(0.9))
    elif wink >= 1:                                                        # shut: a crease bowed up, the cheek pushed up
        d.ellipse((P(ex - 7), P(ey - 6.5), P(ex + 7), P(ey + 6.5)), fill=br)
        line(d, Q([(ex - 6, ey + 3), (ex - 3, ey + 0.3), (ex, ey - 0.5), (ex + 3, ey + 0.3), (ex + 6, ey + 3)]), (60, 30, 15), P(2.0))
        line(d, Q([(ex + 5.5, ey + 2.5), (ex + 9, ey + 1)]), (60, 30, 15), P(1.2))   # a lash at the outer corner
    bd = 1.0 * wink                                                        # the brow comes down with it
    d.arc((P(ex - 8), P(ey - 9 + bd), P(ex + 8), P(ey + 3 + bd)), 200, 340, fill=dk, width=P(1.2))   # brow
    if 3.50 < t < 4.15:                                                    # the star, at the corner of the winking eye
        pop = phase(t, 3.50, 3.60)
        pop = 1 + 2.7 * (pop - 1) ** 3 + 1.7 * (pop - 1) ** 2              # it pops in with a little overshoot
        fade = 1 - ease(phase(t, 3.95, 4.15))
        tw = 1 + 0.15 * math.sin(t * 40)                                   # it twinkles
        star(d, ex + 12, ey - 14, 10 * pop * fade * tw, (t - 3.5) * 2.5)
        if t > 3.62:                                                       # and a smaller one after it
            star(d, ex + 22, ey - 6, 4.5 * clamp(phase(t, 3.62, 3.70)) * fade * (2 - tw), -(t - 3.5) * 3)
    return img


def dinos(t):
    if t < 1.75:                                                           # raptors, the ground shakes, the T-rex (a bit faster)
        return dino_ground(t * 2.2 / 1.75)
    if t < 2.6:                                                            # the camera tilts up to the sky, a pterodactyl passes
        u = 2.2 + (t - 1.75) * 1.05 / 0.85
        pan = ease(phase(u, 2.2, 2.7))
        img = dino_sky(u)
        img.paste(dino_ground(u), (0, int(pan * H)))
        if u > 2.65:
            ptero(ImageDraw.Draw(img), lerp(-30, 190, phase(u, 2.65, 3.25)), 34 - 6 * math.sin(phase(u, 2.65, 3.25) * 3), 1.4, u * 14)
        return img
    if t < 3.6:                                                            # close up: it looks at you and winks (1 s, the wink held)
        return dino_close(3.25 + (t - 2.6) * 0.95)
    top = dino_top(t - 0.3)                                                # the camera rises above it: it turns, then the dive on the wing
    if t < 3.8:
        k = phase(t, 3.6, 3.8)
        close = dino_close(4.2 + (t - 3.6)).filter(ImageFilter.GaussianBlur(P(3 * k)))
        return Image.blend(close, top, ease(k))
    return top


SCENES += [('23-dinosaurs', dinos, 5.3)]


# ---------------------------------------------------------------- 24 the boss and his cat (zooms)
def zoom(img, cx, cy, z):
    """The part of img around (cx, cy) screen px, z times closer, back at full size."""
    w, h = W / z, H / z
    x0 = clamp(P(cx) - w / 2, 0, W - w)
    y0 = clamp(P(cy) - h / 2, 0, H - h)
    return img.crop((int(x0), int(y0), int(x0 + w), int(y0 + h))).resize((W, H), Image.LANCZOS)


def boss_wide(t):
    img = vgrad([(0, (40, 26, 16)), (1, (14, 9, 6))])
    d = ImageDraw.Draw(img)
    for k in range(9):                                                     # wood panels
        d.line((P(k * 18 + 4), 0, P(k * 18 + 4), H), fill=(26, 16, 10), width=P(0.8))
    d.rectangle((P(112), P(4), P(156), P(40)), fill=(205, 185, 140))       # window with blinds
    for k in range(9):
        d.rectangle((P(112), P(5 + k * 4), P(156), P(7 + k * 4)), fill=(60, 45, 30))
    sh = Image.new('L', (W, H), 0)
    sd = ImageDraw.Draw(sh)
    for k in range(5):
        sd.polygon(Q([(112, 6 + k * 7), (112, 9 + k * 7), (40, 46 + k * 7), (40, 41 + k * 7)]), fill=40)
    img.paste((255, 220, 160), (0, 0, W, H), sh.filter(ImageFilter.GaussianBlur(P(1.5))))
    lm = Image.new('L', (W, H), 0)
    circle(ImageDraw.Draw(lm), P(12), P(32), P(14), fill=150)
    img.paste((255, 170, 80), (0, 0, W, H), lm.filter(ImageFilter.GaussianBlur(P(8))))
    d = ImageDraw.Draw(img)
    skin, skd = (198, 146, 112), (120, 80, 60)
    suit = (18, 17, 22)
    # the boss: black suit, white shirt, bow tie, a red rose
    d.polygon(Q([(26, 80), (100, 80), (94, 47), (62, 40), (32, 47)]), fill=suit)
    d.rectangle((P(57), P(34), P(67), P(44)), fill=skd)
    d.polygon(Q([(55, 43), (69, 43), (62, 63)]), fill=(232, 230, 225))
    d.line(Q([(54, 43), (61, 62)]), fill=(40, 40, 48), width=P(1.2))       # lapels
    d.line(Q([(70, 43), (63, 62)]), fill=(40, 40, 48), width=P(1.2))
    d.polygon(Q([(58, 44), (62, 46), (66, 44), (66, 49), (62, 47), (58, 49)]), fill=(8, 8, 10))   # bow tie
    circle(d, P(79), P(51), P(2.6), fill=(170, 10, 25))
    circle(d, P(79), P(51), P(1.2), fill=(230, 40, 60))
    d.line(Q([(79, 53), (78, 58)]), fill=(30, 90, 40), width=P(0.6))
    d.ellipse((P(51), P(13), P(73), P(39)), fill=skin)                    # head
    d.polygon(Q([(50, 22), (52, 12), (62, 9), (72, 12), (74, 22), (70, 16), (62, 14), (54, 16)]), fill=(55, 55, 60))   # slicked hair
    d.rectangle((P(52), P(21), P(72), P(27)), fill=(110, 70, 52))         # the shadow over his eyes
    for e in (-1, 1):
        circle(d, P(62 + e * 4.5), P(24.5), P(0.6), fill=(230, 200, 170))
        d.line(Q([(62 + e * 2, 21.5), (62 + e * 7, 22)]), fill=(40, 30, 28), width=P(0.9))
    d.line(Q([(58.5, 33), (65.5, 33.5)]), fill=(90, 50, 40), width=P(0.8))   # a hard mouth
    d.arc((P(53), P(26), P(71), P(40)), 30, 150, fill=skd, width=P(0.6))
    # the white cat on his lap
    cat, cd2 = (238, 236, 240), (190, 188, 200)
    for k in range(10):                                                    # fluffy body
        circle(d, P(72 + k * 3.2), P(64 + math.sin(k) * 1.2), P(5.5), fill=cat)
    circle(d, P(102), P(56), P(7.5), fill=cat)
    for e in (-1, 1):
        d.polygon(Q([(102 + e * 2, 50), (102 + e * 7, 46), (102 + e * 6.5, 53)]), fill=cat)
        d.polygon(Q([(102 + e * 3, 50.5), (102 + e * 6, 48), (102 + e * 5.6, 52)]), fill=(240, 170, 180))
        d.line(Q([(102 + e * 2, 56), (102 + e * 4.5, 55.6)]), fill=(80, 90, 60), width=P(0.7))   # eyes closed, pleased
    d.polygon(Q([(101, 58.5), (103, 58.5), (102, 59.6)]), fill=(240, 150, 160))
    hx = 84 + math.sin(t * 3.2) * 7                                        # his hand strokes the cat
    d.line(Q([(92, 60), (hx - 4, 58)]), fill=suit, width=P(5))
    d.rectangle((P(hx - 5), P(55.5), P(hx - 3), P(60)), fill=(232, 230, 225))
    d.ellipse((P(hx - 3.5), P(55), P(hx + 4), P(60)), fill=skin)
    circle(d, P(hx), P(59.6), P(0.8), fill=(230, 190, 60))                 # gold ring
    d.rectangle((0, P(70), W, H), fill=(52, 26, 16))                      # the desk
    d.line((0, P(70), W, P(70)), fill=(110, 60, 35), width=P(0.8))
    return img


def cat_face(t):
    img = vgrad([(0, (30, 20, 14)), (1, (10, 7, 5))])
    d = ImageDraw.Draw(img)
    cat, sh = (240, 238, 242), (200, 198, 210)
    for e in (-1, 1):                                                      # ears
        d.polygon(Q([(80 + e * 10, 22), (80 + e * 30, 2), (80 + e * 31, 30)]), fill=cat)
        d.polygon(Q([(80 + e * 14, 21), (80 + e * 28, 7), (80 + e * 28.5, 26)]), fill=(240, 175, 185))
    for k in range(16):                                                    # fluffy cheeks
        a = math.pi * (0.1 + 0.8 * k / 15)
        circle(d, P(80 + math.cos(a) * 34), P(46 + math.sin(a) * 26), P(9), fill=sh if k % 3 == 0 else cat)
    d.ellipse((P(46), P(14), P(114), P(76)), fill=cat)
    lid = 0.42 + 0.06 * math.sin(t * 1.5)                                  # half-closed: you can't tell what it thinks
    for e in (-1, 1):
        ex, ey = 80 + e * 15, 40
        d.polygon(ell(ex, ey, 9, 5.5, e * -0.15), fill=(25, 20, 10))
        d.polygon(ell(ex, ey, 8.2, 4.8, e * -0.15), fill=(150, 200, 60))
        d.polygon(ell(ex, ey, 1.1, 4.6), fill=(10, 10, 8))
        d.rectangle((P(ex - 10), P(ey - 7), P(ex + 10), P(ey - 7 + 12 * lid)), fill=cat)
        d.line(Q([(ex - 9, ey - 7 + 12 * lid), (ex + 9, ey - 7 + 12 * lid + e * -0.8)]), fill=(70, 60, 50), width=P(0.8))
    d.polygon(Q([(77, 52), (83, 52), (80, 55.5)]), fill=(240, 150, 165))
    d.line(Q([(80, 55.5), (80, 58), (77, 60)]), fill=(120, 100, 100), width=P(0.6))
    d.line(Q([(80, 58), (83, 60)]), fill=(120, 100, 100), width=P(0.6))
    for e in (-1, 1):
        for k in range(3):
            d.line(Q([(80 + e * 8, 56 + k * 1.6), (80 + e * 34, 52 + k * 4)]), fill=(250, 250, 250), width=P(0.4))
    return img


def cat_eye(t):
    img = Image.new('RGB', (W, H), (232, 230, 236))
    d = ImageDraw.Draw(img)
    for k in range(120):                                                   # fur
        x, y = rnd(k + 1100) * 160, rnd(k + 1101) * 80
        d.line((P(x), P(y), P(x + 3), P(y + 1.5)), fill=(205, 203, 215), width=P(0.4))
    cx, cy = 80, 42
    d.polygon(ell(cx, cy, 72, 34), fill=(30, 24, 14))
    for r in range(33, 4, -1):                                             # iris: green outside, gold inside
        d.polygon(ell(cx, cy, r * 2.05, r), fill=mix((230, 200, 60), (90, 170, 50), (r - 5) / 28))
    for k in range(40):
        a = k * math.pi / 20
        d.line((P(cx + math.cos(a) * 14), P(cy + math.sin(a) * 7), P(cx + math.cos(a) * 64), P(cy + math.sin(a) * 31)), fill=(120, 160, 40), width=P(0.4))
    d.polygon(ell(cx, cy, 7, 31), fill=(6, 6, 5))                          # pupil
    # the reflection: a window, and the name you can read in it
    a = phase(t, 4.05, 4.5)
    rm = Image.new('L', (W, H), 0)
    ImageDraw.Draw(rm).rounded_rectangle((P(36), P(14), P(124), P(34)), radius=P(6), fill=int(70 * a))
    img.paste((255, 255, 255), (0, 0, W, H), rm.filter(ImageFilter.GaussianBlur(P(1))))
    if a > 0:
        f = fit('round', 'QuasiOS', P(78), P(15))
        txt = 'QuasiOS'
        total = f.getlength(txt)
        x = P(80) - total / 2
        for i, ch in enumerate(txt):                                       # letters on a curve, like on the eye
            adv = f.getlength(ch)
            m = text_mask(ch, f)
            u = (x + adv / 2 - P(80)) / (total / 2)
            m = m.rotate(-u * 9, expand=True, resample=Image.BICUBIC)
            yy = P(24) + (u * u) * P(4) - m.height / 2
            glow(img, m, x, yy, (255, 255, 255), P(1.5), 0.8 * a)
            paste(img, (255, 255, 255), m, x, yy, 0.95 * a)
            x += adv
    circle(ImageDraw.Draw(img), P(116), P(44), P(2.5), fill=(255, 255, 255))
    d = ImageDraw.Draw(img)
    d.polygon(Q([(0, 0), (160, 0), (160, 11)] + [(152 - k * 8, 9.5 - math.sin(k / 18 * math.pi) * 3) for k in range(19)] + [(0, 11)]), fill=(232, 230, 236))   # upper lid, a little lowered
    return img


def boss_cat(t):
    if t < 2.4:                                                            # the boss strokes the cat, the camera closes in
        z = 1 + 2.2 * ease(phase(t, 1.5, 2.4))
        return zoom(boss_wide(t), lerp(80, 102, ease(phase(t, 1.5, 2.4))), lerp(40, 56, ease(phase(t, 1.5, 2.4))), z)
    if t < 2.6:
        return Image.blend(zoom(boss_wide(t), 102, 56, 3.2), cat_face(t), phase(t, 2.4, 2.6))
    if t < 3.8:                                                            # its face, then into one eye
        z = 1 + 3 * ease(phase(t, 3.3, 3.8))
        return zoom(cat_face(t), lerp(80, 95, ease(phase(t, 3.3, 3.8))), 40, z)
    if t < 4.0:
        return Image.blend(zoom(cat_face(t), 95, 40, 4), cat_eye(t), phase(t, 3.8, 4.0))
    return cat_eye(t)


SCENES += [('24-boss-and-cat', boss_cat)]


# ---------------------------------------------------------------- 25 the cossack in the snow (cuts)
def snowfall(img, t, n, wind=-8.0, fast=1.0, big=1.0):
    d = ImageDraw.Draw(img)
    for k in range(int(n)):
        sp = (14 + rnd(k + 1200) * 14) * fast
        x = (rnd(k + 1201) * 190 + t * wind * fast * (0.6 + rnd(k + 1202))) % 190 - 15
        y = (rnd(k + 1203) * 90 + t * sp) % 90 - 5
        x += math.sin(t * 2 + k) * 1.2
        r = (0.35 + rnd(k + 1204) * 0.8) * big
        circle(d, P(x), P(y), P(r), fill=(250, 252, 255))


def steppe(t, bright=0.0):
    img = vgrad([(0, mix((150, 156, 170), (225, 228, 236), bright)), (0.58, mix((205, 208, 216), (240, 242, 247), bright)),
                 (0.6, (236, 239, 245)), (1, (214, 220, 232))])
    d = ImageDraw.Draw(img)
    for k in range(6):                                                     # low hills far away, half lost in the snow
        x = k * 34 - 10
        d.ellipse((P(x), P(44), P(x + 50), P(56)), fill=mix((200, 204, 214), (232, 235, 242), bright))
    d.rectangle((0, P(48), W, H), fill=(236, 239, 245))
    for k in range(18):
        x = rnd(k + 1300) * 160
        d.line((P(x), P(52 + rnd(k + 1301) * 26), P(x + 6 + rnd(k + 1302) * 8), P(52 + rnd(k + 1301) * 26)), fill=(215, 222, 234), width=P(0.5))
    return img


def horse(d, x, y, s, step, col, dk):
    """A galloping horse facing right, hooves at y."""
    for k, off in enumerate((0.0, 0.1, 0.5, 0.6)):                         # legs
        u = (step + off) * math.pi * 2
        front = k >= 2
        ax = x + (9 if front else -10) * s
        reach = math.sin(u) * 7 * s
        lift = max(0, math.cos(u)) * 6 * s
        kx, ky = ax + reach * 0.5 + (2 if front else -2) * s, y - 9 * s - lift * 0.5
        line(d, Q([(ax, y - 16 * s), (kx, ky), (ax + reach, y - lift)]), dk if k in (0, 2) else col, P(2.2 * s))
        circle(d, P(ax + reach), P(y - lift), P(1.4 * s), fill=(30, 25, 20))
    d.polygon(Q([(x - 13 * s, y - 22 * s), (x - 26 * s, y - 15 * s + math.sin(step * 7) * 2 * s), (x - 22 * s, y - 24 * s)]), fill=dk)   # tail
    d.polygon(ell(x, y - 21 * s, 14 * s, 6.5 * s), fill=col)               # body
    d.polygon(Q([(x + 8 * s, y - 25 * s), (x + 17 * s, y - 35 * s), (x + 22 * s, y - 33 * s), (x + 14 * s, y - 18 * s)]), fill=col)   # neck
    d.polygon(Q([(x + 16 * s, y - 36 * s), (x + 23 * s, y - 35.5 * s), (x + 28 * s, y - 29 * s), (x + 25.5 * s, y - 27 * s), (x + 18 * s, y - 31 * s)]), fill=col)   # head
    d.polygon(Q([(x + 9 * s, y - 26 * s), (x + 17 * s, y - 37 * s), (x + 15 * s, y - 33 * s), (x + 8 * s, y - 23 * s)]), fill=dk)   # mane
    d.polygon(Q([(x + 18 * s, y - 36 * s), (x + 19 * s, y - 39 * s), (x + 20.5 * s, y - 36 * s)]), fill=col)   # ear
    circle(d, P(x + 22 * s), P(y - 33.5 * s), P(0.6 * s), fill=(10, 10, 10))


def cossack_small(d, x, y, s):
    """The rider on the horse (y = the horse's back)."""
    coat, red = (35, 32, 58), (170, 25, 30)
    d.line(Q([(x, y), (x + 2 * s, y + 7 * s)]), fill=(20, 20, 25), width=P(2 * s))   # leg and boot
    d.polygon(Q([(x - 4 * s, y + 1 * s), (x + 4 * s, y + 1 * s), (x + 3 * s, y - 11 * s), (x - 3 * s, y - 11 * s)]), fill=coat)
    d.line(Q([(x + 2 * s, y - 9 * s), (x + 9 * s, y - 4 * s)]), fill=coat, width=P(1.6 * s))   # arm, reins
    circle(d, P(x + 0.5 * s), P(y - 13.5 * s), P(2.4 * s), fill=(225, 180, 150))
    d.rectangle((P(x - 2.8 * s), P(y - 20 * s), P(x + 3.2 * s), P(y - 14.5 * s)), fill=(20, 18, 18))   # papakha
    d.rectangle((P(x - 2.8 * s), P(y - 20 * s), P(x + 3.2 * s), P(y - 19 * s)), fill=red)
    d.line(Q([(x + 1 * s, y - 12.6 * s), (x + 4 * s, y - 12 * s)]), fill=(10, 10, 10), width=P(0.8 * s))   # moustache
    d.polygon(Q([(x - 3 * s, y - 2 * s), (x - 9 * s, y + 1 * s + math.sin(y) * s), (x - 3 * s, y + 2 * s)]), fill=red)   # coat tail in the wind


def cossack_close(t):
    img = vgrad([(0, (190, 196, 210)), (1, (228, 232, 240))])
    d = ImageDraw.Draw(img)
    coat, red, skin = (35, 32, 58), (170, 25, 30), (228, 182, 150)
    d.polygon(Q([(16, 80), (112, 80), (96, 46), (66, 40), (34, 46)]), fill=coat)   # shoulders
    for side in (-1, 1):                                                   # gazyri: the cartridge loops on the chest
        for k in range(5):
            gx = 66 + side * (11 + k * 3.2)
            d.rectangle((P(gx - 1), P(52 + k * 0.6), P(gx + 1), P(60 + k * 0.6)), fill=(230, 225, 210))
            circle(d, P(gx), P(51.5 + k * 0.6), P(0.9), fill=(200, 160, 60))
    d.rectangle((P(60), P(38), P(72), P(46)), fill=(200, 150, 120))        # neck
    d.ellipse((P(51), P(14), P(81), P(46)), fill=skin)                    # face
    for e in (-1, 1):
        circle(d, P(66 + e * 9), P(35), P(3.2), fill=(240, 150, 140))       # cheeks red with cold
    d.rectangle((P(55), P(-2), P(77), P(2)), fill=red)                    # the papakha: a tall drum of black fur, red top
    d.rounded_rectangle((P(49), P(1), P(83), P(18)), radius=P(3), fill=(22, 20, 22))
    for k in range(90):
        fx, fy = 50.5 + rnd(k + 1400) * 31, 2.5 + rnd(k + 1401) * 14
        circle(d, P(fx), P(fy), P(1.1 + rnd(k + 1402) * 0.8), fill=mix((8, 8, 10), (60, 56, 58), rnd(k + 1403)))
    d.line(Q([(49.5, 17.5), (82.5, 17.5)]), fill=(8, 8, 10), width=P(1))
    for e in (-1, 1):
        d.polygon(Q([(66 + e * 3, 24), (66 + e * 11, 22), (66 + e * 11, 24.5), (66 + e * 3, 26)]), fill=(15, 12, 12))   # heavy brows
        circle(d, P(66 + e * 6.5), P(28), P(1.2), fill=(30, 25, 25))
    d.polygon(Q([(66, 27), (64, 35), (68, 35)]), fill=(205, 150, 120))    # nose
    for e in (-1, 1):                                                      # the big black moustache, curled up
        pts = [(66, 36), (66 + e * 6, 35), (66 + e * 13, 37), (66 + e * 19, 33), (66 + e * 21, 29), (66 + e * 19.5, 33.5), (66 + e * 13, 40.5), (66 + e * 5, 39.5), (66, 38.5)]
        d.polygon(Q(pts), fill=(12, 10, 10))
    # the sabre comes out and up
    u = ease(phase(t, 2.85, 3.25))
    hx, hy = lerp(88, 106, u), lerp(76, 54, u)
    ang = lerp(1.9, -0.95, u)
    L = 58
    blade = []
    for k in range(11):
        v = k / 10
        bx = hx + math.cos(ang) * L * v + math.cos(ang + math.pi / 2) * math.sin(v * math.pi) * 2.5
        by = hy + math.sin(ang) * L * v + math.sin(ang + math.pi / 2) * math.sin(v * math.pi) * 2.5
        blade.append((bx, by))
    line(d, Q(blade), (150, 160, 175), P(2.6))
    line(d, Q(blade), (235, 240, 250), P(1.4))
    gx, gy = hx - math.cos(ang) * 8, hy - math.sin(ang) * 8
    line(d, Q([(hx, hy), (gx, gy)]), (60, 35, 20), P(2.4))                # grip (a shashka has no guard)
    d.line(Q([(96, 80), (hx, hy)]), fill=coat, width=P(6))                # arm
    circle(d, P(hx), P(hy), P(3), fill=skin)                               # fist
    tip = blade[-1]
    if t > 3.25:                                                           # the glint on the tip
        g = phase(t, 3.25, 3.5)
        r = 2 + 10 * g
        gm = Image.new('L', (W, H), 0)
        gd = ImageDraw.Draw(gm)
        gd.polygon(Q([(tip[0], tip[1] - r), (tip[0] + r * 0.12, tip[1] - r * 0.12), (tip[0] + r, tip[1]), (tip[0] + r * 0.12, tip[1] + r * 0.12),
                      (tip[0], tip[1] + r), (tip[0] - r * 0.12, tip[1] + r * 0.12), (tip[0] - r, tip[1]), (tip[0] - r * 0.12, tip[1] - r * 0.12)]), fill=255)
        glow(img, gm, 0, 0, (255, 255, 255), P(3), 1.5)
        paste(img, (255, 255, 255), gm, 0, 0)
    return img, tip


def cossack(t):
    if t < 1.2:                                                            # the steppe, snow ever thicker, a dot running
        img = steppe(t)
        d = ImageDraw.Draw(img)
        x = lerp(18, 130, t / 1.2)
        d.ellipse((P(x - 1.6), P(48.2), P(x + 1.6), P(50.4)), fill=(40, 30, 35))
        d.ellipse((P(x - 6), P(49.3), P(x - 1.5), P(50.6)), fill=(250, 252, 255))
        snowfall(img, t, 25 + 110 * phase(t, 0, 1.2))
        return img
    if t < 2.0:                                                            # the cossack at a gallop
        img = steppe(t)
        d = ImageDraw.Draw(img)
        x = lerp(30, 110, phase(t, 1.2, 2.0))
        horse(d, x, 70, 1.25, t * 3.4, (95, 60, 40), (50, 32, 22))
        cossack_small(d, x - 1, 70 - 27 * 1.25, 1.25)
        for k in range(10):                                                # snow thrown up by the hooves
            a = (t * 3 + rnd(k + 1500)) % 1.0
            circle(d, P(x - 10 - a * 30), P(70 - a * 8 + a * a * 10), P(0.6 + a * 1.2), fill=(250, 252, 255))
        snowfall(img, t, 130, wind=-30)
        return img
    if t < 2.6:                                                            # the hooves, close
        img = vgrad([(0, (210, 215, 226)), (0.65, (226, 230, 238)), (0.66, (238, 241, 247)), (1, (220, 226, 236))])
        d = ImageDraw.Draw(img)
        for k in range(16):                                                # the snowy ground streaming by
            x = (rnd(k + 1600) * 200 - t * 260) % 200 - 20
            d.line((P(x), P(56 + rnd(k + 1601) * 22), P(x + 14), P(56 + rnd(k + 1601) * 22)), fill=(205, 212, 226), width=P(0.8))
        step = t * 3.4
        for k, off in enumerate((0.0, 0.12, 0.5, 0.62)):
            u = (step + off) * math.pi * 2
            ax = 34 + k * 30
            reach = math.sin(u) * 16
            lift = max(0, math.cos(u)) * 16
            col = (95, 60, 40) if k % 2 else (70, 44, 30)
            line(d, Q([(ax, -5), (ax + reach * 0.4, 30), (ax + reach, 68 - lift)]), col, P(7))
            d.polygon(Q([(ax + reach - 5, 64 - lift), (ax + reach + 5, 64 - lift), (ax + reach + 6, 71 - lift), (ax + reach - 6, 71 - lift)]), fill=(28, 24, 20))
            if lift < 2:                                                   # the hoof hits the snow: a spray
                for j in range(7):
                    sx = ax + reach - 4 - rnd(j + k * 11 + int(t * 20)) * 14
                    sy = 70 - rnd(j + k * 13 + int(t * 20)) * 10
                    circle(d, P(sx), P(sy), P(0.8 + rnd(j + k) * 1.5), fill=(252, 253, 255))
        snowfall(img, t, 90, wind=-90, fast=1.4, big=1.8)
        return img
    if t < 4.0:                                                            # the face, the sabre, the glint
        img, tip = cossack_close(t)
        snowfall(img, t, 70, wind=-12, big=1.6)
        b = phase(t, 3.5, 3.95)
        if b > 0:                                                          # blinding: all white
            wm = Image.new('L', (W, H), 0)
            circle(ImageDraw.Draw(wm), P(tip[0]), P(tip[1]), P(10 + 190 * b * b), fill=255)
            img.paste((255, 255, 255), (0, 0, W, H), wm.filter(ImageFilter.GaussianBlur(P(6))))
            img = Image.blend(img, Image.new('RGB', img.size, (255, 255, 255)), b * b)
        return img
    img = steppe(t, bright=0.6)                                            # out of the white: the name
    title(img, WORD, 'black', P(80), P(34), P(146), P(26), [(0, (255, 255, 255)), (0.45, (180, 215, 255)), (1, (80, 120, 190))],
          outline=(20, 30, 70), ow=1.0, glowc=(170, 210, 255), gr=P(3), gs=0.8)
    sh = phase(t, 4.4, 4.9)                                                # a shine runs over the letters
    if 0 < sh < 1:
        band = Image.new('L', (W, H), 0)
        bx = lerp(-20, 180, sh)
        ImageDraw.Draw(band).polygon(Q([(bx, 18), (bx + 6, 18), (bx - 2, 50), (bx - 8, 50)]), fill=150)
        img.paste((255, 255, 255), (0, 0, W, H), band.filter(ImageFilter.GaussianBlur(P(1))))
    snowfall(img, t, 120, wind=-10)
    return Image.blend(img, Image.new('RGB', img.size, (255, 255, 255)), 1 - phase(t, 4.0, 4.45))


SCENES += [('25-cossack', cossack)]


# ---------------------------------------------------------------- 26 warriors of the savanna (pan, zoom)
def hide_shield(d, cx, cy, rx, ry, seed):
    """An oval shield of spotted cowhide, with its stick."""
    d.polygon(ell(cx, cy, rx + 0.5, ry + 0.5), fill=(50, 30, 20))
    d.polygon(ell(cx, cy, rx, ry), fill=(236, 226, 206))
    for k in range(7):                                                     # patches
        a, r = rnd(seed * 17 + k) * 2 * math.pi, rnd(seed * 17 + k + 50) * 0.65
        px, py = cx + math.cos(a) * rx * r, cy + math.sin(a) * ry * r
        d.polygon(ell(px, py, rx * (0.18 + rnd(seed + k + 9) * 0.2), ry * (0.12 + rnd(seed + k + 7) * 0.14), rnd(k) * 3),
                  fill=(80, 45, 28) if k % 3 else (30, 22, 18))
    d.line(Q([(cx, cy - ry * 1.25), (cx, cy + ry * 1.2)]), fill=(110, 70, 35), width=P(max(0.5, rx * 0.12)))


def warrior(img, d, x, y, s, raise_, seed, special=False):
    skin = mix((80, 48, 32), (110, 70, 46), rnd(seed + 3))
    cloth = (175, 30, 30) if seed % 3 else (200, 70, 30)
    up = raise_ * 9 * s
    line(d, Q([(x - 1, y - 16 * s), (x - 2.6 * s, y)]), skin, P(1.8 * s))          # legs
    line(d, Q([(x + 1, y - 16 * s), (x + 2.6 * s, y)]), skin, P(1.8 * s))
    d.polygon(Q([(x - 4.5 * s, y - 28 * s), (x + 4.5 * s, y - 28 * s), (x + 3.5 * s, y - 16 * s), (x - 3.5 * s, y - 16 * s)]), fill=skin)   # torso
    d.polygon(Q([(x - 4 * s, y - 18 * s), (x + 4 * s, y - 18 * s), (x + 5.5 * s, y - 8 * s), (x - 5.5 * s, y - 8 * s)]), fill=cloth)       # wrap
    d.polygon(Q([(x - 4.5 * s, y - 28 * s), (x - 2 * s, y - 28 * s), (x + 4 * s, y - 18 * s), (x + 1.5 * s, y - 18 * s)]), fill=cloth)     # over the shoulder
    for k in range(7):                                                     # beaded collar
        a = math.pi * (0.15 + 0.7 * k / 6)
        circle(d, P(x + math.cos(a) * 2.6 * s), P(y - 28.5 * s + math.sin(a) * 1.6 * s), P(0.45 * s),
               fill=[(240, 200, 40), (30, 120, 200), (230, 230, 230), (200, 40, 40)][k % 4])
    d.rectangle((P(x - 0.9 * s), P(y - 30 * s), P(x + 0.9 * s), P(y - 28 * s)), fill=skin)
    circle(d, P(x), P(y - 32 * s), P(2.6 * s), fill=skin)                  # head
    d.line(Q([(x - 2.5 * s, y - 33 * s), (x + 2.5 * s, y - 33 * s)]), fill=(240, 220, 120), width=P(0.6 * s))   # headband
    for k in (-1, 0, 1):                                                   # plumes
        d.line(Q([(x + k * 0.8 * s, y - 34 * s), (x + k * 1.8 * s, y - 38.5 * s)]), fill=(245, 245, 240) if k else (30, 25, 25), width=P(0.7 * s))
    hx, hy = x + 5.5 * s, y - 20 * s - up                                  # spear hand, raised with the others
    d.line(Q([(x + 4 * s, y - 27 * s), (hx, hy)]), fill=skin, width=P(1.4 * s))
    d.line(Q([(hx + 0.5 * s, hy + 16 * s), (hx + 0.5 * s, hy - 26 * s)]), fill=(110, 75, 40), width=P(0.7 * s))
    d.polygon(Q([(hx + 0.5 * s, hy - 32 * s), (hx + 1.8 * s, hy - 27 * s), (hx + 0.5 * s, hy - 25 * s), (hx - 0.8 * s, hy - 27 * s)]), fill=(205, 205, 212))
    hide_shield(d, x - 3 * s, y - 22 * s - up * 0.3, 5 * s, 9 * s, seed)   # shield on the other arm
    if special:
        title(img, 'QuasiOS', 'black', P(x - 3 * s), P(y - 22 * s - up * 0.3), P(8.6 * s), P(3 * s), (180, 50, 25))


def savanna_wide(t):
    w2 = W * 2
    img = vgrad([(0, (255, 200, 100)), (0.52, (245, 140, 60)), (0.53, (205, 150, 80)), (1, (150, 100, 50))], w2, H)
    sm = Image.new('L', (w2, H), 0)
    circle(ImageDraw.Draw(sm), P(236), P(30), P(16), fill=255)
    glow(img, sm, 0, 0, (255, 230, 150), P(10), 0.8)
    paste(img, (255, 240, 190), sm, 0, 0)
    d = ImageDraw.Draw(img)
    for ax, sc in ((40, 1.0), (150, 0.7), (290, 1.1)):                     # acacias
        d.line(Q([(ax, 44), (ax + 1, 30 * sc + 14)]), fill=(60, 35, 25), width=P(1.5 * sc))
        d.polygon(ell(ax + 1, 28 * sc + 14 - 2, 16 * sc, 3.2 * sc), fill=(60, 40, 25))
    raise_ = ease(phase(t, 1.9, 2.15))
    rows = [(12, 56, 0.6, 26), (10, 66, 0.8, 30), (8, 79, 1.05, 40)]       # back to front
    for r, (n, y, s, gap) in enumerate(rows):
        for k in range(n):
            x = 12 + k * gap + (r % 2) * 10 + rnd(r * 40 + k) * 6
            special = r == 2 and k == 6
            warrior(img, d, x, y + rnd(r * 40 + k + 5) * 2, s, raise_ * (0.9 + 0.2 * rnd(k)), r * 40 + k, special)
    dm = Image.new('L', (w2, H), 0)                                        # dust at their feet
    dd = ImageDraw.Draw(dm)
    for k in range(30):
        x = rnd(k + 1700) * 320 + math.sin(t + k) * 4
        dd.ellipse((P(x - 8), P(74 + rnd(k + 1701) * 6), P(x + 8), P(82)), fill=int(60 + 60 * phase(t, 2.1, 2.4)))
    img.paste((230, 190, 130), (0, 0, w2, H), dm.filter(ImageFilter.GaussianBlur(P(3))))
    return img


def shield_close(t, bg):
    img = bg.filter(ImageFilter.GaussianBlur(P(2.5)))
    d = ImageDraw.Draw(img)
    d.line(Q([(122, 84), (132, -4)]), fill=(110, 75, 40), width=P(2.4))   # the spear beside it
    d.polygon(Q([(131, -6), (137, 6), (133, 14), (128, 7)]), fill=(215, 215, 222))
    cx, cy, rx, ry = 76, 42, 34, 50
    d.polygon(ell(cx, cy, rx + 1.5, ry + 1.5), fill=(50, 30, 20))
    d.polygon(ell(cx, cy, rx, ry), fill=(238, 228, 208))
    for k in range(9):                                                     # big patches of the hide
        a, r = rnd(k + 1800) * 2 * math.pi, 0.35 + rnd(k + 1801) * 0.5
        d.polygon(ell(cx + math.cos(a) * rx * r, cy + math.sin(a) * ry * r, 6 + rnd(k + 1802) * 7, 5 + rnd(k + 1803) * 6, rnd(k + 1804) * 3),
                  fill=(84, 48, 28) if k % 3 else (32, 24, 20))
    for k in range(14):                                                    # the laced strip down the middle
        d.rectangle((P(cx - 2.5), P(cy - 44 + k * 6.4), P(cx + 2.5), P(cy - 41 + k * 6.4)), fill=(60, 36, 22))
    d.line(Q([(cx, -4), (cx, 84)]), fill=(120, 78, 38), width=P(1.6))
    f = fit('black', 'QuasiOS', P(58), P(17))                              # painted with red ochre
    m = text_mask('QuasiOS', f)
    rough = m.filter(ImageFilter.GaussianBlur(P(0.6))).point(lambda v: 255 if v > 100 else 0)
    x0, y0 = P(cx) - m.width // 2, P(cy) - m.height // 2
    paste(img, (250, 240, 220), text_mask('QuasiOS', f, P(1.3)), x0 - P(1.3), y0 - P(1.3))
    paste(img, (180, 48, 24), rough, x0, y0)
    sh = phase(t, 3.7, 4.3)                                                # the sun runs over the shield
    if 0 < sh < 1:
        band = Image.new('L', (W, H), 0)
        bx = lerp(30, 130, sh)
        ImageDraw.Draw(band).polygon(Q([(bx, -5), (bx + 8, -5), (bx - 4, 85), (bx - 12, 85)]), fill=110)
        sm = Image.new('L', (W, H), 0)
        ImageDraw.Draw(sm).polygon(ell(cx, cy, rx, ry), fill=255)
        img.paste((255, 240, 200), (0, 0, W, H), ImageChops.multiply(band, sm).filter(ImageFilter.GaussianBlur(P(1.5))))
    return img


def warriors(t):
    wide = savanna_wide(t)
    camx = ease(phase(t, 0, 2.4)) * 160
    view = wide.crop((P(camx), 0, P(camx) + W, H))
    if 2.15 < t < 2.4:                                                     # they stamp: the ground shakes
        view = shake(view, 0, P(1.2) * (1 if int(t * 40) % 2 else -1))
    if t < 2.4:
        return view
    sx, sy = 12 + 6 * 40 + rnd(86) * 6 - 3 * 1.05 - 160, 79 + rnd(85) * 2 - 22 * 1.05 - 0.3 * 9 * 1.05   # the special shield on screen
    if t < 3.2:
        z = 1 + 2.4 * ease(phase(t, 2.4, 3.1))
        zv = zoom(view, lerp(80, sx, ease(phase(t, 2.4, 3.1))), lerp(40, sy, ease(phase(t, 2.4, 3.1))), z)
        if t < 3.0:
            return zv
        return Image.blend(zv, shield_close(t, zoom(view, sx, sy, 3.4)), phase(t, 3.0, 3.2))
    return shield_close(t, zoom(view, sx, sy, 3.4))


SCENES += [('26-warriors', warriors)]


# ---------------------------------------------------------------- 27 the camel in the desert
def camel(d, x, y, s, step, col, dk):
    """A camel walking to the right, feet at y (works for its shadow too)."""
    for k, off in enumerate((0.0, 0.5, 0.25, 0.75)):                       # long legs, a slow pace
        u = (step + off) * math.pi * 2
        front = k >= 2
        ax = x + (8 if front else -8) * s + (1.5 if k % 2 else 0) * s
        reach = math.sin(u) * 4 * s
        lift = max(0, math.cos(u)) * 2.5 * s
        line(d, Q([(ax, y - 22 * s), (ax + reach * 0.4, y - 11 * s - lift * 0.3), (ax + reach, y - lift)]), dk if k % 2 else col, P(2.3 * s))
        circle(d, P(ax + reach * 0.4), P(y - 11 * s - lift * 0.3), P(1.3 * s), fill=dk if k % 2 else col)   # knobbly knees
    d.polygon(ell(x, y - 24.5 * s, 13.5 * s, 6.8 * s), fill=col)          # body
    d.polygon([(P(x - 11 * s), P(y - 26 * s))] + ell(x - 1.5 * s, y - 27 * s, 8.5 * s, 8.5 * s, a0=math.pi * 1.05, a1=math.pi * 1.95)
              + [(P(x + 8 * s), P(y - 26 * s))], fill=col)               # the hump, growing out of the back
    d.polygon(Q([(x + 9 * s, y - 28 * s), (x + 15 * s, y - 25 * s), (x + 19 * s, y - 31 * s), (x + 21 * s, y - 37 * s),
                 (x + 18 * s, y - 38 * s), (x + 15.5 * s, y - 32 * s), (x + 12 * s, y - 21.5 * s)]), fill=col)   # neck
    d.polygon(ell(x + 22.5 * s, y - 37.5 * s, 4 * s, 2 * s, 0.15), fill=col)   # head
    d.polygon(Q([(x + 20 * s, y - 39.5 * s), (x + 20.6 * s, y - 41 * s), (x + 21.4 * s, y - 39.5 * s)]), fill=col)
    d.line(Q([(x - 12 * s, y - 26 * s), (x - 14 * s, y - 20 * s)]), fill=dk, width=P(0.8 * s))   # tail


def sand_close(t):
    img = vgrad([(0, (240, 196, 128)), (1, (212, 160, 96))])
    d = ImageDraw.Draw(img)
    for k in range(22):                                                    # ripples shaped by the wind
        y0 = k * 4 - 4
        pts = [(x, y0 + math.sin(x * 0.11 + k * 0.7) * 1.6 + x * 0.04) for x in range(0, 165, 5)]
        d.line(Q(pts), fill=(250, 214, 150), width=P(0.7))
        d.line(Q([(px, py + 0.9) for px, py in pts]), fill=(196, 146, 86), width=P(0.6))
    return img


def desert(t):
    if t < 1.7:                                                            # the sand, and a camel's long shadow sliding over it
        img = sand_close(t)
        big = Image.new('L', (W, H), 0)
        camel(ImageDraw.Draw(big), lerp(-10, 120, t / 1.7), 78, 1.6, t * 0.9, 255, 255)
        flat = big.transform((W, H), Image.AFFINE, (1, -1.1, P(70), 0, 2.6, -P(126)), resample=Image.BICUBIC)   # long, low sun
        img.paste((150, 100, 60), (0, 0, W, H), flat.filter(ImageFilter.GaussianBlur(P(1.2))).point(lambda v: int(v * 0.75)))
        return img
    img = vgrad([(0, (255, 214, 140)), (0.45, (250, 170, 90)), (0.5, (236, 180, 110)), (1, (214, 160, 96))])
    sm = Image.new('L', (W, H), 0)
    circle(ImageDraw.Draw(sm), P(120), P(30), P(10), fill=255)
    glow(img, sm, 0, 0, (255, 240, 200), P(8), 0.7)
    paste(img, (255, 248, 220), sm, 0, 0)
    d = ImageDraw.Draw(img)
    for k, (base, amp, col) in enumerate([(40, 5, (226, 168, 100)), (48, 6, (232, 178, 108)), (58, 7, (238, 188, 116))]):   # dunes
        pts = [(x, base + math.sin(x * 0.05 + k * 2) * amp) for x in range(-5, 170, 5)]
        d.polygon(Q(pts + [(165, 80), (-5, 80)]), fill=col)
        d.line(Q(pts), fill=mix(col, (255, 230, 180), 0.5), width=P(0.6))
    u = ease(phase(t, 1.7, 4.4))                                           # alone, proud, slowly to the horizon
    cx, cy, cs = lerp(34, 112, u), lerp(76, 42, u), lerp(1.0, 0.28, u)
    for k in range(18):                                                    # its footprints behind it
        v = k / 18 * u
        fx, fy = lerp(34, 112, v), lerp(76, 42, v)
        if v < u - 0.02:
            d.ellipse((P(fx - 1.2 * lerp(1, 0.3, v)), P(fy - 0.4), P(fx + 1.2 * lerp(1, 0.3, v)), P(fy + 0.5)), fill=(190, 135, 80))
    sh = Image.new('L', (W, H), 0)                                         # a short soft shadow at its feet
    ImageDraw.Draw(sh).ellipse((P(cx - 22 * cs), P(cy - 1.6 * cs), P(cx + 10 * cs), P(cy + 1.8 * cs)), fill=120)
    img.paste((170, 115, 65), (0, 0, W, H), sh.filter(ImageFilter.GaussianBlur(P(0.8))))
    d = ImageDraw.Draw(img)
    camel(d, cx, cy, cs, t * 0.9, (150, 95, 50), (110, 68, 36))
    if t > 3.3:                                                            # the name, written into the sand
        f = fit('round', 'QuasiOS', P(110), P(20))
        m = text_mask('QuasiOS', f)
        m = m.resize((m.width, int(m.height * 0.75)))                      # lying on the ground
        rv = phase(t, 3.3, 4.3)
        keep = Image.new('L', m.size, 0)
        keep.paste(255, (0, 0, int(m.width * rv), m.height))
        m = ImageChops.multiply(m, keep)
        x0, y0 = P(80) - m.width // 2, P(66) - m.height // 2
        paste(img, (250, 222, 170), m, x0 - P(0.7), y0 - P(0.7))           # lit edge
        paste(img, (130, 82, 42), m, x0 + P(0.8), y0 + P(0.8))             # shadow inside the groove
        paste(img, (190, 135, 80), m, x0, y0)
    return img


SCENES += [('27-desert-camel', desert)]


# ---------------------------------------------------------------- 29 the banner on black (perspective)
def solve8(A, b):
    n = len(b)
    M = [list(A[i]) + [b[i]] for i in range(n)]
    for c in range(n):
        p = max(range(c, n), key=lambda r: abs(M[r][c]))
        M[c], M[p] = M[p], M[c]
        for r in range(n):
            if r != c:
                f = M[r][c] / M[c][c]
                M[r] = [M[r][j] - f * M[c][j] for j in range(n + 1)]
    return [M[i][n] / M[i][i] for i in range(n)]


def persp_coeffs(dst, src):
    """PIL PERSPECTIVE coefficients mapping output corners dst -> input corners src."""
    A, b = [], []
    for (x, y), (u, v) in zip(dst, src):
        A.append([x, y, 1, 0, 0, 0, -u * x, -u * y]); b.append(u)
        A.append([0, 0, 0, x, y, 1, -v * x, -v * y]); b.append(v)
    return solve8(A, b)


BANNER = None


def banner(t):
    """Green letters only, on black: crooked, going away into the distance, waving a little."""
    global BANNER
    if BANNER is None:
        f = fit('scifi', 'QUASI OS', 2300, 330, 14)
        m = text_mask('QUASI OS', f, 14)                                   # thickened: Michroma is thin for a tiny screen
        bw, bh = m.width + 40, m.height + 40
        fm = Image.new('L', (bw, bh), 0)
        fm.paste(m, (20, 20))
        flat = vgrad([(0, (200, 255, 140)), (0.5, (60, 235, 90)), (1, (10, 150, 60))], bw, bh)
        BANNER = (flat, fm)
    flat, fm = BANNER
    bw, bh = flat.size
    un = ease(phase(t, 0.2, 1.5))                                          # it appears from the near end into the distance
    keep = Image.new('L', (bw, bh), 0)
    keep.paste(255, (0, 0, max(1, int(bw * un)), bh))
    mask = ImageChops.multiply(fm, keep)
    dst = [(P(4), P(38)), (P(156), P(12)), (P(156), P(26)), (P(4), P(76))]   # near: big, bottom left; far: small, up right
    co = persp_coeffs(dst, [(0, 0), (bw, 0), (bw, bh), (0, bh)])
    pf = flat.transform((W, H), Image.PERSPECTIVE, co, resample=Image.BICUBIC)
    pm = mask.transform((W, H), Image.PERSPECTIVE, co, resample=Image.BICUBIC)
    out = Image.new('RGB', (W, H), (0, 0, 0))
    om = Image.new('L', (W, H), 0)
    step = P(2)
    for x in range(0, W, step):                                            # a gentle wave
        dy = int(math.sin(x / W * 6 - t * 3) * P(1.2) * (0.4 + x / W))
        out.paste(pf.crop((x, 0, x + step, H)), (x, dy))
        om.paste(pm.crop((x, 0, x + step, H)), (x, dy))
    img = Image.new('RGB', (W, H), (0, 0, 0))
    glow(img, om, 0, 0, (40, 255, 110), P(3), 0.9 * (0.85 + 0.15 * math.sin(t * 6)))   # neon glow, breathing
    img.paste(out, (0, 0), om)
    sh = phase(t, 2.4, 3.2)                                                # a shine runs along it
    if 0 < sh < 1:
        band = Image.new('L', (W, H), 0)
        bx = lerp(0, 170, sh)
        ImageDraw.Draw(band).polygon(Q([(bx, 0), (bx + 6, 0), (bx - 4, 80), (bx - 10, 80)]), fill=200)
        img.paste((235, 255, 235), (0, 0, W, H), ImageChops.multiply(band, om).filter(ImageFilter.GaussianBlur(P(0.8))))
    return img


SCENES += [('28-viking-ship', lambda t: drakkar_spot(t), 6.0), ('29-banner', banner)]


# ================================================================ remade and new spots (2026-12-01)
WORD2 = 'QuasiOS'


# ---------------------------------------------------------------- 22 the tiger in the tall grass (6 s)
def grass_blade(d, x, base, h, w, sway, col):
    """A tall blade shaped like a tiger's stripe: a long tapered wedge, wavy edges, bent by the wind."""
    left, right = [], []
    for i in range(11):
        p = i / 10
        cx = x + sway * p * p * h * 0.35 + math.sin(p * 3.0 + x) * w * 0.5
        cy = base - h * p
        hw = w * (1 - p) ** 0.9 * (1 + 0.25 * math.sin(p * 9 + x * 1.7))
        left.append((cx - hw, cy))
        right.append((cx + hw, cy))
    d.polygon(Q(left + right[::-1]), fill=col)


def tall_grass(d, t, seed, n, x0, x1, base, hmin, hmax, wmin, wmax, c0, c1, wind=1.0):
    for k in range(n):
        x = x0 + (x1 - x0) * (k + rnd(seed + k) * 0.8) / n
        sway = (math.sin(t * 2.2 + x * 0.09 + rnd(seed + k) * 2) * 0.12 + 0.06) * wind   # the wind, gently
        grass_blade(d, x, base, hmin + (hmax - hmin) * rnd(seed + k + 300), wmin + (wmax - wmin) * rnd(seed + k + 600),
                    sway, mix(c0, c1, rnd(seed + k + 900)))


def tiger_walk(img, x, y, s, step):
    """A tiger walking to the right, seen from the side, its stripes upright like the grass."""
    d = ImageDraw.Draw(img)
    org, dk, cream = (236, 128, 32), (22, 14, 8), (250, 236, 212)
    for k, (lx, off) in enumerate(((-11, 0.5), (9, 0.0), (-9, 0.0), (11, 0.5))):     # far legs first, darker
        sw = math.sin((step + off) * math.pi * 2) * 3.2 * s
        lift = max(0, math.cos((step + off) * math.pi * 2)) * 1.6 * s
        line(d, Q([(x + lx * s, y + 2 * s), (x + lx * s + sw, y + 10 * s - lift)]), mix(org, dk, 0.35) if k < 2 else org, P(3.2 * s))
    line(d, Q([(x - 14 * s, y - 2 * s), (x - 21 * s, y - 6 * s), (x - 25 * s, y - 2 * s + math.sin(step * 6) * s)]), org, P(1.6 * s))   # tail
    d.ellipse((P(x - 16 * s), P(y - 6 * s), P(x + 15 * s), P(y + 5.5 * s)), fill=org)
    d.ellipse((P(x - 10 * s), P(y + 0.5 * s), P(x + 10 * s), P(y + 5.5 * s)), fill=cream)     # belly
    for k in range(10):                                                                  # upright stripes
        sx = x - 13 * s + k * 2.9 * s
        hh = 6 * s * math.sqrt(max(0, 1 - ((sx - x) / (15.5 * s)) ** 2))
        ln = hh * (1.1 + 0.4 * rnd(k + 4400))
        d.polygon(Q([(sx - 0.6 * s, y - hh + 0.3 * s), (sx + 0.6 * s, y - hh + 0.3 * s), (sx + 0.15 * s, y - hh + ln)]), fill=dk)
    hx, hy = x + 17 * s, y - 4 * s                                                       # head
    circle(d, P(hx), P(hy), P(6 * s), fill=org)
    d.polygon(Q([(hx - 2 * s, hy - 5 * s), (hx - 3.5 * s, hy - 8.5 * s), (hx + 0.5 * s, hy - 5.8 * s)]), fill=org)   # ear
    d.ellipse((P(hx + 1 * s), P(hy), P(hx + 7.5 * s), P(hy + 5 * s)), fill=cream)       # muzzle
    circle(d, P(hx + 2.4 * s), P(hy - 1.6 * s), P(0.9 * s), fill=(250, 220, 60))
    circle(d, P(hx + 2.6 * s), P(hy - 1.6 * s), P(0.4 * s), fill=dk)
    circle(d, P(hx + 6.8 * s), P(hy + 1 * s), P(0.8 * s), fill=(200, 90, 90))
    for k in range(3):
        d.line(Q([(hx - 3 * s + k * 1.6 * s, hy - 5 * s), (hx - 2.6 * s + k * 1.6 * s, hy - 2.5 * s)]), fill=dk, width=P(0.7 * s))


def grass_close(t, tiger_x=None):
    img = vgrad([(0, (222, 210, 128)), (0.55, (176, 172, 86)), (1, (112, 122, 52))])
    d = ImageDraw.Draw(img)
    tall_grass(d, t, 5000, 46, -10, 170, 84, 40, 70, 0.8, 1.6, (150, 160, 72), (176, 172, 92), 0.8)   # far
    tall_grass(d, t, 5100, 24, -10, 170, 86, 55, 82, 1.2, 2.2, (86, 118, 44), (112, 136, 56), 1.0)    # middle
    if tiger_x is not None:
        tiger_walk(img, tiger_x, 56, 1.9, t * 2.4)
        d = ImageDraw.Draw(img)
    tall_grass(d, t, 5200, 15, -10, 172, 90, 62, 96, 2.0, 3.6, (24, 52, 20), (42, 78, 26), 1.2)       # near: dark, like stripes
    return img


def jungle_wide(t, ex, sun=False):
    img = vgrad([(0, (250, 200, 120) if sun else (130, 196, 130)), (0.45, (60, 120, 66)), (0.75, (30, 76, 40)), (1, (52, 70, 30))])
    d = ImageDraw.Draw(img)
    if sun:
        circle(d, P(122), P(22), P(11), fill=(255, 236, 170))
    for k in range(14):                                                                  # trees far away
        x = k * 13 + rnd(k) * 8
        circle(d, P(x), P(26 + rnd(k + 1) * 14), P(10 + rnd(k + 2) * 8), fill=mix((30, 90, 50), (50, 120, 60), rnd(k + 3)))
        d.rectangle((P(x - 1), P(36), P(x + 1), P(62)), fill=(60, 50, 30))
    tall_grass(d, t, 5300, 50, -10, 170, 76, 10, 20, 0.6, 1.2, (110, 140, 60), (150, 160, 80), 0.7)
    elephant(d, ex, 74, t * 0.9)
    if sun:                                                                              # birds fly up: something is there
        for k in range(5):
            bx, by = 30 + k * 18 + (t - 3.6) * 30, 30 - (t - 3.6) * (20 + k * 5)
            fl = math.sin(t * 20 + k) * 1.5
            d.line(Q([(bx - 2, by + fl), (bx, by), (bx + 2, by + fl)]), fill=(30, 30, 30), width=P(0.6))
    tall_grass(d, t, 5400, 34, -10, 170, 84, 14, 28, 1.2, 2.4, (40, 86, 32), (70, 112, 44), 1.0)
    return img


def tiger_face(d, cx, cy, s, roar, paws):
    """The tiger leaping at the camera: face, open jaws, paws and claws (s = how close)."""
    org, dk, cream, w = (240, 130, 30), (20, 12, 8), (252, 240, 220), (255, 255, 255)
    def U(pts): return Q([(cx + x * s, cy + y * s) for x, y in pts])
    for e in (-1, 1):                                                                    # ears
        d.ellipse(U([(e * 13 - 5, -21), (e * 13 + 5, -11)]), fill=dk)
        d.ellipse(U([(e * 13 - 4, -20), (e * 13 + 4, -12)]), fill=org)
        d.ellipse(U([(e * 13 - 2, -18), (e * 13 + 2, -14)]), fill=cream)
    d.ellipse(U([(-18, -16), (18, 15)]), fill=org)                                       # head
    for e in (-1, 1):
        d.polygon(U([(e * 10, -2), (e * 19, 2), (e * 21, 8), (e * 16, 12), (e * 8, 12)]), fill=cream)   # white cheeks
        for k in range(3):                                                               # cheek stripes
            d.polygon(U([(e * (19 - k * 1.5), -4 + k * 4), (e * (12 - k), -2 + k * 4), (e * (19 - k * 1.5), -2.5 + k * 4)]), fill=dk)
        d.ellipse(U([(e * 7 - 3.2, -7), (e * 7 + 3.2, -2.6)]), fill=(214, 220, 70))      # eyes
        d.ellipse(U([(e * 7 - 0.7, -6.8), (e * 7 + 0.7, -2.8)]), fill=dk)
        d.polygon(U([(e * 3, -9), (e * 11, -10.5), (e * 10, -8.2)]), fill=cream)         # white over the eyes
        d.polygon(U([(e * 2.5, -6.5), (e * 10.5, -9.5), (e * 9, -7.6), (e * 3.5, -4.6)]), fill=dk)   # frowning: fierce
    for k in range(-2, 3):                                                               # forehead stripes
        d.polygon(U([(k * 3 - 1, -15.5), (k * 3 + 1, -15.5), (k * 2.2, -9.5 + abs(k))]), fill=dk)
    d.ellipse(U([(-8, 1), (8, 12)]), fill=cream)                                         # muzzle
    d.polygon(U([(-3, 1.5), (3, 1.5), (0, 4.5)]), fill=(210, 110, 110))                  # nose
    if roar > 0:                                                                         # the open jaws
        d.ellipse(U([(-6, 5), (6, 7 + 9 * roar)]), fill=(120, 20, 24))
        d.ellipse(U([(-3.5, 7 + 5 * roar), (3.5, 7 + 9 * roar)]), fill=(200, 70, 80))   # tongue
        for e in (-1, 1):
            d.polygon(U([(e * 4.6, 6), (e * 2.8, 6), (e * 3.6, 6 + 4.5 * roar)]), fill=w)            # upper fangs
            d.polygon(U([(e * 4.0, 7 + 9 * roar), (e * 2.6, 7 + 9 * roar), (e * 3.2, 7 + 9 * roar - 3.4 * roar)]), fill=w)
    for e in (-1, 1):                                                                    # paws up, claws out
        px, py = e * (26 - 4 * paws), 22 - 18 * paws
        d.ellipse(U([(px - 8, py - 7), (px + 8, py + 8)]), fill=org)
        for k in range(4):
            tx = px - 6 + k * 4
            d.polygon(U([(tx - 1.2, py - 5), (tx + 1.2, py - 5), (tx + 0.4 * e, py - 5 - 6 * paws)]), fill=w)   # claws
        for k in range(3):                                                               # the toes
            d.line(U([(px - 4 + k * 4, py - 4), (px - 4 + k * 4, py + 1)]), fill=mix(org, dk, 0.55), width=P(0.6 * s))


def indian_title(img, cx, cy, maxw, maxh, alpha=1.0):
    """QuasiOS in an Indian-looking lettering: bold letters hanging from one long top bar."""
    f = fit('black', WORD2, P(maxw), P(maxh * 0.82))
    m = text_mask(WORD2, f)
    bar, pad = max(3, m.height // 7), m.height // 4
    mm = Image.new('L', (m.width + 2 * pad, m.height + bar // 2), 0)
    mm.paste(m, (pad, bar // 2))
    dm = ImageDraw.Draw(mm)
    dm.rectangle((pad // 3, 0, mm.width - pad // 3, bar), fill=255)                      # the top bar
    dm.ellipse((0, 0, bar * 1.6, bar * 1.6), fill=255)                                   # a curl at each end
    dm.ellipse((mm.width - bar * 1.6, 0, mm.width, bar * 1.6), fill=255)
    x, y = P(cx) - mm.width / 2, P(cy) - mm.height / 2
    glow(img, mm, x, y, (255, 150, 40), P(3), 0.9 * alpha)
    paste(img, (90, 18, 8), mm.filter(ImageFilter.MaxFilter(2 * P(0.6) + 1)), x, y, alpha)
    paste(img, [(0, (255, 226, 120)), (0.5, (255, 160, 40)), (1, (210, 70, 20))], mm, x, y, alpha)


def claw_marks(img, p, fade):
    """Three claw slashes torn across the screen; p = how far drawn (0..1)."""
    m = Image.new('L', (W, H), 0)
    dm = ImageDraw.Draw(m)
    for k in range(3):
        x0, y0, x1, y1 = 128 + k * 13, -6, 18 + k * 13, 88
        pts = []
        for i in range(21):
            q = i / 20 * p
            px, py = lerp(x0, x1, q), lerp(y0, y1, q) + math.sin(q * 3) * 3
            pts.append((px, py, 2.2 * math.sin(math.pi * q / max(p, 0.01)) + 0.3))
        poly = [(P(x + wd), P(y)) for x, y, wd in pts] + [(P(x - wd), P(y)) for x, y, wd in pts[::-1]]
        dm.polygon(poly, fill=255)
    m = m.point(lambda v: int(v * fade))
    glow(img, m, 0, 0, (255, 120, 30), P(2.5), 1.4)
    paste(img, (255, 244, 220), m, 0, 0)


def tiger_spot(t):
    if t < 1.2:                                                                          # 1 the tall grass, the wind
        return grass_close(t)
    if t < 2.4:                                                                          # 2 wide: the elephant, the boy on it
        return zoom(jungle_wide(t, lerp(-30, 62, phase(t, 1.2, 2.4))), 80, 44, 1.15)
    if t < 3.6:                                                                          # 3 the same grass: the tiger passes, hidden by its stripes
        return grass_close(t, lerp(-45, 200, phase(t, 2.4, 3.6)))
    if t < 4.4:                                                                          # 4 wide: the elephant goes on, birds fly up
        return jungle_wide(t, lerp(62, 150, phase(t, 3.6, 4.4)), sun=True)
    img = Image.new('RGB', (W, H), (0, 0, 0))                                            # 5 black: the leap, the claws, the name
    d = ImageDraw.Draw(img)
    if t < 5.0:
        a = ease(phase(t, 4.4, 5.0))
        tiger_face(d, 80, 40 + 6 * (1 - a), 0.6 + 2.2 * a * a, clamp((t - 4.55) * 4), clamp((t - 4.6) * 3))
        if t > 4.9:
            img = Image.blend(img, Image.new('RGB', (W, H), (0, 0, 0)), (t - 4.9) * 6)
    if t >= 5.0:
        if t > 5.15:
            indian_title(img, 80, 42, 136, 30, clamp((t - 5.15) * 4))
        claw_marks(img, ease(phase(t, 5.0, 5.12)), 1 - 0.75 * phase(t, 5.2, 5.8))
        if t < 5.2:
            img = shake(img, P(2) * (1 if int(t * 50) % 2 else -1), 0)
    return img


# ---------------------------------------------------------------- 30 the girl and the mannequins (6 s)
MANNEQUIN = (226, 216, 200)
POSES = [   # angles from straight down (+ = towards the right of the screen): arms (upper, lower), legs (thigh, shin)
    dict(la=(0.25, 0.25), ra=(-0.25, -0.25), ll=(0.06, 0.06), rl=(-0.06, -0.06)),
    dict(la=(0.9, -0.6), ra=(-0.9, 0.6), ll=(0.12, 0.05), rl=(-0.05, -0.05)),            # hands on the hips
    dict(la=(2.8, 3.0), ra=(-0.2, -0.1), ll=(0.05, 0.05), rl=(-0.25, 0.1)),               # one arm up
    dict(la=(0.5, 1.6), ra=(-0.3, -0.2), ll=(0.25, 0.0), rl=(-0.2, -0.2), tilt=1.0),     # walking
    dict(la=(1.4, 1.5), ra=(-1.4, -1.5), ll=(0.1, 0.1), rl=(-0.1, -0.1)),                 # arms open
]
DAVID = dict(la=(-0.28, -0.12), ra=(0.5, -2.55), ll=(0.02, 0.02), rl=(0.22, -0.06), tilt=1.4, head=1.0)   # contrapposto: one hand at the shoulder


def mannequin(d, x, y, s, pose, col=MANNEQUIN, sh=(160, 150, 138), stand=True):
    """A shop mannequin seen from the front: smooth, no face, seams at the joints. y = the feet."""
    g = pose.get
    seam = mix(col, sh, 0.6)
    def seg(p, a, ln): return (p[0] + math.sin(a) * ln * s, p[1] + math.cos(a) * ln * s)
    tilt = g('tilt', 0)
    hips = [(x - 4.5 * s, y - 31 * s + tilt * s), (x + 4.5 * s, y - 31 * s - tilt * s)]
    feet = []
    for hp, (a1, a2) in zip(hips, (g('ll'), g('rl'))):
        k = seg(hp, a1, 15)
        f = seg(k, a2, 15)
        line(d, Q([hp, k]), col, P(5.2 * s))
        line(d, Q([k, f]), col, P(3.8 * s))
        circle(d, P(k[0]), P(k[1]), P(1.5 * s), fill=seam)
        d.ellipse((P(f[0] - 2.4 * s), P(f[1] - 1 * s), P(f[0] + 2.4 * s), P(f[1] + 1.2 * s)), fill=col)
        feet.append(f)
    if stand:
        d.ellipse((P(x - 7 * s), P(y), P(x + 7 * s), P(y + 2.4 * s)), fill=(48, 48, 54))
        d.line(Q([(x, y + 1 * s), (feet[1][0], y - 9 * s)]), fill=(150, 150, 160), width=P(0.7 * s))
    st = -tilt * 0.6
    sho = [(x - 7 * s, y - 52 * s + st * s), (x + 7 * s, y - 52 * s - st * s)]
    d.polygon(Q([sho[0], sho[1], (x + 4.4 * s, y - 39 * s), (hips[1][0] + 1.2 * s, hips[1][1] + 1 * s),
                 (hips[0][0] - 1.2 * s, hips[0][1] + 1 * s), (x - 4.4 * s, y - 39 * s)]), fill=col)
    d.polygon(Q([(x + 2.5 * s, y - 51 * s), sho[1], (x + 4.4 * s, y - 39 * s), (hips[1][0] + 1.2 * s, hips[1][1] + 1 * s),
                 (x + 2 * s, hips[1][1] + 1 * s)]), fill=mix(col, sh, 0.25))               # the side in shade
    d.line(Q([(x - 4.6 * s, y - 39 * s), (x + 4.6 * s, y - 39 * s)]), fill=seam, width=P(0.4 * s))   # waist seam
    hands = []
    for sp, (a1, a2), e in zip(sho, (g('la'), g('ra')), (-1, 1)):
        el = seg(sp, a1, 11)
        hd = seg(el, a2, 10)
        line(d, Q([sp, el]), sh, P(3.4 * s + 1.2))                                       # outline: the arm stands out from the body
        line(d, Q([el, hd]), sh, P(2.7 * s + 1.2))
        line(d, Q([sp, el]), mix(col, sh, 0.12), P(3.4 * s))
        line(d, Q([el, hd]), mix(col, sh, 0.12), P(2.7 * s))
        d.arc((P(el[0] - 1.7 * s), P(el[1] - 1.7 * s), P(el[0] + 1.7 * s), P(el[1] + 1.7 * s)), 200, 340, fill=seam, width=max(1, P(0.4 * s)))   # elbow seam
        circle(d, P(hd[0]), P(hd[1]), P(1.6 * s), fill=col)
        hands.append(hd)
    d.rectangle((P(x - 1.4 * s), P(y - 56 * s), P(x + 1.4 * s), P(y - 51 * s)), fill=col)   # neck
    hx = x + g('head', 0) * 1.2 * s
    d.ellipse((P(hx - 3.5 * s), P(y - 63 * s), P(hx + 3.5 * s), P(y - 54.5 * s)), fill=col)
    d.arc((P(hx - 3.5 * s), P(y - 63 * s), P(hx + 3.5 * s), P(y - 54.5 * s)), 300, 60, fill=mix(col, sh, 0.4), width=P(0.6 * s))
    return hands


def girl_side(d, x, y, s, step):
    """The girl walking to the right: yellow hooded raincoat, long black braids in front."""
    skin, coat, coat_d, hair = (250, 226, 206), (246, 204, 40), (206, 160, 20), (18, 16, 20)
    tights, shoe = (54, 54, 76), (150, 40, 44)
    for k, off in enumerate((0.5, 0.0)):                                                 # back leg first
        sw = math.sin((step + off) * math.pi * 2) * 3.2 * s
        hip = (x, y - 14 * s)
        foot = (x + sw, y - max(0, math.cos((step + off) * math.pi * 2)) * 1.2 * s)
        line(d, Q([hip, foot]), mix(tights, (0, 0, 0), 0.3) if k == 0 else tights, P(2.4 * s))
        d.ellipse((P(foot[0] - 1.4 * s), P(foot[1] - 1.2 * s), P(foot[0] + 2.4 * s), P(foot[1] + 0.6 * s)), fill=shoe)
    sw = math.sin(step * math.pi * 2) * 0.5
    line(d, Q([(x - 1 * s, y - 27 * s), (x - 1 * s - sw * 6 * s, y - 17 * s)]), coat_d, P(2.4 * s))   # back arm
    d.polygon(Q([(x - 4 * s, y - 28 * s), (x + 4 * s, y - 28 * s), (x + 7 * s, y - 12 * s), (x - 7.5 * s, y - 12 * s)]), fill=coat)
    d.line(Q([(x + 4 * s, y - 28 * s), (x + 7 * s, y - 12 * s)]), fill=coat_d, width=P(0.6 * s))
    for k in range(3):
        circle(d, P(x + 3.8 * s + k * 0.4 * s), P(y - 24 * s + k * 4 * s), P(0.45 * s), fill=(120, 90, 20))   # buttons
    hx, hy = x + 1 * s, y - 33 * s
    circle(d, P(hx - 0.8 * s), P(hy - 0.6 * s), P(5.6 * s), fill=coat)                  # the hood
    circle(d, P(hx + 0.6 * s), P(hy), P(4.2 * s), fill=skin)                             # face
    d.chord((P(hx - 3.6 * s), P(hy - 4.4 * s), P(hx + 4.6 * s), P(hy + 1 * s)), 180, 360, fill=hair)   # fringe
    d.arc((P(hx - 6.4 * s), P(hy - 6.2 * s), P(hx + 4.8 * s), P(hy + 5 * s)), 200, 70, fill=coat_d, width=P(0.8 * s))
    circle(d, P(hx + 2.8 * s), P(hy - 0.2 * s), P(0.55 * s), fill=(30, 24, 20))          # eye
    circle(d, P(hx + 3.4 * s), P(hy + 2 * s), P(0.6 * s), fill=(244, 170, 160))          # cheek
    bs = math.sin(step * math.pi * 2 + 1) * 0.6 * s
    for k in range(9):                                                                   # the braid in front
        bx, by = hx + 2.6 * s + k * 0.12 * s + bs * k / 8, hy + 3.4 * s + k * 1.6 * s
        d.ellipse((P(bx - 0.9 * s + (k % 2) * 0.4 * s), P(by - 1 * s), P(bx + 0.9 * s + (k % 2) * 0.4 * s), P(by + 1 * s)), fill=hair)
    circle(d, P(hx + 2.6 * s + 1.1 * s + bs), P(hy + 18 * s), P(0.6 * s), fill=(220, 40, 60))   # a red tie
    line(d, Q([(x + 1 * s, y - 27 * s), (x + 1 * s + sw * 6 * s, y - 17 * s)]), coat, P(2.4 * s))   # front arm
    circle(d, P(x + 1 * s + sw * 6 * s), P(y - 16.4 * s), P(1.1 * s), fill=skin)


def showroom(t, cam):
    img = vgrad([(0, (14, 14, 18)), (0.68, (26, 26, 32)), (0.69, (40, 40, 46)), (1, (18, 18, 22))])
    lm = Image.new('L', (W, H), 0)                                                       # pools of light from the ceiling
    ld = ImageDraw.Draw(lm)
    for k in range(-1, 6):
        lx = k * 40 - cam % 40 + 20
        ld.polygon(Q([(lx - 3, 0), (lx + 3, 0), (lx + 16, 78), (lx - 16, 78)]), fill=40)
        ld.ellipse((P(lx - 18), P(72), P(lx + 18), P(80)), fill=70)
    img.paste((255, 240, 210), (0, 0, W, H), lm.filter(ImageFilter.GaussianBlur(P(3))))
    d = ImageDraw.Draw(img)
    for row, (gap, sc, fy, dim) in enumerate(((46, 0.72, 62, 0.45), (52, 1.0, 75, 0.0))):   # two rows: far, near
        for k in range(-1, 6):
            i = k + int(cam * (0.7 if row == 0 else 1) // gap)
            mx = i * gap - cam * (0.7 if row == 0 else 1) + (23 if row == 0 else 6)
            mannequin(d, mx, fy, sc, POSES[(i * 3 + row) % len(POSES)], col=mix(MANNEQUIN, (30, 30, 36), dim), sh=mix((160, 150, 138), (20, 20, 24), dim))
    return img


def chip_glow(img, x, y, r, a):
    m = Image.new('L', (W, H), 0)
    circle(ImageDraw.Draw(m), P(x), P(y), P(r), fill=255)
    glow(img, m, 0, 0, (120, 230, 255), P(3 + 2 * a), 1.2 * a)
    paste(img, (230, 250, 255), m, 0, 0)


def girl_pov(t):
    img = vgrad([(0, (10, 10, 14)), (1, (34, 32, 36))])
    lm = Image.new('L', (W, H), 0)
    ImageDraw.Draw(lm).ellipse((P(20), P(-30), P(140), P(120)), fill=60)
    img.paste((255, 240, 215), (0, 0, W, H), lm.filter(ImageFilter.GaussianBlur(P(8))))
    d = ImageDraw.Draw(img)
    s = 1.5 + 0.08 * phase(t, 2.2, 3.8)                                                  # we stop in front of it: head to knees
    pose = dict(DAVID)
    pose['head'] = 1.0 - 1.6 * ease(phase(t, 3.45, 3.75))                               # ...and it turns its head to her
    hands = mannequin(d, 74, 108 + 4 * s, s, pose, stand=False)
    hx, hy = hands[0]                                                                    # its hanging hand
    hx, hy = hx / 1, hy / 1
    reach = ease(phase(t, 2.55, 3.15)) * (1 - ease(phase(t, 3.35, 3.8)))
    gx, gy = lerp(150, hx / S * S + 4, reach), lerp(92, hy + 1, reach)
    if t > 3.2:                                                                          # given: it glows in the mannequin's hand
        chip_glow(img, hx + 1.2, hy + 0.8, 1.7, 0.7 + 0.3 * math.sin((t - 3.2) * 12))
        d = ImageDraw.Draw(img)
    if reach > 0.01:                                                                     # her arm: yellow sleeve, small hand
        d.polygon(Q([(175, 70), (175, 100), (gx + 5, gy + 4), (gx + 3, gy - 2)]), fill=(246, 204, 40))
        d.line(Q([(gx + 3, gy - 2), (gx + 5, gy + 4)]), fill=(206, 160, 20), width=P(1))
        d.ellipse((P(gx - 4), P(gy - 2.6), P(gx + 3), P(gy + 3)), fill=(250, 226, 206))
        for k in range(3):
            d.line(Q([(gx - 3, gy - 1.6 + k * 1.6), (gx - 6, gy - 1.2 + k * 1.8)]), fill=(250, 226, 206), width=P(1.1))
        if t < 3.2:
            chip_glow(img, gx - 5.5, gy + 0.6, 1.7, 0.9)
    return img


def exit_walk(t):
    img = Image.new('RGB', (W, H), (0, 0, 0))
    z = ease(phase(t, 3.8, 5.0))                                                         # from near the camera to the door
    lm = Image.new('L', (W, H), 0)                                                       # the light on the floor
    ImageDraw.Draw(lm).polygon(Q([(72, 47), (88, 47), (150, 82), (10, 82)]), fill=150)
    img.paste((255, 236, 200), (0, 0, W, H), lm.filter(ImageFilter.GaussianBlur(P(4))))
    d = ImageDraw.Draw(img)
    fy, sc = lerp(80, 48, z), lerp(0.85, 0.22, z)
    for x0, h, w in ((80 - 6 * sc, 38, 5), (80 + 7 * sc, 62, 6)):                         # their long shadows, towards us
        d.polygon(Q([(x0 - w * sc, fy), (x0 + w * sc, fy), (x0 + (x0 - 80) * 1.5 + w * 2.6, 84), (x0 + (x0 - 80) * 1.5 - w * 2.6, 84)]), fill=(26, 22, 20))
    door = Image.new('L', (W, H), 0)
    ImageDraw.Draw(door).rectangle((P(72), P(17), P(88), P(47)), fill=255)
    glow(img, door, 0, 0, (255, 240, 210), P(4 + 10 * z), 0.8 + z)
    paste(img, (255, 252, 240), door, 0, 0)
    d = ImageDraw.Draw(img)
    sil = (16, 14, 14)
    gx, mx = 80 - 6 * sc, 80 + 7 * sc                                                    # back view: dark against the light
    girl_h, man_h = 38 * sc, 62 * sc
    d.ellipse((P(gx - 4.5 * sc), P(fy - girl_h), P(gx + 4.5 * sc), P(fy - girl_h + 9 * sc)), fill=sil)   # hooded head
    d.polygon(Q([(gx - 4 * sc, fy - girl_h + 7 * sc), (gx + 4 * sc, fy - girl_h + 7 * sc), (gx + 6.5 * sc, fy - 12 * sc), (gx - 6.5 * sc, fy - 12 * sc)]), fill=sil)
    for e in (-1, 1):
        d.line(Q([(gx + e * 1.8 * sc, fy - 12 * sc), (gx + e * 2 * sc, fy)]), fill=sil, width=max(1, P(2 * sc)))
    d.ellipse((P(mx - 3.4 * sc), P(fy - man_h), P(mx + 3.4 * sc), P(fy - man_h + 8.4 * sc)), fill=sil)
    d.polygon(Q([(mx - 7 * sc, fy - man_h + 11 * sc), (mx + 7 * sc, fy - man_h + 11 * sc), (mx + 5 * sc, fy - 31 * sc), (mx - 5 * sc, fy - 31 * sc)]), fill=sil)
    for e in (-1, 1):
        d.line(Q([(mx + e * 3 * sc, fy - 31 * sc), (mx + e * 3.4 * sc, fy)]), fill=sil, width=max(1, P(4 * sc)))
    d.line(Q([(mx - 6.5 * sc, fy - man_h + 12 * sc), (mx - 7.5 * sc, fy - 26 * sc), (gx + 4 * sc, fy - 20 * sc)]), fill=sil, width=max(1, P(2.6 * sc)))   # hand in hand
    if z > 0.75:                                                                         # they vanish into the light
        img = Image.blend(img, Image.new('RGB', (W, H), (255, 250, 240)), ease(phase(t, 4.75, 5.2)) * 0.95)
    return img


def mannequin_spot(t):
    if t < 2.2:                                                                          # 1 she walks among the mannequins
        cam = t * 22
        img = showroom(t, cam)
        girl_side(ImageDraw.Draw(img), 70, 77, 1.15, t * 1.5)
        return img
    if t < 3.8:                                                                          # 2 her eyes: the David, her hand gives it something
        return girl_pov(t)
    if t < 5.2:                                                                          # 3 together towards the light
        return exit_walk(t)
    img = Image.blend(Image.new('RGB', (W, H), (255, 250, 240)), Image.new('RGB', (W, H), (0, 0, 0)), ease(phase(t, 5.2, 5.6)))
    a = ease(phase(t, 5.35, 5.8))
    title(img, WORD2, 'round', P(80), P(40), P(130), P(30), [(0, (255, 255, 250)), (1, (255, 220, 170))],
          glowc=(255, 220, 160), gr=P(4), gs=0.9, alpha=a)
    return img


SCENES += [('30-mannequins', mannequin_spot, 6.0)]


# ---------------------------------------------------------------- 17 the barbarian, the goblins and the orc (7 s)
SKIN, SKIN_D = (214, 150, 100), (120, 70, 40)


def maul(d, hx, hy, a, s):
    """The two-handed war hammer: hands at (hx, hy), pointing at angle a (0 = straight up, + = forwards/right)."""
    dx, dy = math.sin(a), -math.cos(a)
    end = (hx + dx * 26 * s, hy + dy * 26 * s)
    line(d, Q([(hx - dx * 5 * s, hy - dy * 5 * s), end]), (96, 62, 34), P(1.8 * s))           # the handle
    nx, ny = -dy, dx
    hw, hl = 4.2 * s, 7.5 * s
    head = [(end[0] + nx * hl + dx * hw, end[1] + ny * hl + dy * hw), (end[0] - nx * hl + dx * hw, end[1] - ny * hl + dy * hw),
            (end[0] - nx * hl - dx * hw, end[1] - ny * hl - dy * hw), (end[0] + nx * hl - dx * hw, end[1] + ny * hl - dy * hw)]
    d.polygon(Q(head), fill=(118, 116, 112))
    for k in (-0.55, 0.55):                                                              # iron bands
        d.line(Q([(end[0] + nx * hl * k + dx * hw, end[1] + ny * hl * k + dy * hw), (end[0] + nx * hl * k - dx * hw, end[1] + ny * hl * k - dy * hw)]),
               fill=(60, 58, 60), width=P(1 * s))
    return end


def barbarian_side(d, x, y, s, a, step=0.0):
    """The barbarian, facing right: muscles, long hair, the barbarian belt, the maul at angle a."""
    hair, fur, leather, brass = (40, 24, 14), (122, 88, 52), (78, 44, 24), (214, 170, 60)
    sw = math.sin(step * math.pi * 2) * 2 * s
    for fx, k in ((x - 8 * s - sw, 0), (x + 9 * s + sw, 1)):                             # legs, wide stance
        line(d, Q([(x + (k - 0.5) * 5 * s, y - 22 * s), (fx + 1 * s, y - 11 * s), (fx, y - 1 * s)]), SKIN_D, P(6.4 * s))
        line(d, Q([(x + (k - 0.5) * 5 * s, y - 22 * s), (fx + 1 * s, y - 11 * s), (fx, y - 1 * s)]), SKIN, P(5.2 * s))
        d.rounded_rectangle((P(fx - 3.5 * s), P(y - 6 * s), P(fx + 4.5 * s), P(y + 0.5 * s)), radius=P(1 * s), fill=fur)   # fur boots
    sx, sy = x + 1 * s, y - 40 * s                                                       # shoulders
    d.polygon(Q([(sx - 11 * s, sy), (sx + 10 * s, sy), (x + 7 * s, y - 24 * s), (x - 7 * s, y - 24 * s)]), fill=SKIN_D)
    d.polygon(Q([(sx - 10 * s, sy + 0.8 * s), (sx + 9 * s, sy + 0.8 * s), (x + 6.4 * s, y - 24.5 * s), (x - 6.4 * s, y - 24.5 * s)]), fill=SKIN)
    d.arc((P(sx - 2 * s), P(sy + 1 * s), P(sx + 9 * s), P(sy + 9 * s)), 10, 170, fill=SKIN_D, width=P(0.8 * s))   # chest
    for r in range(3):
        d.line(Q([(sx + 1 * s, sy + 12 * s + r * 3 * s), (sx + 6 * s, sy + 12 * s + r * 3 * s)]), fill=SKIN_D, width=P(0.6 * s))
    by = y - 26 * s                                                                      # the barbarian belt: wide, studded, a big plate
    d.rectangle((P(x - 8 * s), P(by - 3 * s), P(x + 8 * s), P(by + 2.4 * s)), fill=leather)
    for k in range(-3, 4):
        circle(d, P(x + k * 2.2 * s), P(by - 0.3 * s), P(0.45 * s), fill=brass)
    d.ellipse((P(x + 2 * s), P(by - 4 * s), P(x + 9 * s), P(by + 3.4 * s)), fill=brass)
    d.ellipse((P(x + 3.6 * s), P(by - 2.4 * s), P(x + 7.4 * s), P(by + 1.8 * s)), fill=(150, 110, 30))
    jag = [(x - 8.5 * s, by + 2 * s), (x + 8.5 * s, by + 2 * s)]
    for k in range(7, -1, -1):
        jag.append((x - 8.5 * s + k * 17 * s / 7, by + (8 if k % 2 else 6) * s))
    d.polygon(Q(jag), fill=fur)
    d.polygon(Q([(sx - 4 * s, sy - 14 * s), (sx + 4 * s, sy - 14 * s), (sx + 1 * s, sy + 5 * s), (sx - 9 * s, sy + 8 * s)]), fill=hair)   # long hair
    circle(d, P(sx + 2 * s), P(sy - 8 * s), P(5.4 * s), fill=SKIN)
    d.polygon(Q([(sx - 1 * s, sy - 4 * s), (sx + 7 * s, sy - 4 * s), (sx + 5 * s, sy + 1 * s), (sx, sy + 1 * s)]), fill=hair)   # beard
    d.line(Q([(sx - 3 * s, sy - 11 * s), (sx + 7 * s, sy - 11.6 * s)]), fill=(190, 190, 200), width=P(1.1 * s))
    d.line(Q([(sx + 3.6 * s, sy - 9.6 * s), (sx + 6.8 * s, sy - 8.6 * s)]), fill=(30, 15, 8), width=P(0.8 * s))   # angry brow
    circle(d, P(sx + 5 * s), P(sy - 8 * s), P(0.6 * s), fill=(20, 10, 5))
    hx, hy = sx + math.sin(a) * 11 * s, sy + 2 * s - math.cos(a) * 11 * s                # both hands on the handle
    for sh in ((sx - 7 * s, sy + 2 * s), (sx + 7 * s, sy + 2 * s)):
        line(d, Q([sh, ((sh[0] + hx) / 2, (sh[1] + hy) / 2 + 2 * s), (hx, hy)]), SKIN_D, P(5 * s))
        line(d, Q([sh, ((sh[0] + hx) / 2, (sh[1] + hy) / 2 + 2 * s), (hx, hy)]), SKIN, P(4 * s))
    d.line(Q([((sx + 7 * s + hx) / 2 - 1 * s, (sy + hy) / 2 + 3 * s), ((sx + 7 * s + hx) / 2 + 1 * s, (sy + hy) / 2 + 4 * s)]),
           fill=(90, 60, 30), width=P(3.2 * s))                                          # bracer
    return maul(d, hx, hy, a, s)


def goblin(d, x, y, s, step, spin=0.0):
    """A small green goblin with big ears and a dagger, running left. spin: flying away, turning."""
    cx, cy = x, y - 9 * s
    def G(pts): return Q(rot([(cx + px * s, cy + py * s) for px, py in pts], cx, cy, spin))
    g, gd = (110, 160, 60), (60, 100, 30)
    for k in (0, 0.5):
        sw = math.sin((step + k) * math.pi * 2) * 3
        line(d, G([(0, 2), (sw, 9)]), gd if k else g, P(2 * s))
    d.polygon(G([(-4, -4), (4, -4), (5, 4), (-5, 4)]), fill=(110, 80, 50))               # rags
    circle(d, *[v for v in G([(0, -8)])[0]], P(4.2 * s), fill=g)
    for e in (-1, 1):
        d.polygon(G([(e * 3, -9), (e * 9, -12), (e * 4, -6.5)]), fill=g)                 # the ears
    for e in (-1.6, 1.2):
        circle(d, *[v for v in G([(e, -8.6)])[0]], P(0.8 * s), fill=(250, 230, 40))
    d.line(G([(-3, -5.6), (-1, -5)]), fill=(40, 20, 10), width=P(0.6 * s))
    line(d, G([(-3, -2), (-8, -3)]), g, P(1.6 * s))                                      # arm and dagger
    d.line(G([(-8, -3), (-13, -4)]), fill=(200, 200, 210), width=P(0.9 * s))


def orc(d, x, y, s, a, step=0.0):
    """The orc, facing left, as big as the barbarian: patched-up armour, tusks, a two-handed sword at angle a
    (0 = straight up, + = towards the barbarian)."""
    g, gd = (104, 128, 82), (58, 76, 44)
    rust, iron, strap = (140, 80, 40), (110, 110, 116), (70, 46, 30)
    sw = math.sin(step * math.pi * 2) * 2 * s
    for fx, k in ((x + 9 * s + sw, 0), (x - 8 * s - sw, 1)):
        line(d, Q([(x + (0.5 - k) * 6 * s, y - 22 * s), (fx, y - 11 * s), (fx, y - 1 * s)]), gd, P(6.6 * s))
        d.rectangle((P(fx - 4 * s), P(y - 13 * s), P(fx + 4 * s), P(y - 8 * s)), fill=iron if k else rust)   # odd knee plates
        d.rounded_rectangle((P(fx - 4.5 * s), P(y - 5 * s), P(fx + 3.5 * s), P(y + 0.5 * s)), radius=P(1 * s), fill=strap)
    sx, sy = x - 1 * s, y - 41 * s
    d.polygon(Q([(sx - 11 * s, sy), (sx + 12 * s, sy), (x + 8 * s, y - 22 * s), (x - 8 * s, y - 22 * s)]), fill=gd)
    d.polygon(Q([(sx - 9 * s, sy + 2 * s), (sx + 4 * s, sy + 1 * s), (x + 2 * s, y - 30 * s), (x - 8 * s, y - 28 * s)]), fill=rust)   # breastplate, rusty
    d.polygon(Q([(sx + 3 * s, sy + 3 * s), (sx + 11 * s, sy + 2 * s), (x + 8 * s, y - 24 * s), (x + 1 * s, y - 25 * s)]), fill=iron)  # ...and a plate that doesn't match
    for k in range(4):
        circle(d, P(sx - 6 * s + k * 4 * s), P(sy + 4 * s + k * 2 * s), P(0.6 * s), fill=(200, 190, 160))   # rivets
    d.line(Q([(sx + 11 * s, sy), (x - 8 * s, y - 22 * s)]), fill=strap, width=P(1.6 * s))   # a strap across
    d.polygon(Q([(sx + 6 * s, sy - 2 * s), (sx + 15 * s, sy - 1 * s), (sx + 14 * s, sy + 5 * s), (sx + 6 * s, sy + 4 * s)]), fill=iron)   # pauldron
    for k in range(3):
        d.polygon(Q([(sx + 8 * s + k * 2.6 * s, sy - 1.6 * s), (sx + 9.4 * s + k * 2.6 * s, sy - 1.6 * s), (sx + 8.6 * s + k * 2.6 * s, sy - 5 * s)]), fill=(200, 200, 205))
    circle(d, P(sx - 2 * s), P(sy - 8 * s), P(5.8 * s), fill=g)                          # head
    d.chord((P(sx - 8.2 * s), P(sy - 14.5 * s), P(sx + 4.2 * s), P(sy - 3 * s)), 180, 360, fill=iron)   # dented helmet
    d.polygon(Q([(sx + 2 * s, sy - 12 * s), (sx + 6 * s, sy - 17 * s), (sx + 3.6 * s, sy - 10.6 * s)]), fill=(230, 220, 200))   # one horn
    circle(d, P(sx - 5 * s), P(sy - 8 * s), P(0.9 * s), fill=(250, 60, 30))              # red eye
    d.ellipse((P(sx - 8.6 * s), P(sy - 6 * s), P(sx - 3 * s), P(sy - 2 * s)), fill=gd)   # jaw
    for k in (0, 1):
        d.polygon(Q([(sx - 8 * s + k * 3 * s, sy - 5 * s), (sx - 6.8 * s + k * 3 * s, sy - 5 * s), (sx - 7.6 * s + k * 3 * s, sy - 8.4 * s)]), fill=(245, 240, 220))   # tusks
    hx, hy = sx - math.sin(a) * 11 * s, sy + 2 * s - math.cos(a) * 11 * s
    for shx in (sx - 7 * s, sx + 7 * s):
        line(d, Q([(shx, sy + 2 * s), ((shx + hx) / 2, (sy + hy) / 2 + 2 * s), (hx, hy)]), gd, P(5 * s))
    dx, dy = -math.sin(a), -math.cos(a)
    d.line(Q([(hx - dx * 6 * s, hy - dy * 6 * s), (hx, hy)]), fill=strap, width=P(1.6 * s))   # the grip
    d.line(Q([(hx - dy * 4 * s, hy + dx * 4 * s), (hx + dy * 4 * s, hy - dx * 4 * s)]), fill=iron, width=P(1.4 * s))   # the guard
    tip = (hx + dx * 38 * s, hy + dy * 38 * s)
    d.polygon(Q([(hx - dy * 1.7 * s, hy + dx * 1.7 * s), (hx + dy * 1.7 * s, hy - dx * 1.7 * s), tip]), fill=(196, 198, 206))   # the long blade
    d.line(Q([(hx, hy), tip]), fill=(150, 152, 160), width=P(0.5 * s))


def battlefield():
    img = vgrad([(0, (60, 24, 40)), (0.45, (200, 90, 50)), (0.7, (240, 170, 90)), (0.71, (78, 52, 36)), (1, (44, 28, 18))])
    d = ImageDraw.Draw(img)
    d.polygon(Q([(0, 57), (18, 44), (32, 52), (54, 36), (76, 54), (98, 46), (126, 54), (146, 40), (160, 50), (160, 57)]), fill=(96, 54, 46))
    for k in range(9):                                                                   # stones and bones
        x = rnd(k + 7700) * 160
        d.ellipse((P(x - 2), P(70 + rnd(k + 7701) * 8), P(x + 2), P(72 + rnd(k + 7701) * 8)), fill=(110, 90, 70))
    return img


def barb_front(d, cx, cy, s, lean, rage, cut):
    """The barbarian from the front, waist up: lean = dodge sideways, rage 0..1, cut = the graze on his arm."""
    cx += lean * 10
    tint = mix(SKIN, (230, 90, 70), rage * 0.6)
    td = mix(SKIN_D, (120, 30, 20), rage * 0.6)
    def U(pts): return Q([(cx + x * s, cy + y * s) for x, y in pts])
    for e in (-1, 1):                                                                    # arms down, huge
        d.polygon(U([(e * 15, -16), (e * 24, -12), (e * 26, 18), (e * 17, 20)]), fill=td)
        d.polygon(U([(e * 15.5, -15), (e * 23, -11.5), (e * 25, 17), (e * 17.5, 19)]), fill=tint)
        d.ellipse(U([(e * 17 - 5, -12), (e * 17 + 5, 0)]), fill=tint)                    # shoulder
    d.polygon(U([(-17, -16), (17, -16), (11, 22), (-11, 22)]), fill=td)                  # torso
    d.polygon(U([(-16, -15), (16, -15), (10.4, 22), (-10.4, 22)]), fill=tint)
    for e in (-1, 1):
        d.arc(U([(e * 6 - 7, -12), (e * 6 + 7, 0)]), 20, 160, fill=td, width=P(0.9 * s))
    for r in range(3):
        d.line(U([(-5, 4 + r * 4.5), (5, 4 + r * 4.5)]), fill=td, width=P(0.7 * s))
    d.line(U([(0, 1), (0, 18)]), fill=td, width=P(0.6 * s))
    d.rectangle(U([(-12, 18), (12, 23)]), fill=(78, 44, 24))                             # the belt and its plate
    d.ellipse(U([(-4.5, 15.5), (4.5, 25)]), fill=(214, 170, 60))
    d.ellipse(U([(-2.6, 17.5), (2.6, 23)]), fill=(150, 110, 30))
    d.polygon(U([(-9, -30), (9, -30), (12, -6), (-12, -6)]), fill=(40, 24, 14))          # hair behind
    d.rectangle(U([(-3.6, -19), (3.6, -13)]), fill=tint)                                 # neck
    d.ellipse(U([(-8, -32), (8, -14)]), fill=tint)                                       # head
    d.polygon(U([(-6, -21), (6, -21), (4, -10), (-4, -10)]), fill=(40, 24, 14))          # beard
    d.line(U([(-8, -27), (8, -27)]), fill=(190, 190, 200), width=P(1.2 * s))             # headband
    eye = mix((255, 255, 255), (255, 40, 20), rage)
    for e in (-1, 1):
        d.polygon(U([(e * 1.5, -24.5), (e * 6.5, -26), (e * 6, -24.6), (e * 2, -23.2)]), fill=(30, 15, 8))   # brows, lower when angry
        d.ellipse(U([(e * 3.8 - 1.2, -23.4), (e * 3.8 + 1.2, -21.8)]), fill=eye)
    if rage > 0.4:                                                                       # teeth bared, veins
        d.rectangle(U([(-3, -19), (3, -17)]), fill=(250, 240, 230))
        for e in (-1, 1):
            d.line(U([(e * 2.5, -14), (e * 4, -10), (e * 3, -7)]), fill=td, width=P(0.6 * s))
            d.line(U([(e * 20, -4), (e * 22, 4), (e * 21, 12)]), fill=td, width=P(0.7 * s))
    if cut > 0:                                                                          # the graze on the arm, bleeding a little
        d.line(U([(-25, -6), (-17, 0)]), fill=(150, 10, 10), width=P(1.1 * s))
        for k in range(3):
            d.line(U([(-23 + k * 2.6, -4 + k * 2), (-23 + k * 2.6, -4 + k * 2 + 3 * cut)]), fill=(170, 20, 20), width=P(0.6 * s))


def stone_title(img, cx, cy, maxw, maxh, scale, alpha):
    f = fit('roman', WORD2, P(maxw), P(maxh))
    f = F('roman', max(4, int(f.size * scale)))
    m = text_mask(WORD2, f)
    x, y = P(cx) - m.width / 2, P(cy) - m.height / 2
    noise = Image.effect_noise(m.size, 60).filter(ImageFilter.GaussianBlur(1.2))         # the stone's grain
    stone = Image.merge('RGB', [noise.point(lambda v: int(70 + v * 0.45))] * 3)
    sd = ImageDraw.Draw(stone)
    for k in range(10):                                                                  # cracks
        px, py = rnd(k + 8100) * m.width, rnd(k + 8101) * m.height
        pts = [(px, py)]
        for j in range(4):
            px += (rnd(k * 9 + j + 8200) - 0.3) * m.height * 0.35
            py += (rnd(k * 9 + j + 8300) - 0.5) * m.height * 0.3
            pts.append((px, py))
        sd.line(pts, fill=(34, 32, 30), width=max(1, P(0.35)))
    paste(img, (20, 18, 16), m, x + P(1.2), y + P(1.2), alpha)                           # shadow
    paste(img, (205, 200, 190), m, x - P(0.5), y - P(0.5), alpha)                        # light edge
    paste(img, stone, m, x, y, alpha)


def barbarian_spot(t):
    if t < 2.8:                                                                          # 1-2 the goblins, then the orc
        img = battlefield()
        d = ImageDraw.Draw(img)
        swings = [(0.25, 0.55), (1.0, 1.3)]
        a = -0.4                                                                         # resting: the maul over the shoulder
        for s0, s1 in swings:
            if s0 - 0.2 < t < s0: a = lerp(-0.4, -1.0, phase(t, s0 - 0.2, s0))           # wind up
            elif s0 <= t < s1: a = lerp(-1.0, 2.3, ease(phase(t, s0, s0 + 0.15)))       # the blow
            elif s1 <= t < s1 + 0.3: a = lerp(2.3, -0.4, ease(phase(t, s1, s1 + 0.3)))
        if t > 1.8: a = lerp(-0.4, 0.6, ease(phase(t, 1.8, 2.2)))                        # on guard: the orc
        for k, (arrive, hit) in enumerate(((0.0, 0.33), (0.6, 1.08))):                   # the goblins
            if t < arrive: continue
            if t < hit:
                gx = lerp(170, 86, phase(t, arrive, hit))
                goblin(d, gx, 74, 1.0, t * 3)
            elif t < hit + 1.0:
                u = t - hit
                goblin(d, 86 + u * 110, 74 - u * 120 + u * u * 140, 1.0, 0, spin=u * 14)   # sent flying
        if t > 1.7:                                                                      # the orc walks in, sword up
            ox = lerp(190, 118, ease(phase(t, 1.7, 2.4)))
            orc(d, ox, 76, 1.12, lerp(0.2, -0.5, phase(t, 2.2, 2.8)), t * 1.2 if t < 2.4 else 0)
        barbarian_side(d, 50, 76, 1.12, a)
        if any(s0 + 0.08 < t < s0 + 0.2 for s0, s1 in swings):                           # the thud
            img = shake(img, P(1.5) * (1 if int(t * 40) % 2 else -1), P(1))
        return img
    if t < 4.0:                                                                          # 3 closer: the blade, the dodge, the graze
        img = vgrad([(0, (90, 40, 46)), (0.6, (200, 100, 60)), (1, (70, 40, 30))])
        d = ImageDraw.Draw(img)
        dodge = math.sin(math.pi * phase(t, 2.9, 3.3)) * 1.0
        barb_front(d, 80, 50, 1.0, -dodge, 0, ease(phase(t, 3.55, 3.75)))
        for t0, y0, y1 in ((2.95, 30, 30), (3.45, 8, 52)):                               # the two blows of the sword, across the screen
            u = phase(t, t0, t0 + 0.22)
            if 0 < u < 1:
                bx = lerp(200, -60, u)
                by = lerp(y0, y1, u)
                d.polygon(Q([(bx, by - 3), (bx + 70, by - 2 - (y1 - y0) * 0.3), (bx + 70, by + 2 - (y1 - y0) * 0.3), (bx - 4, by + 1)]), fill=(214, 216, 222))
                for k in range(4):                                                       # its speed lines
                    d.line(Q([(bx + 70 + k * 12, by - 1 + k), (bx + 90 + k * 14, by - 1 + k)]), fill=(255, 240, 220), width=P(0.5))
        if 3.55 < t < 3.62:
            img = Image.blend(img, Image.new('RGB', (W, H), (200, 0, 0)), 0.35)
            img = shake(img, P(2), P(1))
        return img
    if t < 4.6:                                                                          # 4 his hand: a little blood
        img = vgrad([(0, (60, 30, 30)), (1, (30, 16, 14))])
        d = ImageDraw.Draw(img)
        tilt = 0.06 * math.sin(t * 3)
        def U(pts): return Q(rot([(80 + x, 52 + y) for x, y in pts], 80, 52, tilt))
        d.polygon(U([(-22, 40), (-20, 2), (-14, -6), (14, -6), (22, 4), (24, 40)]), fill=SKIN_D)
        d.polygon(U([(-21, 40), (-19, 2), (-13, -5), (13, -5), (21, 4), (23, 40)]), fill=SKIN)   # the palm
        for k in range(4):                                                               # fingers
            fx = -12 + k * 8
            d.rounded_rectangle(U([(fx - 3.4, -30 + abs(k - 1.5) * 4), (fx + 3.4, -3)]), radius=P(3), fill=SKIN)
            d.line(U([(fx - 3.4, -14 + abs(k - 1.5) * 2), (fx + 3.4, -14 + abs(k - 1.5) * 2)]), fill=SKIN_D, width=P(0.5))
        d.polygon(U([(22, 12), (34, 0), (38, 4), (26, 22)]), fill=SKIN)                  # thumb
        for k in range(3):                                                               # the blood on the fingertips
            fx = -4 + k * 8
            d.ellipse(U([(fx - 2.6, -27 + abs(k - 0.5) * 4), (fx + 2.2, -20 + abs(k - 0.5) * 4)]), fill=(160, 14, 14))
        d.line(U([(4, -18), (5, -10)]), fill=(140, 10, 10), width=P(1))
        return img
    if t < 5.9:                                                                          # 5 the rage, the blow
        rage = ease(phase(t, 4.6, 5.3))
        img = vgrad([(0, mix((60, 30, 30), (150, 10, 10), rage)), (1, (20, 6, 6))])
        d = ImageDraw.Draw(img)
        up = ease(phase(t, 5.2, 5.6))                                                    # the maul rises behind him
        if up > 0:
            maul(d, 80, 76 - up * 8, -0.12 * (1 - up), 1.9)                                # its head over his head
        if t < 5.7:
            barb_front(d, 80, 52, 1.05, 0, rage, 1)
            if rage > 0.3:
                img = shake(img, P(0.8 * rage) * (1 if int(t * 50) % 2 else -1), 0)
        else:                                                                            # the blow, straight at us
            u = phase(t, 5.7, 5.86)
            img = vgrad([(0, (150, 10, 10)), (1, (20, 6, 6))])
            d = ImageDraw.Draw(img)
            w = 10 + u * 140
            d.rectangle((P(80 - w), P(40 - w * 0.6), P(80 + w), P(40 + w * 0.6)), fill=(118, 116, 112))
            d.rectangle((P(80 - w * 0.6), P(40 - w * 0.6), P(80 - w * 0.45), P(40 + w * 0.6)), fill=(60, 58, 60))
            if u >= 1:
                img = Image.new('RGB', (W, H), (255, 255, 255))
        return img
    img = Image.new('RGB', (W, H), (0, 0, 0))                                            # 6 black: QuasiOS in stone
    u = ease(phase(t, 5.9, 6.05))
    stone_title(img, 80, 40, 140, 34, 1.3 - 0.3 * u, clamp((t - 5.9) * 8))
    d = ImageDraw.Draw(img)
    for k in range(26):                                                                  # dust and chips falling
        st = 6.0 + rnd(k + 8400) * 0.2
        if t > st:
            v = t - st
            d.ellipse((P(20 + rnd(k + 8401) * 120), P(52 + v * v * 60 + rnd(k + 8402) * 4), P(20.6 + rnd(k + 8401) * 120), P(52.6 + v * v * 60 + rnd(k + 8402) * 4)),
                      fill=(130, 126, 120))
    if 6.0 < t < 6.2:
        img = shake(img, P(1.6) * (1 if int(t * 50) % 2 else -1), P(1))
    return img


# ---------------------------------------------------------------- 28 the drakkar: out of the fog, towards the dawn (6 s)
WOOD, WOOD_D, WOOD_L = (104, 66, 38), (58, 36, 20), (146, 100, 58)


def fog_layer(img, t, amount, tint=(208, 212, 218)):
    """Banks of fog drifting, over everything; amount 0..1."""
    if amount <= 0:
        return img
    fog = Image.new('L', (W, H), 0)
    fd = ImageDraw.Draw(fog)
    for k in range(16):
        fx = (rnd(k + 2000) * 220 + t * (5 + rnd(k + 2001) * 8)) % 220 - 30
        fy = 6 + rnd(k + 2002) * 70
        fd.ellipse((P(fx - 32), P(fy - 7), P(fx + 32), P(fy + 7)), fill=int(240 * amount))
    fog = ImageChops.lighter(fog.filter(ImageFilter.GaussianBlur(P(5))), Image.new('L', (W, H), int(170 * amount)))
    img.paste(tint, (0, 0, W, H), fog)
    return img


def dragon_head(d, img, cx, cy, s, eyes):
    """The carved dragon on the prow, seen from the front: jaws open, red eyes, curled horns, the stem below."""
    def U(pts): return Q([(cx + x * s, cy + y * s) for x, y in pts])
    d.polygon(U([(-5, 12), (5, 12), (6, 90), (-6, 90)]), fill=WOOD)                     # the stem post
    for k in range(10):                                                                  # carved scales on it
        d.arc(U([(-5, 16 + k * 7), (5, 24 + k * 7)]), 20, 160, fill=WOOD_D, width=P(0.5 * s))
    for e in (-1, 1):                                                                    # horns, curling back
        d.arc(U([(e * 10 - 7, -26), (e * 10 + 7, -10)]), 200 if e < 0 else 270, 340 if e < 0 else 70, fill=WOOD_L, width=P(2.2 * s))
        d.polygon(U([(e * 6, -12), (e * 13, -22), (e * 15, -17), (e * 11, -9)]), fill=WOOD)
    d.polygon(U([(-9, -14), (9, -14), (13, -4), (10, 8), (5, 13), (-5, 13), (-10, 8), (-13, -4)]), fill=WOOD)   # the head
    d.polygon(U([(-6, -13), (6, -13), (3, 4), (-3, 4)]), fill=WOOD_L)                    # the ridge of the snout
    for k in range(3):
        d.line(U([(-11 + k * 0.6, -3 + k * 3), (-6, -1 + k * 3)]), fill=WOOD_D, width=P(0.5 * s))
        d.line(U([(11 - k * 0.6, -3 + k * 3), (6, -1 + k * 3)]), fill=WOOD_D, width=P(0.5 * s))
    d.polygon(U([(-8, 10), (8, 10), (6, 22), (-6, 22)]), fill=(46, 14, 10))              # the open jaws
    d.polygon(U([(-7, 20), (7, 20), (5, 25), (-5, 25)]), fill=WOOD)                      # lower jaw
    for k in range(5):                                                                   # teeth
        tx = -6 + k * 3
        d.polygon(U([(tx - 1, 10), (tx + 1, 10), (tx, 14)]), fill=(232, 220, 196))
        d.polygon(U([(tx - 0.8, 20.5), (tx + 0.8, 20.5), (tx + 0.6, 17)]), fill=(232, 220, 196))
    for e in (-1, 1):
        circle(d, P(cx + e * 2.5 * s), P(cy + 6 * s), P(0.9 * s), fill=WOOD_D)           # nostrils
    em = Image.new('L', (W, H), 0)                                                       # the eyes, glowing red
    for e in (-1, 1):
        ImageDraw.Draw(em).ellipse(U([(e * 6.5 - 2.4, -6), (e * 6.5 + 2.4, -2.6)]), fill=255)
    glow(img, em, 0, 0, (255, 60, 20), P(2.5 * s), 1.3 * eyes)
    paste(img, (255, 150, 60), em, 0, 0, eyes)


def drakkar_back(d, x, y, s, t):
    """A longship seen from behind, sailing away: (x, y) = the waterline under the stern."""
    bob = math.sin(t * 2 + x * 0.1) * 0.6 * s
    y += bob
    for e in (-1, 1):                                                                    # oars, rowing on both sides
        for k in range(4):
            a = math.sin(t * 4 + k * 0.4) * 3 * s
            d.line(Q([(x + e * (20 - k * 2) * s, y - 7 * s - k * 0.6 * s), (x + e * (31 - k * 2) * s + a * e, y + (2 + k * 0.4) * s)]), fill=WOOD_D, width=max(1, P(0.6 * s)))
    d.polygon(Q([(x - 24 * s, y - 9 * s), (x + 24 * s, y - 9 * s), (x + 13 * s, y), (x - 13 * s, y)]), fill=WOOD)   # the hull
    for k in range(3):
        d.line(Q([(x - (22 - k * 3) * s, y - (7 - k * 2) * s), (x + (22 - k * 3) * s, y - (7 - k * 2) * s)]), fill=WOOD_D, width=max(1, P(0.4 * s)))
    cols = [(190, 30, 30), (230, 190, 40), (40, 80, 170), (235, 230, 220)]
    for e in (-1, 1):                                                                    # shields along the sides
        for k in range(4):
            circle(d, P(x + e * (23 - k * 1.2) * s), P(y - (9 + k * 0.2) * s - k * 0 + 0), P(1.6 * s), fill=cols[(k + (e > 0)) % 4])
    d.line(Q([(x, y - 9 * s), (x, y - 46 * s)]), fill=WOOD_D, width=max(1, P(1 * s)))   # the mast
    billow = math.sin(t * 1.5) * 0.6 * s
    top, bot = y - 44 * s, y - 15 * s
    for k in range(6):                                                                   # the striped sail, from behind
        x0, x1 = x - 18 * s + k * 6 * s, x - 12 * s + k * 6 * s
        d.polygon(Q([(x0, top), (x1, top), (x1 + billow * 0.3, bot - 1 * s), (x0 + billow * 0.3, bot - 1 * s)]), fill=(178, 30, 30) if k % 2 else (226, 220, 204))
    d.line(Q([(x - 20 * s, top), (x + 20 * s, top)]), fill=WOOD_D, width=max(1, P(0.9 * s)))
    line(d, Q([(x, y - 9 * s), (x, y - 20 * s), (x + 2 * s, y - 24 * s), (x + 5 * s, y - 24 * s), (x + 5.5 * s, y - 21 * s)]), WOOD_L, max(1, P(1.6 * s)))   # the curled stern post


def dawn_sea(horizon, t, fog):
    img = vgrad([(0, (54, 50, 96)), (max(0.05, horizon / 80 - 0.25), (210, 110, 90)), (horizon / 80, (255, 206, 130)),
                 (horizon / 80 + 0.005, (40, 52, 76)), (1, (16, 22, 40))])
    sm = Image.new('L', (W, H), 0)                                                       # the sun coming up, and its path on the sea
    sd = ImageDraw.Draw(sm)
    circle(sd, P(80), P(horizon + 1), P(7), fill=255)
    glow(img, sm, 0, 0, (255, 190, 110), P(9), 0.9)
    paste(img, (255, 236, 186), sm, 0, 0)
    d = ImageDraw.Draw(img)
    d.rectangle((0, P(horizon + 0.5), W, H), fill=None)
    for k in range(26):                                                                  # waves, closer together far away
        q = (k + (t * 2) % 1) / 26
        wy = horizon + 1 + q * q * (80 - horizon)
        for j in range(12):
            wx = (j * 16 + rnd(k * 13 + j) * 10 + t * 4) % 176 - 8
            near = abs(wx - 80) < 4 + q * 16
            col = (255, 214, 150) if near else mix((70, 90, 120), (120, 140, 170), rnd(k + j))
            ln = 2 + q * 8
            d.line((P(wx), P(wy), P(wx + ln), P(wy)), fill=col, width=max(1, P(0.3 + q * 0.4)))
    return img


def drakkar_spot(t):
    if t < 1.8:                                                                          # 1 fog: the dragon's face comes out of it
        img = vgrad([(0, (150, 156, 164)), (1, (90, 98, 108))])
        d = ImageDraw.Draw(img)
        a = ease(phase(t, 0, 1.8))
        dragon_head(d, img, 80, 44, 1.4 + 0.25 * a, 0.5 + 0.5 * a)
        return fog_layer(img, t, 0.95 - 0.55 * a)
    if t < 2.8:                                                                          # 2 down the stem: the waves at the bow
        p = ease(phase(t, 1.8, 2.3))
        off = p * 74
        img = vgrad([(0, (150, 156, 164)), (1, (110, 118, 128))])
        d = ImageDraw.Draw(img)
        wl = 116 - off                                                                   # the waterline
        d.rectangle((0, min(P(wl), H), W, H), fill=(44, 60, 74))
        for e in (-1, 1):                                                                # the bow: planks opening out
            d.polygon(Q([(80, 20 - off), (80 + e * 3, 20 - off), (80 + e * 40, wl), (80, wl)]), fill=WOOD if e < 0 else mix(WOOD, (0, 0, 0), 0.25))
            for k in range(5):
                d.line(Q([(80 + e * 2, 30 - off + k * 16), (80 + e * (10 + k * 7), wl)]), fill=WOOD_D, width=P(0.5))
        dragon_head(d, img, 80, 30 - off, 1.8, 1.0)
        for k in range(30):                                                              # the bow cuts the waves: foam and spray
            u = (t * 1.6 + rnd(k + 9100)) % 1
            e = -1 if k % 2 else 1
            fx, fy = 80 + e * (40 + u * 50), wl + u * 30 - math.sin(u * math.pi) * 10
            circle(d, P(fx), P(fy), P(0.8 + 1.4 * (1 - u)), fill=(236, 242, 246))
        for k in range(10):                                                              # waves coming at us
            wy = wl + ((k * 4 + t * 26) % 40)
            d.arc((P(-10 + k * 17), P(wy - 1.5), P(10 + k * 17), P(wy + 1.5)), 180, 360, fill=(140, 166, 184), width=P(0.7))
        return fog_layer(img, t, 0.45)
    if t < 4.0:                                                                          # 3 the camera turns: the ship from behind
        img = dawn_sea(34, t, 0.4)
        d = ImageDraw.Draw(img)
        sc = 1.2 - 0.12 * phase(t, 2.8, 4.0)
        for e in (-1, 1):                                                                # the wake, towards us
            for k in range(6):
                d.line(Q([(80 + e * (13 * sc + k * 3), 74 + k * 2), (80 + e * (30 * sc + k * 10), 82)]), fill=(196, 214, 226), width=P(0.5))
        drakkar_back(d, 80, 74, sc, t)
        img = fog_layer(img, t, 0.35 * (1 - phase(t, 2.8, 4.0)))
        if t < 2.95:                                                                     # a quick turn: blurred sideways
            img = img.filter(ImageFilter.BoxBlur(P(4) * (1 - phase(t, 2.8, 2.95)) + 0.01))
        return img
    u = ease(phase(t, 4.0, 5.4))                                                         # 4 wide and a little higher: the fleet, towards the dawn
    horizon = 34 - 8 * u
    img = dawn_sea(horizon, t, 0)
    d = ImageDraw.Draw(img)
    back = 1.0 * u * 2.0
    rise = 1 + 0.6 * u
    fleet = [(0, 1.0), (-38, 1.9), (42, 2.2), (-74, 3.0), (16, 3.5), (80, 4.1), (-40, 4.6), (56, 5.4), (-96, 5.8), (-12, 6.6),
             (104, 6.9), (30, 7.8), (-66, 8.4), (78, 9.4), (-120, 9.8)]
    for wx, wd in sorted(fleet, key=lambda f: -f[1]):                                    # far ships first
        z = wd + back + (t - 4.0) * 0.15
        sc = 1.2 / z
        sx, sy = 80 + wx * sc * (1 + 1.4 * u), horizon + 40 * rise / z                # the wider the shot, the wider the fleet
        if sy < horizon + 0.5 or sc < 0.05:
            continue
        drakkar_back(d, sx, sy, sc, t + wd)
    if t > 5.0:
        a = ease(phase(t, 5.0, 5.6))
        title(img, WORD2, 'roman', P(80), P(12), P(110), P(16), [(0, (255, 244, 190)), (0.5, (232, 172, 66)), (1, (160, 96, 24))],
              outline=(60, 30, 8), ow=0.7, glowc=(255, 200, 110), gr=P(3), gs=0.7 * a, alpha=a)
    return img


# ---------------------------------------------------------------- 31 the harlequin and the tomatoes (8 s)
HQ = [(206, 30, 40), (40, 150, 70), (240, 200, 40)]                                      # the harlequin's red, green, yellow


def tomato(d, x, y, r):
    circle(d, P(x), P(y), P(r), fill=(214, 34, 30))
    circle(d, P(x - r * 0.35), P(y - r * 0.35), P(r * 0.3), fill=(250, 120, 100))         # shine
    for a in range(5):                                                                   # the green star on top
        aa = a * 1.256
        d.line((P(x), P(y - r * 0.8), P(x + math.cos(aa) * r * 0.55), P(y - r * 0.8 + math.sin(aa) * r * 0.3)), fill=(40, 130, 40), width=max(1, P(r * 0.22)))


def splat(d, x, y, r, seed):
    pts = []
    for k in range(14):
        a = k / 14 * math.pi * 2
        rr = r * (0.6 + 0.6 * rnd(seed + k))
        pts.append((P(x + math.cos(a) * rr), P(y + math.sin(a) * rr * 0.7)))
    d.polygon(pts, fill=(200, 26, 24))
    for k in range(4):
        a = rnd(seed + k + 20) * math.pi * 2
        circle(d, P(x + math.cos(a) * r * 1.5), P(y + math.sin(a) * r), P(r * 0.2), fill=(200, 26, 24))


def harlequin(d, x, y, s, pose):
    """The harlequin: diamond costume, white face, black mask, two-pointed hat. (x, y) = the hips.
    pose: la, ra (arms from straight down, + = right), ll, rl (legs), bend (upper body forward), rot (all of him),
    splat, fire (mouth open)."""
    g = pose.get
    rot_ = g('rot', 0)
    def R(pts, pivot=None, a=0.0):
        pts = [(x + px * s, y + py * s) for px, py in pts]
        if a:
            px0, py0 = x + pivot[0] * s, y + pivot[1] * s
            pts = rot(pts, px0, py0, a)
        return Q(rot(pts, x, y, rot_))
    bend = g('bend', 0)
    lean = g('lean', 0)                                                                  # bowing towards us: the upper body looks shorter
    def UP(pts): return R([(px, py * (1 - 0.45 * lean)) for px, py in pts], (0, 0), bend)   # the upper body, bent at the hips
    def oval(x0, y0, x1, y1, a0=0.0, a1=2 * math.pi, n=18):                              # ellipses as polygons: they turn with him
        cx, cy, rx, ry = (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2, (y1 - y0) / 2
        return [(cx + rx * math.cos(a0 + (a1 - a0) * k / n), cy + ry * math.sin(a0 + (a1 - a0) * k / n)) for k in range(n + 1)]
    for lx, a, col in ((-3, g('ll', 0.15), HQ[1]), (3, g('rl', -0.15), HQ[0])):          # legs: one green, one red
        knee = (lx + math.sin(a) * 11, math.cos(a) * 11)
        foot = (knee[0] + math.sin(a * 0.6) * 11, knee[1] + math.cos(a * 0.6) * 11)
        d.line(R([(lx, 0), knee, foot]), fill=col, width=P(3.4 * s), joint='curve')
        d.polygon(R([(foot[0] - 2, foot[1] - 1), (foot[0] + 3, foot[1] - 1), (foot[0] + 4, foot[1] + 1), (foot[0] - 2, foot[1] + 1)]), fill=(20, 20, 24))
    d.polygon(UP([(-7, -17), (7, -17), (6, 2), (-6, 2)]), fill=HQ[2])                    # torso, yellow, with diamonds
    for i in range(3):
        for j in range(4):
            cx, cy = -4 + i * 4, -14 + j * 4.4
            d.polygon(UP([(cx, cy - 2.2), (cx + 2, cy), (cx, cy + 2.2), (cx - 2, cy)]), fill=HQ[(i + j) % 2])
    for sx_, a in ((-7, g('la', 0.3)), (7, g('ra', -0.3))):                               # arms
        el = (sx_ + math.sin(a) * 8, -16 + math.cos(a) * 8)
        hd = (el[0] + math.sin(a) * 7, el[1] + math.cos(a) * 7)
        d.line(UP([(sx_, -16), el]), fill=HQ[0] if sx_ < 0 else HQ[1], width=P(2.8 * s))
        d.line(UP([el, hd]), fill=HQ[1] if sx_ < 0 else HQ[0], width=P(2.4 * s))
        d.polygon(UP(oval(hd[0] - 1.6, hd[1] - 1.6, hd[0] + 1.6, hd[1] + 1.6)), fill=(250, 250, 250))   # white gloves
    ruff = []                                                                            # the white ruff
    for k in range(17):
        a = k / 16 * math.pi * 2
        rr = 5.4 if k % 2 else 4.2
        ruff.append((math.cos(a) * rr, -18 + math.sin(a) * rr * 0.45))
    d.polygon(UP(ruff), fill=(250, 250, 250))
    d.polygon(UP(oval(-5, -29, 5, -19)), fill=(250, 246, 240))                           # white face
    d.polygon(UP([(-5, -26), (5, -26), (5, -23.4), (-5, -23.4)]), fill=(20, 20, 24))     # the black mask
    for e in (-1, 1):
        d.polygon(UP(oval(e * 2.2 - 0.8, -25.2, e * 2.2 + 0.8, -24.2)), fill=(250, 246, 240))
    circle_pts = UP([(0, -22)])[0]
    circle(d, circle_pts[0], circle_pts[1], P(1 * s), fill=(220, 30, 30))                 # red nose
    if g('fire', 0) > 0:
        d.polygon(UP(oval(-1.6, -21, 1.6, -19)), fill=(60, 10, 10))
    else:
        d.line(UP(oval(-2.6, -22.5, 2.6, -19.5, 0.35, 2.8, 8)), fill=(200, 30, 30), width=P(0.6 * s))
    d.polygon(UP([(-6, -27), (6, -27), (11, -33), (3, -29.5), (0, -31), (-3, -29.5), (-11, -33)]), fill=(26, 26, 30))   # the hat
    for e in (-1, 1):
        c = UP([(e * 11, -33)])[0]
        circle(d, c[0], c[1], P(1 * s), fill=(240, 200, 40))                             # bells
    if g('splat', 0):
        c = UP([(0.5, -23)])[0]
        splat(d, c[0] / S, c[1] / S, 3.4 * s, 9900)
    return UP([(0, -20)])[0]                                                             # the mouth, drawing pixels


def stage(light=1.0, cone=False):
    img = vgrad([(0, (40, 10, 16)), (0.72, (70, 24, 26)), (0.73, (120, 76, 40)), (1, (80, 48, 24))])
    d = ImageDraw.Draw(img)
    for k in range(10):                                                                  # floor boards
        d.line((P(k * 17), P(58), P(k * 26 - 40), P(80)), fill=(90, 56, 30), width=P(0.4))
    for e in (-1, 1):                                                                    # red curtains
        x0 = 0 if e < 0 else 160
        for k in range(5):
            cx = x0 - e * (4 + k * 5)
            d.polygon(Q([(cx - 3, 0), (cx + 3, 0), (cx + 2.4, 62), (cx - 2.4, 62)]), fill=mix((150, 20, 30), (110, 10, 20), k % 2))
    d.rectangle((0, 0, W, P(6)), fill=(130, 16, 26))
    if cone:                                                                             # everything dark but the spotlight's cone
        dark = Image.new('RGB', (W, H), (6, 4, 6))
        m = Image.new('L', (W, H), 255)
        md = ImageDraw.Draw(m)
        md.polygon(Q([(74, 0), (86, 0), (104, 70), (56, 70)]), fill=60)
        md.ellipse((P(54), P(64), P(106), P(76)), fill=0)
        img.paste(dark, (0, 0), m.filter(ImageFilter.GaussianBlur(P(2))))
    elif light < 1:
        img = Image.blend(Image.new('RGB', (W, H), (0, 0, 0)), img, light)
    return img


def audience(t, happy):
    img = vgrad([(0, (30, 8, 12)), (1, (12, 4, 6))])
    gl = Image.new('L', (W, H), 0)
    ImageDraw.Draw(gl).ellipse((P(20), P(-40), P(140), P(20)), fill=90)                  # the light from the stage
    img.paste((255, 210, 160), (0, 0, W, H), gl.filter(ImageFilter.GaussianBlur(P(8))))
    d = ImageDraw.Draw(img)
    for row in range(3):
        y = 34 + row * 18
        sc = 0.8 + row * 0.25
        for k in range(9 - row):
            x = 8 + k * (19 + row * 3) + (row % 2) * 8
            i = row * 10 + k
            shirt = mix((40, 40, 70), (100, 40, 40), rnd(i + 700))
            skin = mix((250, 220, 190), (150, 100, 70), rnd(i + 701))
            d.chord((P(x - 7 * sc), P(y - 2 * sc), P(x + 7 * sc), P(y + 12 * sc)), 180, 360, fill=shirt)
            hy = y - 5 * sc + (math.sin(t * 20 + i) * 0.6 if happy else 0)
            circle(d, P(x), P(hy), P(4.2 * sc), fill=skin)
            circle(d, P(x), P(hy - 2.8 * sc), P(3.2 * sc), fill=mix((30, 20, 10), (120, 70, 30), rnd(i + 702)))   # hair
            circle(d, P(x), P(hy), P(3.6 * sc), fill=skin)
            for e in (-1, 1):
                circle(d, P(x + e * 1.4 * sc), P(hy - 0.4 * sc), P(0.45 * sc), fill=(20, 10, 10))
                if not happy:                                                            # frowning brows
                    d.line(Q([(x + e * 0.6 * sc, hy - 1.4 * sc), (x + e * 2.4 * sc, hy - 2.2 * sc)]), fill=(20, 10, 10), width=P(0.4 * sc))
            if happy:
                d.chord((P(x - 1.8 * sc), P(hy + 0.4 * sc), P(x + 1.8 * sc), P(hy + 2.8 * sc)), 0, 180, fill=(120, 20, 20))
                clap = abs(math.sin(t * 18 + i)) * 2.2 * sc                              # clapping hands
                for e in (-1, 1):
                    circle(d, P(x + e * (0.6 * sc + clap)), P(hy + 5.6 * sc), P(1.3 * sc), fill=skin)
            else:
                d.arc((P(x - 1.8 * sc), P(hy + 1.6 * sc), P(x + 1.8 * sc), P(hy + 3.8 * sc)), 200, 340, fill=(120, 20, 20), width=P(0.5 * sc))
                if rnd(i + 703) > 0.6:                                                   # one with a tomato, about to throw
                    tomato(d, x + 4 * sc, hy - 5 * sc - math.sin(t * 8 + i) * 2, 1.6 * sc)
    if not happy:
        title(img, 'BOO!', 'fight', P(122), P(12), P(36), P(12), (240, 220, 200), outline=(60, 10, 10), ow=0.5, alpha=clamp((t - 1.7) * 5))
    else:
        for k in range(30):                                                              # confetti
            cx = (rnd(k + 720) * 170 + t * 6) % 170 - 5
            cy = (rnd(k + 721) * 90 + t * (20 + rnd(k + 722) * 20)) % 90 - 5
            d.rectangle((P(cx), P(cy), P(cx + 1.2), P(cy + 0.8)), fill=HQ[k % 3])
    return img


TOM_TEXT = None


def tomato_title(img, t, t0):
    """QuasiOS written with the tomatoes thrown at him: each flies in and lands in its place."""
    global TOM_TEXT
    if TOM_TEXT is None:
        f = fit('black', WORD2, P(144), P(40))
        m = text_mask(WORD2, f)
        ox, oy = P(80) - m.width // 2, P(42) - m.height // 2
        pts, step = [], P(2.7)
        for yy in range(step // 2, m.height, step):
            for xx in range(step // 2 + (yy // step % 2) * step // 2, m.width, step):
                if m.getpixel((xx, yy)) > 140:
                    pts.append(((ox + xx) / S, (oy + yy) / S))
        TOM_TEXT = pts
    d = ImageDraw.Draw(img)
    for k, (tx, ty) in enumerate(TOM_TEXT):
        st = t0 + (tx - 8) / 144 * 0.7 + rnd(k + 9300) * 0.15                            # left to right, a little at random
        u = clamp((t - st) / 0.35)
        if u <= 0:
            continue
        sx, sy = tx + (rnd(k + 9301) - 0.5) * 60, 95
        x, y = lerp(sx, tx, u), lerp(sy, ty, u) - math.sin(u * math.pi) * 24
        tomato(d, x, y, 1.45)


def clown_spot(t):
    if t < 1.6:                                                                          # 1 on stage, performing; tomatoes fly in
        img = stage()
        d = ImageDraw.Draw(img)
        wave = math.sin(t * 7)
        harlequin(d, 80 + math.sin(t * 3) * 6, 52 - abs(math.sin(t * 7)) * 2, 1.0, dict(la=2.4 + wave * 0.4, ra=-2.4 + wave * 0.4, ll=0.2, rl=-0.2))
        for k in range(5):
            st = 0.4 + k * 0.22
            u = clamp((t - st) / 0.5)
            if 0 < u < 1:
                tomato(d, lerp(20 + k * 30, 60 + k * 14, u), lerp(84, 40 + k * 4, u) - math.sin(u * math.pi) * 20, 1.6)
            elif u >= 1:
                splat(d, 60 + k * 14, 66 + (k % 2) * 6, 2.4, k * 31)                    # missed: on the boards
        return img
    if t < 2.4:                                                                          # 2 the audience is not happy
        return audience(t, False)
    if t < 4.6:                                                                          # 3 hit, down, up again: flips, juggling, fire
        img = stage()
        d = ImageDraw.Draw(img)
        x, y, pose = 80, 52, dict(la=0.4, ra=-0.4)
        if t < 2.55:
            tomato(d, lerp(120, 82, phase(t, 2.4, 2.55)), lerp(80, 30, phase(t, 2.4, 2.55)), 1.8)
        elif t < 3.0:                                                                    # hit in the face: he falls back
            f = ease(phase(t, 2.55, 2.85))
            pose = dict(la=2.0, ra=-2.0, ll=0.4, rl=-0.1, rot=-1.45 * f, splat=1)
            y = 52 + 14 * f
        elif t < 3.25:                                                                   # ...and springs up
            u = phase(t, 3.0, 3.25)
            pose = dict(la=2.8, ra=-2.8, rot=-1.45 * (1 - u), splat=1)
            y = 66 - 14 * u - math.sin(u * math.pi) * 10
        elif t < 3.75:                                                                   # two flips in the air
            u = phase(t, 3.25, 3.75)
            pose = dict(la=1.4, ra=-1.4, ll=1.2, rl=1.0, rot=u * math.pi * 4, splat=1)
            y = 52 - math.sin(u * math.pi) * 18
        elif t < 4.2:                                                                    # juggling
            pose = dict(la=1.2 + math.sin(t * 16) * 0.3, ra=-1.2 - math.sin(t * 16) * 0.3, splat=1)
            for k in range(3):
                ph = (t * 2.2 + k / 3) % 1
                bx = 80 + math.cos(ph * math.pi * 2) * 8
                by = 30 - math.sin(ph * math.pi) * 14 if ph < 0.5 else 30 + (ph - 0.5) * 6
                circle(d, P(bx), P(by), P(1.6), fill=HQ[k])
        else:                                                                            # fire!
            pose = dict(la=2.6, ra=-0.6, bend=-0.35, fire=1, splat=1)
        mouth = harlequin(d, x, y, 1.0, pose)
        if pose.get('fire'):
            u = phase(t, 4.2, 4.35)
            fm = Image.new('L', (W, H), 0)
            mx, my = mouth[0] / S, mouth[1] / S
            ImageDraw.Draw(fm).polygon(Q([(mx, my), (mx + 44 * u, my - 30 * u - 6), (mx + 50 * u, my - 18 * u + 6)]), fill=255)
            fm = fm.filter(ImageFilter.GaussianBlur(P(1.2)))
            glow(img, fm, 0, 0, (255, 120, 20), P(4), 1.2)
            paste(img, [(0, (255, 250, 200)), (1, (255, 150, 30))] if False else (255, 200, 80), fm, 0, 0)
        return img
    if t < 5.4:                                                                          # 4 now they applaud
        return audience(t, True)
    img = stage(cone=True)                                                               # 5 the bow, the spotlight, it closes
    d = ImageDraw.Draw(img)
    bow = math.sin(math.pi * phase(t, 5.5, 6.2))
    harlequin(d, 80, 52, 1.0, dict(la=0.3 + 1.6 * bow, ra=-0.3 - 1.4 * bow, lean=bow, ll=0.1, rl=-0.1, splat=1))   # one hand on the belly, one arm out
    if t > 6.2:                                                                          # the iris closes on him
        r = 110 * (1 - ease(phase(t, 6.2, 6.7)))
        m = Image.new('L', (W, H), 255)
        ImageDraw.Draw(m).ellipse((P(80 - r), P(36 - r), P(80 + r), P(36 + r)), fill=0)
        img.paste((0, 0, 0), (0, 0), m)
    if t > 6.75:
        img = Image.new('RGB', (W, H), (0, 0, 0))
        tomato_title(img, t, 6.8)
    return img


SCENES += [('31-harlequin', clown_spot, 8.0)]
