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

# Moon of the Dead, built from its project the same way the Windows package builds it, so the phone
# and the desktop ship the same games. Without this the APK carried three diagnostics and no game.
MOONSTUDIO=""
for p in "$ROOT/build/moonstudio/moon-studio" "$ROOT/build-linux/moonstudio/moon-studio"; do
  [ -x "$p" ] && MOONSTUDIO="$p" && break
done
# A missing Pillow or a broken export must not cost everyone the APK, so this whole step is allowed
# to fail and only says so.
if [ -n "$MOONSTUDIO" ] && command -v python3 > /dev/null 2>&1; then
  DEMO="$(mktemp -d)"
  if python3 "$ROOT/tools/make_demo.py" "$DEMO" > /dev/null 2>&1 &&
     ( cd "$DEMO" && "$MOONSTUDIO" --export cart moon-of-the-dead.moon > /dev/null 2>&1 ) &&
     [ -f "$DEMO/cart.mbc" ]; then
    cp "$DEMO/cart.mbc" "$ASSETS/moon-of-the-dead.mbc"
    echo "moon-of-the-dead.mbc" >> "$ASSETS/index.txt"
  else
    echo "note: could not build Moon of the Dead, so it is not in this APK (is Pillow installed?)" >&2
  fi
  rm -rf "$DEMO"
else
  echo "note: no Moon Studio build found, so Moon of the Dead is not in this APK" >&2
fi
echo "done: now run  cd android && ./gradlew assembleDebug"
