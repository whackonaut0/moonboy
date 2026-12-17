#!/bin/sh
# Builds handoff/HANDOFF.pdf — the four handoff documents as one printable pack.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT/handoff"
{ cat START_HERE.md; echo; echo; cat GOVERNANCE.md; echo; echo;
  cat WORKING_STANDARDS.md; echo; echo; cat STATE_OF_PLAY.md; } > .pack.tmp.md
pandoc .pack.tmp.md -f gfm -t html5 -s --metadata title="" \
       --css ../docs/manual.css -o .pack.tmp.html
# xvfb-run is only needed on Linux: the Windows build of wkhtmltopdf runs without a display.
RUN_XVFB=""
command -v xvfb-run >/dev/null 2>&1 && RUN_XVFB="xvfb-run -a"
$RUN_XVFB wkhtmltopdf --page-size A4 \
            -T 14mm -B 16mm -L 12mm -R 12mm \
            --enable-local-file-access -q \
            .pack.tmp.html HANDOFF.pdf
rm -f .pack.tmp.md .pack.tmp.html
echo "wrote handoff/HANDOFF.pdf ($(du -h HANDOFF.pdf | cut -f1))"
