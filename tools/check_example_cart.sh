#!/bin/sh
# The hello example must open in Moon Studio, export, and RUN.
#
# "Exports" is not enough on its own. When this example was first written it exported perfectly and
# then died on frame one with "arithmetic on a nil value", because the engine read the walk speed
# without a fallback and a hand-written project does not set every field the way a saved one does.
# Moon Studio writes all 1,300 lines whenever it saves, so nothing in the editor could ever have shown
# this - only a minimal project reaches it. That is what this check is protecting.
set -e
MOONSTUDIO="${1:?usage: check_example_cart.sh path/to/moonstudio path/to/moonboy-emu}"
EMU="${2:?usage: check_example_cart.sh path/to/moonstudio path/to/moonboy-emu}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/tools/_winpath.sh"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT

run_moonstudio() { if command -v xvfb-run >/dev/null 2>&1; then xvfb-run -a "$@"; else "$@"; fi; }

run_moonstudio "$MOONSTUDIO" "$(winpath "$ROOT/sdk/examples/hello/hello.moonstudio")" --export "$(winpath "$T/cart")" >"$T/exp.log" 2>&1 \
  || { echo "FAIL: the hello example did not export:" >&2; cat "$T/exp.log" >&2; exit 1; }
[ -f "$T/cart.mbc" ] || { echo "FAIL: no cart came out of the export" >&2; exit 1; }

out="$("$EMU" "$(winpath "$T/cart.mbc")" --headless --frames 60 --input '20-40:RIGHT' 2>&1 || true)"
echo "$out" | grep -q "state=running" || {
  echo "FAIL: the hello example exported but does not run:" >&2; echo "$out" >&2; exit 1; }

# And with the speed fields deleted, which is what a beginner's first hand-written project looks
# like. A field that is not set must read as zero, never as nil.
sed '/^walk = /d; /^run = /d' "$ROOT/sdk/examples/hello/hello.moonstudio" > "$T/bare.moonstudio"
cp "$ROOT/sdk/examples/hello/hello.moonstudio.world" "$T/bare.moonstudio.world"
run_moonstudio "$MOONSTUDIO" "$(winpath "$T/bare.moonstudio")" --export "$(winpath "$T/bare")" >/dev/null 2>&1
out="$("$EMU" "$(winpath "$T/bare.mbc")" --headless --frames 30 --input '10-25:RIGHT' 2>&1 || true)"
echo "$out" | grep -q "state=running" || {
  echo "FAIL: a project with no walk speed set does not survive. A missing field must read as 0:" >&2
  echo "$out" >&2; exit 1; }

echo "hello example: exports and runs, with and without the speed fields"
