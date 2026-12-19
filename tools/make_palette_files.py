#!/usr/bin/env python3
"""Export the 50 Moonboy palettes as swatch files for art tools.

JASC-PAL (.pal) is what the pixel-art editors read -- Aseprite, GraphicsGale, Pro Motion, Paint.NET.
GIMP/Inkscape want .gpl. Both are plain text, so both are written from the same source: data/palettes.txt.
"""
import os, re, sys, zipfile, io

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'Moonboy-palettes.zip')

def load():
    pals = []
    for ln in open(os.path.join(ROOT, 'data', 'palettes.txt')):
        ln = ln.strip()
        if not ln or ln.startswith('#'):
            continue
        p = [x.strip() for x in ln.split('|')]
        hexes = p[4].lstrip('=').split()
        rgb = [tuple(int(h.lstrip('#')[i:i+2], 16) for i in (0, 2, 4)) for h in hexes]
        pals.append({'name': p[1], 'author': p[2], 'rgb': rgb})
    return pals

def safe(s):
    s = re.sub(r'[^A-Za-z0-9 _.-]', '', s).strip()
    return re.sub(r'\s+', ' ', s)

def jasc(rgb):
    out = ['JASC-PAL', '0100', str(len(rgb))]
    out += ['%d %d %d' % c for c in rgb]
    return '\r\n'.join(out) + '\r\n'            # JASC-PAL is a DOS format; CRLF keeps old tools happy

def gpl(name, rgb):
    out = ['GIMP Palette', 'Name: %s' % name, 'Columns: %d' % min(len(rgb), 16), '#']
    out += ['%3d %3d %3d\t#%02X%02X%02X' % (c[0], c[1], c[2], c[0], c[1], c[2]) for c in rgb]
    return '\n'.join(out) + '\n'

pals = load()
allrgb = [c for p in pals for c in p['rgb']]

with zipfile.ZipFile(OUT, 'w', zipfile.ZIP_DEFLATED) as z:
    for i, p in enumerate(pals):
        stem = '%02d %s' % (i, safe(p['name']))
        z.writestr('pal/%s.pal' % stem, jasc(p['rgb']))
        z.writestr('gpl/%s.gpl' % stem, gpl('Moonboy %02d %s' % (i, p['name']), p['rgb']))

    z.writestr('Moonboy all 250.pal', jasc(allrgb))
    z.writestr('Moonboy all 250.gpl', gpl('Moonboy - all 50 palettes', allrgb))

    # the five guide greys the console imports art in
    greys = [(0, 0, 0), (0x40,)*3, (0x80,)*3, (0xBF,)*3, (0xFF,)*3]
    z.writestr('Moonboy import greys.pal', jasc(greys))
    z.writestr('Moonboy import greys.gpl', gpl('Moonboy import greys', greys))

    credits = ['Moonboy palette library - 50 palettes of 5 colours', '', 'Palette, author:', '']
    credits += ['%2d  %-34s %s' % (i, p['name'], p['author']) for i, p in enumerate(pals)]
    z.writestr('CREDITS.txt', '\n'.join(credits) + '\n')

    z.writestr('README.txt', """Moonboy palettes
================

50 palettes of 5 colours, plus the greys you draw in.

  pal/                 50 files, JASC-PAL. Aseprite, GraphicsGale, Pro Motion, Paint.NET.
  gpl/                 the same 50 for GIMP, Inkscape and Krita.
  Moonboy all 250.*    every colour in the library in one swatch set.
  Moonboy import greys.*   the five greys the console imports artwork in: 000000, 404040,
                       808080, BFBFBF, FFFFFF, plus real transparency. Draw in these.
  CREDITS.txt          who made each palette. They are other people's work; credit them.

How the console uses them
-------------------------
Art is drawn in the five greys, never in colour. The colour is chosen at runtime: every sprite and
every map cell names which of the 50 palettes it is drawn in, so the same artwork can appear in any
of them. That is why you draw in greys and why "Moonboy import greys" is the one to paint with.

The other files are for picking and previewing: load a palette to see what your greys will become.

Palette 0, Moon Studio Greyscale (house) by Moon Studio, is the console's default. Shades follow the palette's listed order (most run dark to light; artist-order palettes keep their artist's order).
""")

print('wrote %s' % os.path.relpath(OUT, ROOT))
print('  %d palettes, %d .pal, %d .gpl, plus the 250-colour set and the import greys' %
      (len(pals), len(pals) + 2, len(pals) + 2))
