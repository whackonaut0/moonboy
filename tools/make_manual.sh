#!/bin/sh
# Builds docs/MANUAL.pdf from docs/MANUAL.md. The Markdown is the source; the PDF is generated, so
# edit the Markdown and run this - never the other way round.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/docs"
pandoc MANUAL.md -f gfm -t html5 -s --metadata title="" \
       --css manual.css -o .manual.tmp.html
# This wkhtmltopdf is built against an unpatched Qt: no headers, footers or outline, and it needs
# an X server. xvfb-run supplies the display; the page furniture is left to the CSS.
xvfb-run -a wkhtmltopdf --page-size A4 \
            --margin-top 14mm --margin-bottom 16mm --margin-left 12mm --margin-right 12mm \
            --enable-local-file-access --log-level warn \
            .manual.tmp.html MANUAL.pdf
rm -f .manual.tmp.html
echo "wrote docs/MANUAL.pdf ($(du -h MANUAL.pdf | cut -f1))"
