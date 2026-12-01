#!/bin/sh
# Pack the Moonboy home-screen cart (system/) and regenerate the files that embed it:
#   firmware/main/carts/system.mbc   (flashed into the console)
#   emu/system_cart.h                (compiled into the emulator, all platforms)
# Usage: tools/pack_system.sh path/to/moonboy-emu
set -e
EMU="${1:?usage: pack_system.sh path/to/moonboy-emu}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$ROOT/firmware/main/carts"
"$EMU" --pack "$ROOT/firmware/main/carts/system.mbc" "$ROOT/system"
python3 "$ROOT/tools/mbc_to_header.py" "$ROOT/firmware/main/carts/system.mbc" "$ROOT/emu/system_cart.h"
echo "system cart: $(wc -c < "$ROOT/firmware/main/carts/system.mbc") bytes"
