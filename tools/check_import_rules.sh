#!/bin/sh
# The console has no free colour. Art must be the five guide greys, or the exact colours of one palette.
# This checks that Apollo says so at import time instead of letting it through.
set -e
APOLLO="$1"
DIR="$(dirname "$0")/../tests/art"
"$APOLLO" --check-art "$DIR/clean_greys.png" "$DIR/palette6.png" "$DIR/off_palette.png"
