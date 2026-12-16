#!/bin/sh
# Pack the diagnostics cart and the home screen that are built into the firmware image
# (firmware/main/carts/diag.mbc and system.mbc). Games are never embedded; the sample games
# (slope, storm) live in sdk/carts and are distributed on the SD card only.
# Usage: tools/pack_firmware_carts.sh path/to/moonboy-emu
set -e
EMU="${1:?usage: pack_firmware_carts.sh path/to/moonboy-emu}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$ROOT/firmware/main/carts"
"$EMU" --pack "$ROOT/firmware/main/carts/diag.mbc" "$ROOT/sdk/carts/diag"
"$ROOT/tools/pack_system.sh" "$EMU"          # the home screen is embedded in the firmware too
ls -l "$ROOT/firmware/main/carts"
