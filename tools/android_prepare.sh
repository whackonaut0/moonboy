#!/bin/sh
# Prepares the Android project: fetches the SDL sources (same version as the bundled Java glue) and packs the
# sample carts into the app's assets. Usage: tools/android_prepare.sh <path to a built moonboy-emu>
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
EMU="${1:-$ROOT/build-linux/emu/moonboy-emu}"
[ -x "$EMU" ] || { echo "give the path to a built moonboy-emu (cmake --build build-linux first)"; exit 1; }
SDL_DIR="$ROOT/android/app/jni/SDL"
if [ ! -d "$SDL_DIR" ]; then
  git clone --depth 1 --branch release-2.30.9 https://github.com/libsdl-org/SDL.git "$SDL_DIR"
fi
ASSETS="$ROOT/android/app/src/main/assets/carts"
mkdir -p "$ASSETS"; rm -f "$ASSETS"/*.mbc "$ASSETS"/index.txt
for d in "$ROOT"/sdk/carts/*/; do
  n="$(basename "$d")"
  "$EMU" --pack "$ASSETS/$n.mbc" "$d"
  echo "$n.mbc" >> "$ASSETS/index.txt"
done
echo "done: now run  cd android && ./gradlew assembleDebug"
