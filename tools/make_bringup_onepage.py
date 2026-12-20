#!/usr/bin/env python3
"""Builds the one-page bring-up checklist, as Markdown and as a PDF meant to be printed and written on.

The content lives here, once, and both files come out of it, so the printed page and the repo copy
cannot drift. docs/BRINGUP.md stays the long form; this is what goes on the bench.
"""
import os, sys

VERSION = open(os.path.join(os.path.dirname(__file__), '..', 'VERSION')).read().strip()


def ascii_only(text, name):
    """Fail loudly if `text` contains any non-ASCII character.

    A Windows Python wrote a section sign as cp1252 byte 0xA7 in Round 31, and Linux CI read the
    file as UTF-8 and failed. The generated page must stay plain ASCII so every platform reads the
    same bytes. The error names the file and the exact line, column and code point.
    """
    for lineno, line in enumerate(text.splitlines(True), 1):
        for col, ch in enumerate(line, 1):
            if ord(ch) > 127:
                sys.exit("FAIL: non-ASCII character U+%04X at %s line %d, column %d.\n"
                         "      The generated page must be plain ASCII so Linux reads the same bytes; "
                         "replace it with an ASCII equivalent." % (ord(ch), name, lineno, col))
    return text


def check_ascii_bytes(raw, name):
    """Check committed bytes before decoding: a cp1252 byte fails with its line and column."""
    for pos, b in enumerate(raw):
        if b > 127:
            line = raw.count(b'\n', 0, pos) + 1
            col = pos - (raw.rfind(b'\n', 0, pos) + 1) + 1
            sys.exit("FAIL: non-ASCII byte 0x%02X at %s line %d, column %d.\n"
                     "      The checked-in page must be plain ASCII; regenerate it from tools/make_bringup_onepage.py."
                     % (b, name, line, col))
    # A Windows checkout may have CRLF in the working tree; .gitattributes stores LF. Compare text.
    return raw.decode('utf-8').replace('\r\n', '\n')

STOP = [
    ("STOP", "PSRAM reads 0 in the boot report, or diag page 6 says NONE FOUND.",
     "The build is not configured for the 8 MB part. Nothing below this means anything until it is fixed."),
    ("STOP", "Neither 0x1A nor 0x58 answers on the touch bus.",
     "No touch controller. BOOT still works, so the board runs - but do not spend the day testing touch."),
]

STEPS = [
    ("0. BEFORE ANY POWER - measure the board, prepare the card", [
        ("Measure the board: Waveshare lists 73.06 x 50.54 mm. Record what you actually measure (prototype measurement ask).", "____ x ____ mm"),
        ("Fit nothing yet: no LED strip and no button expander for the first run (BOOT = A, hold BOOT = START).", "[ ]"),
        ("FAT32 microSD: copy the day-one `carts/` to the card root; insert before boot (optional for board checks).", "____"),
        ("Battery is fitted LAST. Check cell polarity against J1 (schematic pin 1 = BAT +, pin 2 = GND).", "____"),
        ("Kit ticked off (docs/BUILD.md section 1): 8-LED strip, boost, MCP23017, SN74AHCT125N, tools.", "[ ]"),
    ]),
    ("1. BUILD AND FLASH", [
        ("ESP-IDF 5.5.x.  cd firmware  ->  idf.py set-target esp32s3  ->  idf.py build", "app size ____"),
        ("idf.py -p <PORT> flash monitor   (USB-C is native USB; no CH343P on SKU 27690)", "port ____"),
        ("If flashing fails: hold BOOT, press RESET, try again.", "____"),
    ]),
    ("2. BOOT REPORT - the serial lines that matter", [
        ("Moonboy firmware %s           <- must match the build you just flashed" % VERSION, "____"),
        ("touch bus: CST328 at 0x1A (V1) OR CST3530 at 0x58 (V2)   <- circle which", "V1 / V2"),
        ("PSRAM <n> free of <n>, internal <n> free                 <- 0 means STOP", "____ / ____"),
        ("SD card mounted: <name>   (or: no usable SD card (...))", "____"),
        ("ST7789 ready, landscape 320x240, orientation A", "____"),
        ("I2S -> PCM5101 at <rate> Hz, data out on GPIO47", "____"),
        ("I2C: expect 0x51 (RTC), 0x6B (IMU), 0x7E (wiki), and 0x20 with the expander. Unknown = most interesting line.", "____"),
        ("battery <n> mV (multimeter ____ mV); battery power hold on / off", "____ mV"),
    ]),
    ("3. DIAG - six pages. X = next, Y = back, START held 3 s = leave", [
        ("1 SCREEN   TOP arrow at top, amber square top-left; bars ORANGE GREEN BLUE WHITE. Orange looks blue = CONFIG_MB_LCD_SWAP_BYTES; TOP not at top = CONFIG_MB_LCD_ORIENTATION.", "[ ]"),
        ("2 BUTTONS  Every box lights (only BOOT works until the 0x20 expander is fitted); X and Y change the page.", "[ ]"),
        ("3 TOUCH    Cross exactly under the finger; far corner reads 319,239. Mirrored = CONFIG_MB_TOUCH_MIRROR_X / _Y.", "[ ]"),
        ("4 PALETTES All 50 columns present, none black; shades run dark (1) to light (5).", "[ ]"),
        ("5 SOUND    Reads INSTRUMENT 0: Diag Tone and INSTRUMENT 19: NONE; A = twelve notes at once, B = sweep.", "[ ]"),
        ("6 FACTS    PHOTOGRAPH THIS PAGE. PSRAM, touch and screen facts, and BATTERY <n> mV / NOT PRESENT.", "[ ]"),
    ]),
    ("4. BATTERY AND CHARGING - manual checks, no software task", [
        ("On battery: hold the power key (GPIO6) while starting; after 100 ms the firmware latches power on GPIO7. On USB it boots regardless.", "[ ]"),
        ("Charge check: red LED on while charging, off when full. No charge flag in software. If never on, unplug and check polarity.", "[ ]"),
        ("BATTERY / NOT PRESENT reflects a 0 mV reading only; it does not reliably detect an absent cell with USB connected.", "[ ]"),
    ]),
    ("5. LED STRIP - only after USB boot; 8-LED WS2812B ECO segment (~13.3 cm), 5 V only", [
        ("Set MT3608-type boost output to 5.0 V with a multimeter BEFORE connecting the strip (rated >= 1 A).", "____ V"),
        ("GPIO18 (J8 pin 11) -> SN74AHCT125N (VCC pin 14 = 5 V, GND pin 7) -> 330-470 ohm -> strip DIN.", "[ ]"),
        ("USB: J8 pin 2 VBus 5 V -> strip 5 V + AHCT pin 14. Battery: battery -> boost IN; boost OUT 5 V -> strip 5 V + AHCT pin 14. Common ground.", "[ ]"),
        ("NEVER connect strip 5 V to VBus and boost OUT at the same time. NEVER feed boost IN from VBus.", "[ ]"),
        ("8 LEDs: 0.48 A worst case full white, 0.29 A typical ECO, 0.24 A at cap 128; on a 500 mA USB 2.0 port use cap 128. Firmware drives 8 LEDs (TO VERIFY).", "[ ]"),
    ]),
    ("6. BUTTONS - MCP23017 expander at 0x20 (DECIDED); no direct GPIO buttons", [
        ("MCP23017: VDD 3V3, GND, SDA GPIO11, SCL GPIO10, A0/A1/A2 GND (0x20). Buttons active-low to GND; internal pull-ups (no external resistors).", "[ ]"),
        ("Map (firmware): GPA0-3 Up/Down/Left/Right, GPA4 A, GPA5 B, GPA6 X, GPB0 Y, GPB1 START; no SELECT. No spare GPIO used.", "[ ]"),
    ]),
    ("7. DAY-ONE CARD, SOUND AND SPEED", [
        ("DIAGNOSTICS (embedded) then SD carts; SLOPE and STORM are SD samples, not embedded. Games load from SD only, 5 MB max.", "[ ]"),
        ("Sound on diag 5: A = twelve notes at once, B = sweep; the boot sound plays on the home screen.", "[ ]"),
        ("Monitor line every 240 frames (home / diag / slope / storm): fps ____ core ____ ms present ____ ms", "____"),
        ("START held 3 s closes the cart and returns home; BOOT held 1.5 s stands in until the expander is fitted.", "[ ]"),
    ]),
]

SEND_BACK = "Send back: serial log from reset, this page with notes, photo of diag page 6 FACTS, measured board size."

PREAMBLE = ("Nothing here has been run on a real board. Expected output comes from reading the firmware and the "
            "SKU 27690 wiki/schematic/demo, so where reality differs, that difference is the result. Write it down. "
            "Anything marked [TO VERIFY] is unverified.")


def markdown():
    out = ["# Moonboy bring-up: one page (v%s)" % VERSION, "",
           PREAMBLE, "",
           "Date: ____________   Board: Waveshare ESP32-S3-Touch-LCD-2.8 (SKU 27690, 240 x 320 ST7789)   Touch: V1 CST328 0x1A / V2 CST3530 0x58", "",
           "## Stop conditions - decide these before you are tired", "",
           "| | What you see | What to do |", "|---|---|---|"]
    for kind, saw, do in STOP:
        out.append("| **%s** | %s | %s |" % (kind, saw, do))
    for title, rows in STEPS:
        out += ["", "## %s" % title, "", "| Step | Result |", "|---|---|"]
        for text, blank in rows:
            out.append("| %s | %s |" % (text.replace('|', '\\|'), blank))
    out += ["", "---", "", SEND_BACK, "",
            "Long form: `docs/BRINGUP.md`. Device self-test gate: `docs/SELFTEST_GATE.md`. "
            "Settled facts and fallbacks: `docs/DECISIONS_LEDGER.md`."]
    return "\n".join(out) + "\n"


def pdf(path):
    from reportlab.lib.pagesizes import A4
    from reportlab.lib.units import mm
    from reportlab.pdfgen import canvas

    # Every text drawn in the PDF comes from these strings; refuse non-ASCII before drawing.
    pdf_source = [VERSION, PREAMBLE, SEND_BACK, "MOONBOY BRING-UP - ONE PAGE", "firmware v%s" % VERSION,
                  "STOP CONDITIONS - agreed in advance, so nobody improvises at midnight",
                  "Long form: docs/BRINGUP.md.    Device self-test gate: docs/SELFTEST_GATE.md.    "
                  "Settled facts and fallbacks: docs/DECISIONS_LEDGER.md."]
    pdf_source += [x for t in STOP for x in t]
    pdf_source += [title for title, _ in STEPS] + [x for _, rows in STEPS for row in rows for x in row]
    ascii_only("\n".join(pdf_source), "docs/BRINGUP_ONE_PAGE.pdf source")

    W, H = A4
    c = canvas.Canvas(path, pagesize=A4)
    L, R = 12 * mm, W - 12 * mm
    FS, LEAD = 8.6, 10.0          # body size and line step for the step rows

    def wrap(text, font, size, width):
        """Break text to fit `width`. reportlab draws strings exactly as given and will happily run
        them off the paper, which is how the first draft of this page lost the end of every stop
        condition - the most important lines on it."""
        words, lines, cur = text.split(), [], ""
        for w in words:
            trial = (cur + " " + w).strip()
            if c.stringWidth(trial, font, size) <= width or not cur:
                cur = trial
            else:
                lines.append(cur); cur = w
        if cur:
            lines.append(cur)
        return lines

    def para(text, font, size, y, x=None, width=None, lead=None):
        x = L if x is None else x
        width = (R - x) if width is None else width
        c.setFont(font, size)
        for ln in wrap(text, font, size, width):
            c.drawString(x, y, ln)
            y -= lead or (size + 1.6)
        return y

    y = H - 12 * mm
    c.setFont("Helvetica-Bold", 17)
    c.drawString(L, y, "MOONBOY BRING-UP - ONE PAGE")
    c.setFont("Helvetica", 8.5)
    c.drawRightString(R, y, "firmware v%s" % VERSION)
    y -= 14

    y = para(PREAMBLE, "Helvetica", 8.4, y)
    y -= 2
    y = para("Date: ____________   Board: ESP32-S3-Touch-LCD-2.8 (SKU 27690, 240 x 320 ST7789)   "
             "Touch: V1 CST328 0x1A / V2 CST3530 0x58", "Helvetica", 8.4, y)
    y -= 8

    # Stop conditions, boxed so the eye finds them first. Measured before it is drawn, because the
    # box has to be the height of the text that goes in it and the text wraps.
    SW = R - L - 8
    laid = []
    for kind, saw, do in STOP:
        indent = c.stringWidth(kind + "  ", "Helvetica-Bold", 8.6)
        head = wrap(saw, "Helvetica-Bold", 7.6, SW - indent)
        tail = wrap(do, "Helvetica", 7.4, SW - indent)
        laid.append((kind, head, tail, indent))
    rows_h = 15 + sum((len(h) + len(t)) * 10.2 + 3 for _, h, t, _ in laid)
    c.setLineWidth(1.2)
    c.rect(L, y - rows_h + 6, R - L, rows_h)
    c.setFont("Helvetica-Bold", 10)
    c.drawString(L + 4, y - 4, "STOP CONDITIONS - agreed in advance, so nobody improvises at midnight")
    y -= 17
    for kind, head, tail, indent in laid:
        c.setFont("Helvetica-Bold", 8.6)
        c.drawString(L + 4, y, kind)
        for i, ln in enumerate(head):
            c.setFont("Helvetica-Bold", 8.4)
            c.drawString(L + 4 + indent, y, ln); y -= 10.2
        for ln in tail:
            c.setFont("Helvetica", 8.2)
            c.drawString(L + 4 + indent, y, ln); y -= 10.2
        y -= 3
    y -= 10

    # Each step's result column is reserved, so the left text wraps before it rather than over it.
    RESW = 112
    for title, rows in STEPS:
        c.setFont("Helvetica-Bold", 10.0)
        c.drawString(L, y, title.upper())
        c.setLineWidth(0.5)
        c.line(L, y - 2.8, R, y - 2.8)
        y -= 11
        for text, blank in rows:
            ind = (len(text) - len(text.lstrip())) * 2.6
            lines = wrap(text.strip(), "Helvetica", FS, R - L - RESW - 6 - ind)
            c.setFont("Helvetica-Oblique", FS - 0.2)
            c.drawRightString(R - 2, y, blank)
            c.setFont("Helvetica", FS)
            for ln in lines:
                c.drawString(L + 3 + ind, y, ln); y -= LEAD
        y -= 4

    c.setLineWidth(0.5)
    c.line(L, y + 3, R, y + 3)
    y -= 5
    y = para(SEND_BACK, "Helvetica-Bold", 8.8, y)
    y = para("Long form: docs/BRINGUP.md.    Device self-test gate: docs/SELFTEST_GATE.md.    "
             "Settled facts and fallbacks: docs/DECISIONS_LEDGER.md.", "Helvetica", 8.0, y)
    if y < 8 * mm:
        sys.exit("FAIL: the one-page checklist no longer fits on one page (ran %.0f pt past the margin)"
                 % (8 * mm - y))
    c.showPage()
    c.save()
    return y


if __name__ == "__main__":
    root = os.path.join(os.path.dirname(__file__), '..')
    md = os.path.join(root, 'docs', 'BRINGUP_ONE_PAGE.md')
    # --check: the committed page still matches this script. The PDF carries a timestamp so it
    # cannot be compared byte for byte; the Markdown is deterministic and holds the same content,
    # so checking it is enough to catch an edit made to the page instead of to its source.
    rel_md = 'docs/BRINGUP_ONE_PAGE.md'
    if "--check" in sys.argv:
        raw = open(md, 'rb').read() if os.path.exists(md) else b""
        on_disk = check_ascii_bytes(raw, rel_md)
        generated = ascii_only(markdown(), rel_md + ' (generated source)')
        if on_disk != generated:
            sys.exit("docs/BRINGUP_ONE_PAGE.md is not what tools/make_bringup_onepage.py produces.\n"
                     "Edit the script, not the page, then run it to regenerate both files.")
        print("one-page bring-up checklist matches its generator (ASCII only)")
        raise SystemExit(0)
    content = ascii_only(markdown(), rel_md)
    with open(md, 'w', encoding='utf-8', newline='\n') as f:
        f.write(content)
    out_pdf = os.path.join(root, 'docs', 'BRINGUP_ONE_PAGE.pdf')
    left = pdf(out_pdf)
    print("wrote %s and %s (%.0f pt of margin left at the foot)" % (md, out_pdf, left))
