#!/bin/sh
# moonstudio/engine2_data.c is generated from moonstudio/engine2.lua, and it is the engine that actually goes
# into a cart. There is an identically-shaped engine.lua/engine.c pair beside it for the older editor,
# and running the wrong generator looks like it worked: it prints a cheerful line and regenerates a
# file nobody ships. This fails if the shipped one is out of date.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TMP="$(mktemp -d)"; trap 'rm -rf "$TMP"' EXIT
cp "$ROOT/moonstudio/engine2_data.c" "$TMP/before.c"
python3 "$ROOT/tools/gen_engine2.py" > /dev/null
if ! cmp -s "$TMP/before.c" "$ROOT/moonstudio/engine2_data.c"; then
  cp "$TMP/before.c" "$ROOT/moonstudio/engine2_data.c"
  echo "moonstudio/engine2_data.c is out of date: run tools/gen_engine2.py and commit the result" >&2
  echo "(note: gen_engine.py is the OTHER one, for the older editor - it is not this file)" >&2
  exit 1
fi
echo "ok   the engine in the cart matches moonstudio/engine2.lua"
