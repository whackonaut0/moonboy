#!/bin/sh
# The launcher must survive every shape of library without crashing or blank-screening:
# zero games, exactly one, two (the panels beside the hero empty), many (carousel wrap, selector
# meter), a corrupt cart file, and a cart that fails to start when selected.
#
# Headless: the emulator runs the real system cart for a fixed number of frames with scripted
# button presses and must end in state=running (the launcher or the launched game), exit 0, and
# never print an error state. A cart that fails to start must fall back to the launcher.
set -e
EMU="${1:?usage: check_launcher_edges.sh path/to/moonboy-emu [system-dir]}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/tools/_winpath.sh"
SYS="${2:-$ROOT/system}"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
fail=0
mkdir -p "$T/empty" "$T/one" "$T/two" "$T/many" "$T/bad" "$T/mixed"
cp -r "$ROOT/sdk/examples/dots"      "$T/one/dots"
cp -r "$ROOT/sdk/examples/dots"      "$T/two/dots"
cp -r "$ROOT/sdk/examples/cover"     "$T/two/cover"
for d in "$ROOT/sdk/examples/dots" "$ROOT/sdk/examples/tiles" "$ROOT/sdk/examples/coroutine" \
         "$ROOT/sdk/examples/cover" "$ROOT/sdk/carts/slope" "$ROOT/sdk/carts/storm" "$ROOT/sdk/carts/diag"; do
  cp -r "$d" "$T/many/$(basename "$d")"
done
printf 'not a Moonboy cart' > "$T/bad/broken.mbc"
cp -r "$ROOT/sdk/examples/dots" "$T/mixed/dots"
printf 'not a Moonboy cart' > "$T/mixed/broken.mbc"

run_home() {
  name="$1"; carts="$2"; input="$3"; frames="$4"; want="$5"
  mkdir -p "$T/save-$name"
  set +e
  out=$(SDL_AUDIODRIVER=dummy "$EMU" --home --headless --system-dir "$(winpath "$SYS")" \
        --carts-dir "$(winpath "$carts")" --frames "$frames" --input "$input" \
        --save-dir "$(winpath "$T/save-$name")" 2>&1)
  rc=$?
  set -e
  out=$(printf '%s' "$out" | tr -d '\r')
  if [ "$rc" -ne 0 ] || ! printf '%s\n' "$out" | grep -q "state=running"; then
    echo "FAIL: launcher edge '$name' (exit $rc)" >&2
    printf '%s\n' "$out" | sed 's/^/  /' >&2
    fail=1
    return
  fi
  if [ -n "$want" ] && ! printf '%s\n' "$out" | grep -q "$want"; then
    echo "FAIL: launcher edge '$name' did not show: $want" >&2
    printf '%s\n' "$out" | sed 's/^/  /' >&2
    fail=1
    return
  fi
  echo "ok   launcher: $name"
}

# zero: navigating, launching and opening settings all have to do nothing harmful
run_home zero    "$T/empty" "5:RIGHT;10:LEFT;15:A;20:Y;25:DOWN;30:LEFT;35:B;40:START;45:A" 60
# one: hero in the centre panel, both neighbours empty; settings round trip; launch it
run_home one     "$T/one"   "5:RIGHT;10:LEFT;15:Y;20:DOWN;25:LEFT;30:B;35:A" 80
# two: neighbour on one side, empty on the other; wrap both ways; launch
run_home two     "$T/two"   "5:RIGHT;10:RIGHT;15:LEFT;20:LEFT;25:LEFT;30:A" 90
# many: carousel wrap past both ends, settings, launch
run_home many    "$T/many"  "5:RIGHT;10:RIGHT;15:RIGHT;20:LEFT;25:LEFT;30:LEFT;35:LEFT;40:Y;45:DOWN;50:UP;55:B;60:START" 110
# corrupt cart only: selecting it must fail back to the launcher, not blank-screen or crash
run_home corrupt "$T/bad"   "5:A;15:Y;20:B;25:RIGHT;30:A" 70 "cannot start"
# corrupt and valid together: the bad card is refused, the good one after it still launches
run_home mixed   "$T/mixed" "5:A;15:RIGHT;20:A;60:RIGHT" 90 "cannot start"

exit $fail
