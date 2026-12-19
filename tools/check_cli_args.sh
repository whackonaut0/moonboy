#!/bin/sh
# Hostile command-line arguments must not take Moon Studio down.
#
# --tab 999 and --tab -3 used to index past the tab arrays and segfault before the first frame was
# drawn (they are test flags, but a test flag that crashes is a test flag nobody can use, and a typo
# on the command line must not be a crash). --frames -1 with --shot never reached its quit test.
# Runs under SDL's dummy video driver, so it needs no display.
set -e
MOONSTUDIO="${1:?usage: check_cli_args.sh path/to/moonstudio}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/tools/_winpath.sh"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
export SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy
SHOT="$(winpath "$T/shot.bmp")"

check() {
  desc="$1"; shift
  set +e
  "$MOONSTUDIO" "$@" > "$T/out.log" 2>&1
  rc=$?
  set -e
  if [ "$rc" -ne 0 ]; then
    echo "FAIL: $desc exited $rc" >&2
    sed 's/^/  /' "$T/out.log" >&2
    exit 1
  fi
  echo "ok   $desc"
}

check_reject() {
  desc="$1"; want="$2"; shift 2
  set +e
  "$MOONSTUDIO" "$@" > "$T/out.log" 2>&1
  rc=$?
  set -e
  if [ "$rc" -eq 0 ]; then
    echo "FAIL: $desc exited 0, wanted a refusal" >&2
    sed 's/^/  /' "$T/out.log" >&2
    exit 1
  fi
  if ! grep -q -- "$want" "$T/out.log"; then
    echo "FAIL: $desc did not name $want" >&2
    sed 's/^/  /' "$T/out.log" >&2
    exit 1
  fi
  echo "ok   $desc"
}

check "--tab 999"                --tab 999 --frames 1 --shot "$SHOT"
check "--tab -3"                 --tab -3 --frames 1 --shot "$SHOT"
check "--tab 999 --skin 9999"    --tab 999 --skin 9999 --frames 1 --shot "$SHOT"
check "--skin -99"               --skin -99 --frames 1 --shot "$SHOT"
check "--frames -5 with --shot"  --frames -5 --shot "$SHOT"
check_reject "--tab with no value" "--tab" --frames 1 --shot "$SHOT" --tab
check_reject "unknown --flag"      "--frobnicate" --frobnicate --frames 1 --shot "$SHOT"

echo "moonstudio cli args: out-of-range tab, skin and frame values stay inside the editor; bad flags are refused"
