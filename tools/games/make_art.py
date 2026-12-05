#!/usr/bin/env python3
# The pictures of the games: titles and big words in the style of the intro spots
# (the gradient italic of "FIGHT!", the stone letters of the barbarian, the
# blackletter tattoo of the pterodactyl). Made at the games' own pixel size (their
# screen is 320x200), with few colours and hard edges, like the early 90s.
#   python3 tools/games/make_art.py        writes examples/script-apps/<game>/*.png
import os, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'logos'))
from qlg import fontfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
APPS = os.path.join(ROOT, 'examples', 'script-apps')

FIRE = [(255, 246, 170), (255, 214, 64), (255, 160, 20), (240, 96, 16), (200, 40, 12)]      # the spot's "FIGHT!"
STONE = [(226, 226, 218), (196, 196, 188), (160, 160, 152), (124, 124, 118), (92, 92, 88)]  # the barbarian's QuasiOS
COLD = [(230, 250, 255), (150, 225, 255), (60, 170, 255), (30, 110, 230), (20, 60, 170)]


def word(txt, key, h, bands, outline=(16, 8, 8), ow=2, shadow=2, skew=0.0, track=0):
    """A word `h` pixels tall: gradient in bands, a dark outline, a drop shadow."""
    f = ImageFont.truetype(fontfile(key), int(h * 1.25))
    x0, y0, x1, y1 = f.getbbox(txt)
    w = x1 - x0 + track * (len(txt) - 1) + 4
    hh = y1 - y0 + 4
    m = Image.new('L', (w + int(abs(skew) * hh) + 4, hh), 0)
    d = ImageDraw.Draw(m)
    x = 2 + int(abs(skew) * hh) if skew < 0 else 2
    if track:
        for ch in txt:
            d.text((x - x0, 2 - y0), ch, font=f, fill=255)
            x += f.getlength(ch) + track
    else:
        d.text((x - x0, 2 - y0), txt, font=f, fill=255)
    if skew:
        m = m.transform(m.size, Image.AFFINE, (1, skew, 0, 0, 1, 0), Image.BICUBIC)
    m = m.resize((max(1, round(m.width * h / m.height)), h), Image.LANCZOS).point(lambda v: 255 if v > 110 else 0)
    pad = ow + shadow + 1
    W, H = m.width + pad * 2, m.height + pad * 2
    mask = Image.new('L', (W, H), 0); mask.paste(m, (pad, pad))
    grad = Image.new('RGB', (W, H))
    gd = ImageDraw.Draw(grad)
    for y in range(H):                                  # the gradient, in bands
        k = min(len(bands) - 1, max(0, int((y - pad) / max(1, m.height) * len(bands))))
        gd.line((0, y, W, y), fill=bands[k])
    out = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    edge = mask.filter(ImageFilter.MaxFilter(ow * 2 + 1)) if ow else mask
    sh = Image.new('L', (W, H), 0); sh.paste(edge, (shadow, shadow))
    out.paste((0, 0, 0, 255), (0, 0), sh)
    out.paste(outline + (255,), (0, 0), edge)
    out.paste(grad, (0, 0), mask)
    if bands is FIRE or bands is COLD:                  # a thin light line on the top of the letters
        top = ImageChops_top(mask)
        out.paste((255, 255, 235, 255), (0, 0), top)
    return out


def ImageChops_top(mask):
    """The top edge of the letters, one pixel: a highlight."""
    from PIL import ImageChops
    down = Image.new('L', mask.size, 0); down.paste(mask, (0, 1))
    return ImageChops.subtract(mask, down).point(lambda v: 255 if v > 128 else 0)


def tattoo(txt, h, ink=(30, 20, 18)):
    """The pterodactyl's tattoo: blackletter, ink only."""
    f = ImageFont.truetype(fontfile('gothic'), h * 3)
    x0, y0, x1, y1 = f.getbbox(txt)
    m = Image.new('L', (x1 - x0 + 8, y1 - y0 + 8), 0)
    ImageDraw.Draw(m).text((4 - x0, 4 - y0), txt, font=f, fill=255)
    m = m.resize((max(1, round(m.width * h / m.height)), h), Image.LANCZOS).point(lambda v: 255 if v > 100 else 0)
    out = Image.new('RGBA', m.size, (0, 0, 0, 0))
    out.paste(ink + (255,), (0, 0), m)
    return out


def save(img, game, name):
    p = os.path.join(APPS, game, name)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    img.save(p, optimize=True)
    print(f'{game}/{name:16s} {img.width}x{img.height}  {os.path.getsize(p)} B')


def stack(*imgs, gap=2):
    w = max(i.width for i in imgs); h = sum(i.height for i in imgs) + gap * (len(imgs) - 1)
    out = Image.new('RGBA', (w, h), (0, 0, 0, 0)); y = 0
    for i in imgs:
        out.paste(i, ((w - i.width) // 2, y), i); y += i.height + gap
    return out


if __name__ == '__main__':
    # racing
    save(stack(word('QUASI', 'fight', 26, FIRE), word('RACER', 'fight', 34, FIRE)), 'quasi-racer', 'title.png')
    save(word('GO!', 'fight', 40, FIRE), 'quasi-racer', 'go.png')
    save(word('CHECKPOINT', 'fight', 22, COLD), 'quasi-racer', 'check.png')
    save(word('TIME OVER', 'fight', 30, FIRE), 'quasi-racer', 'timeover.png')
    save(word('FINISH!', 'fight', 34, FIRE), 'quasi-racer', 'finish.png')
    # boxing: the words of the spot
    save(stack(word('IRON', 'fight', 28, FIRE), word('GLOVES', 'fight', 34, FIRE)), 'iron-gloves', 'title.png')
    for r in (1, 2, 3):
        save(word(f'ROUND {r}', 'fight', 22, FIRE), 'iron-gloves', f'round{r}.png')
    save(word('FIGHT!', 'fight', 40, FIRE), 'iron-gloves', 'fight.png')
    save(word('K.O.', 'fight', 46, FIRE), 'iron-gloves', 'ko.png')
    save(word('YOU WIN', 'fight', 30, FIRE), 'iron-gloves', 'win.png')
    save(word('YOU LOSE', 'fight', 30, COLD), 'iron-gloves', 'lose.png')
    save(word('CHAMPION!', 'fight', 30, FIRE), 'iron-gloves', 'champ.png')
    # the viking: stone letters, as in the barbarian's spot
    save(stack(word('VIKING', 'roman', 30, STONE, track=1), word('FURY', 'roman', 34, STONE, track=2)), 'viking-fury', 'title.png')
    save(word('GO!', 'roman', 30, STONE), 'viking-fury', 'go.png')
    save(word('THE ORC', 'roman', 26, FIRE), 'viking-fury', 'boss.png')
    save(word('VICTORY', 'roman', 30, STONE, track=1), 'viking-fury', 'victory.png')
    save(word('GAME OVER', 'roman', 26, STONE), 'viking-fury', 'gameover.png')
    save(word('QuasiOS', 'roman', 30, STONE), 'viking-fury', 'quasios.png')
    # the pterodactyl: the tattoo on its wing, and the title
    save(tattoo('QuasiOS', 9), 'ptero-hunt', 'tattoo.png')
    save(tattoo('QuasiOS', 34, ink=(40, 22, 14)), 'ptero-hunt', 'tattoo-big.png')
    save(stack(word('PTERO', 'fight', 26, FIRE), word('HUNT', 'fight', 34, FIRE)), 'ptero-hunt', 'title.png')
    save(word('GAME OVER', 'fight', 28, FIRE), 'ptero-hunt', 'gameover.png')
