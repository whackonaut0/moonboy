#!/bin/sh
# Checks that core/mb_soundbank.c and docs/INSTRUMENTS.md are the output of data/soundbank/ (run by ctest).
cd "$(dirname "$0")/.." || exit 1
exec python3 tools/make_soundbank.py build --check
