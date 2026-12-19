#!/bin/sh
# The editor's whole claim is that it produces a cart you can play. This exports a project, packs it and
# runs it, and fails if the cart errors, runs out of memory, or does not reach a running state.
#
# It exists because the first version of the engine built a Lua table per map cell -- sixteen thousand of
# them -- and overran the console's 192 KB before the game started. Reasoning about it did not catch that;
# running it did.
set -e
# resolved before the cd below, so the test works whether it was given a relative path or not
abspath() { case "$1" in /*|[A-Za-z]:*) printf '%s' "$1";; *) printf '%s/%s' "$(pwd)" "$1";; esac; }
MOONSTUDIO="$(abspath "$1")"; EMU="$(abspath "$2")"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TMP="$(mktemp -d)"; trap 'rm -rf "$TMP"' EXIT

python3 - "$TMP" << 'PY'
import sys, random
from PIL import Image
d = sys.argv[1]; G = [0, 0x40, 0x80, 0xBF, 0xFF]
random.seed(3)
tiles = [[0]*64,
         [G[4]]*64,
         [G[1] if (i//8+i%8) % 2 else G[2] for i in range(64)],
         [G[3] if random.random() < 0.4 else G[2] for i in range(64)],
         [G[2] if (i//8) % 2 else G[3] for i in range(64)]]
im = Image.new('RGBA', (128, 128), (0, 0, 0, 0)); px = im.load()
for idx, t in enumerate(tiles):
    sx, sy = (idx % 16) * 8, (idx // 16) * 8
    for y in range(8):
        for x in range(8):
            v = t[y*8+x]
            px[sx+x, sy+y] = (0, 0, 0, 0) if idx == 0 else (v, v, v, 255)
im.save(d + '/tiles.png')
PY
# The sheet path goes INSIDE the project file, and a path inside a file is just text: msys2 rewrites
# POSIX paths in a native program's arguments, but it cannot rewrite one it never sees. A native
# Windows build therefore could not open /tmp/.../tiles.png and refused the export with "Open some
# artwork first." A bare name, with the work done from inside that directory, needs no rewriting
# anywhere.
awk '/^sheet\|/ { print "sheet|tiles.png"; next } { print }' "$ROOT/tests/room.moonstudio" > "$TMP/room.moonstudio"
cd "$TMP"

# set -e would otherwise end the script here with no message at all, which is how this test came to
# fail on Windows while printing nothing whatsoever.
if ! "$MOONSTUDIO" room.moonstudio --export cart > exp.txt 2>&1; then
  echo "FAIL: the export did not finish" >&2
  sed 's/^/  /' exp.txt >&2
  exit 1
fi
for want in main.lua data.lua sheet.png meta.txt sfx.txt; do
  [ -f cart/$want ] || { echo "FAIL: the export has no $want" >&2; exit 1; }
done
echo "ok   exported a cart with all five files"

"$EMU" --pack room.mbc cart >/dev/null
echo "ok   packed"

out=$("$EMU" room.mbc --headless --frames 120 --save-dir sv 2>&1 || true)

out=$(printf '%s' "$out" | tr -d '\015')   # a Windows binary ends its lines with CRLF
echo "$out" | grep -q "state=running" || { echo "FAIL: the cart did not run: $out" >&2; exit 1; }
echo "ok   ran 120 frames"

mem=$(echo "$out" | sed -n 's/.*lua_mem=\([0-9]*\)B.*/\1/p')
[ -n "$mem" ] && [ "$mem" -lt 196608 ] ||
  { echo "FAIL: used ${mem}B of Lua memory, past the console's 192 KB" >&2; exit 1; }
echo "ok   used ${mem}B of the 196608B the console allows"
