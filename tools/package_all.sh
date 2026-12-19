#!/bin/sh
# Builds the complete Moonboy bundle: both desktop builds, the sample carts, the documents and the
# full source. One zip, so there is a single thing to hand somebody.
#
# What this CANNOT build, and why - stated here and in the bundle's own READ-ME, because a package
# that quietly omits something is worse than one that says what is missing:
#   * the ESP32 firmware .bin  - needs ESP-IDF, which is not installed in this environment
#   * the Android .apk         - needs the Android SDK and network access to Google's servers
# Both are built by CI on every push.
#
# usage: tools/package_all.sh [outdir]
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$ROOT}"
VER="$(tr -d ' \n' < "$ROOT/VERSION")"
EMU="$ROOT/build-linux/emu/moonboy-emu"
[ -x "$EMU" ] || { echo "build the Linux emulator first: it packs the carts" >&2; exit 1; }
[ -f "$ROOT/data/soundfonts/default.mbsf" ] || { echo "no default.mbsf" >&2; exit 1; }

TMP="$(mktemp -d)"; trap 'rm -rf "$TMP"' EXIT
D="$TMP/Moonboy-$VER"
mkdir -p "$D/windows/carts" "$D/linux/carts" "$D/docs" "$D/examples" "$D/source"

# --- the sample carts, packed once and copied to both platforms
mkdir -p "$TMP/carts"
for c in "$ROOT"/sdk/carts/*/; do
  n=$(basename "$c"); "$EMU" --pack "$TMP/carts/$n.mbc" "$c" >/dev/null
done
[ -d "$ROOT/system" ] && "$EMU" --pack "$TMP/carts/system.mbc" "$ROOT/system" >/dev/null 2>&1 || true
# The hello example has to be exported from Moon Studio rather than packed, because it is a project.
if [ -x "$ROOT/build-linux/moonstudio/moon-studio" ]; then
  (command -v xvfb-run >/dev/null 2>&1 && xvfb-run -a "$ROOT/build-linux/moonstudio/moon-studio" \
       "$ROOT/sdk/examples/hello/hello.moonstudio" --export "$TMP/hello" >/dev/null 2>&1) || true
  [ -f "$TMP/hello.mbc" ] && cp "$TMP/hello.mbc" "$TMP/carts/hello.mbc"
fi
cp "$TMP"/carts/*.mbc "$D/windows/carts/" 2>/dev/null || true
cp "$TMP"/carts/*.mbc "$D/linux/carts/"   2>/dev/null || true

# --- Windows
if [ -f "$ROOT/build-win/moonstudio/Moon Studio.exe" ]; then
  cp "$ROOT/build-win/moonstudio/Moon Studio.exe" "$D/windows/Moon Studio.exe"
  cp "$ROOT/build-win/emu/moonboy-emu.exe" "$D/windows/moonboy-emu.exe"
  cp "$ROOT/data/soundfonts/default.mbsf" "$D/windows/"
  for dll in /tmp/sdlwin/SDL2-*/x86_64-w64-mingw32/bin/SDL2.dll; do
    [ -f "$dll" ] && cp "$dll" "$D/windows/"
  done
else
  rmdir "$D/windows/carts" "$D/windows" 2>/dev/null || true
fi

# --- Linux
cp "$ROOT/build-linux/moonstudio/moon-studio"   "$D/linux/moon-studio"
cp "$ROOT/build-linux/emu/moonboy-emu"  "$D/linux/moonboy-emu"
cp "$ROOT/data/soundfonts/default.mbsf" "$D/linux/"
chmod +x "$D/linux/moon-studio" "$D/linux/moonboy-emu"

# --- documents
for f in MANUAL.pdf BRINGUP_ONE_PAGE.pdf API.md LLM_GUIDE.md BUILD.md DECISIONS_LEDGER.md; do
  [ -f "$ROOT/docs/$f" ] && cp "$ROOT/docs/$f" "$D/docs/"
done
[ -f "$ROOT/handoff/HANDOFF.pdf" ] && cp "$ROOT/handoff/HANDOFF.pdf" "$D/docs/"
cp "$ROOT/CHANGELOG.md" "$ROOT/VERSION" "$D/" 2>/dev/null || true

# --- the hello example, as a project to open
cp -r "$ROOT/sdk/examples/hello" "$D/examples/hello"

# --- full source, straight out of git so it is exactly what is committed
(cd "$ROOT" && git archive --format=zip -o "$D/source/moonboy-source-$VER.zip" HEAD)

sed "s/@VER@/$VER/g; s/@DATE@/$(date -u +%Y-%m-%d)/g" "$ROOT/tools/bundle_readme.txt" > "$D/READ-ME-FIRST.txt"

(cd "$TMP" && zip -qr "$OUT/Moonboy-$VER.zip" "Moonboy-$VER")
echo "wrote $OUT/Moonboy-$VER.zip ($(du -h "$OUT/Moonboy-$VER.zip" | cut -f1))"
