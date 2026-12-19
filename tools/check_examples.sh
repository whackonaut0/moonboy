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
exit $fail
