#!/usr/bin/env python3
"""Draws the manual's cover page: docs/manual/cover.png.

A4 at 150 dpi. Night sky, the Moonboy mark, the Moon Studio icon, and a row of Moon of the Dead's
own sprites along the bottom, so the cover is made of the project's real art and nothing invented.
"""
import math, os, random, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.join(os.path.dirname(__file__), '..')
M    = os.path.join(ROOT, 'docs', 'manual')
W, H = 1240, 1754

MINT   = (182, 240, 192)
MINT_D = (120, 196, 140)
PAPER  = (226, 236, 231)
MUTED  = (138, 160, 158)

def _poppins_dir():
    # Linux package path first; POPPINS_DIR (or the repo's temp folder) lets the same cover be
    # drawn on a Windows build machine where that path does not exist.
    for d in (os.environ.get('POPPINS_DIR'), '/usr/share/fonts/truetype/google-fonts'):
        if d and os.path.exists(os.path.join(d, 'Poppins-Medium.ttf')):
            return d
    return '/usr/share/fonts/truetype/google-fonts'
F = os.path.join(_poppins_dir(), 'Poppins-%s.ttf')
def font(style, size):
    try:    return ImageFont.truetype(F % style, size)
    except Exception: return ImageFont.load_default()

def trimmed(path):
    """Load a PNG and crop away its transparent margin.

    Both logos carry uneven empty padding, so centring the raw file centres the padding and not the
    artwork - the Moonboy mark sat visibly left of centre until this was added."""
    im = Image.open(path).convert('RGBA')
    box = im.getbbox()
    return im.crop(box) if box else im


def centred(d, text, y, fnt, fill, track=0):
    """Draw text centred on W, with optional letter-spacing."""
    if not track:
        w = d.textlength(text, font=fnt)
        d.text(((W - w) / 2, y), text, font=fnt, fill=fill)
        return
    total = sum(d.textlength(c, font=fnt) + track for c in text) - track
    x = (W - total) / 2
    for c in text:
        d.text((x, y), c, font=fnt, fill=fill)
        x += d.textlength(c, font=fnt) + track

def build():
    # --- night sky, a touch lighter towards the bottom so the page does not read as a black slab
    img = Image.new('RGB', (W, H))
    d = ImageDraw.Draw(img)
    for y in range(H):
        t = y / H
        d.line([(0, y), (W, y)], fill=(int(9 + 11 * t), int(13 + 15 * t), int(22 + 18 * t)))

    # --- stars: mostly faint, a few bright, none near the middle where the logo goes
    rnd = random.Random(20261215)
    for _ in range(420):
        x, y = rnd.randrange(W), rnd.randrange(H)
        if 170 < y < 760 and 120 < x < W - 120:      # keep the logo's air clear
            continue
        b = rnd.random()
        v = int(40 + 150 * b ** 3)
        r = 1.6 if b > 0.95 else (1.1 if b > 0.75 else 0.7)
        d.ellipse([x - r, y - r, x + r, y + r], fill=(v, v + 6, v + 4))

    # --- a soft glow where the moon sits, so the mark feels lit rather than pasted on.
    # Drawn on its own layer and added, because painting translucent ellipses straight onto the
    # sky builds up hard rings instead of a wash.
    glow = Image.new('RGB', (W, H), (0, 0, 0))
    gd = ImageDraw.Draw(glow)
    cx, cy = W // 2, 430
    for r in range(430, 0, -5):
        a = int(30 * (1 - r / 430) ** 2.1)
        gd.ellipse([cx - r, cy - r * 0.72, cx + r, cy + r * 0.72], fill=(a // 3, a, a // 2))
    img = Image.fromarray(
        np.clip(np.asarray(img).astype(np.int16) + np.asarray(glow).astype(np.int16), 0, 255)
          .astype(np.uint8))
    d = ImageDraw.Draw(img)
    base = trimmed(os.path.join(M, 'logo-moonboy.png'))

    # --- the Moonboy mark
    lw = 880
    logo = base.resize((lw, int(base.height * lw / base.width)), Image.LANCZOS)
    img.paste(logo, ((W - lw) // 2, 215), logo)

    # --- title block
    centred(d, 'THE MANUAL', 690, font('Bold', 70), MINT, track=10)
    d.rectangle([(W - 380) // 2, 800, (W + 380) // 2, 802], fill=MINT_D)
    centred(d, 'Console  ·  Firmware  ·  SDK  ·  Moon Studio', 834, font('Light', 29), MUTED)

    # --- the Moon Studio editor icon
    ap = trimmed(os.path.join(M, 'logo-moonstudio.png'))
    aw = 440
    ap = ap.resize((aw, int(ap.height * aw / ap.width)), Image.LANCZOS)
    img.paste(ap, ((W - aw) // 2, 920), ap)

    # --- Moon of the Dead's own sprites, 8 of them, along the bottom
    sheet = Image.open(os.path.join(M, '_motd-sheet-src.png')).convert('RGBA')
    strip = sheet.crop((0, 0, 132, 20))
    sc = 5
    strip = strip.resize((strip.width * sc, strip.height * sc), Image.NEAREST)
    tinted = Image.new('RGBA', strip.size, (182, 240, 192, 0))
    tinted.paste(strip, (0, 0), strip)
    img.paste(tinted, ((W - strip.width) // 2, 1415), tinted)
    centred(d, 'art from MOON OF THE DEAD', 1530, font('Light', 21), (96, 116, 116), track=2)

    # --- footer
    centred(d, 'VERSION 0.22.0', 1600, font('Medium', 32), MINT, track=4)
    centred(d, '15 December 2026', 1646, font('Light', 24), MUTED)
    centred(d, 'WILD NATURE GAMES', 1700, font('Medium', 20), (88, 106, 106), track=5)

    out = os.path.join(M, 'cover.png')
    img.save(out, optimize=True)
    print('wrote %s (%d x %d, %.0f KB)' % (out, W, H, os.path.getsize(out) / 1024))

if __name__ == '__main__':
    build()
