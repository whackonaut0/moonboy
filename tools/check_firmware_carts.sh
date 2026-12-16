#!/bin/sh
# Fails when a cart in sdk/carts/ has changed but the copy baked into the firmware image was not
# regenerated (run tools/pack_firmware_carts.sh), or when a game cart is embedded in the image.
#
# Worth having because the failure is silent and lands on the worst day. The firmware EMBEDs these
# files, so the board runs whatever was committed, not whatever is in sdk/carts/ now. On 2026-12-14
# all three were found stale: diag by a fortnight, storm by 374 bytes, and slope by 123 KB - and
# STORM is the cart BRINGUP uses to measure the frame rate and the voice count, so the first
# measurement taken off real hardware would have been of a cart nobody had looked at since the board
# changed. Nothing failed; the numbers would simply have been wrong.
#
# Embedded carts are system software only (Director ruling, 2026-12-16). Games - including the
# former embedded samples slope and storm - load from the SD card only.
set -e
EMU="${1:?usage: check_firmware_carts.sh path/to/moonboy-emu}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/tools/_winpath.sh"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
stale=""
for c in diag; do
  "$EMU" --pack "$(winpath "$T/$c.mbc")" "$(winpath "$ROOT/sdk/carts/$c")" >/dev/null
  cmp -s "$T/$c.mbc" "$ROOT/firmware/main/carts/$c.mbc" || stale="$stale $c"
done
if [ -n "$stale" ]; then
  echo "firmware/main/carts is out of date for:$stale" >&2
  echo "The board would be flashed with the old cart. Run: tools/pack_firmware_carts.sh <emu>" >&2
  exit 1
fi
for f in "$ROOT"/firmware/main/carts/*.mbc; do
  base=$(basename "$f")
  case "$base" in
    system.mbc|diag.mbc) ;;
    *) echo "unexpected cart embedded in firmware: $base (games load from the SD card only)" >&2; exit 1 ;;
  esac
done
echo "embedded carts match sdk/carts: diag (and system is separate); no game carts embedded"
