#!/usr/bin/env python3
"""Build docs/GUI_CONTACT_SHEET.pdf from the 23 Moon Studio tab screenshots and docs/GUI_INVENTORY.md.

One A4 landscape page per tab group, in tab order, after a title page. Each row gives the tab
number, name, one-line purpose, scaled screenshot (1280x800 aspect kept) and test-coverage line.

The screenshots are read from build/gui-shots/tab_NN.png. If one is missing (or --capture is
given) the script runs the editor headless with `--tab N --frames 1 --shot <bmp>` and converts
the BMP to PNG with PIL. The PNGs stay in build/gui-shots/ and are not committed.

Usage:
    python3 tools/make_gui_contact_sheet.py [--moonstudio PATH] [--capture]
"""
import argparse
import os
import re
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
INVENTORY = ROOT / "docs" / "GUI_INVENTORY.md"
OUT_PDF = ROOT / "docs" / "GUI_CONTACT_SHEET.pdf"
SHOTS = ROOT / "build" / "gui-shots"
VERSION = (ROOT / "VERSION").read_text(encoding="utf-8").strip()

GROUPS = [
    ("WORLD", [0, 1, 2]),
    ("RULES", [3, 4, 5]),
    ("ACTORS", [6, 7, 8]),
    ("THINGS", [9, 10, 11, 12, 13]),
    ("SOUND", [14, 15]),
    ("LOGIC", [16, 17, 22]),
    ("PLAY", [18, 19, 20, 21]),
]


def parse_inventory():
    text = INVENTORY.read_text(encoding="utf-8")
    parts = re.split(r"^### (\d+)\. (.+?) \((\w+)\)\s*$", text, flags=re.M)
    tabs = {}
    for i in range(1, len(parts), 4):
        n = int(parts[i])
        name = parts[i + 1].strip()
        body = parts[i + 3]
        purpose = re.search(r"^\*\*Purpose:\*\* (.+)$", body, re.M)
        cover = re.search(r"^\*\*Test coverage:\*\* (.+)$", body, re.M)
        if not purpose or not cover:
            sys.exit("FAIL: tab %d has no Purpose or Test coverage line in %s" % (n, INVENTORY))
        tabs[n] = {
            "name": name,
            "purpose": clean(purpose.group(1)),
            "coverage": clean(cover.group(1)),
        }
    if sorted(tabs) != list(range(23)):
        sys.exit("FAIL: expected 23 tabs in %s, found %d" % (INVENTORY, len(tabs)))
    return tabs


def clean(text):
    text = text.replace("`", "").replace("**", "")
    repl = {
        "\u2014": "-", "\u2013": "-", "\u2019": "'", "\u2018": "'",
        "\u201c": '"', "\u201d": '"', "\u00d7": "x", "\u2026": "...",
    }
    for a, b in repl.items():
        text = text.replace(a, b)
    return text


def find_editor(explicit):
    if explicit:
        p = Path(explicit)
        if not p.is_file():
            sys.exit("FAIL: editor not found: %s" % explicit)
        return p
    candidates = [
        ROOT / "build-r35" / "moonstudio" / "Moon Studio.exe",
        ROOT / "build" / "moonstudio" / "Moon Studio.exe",
        ROOT / "build-r33" / "moonstudio" / "Moon Studio.exe",
        ROOT / "build-linux" / "moonstudio" / "moon-studio",
        ROOT / "build" / "moonstudio" / "moon-studio",
    ]
    for p in candidates:
        if p.is_file():
            return p
    sys.exit("FAIL: cannot find the Moon Studio executable; pass --moonstudio PATH")


def capture_missing(editor, force=False):
    from PIL import Image
    SHOTS.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env["SDL_VIDEODRIVER"] = "dummy"
    env["SDL_AUDIODRIVER"] = "dummy"
    made = 0
    for n in range(23):
        png = SHOTS / ("tab_%02d.png" % n)
        if png.is_file() and not force:
            continue
        if editor is None:
            sys.exit("FAIL: missing screenshot %s and no editor given" % png)
        bmp = SHOTS / ("tab_%02d.bmp" % n)
        cmd = [str(editor), "--tab", str(n), "--frames", "1", "--shot", str(bmp)]
        res = subprocess.run(cmd, env=env, cwd=str(ROOT), stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if res.returncode != 0 or not bmp.is_file():
            sys.exit("FAIL: capture failed for tab %d (exit %d): %s"
                     % (n, res.returncode, res.stdout.decode("utf-8", "replace").strip()))
        Image.open(bmp).convert("RGB").save(png)
        bmp.unlink()
        made += 1
    return made


def wrap(text, font, size, width, c):
    words = text.split()
    lines = []
    cur = ""
    for w in words:
        trial = (cur + " " + w).strip()
        if c.stringWidth(trial, font, size) <= width or not cur:
            cur = trial
        else:
            lines.append(cur)
            cur = w
    if cur:
        lines.append(cur)
    return lines


def build_pdf(tabs, out_path):
    try:
        from reportlab import rl_config
        rl_config.invariant = 1
        from reportlab.lib.pagesizes import A4, landscape
        from reportlab.pdfgen import canvas
        from reportlab.lib.colors import HexColor, black, white
    except ImportError:
        sys.exit("FAIL: reportlab and Pillow are needed")
    from PIL import Image

    W, H = landscape(A4)
    L = 30.0
    R = W - 30.0
    total_pages = 1 + len(GROUPS)
    date_str = datetime.now(timezone.utc).strftime("%Y-%m-%d (UTC)")
    c = canvas.Canvas(str(out_path), pagesize=(W, H), pageCompression=1)
    c.setTitle("Moon Studio GUI contact sheet")
    c.setAuthor("Moonboy")

    def footer(page_no):
        c.setFillColor(HexColor("#555555"))
        c.setFont("Helvetica", 7.5)
        c.drawString(L, 18, "Moon Studio GUI contact sheet - v%s - %s" % (VERSION, date_str))
        c.drawRightString(R, 18, "Page %d of %d" % (page_no, total_pages))
        c.setFillColor(black)

    # Title page
    c.setFillColor(black)
    c.setFont("Helvetica-Bold", 30)
    c.drawString(L, H - 180, "Moon Studio GUI contact sheet")
    c.setFont("Helvetica", 15)
    c.drawString(L, H - 214, "Version %s" % VERSION)
    c.drawString(L, H - 238, date_str)
    c.setStrokeColor(HexColor("#808080"))
    c.setLineWidth(0.8)
    c.line(L, H - 258, R, H - 258)
    c.setFont("Helvetica-Bold", 14)
    c.drawString(L, H - 286, "for the Director's GUI review \u2014 no GUI code changed")
    c.setFont("Helvetica", 10)
    c.drawString(L, H - 318, "23 tabs in 7 groups. One page per group after this title page.")
    c.drawString(L, H - 335, "Screenshots: 1280 x 800, empty test project. Purposes and test coverage: docs/GUI_INVENTORY.md.")
    footer(1)
    c.showPage()

    page_no = 2
    for group, nums in GROUPS:
        c.setFillColor(black)
        c.setFont("Helvetica-Bold", 17)
        c.drawString(L, H - 34, group)
        names = ", ".join(tabs[n]["name"] for n in nums)
        c.setFont("Helvetica", 9)
        c.setFillColor(HexColor("#444444"))
        c.drawString(L + 4, H - 48, "Tabs: %s" % names)
        c.setFillColor(black)
        c.setStrokeColor(HexColor("#808080"))
        c.setLineWidth(0.8)
        c.line(L, H - 54, R, H - 54)

        top_y = H - 58.0
        avail_h = top_y - 30.0
        row_h = min(avail_h / len(nums), 190.0)
        for idx, n in enumerate(nums):
            t = tabs[n]
            row_top = top_y - idx * row_h
            row_bottom = row_top - row_h
            if idx > 0:
                c.setStrokeColor(HexColor("#c8c8c8"))
                c.setLineWidth(0.4)
                c.line(L, row_top, R, row_top)

            png = SHOTS / ("tab_%02d.png" % n)
            if not png.is_file():
                sys.exit("FAIL: missing screenshot %s (run with --capture)" % png)
            iw, ih = Image.open(png).size
            aspect = iw / float(ih)
            img_h = row_h - 10.0
            img_w = img_h * aspect
            if img_w > 300.0:
                img_w = 300.0
                img_h = img_w / aspect
            x_img = L
            y_img = row_bottom + (row_h - img_h) / 2.0
            c.drawImage(str(png), x_img, y_img, width=img_w, height=img_h)
            c.setStrokeColor(HexColor("#999999"))
            c.setLineWidth(0.4)
            c.rect(x_img, y_img, img_w, img_h, stroke=1, fill=0)

            text_x = x_img + img_w + 12.0
            text_w = R - text_x
            if row_h >= 160:
                fs_title, fs_p, fs_c = 10.5, 7.8, 7.2
            elif row_h >= 120:
                fs_title, fs_p, fs_c = 9.5, 7.2, 6.6
            else:
                fs_title, fs_p, fs_c = 8.5, 6.6, 5.9

            title = "Tab %d  %s" % (n, t["name"])
            purpose = "Purpose: " + t["purpose"]
            coverage = "Test coverage: " + t["coverage"]
            # Shrink the body fonts if the wrapped text would not fit the row height.
            while True:
                plines = wrap(purpose, "Helvetica", fs_p, text_w, c)
                clines = wrap(coverage, "Helvetica", fs_c, text_w, c)
                total_h = fs_title + 4 + len(plines) * fs_p * 1.22 + 3 + len(clines) * fs_c * 1.2
                if total_h <= row_h - 8 or fs_c <= 4.2:
                    break
                fs_p = max(4.5, fs_p - 0.2)
                fs_c = max(4.2, fs_c - 0.2)

            c.setFillColor(black)
            y = row_top - 4 - fs_title
            c.setFont("Helvetica-Bold", fs_title)
            c.drawString(text_x, y, title)
            y -= 4 + fs_p
            c.setFont("Helvetica", fs_p)
            for line in plines:
                c.drawString(text_x, y, line)
                y -= fs_p * 1.22
            y -= 3
            c.setFont("Helvetica", fs_c)
            for line in clines:
                c.drawString(text_x, y, line)
                y -= fs_c * 1.2

        footer(page_no)
        c.showPage()
        page_no += 1

    c.save()
    return total_pages


def main():
    ap = argparse.ArgumentParser(description="Build docs/GUI_CONTACT_SHEET.pdf")
    ap.add_argument("--moonstudio", help="path to the Moon Studio executable")
    ap.add_argument("--capture", action="store_true", help="recapture all 23 tab screenshots headless")
    ap.add_argument("--out", default=str(OUT_PDF), help="output PDF path")
    args = ap.parse_args()

    tabs = parse_inventory()
    need_capture = args.capture or any(not (SHOTS / ("tab_%02d.png" % n)).is_file() for n in range(23))
    editor = find_editor(args.moonstudio) if need_capture else None
    if need_capture:
        made = capture_missing(editor, force=args.capture)
        print("captured %d screenshot(s) into %s" % (made, SHOTS))
    out = Path(args.out)
    pages = build_pdf(tabs, out)
    print("wrote %s (%d pages, %d bytes)" % (out, pages, out.stat().st_size))


if __name__ == "__main__":
    main()
