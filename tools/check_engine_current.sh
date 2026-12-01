#!/bin/sh
# apollo/engine.c is generated from apollo/engine.lua. This fails if someone edited the C by hand or changed
# the Lua without regenerating, which is how a generated file quietly stops matching its source.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TMP="$(mktemp -d)"; trap 'rm -rf "$TMP"' EXIT
cp "$ROOT/apollo/engine.c" "$TMP/before.c"
python3 "$ROOT/tools/gen_engine.py" >/dev/null
if ! cmp -s "$TMP/before.c" "$ROOT/apollo/engine.c"; then
  echo "apollo/engine.c is out of date: run tools/gen_engine.py and commit the result" >&2
  exit 1
fi
echo "engine.c matches engine.lua"
