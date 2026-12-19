#!/bin/sh
# Builds the soundfont Moon Studio starts a new project with, from the archived full VCSL bank.
#
# The bank left the console but not the project: the console carries three instruments for its own
# menus, and this is what a game composes with until it brings its own.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$ROOT/data/soundfonts/default.mbsf}"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
cp "$ROOT/data/soundbank/archive/bank-full-48-instruments.txt" "$WORK/bank.txt"
ln -s "$ROOT/data/soundbank/samples" "$WORK/samples"
# The instrument list a game developer picks from is this soundfont's, not the console's three.
python3 "$ROOT/tools/make_soundbank.py" build "$WORK" --blob "$OUT" --md "$ROOT/docs/INSTRUMENTS.md" "$@"
