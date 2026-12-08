#!/bin/sh
# The editor's whole claim is that it makes a cart you can play. This exports a project, packs it, runs it
# on the console, and fails if the cart errors, overruns the Lua heap, or never reaches a running state.
#
# It also checks the two budgets that are invisible until the hardware says no: the 256-tile sheet and the
# console's 512 x 512 pixel map. A map that is too big must be REFUSED with a message, not quietly cut.
set -e
APOLLO="$1"; EMU="$2"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT

python3 - "$T" << 'PY'
import sys, random
from PIL import Image, ImageDraw
d = sys.argv[1]; G = [0x00,0x40,0x80,0xBF,0xFF]
random.seed(5)
im = Image.new('RGBA', (128, 96), (0,0,0,0)); dr = ImageDraw.Draw(im)
for i in range(48):
    x, y = (i % 8) * 16, (i // 8) * 16
    v = G[i % 5]
    dr.rectangle([x, y, x+15, y+15], fill=(v, v, v, 255))
    for _ in range(10):
        w = G[(i+2) % 5]
        dr.point((random.randrange(x, x+16), random.randrange(y, y+16)), fill=(w, w, w, 255))
im.save(d + '/tiles.png')
sp = Image.new('RGBA', (16*16, 16), (0,0,0,0)); ds = ImageDraw.Draw(sp)
for i in range(16):
    ox = i * 16
    ds.rectangle([ox+5, ox*0+4, ox+10, 12], fill=(G[3],)*3 + (255,))
    ds.rectangle([ox+6, 1, ox+9, 4], fill=(G[4],)*3 + (255,))
sp.save(d + '/hero.png')
PY

# Run it so a crash can be reported as a crash. "Segmentation fault" from a CI log with no stack is
# most of a day's guessing; a backtrace is most of the answer, so take one when a debugger is there.
#
# And when a debugger hides the fault - which happens, because a debugger changes the heap it runs on
# - narrow it by input instead. These four runs differ only in what is imported and whether the demo
# room is painted, so whichever of them crashes says where to look. Each writes to its own folder and
# none of them is allowed to fail the script: this block only reports.
set +e
for probe in "one sheet" "two sheets" "one sheet painted" "two sheets painted"; do
  case $probe in
    "one sheet")          args="--import $T/tiles.png" ;;
    "two sheets")         args="--import $T/tiles.png --import $T/hero.png" ;;
    "one sheet painted")  args="--import $T/tiles.png --paint" ;;
    "two sheets painted") args="--import $T/tiles.png --import $T/hero.png --paint" ;;
  esac
  "$APOLLO" $args --export "$T/probe" "$T/probe.moon" > "$T/probe.txt" 2>&1
  prc=$?
  tiles=$(grep -oE "[0-9]+ of [0-9]+ tiles used" "$T/probe.txt" 2>/dev/null | head -1)
  if [ "$prc" -ne 0 ]; then echo "probe: $probe EXITED $prc   ($tiles)" >&2
  else echo "probe: $probe ok   ($tiles)"; fi
  rm -rf "$T/probe" "$T/probe.mbc"
done
set -e

set +e
"$APOLLO" --import "$T/tiles.png" --import "$T/hero.png" --paint --export "$T/cart" "$T/p.moon" > "$T/report.txt" 2> "$T/err.txt"
rc=$?
set -e
if [ "$rc" -ne 0 ]; then
  echo "FAIL: the export exited $rc" >&2
  [ -s "$T/err.txt" ] && sed 's/^/  /' "$T/err.txt" >&2
  if [ "$rc" -lt 128 ]; then :; elif ! command -v gdb > /dev/null 2>&1; then
    echo "  (no gdb on this machine, so no backtrace)" >&2
  else
    echo "  --- backtrace ---" >&2
    gdb -batch -ex run -ex "bt full" -ex quit --args \
      "$APOLLO" --import "$T/tiles.png" --import "$T/hero.png" --paint --export "$T/cart2" "$T/p.moon" 2>&1 \
      | tail -40 | sed 's/^/  /' >&2 || echo "  (gdb produced nothing)" >&2
  fi
  exit 1
fi
grep -qE "of [0-9]+ tiles used" "$T/report.txt" || { echo "FAIL: the export did not report the tile budget" >&2; exit 1; }
echo "ok   $(head -2 "$T/report.txt" | tail -1)"

for want in main.lua data.lua sheet.png meta.txt sfx.txt music.txt; do
  [ -f "$T/cart/$want" ] || { echo "FAIL: the export has no $want" >&2; exit 1; }
done
echo "ok   exported all six files"

grep -q "^screen: " "$T/cart/meta.txt" || { echo "FAIL: meta.txt does not record the screen" >&2; exit 1; }
grep -qE "^id: [a-z0-9._-]+$" "$T/cart/meta.txt" || { echo "FAIL: meta.txt id is not a legal console id" >&2; exit 1; }
echo "ok   meta.txt records the screen and a legal id"

out=$("$EMU" --pack "$T/g.mbc" "$T/cart" 2>&1)

out=$(printf '%s' "$out" | tr -d '
')   # a Windows binary ends its lines with CRLF
echo "$out" | grep -qi "warning" && { echo "FAIL: the packer warned about our own cart: $out" >&2; exit 1; }
echo "ok   packed with no warnings"

run=$("$EMU" "$T/g.mbc" --headless --frames 120 2>&1 || true)
echo "$run" | grep -q "state=running" || { echo "FAIL: the cart did not run: $run" >&2; exit 1; }
echo "ok   ran 120 frames"

# Three numbers matter and they are not the same number. "live" is what the game is still holding with
# nothing left to collect, which is the ceiling a bigger game runs into. "peak" is the highest the
# allocator was ever asked for, which is what actually fails - and it happens while the cart loads,
# not while it plays. The plain figure includes rubbish the collector has not reached and is the least
# useful of the three, so it is not what this judges.
live=$(echo "$run" | sed -n 's/.*live=\([0-9]*\)B.*/\1/p')
peak=$(echo "$run" | sed -n 's/.*peak=\([0-9]*\)B.*/\1/p')
# The allowance depends on the screen the cart asked for, so take it from the console rather than
# writing a number here that goes stale the moment the budget changes.
cap=$(echo "$run" | sed -n 's/.*limit=\([0-9]*\)B.*/\1/p')
[ -n "$cap" ] || { echo "FAIL: the console did not say what the memory limit is" >&2; exit 1; }
[ -n "$live" ] && [ "$live" -lt "$cap" ] ||
  { echo "FAIL: holding ${live}B of Lua memory, past the ${cap}B this cart is allowed" >&2; exit 1; }
[ -n "$peak" ] && [ "$peak" -lt "$cap" ] ||
  { echo "FAIL: asked for ${peak}B at its highest, past the ${cap}B this cart is allowed" >&2; exit 1; }
echo "ok   holds ${live}B, peaked at ${peak}B, of the ${cap}B this cart is allowed"

# The first thing anyone does is import a tile sheet, paint a map and press export - before they
# have chosen a player sprite, written a line of dialogue or made a single enemy. That cart has to
# run. It did not: an unset sprite left a bare "D." in data.lua, which is a syntax error, so the
# whole cart failed to load and the error pointed at the wrong line.
"$APOLLO" --import "$T/tiles.png" --paint --export "$T/first" "$T/first.moon" > /dev/null 2>&1
[ -f "$T/first/data.lua" ] || { echo "FAIL: a first export produced no data.lua" >&2; exit 1; }
"$EMU" --pack "$T/first.mbc" "$T/first" > /dev/null 2>&1
first=$("$EMU" "$T/first.mbc" --headless --frames 60 2>&1 || true)
echo "$first" | grep -q "state=running" ||
  { echo "FAIL: a project with no player sprite exported a cart that will not run:" >&2
    printf '%s\n' "$first" | sed 's/^/  /' >&2; exit 1; }
echo "ok   a first export, before any sprite is chosen, still runs"

# A project with more different 8 x 8 blocks than the sheet holds must be refused, and must not
# scribble on the way out. intern() deliberately counts 63 tiles past the budget so the message can
# say how far over you are, and those 63 have no square on the sheet image: drawing them anyway
# wrote past the end of that buffer. The address sanitizer catches it on Linux; on Windows that is
# a segfault with no stack.
python3 - "$T" << 'OBPY'
import sys, random
from PIL import Image
d = sys.argv[1]; G = [0x00, 0x40, 0x80, 0xBF, 0xFF]
random.seed(5)
im = Image.new('RGBA', (640, 640), (0, 0, 0, 0)); px = im.load()
for y in range(640):
    for x in range(640):
        px[x, y] = (G[random.randrange(5)],) * 3 + (255,)      # noise: almost no block repeats
im.save(d + '/noise.png')
W = H = 64
rows = "\n".join(",".join("%d:0" % random.randrange(1, 1600) for _ in range(W)) for _ in range(H))
open(d + "/ob.moon.world", "w").write(
    "[tileset]\nsheet = 0\n\n[map 0]\nname = Over\nsize = %d %d\nlayer 0\n%s\n" % (W, H, rows))
OBPY
set +e
obmsg=$("$APOLLO" --import "$T/noise.png" --export "$T/overbudget" "$T/ob.moon" 2>&1)
obrc=$?
set -e
[ $obrc -ne 0 ] || { echo "FAIL: a project past the tile budget was accepted" >&2; exit 1; }
[ $obrc -lt 128 ] || { echo "FAIL: the over-budget export crashed (exit $obrc) instead of refusing" >&2; exit 1; }
printf '%s' "$obmsg" | grep -q "too many" || { echo "FAIL: the over-budget message does not say how far over" >&2; exit 1; }
echo "ok   a project past the tile budget is refused, without crashing"

# a map the console cannot hold must be refused, with a message that says what to do
"$APOLLO" --import "$T/tiles.png" --paint --export "$T/toobig" "$T/big.moon" >/dev/null 2>&1 || true
python3 - "$T" "$ROOT/core/mb_config.h" << 'PY'
import sys, subprocess, os, re
d = sys.argv[1]
hdr = open(sys.argv[2]).read()
SIDE = int(re.search(r"#define\s+MB_MAP_W\s+(\d+)", hdr).group(1)) // 2 + 1
open(d + "/big.moon.world", "w").write(
    # One tile past what fits. The console's map is MB_MAP_W cells of 8 pixels and a 16-pixel editor
    # tile is two of them, so the ceiling is half that in editor tiles. Read it from the header
    # rather than writing a number here: this test used to say 60, and 60 fits now.
    "[tileset]\nsheet = 0\n\n[map 0]\nname = Huge\nsize = %d %d\n" % (SIDE, SIDE) +
    "".join("layer %d\n" % l + "\n".join(",".join("0:0" for _ in range(60)) for _ in range(60)) + "\n"
            for l in range(5)))
PY
set +e
msg=$("$APOLLO" --import "$T/tiles.png" --export "$T/toobig" "$T/big.moon" 2>&1)
rc=$?
set -e
[ $rc -ne 0 ] || { echo "FAIL: a map one tile past the ceiling was accepted; the console cannot hold it" >&2; exit 1; }
echo "$msg" | grep -q "at most" || { echo "FAIL: the refusal does not say what the limit is: $msg" >&2; exit 1; }
echo "ok   an oversized map is refused, and the message says the limit"

# Exporting is not the claim; playing is. This packs what was exported and runs it, with actors of
# every behaviour standing in the room - the exporter's actor loop and the engine's actor code both
# run zero times without them, so the test would pass while neither of them worked.
if [ -n "$EMU" ]; then
  # The cart Apollo itself packed, not one re-packed here: this is the path from the export button to
  # the emulator, which is the whole claim the editor makes.
  [ -f "$T/cart.mbc" ] || { echo "FAIL: the export produced no .mbc to play" >&2; exit 1; }
  out=$("$EMU" "$T/cart.mbc" --headless --frames 300 2>&1 || true)
  out=$(printf '%s' "$out" | tr -d '\015')
  echo "$out" | grep -q "state=running" || { echo "FAIL: the exported cart did not run: $out" >&2; exit 1; }
  # the actors live in the map files now, one map to a file, not in data.lua
  n=$(cat "$T/cart"/map*.lua 2>/dev/null | grep -o "who={[^}]" | wc -l)
  [ "$n" -ge 1 ] || { echo "FAIL: nothing was placed, so the actor path was never exercised" >&2; exit 1; }
  echo "ok   the .mbc Apollo packed plays, with actors on the map"
fi
