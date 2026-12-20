#!/bin/sh
# Fails when system/ has changed but the embedded copies were not regenerated (run tools/pack_system.sh).
# Usage: tools/check_system_cart.sh path/to/moonboy-emu
set -e
EMU="${1:?usage: check_system_cart.sh path/to/moonboy-emu}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/tools/_winpath.sh"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
"$EMU" --pack "$T/system.mbc" "$ROOT/system" >/dev/null
python3 "$ROOT/tools/mbc_to_header.py" "$T/system.mbc" "$T/system_cart.h"
cmp -s "$T/system.mbc" "$ROOT/firmware/main/carts/system.mbc" || { echo "firmware/main/carts/system.mbc is out of date: run tools/pack_system.sh"; exit 1; }
cmp -s "$T/system_cart.h" "$ROOT/emu/system_cart.h" || { echo "emu/system_cart.h is out of date: run tools/pack_system.sh"; exit 1; }
# The home screen LED indicator must address all eight LEDs (0..7), clearing 1..7 and lighting
# only LED 0. Run a test copy of the real system cart with a test-only instrumentation prelude.
LED="$T/system_led"; mkdir -p "$LED" "$T/nocarts"
cp "$ROOT/system"/* "$LED"/
cat > "$T/led_prelude.lua" <<'LUA'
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
cat "$T/led_prelude.lua" "$ROOT/system/main.lua" > "$LED/main.lua"
out="$("$EMU" --home --system-dir "$LED" --carts-dir "$T/nocarts" --headless --frames 5 2>&1 || true)"
printf '%s\n' "$out" | tr -d '\r' > "$T/led_sys.txt"
python3 -I - "$(winpath "$T/led_sys.txt")" <<'PY'
import sys, re
text = open(sys.argv[1]).read()
masks = [int(x) for x in re.findall(r'\[cart\] LEDMASK (\d+)', text)]
addrs = [int(x) for x in re.findall(r'\[cart\] LEDADDR (\d+)', text)]
if not masks or not addrs:
    sys.exit("FAIL: home screen LED indicator did not run; output: %s" % text)
union = 0
for m in masks: union |= m
if max(addrs) != 0xFF:
    sys.exit("FAIL: home screen LED indicator addressed LEDs in mask 0x%02X, expected all eight (0xFF)" % max(addrs))
if union != 1:
    sys.exit("FAIL: home screen LED indicator lit mask 0x%02X, expected only LED 0 (0x01)" % union)
print("home screen LED indicator: all eight LEDs addressed, only LED 0 lit")
PY
echo "embedded home screen matches system/"
