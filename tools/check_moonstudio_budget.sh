#!/bin/sh
# Moon Studio's tile budget decides whether a tileset can be exported at all, so it gets a test with known answers.
# A sheet whose 8x8 blocks repeat must cost only its distinct blocks; one where every block differs must not.
set -e
MOONSTUDIO="$1"
TMP="$(mktemp -d)"; trap 'rm -rf "$TMP"' EXIT
python3 - "$TMP" << 'PY'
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
PY
fail=0
check() {
  # moonstudio exits non-zero when a sheet is over budget, which is one of the things under test here, so the
  # exit code must not be allowed to kill the script.
  out=$("$MOONSTUDIO" "$2" --headless || true)
  out=$(printf '%s' "$out" | tr -d '\015')   # a Windows binary ends its lines with CRLF
  got=$(echo "$out" | sed 's/.*tiles=\([0-9]*\).*/\1/')
  if [ "$got" != "$3" ]; then echo "FAIL $1: expected $3 tiles, got $got ($out)" >&2; fail=1
  else echo "ok   $1: $got tiles"; fi
}
check "100 metatiles sharing a 45-block pool" "$TMP/shared.png" 45
check "every block distinct"                  "$TMP/unique.png" 400
check "a wholly transparent sheet"            "$TMP/empty.png"  0
if "$MOONSTUDIO" "$TMP/unique.png" --headless >/dev/null 2>&1; then
  echo "FAIL: an over-budget sheet must exit non-zero" >&2; fail=1
else
  echo "ok   over-budget sheets exit non-zero"
fi
if ! "$MOONSTUDIO" "$TMP/shared.png" --headless >/dev/null 2>&1; then
  echo "FAIL: a sheet inside budget must exit zero" >&2; fail=1
else
  echo "ok   sheets inside budget exit zero"
fi
exit $fail
