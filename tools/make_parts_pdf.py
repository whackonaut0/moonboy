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

DATE = "22 December 2026"
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'docs', 'Moonboy_prototype_parts.pdf')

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
    ("3.7 V 1000 mAh lithium battery, <b>MX1.25 2-pin</b>", 1, 1, 8.99, "Bench power, fitted last.", "Amazon",
     "Loose on the bench, no case this round. Header J1 is MX1.25 2-pin (schematic footprint PH1.25 2P): pin 1 BAT +, pin 2 GND. "
     "<b>Check the plug and polarity against the board before plugging it in</b> (docs/BUILD.md section 6). Charges from USB-C (onboard, hardware only)."),
    ("MCP23017 I/O expander board", 1, 1, 5.99, "Runs the nine buttons.", "Waveshare",
     "VDD 3V3, GND, SDA GPIO11, SCL GPIO10, A0/A1/A2 to GND (address 0x20), RESET to 3V3. Shared bus also carries the IMU (0x6B) and RTC (0x51); "
     "touch is on its own bus. Internal pull-ups, no external resistors; buttons active-low to GND."),
    ("Tactile buttons, 6 mm, pack of ~50", 1, 1, 8.00, "D-pad, A, B, X, Y, START (nine buttons).", "Amazon",
     "Nine are needed: Up/Down/Left/Right, A, B, X, Y, START (no SELECT). Buy a pack; you will break some."),
    ("WS2812B <b>ECO</b> strip, 5 V, 60 LEDs/m", 1, 1, 5.95, "8-LED segment (~13.3 cm).", "Amazon / BTF-Lighting",
     "5 V only. Cut the 8-LED prototype segment at a marked pad. Needs the SN74AHCT125N level shifter below (3.3 V logic does not meet "
     "the WS2812B 3.5 V VIH at 5 V). Not a 3.3 V stick (docs/BUILD.md sections 1 and 4)."),
    ("<b>SN74AHCT125N</b> quad bus buffer, DIP-14", 1, 1, 2.50, "Shifts 3.3 V LED data to 5 V.", "Mouser / Digi-Key / Adafruit",
     "Pairs with the 14-pin DIP socket below. Pin 14 to the same 5 V rail as the strip, pin 7 common GND (docs/BUILD.md section 4)."),
    ("14-pin DIP socket", 1, 1, 1.00, "Holds the SN74AHCT125N.", "Anywhere",
     "Lets you fit the shifter without soldering the IC directly."),
    ("<b>MT3608</b> 5 V boost module (rated >= 1 A at 5 V)", 1, 1, 4.00, "5 V for the strip and shifter on battery.", "Amazon",
     "External; the board has no 5 V boost. Battery -> boost IN, boost OUT 5 V -> strip 5 V and SN74AHCT125N pin 14. "
     "<b>Set the output to 5.0 V with a multimeter BEFORE connecting the strip.</b> Never feed boost IN from USB VBus."),
    ("0.1 uF ceramic capacitor (100 nF)", 1, 1, 0.50, "Decouples SN74AHCT125N VCC pin 14 to GND.", "Anywhere",
     "Place close to pin 14."),
    ("100-1000 uF electrolytic capacitor (>= 6.3 V)", 1, 1, 1.50, "Bulk capacitor across strip 5 V and GND.", "Anywhere",
     "Place close to the strip for LED current spikes (docs/BUILD.md section 4)."),
    ("330-470 ohm resistor", 1, 1, 0.25, "Series resistor on strip DIN data line.", "Anywhere",
     "Between SN74AHCT125N pin 3 (1Y) and strip DIN (docs/BUILD.md section 4)."),
    ("MicroSD card, 8-32 GB, FAT32", 1, 1, 8.00, "Holds the carts.", "Anywhere",
     "FAT32; carts load from the SD card only. Optional for board checks."),
    ("Perfboard or DIP-14 breakout and hookup wire", 1, 1, 10.00, "Mounts the shifter, resistor, capacitors and expander.", "Amazon",
     "22-24 AWG for power/battery, 26-30 AWG thin wire for strip and expander."),
    ("MX1.25 2-pin pigtail/connector pair", 1, 1, 2.00, "Battery plug for header J1.", "Amazon",
     "Check pin 1 = BAT +, pin 2 = GND."),
    ("Heat-shrink tubing, Kapton tape, isopropyl alcohol + swabs", 1, 1, 4.00, "Insulate joints, hold wiring, clean flux.", "Amazon", ""),
    ("SH1.0 12-pin cable (supplied with the board; spare if lost)", 0, 1, 0.00, "J8 break-out.", "Supplied",
     "The 12-pin interface is SH1.0-12P, not loose pin headers. Gives VBus, GND, 3V3, GPIO18 and SDA/SCL."),
    ("Soldering iron", 0, 1, 25.00, "Strip pads, DIP socket, header and expander joints.", "Amazon",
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
    Paragraph("The shell is not part of this round", H2),
    Paragraph("This prototype is a bench build with no case (docs/BUILD.md). The shell files in hardware/ are not part of the "
              "bench prototype build in this round; no case or enclosure work is done here.", BODY),

    Paragraph("What the board alone proves, before you wire anything", H2),
    Paragraph("Almost every open question in the project is answered by the first board, with nothing soldered: whether 60 fps holds on "
              "real hardware (on paper the screen transfer eats about 15 ms of a 16.7 ms frame, and I cannot tell you from here whether "
              "it makes it); whether the screen is the right way up and whether red and blue come out swapped; how the 50 palettes look on a real IPS panel; touch; whether Lua running out of PSRAM is fast enough; the home screen and the "
              "credits starfield; the instrument bank through a real speaker; loading carts off the SD card; battery life. The BOOT "
              "button on the board stands in for A, so you can get through the menus before a single button is wired. "
              "<b>docs/BRINGUP.md</b> is the checklist for that first power-on. Print it and write on it.", BODY),

    Paragraph("Three things to check before ordering", H2),
    Paragraph("<b>1. Do you have a soldering iron?</b> The LED strip pads, the DIP socket and the expander all need wires soldered.", BODY),
    Paragraph("<b>2. The strip is 5 V and needs a level shifter.</b> This build uses a WS2812B ECO 5 V strip, an SN74AHCT125N "
              "level shifter (DIP-14, 0.1 uF decoupling, 330-470 ohm series resistor) and a 100-1000 uF bulk capacitor. "
              "WS2812B data input VIH is 0.7 x VDD (3.5 V at 5 V), so a 3.3 V GPIO is below it; the SN74AHCT125N supplies the 5 V push. "
              "On battery the strip runs from an external MT3608-type 5 V boost set to 5.0 V with a multimeter BEFORE the strip is connected. "
              "Never connect strip 5 V to J8 pin 2 VBus and to the boost output at the same time, and never feed the boost input from VBus. "
              "See docs/BUILD.md section 4.", BODY),
    Paragraph("<b>3. Waveshare ship from China.</b> If you want it this week, check whether Amazon has it from a US seller, even at a few "
              "dollars more.", BODY),

    Paragraph("Why the spare board", H2),
    Paragraph("You will be soldering to a board with no replacement on hand. If one dies the project stops cold until another ships. It is "
              "the single highest-value $25 on the list. If the budget has to give somewhere, the spare board goes last.", BODY),
]
doc.build(story)
print("wrote %s  (selected total $%.2f)" % (OUT, total))
