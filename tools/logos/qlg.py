# Helpers for the QuasiOS intro logos kept on the microSD (.qlg files).
# Frames are drawn at 4x the screen size (640x320) and scaled down, so the
# edges come out smooth on the 160x80 screen. Then one palette of up to 256
# colours for the whole animation, and the frames are packed (format in
# src/logo.h, namespace qlg).
import math, os, struct, subprocess
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops

S = 4                      # drawing scale
SW, SH = 160, 80           # screen
W, H = SW * S, SH * S
MS = 50                    # ms per frame (20 fps)
DUR = 5.0                  # seconds
NF = round(DUR * 1000 / MS)


def P(v):
    return int(round(v * S))


# ---------- fonts: free fonts found on the PC ----------
_FILES = None
FONT = {
    'fight': 'Roboto-BlackItalic.ttf', 'black': 'Inter-Black.ttf', 'roman': 'C059-Bold.otf',
    'script': 'Z003-MediumItalic.otf', 'round': 'URWGothic-Demi.otf', 'cond': 'RobotoCondensed-Bold.ttf',
    'lato': 'Lato-Black.ttf', 'mono': 'DejaVuSansMono-Bold.ttf', 'scifi': 'Michroma-Regular.ttf',
    'sans': 'DejaVuSans-Bold.ttf', 'runic': 'NotoSansRunic-Regular.ttf',
    'gothic': 'UnifrakturCook-Bold.ttf',   # blackletter, Google Fonts (SIL OFL)
}


def fontfile(key):
    global _FILES
    if _FILES is None:
        _FILES = subprocess.run(['fc-list', '-f', '%{file}\n'], capture_output=True, text=True).stdout.split('\n')
    base = FONT[key]
    for f in _FILES:
        if os.path.basename(f) == base:
            return f
    raise SystemExit('font not found: ' + base + ' (install it, or change FONT in qlg.py)')


_FC = {}


def F(key, px):
    k = (key, int(px))
    if k not in _FC:
        _FC[k] = ImageFont.truetype(fontfile(key), int(px))
    return _FC[k]


def fit(key, txt, maxw, maxh, stroke=0):
    """The biggest font size (S pixels) whose text fits maxw x maxh (S pixels)."""
    lo, hi = 4, 600
    while lo < hi:
        m = (lo + hi + 1) // 2
        l, t, r, b = F(key, m).getbbox(txt, stroke_width=stroke)
        if r - l <= maxw and b - t <= maxh:
            lo = m
        else:
            hi = m - 1
    return F(key, lo)


# ---------- small maths ----------
def clamp(x, a=0.0, b=1.0):
    return max(a, min(b, x))


def ease(x):
    x = clamp(x)
    return x * x * (3 - 2 * x)


def lerp(a, b, x):
    return a + (b - a) * x


def mix(c1, c2, x):
    x = clamp(x)
    return tuple(int(round(lerp(a, b, x))) for a, b in zip(c1, c2))


def phase(t, a, b):
    """0 before a, 1 after b, linear between."""
    return clamp((t - a) / (b - a))


def rnd(i):
    """A repeatable pseudo-random number 0..1 for an integer."""
    x = (i * 2654435761 + 12345) & 0xFFFFFFFF
    x ^= x >> 15; x = (x * 2246822519) & 0xFFFFFFFF; x ^= x >> 13
    return (x & 0xFFFFFF) / 0x1000000


# ---------- drawing ----------
def canvas(c=(0, 0, 0)):
    return Image.new('RGB', (W, H), c)


def vgrad(stops, w=W, h=H):
    """Vertical gradient; stops = [(pos 0..1, colour), ...]."""
    col = Image.new('RGB', (1, h))
    px = col.load()
    for y in range(h):
        p = y / max(1, h - 1)
        for i in range(len(stops) - 1):
            a, b = stops[i], stops[i + 1]
            if a[0] <= p <= b[0]:
                px[0, y] = mix(a[1], b[1], (p - a[0]) / max(1e-6, b[0] - a[0]))
                break
        else:
            px[0, y] = stops[-1][1] if p > stops[-1][0] else stops[0][1]
    return col.resize((w, h))


def text_mask(txt, font, stroke=0):
    l, t, r, b = font.getbbox(txt, stroke_width=stroke)
    m = Image.new('L', (r - l, b - t), 0)
    ImageDraw.Draw(m).text((-l, -t), txt, font=font, fill=255, stroke_width=stroke, stroke_fill=255)
    return m


def paste(img, fill, mask, x, y, alpha=1.0):
    """fill = a colour or an image of the mask's size."""
    if alpha < 1:
        mask = mask.point(lambda v: int(v * clamp(alpha)))
    if isinstance(fill, list):
        fill = vgrad(fill, mask.width, mask.height)
    if isinstance(fill, tuple):
        img.paste(fill, (int(x), int(y), int(x) + mask.width, int(y) + mask.height), mask)
    else:
        img.paste(fill, (int(x), int(y)), mask)


def glow(img, mask, x, y, color, radius, strength=1.0):
    pad = int(radius * 3)
    m = Image.new('L', (mask.width + 2 * pad, mask.height + 2 * pad), 0)
    m.paste(mask, (pad, pad))
    m = m.filter(ImageFilter.GaussianBlur(radius))
    if strength != 1:
        m = m.point(lambda v: min(255, int(v * strength)))
    paste(img, color, m, x - pad, y - pad)


def title(img, txt, key, cx, cy, maxw, maxh, fill, outline=None, ow=0, glowc=None, gr=0, gs=1.0,
          shadow=None, sd=(0, 0), alpha=1.0, scale=1.0, font=None):
    """Text centred on (cx, cy) in S pixels; fill = colour or [(pos, colour)] gradient."""
    f = font or fit(key, txt, maxw, maxh, P(ow) if outline else 0)
    if scale != 1:
        f = F(key, max(4, int(f.size * scale)))
    m = text_mask(txt, f)
    x, y = cx - m.width / 2, cy - m.height / 2
    if glowc:
        glow(img, m, x, y, glowc, gr, gs * alpha)
    if shadow:
        paste(img, shadow, text_mask(txt, f, P(ow)) if outline else m, x + sd[0] - (P(ow) if outline else 0), y + sd[1] - (P(ow) if outline else 0), alpha)
    if outline:
        om = text_mask(txt, f, P(ow))
        paste(img, outline, om, x - P(ow), y - P(ow), alpha)
    g = fill if isinstance(fill, tuple) else vgrad(fill, m.width, m.height)
    paste(img, g, m, x, y, alpha)
    return f, (x, y, m.width, m.height), m


def line(d, pts, col, w):
    d.line(pts, fill=col, width=w, joint='curve')
    r = w / 2
    for (x, y) in (pts[0], pts[-1]):
        d.ellipse((x - r, y - r, x + r, y + r), fill=col)


def circle(d, x, y, r, fill=None, outline=None, width=1):
    d.ellipse((x - r, y - r, x + r, y + r), fill=fill, outline=outline, width=width)


def rot(pts, cx, cy, a):
    c, s = math.cos(a), math.sin(a)
    return [(cx + (x - cx) * c - (y - cy) * s, cy + (x - cx) * s + (y - cy) * c) for x, y in pts]


def over(img, layer_rgb, mask):
    img.paste(layer_rgb, (0, 0), mask)


def shake(img, dx, dy):
    return ImageChops.offset(img, int(dx), int(dy))


# ---------- packing ----------
def to_screen(frames):
    return [f.resize((SW, SH), Image.LANCZOS) for f in frames]


def palette_of(small):
    step = max(1, len(small) // 24)
    sample = small[::step]
    sheet = Image.new('RGB', (SW, SH * len(sample)))
    for i, f in enumerate(sample):
        sheet.paste(f, (0, i * SH))
    return sheet.quantize(256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)


def encode(cur, prev):
    out = bytearray()
    n = len(cur)
    i = 0

    def skip_at(j):
        k = 0
        while prev is not None and j + k < n and k < 128 and cur[j + k] == prev[j + k]:
            k += 1
        return k

    def run_at(j):
        k = 1
        while j + k < n and k < 64 and cur[j + k] == cur[j]:
            k += 1
        return k

    while i < n:
        s = skip_at(i)
        r = run_at(i)
        if s >= 2 and s >= r:
            out.append(0x80 | (s - 1)); i += s
        elif r >= 3:
            out += bytes((r - 1, cur[i])); i += r
        else:
            j, lit = i, []
            while j < n and len(lit) < 64:
                if lit and (skip_at(j) >= 3 or run_at(j) >= 3):
                    break
                lit.append(cur[j]); j += 1
            out.append(0x40 | (len(lit) - 1)); out += bytes(lit); i = j
    return out


STEADY = 30                # a pixel whose colour changes less than this (|dR|+|dG|+|dB|) keeps the old one


def steady(frames_idx, colours):
    """Keeps pixels that change only a little (gradients, fog, glows flickering between
    neighbouring palette colours): fewer changed pixels, smaller files, faster on the board."""
    rgb = [tuple(colours[i * 3:i * 3 + 3]) for i in range(len(colours) // 3)]
    close = [bytes(1 if sum(abs(a - b) for a, b in zip(rgb[i], rgb[j])) <= STEADY else 0 for j in range(len(rgb))) for i in range(len(rgb))]
    out, prev = [], None
    for cur in frames_idx:
        cur = bytearray(cur)
        if prev is not None:
            for i, (a, b) in enumerate(zip(cur, prev)):
                if a != b and close[a][b]:
                    cur[i] = b
        out.append(bytes(cur))
        prev = cur
    return out


def write_qlg(path, frames_big):
    small = to_screen(frames_big)
    pal = palette_of(small)
    q = [f.quantize(palette=pal, dither=Image.Dither.NONE) for f in small]
    colours = pal.getpalette()[:768]
    used = max(max(f.tobytes()) for f in q) + 1
    idx = steady([f.tobytes() for f in q], colours[:used * 3])
    q = []
    for b in idx:                                                          # the frames as they will be shown (previews)
        im = Image.frombytes('P', (SW, SH), b)
        im.putpalette(colours)
        q.append(im)
    data = bytearray(b'QLG1' + struct.pack('<HHHHH', SW, SH, len(q), MS, used))
    data += bytes(colours[:used * 3])
    prev = None
    for cur in idx:
        data += encode(cur, prev)
        prev = cur
    with open(path, 'wb') as fh:
        fh.write(data)
    return q, len(data)
