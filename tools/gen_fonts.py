#!/usr/bin/env python3
"""Generates core/mb_fonts.c: the console's fixed set of MB_NUM_FONTS fonts.

Sources:
  * .ttf pixel fonts in data/fonts/ (rasterised at their native pixel size)
  * tools/moonboy_font_data.py (Moonboy Round, the console's own font)
  * derived placeholder variants, so every slot is filled while the real fonts are chosen

Like the palettes and the instrument bank, the font list is part of the console: a game picks a font by number and
cannot supply one. Run from the repo root:  python3 tools/gen_fonts.py
"""
import os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image, ImageDraw, ImageFont
import moonboy_font_data as MR

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
N_FONTS = 8
MAX_W = 16         # one uint16 per glyph row, bit 15 = leftmost
MAX_ROWS = 16
PAD = 24
CHARS = [chr(c) for c in range(32, 127)]


# ---------------------------------------------------------------- loading
def native_size(path):
    """A pixel font's native size: the number in its name, else the font's own coordinate grid."""
    import math
    from fontTools.ttLib import TTFont
    from fontTools.pens.recordingPen import RecordingPen
    m = re.findall(r'(\d+)', os.path.basename(path))
    if m: return int(m[-1])
    t = TTFont(path); gs = t.getGlyphSet(); upem = t['head'].unitsPerEm
    g = 0
    for gn in t.getGlyphOrder()[:120]:
        pen = RecordingPen()
        try: gs[gn].draw(pen)
        except Exception: continue
        for op, args in pen.value:
            for pt in args:
                if isinstance(pt, tuple):
                    g = math.gcd(g, abs(int(pt[0]))); g = math.gcd(g, abs(int(pt[1])))
    if not g: raise SystemExit('cannot find the native size of ' + path)
    return round(upem / g)


def from_ttf(path, name, size=None):
    size = size or native_size(path)
    f = ImageFont.truetype(path, size)
    glyphs = {}
    tops, bots = [], []
    for ch in CHARS:
        im = Image.new('L', (96, 96), 0)
        ImageDraw.Draw(im).text((PAD, PAD), ch, font=f, fill=255)
        adv = int(round(ImageDraw.Draw(Image.new('L', (4, 4))).textlength(ch, font=f)))
        bb = im.getbbox()
        if bb is None:
            glyphs[ch] = (max(1, adv - 1), 0, [])
            continue
        px = im.load()
        rows = [''.join('#' if px[x, y] > 127 else '.' for x in range(PAD, max(PAD + 1, bb[2])))
                for y in range(bb[1], bb[3])]
        glyphs[ch] = (max(1, adv - 1), bb[1] - PAD, rows)
        tops.append(bb[1] - PAD); bots.append(bb[3] - PAD)
    top0 = min(tops)
    height = max(bots) - top0
    out = {}
    for ch, (w, top, rows) in glyphs.items():
        cell = ['.' * w] * height
        for i, r in enumerate(rows):
            y = top - top0 + i
            if 0 <= y < height:
                cell[y] = (r + '.' * w)[:w]
        out[ch] = (w, cell)
    return dict(name=name, rows=height, line=height + 2, glyphs=out)


def from_moonboy_round():
    out = {}
    for ch in CHARS:
        w = MR.width(ch)
        bm = MR.bitmap(ch)
        out[ch] = (w, [''.join('#' if b else '.' for b in r[:w]) for r in bm])
    return dict(name='Moonboy Round', rows=MR.H, line=MR.LINE, glyphs=out)


# ---------------------------------------------------------------- the set
# Eight fonts, chosen for a 160 x 120 screen. Every one of them has to be usable for a whole screen of text, so
# each gives at least 20 capitals a line and at least 10 lines down the screen. Fonts that failed that and were
# dropped on 2026-12-01: Novel 13 and UI Condensed 16 (8 and 7 lines), Laika 11, Mono Clean 13, Slab 14,
# Old Style 14, UI 12, Toolkit 15 and Play 23 (too wide, too tall, or both). Nothing in the pack fills the two
# empty slots without spilling, so the set is eight rather than ten.
# All of the Not Jam fonts are CC0 (Not Jam, https://not-jam.itch.io/not-jam-font-pack). Moonboy Round is the
# console's own. A game picks a font by number; the player picks the system font in Settings.
SET = [
    ('NotJamChunkySans6.ttf',        'Chunky Sans'),    # 0  default: 15 lines, ~26 caps a line
    ('Undead_Pixel_8.ttf',           'Undead Pixel'),   # 1  the narrowest: ~31 caps a line
    ('Not_Jam_Mono_Clean_8.ttf',     'Mono Clean'),     # 2  the monospace workhorse
    (None,                           'Moonboy Round'),  # 3  the console's own font
    ('NotJamSciMono10.ttf',          'Sci Mono'),       # 4  the biggest that still fits a screen of text
    ('Not_Jam_Mono_Prophet_8.ttf',   'Mono Prophet'),   # 5  uncial, for fantasy
    ('Not_Jam_Mono_Manuscript_11.ttf','Manuscript'),    # 6  handwritten
    ('Not_Jam_Mono_Crooked_8.ttf',   'Crooked'),        # 7  deliberately askew
]

FONTS = []
for fn, nm in SET:
    FONTS.append(from_moonboy_round() if fn is None
                 else from_ttf(os.path.join(ROOT, 'data', 'fonts', fn), nm))
    FONTS[-1]['name'] = nm
assert len(FONTS) == N_FONTS

for f in FONTS:
    assert f['rows'] <= MAX_ROWS, (f['name'], f['rows'])
    for ch, (w, cell) in f['glyphs'].items():
        assert 1 <= w <= MAX_W, (f['name'], repr(ch), w)
        assert len(cell) == f['rows'], (f['name'], repr(ch), len(cell), f['rows'])
    assert len(f['name']) <= 15, f['name']

out = ['/* GENERATED by tools/gen_fonts.py - do not edit by hand.',
       ' * The console\'s fixed set of %d fonts. A game picks one by number; it cannot supply its own.' % N_FONTS,
       ' * Names ending in * are placeholders built from the two real fonts, to be replaced with the chosen set. */',
       '#include "mb_internal.h"', '']

for i, f in enumerate(FONTS):
    key = 'f%d' % i
    out.append('/* %d %s: %d rows, line %d */' % (i, f['name'], f['rows'], f['line']))
    out.append('static const uint8_t %s_w[95] = {' % key)
    ws = [f['glyphs'][ch][0] for ch in CHARS]
    for j in range(0, 95, 19):
        out.append('    ' + ','.join(str(w) for w in ws[j:j + 19]) + ',')
    out.append('};')
    out.append('static const uint16_t %s_b[95 * %d] = {' % (key, f['rows']))
    for ch in CHARS:
        w, cell = f['glyphs'][ch]
        vals = []
        for row in cell:
            v = 0
            for x, c in enumerate(row[:w]):
                if c == '#': v |= 1 << (15 - x)
            vals.append(v)
        out.append('    ' + ','.join(str(v) for v in vals) + ',   /* %d %s */'
                   % (ord(ch), repr(ch)[1:-1].replace('*', 'star')))
    out.append('};')
    out.append('')

out.append('const mb_font_t mb_fonts[MB_NUM_FONTS] = {')
for i, f in enumerate(FONTS):
    out.append('    { "%s", %d, %d, f%d_w, f%d_b },' % (f['name'], f['rows'], f['line'], i, i))
out.append('};')
out.append('')

open(os.path.join(ROOT, 'core', 'mb_fonts.c'), 'w', newline='\n').write('\n'.join(out))
print('wrote core/mb_fonts.c')
for i, f in enumerate(FONTS):
    wmax = max(w for w, _ in f['glyphs'].values())
    cap = len([r for r in f['glyphs']['A'][1] if '#' in r])
    per_line = 160 // (sum(f['glyphs'][c][0] + 1 for c in 'ABCDEFGHIJKLMNOPQRSTUVWXYZ') / 26)
    print('  %d %-15s rows %2d line %2d maxw %d  caps %d  ~%d caps/line  %d lines' %
          (i, f['name'], f['rows'], f['line'], wmax, cap, per_line, 120 // f['line']))
