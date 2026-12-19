#!/usr/bin/env python3
"""Printable art templates for Moonboy (US Letter PDF).
Usage: make_art_templates.py out.pdf [palettes.txt]
The palette pages are read from data/palettes.txt (or the file given), the same list the console is generated from, so the sheet
always shows what the console really uses."""
import os, sys
from reportlab.lib.pagesizes import letter
from reportlab.pdfgen import canvas
from reportlab.lib.units import inch

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
W, H = letter
M = 0.5 * inch

def bright(c): return (54 * c[0] + 183 * c[1] + 19 * c[2]) >> 8

def load_palettes(path=None):
    """The 50 library palettes from data/palettes.txt (the single source the console is generated from): [(name, [5 rgb])],
    in each palette's listed order exactly like the console (most run dark to light; artist-order palettes keep their order)."""
    path = path or os.path.join(ROOT, 'data', 'palettes.txt')
    out = []
    for line in open(path, encoding='utf-8'):
        t = line.strip()
        if not t or t.startswith('#'): continue
        f = [x.strip() for x in t.split(' | ')]
        assert len(f) == 6, "bad line in %s: %r" % (path, t)
        hexes = f[4]
        keep = hexes.startswith('=')
        cols = [tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) for h in hexes.lstrip('=').split()]
        if not keep: cols = sorted(cols, key=bright)
        assert len(cols) == 5, "each palette needs five colours: %r" % t
        out.append((f[1], cols))
    assert len(out) == 50, "the library must have exactly 50 palettes, found %d" % len(out)
    return out

def header(c, title, sub=""):
    c.setFont("Helvetica-Bold", 14); c.drawString(M, H - M - 12, title)
    if sub:
        c.setFont("Helvetica", 8.5); c.setFillGray(0.35); c.drawString(M, H - M - 25, sub); c.setFillGray(0)
    c.setFont("Helvetica", 7.5); c.setFillGray(0.45)
    c.drawRightString(W - M, M - 14, "Moonboy art template - print at 100 % (actual size), not 'fit to page'"); c.setFillGray(0)

def grid(c, x, y, cols, rows, cell, tile=8, label_tiles=True):
    """Pixel grid with its top-left corner at (x, y) (y measured from the page bottom). Thin line per pixel, bold line per tile."""
    w, h = cols * cell, rows * cell
    c.setStrokeGray(0.72); c.setLineWidth(0.3)
    for i in range(cols + 1): c.line(x + i * cell, y, x + i * cell, y - h)
    for j in range(rows + 1): c.line(x, y - j * cell, x + w, y - j * cell)
    c.setStrokeGray(0.15); c.setLineWidth(0.9)
    for i in range(0, cols + 1, tile): c.line(x + i * cell, y, x + i * cell, y - h)
    for j in range(0, rows + 1, tile): c.line(x, y - j * cell, x + w, y - j * cell)
    c.setLineWidth(1.2); c.rect(x, y - h, w, h)

def page_sheetmap(c):
    header(c, "Sprite sheet map: 128 x 128 pixels = 16 x 16 sprites of 8 x 8", "Sprite numbers run row by row. Write what lives in each cell. A 2 x 2 character at sprite n uses n, n+1, n+16, n+17.")
    cell = 0.44 * inch; x0 = M + 0.35 * inch; y0 = H - M - 0.65 * inch
    c.setLineWidth(0.6); c.setStrokeGray(0.3)
    for r in range(16):
        for q in range(16):
            x = x0 + q * cell; y = y0 - r * cell
            c.rect(x, y - cell, cell, cell)
            c.setFont("Helvetica", 6); c.setFillGray(0.5); c.drawString(x + 2, y - 7, str(r * 16 + q)); c.setFillGray(0)
    c.setFont("Helvetica", 7)
    for q in range(16): c.drawCentredString(x0 + q * cell + cell / 2, y0 + 3, str(q * 8))
    for r in range(16): c.drawRightString(x0 - 3, y0 - r * cell - cell / 2 - 2, str(r * 8))
    c.setFont("Helvetica", 7); c.drawString(x0, y0 - 16 * cell - 12, "Numbers around the edge are pixel positions in the sheet (sget / sset use these).")
    c.showPage()

def page_many(c, title, sub, n, cell, cols_per_row, rows_per_page, per_page):
    header(c, title, sub)
    gw = n * cell; gap = (W - 2 * M - cols_per_row * gw) / max(1, cols_per_row - 1) if cols_per_row > 1 else 0
    top = H - M - 0.6 * inch
    for k in range(per_page):
        col, row = k % cols_per_row, k // cols_per_row
        x = M + col * (gw + gap); y = top - row * (gw + 0.45 * inch)
        grid(c, x, y, n, n, cell)
        c.setFont("Helvetica", 8); c.drawString(x, y - gw - 11, "Name: ________  Sprite #: ____" if gw < 3 * inch else "Name: ____________   Sprite #: _____   Frame: ____")
    c.showPage()

def page_screen(c):
    header(c, "Screen planner: 160 x 120 pixels", "Bold lines every 8 pixels (one tile). The screen is 20 tiles wide and 15 tiles tall. Dotted lines mark 4 pixels.")
    cell = (W - 2 * M) / 160; x = M; y = H - M - 0.6 * inch
    c.setStrokeGray(0.8); c.setLineWidth(0.25); c.setDash(1, 2)
    for i in range(0, 161, 4): c.line(x + i * cell, y, x + i * cell, y - 120 * cell)
    for j in range(0, 121, 4): c.line(x, y - j * cell, x + 160 * cell, y - j * cell)
    c.setDash()
    c.setStrokeGray(0.15); c.setLineWidth(0.8)
    for i in range(0, 161, 8): c.line(x + i * cell, y, x + i * cell, y - 120 * cell)
    for j in range(0, 121, 8): c.line(x, y - j * cell, x + 160 * cell, y - j * cell)
    c.setLineWidth(1.4); c.rect(x, y - 120 * cell, 160 * cell, 120 * cell)
    c.setFont("Helvetica", 6.5)
    for i in range(0, 160, 16): c.drawString(x + i * cell + 1, y + 3, str(i))
    for j in range(0, 120, 16): c.drawRightString(x - 2, y - j * cell - 6, str(j))
    c.setFont("Helvetica", 8); c.drawString(M, y - 120 * cell - 18, "Touch input reports the same pixel positions: touch() returns x 0..159 and y 0..119.")
    c.showPage()

def page_palettes(c, pals):
    header(c, "The 50 Moonboy palettes", "Every game picks from these. Each has five shades, 1 to 5 in the palette's listed order (usually dark to light), and shade 0 is see-through in sprites.")
    ncol, nrow = 3, 17
    cw = (W - 2 * M - 2 * 0.22 * inch) / ncol
    rh = (H - 2 * M - 0.85 * inch) / nrow
    top = H - M - 0.55 * inch
    for i, (name, cols) in enumerate(pals):
        col, row = i // nrow, i % nrow
        x = M + col * (cw + 0.22 * inch); y = top - row * rh
        c.setFillGray(0); c.setFont("Helvetica-Bold", 7.5)
        c.drawString(x, y - 7, "%d  %s" % (i, name))
        sw = (cw - 4 * 2.0) / 5
        for k, (r, g, b) in enumerate(cols):
            xx = x + k * (sw + 2.0)
            c.setFillColorRGB(r / 255, g / 255, b / 255); c.setStrokeGray(0.2); c.setLineWidth(0.6)
            c.rect(xx, y - 0.30 * inch, sw, 0.17 * inch, fill=1, stroke=1)
        c.setFillGray(0.35); c.setFont("Helvetica", 5.2)
        c.drawString(x, y - 0.30 * inch - 6, "  ".join("%02X%02X%02X" % t for t in cols))
    c.setFont("Helvetica", 7.5); c.setFillGray(0.35)
    c.drawString(M, M - 4, "A game cannot define colours. It picks a palette with palette(n), per sprite, map cell or draw call. Palette numbers may change if the roster changes.")
    c.showPage()

def page_guide_greys(c):
    header(c, "Drawing your art: the five guide greys", "Paint sheet.png and icon.png in these five greys. The packer reads them as shades 1..5; empty (transparent) pixels are shade 0.")
    sw = 1.5 * inch; x0 = M; y0 = H - M - 0.8 * inch
    for k, g in enumerate((0x00, 0x40, 0x80, 0xBF, 0xFF)):
        x = x0 + k * (sw + 0.25 * inch)
        c.setFillGray(g / 255); c.setStrokeGray(0.2); c.setLineWidth(0.8); c.rect(x, y0 - 0.9 * inch, sw, 0.9 * inch, fill=1, stroke=1)
        c.setFillGray(0); c.setFont("Helvetica-Bold", 10); c.drawString(x, y0 - 0.9 * inch - 13, "shade %d   #%02X%02X%02X" % (k + 1, g, g, g))
    c.setFont("Helvetica", 9)
    lines = ["The same art can be shown in any of the 50 palettes: shade 1 takes the palette's first colour, shade 5 its last (usually dark to light).",
             "You may also paint with the exact five colours of ONE palette from the previous page; the packer recognises them.",
             "Any other colour is matched to the nearest shade by brightness, and the packer warns you about it.",
             "Leave a pixel empty (transparent) for shade 0: sprites are see-through there."]
    for i, t in enumerate(lines): c.drawString(M, y0 - 1.55 * inch - i * 0.22 * inch, t)
    y = y0 - 3.0 * inch
    c.setFont("Helvetica-Bold", 10); c.drawString(M, y, "Shade planner (fill in which shade each part of your character uses)")
    for i in range(5):
        yy = y - 0.35 * inch - i * 0.42 * inch
        c.setFillGray((0x00, 0x40, 0x80, 0xBF, 0xFF)[i] / 255); c.setStrokeGray(0.2); c.rect(M, yy - 0.3 * inch, 0.5 * inch, 0.3 * inch, fill=1, stroke=1)
        c.setFillGray(0); c.setFont("Helvetica", 9); c.drawString(M + 0.65 * inch, yy - 0.19 * inch, "shade %d is used for: ______________________________________________" % (i + 1))
    c.showPage()

def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "Moonboy_art_templates.pdf"
    pals = load_palettes(sys.argv[2] if len(sys.argv) > 2 else None)
    c = canvas.Canvas(out, pagesize=letter); c.setTitle("Moonboy art templates"); c.setAuthor("Moonboy")
    page_sheetmap(c)
    page_many(c, "8 x 8 sprites", "One pixel per square. Bold lines mark the 8 x 8 sprite edge.", 8, 0.3 * inch, 3, 3, 9)
    page_many(c, "16 x 16 characters (a 2 x 2 block of sprites)", "Bold lines every 8 pixels show the four sprite cells.", 16, 0.19 * inch, 2, 2, 4)
    page_many(c, "24 x 24 icons (home screen)", "Icons are drawn in the five guide greys and shown in the palette named in meta.txt (palette: n). Empty pixels are see-through.", 24, 0.14 * inch, 2, 2, 4)
    page_screen(c)
    page_palettes(c, pals)
    page_guide_greys(c)
    c.save(); print("wrote", out)

main()
