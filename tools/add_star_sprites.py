#!/usr/bin/env python3
"""Place the director's four star frames into system/sheet.png, in the guide greys.

The sheet carries the logo on tile rows 0-6 and the moon on rows 8-13. The stars go on rows 14-15, which were
empty: four frames of 2 x 2 tiles at sprite numbers 224, 226, 228 and 230. Each frame is a 16 x 16 five-pointed
star, one step of a spin.

Usage: tools/add_star_sprites.py STARS_PNG
"""
import sys
from PIL import Image

GREY = {1: (0, 0, 0), 2: (0x40,)*3, 3: (0x80,)*3, 4: (0xbf,)*3, 5: (0xff,)*3}
SHEET = 'system/sheet.png'
DEST = (0, 112)          # tile row 14, column 0
SIZE, N = 16, 4          # four 16 x 16 frames; the cell width is read from the sheet

src = Image.open(sys.argv[1]).convert('RGBA')
sheet = Image.open(SHEET).convert('RGBA')
if src.size[0] % N:
    raise SystemExit('the star sheet is %d px wide, which is not %d frames' % (src.size[0], N))
CELL = src.size[0] // N

out = Image.new('RGBA', (SIZE * N, SIZE), (0, 0, 0, 0))
counts = {}
for i in range(N):
    cell = src.crop((i * CELL, 0, (i + 1) * CELL, min(CELL, src.size[1])))
    if cell.getbbox() is None:
        raise SystemExit('frame %d of the star sheet is empty' % i)
    if cell.size == (SIZE, SIZE):
        star = cell                       # already a tight 16 x 16 cell: trust the artist's alignment, since
    else:                                 # re-centring each frame on its own ink would make the spin wobble
        star = cell.crop(cell.getbbox())
        pad = Image.new('RGBA', (SIZE, SIZE), (0, 0, 0, 0))
        pad.paste(star, ((SIZE - star.size[0]) // 2, (SIZE - star.size[1]) // 2))
        star = pad
    star = star.copy()
    px = star.load()
    for y in range(SIZE):
        for x in range(SIZE):
            r, g, b, a = px[x, y]
            if a < 128:
                px[x, y] = (0, 0, 0, 0); continue
            # The art is drawn as outline / midtone / body. Keep that reading rather than matching by
            # brightness alone, so the outline survives as a real shade instead of collapsing into the body.
            sh = 1 if r < 100 else (3 if r < 200 else 5)
            counts[sh] = counts.get(sh, 0) + 1
            px[x, y] = GREY[sh] + (255,)
    out.paste(star, (i * SIZE, 0))

sheet.paste(out, DEST)
sheet.save(SHEET)
print('four star frames at sprites 224, 226, 228, 230 (tile rows 14-15)')
print('shades used: ' + ', '.join('%d: %d px' % kv for kv in sorted(counts.items())))
