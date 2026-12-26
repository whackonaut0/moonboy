#!/bin/sh
# Moon Studio's tile budget decides whether a game can be exported at all, so it gets a test
# with known answers. A sheet whose 8x8 blocks repeat must cost only its distinct blocks; one
# where every block differs must not.
#
# The product exporter counts the blocks the map actually uses, so each sheet is paired with a
# 10 x 10 map that uses every 16 x 16 metatile of the sheet.
set -e
MOONSTUDIO="$1"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
python3 - "$T" << 'PY'
import sys, random
from PIL import Image
d = sys.argv[1]; G = [0, 0x40, 0x80, 0xBF, 0xFF]
random.seed(7)
pool = [[random.choice(G) for _ in range(64)] for _ in range(45)]
im = Image.new('RGBA', (160, 160), (0, 0, 0, 0)); px = im.load()
for my in range(10):
    for mx in range(10):
        mid = my * 10 + mx
        for sy in range(2):
            for sx in range(2):
                b = pool[(mid * 2 + sx + sy * 3) % len(pool)]
                for y in range(8):
                    for x in range(8):
                        v = b[y * 8 + x]
                        px[mx*16+sx*8+x, my*16+sy*8+y] = (v, v, v, 255)
im.save(d + '/shared.png')
im2 = Image.new('RGBA', (160, 160)); p2 = im2.load()
for y in range(160):
    for x in range(160):
        p2[x, y] = (random.choice(G),) * 3 + (255,)
im2.save(d + '/unique.png')
Image.new('RGBA', (64, 64), (0, 0, 0, 0)).save(d + '/empty.png')
rows = "\n".join(",".join("%d:0" % (y * 10 + x + 1) for x in range(10)) for y in range(10))
for name in ("shared", "unique", "empty"):
    open(d + "/" + name + ".moon.world", "w").write(
        "[tileset]\nsheet = 0\n\n[map 0]\nname = All\nsize = 10 10\nlayer 0\n" + rows + "\n")
PY
fail=0
check() {
  name="$1"; sheet="$2"; want="$3"
  out=$("$MOONSTUDIO" --import "$T/$sheet" --export "$T/out_$name" "$T/$name.moon" 2>&1 || true)
  out=$(printf '%s' "$out" | tr -d '\015')
  got=$(printf '%s\n' "$out" | sed -n 's/^\([0-9][0-9]*\) of [0-9][0-9]* tiles used.*/\1/p' | head -1)
  if [ "$got" != "$want" ]; then
    echo "FAIL $name: expected $want tiles, got $got ($out)" >&2; fail=1
  else
    echo "ok   $name: $got tiles"
  fi
}
check "shared" "shared.png" 45
check "unique" "unique.png" 400
check "empty"  "empty.png"  0
exit $fail
