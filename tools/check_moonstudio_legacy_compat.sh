#!/bin/sh
# Legacy-compat test (Round 27): a project saved before the rename must still open and export.
# This is the only test file that carries the old literals on purpose, because it builds the old file.
set -e
LEGACY="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
PRODUCT="$(cd "$(dirname "$2")" && pwd)/$(basename "$2")"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT

# 1) The old first-pass editor format: tests/room.moonstudio copied to a pre-rename .apollo path with
#    the pre-rename "apollo|1" header (legacy compat: Round 27). It must load and export a cart.
cp "$ROOT/tests/art/clean_greys.png" "$T/tiles.png"
awk 'NR==1 { print "apollo|1"; next } /^sheet\|/ { print "sheet|tiles.png"; next } { print }' \
    "$ROOT/tests/room.moonstudio" > "$T/legacy.apollo"
if ! ( cd "$T" && "$LEGACY" legacy.apollo --export cart > legacy.log 2>&1 ); then
  echo "FAIL: the legacy editor did not open/export a pre-rename .apollo project" >&2
  sed 's/^/  /' "$T/legacy.log" >&2
  exit 1
fi
for want in main.lua data.lua sheet.png meta.txt sfx.txt; do
  [ -f "$T/cart/$want" ] || { echo "FAIL: legacy export has no $want" >&2; exit 1; }
done
echo "ok   legacy editor opens and exports a pre-rename .apollo project with the old header"

# 2) The Moon Studio product opens the same pre-rename path for its own project format, world sidecar beside it.
cp "$ROOT/sdk/examples/hello/hello.moonstudio" "$T/hello_legacy.apollo"
cp "$ROOT/sdk/examples/hello/hello.moonstudio.world" "$T/hello_legacy.apollo.world"
if ! ( cd "$T" && "$PRODUCT" hello_legacy.apollo --export out > product.log 2>&1 ); then
  echo "FAIL: Moon Studio did not open/export a pre-rename .apollo project" >&2
  sed 's/^/  /' "$T/product.log" >&2
  exit 1
fi
[ -f "$T/out.mbc" ] || { echo "FAIL: product export produced no cart" >&2; exit 1; }
echo "ok   Moon Studio opens and exports a pre-rename .apollo project beside its .apollo.world sidecar"
