#!/usr/bin/env python3
"""Rasterise a pixel TTF into Moonboy glyph bitmaps.

A pixel font has one "native" size at which every stem lands on a whole pixel. Pass it with --size, or let the
tool find it (the smallest size at which no glyph has a grey pixel). Output: a dict of char -> (width, [row strings]).
"""
import sys
from PIL import Image, ImageDraw, ImageFont

PAD = 16

def native_size(path, lo=4, hi=32):
    for s in range(lo, hi + 1):
        f = ImageFont.truetype(path, s)
        clean = True
        for code in range(33, 127):
            im = Image.new('L', (64, 64), 0)
            ImageDraw.Draw(im).text((PAD, PAD), chr(code), font=f, fill=255)
            if any(0 < v < 255 for v in im.getdata()): clean = False; break
        if clean: return s
    return None

def glyphs(path, size):
    """char -> (advance, top, [row strings]) measured from a common baseline."""
    f = ImageFont.truetype(path, size)
    asc, _ = f.getmetrics()
    out = {}
    for code in range(32, 127):
        ch = chr(code)
        im = Image.new('L', (96, 96), 0)
        ImageDraw.Draw(im).text((PAD, PAD), ch, font=f, fill=255)
        bb = im.getbbox()
        adv = int(round(ImageDraw.Draw(Image.new('L', (4, 4))).textlength(ch, font=f)))
        if bb is None:
            out[ch] = (adv, 0, [])
            continue
        px = im.load()
        rows = []
        for y in range(bb[1], bb[3]):
            rows.append(''.join('#' if px[x, y] > 127 else '.' for x in range(bb[0], bb[2])))
        # top is relative to the text origin's ascent line (PAD = top of the em box)
        out[ch] = (adv, bb[1] - PAD, rows)
    return out, asc

if __name__ == '__main__':
    p = sys.argv[1]
    s = int(sys.argv[2]) if len(sys.argv) > 2 else native_size(p)
    print('native size:', s)
    g, asc = glyphs(p, s)
    print('ascent', asc)
    for ch in 'AgWi.':
        adv, top, rows = g[ch]
        print(repr(ch), 'adv', adv, 'top', top, 'h', len(rows))
        for r in rows: print('   ', r)
