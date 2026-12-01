#!/bin/sh
# Pack the sample carts and the home screen that are built into the firmware image (firmware/main/carts/*.mbc).
# Usage: tools/pack_firmware_carts.sh path/to/moonboy-emu
set -e
EMU="${1:?usage: pack_firmware_carts.sh path/to/moonboy-emu}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$ROOT/firmware/main/carts"
for c in slope storm diag; do
  "$EMU" --pack "$ROOT/firmware/main/carts/$c.mbc" "$ROOT/sdk/carts/$c"
done
"$ROOT/tools/pack_system.sh" "$EMU"          # the home screen is embedded in the firmware too
ls -l "$ROOT/firmware/main/carts"
