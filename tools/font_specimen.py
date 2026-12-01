#!/usr/bin/env python3
"""Render the Moonboy Round font specimen (PNG). Usage: font_specimen.py out_prefix"""
import sys, os
sys.path.insert(0, os.path.dirname(__file__))
from PIL import Image
import moonboy_font_data as F

PAL = dict(bg=(0x1A,0x1A,0x2E), bar=(0x2B,0x2F,0x52), white=(0xFF,0xFF,0xFF), mint=(0xC6,0xF7,0xC9), peri=(0x8A,0x8F,0xC4),
           black=(0x0B,0x0B,0x14), coral=(0xE8,0x57,0x6B), yellow=(0xF7,0xC6,0x5A), indigo=(0x4A,0x4E,0x83))

def bold(bm):
    w = len(bm[0]); out = [[0] * (w + 1) for _ in bm]
    for y, r in enumerate(bm):
        for x, v in enumerate(r):
            if v: out[y][x] = 1; out[y][x + 1] = 1
    return out

def draw_text(img, s, x, y, col, style="regular"):
    px = img.load()
    for ch in s:
        if ch not in F.G: ch = '?'
        bm = F.bitmap(ch)
        if style == "bold" and ch != ' ': bm = bold(bm)
        for r, row in enumerate(bm):
            for c, v in enumerate(row):
                if v and 0 <= x + c < img.width and 0 <= y + r < img.height: px[x + c, y + r] = col
        x += len(bm[0]) + 1
    return x

def width_of(s, style="regular"):
    w = 0
    for ch in s:
        bw = F.width(ch) + (1 if style == "bold" and ch != ' ' else 0)
        w += bw + 1
    return w - 1 if s else 0

# the old font for comparison (3x5)
OLD = {}
def load_old():
    src = open(os.path.join(os.path.dirname(__file__), 'gen_font.py')).read()
    start = src.index('G = {') if 'G = {' in src else src.index('G={')
    end = src.index('\nrows=[]')
    ns = {}
    exec(src[start:end], ns)
    return ns['G']
def draw_old(img, s, x, y, col):
    g = load_old() if not OLD else OLD
    OLD.update(g)
    px = img.load()
    for ch in s:
        rows = (OLD.get(ch) or OLD.get(ch.upper()) or OLD['?']).split('|')
        for r, row in enumerate(rows):
            for c, v in enumerate(row):
                if v == '#': px[x + c, y + r] = col
        x += 4

def scale(img, k): return img.resize((img.width * k, img.height * k), Image.NEAREST)

def screen(title, lines=None):
    img = Image.new("RGB", (160, 120), PAL['bg'])
    return img

def main(prefix):
    # 1. a mock of the home screen / settings text at real size
    s1 = Image.new("RGB", (160, 120), PAL['bg'])
    for x in range(160):
        for y in range(11): s1.putpixel((x, y), PAL['bar'])
    draw_text(s1, "Settings", 5, 1, PAL['mint'])
    draw_text(s1, "Volume", 8, 18, PAL['white']); draw_text(s1, "70", 130, 18, PAL['peri'])
    draw_text(s1, "Brightness", 8, 30, PAL['peri']); draw_text(s1, "100", 130, 30, PAL['peri'])
    draw_text(s1, "LEDs", 8, 42, PAL['peri']); draw_text(s1, "On", 130, 42, PAL['mint'])
    draw_text(s1, "Moon Slope", 8, 62, PAL['white'])
    draw_text(s1, "by Wild Nature Games", 8, 73, PAL['peri'])
    draw_text(s1, "Slide down the lunar hills!", 8, 84, PAL['peri'])
    draw_text(s1, "Press A to play", 8, 104, PAL['mint'])
    scale(s1, 4).save(prefix + "_home_mock.png")

    # 2. character set, regular and bold
    sheet = Image.new("RGB", (160, 120), PAL['bg'])
    rows = ["ABCDEFGHIJKLMNOPQRSTUVWXYZ", "abcdefghijklmnopqrstuvwxyz", "0123456789 !?.,:;'\"-+=*/", "()[]{}<>#$%&@^_`|~\\"]
    y = 2
    for r in rows:
        draw_text(sheet, r[:26], 2, y, PAL['white']); y += 12
    draw_text(sheet, "Regular", 2, y, PAL['mint']); y += 12
    draw_text(sheet, "THE QUICK BROWN FOX", 2, y, PAL['peri']); y += 11
    draw_text(sheet, "jumps over the lazy dog.", 2, y, PAL['peri']); y += 13
    draw_text(sheet, "Bold (headings)", 2, y, PAL['mint'], "bold"); y += 12
    draw_text(sheet, "Moonboy Monster!", 2, y, PAL['white'], "bold")
    scale(sheet, 4).save(prefix + "_charset.png")

    # 3. comparison with the current font
    cmp_ = Image.new("RGB", (160, 120), PAL['bg'])
    draw_text(cmp_, "NEW: Moonboy Round", 2, 2, PAL['mint'])
    draw_text(cmp_, "Score 1250   Level 3", 2, 14, PAL['white'])
    draw_text(cmp_, "Press START to begin", 2, 25, PAL['peri'])
    draw_old(cmp_, "OLD: 3x5 (what it is now)", 2, 48, PAL['coral'])
    draw_old(cmp_, "SCORE 1250   LEVEL 3", 2, 57, PAL['white'])
    draw_old(cmp_, "PRESS START TO BEGIN", 2, 65, PAL['peri'])
    scale(cmp_, 4).save(prefix + "_compare.png")
    print("wrote", prefix + "_*.png")
    cols = sum(width_of("x" * 1) for _ in range(1))
    print("26 capital W's wide:", width_of("W" * 26), "px")

if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "specimen")
