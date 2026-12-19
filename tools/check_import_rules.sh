#!/bin/sh
# The console has no free colour. Art must be the five guide greys, or the exact colours of one palette.
# This checks that Moon Studio says so at import time instead of letting it through.
set -e
MOONSTUDIO="$1"
DIR="$(dirname "$0")/../tests/art"
"$MOONSTUDIO" --check-art "$DIR/clean_greys.png" "$DIR/palette6.png" "$DIR/off_palette.png"
