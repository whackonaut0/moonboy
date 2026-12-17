#!/bin/sh
# Builds docs/MANUAL.pdf from docs/MANUAL.md. The Markdown is the source; the PDF is generated, so
# edit the Markdown and run this - never the other way round.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/docs"
# The cover is in the Markdown so GitHub shows it, but the PDF gets it as a true full-bleed page
# merged on at the end - so the inline copy is dropped here rather than printed twice.
grep -v '^!\[\](manual/cover.png)$' MANUAL.md > .body.tmp.md
pandoc .body.tmp.md -f gfm -t html5 -s --metadata title="" \
       --css manual.css -o .manual.tmp.html
# This wkhtmltopdf is built against an unpatched Qt: no headers, footers or outline, and it needs
# an X server. xvfb-run supplies the display; the page furniture is left to the CSS.
# xvfb-run is only needed on Linux: the Windows build of wkhtmltopdf runs without a display.
RUN_XVFB=""
command -v xvfb-run >/dev/null 2>&1 && RUN_XVFB="xvfb-run -a"
# -T/-B/-L/-R and -q are understood by both the Qt4 build and the newer MSYS2 build; the long
# --margin-* and --log-level spellings are not.
$RUN_XVFB wkhtmltopdf --page-size A4 \
            -T 14mm -B 16mm -L 12mm -R 12mm \
            --enable-local-file-access -q \
            .manual.tmp.html MANUAL.pdf

# Cover: the image laid edge to edge on A4. The body is rendered to a temporary file, then the
# cover page is merged in front with a standard-library merger, so make_manual.sh does not need
# the pypdf package.
python3 -I - <<'PY'
from reportlab.lib.pagesizes import A4
from reportlab.pdfgen import canvas
W, H = A4
c = canvas.Canvas(".cover.tmp.pdf", pagesize=A4)
c.drawImage("manual/cover.png", 0, 0, width=W, height=H)   # full bleed, no margin
c.showPage(); c.save()
PY
mv MANUAL.pdf .body.tmp.pdf
python3 -I "$ROOT/tools/pdf_cover_merge.py" .cover.tmp.pdf .body.tmp.pdf MANUAL.pdf
rm -f .manual.tmp.html .body.tmp.md .cover.tmp.pdf .body.tmp.pdf
echo "wrote docs/MANUAL.pdf ($(du -h MANUAL.pdf | cut -f1))"
