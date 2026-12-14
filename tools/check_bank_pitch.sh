#!/bin/sh
# The bank is only worth anything if a note plays at the note you asked for.
#
# VCSL names octaves inconsistently between instruments, so the builder measures each sample rather than
# trusting its file name. This checks the result on the console itself: play a note, and confirm the
# recording's period really is the one that note asks for, not an octave away.
#
# Only clearly-pitched instruments are listed. Metal bars and bells (vibraphone, glockenspiel) are left
# out on purpose: their partials are so strong that no period test can tell their octaves apart, and a
# test that cannot fail honestly is worse than no test.
set -e
EMU="$1"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
mkdir -p "$T/c"
printf 'title: PITCH\nid: pitchtest\n' > "$T/c/meta.txt"
bad=0
# Trimmed 2026-12-14 with the bank: of the nine pitched instruments this used to check, only the Harp
# and the Marimba are still in the console. The Vibraphone is the third survivor and stays out for the
# reason above - it is a bell.
for spec in 6:60:Harp 19:69:Marimba; do
  inst=${spec%%:*}; rest=${spec#*:}; note=${rest%%:*}; nm=${rest#*:}
  cat > "$T/c/main.lua" << LUA
function _init() inote($inst, $note, 120, 15) end
function _update() end
function _draw() cls(1) end
LUA
  "$EMU" --pack "$T/g.mbc" "$T/c" >/dev/null
  "$EMU" "$T/g.mbc" --headless --frames 80 --wav "$T/p.wav" >/dev/null
  if ! python3 "$(dirname "$0")/pitch_of_wav.py" "$T/p.wav" "$note" "$nm"; then bad=1; fi
done
[ "$bad" = 0 ] || { echo "FAIL: the bank plays at least one instrument at the wrong octave" >&2; exit 1; }
echo "ok   every pitched instrument checked plays at the note it was asked for"
