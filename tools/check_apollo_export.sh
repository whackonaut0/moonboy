#!/bin/sh
# The editor's whole claim is that it produces a cart you can play. This exports a project, packs it and
# runs it, and fails if the cart errors, runs out of memory, or does not reach a running state.
#
# It exists because the first version of the engine built a Lua table per map cell -- sixteen thousand of
# them -- and overran the console's 192 KB before the game started. Reasoning about it did not catch that;
# running it did.
set -e
APOLLO="$1"; EMU="$2"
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
awk -v p="$TMP/tiles.png" '/^sheet\|/ { print "sheet|" p; next } { print }' "$ROOT/tests/room.apollo" > "$TMP/room.apollo"

# set -e would otherwise end the script here with no message at all, which is how this test came to
# fail on Windows while printing nothing whatsoever.
if ! "$APOLLO" "$TMP/room.apollo" --export "$TMP/cart" > "$TMP/exp.txt" 2>&1; then
  echo "FAIL: the export did not finish" >&2
  sed 's/^/  /' "$TMP/exp.txt" >&2
  exit 1
fi
for want in main.lua data.lua sheet.png meta.txt sfx.txt; do
  [ -f "$TMP/cart/$want" ] || { echo "FAIL: the export has no $want" >&2; exit 1; }
done
echo "ok   exported a cart with all five files"

"$EMU" --pack "$TMP/room.mbc" "$TMP/cart" >/dev/null
echo "ok   packed"

out=$("$EMU" "$TMP/room.mbc" --headless --frames 120 --save-dir "$TMP/sv" 2>&1 || true)

out=$(printf '%s' "$out" | tr -d '\015')   # a Windows binary ends its lines with CRLF
echo "$out" | grep -q "state=running" || { echo "FAIL: the cart did not run: $out" >&2; exit 1; }
echo "ok   ran 120 frames"

mem=$(echo "$out" | sed -n 's/.*lua_mem=\([0-9]*\)B.*/\1/p')
[ -n "$mem" ] && [ "$mem" -lt 196608 ] ||
  { echo "FAIL: used ${mem}B of Lua memory, past the console's 192 KB" >&2; exit 1; }
echo "ok   used ${mem}B of the 196608B the console allows"
