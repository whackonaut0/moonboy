#!/usr/bin/env python3
"""Builds system/sheet.png (the home screen's sprites) from the Moonboy logo files.
Usage: tools/make_system_art.py LOGO_PNG ICON_PNG
Needs pillow. The logo files are Wild Nature Games artwork and are not stored in this repository.
Run it from the repository root; it writes system/sheet.png in the guide greys (docs/ART_GUIDE.md). The home screen then
shows that art in whichever of the 45 palettes the system cart chooses."""
import sys
from PIL import Image

# Moonboy art uses five shades, drawn here in the guide greys that the packer reads exactly. This art keeps its four old tones as
# shades 1, 2, 4 and 5 (shade 3 is left free).
GREYS = [(0x00, 0x00, 0x00), (0x40, 0x40, 0x40), (0xbf, 0xbf, 0xbf), (0xff, 0xff, 0xff)]

def shade_of(r, g, b):
    """Brightness (the same weights the console uses for the red eye in 3D mode) split into four bands."""
    br = (54 * r + 183 * g + 19 * b) >> 8
    return 1 if br <= 64 else 2 if br <= 170 else 3 if br <= 240 else 4

def quant(im, key_alpha=True):
    """Turn the (already resampled) picture into the guide greys by brightness. Alpha < 50% = transparent (shade 0)."""
    out = Image.new('RGBA', im.size)
    px = im.load(); o = out.load()
    for y in range(im.size[1]):
        for x in range(im.size[0]):
            r, g, b, a = px[x, y]
            if a < 128: o[x, y] = (0, 0, 0, 0); continue
            o[x, y] = GREYS[shade_of(r, g, b) - 1] + (255,)
    return out

def premul_resize(im, size):
    im = im.convert('RGBA')
    r, g, b, a = im.split()
    from PIL import ImageChops
    rp = ImageChops.multiply(r, a); gp = ImageChops.multiply(g, a); bp = ImageChops.multiply(b, a)
    merged = Image.merge('RGBA', (rp, gp, bp, a)).resize(size, Image.BOX)
    r, g, b, a = merged.split()
    px = merged.load()
    res = Image.new('RGBA', size)
    o = res.load()
    for y in range(size[1]):
        for x in range(size[0]):
            rr, gg, bb, aa = px[x, y]
            if aa == 0: o[x, y] = (0, 0, 0, 0)
            else: o[x, y] = (min(255, rr*255//aa), min(255, gg*255//aa), min(255, bb*255//aa), aa)
    return res

logo = Image.open(sys.argv[1]); icon = Image.open(sys.argv[2])
# The sheet is 512 x 512 (4096 tiles). It was 128 x 128 and everything here is still placed in that
# top-left corner, on purpose: the logo, the moon and the star sprites keep the exact pixel
# positions they have always had, so the tile numbers the system cart works out from them do not
# move. WARNING: this script writes the logo and the moon only. The star sprites at y = 112 were
# added to system/sheet.png by hand and running this will wipe them - paste them back, or put them
# in here, before trusting the result.
sheet = Image.new('RGBA', (512, 512), (0, 0, 0, 0))
w = 128; h = round(logo.size[1] * w / logo.size[0])
sheet.paste(quant(premul_resize(logo, (w, h))), (0, 0))
iw = 40; ih = round(icon.size[1] * iw / icon.size[0])
sheet.paste(quant(premul_resize(icon, (iw, ih))), (0, 64))
sheet.save('system/sheet.png')
print('logo', (w, h), 'moon', (iw, ih))
