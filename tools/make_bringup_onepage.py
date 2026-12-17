#!/usr/bin/env python3
"""Builds the one-page bring-up checklist, as Markdown and as a PDF meant to be printed and written on.

The content lives here, once, and both files come out of it, so the printed page and the repo copy
cannot drift. docs/BRINGUP.md stays the long form; this is what goes on the bench.
"""
import os, sys

VERSION = open(os.path.join(os.path.dirname(__file__), '..', 'VERSION')).read().strip()

STOP = [
    ("STOP", "PSRAM reads 0 in the boot report, or diag page 6 says NONE FOUND.",
     "The build is not configured for the 8 MB part. Nothing below this means anything until it is fixed."),
    ("STOP", "Neither 0x1A nor 0x58 answers on the touch bus.",
     "No touch controller. The buttons still work, so the board runs - but do not spend the day testing touch."),
]

STEPS = [
    ("0. BEFORE ANY POWER - fit the front, prepare the card", [
        ("Offer the board up to the printed case front. USB-C, microSD, the edge buttons and the antenna keep-out were positioned against the OLD C6 outline.", "____"),
        ("Measure the board: it should be 73.06 x 50.54 mm. Write what you actually measure.", "____ x ____ mm"),
        ("The 2.8 inch panel and the face are unchanged, so only the edges are in question.", "____"),
        ("FAT32 microSD: copy day-one `carts/` to card root (SLOPE, STORM, hello, examples, COVER SAMPLE); insert before boot.", "____"),
    ]),
    ("1. BUILD AND FLASH", [
        ("ESP-IDF 5.5.4 or 5.5.6.  cd firmware  ->  idf.py set-target esp32s3  ->  idf.py build", "app size ____"),
        ("idf.py -p <PORT> flash monitor      (Ctrl+] leaves the monitor)", "port ____"),
        ("If flashing fails: hold BOOT, press RESET, try again.", "____"),
    ]),
    ("2. BOOT REPORT - the serial lines that matter", [
        ("Moonboy firmware %s           <- must match the build you just flashed" % VERSION, "____"),
        ("touch bus: CST328 at 0x1A (V1) OR CST3530 at 0x58 (V2)   <- circle which", "V1 / V2"),
        ("PSRAM <n> free of <n>, internal <n> free                 <- 0 means STOP", "____ / ____"),
        ("internal SRAM left after the sheet and screen: <n>", "____"),
        ("SD card mounted: <name>   (or: no usable SD card (...))", "____"),
        ("ST7789 ready, landscape 320x240, orientation A", "____"),
        ("I2S -> PCM5101 at 22050 Hz, data out on GPIO47", "____"),
        ("I2C: expect 0x51 (RTC), 0x6B (IMU); NOT 0x20 yet (no expander). Unknown address = most interesting line.", "____"),
    ]),
    ("3. HOME SCREEN AND MENU", [
        ("Launcher: black background, three grey-framed panels (cover or dashed placeholder), light info panel.", "[ ]"),
        ("LEFT/RIGHT moves the selection and selector meter; START or A launches; Y or the gear opens Settings.", "[ ]"),
        ("Text readable and not mirrored; BOOT taps move the selection; BOOT held 0.7 s starts the cart.", "[ ]"),
    ]),
    ("4. DIAG - six pages. X = next, Y = back, START held 3 s = leave", [
        ("1 SCREEN   TOP arrow at the top, amber square top-left, all four border edges visible.", "[ ]"),
        ("           Bars read ORANGE GREEN BLUE WHITE. Orange looking blue = CONFIG_MB_LCD_SWAP_BYTES.", "[ ]"),
        ("           TOP not at the top = CONFIG_MB_LCD_ORIENTATION.", "[ ]"),
        ("2 BUTTONS  Every box lights. X and Y are tested by the page changing.", "[ ]"),
        ("3 TOUCH    Cross exactly under the finger. Far corner must read 319,239.", "[ ]"),
        ("           Mirrored = CONFIG_MB_TOUCH_MIRROR_X / _Y.", "[ ]"),
        ("4 PALETTES All 50 columns present, none black; shades run dark (1) to light (5).", "[ ]"),
        ("5 SOUND    Reads INSTRUMENT 0: Diag Tone and INSTRUMENT 19: NONE.", "[ ]"),
        ("           A = twelve notes at once. Count that it is a cluster, not one note.  B = sweep.", "[ ]"),
        ("6 FACTS    PHOTOGRAPH THIS PAGE. Boot memory, PSRAM, touch and screen facts, no laptop.", "[ ]"),
    ]),
    ("5. DAY-ONE SD CARD", [
        ("DIAGNOSTICS (embedded) then SD carts; SLOPE and STORM are SD samples, not embedded.", "[ ]"),
        ("COVER SAMPLE shows cover art; carts without cover.png show the dashed placeholder; empty slots dark.", "[ ]"),
        ("Games load from SD only; 5 MB max (MB_CART_MAX_BYTES); a bigger cart is refused with a message.", "[ ]"),
    ]),
    ("6. SPEED - the monitor prints a line every 240 frames", [
        ("home screen", "fps ____  core ____ ms  present ____ ms"),
        ("diag", "fps ____  core ____ ms  present ____ ms"),
        ("slope  (most drawing work; from the SD card)", "fps ____  core ____ ms  present ____ ms"),
        ("storm  (12 sample voices; from the SD card)", "fps ____  core ____ ms  present ____ ms"),
        ("Poor frame rate with nothing playing = the Lua heap in PSRAM. Say so; the fallback is decided.", "____"),
    ]),
    ("7. LEAVING A CART", [
        ("START held 3 s closes the cart and returns to the home screen. BOOT held 1.5 s stands in.", "[ ]"),
        ("Another cart can be started afterwards.", "[ ]"),
    ]),
]

SEND_BACK = "Send back: serial log from reset, this page with notes, photo of diag page 6 FACTS."

PREAMBLE = ("Nothing here has been run on a real board. Expected output comes from reading the firmware, so "
            "where reality differs, that difference is the result. Write it down.")


def markdown():
    out = ["# Moonboy bring-up: one page (v%s)" % VERSION, "",
           PREAMBLE, "",
           "Date: ____________   Board: Waveshare ESP32-S3-Touch-LCD-2.8 (SKU 27690)   Revision: V1 / V2", "",
           "## Stop conditions - decide these before you are tired", "",
           "| | What you see | What to do |", "|---|---|---|"]
    for kind, saw, do in STOP:
        out.append("| **%s** | %s | %s |" % (kind, saw, do))
    for title, rows in STEPS:
        out += ["", "## %s" % title, "", "| Step | Result |", "|---|---|"]
        for text, blank in rows:
            out.append("| %s | %s |" % (text.replace('|', '\\|'), blank))
    out += ["", "---", "", SEND_BACK, "",
            "The long form, with every optional check, is `docs/BRINGUP.md`. "
            "What is already settled and what the fallbacks are: `docs/DECISIONS_LEDGER.md`."]
    return "\n".join(out) + "\n"


def pdf(path):
    from reportlab.lib.pagesizes import A4
    from reportlab.lib.units import mm
    from reportlab.pdfgen import canvas

    W, H = A4
    c = canvas.Canvas(path, pagesize=A4)
    L, R = 12 * mm, W - 12 * mm
    FS, LEAD = 9.0, 10.8          # body size and line step for the step rows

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
    y = para("Date: ____________     Board: Waveshare ESP32-S3-Touch-LCD-2.8 (SKU 27690)     "
             "Revision:  V1 (CST328)  /  V2 (CST3530)", "Helvetica", 9.0, y)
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
        c.setFont("Helvetica-Bold", 10.4)
        c.drawString(L, y, title.upper())
        c.setLineWidth(0.5)
        c.line(L, y - 2.8, R, y - 2.8)
        y -= 12
        for text, blank in rows:
            ind = (len(text) - len(text.lstrip())) * 2.6
            lines = wrap(text.strip(), "Helvetica", FS, R - L - RESW - 6 - ind)
            c.setFont("Helvetica-Oblique", FS - 0.2)
            c.drawRightString(R - 2, y, blank)
            c.setFont("Helvetica", FS)
            for ln in lines:
                c.drawString(L + 3 + ind, y, ln); y -= LEAD
        y -= 5

    c.setLineWidth(0.5)
    c.line(L, y + 3, R, y + 3)
    y -= 5
    y = para(SEND_BACK, "Helvetica-Bold", 8.8, y)
    y = para("Long form with every optional check: docs/BRINGUP.md.    What is settled and what the "
             "fallbacks are: docs/DECISIONS_LEDGER.md.", "Helvetica", 8.0, y)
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
    if "--check" in sys.argv:
        on_disk = open(md).read() if os.path.exists(md) else ""
        if on_disk != markdown():
            sys.exit("docs/BRINGUP_ONE_PAGE.md is not what tools/make_bringup_onepage.py produces.\n"
                     "Edit the script, not the page, then run it to regenerate both files.")
        print("one-page bring-up checklist matches its generator")
        raise SystemExit(0)
    open(md, 'w').write(markdown())
    out_pdf = os.path.join(root, 'docs', 'BRINGUP_ONE_PAGE.pdf')
    left = pdf(out_pdf)
    print("wrote %s and %s (%.0f pt of margin left at the foot)" % (md, out_pdf, left))
