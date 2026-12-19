#!/bin/sh
# The DIAGNOSTICS cart is what you look at on hardware day, so it is the one cart that must not be
# quietly broken. This runs it the way a person would and checks what a person would check.
#
# Three things, each of which has actually gone wrong in this repo before:
#   1. Every page draws without the cart falling over. A Lua error on page 5 is invisible until the
#      day somebody is holding a soldering iron and pressing X.
#   2. The twelve-voice test really sounds twelve voices. Checked by looking for all twelve pitches
#      in the output, not by checking that a noise came out: one stuck voice still makes a noise.
#   3. The cart's committed bank.mbsf is still what tools/make_diag_soundfont.sh produces, so the
#      soundfont and the script that makes it cannot drift apart.
set -e
EMU="$1"
[ -n "$EMU" ] || { echo "usage: check_diag_cart.sh path/to/moonboy-emu" >&2; exit 2; }
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/tools/_winpath.sh"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT

CART="$ROOT/sdk/carts/diag"

# 3. The soundfont has not drifted from its generator.
sh "$ROOT/tools/make_diag_soundfont.sh" "$T/regen.mbsf" >/dev/null
if ! cmp -s "$T/regen.mbsf" "$CART/bank.mbsf"; then
  echo "FAIL: sdk/carts/diag/bank.mbsf is not what tools/make_diag_soundfont.sh produces." >&2
  echo "      Run that script to regenerate it, or find out who edited it by hand." >&2
  exit 1
fi

"$EMU" --pack "$(winpath "$T/diag.mbc")" "$(winpath "$CART")" >/dev/null

# 1. Walk all six pages with X, then back round with Y, and insist the cart is still running.
#    Six X presses wraps to page 1 again, which also proves the wrap does not go out of range.
seq_in="6-7:X;12-13:X;18-19:X;24-25:X;30-31:X;36-37:X;42-43:Y;48-49:Y"
out="$("$EMU" "$(winpath "$T/diag.mbc")" --headless --frames 90 --input "$seq_in" 2>&1 || true)"
echo "$out" | grep -q "state=running" || { echo "FAIL: diag did not survive a walk through its pages:" >&2; echo "$out" >&2; exit 1; }

# 1b. hwinfo().battery_mv follows --battery (the same input sys.battery() uses), and the diag
#     FACTS page draws a battery row: BATTERY <n> mV, or NOT PRESENT when the reading is 0.
BT="$T/battcart"; mkdir -p "$BT"
printf 'function _update()\n  print("bt=" .. hwinfo().battery_mv)\nend\n' > "$BT/main.lua"
out="$("$EMU" "$(winpath "$BT")" --headless --frames 2 --battery 3710 2>&1 || true)"
echo "$out" | grep -q "bt=3710" || { echo "FAIL: hwinfo().battery_mv did not follow --battery 3710:" >&2; echo "$out" >&2; exit 1; }
out="$("$EMU" "$(winpath "$BT")" --headless --frames 2 --battery 0 2>&1 || true)"
echo "$out" | grep -q "bt=0" || { echo "FAIL: hwinfo().battery_mv was not 0 for --battery 0:" >&2; echo "$out" >&2; exit 1; }
# The FACTS page is the sixth page: five X presses from the start.
"$EMU" "$(winpath "$T/diag.mbc")" --headless --frames 60 --battery 3710 --png-scale 1 \
    --input "6-7:X;12-13:X;18-19:X;24-25:X;30-31:X" --png "$(winpath "$T/facts_bat.png")" >/dev/null 2>&1
"$EMU" "$(winpath "$T/diag.mbc")" --headless --frames 60 --battery 0 --png-scale 1 \
    --input "6-7:X;12-13:X;18-19:X;24-25:X;30-31:X" --png "$(winpath "$T/facts_none.png")" >/dev/null 2>&1
python3 -I - "$(winpath "$T/facts_bat.png")" "$(winpath "$T/facts_none.png")" <<'PY'
import sys
from PIL import Image
a = Image.open(sys.argv[1]).convert('RGB')
b = Image.open(sys.argv[2]).convert('RGB')
if a.size != (320, 240):
    sys.exit("FAIL: FACTS screenshot is %s, expected 320x240" % (a.size,))
# The battery row is the fact row at y=166, label at x=14 and value at x=150. Check the value
# column itself has ink in both cases, so a value drawn in the background shade cannot pass.
box = (150, 165, 310, 178)
ra, rb = a.crop(box), b.crop(box)
if len(set(ra.getdata())) < 2:
    sys.exit("FAIL: no battery value drawn on the FACTS page with --battery 3710")
if len(set(rb.getdata())) < 2:
    sys.exit("FAIL: no battery value drawn on the FACTS page with --battery 0")
if ra.tobytes() == rb.tobytes():
    sys.exit("FAIL: the FACTS battery value did not change between 3710 mV and 0")
print("diag FACTS battery row: shown for 3710 mV, different for 0")
PY

# 2. Twelve voices. Page 5 is four X presses away; A is the twelve-note chord.
"$EMU" "$(winpath "$T/diag.mbc")" --headless --frames 120 \
    --input "6-7:X;12-13:X;18-19:X;24-25:X;40-41:A" --wav "$(winpath "$T/chord.wav")" >/dev/null 2>&1
# And with no key pressed at all it must be silent, or "a noise came out" proves nothing.
"$EMU" "$(winpath "$T/diag.mbc")" --headless --frames 120 \
    --input "6-7:X;12-13:X;18-19:X;24-25:X" --wav "$(winpath "$T/quiet.wav")" >/dev/null 2>&1

python3 -I - "$(winpath "$T/chord.wav")" "$(winpath "$T/quiet.wav")" <<'PY'
import math, struct, sys, wave

def samples(path):
    w = wave.open(path, 'rb'); d = w.readframes(w.getnframes()); w.close()
    return struct.unpack("<%dh" % (len(d) // 2), d)

quiet = samples(sys.argv[2])
if max(abs(x) for x in quiet) != 0:
    sys.exit("FAIL: diag made a sound with no button pressed")

v = samples(sys.argv[1])
peak = max(abs(x) for x in v)
if peak < 2000:
    sys.exit("FAIL: the twelve-note chord was silent or nearly so (peak %d)" % peak)
if peak > 32000:
    sys.exit("FAIL: the twelve-note chord clips (peak %d) - lower the per-note volume" % peak)

# The chord starts at frame 41 of 60 fps. Take a long window inside it: the twelve notes are one
# semitone apart, so telling them apart needs frequency resolution more than it needs loudness.
N = 16384
start = int(41 / 60 * 22050) + 200
win = v[start:start + N]
if len(win) < N:
    sys.exit("FAIL: not enough audio to look at")

# Goertzel rather than an FFT, so this needs nothing outside the standard library.
def power(buf, freq, rate=22050):
    k = 2.0 * math.cos(2.0 * math.pi * freq / rate)
    s1 = s2 = 0.0
    for x in buf:
        s0 = x + k * s1 - s2
        s2, s1 = s1, s0
    return s1 * s1 + s2 * s2 - k * s1 * s2

# The cart plays twelve adjacent semitones. Adjacent on purpose: spread over octaves, one note's
# second harmonic sits exactly where another note should be, and a voice that never sounded is
# covered for by its neighbour. This check was written with a spread chord first and passed happily
# with a voice removed, which is the whole reason the cart plays a cluster now.
notes = [48 + i for i in range(12)]
want  = [440.0 * 2 ** ((m - 69) / 12.0) for m in notes]
pw    = [power(win, f) for f in want]

# Each note is judged against the other eleven rather than against a silent part of the spectrum:
# if all twelve sounded they are comparable, and one that did not is far below the rest.
mid = sorted(pw)[len(pw) // 2]
missing = [m for m, q in zip(notes, pw) if q < mid / 6.0]
if missing:
    sys.exit("FAIL: these notes of the twelve-voice chord did not sound: %s\n"
             "      One voice can mask a missing one to the ear; this is why it is measured."
             % ", ".join("MIDI %d" % m for m in missing))
print("diag cart: 6 pages walked, 12 of 12 voices sounding, soundfont matches its generator")
PY
