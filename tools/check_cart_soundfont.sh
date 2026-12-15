#!/bin/sh
# A cart brings its own instruments, and the proof is that one plays which the console has never
# heard of.
#
# The console carries three instruments - Concert Harp, Marimba, Vibraphone - because that is what
# its own menus need. Everything else a game plays, the game carries. This builds two carts that are
# identical apart from the soundfont, plays both, and checks that the one with it makes a sound and
# the one without it is refused rather than going quietly silent. Silence is the dangerous outcome:
# it looks like working software right up until somebody ships.
set -e
EMU="$1"; FONT="$2"
[ -n "$EMU" ] && [ -n "$FONT" ] || { echo "usage: check_cart_soundfont.sh path/to/moonboy-emu path/to/default.mbsf" >&2; exit 2; }
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/tools/_winpath.sh"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT

# Instrument 15 is a Bass Recorder in the default soundfont, and nothing at all in the console.
for which in with without; do
  mkdir -p "$T/$which"
  printf 'title: FONT %s\nid: font%s\n' "$which" "$which" > "$T/$which/meta.txt"
  printf 'function _init() inote(15, 60, 60, 15) end\nfunction _draw() end\n' > "$T/$which/main.lua"
done
cp "$FONT" "$T/with/bank.mbsf"

"$EMU" --pack "$(winpath "$T/with.mbc")" "$(winpath "$T/with")" >/dev/null
winpath_report
"$EMU" "$(winpath "$T/with.mbc")" --headless --frames 60 --wav "$(winpath "$T/with.wav")" >"$T/emu.log" 2>&1 || true
if [ ! -f "$T/with.wav" ]; then
  echo "FAIL: the emulator did not write $T/with.wav" >&2
  echo "      asked it for: $(winpath "$T/with.wav")" >&2
  echo "      emulator said:" >&2; sed 's/^/        /' "$T/emu.log" >&2
  ls -la "$T" >&2
  exit 1
fi
peak=$(python3 -c "
import wave, struct
w = wave.open('$(winpath "$T/with.wav")'); d = w.readframes(w.getnframes())
v = struct.unpack('<%dh' % (len(d)//2), d)
print(max(abs(x) for x in v))")
[ "$peak" -gt 500 ] || { echo "FAIL: a cart carrying its own soundfont played nothing (peak $peak)" >&2; exit 1; }
echo "ok   a cart played instrument 15, which the console does not have (peak $peak)"

"$EMU" --pack "$(winpath "$T/without.mbc")" "$(winpath "$T/without")" >/dev/null
if "$EMU" "$(winpath "$T/without.mbc")" --headless --frames 10 >"$T/out.txt" 2>&1; then
  echo "FAIL: the same cart without its soundfont ran anyway" >&2; exit 1
fi
grep -q "inote" "$T/out.txt" || { echo "FAIL: it was refused, but not with a message naming the call" >&2; sed 's/^/  /' "$T/out.txt" >&2; exit 1; }
echo "ok   without the soundfont the same cart is refused, and says which call asked for what"
