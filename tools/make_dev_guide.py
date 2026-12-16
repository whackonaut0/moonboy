#!/usr/bin/env python3
"""Moonboy Developer Starter Guide (printable PDF, US Letter).
Usage: make_dev_guide.py out.pdf [art_templates.pdf]   (the art templates are appended when given)"""
import os, sys
from reportlab.lib.pagesizes import letter
from reportlab.lib.units import inch
from reportlab.lib import colors
from reportlab.lib.styles import ParagraphStyle
from reportlab.platypus import (BaseDocTemplate, PageTemplate, Frame, Paragraph, Spacer, Table, TableStyle, PageBreak,
                                Preformatted, KeepTogether)

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
def bright(c): return (54 * c[0] + 183 * c[1] + 19 * c[2]) >> 8
def load_palettes():
    """The 50 console palettes from data/palettes.txt (the only source), each sorted dark to light like the console does."""
    out = []
    for line in open(os.path.join(ROOT, 'data', 'palettes.txt'), encoding='utf-8'):
        t = line.strip()
        if not t or t.startswith('#'): continue
        f = [x.strip() for x in t.split(' | ')]
        hexes = f[4]
        keep = hexes.startswith('=')
        cols = [tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) for h in hexes.lstrip('=').split()]
        if not keep: cols = sorted(cols, key=bright)
        out.append((f[1], cols))
    assert len(out) == 50 and all(len(c) == 5 for _, c in out)
    return out
PALS = load_palettes()
VERSION_LINE = "SDK v0.3 preview - 2026-11-30"

base = ParagraphStyle('b', fontName='Helvetica', fontSize=9.6, leading=13.2, spaceAfter=5)
small = ParagraphStyle('s', parent=base, fontSize=8.4, leading=11, spaceAfter=3)
h1 = ParagraphStyle('h1', parent=base, keepWithNext=1, fontName='Helvetica-Bold', fontSize=17, leading=21, spaceBefore=2, spaceAfter=8)
h2 = ParagraphStyle('h2', parent=base, keepWithNext=1, fontName='Helvetica-Bold', fontSize=11.5, leading=15, spaceBefore=8, spaceAfter=4)
cell = ParagraphStyle('c', parent=base, fontSize=8.6, leading=11, spaceAfter=0)
cellb = ParagraphStyle('cb', parent=cell, fontName='Helvetica-Bold')
code = ParagraphStyle('code', fontName='Courier', fontSize=8.2, leading=10.2, backColor=colors.Color(.94, .94, .96),
                      borderPadding=4, spaceBefore=3, spaceAfter=7, leftIndent=4)
title = ParagraphStyle('t', parent=base, fontName='Helvetica-Bold', fontSize=26, leading=30, spaceAfter=6)
box = ParagraphStyle('box', parent=base, backColor=colors.Color(.93, .97, .93), borderColor=colors.Color(.3, .6, .4),
                     borderWidth=0.8, borderPadding=6, spaceBefore=4, spaceAfter=10)
warn = ParagraphStyle('warn', parent=base, backColor=colors.Color(1, .95, .85), borderColor=colors.Color(.8, .5, .1),
                      borderWidth=0.8, borderPadding=6, spaceBefore=4, spaceAfter=10)

def P(t, s=base): return Paragraph(t, s)
def C(t): return Preformatted(t, code)
def T(rows, widths, header=True, zebra=True):
    data = [[Paragraph(str(x), cellb if (header and i == 0) else cell) for x in r] for i, r in enumerate(rows)]
    t = Table(data, colWidths=[w * inch for w in widths], repeatRows=1 if header else 0)
    st = [('GRID', (0, 0), (-1, -1), 0.4, colors.Color(.6, .6, .65)), ('VALIGN', (0, 0), (-1, -1), 'TOP'),
          ('LEFTPADDING', (0, 0), (-1, -1), 4), ('RIGHTPADDING', (0, 0), (-1, -1), 4), ('TOPPADDING', (0, 0), (-1, -1), 2.5), ('BOTTOMPADDING', (0, 0), (-1, -1), 2.5)]
    if header: st.append(('BACKGROUND', (0, 0), (-1, 0), colors.Color(.86, .87, .93)))
    t.setStyle(TableStyle(st)); return t

def footer(c, d):
    c.saveState(); c.setFont('Helvetica', 7.5); c.setFillGray(.4)
    c.drawString(0.7 * inch, 0.45 * inch, "Moonboy Developer Starter Guide - " + VERSION_LINE)
    c.drawRightString(letter[0] - 0.7 * inch, 0.45 * inch, "Page %d" % d.page); c.restoreState()

story = []
# ------------------------------------------------------------------ cover / read first
story += [P("Moonboy Developer Starter Guide", title),
          P("Everything needed to start making graphics, sound and games for the Moonboy handheld. " + VERSION_LINE + ". Print on US Letter at 100 % (actual size).", base), Spacer(1, 6)]
story.append(P("<b>Read this first: what is settled and what is not</b>", h2))
story.append(T([
    ["Status", "Items"],
    ["<b>Settled. Build on it.</b>", "Screen 320 x 240 pixels, <b>50 palettes of 5 shades</b> (plus transparency) with every game drawing from those 50 and nothing else, nine buttons plus touch, sprite sheet 512 x 512 (4096 sprites of 8 x 8, 64 columns), tile map 256 x 256, home-screen icon 24 x 24, sound effect and music text formats, cart folder layout, the red/cyan 3D setting, the Lua functions in this guide."],
    ["<b>Changing next session</b>", "<b>The list of 50 palettes can still change.</b> The 50 on page 3 are the console's palettes as chosen on 2026-11-30 (from Lospec, with their authors credited in <font name='Courier'>docs/PALETTES.md</font>); the list may still change and may grow later. Draw your art in the five guide greys, keep palette numbers in named constants at the top of your code, and the swap costs you nothing."],
    ["<b>Not tested on a real Moonboy</b>", "The hardware has not arrived. Everything in this guide was tested in the PC emulator only. Not yet known: whether the real hardware reaches the default 60 frames per second (3D draws everything twice; <font name='Courier'>setfps(30)</font> is available for heavy games), how loud and how bass-heavy the speaker is, touch accuracy, LED brightness, and how the 3D picture looks on the real panel through real glasses."],
    ["<b>Does not exist yet</b>", "Moonside Editor, the drag-and-drop editor (including its music and effects editor). For now you work with plain files and a text editor, exactly as described here. The files you make now are the same files Moonside Editor will open."],
], [1.5, 5.6]))
story.append(P("<b>What you need on your computer:</b> the emulator (<font name='Courier'>moonboy-emu.exe</font> for Windows, delivered with this guide), a pixel-art editor that can save PNG files with exact colours (anything that can work in indexed or limited-palette mode; the files are plain PNG), optionally red/cyan glasses for the 3D mode (red lens over the left eye), and a plain text editor. No audio software is needed: you write the music as text and the game plays it with the recorded instruments in its soundfont.", box))
story.append(P("<b>Contents</b>", h2))
story.append(P("1 Screen and tiles - 2 Controls and touch - 3 Palettes, shades and 3D - 4 Sprites, tiles, icons (home-screen thumbnails) - 5 Sound: what you need, music and effects - 6 Cart folder, limits, metadata and saves - 7 Running, testing and packing - 8 Lua cheat sheet - 9 Working with an AI model - 10 Before you call a game finished - Appendix: printable art templates"))
story.append(PageBreak())

# ------------------------------------------------------------------ 1 screen
story.append(P("1  Screen and tiles", h1))
story.append(T([
    ["Fact", "Value"],
    ["Game screen", "<b>320 x 240 pixels</b>, landscape, 4:3. Pixel (0, 0) is the top-left corner; (319, 239) is the bottom-right. A cart may ask for 160 x 120 in meta.txt."],
    ["Physical panel", "320 x 240 pixels (2.8 inch), the panel's own resolution. One game pixel is one panel pixel, so pixels are always sharp squares. Nothing is stretched or smoothed."],
    ["Tile grid", "Tiles are 8 x 8 pixels. The screen holds <b>40 x 30 tiles</b>. Design your layouts on multiples of 8 when you can."],
    ["Colours on screen", "Anything from the 50 palettes, five shades each, and different parts of the picture can use different palettes (section 3)."],
    ["Speed", "60 frames per second by default; <font name='Courier'>setfps(30)</font> selects 30. 60 is the goal and is unproven on the real hardware."],
    ["Constants in Lua", "<font name='Courier'>SCREEN_W</font> = 320 and <font name='Courier'>SCREEN_H</font> = 240."],
    ["Emulator window", "Default 2x scale of the real panel. The window can be resized; pixels stay square. F2 hides the picture of the device and shows only the screen; F3 switches 3D on and off; F9 saves a screenshot (4x)."],
], [1.4, 5.7]))
story.append(P("The console's own home screen (the launcher) is separate from your game. It is not drawn over your game: your cart owns all 320 x 240 pixels. Holding START for 3 seconds always closes the game and returns the player to the home screen, and a game cannot disable that. A short tap on START is still yours (pause, menus); only the long hold is reserved. Do not put important things in the very corners without testing: the panel's edges and bezel on the finished shell have not been measured, so leave a small margin of a few pixels for things the player must read.", base))
story.append(P("<b>Coordinates for design work:</b> sprite sizes: 8 x 8 = 1 tile, 16 x 16 = 2 x 2 tiles, 24 x 24 = 3 x 3, 32 x 32 = 4 x 4 (draw a 32 x 32 character as one 4 x 4 block of sprites with <font name='Courier'>spr(n, x, y, 4, 4)</font>). A full-screen background is 40 x 30 tiles; the map is 256 x 256 tiles (2048 x 2048 pixels) so levels can scroll.", base))
story.append(P("2  Controls and touch", h1))
story.append(T([
    ["Input", "In Lua", "Emulator key"],
    ["D-pad", "LEFT, RIGHT, UP, DOWN", "Arrow keys"],
    ["A / B", "A (4), B (5)", "Z / X"],
    ["X / Y", "X (6), Y (7)", "A / S"],
    ["START", "START (8)", "Enter"],
    ["Touch screen", "touch(), touchp(), touchr()", "Mouse (left button)"],
    ["Reserved", "START held for 3 s closes your game and returns to the home screen, which starts over from its splash. There is no SELECT button.", "Esc also returns to the home screen"],
], [1.3, 3.6, 2.2]))
story.append(P("<b>Buttons:</b> <font name='Courier'>btn(b)</font> is true while held, <font name='Courier'>btnp(b)</font> is true on the frame it was pressed. <b>Touch:</b> one finger only; <font name='Courier'>local x, y = touch()</font> gives the finger position in game pixels (x 0 to 319, y 0 to 239) while it is down, otherwise nil; <font name='Courier'>touchp()</font> only on the frame the finger lands (use it for taps and on-screen buttons); <font name='Courier'>touchr()</font> only on the frame the finger lifts. Every game should work with the buttons alone. Touch is an extra, so a game that needs it must say so. The touch mapping on the real screen is not verified yet.", base))
story.append(PageBreak())

# ------------------------------------------------------------------ 3 palette
story.append(P("3  Palettes, shades and 3D", h1))
story.append(P("<b>The rule.</b> Moonboy has exactly <b>50 palettes</b>, and every palette has exactly <b>five colours</b> plus <b>transparency</b>. Every tile, sprite, shape and letter on screen is drawn with one of the 50. Different things on screen can use different palettes in the same picture. <b>A game cannot use any other colour in any other way</b>: it cannot define a colour, mix one or change one. This is what makes every Moonboy game look like it belongs on the same console.", base))
story.append(P("The five colours of a palette are its <b>shades</b>, always sorted from dark to light: <b>shade 1 is the darkest, shade 5 the lightest</b>. <b>Shade 0 is transparent</b> (only in sprite art). Your drawing code and your art talk about shades; the palette decides what they look like.", base))
rows = [["#", "Palette", "Shade 1", "Shade 2", "Shade 3", "Shade 4", "Shade 5"]]
data = [[Paragraph(x, cellb) for x in rows[0]]]
st = [('GRID', (0, 0), (-1, -1), 0.4, colors.Color(.5, .5, .55)), ('VALIGN', (0, 0), (-1, -1), 'MIDDLE'), ('BACKGROUND', (0, 0), (-1, 0), colors.Color(.86, .87, .93)),
      ('TOPPADDING', (0, 0), (-1, -1), 1), ('BOTTOMPADDING', (0, 0), (-1, -1), 1)]
swatch = ParagraphStyle('sw', parent=cell, fontSize=5.6, leading=7, alignment=1)
for i, (name, cols) in enumerate(PALS):
    row = [Paragraph(str(i), cell), Paragraph(name, cell)]
    for k, c in enumerate(cols):
        hx = '%02X%02X%02X' % c
        fg = '#000000' if bright(c) > 120 else '#ffffff'
        row.append(Paragraph("<font color='%s' name='Courier'>%s</font>" % (fg, hx), swatch))
        st.append(('BACKGROUND', (2 + k, i + 1), (2 + k, i + 1), colors.HexColor('#' + hx)))
    data.append(row)
tb = Table(data, colWidths=[0.3 * inch, 1.6 * inch, 0.78 * inch, 0.78 * inch, 0.78 * inch, 0.78 * inch, 0.78 * inch], rowHeights=[13] + [11.5] * len(PALS), repeatRows=1)
tb.setStyle(TableStyle(st)); story.append(tb)
story.append(Spacer(1, 4))
story.append(P("<b>The list above can still change.</b> These 50 palettes were chosen on 2026-11-30 (names and authors are credited in <font name='Courier'>docs/PALETTES.md</font>), and the list may still change or grow. Palette 0 is the console's default system palette. If the list changes, every game keeps working and simply looks different, so: <b>draw art in the guide greys, and keep palette numbers in named constants</b> (for example <font name='Courier'>local PAL_WORLD, PAL_HERO, PAL_HUD = 3, 11, 0</font>). Do not describe a palette to an AI model by what its colours are today.", warn))
story.append(P("Drawing with palettes", h2))
story.append(T([
    ["What", "How"],
    ["Choose the palette for what you draw next", "<font name='Courier'>palette(p)</font> (p = 0 to 49). <font name='Courier'>palette()</font> returns the current one. It stays set until you change it, also from one frame to the next, so set it at the start of <font name='Courier'>_draw</font>."],
    ["Pick a colour", "Every drawing call takes a <b>shade 1 to 5</b>: <font name='Courier'>cls(1)</font>, <font name='Courier'>pset(x, y, 4)</font>, <font name='Courier'>rectfill(x0, y0, x1, y1, 2)</font>, <font name='Courier'>text(s, x, y, 3)</font>, <font name='Courier'>color(3)</font> (pen; starts at 4). <font name='Courier'>cls()</font> clears to shade 1. A shade outside 1 to 5 is an error, never a silent guess."],
    ["Sprites", "<font name='Courier'>spr(n, x, y, w, h, flipx, flipy, palette)</font>. Without the last argument the sprite uses the current palette. The same sprite can be drawn in any of the 50 palettes."],
    ["Map cells", "Every map cell has its own palette: <font name='Courier'>map.csv</font> cell <font name='Courier'>12:5</font> = tile 12 in palette 5; <font name='Courier'>mset(x, y, tile, palette)</font>; read back with <font name='Courier'>mget</font> (tile) and <font name='Courier'>mpal</font> (palette)."],
    ["Read the screen", "<font name='Courier'>pget(x, y)</font> gives the shade, <font name='Courier'>ppal(x, y)</font> the palette (0 outside the screen)."],
    ["Gone", "<font name='Courier'>pal()</font>, <font name='Courier'>palt()</font>, <font name='Courier'>palset()</font> and <font name='Courier'>palette.txt</font> do not exist. Calling one is an error that says so; a cart carrying a palette is refused. Flashes and fades are done by switching palette or shade."],
], [1.9, 5.2]))
story.append(C("""function _draw()
  palette(3); cls(1)                 -- background in palette 3
  rectfill(10, 10, 60, 40, 2)        -- a panel: shade 2
  text("SCORE 120", 14, 14, 4)       -- bright text: shade 5
  palette(11)                        -- another palette for the next things
  spr(1, 80, 50)                     -- sprite 1 drawn in palette 11
  spr(1, 100, 50, 1, 1, false, false, 5)   -- the same sprite in palette 5
end"""))
story.append(P("<b>How your PNG is read.</b> <font name='Courier'>sheet.png</font> and <font name='Courier'>icon.png</font> are read pixel by pixel into shades. Draw them in the <b>five guide greys</b>: <font name='Courier'>000000</font> = shade 1, <font name='Courier'>404040</font> = shade 2, <font name='Courier'>808080</font> = shade 3, <font name='Courier'>BFBFBF</font> = shade 4, <font name='Courier'>FFFFFF</font> = shade 5; a transparent pixel (alpha below half) is shade 0, see-through. You may instead paint with the exact five colours of one palette from the table; the packer recognises them. Any other colour is matched to the nearest grey by brightness and the packer prints a warning with the first such pixel. Because art is only shades, the same sheet can be shown in any palette: keep strong contrast between shade 1 and shade 5 and do not rely on shade 2 and 3 being very different.", base))
story.append(P("3D mode (red/cyan glasses)", h2))
story.append(P("The player switches <b>3D</b> on in the home screen's Settings (START or Y on the home screen, or the cog; then LEFT = off, RIGHT = on, or A or a tap to flip the 3D row). In the emulator F3 toggles it, and <font name='Courier'>--3d</font> starts with it on. It is <b>off by default</b>. With the setting on, everything is drawn twice, once for each eye, shifted in opposite directions, and the console mixes the two pictures for <b>red/cyan glasses with the red lens over the left eye</b>.", base))
story.append(T([
    ["Call", "Meaning"],
    ["depth(d)", "Where everything drawn from now on sits. d is a whole number from -8 to 8 (anything else is an error). <b>0 is the screen itself, positive comes toward the player, negative goes behind the screen.</b> It resets to 0 before every <font name='Courier'>_update</font> and <font name='Courier'>_draw</font>, so call it again each frame."],
    ["stereo()", "true when the player's 3D setting is on, otherwise false. Use it to hint that 3D is available, or to skip extra work."],
], [1.2, 5.9]))
story.append(P("Rules worth knowing: a game that never calls <font name='Courier'>depth()</font> looks exactly the same with 3D on and off; <font name='Courier'>clip()</font> and <font name='Courier'>camera()</font> work as usual (the clip applies to each eye after the shift); <font name='Courier'>pget</font> reads back what <font name='Courier'>pset</font> wrote at the current depth; the error screen is always flat. <b>Colours look different in 3D:</b> the red lens shows the left picture as brightness only and the cyan lens shows the right picture in colour, so expect a tint and rely on contrast between shades. <b>A game must be fully playable and readable flat</b>; keep text and anything essential at depth 0. A cart needs no special code for 3D: look at <b>MOON SLOPE</b> (<font name='Courier'>sdk/carts/slope</font>) with 3D switched on. Not known yet: how the 3D picture looks on the real panel, and what it does to the frame rate.", base))
story.append(P("<b>Version note:</b> an older preview of this guide described a 16-colour model with <font name='Courier'>palette.txt</font>. That model is gone. Carts packed with that SDK are refused with a message asking you to repack them.", small))

# ------------------------------------------------------------------ 4 sprites
story.append(P("4  Sprites, tiles and home-screen icons", h1))
story.append(P("Sprite sheet and tiles", h2))
story.append(T([
    ["Item", "Specification"],
    ["File", "<font name='Courier'>sheet.png</font> in the cart folder. At most 512 x 512 pixels (smaller is fine), drawn in the five guide greys (section 3). Transparent pixels are see-through."],
    ["Layout", "64 x 64 cells of 8 x 8 pixels = 4096 sprites, numbered row by row: sprite 0 is top-left, sprite 1 is to its right, sprite 64 is directly below sprite 0. Sprite n sits at x = (n mod 64) x 8, y = (n div 64) x 8."],
    ["Big sprites", "<font name='Courier'>spr(n, x, y, w, h)</font> (an eighth argument picks the palette) draws a block w cells wide and h tall starting at sprite n. A 2 x 2 character at sprite 32 uses cells 32, 33, 96, 97. Keep big characters aligned on the grid."],
    ["Flipping", "<font name='Courier'>spr(n, x, y, 1, 1, true, false)</font> flips left-right (the last two arguments are flip-x and flip-y). Draw a character once, facing one way."],
    ["Animation", "Put frames in neighbouring cells and pick one by counting frames, for example <font name='Courier'>spr(8 + (frames() // 8) % 4, x, y)</font>: four frames, each shown for 8 game frames."],
    ["Tile map", "<font name='Courier'>map.csv</font>: up to 256 x 256 cells separated by commas or spaces. A cell is a sprite number 0 to 4095 (0 = empty, not drawn) or <font name='Courier'>tile:palette</font> such as <font name='Courier'>12:5</font>; a cell without a palette uses palette 0. <font name='Courier'>map(cx, cy, sx, sy, cw, ch)</font> draws part of it, each cell in its own palette. Make tiles that repeat without seams."],
    ["Sprite flags", "<font name='Courier'>flags.txt</font>: one number 0 to 255 per sprite (eight on/off switches for your own rules, such as solid or harmful). Read with <font name='Courier'>fget(n, bit)</font>."],
    ["Do not", "Resize, rotate or anti-alias. Hand-placed pixels only. Work at 400 % or 800 % zoom in your editor."],
], [1.2, 5.9]))
story.append(P("Home-screen thumbnails (icons)", h2))
story.append(T([
    ["Item", "Specification"],
    ["<b>Best size</b>", "<b>24 x 24 pixels</b>, file <font name='Courier'>icon.png</font> in the cart folder, next to <font name='Courier'>main.lua</font>. A smaller PNG is centred; a larger one is refused with an error."],
    ["How it is shown", "On the selected card the icon is drawn at 2x (<b>48 x 48 on screen</b>) inside a 60 x 60 frame with a bright outline (shade 3 of the home screen's palette); the card bobs gently up and down. Cards beside it show the icon at 1x (24 x 24) inside a 36 x 36 frame. So the icon must read well both big and tiny."],
    ["Background behind it", "Dark. The selected card is filled with shade 2 of the home screen's palette, the neighbouring cards with shade 1. See-through pixels show that background, so do not draw a dark icon on a dark outline-less shape."],
    ["Palette", "Draw the icon in the five guide greys like any other art (section 3). The home screen shows it in the palette named by the <font name='Courier'>palette:</font> line of your <font name='Courier'>meta.txt</font> (0 to 49; palette 0 if the line is missing). Pick the one your game's own look is closest to. If you paint the icon in the exact colours of one palette and <font name='Courier'>meta.txt</font> names a different one, the packer warns you. Transparent pixels are see-through."],
    ["No icon", "The home screen draws a plain cartridge with the first letter of the title. Always ship an icon."],
    ["Title and text", "From <font name='Courier'>meta.txt</font> (section 6): under the icon the home screen shows the title (up to 23 characters), then the author and version, then the description (up to 63 characters), which scrolls if it is too long to fit."],
    ["Design advice", "Bold silhouette, three or four of the shades, a one-pixel outline in shade 1, the main subject centred, 1 to 2 pixels of empty border. Test it small (24 x 24) first, then check the 48 x 48 view."],
], [1.2, 5.9]))
story.append(PageBreak())

# ------------------------------------------------------------------ 5 sound
story.append(P("5  Sound: what you need to put music and effects in a game", h1))
story.append(P("<b>Short answer:</b> you need two plain text files, <font name='Courier'>sfx.txt</font> (sound effects) and <font name='Courier'>music.txt</font> (songs), next to <font name='Courier'>main.lua</font>, and the emulator to listen. There is <b>no audio file import</b>: no WAV, MP3, OGG or MIDI. Every sound on the Moonboy comes from <b>recorded instruments</b>. A game carries its own instruments in its cart as a soundfont; the default one (48 instruments: piano, strings, bass, drums ...) is listed in <font name='Courier'>docs/INSTRUMENTS.md</font>. You write notes and say which instrument plays them; the console makes the sound.", box))
story.append(T([
    ["Fact", "Value"],
    ["Instrument bank", "The console's own bank is three instruments (Concert Harp, Marimba, Vibraphone; about 131 KB) for its menus and boot chime. A game brings its own instruments in its cart: Moonside Editor exports a trimmed copy of the default 48-instrument soundfont (<font name='Courier'>data/soundfonts/default.mbsf</font>, 1,108 KB) containing only the instruments the project's sounds use, with their original numbers kept; a project with no sounds writes no <font name='Courier'>bank.mbsf</font>. The list and numbers are in <font name='Courier'>docs/INSTRUMENTS.md</font>. Up to <b>12 notes</b> can sound at once. A cart's soundfont replaces the console's bank while the cart runs."],
    ["Lanes", "Music and effects play on 4 lanes (0 to 3). An effect that plays on a lane replaces the music on that lane while it lasts. Notes played straight from Lua with <font name='Courier'>inote()</font> use no lane."],
    ["Output", "22050 Hz, 16-bit, mono. Generated with integer maths, so every platform sounds identical."],
    ["Pitch range in files", "C1 (about 33 Hz) to D#6 (about 1245 Hz). Write sharps with <font name='Courier'>#</font> and flats with <font name='Courier'>b</font>: C#4, Bb3. Anything outside the range is rejected by the packer. In code, <font name='Courier'>inote()</font> takes any MIDI note from 0 to 127."],
    ["Sound effects", "Up to <b>64</b> (numbered 0 to 63), each with up to <b>32 steps</b>."],
    ["Step length", "Set per effect with <font name='Courier'>speed=</font> 1 to 255 <i>ticks</i>. One tick is 184 samples, about <b>8.3 milliseconds</b>. Step time = speed x 8.3 ms."],
    ["Volume", "0 to 15 per step (default 12)."],
    ["Music", "Up to <b>64 patterns</b>. A pattern plays four effects at once, one per lane, and lasts as long as the longest of them (a looping effect repeats until the pattern ends)."],
    ["Effects per note", "none, slide, vibrato, drop, fadein, fadeout, and tie (keep the sounding note going)."],
    ["Player volume", "The player sets the master volume in the home screen settings. Your game cannot change it."],
    ["Not known yet", "How loud the real speaker is and how low it can go. Small speakers usually reproduce deep bass poorly, so lean on notes from about C2 up for anything important, and test on the device when it arrives."],
], [1.5, 5.6]))
story.append(P("Writing a sound effect (<font name='Courier'>sfx.txt</font>)", h2))
story.append(C("""; Lines starting with ; are comments.
; sfx NUMBER inst=INSTRUMENT speed=TICKS_PER_STEP loop=FIRST-LAST
; inst= is required: it says which instrument of the bank plays this effect.
sfx 0 inst=19 speed=2
  C5:15 E5:15 G5:15 C6:15          ; a quick rising run on the Marimba (instrument 19)
sfx 1 inst=27 speed=3
  D2:15 C2:13                      ; the Snare Drum (27): drums always play to their end
sfx 2 inst=3 speed=2
  C4:12 E4:12:slide G4:12:slide C5:12:slide C5:8:fadeout
                                   ; a step is NOTE or NOTE:VOLUME or NOTE:VOLUME:EFFECT
sfx 3 inst=15 speed=12 loop=0-4
  A1 - - A1 - - E2 -               ; a bass line (Bass Recorder, 15); '-' is a rest"""))
story.append(P("A step is <font name='Courier'>NOTE</font>, <font name='Courier'>NOTE:VOLUME</font> or <font name='Courier'>NOTE:VOLUME:EFFECT</font>, with every part after the note optional. A note sounds until the next rest (<font name='Courier'>-</font>) or the end of the effect, and then dies away with the instrument's own release time; <b>every new step starts a new note</b>, so to hold one note for a long time, give the effect a long <font name='Courier'>speed</font> and a single step, or tie the steps together (below). <font name='Courier'>loop=A-B</font> repeats steps A up to (not including) B while the sound plays.", base))
story.append(P("<b>Tied notes.</b> Write <font name='Courier'>tie</font> as the effect to keep the sounding note going instead of starting a new one; the pitch may change, for example <font name='Courier'>C4:12 E4:12:tie</font>. Join a tie with another effect by a plus sign: <font name='Courier'>E4:12:slide+tie</font>. <b>Drums.</b> In the default soundfont each drum is its own one-shot instrument (Bass Drum 26, Snare Drum 27, Hi-Hat 34 ...) and always plays the drum to its end, whatever the step length. Instrument numbers are those of <font name='Courier'>docs/INSTRUMENTS.md</font>; an instrument the cart did not bring is refused with a message that names the line.", base))
story.append(P("Writing music (<font name='Courier'>music.txt</font>)", h2))
story.append(C("""; Each pattern lists four sfx numbers, one for each of the four lanes (the order does not matter:
; every sfx brings its own instrument).
pattern 0: 2 0 3 1 loopstart     ; four sfx numbers.  '-' = nothing
pattern 1: 2 - 3 1 loopend       ; loopend jumps back to the nearest loopstart
pattern 2: - - - - stop          ; stop ends the music (never reached in a loop)"""))
story.append(P("So a song is built from effects: write the bass line as one effect with a bass instrument, the melody as one with a lead instrument, the drums as one with a drum instrument, then list which four play together in each pattern. The <font name='Courier'>jukebox</font> sample cart in the package is a complete working example (two original demo songs, sound effects and a tour of every instrument). Open its <font name='Courier'>sfx.txt</font> and <font name='Courier'>music.txt</font> beside this page.", base))
story.append(P("Playing sound from Lua", h2))
story.append(T([
    ["Call", "Meaning"],
    ["sfx(n [, lane [, start]])", "Play effect n (0 to 63). lane picks the lane (0 to 3); without it the console picks the least busy one. start is the first step."],
    ["sfx(-1 [, lane])", "Stop the effect on one lane, or all."],
    ["music(n [, fade_ms [, mask]])", "Start music at pattern n. fade_ms fades in. mask chooses which lanes the music may use (bit 0 = lane 0 ... default 15 = all). <b>Use a mask to keep a lane free for effects</b> (for example mask 7 keeps lane 3 for your own sounds). An effect replaces the music on its lane while it plays."],
    ["music(-1 [, fade_ms])", "Stop the music, optionally fading out."],
    ["music_playing() / sfx_playing(lane)", "The pattern or effect number playing, or nil."],
    ["inote(inst, midi, frames [, vol])", "Play instrument inst at MIDI note midi (0 to 127, 60 = middle C, 69 = A4 = 440 Hz), let go after frames frames. Uses no lane; notes can overlap (chords). A wrong instrument number or note is an error that says so."],
    ["instrument_name(n) / instrument_keys(n)", "The instrument's name (nil if there is none) / lowest key, highest key and whether it plays to its end (drums). Drum kits have one key per drum."],
    ["silence([lane])", "Stop effects and instrument notes on one lane, or on all lanes plus every <font name='Courier'>inote()</font> note if no lane is given. The music keeps playing; use <font name='Courier'>music(-1)</font> to stop it."],
], [2.3, 4.8]))
story.append(P("Timing and tuning", h2))
story.append(P("One step lasts speed x 8.3 ms. For a song at roughly 120 beats per minute: a sixteenth note is about 125 ms, which is <font name='Courier'>speed=15</font>; an eighth note is about 250 ms, <font name='Courier'>speed=30</font>. At <font name='Courier'>speed=15</font> the longest possible effect (32 steps) lasts about 4 seconds, so a longer tune is built from several patterns. Short effects (a coin, a jump) are usually <font name='Courier'>speed=1</font> to <font name='Courier'>3</font>.", base))
story.append(P("<b>Listening and checking.</b> Run the cart in the emulator and play it. To save the sound to a file you can inspect in any audio program: <font name='Courier'>moonboy-emu --headless --frames 600 --wav out.wav path\\to\\cart</font> (600 frames is 10 seconds at 60 fps; it needs a way for the cart to start the music by itself, or a scripted button press with <font name='Courier'>--input</font>). The packer reports mistakes with the file and line number (a wrong note name, a volume above 15, more than 32 steps).", base))
story.append(PageBreak())

# ------------------------------------------------------------------ 6 cart
story.append(P("6  Cart folder, limits, metadata and saves", h1))
story.append(P("A cart starts as a folder. These are all the files it can contain:", base))
story.append(T([
    ["File", "Meaning"],
    ["<font name='Courier'>main.lua</font>", "<b>Required.</b> Your game."],
    ["<font name='Courier'>other.lua</font>", "More scripts. Load with <font name='Courier'>include(\"other\")</font>. File names up to 31 characters, no sub-folders."],
    ["<font name='Courier'>sheet.png</font>", "Sprite sheet, up to 512 x 512, in the five guide greys (sections 3 and 4)."],
    ["<font name='Courier'>palette.txt</font>", "<b>Not allowed.</b> Games cannot define colours; the packer refuses a folder that contains one (section 3)."],
    ["<font name='Courier'>map.csv</font>, <font name='Courier'>flags.txt</font>", "Tile map (cells are <font name='Courier'>tile</font> or <font name='Courier'>tile:palette</font>) and sprite flags (section 4)."],
    ["<font name='Courier'>sfx.txt</font>, <font name='Courier'>music.txt</font>", "Sound effects and music (section 5). music.txt needs sfx.txt."],
    ["<font name='Courier'>icon.png</font>", "24 x 24 home-screen icon (section 4)."],
    ["<font name='Courier'>meta.txt</font>", "Title, author, version, description, icon palette and save id (below). Strongly recommended."],
], [1.7, 5.4]))
story.append(P("meta.txt", h2))
story.append(C("""title: MOON SLOPE
author: Your Name
version: 0.1
description: Slide down the lunar hills.
palette: 5
id: yourname.moon-slope
; Lines starting with ; or # are comments."""))
story.append(P("Limits: <b>title</b> 23 characters, <b>author</b> 23, <b>version</b> 11, <b>description</b> 63, <b>palette</b> 0 to 49 (the palette the home screen shows your icon in), the whole file 1024 bytes. Use plain ASCII letters, digits and punctuation (the packer warns about anything else). <b>id</b>: lower-case letters a to z, digits and <font name='Courier'>. _ -</font>, at most 30 characters. The id keys the player's save game: <b>never change it after release</b>, or players lose their saves when you update. Without an id, every rebuild of the game gets a new empty save slot. Two carts with the same id share one slot.", base))
story.append(P("Limits at a glance", h2))
story.append(T([
    ["Limit", "Value"],
    ["Cart size", "Up to <b>5 MB</b> and <b>80 files</b> per cart (<font name='Courier'>MB_CART_MAX_BYTES</font>, <font name='Courier'>MB_CART_MAX_FILES</font>). A cart is held whole in memory, so it shares the console's 8 MB of PSRAM with the 2 MB Lua heap: the two limits are one decision and move together (PROPOSED, to be measured on hardware)."],
    ["Lua memory", "The Lua heap is <b>2 MB</b>, in PSRAM (<font name='Courier'>mem()</font> tells you how much you use, in KB; <font name='Courier'>hwinfo().lua_limit</font> returns the limit in bytes). This and the cart size are one decision."],
    ["Time per frame", "A runaway guard stops a cart that runs more than 5,000,000 Lua instructions in one callback. How much the real chip can do in 1/60 s is unknown until it is measured; keep loops modest."],
    ["Save data", "One string per cart, up to <b>4096 bytes</b>. <font name='Courier'>savedata(str)</font> and <font name='Courier'>loaddata()</font>. Turn numbers and tables into text yourself."],
    ["Lua", "Lua 5.4 with 32-bit numbers (integers wrap around at about 2 billion; fractions have about 7 digits). No <font name='Courier'>io</font>, <font name='Courier'>os</font>, <font name='Courier'>require</font>, <font name='Courier'>load</font>. Use <font name='Courier'>rnd()</font> and <font name='Courier'>irnd(n)</font>, not <font name='Courier'>math.random</font>."],
    ["Errors", "Any Lua error stops the game and shows the message and a traceback on screen. Press A to restart."],
], [1.3, 5.8]))

# ------------------------------------------------------------------ 7 workflow
story.append(P("7  Running, testing and packing", h1))
story.append(P("Commands (Windows: open a Command Prompt in the folder that holds <font name='Courier'>moonboy-emu.exe</font>; on Linux use <font name='Courier'>./moonboy-emu</font>):", base))
story.append(T([
    ["I want to", "Command"],
    ["See the home screen with the sample games", "<font name='Courier'>moonboy-emu.exe</font> (looks for a <font name='Courier'>carts</font> folder next to it)"],
    ["Run my game and reload when I save", "<font name='Courier'>moonboy-emu.exe --watch C:\\path\\to\\mygame</font> (F5 restarts by hand)"],
    ["Test it on the real home screen", "<font name='Courier'>moonboy-emu.exe --carts-dir C:\\path\\to\\folder-of-games</font> (each game in its own sub-folder)"],
    ["Pack a cart file", "<font name='Courier'>moonboy-emu.exe --pack mygame.mbc C:\\path\\to\\mygame</font> (prints warnings)"],
    ["See what the console will show for a cart", "<font name='Courier'>moonboy-emu.exe --info C:\\path\\to\\mygame</font>"],
    ["Render a screenshot without a window", "<font name='Courier'>moonboy-emu.exe --headless --frames 120 --png shot.png --png-scale 4 mygame</font>"],
    ["Press buttons in a test", "<font name='Courier'>--input \"10-20:A+RIGHT;30:START\"</font> and touch: <font name='Courier'>--touch \"10-20:80,60\"</font>"],
    ["Hide the device picture", "<font name='Courier'>--screen-only</font>, or F2 while running"],
    ["Try 3D", "<font name='Courier'>moonboy-emu.exe --3d C:\\path\\to\\mygame</font>, or press F3 while running (the setting is remembered)"],
], [2.6, 4.5]))
story.append(P("Keys: arrows, Z (A), X (B), A (X), S (Y), Enter (START), mouse = touch, F5 restart, F2 screen only, F3 3D on/off, F9 screenshot, F11 fullscreen, Tab fast-forward (hold), Esc back to the home screen (and quit from the home screen). Your game's <font name='Courier'>print()</font> output appears in the console window. Saves made in the emulator go to a per-user folder and survive restarts.", base))
story.append(P("<b>A good first hour:</b> (1) copy <font name='Courier'>sdk/template</font> to a new folder; (2) choose a palette with <font name='Courier'>palette(n)</font> and draw with shades 1 to 5; (3) draw eight sprites in <font name='Courier'>sheet.png</font> in the five guide greys and show them with <font name='Courier'>spr()</font>; (4) write one sound effect in <font name='Courier'>sfx.txt</font> and play it on a button press with <font name='Courier'>sfx(0)</font>; (5) add <font name='Courier'>meta.txt</font> (with a <font name='Courier'>palette:</font> line) and a 24 x 24 <font name='Courier'>icon.png</font>; (6) run it from the home screen with <font name='Courier'>--carts-dir</font> and look at your icon.", box))
story.append(PageBreak())

# ------------------------------------------------------------------ 8 cheat sheet
story.append(P("8  Lua cheat sheet", h1))
story.append(P("Every Moonboy function on one page. Shade arguments (1 darkest to 5 lightest) are optional and default to the pen (<font name='Courier'>color(s)</font>, initially 4); <font name='Courier'>cls()</font> defaults to shade 1. Numbers may be fractions (rounded down).", small))
story.append(T([
    ["Area", "Functions"],
    ["Game loop", "<font name='Courier'>_init()</font> once at start; <font name='Courier'>_update()</font> then <font name='Courier'>_draw()</font> every frame. <font name='Courier'>setfps(30)</font> or <font name='Courier'>setfps(60)</font>."],
    ["Screen", "<font name='Courier'>cls([s])</font> <font name='Courier'>color(s)</font> <font name='Courier'>pset(x,y[,s])</font> <font name='Courier'>pget(x,y)</font> (shade) <font name='Courier'>ppal(x,y)</font> (palette) <font name='Courier'>line(x0,y0,x1,y1[,s])</font> <font name='Courier'>rect(x0,y0,x1,y1[,s])</font> and <font name='Courier'>rectfill</font> (two <b>corners</b>, inclusive, not width and height) <font name='Courier'>circ(cx,cy,r[,s])</font> <font name='Courier'>circfill</font>"],
    ["Text", "<font name='Courier'>text(str,x,y[,s])</font> returns the x after the last character; <font name='Courier'>textw(str)</font> gives the width in the font you are using. <b>The console carries eight fonts</b>, like the palettes and the instruments: <font name='Courier'>font(n)</font> picks one of 0 to 7 and a game cannot supply its own. Font 0 (Chunky Sans) is the default: capitals 5 pixels tall, about 26 a line, 15 lines on screen. Font 3 is the console's own Moonboy Round. <font name='Courier'>fontline()</font> gives the line height of the font you are on. Always measure with textw and space rows with fontline; never count characters."],
    ["Fonts", "0 Chunky Sans (default) &middot; 1 Undead Pixel (the most text) &middot; 2 Mono Clean &middot; 3 Moonboy Round &middot; 4 Sci Mono &middot; 5 Mono Prophet &middot; 6 Manuscript &middot; 7 Crooked. Every one fits a whole screen of text: at least 20 capitals across and 10 lines down. The player picks the <i>system</i> font in Settings; that changes the home screen, not your game. Seven of the eight are Not Jam's CC0 pixel fonts."],
    ["Sprites", "<font name='Courier'>spr(n,x,y[,w,h[,flipx,flipy[,pal]]])</font> <font name='Courier'>map(cx,cy,sx,sy[,cw,ch])</font> <font name='Courier'>sget(x,y)</font> <font name='Courier'>sset(x,y,shade)</font> (0 = see-through) <font name='Courier'>mget(x,y)</font> (tile) <font name='Courier'>mpal(x,y)</font> <font name='Courier'>mset(x,y,n[,pal])</font> <font name='Courier'>fget(n[,bit])</font> <font name='Courier'>fset(n,[bit,]v)</font>"],
    ["View", "<font name='Courier'>camera([x,y])</font> shifts drawing; <font name='Courier'>clip([x,y,w,h])</font> limits drawing; both reset when called with nothing."],
    ["Palette", "<font name='Courier'>palette(p)</font> chooses palette 0 to 49 for what is drawn next; <font name='Courier'>palette()</font> returns it. There is nothing else: games cannot define colours."],
    ["3D", "<font name='Courier'>depth(d)</font> (-8 to 8, resets every frame) <font name='Courier'>stereo()</font> (is the player's 3D setting on?)"],
    ["Input", "<font name='Courier'>btn(b)</font> <font name='Courier'>btnp(b)</font> (or no argument for a bit set of all buttons) <font name='Courier'>touch()</font> <font name='Courier'>touchp()</font> <font name='Courier'>touchr()</font>. Constants LEFT RIGHT UP DOWN A B X Y START."],
    ["Sound", "<font name='Courier'>sfx</font> <font name='Courier'>music</font> <font name='Courier'>music_playing</font> <font name='Courier'>sfx_playing</font> <font name='Courier'>inote</font> <font name='Courier'>instrument_name</font> <font name='Courier'>instrument_keys</font> <font name='Courier'>silence</font> (section 5)"],
    ["LEDs", "<font name='Courier'>led(i,r,g,b)</font> for LED 0 to 3, values 0 to 255; <font name='Courier'>ledall(r,g,b)</font>. Four RGB LEDs under the screen on the finished Moonboy; the firmware limits their brightness and turns them off on a low battery."],
    ["Saving", "<font name='Courier'>savedata(str)</font> (max 4096 bytes, returns true on success) <font name='Courier'>loaddata()</font> (string or nil)"],
    ["Time, random", "<font name='Courier'>time()</font> seconds <font name='Courier'>frames()</font> <font name='Courier'>rnd([n])</font> fraction below n <font name='Courier'>irnd(n)</font> whole number 0 to n-1 <font name='Courier'>srand([seed])</font>. The generator starts the same every run unless you call srand()."],
    ["Other", "<font name='Courier'>mem()</font> Lua memory in KB <font name='Courier'>print(...)</font> to the developer log <font name='Courier'>include(name)</font>"],
    ["Lua itself", "base functions, <font name='Courier'>string</font>, <font name='Courier'>table</font>, <font name='Courier'>math</font>, <font name='Courier'>coroutine</font> are available."],
], [1.0, 6.1]))
story.append(P("Starter file (a short version of <font name='Courier'>sdk/template/main.lua</font>):", h2))
story.append(C("""function _init()
  x, y = 80, 60
end
function _update()
  if btn(LEFT)  then x = x - 1 end
  if btn(RIGHT) then x = x + 1 end
  if btn(UP)    then y = y - 1 end
  if btn(DOWN)  then y = y + 1 end
  if btnp(A) then inote(19, 81, 6, 12) end   -- btnp = pressed this frame only; instrument 19 = marimba, 81 = A5
end
function _draw()
  palette(0)                                   -- one of the console's 50 palettes
  cls(1)                                       -- shade 1: the palette's darkest colour
  circfill(x, y, 4, 5)                         -- shade 5: its lightest colour
  text("HELLO MOONBOY", 4, 4, 4)
end"""))

# ------------------------------------------------------------------ 9 LLM
story.append(P("9  Working with an AI model", h1))
story.append(P("Nothing is connected: there is no API and no plug-in. You copy text between the AI chat and your files. The package contains <font name='Courier'>docs/LLM_GUIDE.md</font>, written for the AI model.", base))
story.append(T([
    ["Step", "What you do"],
    ["1", "Open a new chat with your AI model and paste the whole of <font name='Courier'>LLM_GUIDE.md</font> as your first message."],
    ["2", "Describe the game in plain words. Say that the screen is 320 x 240, that colour comes from 50 palettes of 5 shades (the guide already tells the model), which palette numbers to use, and which buttons the game uses."],
    ["3", "Copy the Lua code it gives you into <font name='Courier'>main.lua</font>. Run it with <font name='Courier'>--watch</font>."],
    ["4", "If the game stops with an error, copy the red error text from the screen (or the console) back into the chat and say what you expected."],
    ["5", "For sound, ask for <font name='Courier'>sfx.txt</font> and <font name='Courier'>music.txt</font> in the format of section 5, and give the mood, tempo (use the speed numbers above) and which lanes are free. Say which instruments you want (the LLM guide ends with the instrument list)."],
    ["6", "Keep your own art. Give the AI the sprite numbers (a list like &quot;sprite 1 to 4 = hero walking, 16 = key&quot;) and which palette each belongs in, so it can draw them with <font name='Courier'>spr()</font>."],
], [0.6, 6.5]))
story.append(P("The guide for the AI model (<font name='Courier'>docs/LLM_GUIDE.md</font>) is generated from the same API reference as this page and carries four tested examples (including a 3D one). Its notes about the text font describe the Moonboy Round font.", small))

# ------------------------------------------------------------------ 10 checklist
story.append(P("10  Before you call a game finished", h1))
story.append(T([
    ["", "Check"],
    ["[  ]", "Runs from the home screen (<font name='Courier'>--carts-dir</font>), shows a title and a 24 x 24 icon."],
    ["[  ]", "<font name='Courier'>meta.txt</font> has an <font name='Courier'>id:</font> and it will never change."],
    ["[  ]", "Art is drawn in the five guide greys and the packer prints no colour warning; palette numbers are named constants, and the game still reads well in a different palette."],
    ["[  ]", "<font name='Courier'>meta.txt</font> has a <font name='Courier'>palette:</font> line for the icon."],
    ["[  ]", "Playable and readable with 3D off. If it uses <font name='Courier'>depth()</font>, also tried with 3D on (F3), with text and essentials at depth 0."],
    ["[  ]", "Every button used has a purpose; the game is fully playable without touch."],
    ["[  ]", "Text is measured with <font name='Courier'>textw()</font> and spaced with <font name='Courier'>fontline()</font>, not placed by counting characters."],
    ["[  ]", "Runs at the speed you chose; try <font name='Courier'>setfps(30)</font> if it is heavy."],
    ["[  ]", "<font name='Courier'>mem()</font> stays well under 2 MB during play; the cart file is small."],
    ["[  ]", "Saving works: close and reopen the emulator and the save is still there."],
    ["[  ]", "Sound: effects are short and clear, nothing clicks or drones, music leaves a lane free for effects."],
    ["[  ]", "START (hold 3 s) and Esc return to the home screen from every screen of the game, including error screens."],
], [0.5, 6.6]))
story.append(P("Questions, problems or wishes: write them in the margin of this guide and bring them next session. If anything here disagrees with what the emulator does, the emulator is right and I want to know.", small))

def build(out):
    doc = BaseDocTemplate(out, pagesize=letter, leftMargin=0.7 * inch, rightMargin=0.7 * inch, topMargin=0.65 * inch, bottomMargin=0.7 * inch,
                          title="Moonboy Developer Starter Guide", author="Moonboy")
    fr = Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id='f')
    doc.addPageTemplates([PageTemplate(id='p', frames=[fr], onPage=footer)])
    doc.build(story)

if __name__ == "__main__":
    out = sys.argv[1]
    tmp = out + ".part.pdf" if len(sys.argv) > 2 else out
    build(tmp)
    if len(sys.argv) > 2:
        from pypdf import PdfReader, PdfWriter
        w = PdfWriter()
        for f in (tmp, sys.argv[2]):
            for p in PdfReader(f).pages: w.add_page(p)
        w.write(out); os.remove(tmp)
    print("wrote", out)
