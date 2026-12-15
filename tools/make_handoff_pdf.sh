#!/bin/sh
# Builds handoff/HANDOFF.pdf — the four handoff documents as one printable pack.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/handoff"
{ cat START_HERE.md; echo; echo; cat GOVERNANCE.md; echo; echo;
  cat WORKING_STANDARDS.md; echo; echo; cat STATE_OF_PLAY.md; } > .pack.tmp.md
pandoc .pack.tmp.md -f gfm -t html5 -s --metadata title="" \
       --css ../docs/manual.css -o .pack.tmp.html
xvfb-run -a wkhtmltopdf --page-size A4 \
            --margin-top 14mm --margin-bottom 16mm --margin-left 12mm --margin-right 12mm \
            --enable-local-file-access --log-level warn \
            .pack.tmp.html HANDOFF.pdf
rm -f .pack.tmp.md .pack.tmp.html
echo "wrote handoff/HANDOFF.pdf ($(du -h HANDOFF.pdf | cut -f1))"
