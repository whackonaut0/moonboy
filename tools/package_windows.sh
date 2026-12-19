#!/bin/sh
# Build the Windows package: the editor, the console, the sample carts and the docs.
#
# This exists because the zip was being put together by hand each time, and a hand-made package
# forgets things - the first several shipped with no carts/ folder at all, so the emulator booted to
# "NO GAMES FOUND" and the sample games we had written were nowhere.
#
# usage: tools/package_windows.sh /path/to/SDL2.dll [outdir]
set -e
DLL="${1:?usage: package_windows.sh /path/to/SDL2.dll [outdir]}"
OUT="${2:-.}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VER="$(tr -d ' \n' < "$ROOT/VERSION")"
EMU="$ROOT/build-linux/emu/moonboy-emu"          # packs the carts; the Windows one cannot run here
[ -x "$EMU" ] || { echo "build the Linux emulator first: it packs the carts" >&2; exit 1; }
for f in "$ROOT/build-win/moonstudio/Moon Studio.exe" "$ROOT/build-win/emu/moonboy-emu.exe"; do
  [ -f "$f" ] || { echo "missing $f - run tools/build_windows.sh first" >&2; exit 1; }
done

TMP="$(mktemp -d)"; trap 'rm -rf "$TMP"' EXIT
D="$TMP/Moonboy-$VER"
mkdir -p "$D/carts"
cp "$ROOT/build-win/moonstudio/Moon Studio.exe" "$D/Moon Studio.exe"
cp "$ROOT/build-win/emu/moonboy-emu.exe" "$D/moonboy-emu.exe"
cp "$DLL" "$D/"
# The soundfont the editor starts a project with and puts in every cart it exports. The console
# carries three instruments for its own menus; everything a game plays travels with the game, and
# without this file beside Moon Studio there would be nothing to compose with.
[ -f "$ROOT/data/soundfonts/default.mbsf" ] || { echo "no default.mbsf: run tools/make_default_soundfont.sh" >&2; exit 1; }
cp "$ROOT/data/soundfonts/default.mbsf" "$D/"
cp "$ROOT/CHANGELOG.md" "$ROOT/VERSION" "$D/"
for d in INSTRUMENTS LIMITS MOONSTUDIO START_MOON_OF_THE_DEAD; do
  [ -f "$ROOT/docs/$d.md" ] && cp "$ROOT/docs/$d.md" "$D/"
done
[ -f "$ROOT/tools/package_readme.txt" ] && cp "$ROOT/tools/package_readme.txt" "$D/READ-ME-FIRST.txt"

# the sample games, packed, so the emulator has something to show on its home screen
for c in "$ROOT"/sdk/carts/*/; do
  n=$(basename "$c")
  "$EMU" --pack "$D/carts/$n.mbc" "$c" > /dev/null
done
for c in "$ROOT"/sdk/examples/*/; do
  n=$(basename "$c")
  "$EMU" --pack "$D/carts/example-$n.mbc" "$c" > /dev/null
done

# Moon of the Dead, built from its project the same way anyone else would build theirs, so the slice
# in the package is always what the current editor and engine actually produce.
if [ -x "$ROOT/build-linux/moonstudio/moon-studio" ]; then
  DEMO="$TMP/demo"
  python3 "$ROOT/tools/make_demo.py" "$DEMO" > /dev/null
  ( cd "$DEMO" && "$ROOT/build-linux/moonstudio/moon-studio" --export cart moon-of-the-dead.moon > /dev/null )
  [ -f "$DEMO/cart.mbc" ] && cp "$DEMO/cart.mbc" "$D/carts/moon-of-the-dead.mbc"
  mkdir -p "$D/projects"
  cp -r "$DEMO/moon-of-the-dead.moon" "$DEMO/moon-of-the-dead.moon.world" \
        "$DEMO/art" "$DEMO/moon-of-the-dead-art" "$D/projects/" 2>/dev/null || true
fi
n=$(ls "$D/carts" | wc -l)
[ "$n" -ge 3 ] || { echo "only $n carts packed - something is wrong" >&2; exit 1; }

(cd "$TMP" && zip -qr "$OUT/Moonboy-$VER-win.zip" "Moonboy-$VER")
echo "ok   $OUT/Moonboy-$VER-win.zip  ($n carts)"
