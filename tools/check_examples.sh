#!/bin/sh
# Runs every SDK example and sample cart headless for 200 frames and fails if any of them ends in
# the error state. With moonstudio given as the second argument it also exports sdk/examples/hello
# and runs the cart that comes out - the whole day-one sample suite: slope, storm, hello, dots,
# tiles, coroutine and cover.
# Usage: tools/check_examples.sh path/to/moonboy-emu [path/to/moonstudio]
set -e
EMU="${1:?usage: check_examples.sh path/to/moonboy-emu [path/to/moonstudio]}"
MOONSTUDIO="${2:-}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/tools/_winpath.sh"
SAVE="$(mktemp -d)"; OUT="$(mktemp)"; T2="$(mktemp -d)"
trap 'rm -rf "$SAVE" "$OUT" "$T2"' EXIT
fail=0
for d in "$ROOT"/sdk/examples/* "$ROOT"/sdk/carts/* "$ROOT"/sdk/template; do
  [ -f "$d/main.lua" ] || continue
  if SDL_AUDIODRIVER=dummy "$EMU" --headless --frames 200 --save-dir "$SAVE" "$d" >"$OUT" 2>&1; then
    echo "ok    $(basename "$d")"
  else
    echo "FAIL  $(basename "$d")"; cat "$OUT"; fail=1
  fi
done
if [ -n "$MOONSTUDIO" ] && [ -f "$ROOT/sdk/examples/hello/hello.moonstudio" ]; then
  run_moonstudio() { if command -v xvfb-run >/dev/null 2>&1; then xvfb-run -a "$@"; else "$@"; fi; }
  if run_moonstudio "$MOONSTUDIO" "$(winpath "$ROOT/sdk/examples/hello/hello.moonstudio")" --export "$(winpath "$T2/hello")" >"$OUT" 2>&1 \
     && [ -f "$T2/hello.mbc" ] \
     && SDL_AUDIODRIVER=dummy "$EMU" --headless --frames 200 --save-dir "$SAVE" "$(winpath "$T2/hello.mbc")" >"$OUT" 2>&1; then
    echo "ok    hello (exported and run)"
  else
    echo "FAIL  hello (exported and run)"; cat "$OUT"; fail=1
  fi
fi
# The slope cart's LED walk must cover all eight LEDs (0..7). Run the real cart source with a
# test-only instrumentation prelude and a driver that calls the cart's own leds() at each
# distance, so gameplay randomness cannot decide whether the check passes.
LED="$T2/slope_led"; mkdir -p "$LED"
cp "$ROOT/sdk/carts/slope"/* "$LED"/
cat > "$T2/led_prelude.lua" <<'LUA'
local _led_on = {}
for _i = 0, 7 do _led_on[_i] = false end
local _led_mask, _led_last, _led_addr, _led_addr_last = 0, -1, 0, -1
local _led_real, _ledall_real = led, ledall
local function _led_bits()
  local m = 0
  for _k = 0, 7 do if _led_on[_k] then m = m | (1 << _k) end end
  return m
end
local function _led_print()
  local m = _led_bits()
  if m ~= _led_last then print("LEDMASK " .. m); _led_last = m end
  if _led_addr ~= _led_addr_last then print("LEDADDR " .. _led_addr); _led_addr_last = _led_addr end
end
led = function(i, r, g, b)
  if i >= 0 and i <= 7 then
    _led_addr = _led_addr | (1 << i)
    _led_on[i] = (r ~= 0 or g ~= 0 or b ~= 0)
    _led_print()
  end
  return _led_real(i, r, g, b)
end
ledall = function(r, g, b)
  _led_addr = 0xff
  local on = (r ~= 0 or g ~= 0 or b ~= 0)
  for _k = 0, 7 do _led_on[_k] = on end
  _led_print()
  return _ledall_real(r, g, b)
end
LUA
cat > "$T2/led_driver.lua" <<'LUA'
-- test-only driver: call the cart's own leds() at each distance as the avalanche closes in
state = "play"; crash = 0
local _test_gaps = {79, 69, 59, 49, 39, 29, 19, 9}
for _n = 1, #_test_gaps do gap = _test_gaps[_n]; leds() end
LUA
cat "$T2/led_prelude.lua" "$ROOT/sdk/carts/slope/main.lua" "$T2/led_driver.lua" > "$LED/main.lua"
if SDL_AUDIODRIVER=dummy "$EMU" --headless --frames 2 --save-dir "$SAVE" "$LED" >"$OUT" 2>&1; then
  tr -d '\r' <"$OUT" | sed -n 's/^\[cart\] LEDMASK \([0-9]*\)$/\1/p' > "$T2/ledmasks.txt"
  if python3 -I - "$(winpath "$T2/ledmasks.txt")" <<'PY'
import sys
masks = [int(x) for x in open(sys.argv[1]).read().split()]
union = 0
for m in masks: union |= m
if union != 0xFF:
    sys.exit("FAIL: slope LED walk lit mask 0x%02X, expected all eight LEDs (0xFF); masks seen %s" % (union, masks))
print("ok    slope LED walk: all eight LEDs (0..7) lit")
PY
  then :; else fail=1; fi
else
  echo "FAIL  slope LED walk run"; cat "$OUT"; fail=1
fi
exit $fail
