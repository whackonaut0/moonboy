#!/bin/sh
# The Windows build, from Linux, with MinGW-w64.
#
# This exists because the configure line is easy to lose and hard to guess: reconfiguring an
# existing build-win WITHOUT the toolchain file silently turns it back into a native Linux build
# that happily produces binaries with no .exe on them. Always configure from scratch through here.
#
#   apt install mingw-w64
#   SDL2 development libraries for MinGW from https://github.com/libsdl-org/SDL/releases
#     (SDL2-devel-<version>-mingw.tar.gz), unpacked anywhere; pass the directory as $1.
#
# usage: tools/build_windows.sh /path/to/SDL2-2.30.9/x86_64-w64-mingw32
set -e
SDL="${1:?usage: build_windows.sh /path/to/SDL2-<ver>/x86_64-w64-mingw32}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
[ -d "$SDL/include/SDL2" ] || { echo "no SDL2 headers under $SDL" >&2; exit 1; }
rm -rf "$ROOT/build-win"
cmake -S "$ROOT" -B "$ROOT/build-win" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/toolchain-windows-x86_64-mingw.cmake" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$SDL" \
  -DMB_BUILD_TESTS=OFF
cmake --build "$ROOT/build-win" -j"$(nproc)"
for f in moonstudio/Moon Studio.exe emu/moonboy-emu.exe; do
  [ -f "$ROOT/build-win/$f" ] || { echo "FAIL: $f was not built as a Windows binary" >&2; exit 1; }
done
echo "ok   Windows build in build-win/  (Moon Studio: build-win/moonstudio/Moon Studio.exe)"
