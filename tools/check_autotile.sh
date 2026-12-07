#!/bin/sh
# Autotiles pick their picture from their neighbours. A block of terrain must therefore show nine distinct
# cases -- four corners, four edges and the middle -- and each must name the right neighbours:
#   bit 1 north, 2 east, 4 south, 8 west, set when that neighbour is the same terrain.
set -e
out=$("$1" --autotile-test)
out=$(printf '%s' "$out" | tr -d '\015')   # a Windows binary ends its lines with CRLF
want="  6 14 14 14 14 12
  7 15 15 15 15 13
  7 15 15 15 15 13
  7 15 15 15 15 13
  7 15 15 15 15 13
  3 11 11 11 11  9"
if [ "$out" != "$want" ]; then
  echo "FAIL: autotile variants are wrong." >&2
  echo "got:"; echo "$out"; echo "want:"; echo "$want"
  exit 1
fi
echo "ok   corners 6/12/3/9, edges 14/7/13/11, interior 15"
