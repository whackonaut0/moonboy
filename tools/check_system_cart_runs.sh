#!/bin/sh
# Runs the home screen the way a player does and fails if it ever reports an error.
#
# The home screen is a cart like any other, and packing it proves only that it parses. This walks it through
# every scene with real carts present: splash, the cart list, each Settings row, the credits app and a launch.
# A missing function inside draw_home (the kind of thing a careless edit leaves behind) shows up here and
# nowhere else.
# No set -e: a cart error makes the emulator exit non-zero, and every case should still be reported.
EMU="$1"
SRC="$2"
[ -x "$EMU" ] || { echo "usage: $0 <moonboy-emu> <sdk/carts dir>"; exit 2; }
[ -d "$SRC" ] || { echo "no cart source directory: $SRC"; exit 2; }

# Pack the sample carts into a scratch directory. The home screen must have real carts in the list: the line
# that reads a cart's description is only reached when there is one, which is how this test earns its keep.
CARTS=$(mktemp -d "${TMPDIR:-/tmp}/mbcartsXXXXXX")
trap 'rm -rf "$CARTS"' EXIT
packed=0
for d in "$SRC"/*/; do
    [ -f "$d/main.lua" ] || continue
    name=$(basename "$d")
    if "$EMU" --pack "$CARTS/$name.mbc" "$d" >/dev/null 2>&1; then packed=$((packed + 1)); fi
done
[ "$packed" -gt 0 ] || { echo "packed no carts from $SRC"; exit 2; }
echo "packed $packed cart(s) for the run"
SDL_AUDIODRIVER=dummy; SDL_VIDEODRIVER=dummy; export SDL_AUDIODRIVER SDL_VIDEODRIVER

fails=0
run() {                                   # run <name> <frames> <input> [touch script]
    name="$1"; frames="$2"; input="$3"; touch="$4"
    sv=$(mktemp -d "${TMPDIR:-/tmp}/mbsysXXXXXX")
    if [ -n "$touch" ]; then
        out=$("$EMU" --home --carts-dir "$CARTS" --headless --frames "$frames" --input "$input" --touch "$touch" --save-dir "$sv" 2>&1)
        out=$(printf '%s' "$out" | tr -d '\015')   # a Windows binary ends its lines with CRLF
    else
        out=$("$EMU" --home --carts-dir "$CARTS" --headless --frames "$frames" --input "$input" --save-dir "$sv" 2>&1)
        out=$(printf '%s' "$out" | tr -d '\015')   # a Windows binary ends its lines with CRLF
    fi
    rm -rf "$sv"
    # 3D mode adds a line of its own after the status line, so look through the whole output, not just the last line.
    case "$out" in
        *"state=running"*) echo "ok   $name" ;;
        *) echo "FAIL $name: $(echo "$out" | tr '\n' ' ')"; fails=$((fails + 1)) ;;
    esac
}

# The splash holds until a button, so every case below presses one first.
run "splash, held"                 200 ""
run "splash to home"               260 "20:A"
run "home, cart list scrolling"    320 "20:A;80:DOWN;100:DOWN;140:UP"
run "settings, every row"          520 "20:A;60:START;100:DOWN;130:DOWN;160:DOWN;190:DOWN;220:DOWN;250:DOWN;280:DOWN;310:DOWN;340:UP"
run "settings, changing values"    460 "20:A;60:START;100:RIGHT;120:RIGHT;150:DOWN;180:RIGHT;210:DOWN;240:A;270:DOWN;300:A"
run "theme row, palettes"          560 "20:A;60:START;100:DOWN;130:DOWN;160:DOWN;190:DOWN;230:RIGHT;260:RIGHT;290:RIGHT;320:LEFT"
run "font row, every font"         620 "20:A;60:START;100:DOWN;130:DOWN;160:DOWN;190:DOWN;220:DOWN;260:RIGHT;290:RIGHT;320:RIGHT;350:RIGHT;380:RIGHT;410:RIGHT;440:RIGHT;470:RIGHT;500:RIGHT;530:RIGHT"
run "credits app"                  700 "20:A;60:START;100:DOWN;130:DOWN;160:DOWN;190:DOWN;220:DOWN;250:DOWN;290:A;340:RIGHT;380:RIGHT;420:LEFT;460:B"
run "about row"                    460 "20:A;60:START;100:DOWN;130:DOWN;160:DOWN;190:DOWN;220:DOWN;250:DOWN;280:DOWN;310:A"
run "launching a cart"             340 "20:A;80:A"
run "touch: tapping the list"      300 "20:A" "60-70:80,60;120-130:80,40"
run "touch: settings and back"     420 "20:A;60:START;300:B" "120-130:120,40;200-210:80,70"

# START held for 3 s has to close a running cart and bring the home screen back, splash and all. Checked by
# cart id: the home screen is one cart and the game is another, so the id says which one is running.
home_id=$("$EMU" --home --carts-dir "$CARTS" --headless --frames 60 --save-dir "$(mktemp -d "${TMPDIR:-/tmp}/mbsysXXXXXX")" 2>&1 | sed -n 's/.*cart_id=\([0-9a-f]*\).*/\1/p')
in_cart=$("$EMU" --home --carts-dir "$CARTS" --headless --frames 200 --input "20:A;80:A" --save-dir "$(mktemp -d "${TMPDIR:-/tmp}/mbsysXXXXXX")" 2>&1 | sed -n 's/.*cart_id=\([0-9a-f]*\).*/\1/p')
after=$("$EMU" --home --carts-dir "$CARTS" --headless --frames 520 --input "20:A;80:A;150-450:START" --save-dir "$(mktemp -d "${TMPDIR:-/tmp}/mbsysXXXXXX")" 2>&1 | sed -n 's/.*cart_id=\([0-9a-f]*\).*/\1/p')
if [ "$in_cart" = "$home_id" ]; then
    echo "FAIL launching a cart did not leave the home screen (id stayed $home_id)"; fails=$((fails + 1))
elif [ "$after" != "$home_id" ]; then
    echo "FAIL holding START for 3 s did not return to the home screen (id $after, wanted $home_id)"; fails=$((fails + 1))
else
    echo "ok   START held 3 s closes the cart and goes home"
fi

if [ "$fails" -gt 0 ]; then echo "$fails system-cart run(s) failed"; exit 1; fi
echo "system cart: all scenes ran clean"
