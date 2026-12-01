#!/bin/sh
# emu/shell_layout.h is generated from tools/shell_dims.py. This fails if someone edited the header by hand
# or changed the dimensions without regenerating, which is how the shell drifted from the drawing before.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
TMP="$(mktemp -d)"; trap 'rm -rf "$TMP"' EXIT
cp "$ROOT/emu/shell_layout.h" "$TMP/before.h"
python3 "$ROOT/tools/gen_shell.py" >/dev/null
if ! cmp -s "$TMP/before.h" "$ROOT/emu/shell_layout.h"; then
  echo "emu/shell_layout.h is out of date: run tools/gen_shell.py and commit the result" >&2
  diff "$TMP/before.h" "$ROOT/emu/shell_layout.h" >&2 || true
  exit 1
fi
echo "shell_layout.h matches tools/shell_dims.py"
