#!/bin/sh
# Legacy-compat test (Round 27): a project saved before the rename must still open and export.
# This is the only test file that carries the old literals on purpose, because it builds the old file.
# Round 34 Order 1 retired the legacy editor. Part 1 (which ran the legacy executable) is gone;
# part 2 still proves the Moon Studio product opens and exports a pre-rename .apollo project.
set -e
PRODUCT="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT

# The Moon Studio product opens a pre-rename path for its own project format, world sidecar beside it.
cp "$ROOT/sdk/examples/hello/hello.moonstudio" "$T/hello_legacy.apollo"
cp "$ROOT/sdk/examples/hello/hello.moonstudio.world" "$T/hello_legacy.apollo.world"
if ! ( cd "$T" && "$PRODUCT" hello_legacy.apollo --export out > product.log 2>&1 ); then
  echo "FAIL: Moon Studio did not open/export a pre-rename .apollo project" >&2
  sed 's/^/  /' "$T/product.log" >&2
  exit 1
fi
[ -f "$T/out.mbc" ] || { echo "FAIL: product export produced no cart" >&2; exit 1; }
echo "ok   Moon Studio opens and exports a pre-rename .apollo project beside its .apollo.world sidecar"
