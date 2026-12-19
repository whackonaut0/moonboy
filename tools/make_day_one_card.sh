#!/bin/sh
# Build the day-one SD card layout: a FAT32 card root with a `carts/` folder holding the
# sample carts for hardware day. The launcher and DIAGNOSTICS are built into the firmware and
# are not copied here. Usage: tools/make_day_one_card.sh [outdir]
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
EMU="${MB_EMU:-$ROOT/build/emu/moonboy-emu.exe}"
[ -x "$EMU" ] || EMU="$ROOT/build/emu/moonboy-emu"
[ -x "$EMU" ] || EMU="$ROOT/build-linux/emu/moonboy-emu"
MOONSTUDIO="${MB_MOONSTUDIO:-$ROOT/build/moonstudio/Moon Studio.exe}"
[ -x "$MOONSTUDIO" ] || MOONSTUDIO="$ROOT/build/moonstudio/moon-studio"
[ -x "$MOONSTUDIO" ] || MOONSTUDIO="$ROOT/build-linux/moonstudio/moon-studio"
[ -x "$EMU" ] || { echo "build moonboy-emu first" >&2; exit 1; }
[ -x "$MOONSTUDIO" ] || { echo "build moonstudio first (needed to export hello)" >&2; exit 1; }
. "$ROOT/tools/_winpath.sh"

OUT="${1:-$ROOT/build/day_one_card}"
mkdir -p "$OUT/carts"
TMP="$(mktemp -d)"; trap 'rm -rf "$TMP"' EXIT

pack() {  # pack <source dir> <name>
    "$EMU" --pack "$(winpath "$OUT/carts/$2.mbc")" "$(winpath "$1")" >/dev/null
}

# MOON SLOPE and STORM are SDK sample carts; they load from the SD card only.
pack "$ROOT/sdk/carts/slope" slope
pack "$ROOT/sdk/carts/storm" storm

# The hello example is a project, so export it with Moon Studio.
( cd "$TMP" && "$MOONSTUDIO" "$(winpath "$ROOT/sdk/examples/hello/hello.moonstudio")" --export "$(winpath "$TMP/hello")" >/dev/null 2>&1 )
[ -f "$TMP/hello.mbc" ] || { echo "hello export produced no cart" >&2; exit 1; }
cp "$TMP/hello.mbc" "$OUT/carts/hello.mbc"

# Small teaching examples, plus the cover-art sample for the launcher carousel.
pack "$ROOT/sdk/examples/dots" dots
pack "$ROOT/sdk/examples/tiles" tiles
pack "$ROOT/sdk/examples/coroutine" coroutine
pack "$ROOT/sdk/examples/cover" cover

cat > "$OUT/README.txt" <<'EOF'
Moonboy day-one SD card
========================
Format a microSD card FAT32 and copy the `carts` folder to the card root.
The firmware looks for `/sdcard/carts/*.mbc`. The launcher and DIAGNOSTICS are built into
the firmware; every game below loads from this card only.
Games are limited to the 5 MB cart ceiling (MB_CART_MAX_BYTES).
EOF
ls -l "$OUT/carts"
echo "wrote $OUT (copy its carts/ folder to the SD card root)"
