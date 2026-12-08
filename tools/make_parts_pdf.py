#!/usr/bin/env python3
"""Build Moonboy_prototype_parts.pdf: what to buy for the first prototype, against a $100 budget.

Prices are looked up by hand and go stale; the date is printed on the sheet so nobody trusts it forever.
"""
import os, sys
from reportlab.lib import colors
from reportlab.lib.pagesizes import letter
from reportlab.lib.styles import getSampleStyleSheet, ParagraphStyle
from reportlab.lib.units import inch
from reportlab.platypus import SimpleDocTemplate, Paragraph, Spacer, Table, TableStyle

DATE = "8 December 2026"
OUT = sys.argv[1] if len(sys.argv) > 1 else "Moonboy_prototype_parts.pdf"

INK, MUTED, RULE, BAND = colors.HexColor('#1b1d26'), colors.HexColor('#5a5f72'), colors.HexColor('#c9ccd8'), colors.HexColor('#eceef4')
ss = getSampleStyleSheet()
H1 = ParagraphStyle('H1', parent=ss['Title'], fontName='Helvetica-Bold', fontSize=19, textColor=INK, alignment=0, spaceAfter=2)
SUB = ParagraphStyle('SUB', parent=ss['Normal'], fontSize=9, textColor=MUTED, spaceAfter=10)
H2 = ParagraphStyle('H2', parent=ss['Normal'], fontName='Helvetica-Bold', fontSize=11, textColor=INK, spaceBefore=12, spaceAfter=4)
BODY = ParagraphStyle('BODY', parent=ss['Normal'], fontSize=8.6, leading=11.6, textColor=INK, spaceAfter=5)
CELL = ParagraphStyle('CELL', parent=ss['Normal'], fontSize=7.4, leading=9.2, textColor=INK)
CELLB = ParagraphStyle('CELLB', parent=CELL, fontName='Helvetica-Bold')
CELLM = ParagraphStyle('CELLM', parent=CELL, textColor=MUTED)

def P(t, s=CELL): return Paragraph(t, s)

# name, buy?, qty, unit, what for, where, note
ROWS = [
    ("ESP32-S3-Touch-LCD-2.8 <b>(SKU 27690, the touch version)</b>", 1, 1, 25.99, "The console itself.", "Waveshare",
     "<b>The S3, not the C6.</b> Same 2.8 inch 240 x 320 screen and the same peripherals, but 8 MB of PSRAM and 16 MB of flash "
     "instead of 512 KB and 4 MB - which is the whole reason the screen can be 320 x 240 and a game can be bigger than a Game Boy "
     "Color cart. The box has the 2030 speaker and the SH1.0 cables in it. The battery is not included; it is the next line."),
    ("3.7 V lithium battery, <b>MX1.25 2-pin</b>", 1, 1, 8.99, "Runs it off the mains.", "Amazon",
     "The board has an MX1.25 2-pin header and charges over USB-C. 1000-2000 mAh in a flat pack fits the shell. "
     "<b>Check the plug is MX1.25</b>, not JST-PH: they look alike and the pitch is different. Nothing is reverse-protected, "
     "so check the polarity against the silkscreen before plugging it in."),
    ("MCP23017 I/O expander board", 1, 1, 5.99, "Runs the nine buttons.", "Waveshare",
     "Adafruit sell one for $6.95. Goes on the GPIO10/11 I2C bus at address 0x20, which is clear of the IMU (0x6B) and the clock "
     "(0x51). The touch panel is on a bus of its own, so it cannot clash."),
    ("Tactile buttons, 6 mm, pack of ~50", 1, 1, 8.00, "D-pad, A, B, X, Y, START.", "Amazon",
     "Only nine are needed. Buy a pack; you will break some."),
    ("LED stick, 8 x <b>WS2812B-V6</b>", 1, 1, 5.95, "The mood strip under the screen.", "Waveshare",
     "<b>It must be the V6.</b> Only four of the eight are used. The V6 runs straight off the board's 3.3 V; the older "
     "WS2812B does not. See below before you order."),
    ("MicroSD card, 8-32 GB", 1, 1, 8.00, "Holds the carts.", "Anywhere",
     "The board takes cards up to 64 GB. Small and cheap is fine."),
    ("Jumper wire and a scrap of perfboard", 1, 1, 10.00, "Wiring the buttons and the LED stick.", "Amazon", ""),
    ("M2 x 8 mm self-tapping screws", 1, 1, 7.00, "Holding the two printed halves together.", "Amazon",
     "Four are used. Sold in assortment boxes; any M2 self-tapper of about 8 mm will do."),
    ("Red/cyan 3D glasses", 1, 1, 6.00, "The anaglyph 3D mode.", "Amazon",
     "Red lens over the LEFT eye. The first thing to drop if the total runs over."),
    ("Filament for the shell", 0, 1, 0.00, "The printed front and back.", "On hand",
     "About 90 g of PLA for both halves. PETG if it is going in a pocket. Costed at nothing because you have filament."),
    ("Soldering iron", 0, 1, 25.00, "The LED stick and the expander both need it.", "Amazon",
     "Only if you do not already have one."),
    ("USB-C cable", 0, 1, 8.00, "Power and flashing.", "Anywhere", "You almost certainly have one already."),
]

data = [[P("Part", CELLB), P("Buy", CELLB), P("Qty", CELLB), P("Unit", CELLB), P("Total", CELLB),
         P("What it is for", CELLB), P("Where", CELLB), P("Notes", CELLB)]]
total = 0.0
for name, buy, qty, unit, forwhat, where, note in ROWS:
    line = unit * qty if buy else 0.0
    if buy: total += line
    data.append([P(name), P("Yes" if buy else "No", CELL if buy else CELLM), P(str(qty)),
                 P("$%.2f" % unit if unit else "-"), P("$%.2f" % line if buy else "-", CELL if buy else CELLM),
                 P(forwhat), P(where), P(note, CELLM)])
data.append([P("<b>Selected total</b>"), P(""), P(""), P(""), P("<b>$%.2f</b>" % total),
             P("<b>%s $%.2f</b>" % ("under by" if total <= 100 else "over by", abs(100 - total)), CELLB), P(""),
             P("Of $100.", CELLM)])

doc = SimpleDocTemplate(OUT, pagesize=letter, leftMargin=0.5*inch, rightMargin=0.5*inch,
                        topMargin=0.5*inch, bottomMargin=0.5*inch, title="Moonboy prototype parts")
story = [Paragraph("Moonboy prototype parts", H1),
         Paragraph("First prototype, one builder. Prices looked up %s and they will drift. Budget $100." % DATE, SUB)]

t = Table(data, colWidths=[1.42*inch, 0.34*inch, 0.3*inch, 0.52*inch, 0.56*inch, 1.18*inch, 0.58*inch, 2.6*inch], repeatRows=1)
t.setStyle(TableStyle([
    ('VALIGN', (0,0), (-1,-1), 'TOP'),
    ('BACKGROUND', (0,0), (-1,0), BAND),
    ('BACKGROUND', (0,-1), (-1,-1), BAND),
    ('LINEBELOW', (0,0), (-1,0), 0.8, RULE),
    ('LINEABOVE', (0,-1), (-1,-1), 0.8, RULE),
    ('INNERGRID', (0,1), (-1,-2), 0.25, colors.HexColor('#e4e6ee')),
    ('BOX', (0,0), (-1,-1), 0.6, RULE),
    ('LEFTPADDING', (0,0), (-1,-1), 3), ('RIGHTPADDING', (0,0), (-1,-1), 3),
    ('TOPPADDING', (0,0), (-1,-1), 3), ('BOTTOMPADDING', (0,0), (-1,-1), 3),
]))
story += [t, Spacer(1, 4)]

story += [
    Paragraph("The shell is printed, not bought", H2),
    Paragraph("<b>hardware/moonboy-shell-front.stl</b> and <b>-back.stl</b>, 140 x 72 mm, about 90 g of filament for the pair. "
              "The front is modelled the way you hold it, so turn it over in the slicer to print: 180 degrees about X, face to the bed, "
              "no supports, 0.2 mm layers, 3 perimeters. The back tray prints as it comes. The flat patch at the bottom left is left "
              "uncut on purpose, for the UV printed logo. <b>Print the front first and offer the board up to it</b> before you print the "
              "back: every clearance in it is a guess and nothing has been printed yet.", BODY),

    Paragraph("What the board alone proves, before you wire anything", H2),
    Paragraph("Almost every open question in the project is answered by the first board, with nothing soldered: whether 60 fps holds on "
              "real hardware (on paper the screen transfer eats about 15 ms of a 16.7 ms frame, and I cannot tell you from here whether "
              "it makes it); whether the screen is the right way up and whether red and blue come out swapped; which audio pin actually "
              "makes sound; how the 45 palettes look on a real IPS panel; touch; whether Lua running out of PSRAM is fast enough; the home screen, the splash and the "
              "credits starfield; the instrument bank through a real speaker; loading carts off the SD card; battery life. The BOOT "
              "button on the board stands in for A, so you can get through the menus before a single button is wired. "
              "<b>docs/BRINGUP.md</b> is the checklist for that first power-on. Print it and write on it.", BODY),

    Paragraph("Three things to check before ordering", H2),
    Paragraph("<b>1. Do you have a soldering iron?</b> The LED stick and the expander both need wires soldered.", BODY),
    Paragraph("<b>2. The LED stick must say V6.</b> This was the one open hardware question and it is now settled, so read this "
              "before you click buy. The original WS2812B wants 3.7-5.3 V and needs its data line above 2.7 V, which a 3.3 V board "
              "cannot reliably give it - that is the part that needs 5 V and a level shifter. The <b>WS2812B-V6</b> is a different "
              "silicon revision: it is rated from <b>3.3 V</b>, its data threshold dropped to 0.55-0.6 of the supply (about 1.9 V at "
              "3.3 V, which a 3.3 V pin clears easily), and the manufacturer's change notice says a 3.3 V supply gives the same light "
              "output as 5 V while using about 30% less power. So on the V6 there is <b>no level shifter, no 5 V rail and no extra "
              "part to buy</b> - it runs off the board's own 3.3 V. Buy the wrong revision and you are back to needing both. Waveshare "
              "sell V6 sticks; a generic 'NeoPixel stick' often is not, and the listing usually does not say, so ask or buy one that "
              "states the revision.", BODY),
    Paragraph("<b>3. Waveshare ship from China.</b> If you want it this week, check whether Amazon has it from a US seller, even at a few "
              "dollars more.", BODY),

    Paragraph("Why the spare board", H2),
    Paragraph("You will be soldering to a board with no replacement on hand. If one dies the project stops cold until another ships. It is "
              "the single highest-value $25 on the list. If the budget has to give somewhere, the 3D glasses go first, then the spare "
              "board - in that order.", BODY),
]
doc.build(story)
print("wrote %s  (selected total $%.2f)" % (OUT, total))
