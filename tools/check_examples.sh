#!/bin/sh
# Runs every SDK example and sample cart headless for 200 frames, flat and in 3D, and fails if any of them ends in the error state.
# Usage: tools/check_examples.sh path/to/moonboy-emu
set -e
EMU="${1:?usage: check_examples.sh path/to/moonboy-emu}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SAVE="$(mktemp -d)"
fail=0
for d in "$ROOT"/sdk/examples/* "$ROOT"/sdk/carts/* "$ROOT"/sdk/template; do
  for mode in "" "--3d"; do
    if SDL_AUDIODRIVER=dummy "$EMU" --headless --frames 200 $mode --save-dir "$SAVE" "$d" >/tmp/check_examples.out 2>&1; then
      echo "ok    $(basename "$d") $mode"
    else
      echo "FAIL  $(basename "$d") $mode"; cat /tmp/check_examples.out; fail=1
    fi
  done
done
rm -rf "$SAVE"
exit $fail
