#!/bin/sh
# The VERSION file and MB_VERSION_STR must agree.
#
# MB_VERSION_STR is what a person reads: the firmware's boot line, the launcher's top bar, and
# sys.version() inside a cart. MB_VERSION is what the build reports to --version. They are separate
# because the ESP-IDF firmware build does not go through the root CMakeLists and so never sees
# MB_VERSION. Separate is fine; silently different is not - it was 0.3.0 against 0.21.0 when this
# check was written, so the console had been announcing the wrong version for eighteen releases.
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
want="$(tr -d ' \t\r\n' < "$ROOT/VERSION")"
got="$(sed -n 's/^#define MB_VERSION_STR  *"\(.*\)".*/\1/p' "$ROOT/core/mb_config.h")"
[ -n "$got" ] || { echo "MB_VERSION_STR not found in core/mb_config.h" >&2; exit 1; }
if [ "$want" != "$got" ]; then
  echo "VERSION says $want but core/mb_config.h says MB_VERSION_STR is $got." >&2
  echo "The device would show $got. Set them both to the same thing." >&2
  exit 1
fi
echo "version $want matches in VERSION and mb_config.h"
