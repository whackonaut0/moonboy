#!/bin/sh
# Fails when system/ has changed but the embedded copies were not regenerated (run tools/pack_system.sh).
# Usage: tools/check_system_cart.sh path/to/moonboy-emu
set -e
EMU="${1:?usage: check_system_cart.sh path/to/moonboy-emu}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
"$EMU" --pack "$T/system.mbc" "$ROOT/system" >/dev/null
python3 "$ROOT/tools/mbc_to_header.py" "$T/system.mbc" "$T/system_cart.h"
cmp -s "$T/system.mbc" "$ROOT/firmware/main/carts/system.mbc" || { echo "firmware/main/carts/system.mbc is out of date: run tools/pack_system.sh"; exit 1; }
cmp -s "$T/system_cart.h" "$ROOT/emu/system_cart.h" || { echo "emu/system_cart.h is out of date: run tools/pack_system.sh"; exit 1; }
echo "embedded home screen matches system/"
