#!/bin/sh
# Two banks, two checks, because they have two different jobs.
#
#   core/mb_soundbank.c + docs/CONSOLE_SOUNDS.md   the three instruments the console's own menus use
#   data/soundfonts/default.mbsf + INSTRUMENTS.md  the forty-eight a project starts with; the exporter
#                                                trims each cart's bank.mbsf to the instruments its sounds use
#
# Both are generated, and a generated file that has drifted from its source is a lie that reads like
# documentation.
set -e
cd "$(dirname "$0")/.." || exit 1
python3 tools/make_soundbank.py build --check
WORK="$(mktemp -d)"; trap 'rm -rf "$WORK"' EXIT
cp data/soundbank/archive/bank-full-48-instruments.txt "$WORK/bank.txt"
ln -s "$PWD/data/soundbank/samples" "$WORK/samples"
python3 tools/make_soundbank.py build "$WORK" --blob "$WORK/out.mbsf" --md docs/INSTRUMENTS.md --check
cmp -s "$WORK/out.mbsf" data/soundfonts/default.mbsf || {
  echo "data/soundfonts/default.mbsf is out of date: run tools/make_default_soundfont.sh" >&2; exit 1; }
echo "default.mbsf is current"
