# Building a Moonboy

**Status: nothing on this page has been built yet.** The electronics are an unmodified development board, the
firmware compiles but has never run on one, and the shell has never been printed. Read it as a plan with the
unknowns marked, not as a recipe someone has followed. Every open question is listed at the end.

---

## 1. What a Moonboy is

A 140 x 72 mm handheld with a 320 x 240 screen, nine buttons, a speaker and four colour LEDs under the screen.
Games are Lua, carried on a microSD card (games are never built into the firmware). The whole thing is one commercial board, a printed
shell, nine tactile switches, an LED stick and an I/O expander. There is no custom circuit board in this
revision, on purpose: a board is the one part a beginner cannot fix at home.

---

## 2. Parts

The full list with prices and links is `Moonboy_prototype_parts.pdf`. The short version:

| Part | Qty | Roughly | Why |
|---|---|---|---|
| Waveshare **ESP32-S3**-Touch-LCD-2.8 (**SKU 27690**) | 1 | $26 | The console. Screen, touch, I2S DAC, SD slot, battery charger, USB-C. Comes with a 2030 8 ohm speaker and SH1.0 cables |
| 3.7 V LiPo with an MX1.25 plug, 1000-2000 mAh | 1 | $10 | **Not included with this board.** The older C6 board had a battery version; this one does not |
| MCP23017 I/O expander board | 1 | $6 | Reads the nine buttons over I2C at address 0x20 |
| Tactile switches, 6 mm | 9 | $8/pack | D-pad x 4, A, B, X, Y, START |
| LED stick, 8 x **WS2812B-V6** | 1 | $6 | Four of the eight are used, under the screen. **Must be the V6** |
| MicroSD card, 8-32 GB | 1 | $8 | Carts |
| Jumper wire and a scrap of perfboard | - | $10 | Wiring the buttons and the LEDs |
| Red/cyan 3D glasses | 1 | $6 | The anaglyph mode, if you want it |
| Printed shell, front and back | 1 | filament | `hardware/moonboy-shell-front.stl`, `-back.stl` |
| M2 x 8 mm self-tapping screws | 4 | - | Holding the two halves together, into the four posts |

You also need a soldering iron for the LED stick and the expander. Nothing else is soldered.

---

## 3. The shell

Two printed parts, in `hardware/`:

* `moonboy-shell-front.stl` - the face: screen window, LED window, d-pad and button openings, START, the
  speaker grille, the USB-C opening and the top-edge cutouts, plus four posts to screw the back on.
* `moonboy-shell-back.stl` - a plain tray with countersunk screw holes.

Both are generated from `tools/shell_dims.py`, which holds the measured layout in millimetres. That file is
the single source of truth: the emulator draws its picture of the console from it too, so what you see on
screen and what comes off the printer are the same object. To change the shell, edit that file and run:

```
python3 tools/gen_shell.py       # the emulator's layout header
python3 tools/gen_shell_stl.py   # the two STLs
```

**Printing.** The front is modelled the way you hold it: look straight down at it and the d-pad is on the
left. That is not the way it prints. **Turn it over in your slicer - 180 degrees about X - so the face is on
the bed.** Then no supports, 0.2 mm layers, 3 perimeters. The back tray is already the right way up. The front
is 13 mm deep, the back 6 mm. PLA is fine for a first one; PETG if you want it to survive a pocket.

**The logo is not a cut.** The patch at the bottom left is left deliberately flat and unbroken because the
logo is UV printed onto it afterwards. Nothing may be placed there - the generator refuses to write an STL if
anything, a screw post included, lands on it.

**Untested.** The clearances around the buttons (0.5 mm) and the screen window (0.5 mm each side of the glass)
are guesses. Print the front first and offer the board up to it before printing anything else.

### Key dimensions

| Feature | Size (mm) | Centre (mm from bottom-left of the face) |
|---|---|---|
| Shell | 140.0 x 72.0 | - |
| Screen window | 58.6 x 44.2 | 69.5, 40.4 |
| LCD lit area | 57.6 x 43.2 (320 x 240 px at 0.18 mm) | 69.5, 40.4 |
| LED window | 58.6 x 4.0 | 70.1, 8.8 |
| LEDs | 4, on a 14 mm pitch | x = 49, 63, 77, 91 |
| D-pad | 20.0 across, 7.2 arms | 14.5, 46.6 |
| A / B / X / Y | 8.5 diameter | X 116.0, 47.7 - Y 126.2, 52.1 - A 121.1, 36.9 - B 131.2, 41.2 |
| START | 10.4 x 4.0 | 118.1, 65.2 |
| Speaker | 6 slats, 3.45 pitch | 121.1, 11.9 |
| Logo (UV printed, not cut) | 24.0 wide | 16.5, 9.0 |

The four screw posts are at (33, 8), (33, 66), (104.5, 8) and (104.5, 64), which is as far apart as they can
go while clearing every opening, the logo patch and the antenna keep-out.

There is a **15 mm antenna keep-out** from the left edge of the board - measured against the C6 outline and
**not yet re-measured for the S3** - : no battery, no speaker, no metal. The
screws are metal, so the posts stay out of it, which is why the left pair sit at x = 33 rather than in the
corners. The left and right ends of the shell are therefore held by the walls alone; if it flexes, that is
the first thing to change.

---

## 4. Wiring

Nine switches to the MCP23017, one side of each switch to ground:

| Pin | Button | Pin | Button |
|---|---|---|---|
| A0 | UP | A4 | A |
| A1 | DOWN | A5 | B |
| A2 | LEFT | A6 | X |
| A3 | RIGHT | A7 | Y |
| B0 | START | | |

The expander goes on the board's main I2C bus (**SDA GPIO11, SCL GPIO10**) at **0x20**. Nothing else on that
bus answers there: the IMU is at 0x6B and the real time clock at 0x51. The touch panel is on a bus of its own
and cannot clash at all. The firmware turns on the expander's internal pull-ups, so no resistors.

The LED stick runs on the board's own **3.3 V**, with its data line off **GPIO18**. No level shifter and
no 5 V rail - but only if it is a **WS2812B-V6**. The original WS2812B wants 3.7-5.3 V and a data line above
2.7 V, which 3.3 V logic cannot reliably provide; the V6 is rated from 3.3 V and its data threshold is
0.55-0.6 of the supply, about 1.9 V at 3.3 V, which a 3.3 V pin clears easily. World Semi's own change notice
says a 3.3 V supply gives the same light output as 5 V and uses about 30% less power. **Check the revision
before you buy**: a generic "NeoPixel stick" is often the older part and the listing rarely says.

Without the expander the firmware still runs: the BOOT button stands in for A, and holding it stands in for
holding START.

---

## 5. Firmware

```
cd firmware
idf.py set-target esp32s3
idf.py build
idf.py -p <PORT> flash monitor
```

ESP-IDF v5.5.4 or newer. If flashing fails, hold BOOT while pressing RESET.

The first power-on has its own checklist: **`docs/BRINGUP.md`**. Print it and write on it. It is written to
catch the things that are wrong on paper - screen orientation, byte order, which pin the audio is on - and it
expects you to find at least one.

---

## 6. Carts

Packing a cart needs `moonboy-emu`, which is a desktop program, not part of the firmware. This page does not
build it - the README does, in one command:

```
cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release && cmake --build build-linux
```

Games go on the SD card in a folder called `carts`, as `.mbc` files. Pack one on a PC:

```
build-linux/emu/moonboy-emu --pack mygame.mbc path/to/cart-folder
```

The launcher and the **DIAGNOSTICS** cart are system carts built into the firmware. Games are never
built into the firmware: they load from the SD card only (Director ruling, 2026-12-16). The sample
games **MOON SLOPE** and **STORM** are SDK samples, packed and distributed on the SD card like
any other game; they are no longer embedded in the firmware. Write your own against `docs/API.md`, or hand `docs/LLM_GUIDE.md`
to a language model and have it write one.

---

## 7. Using it

* **START held 3 seconds** closes whatever is running and returns to the home screen.
* Settings holds volume, brightness, the LED strip, 3D, the system palette (50 of them) and the system font
  (8 of them). Everything is remembered across a power cycle.
* The splash waits for a button press. It never advances on its own.

---

## 8. Open questions

Nobody knows the answers to these yet. The first person to build one finds out.

1. **Frame rate.** On paper the screen transfer eats about 15 ms of a 16.7 ms frame. Whether 60 fps survives
   on real hardware is unknown.
2. ~~**The 5 V LED problem.**~~ **Answered 2026-12-01 from the WS2812B-V6 datasheet**: the V6 runs on 3.3 V
   with a 3.3 V data line, so there is nothing to shift and nothing extra to buy. Unverified on hardware like
   everything else here, but it is a datasheet answer rather than a guess.
3. **Battery and the power key.** Waveshare's own behaviour here is not documented well enough to copy. Do not
   leave a charging battery unattended.
4. **Button feel.** 6 mm tactile switches under a printed d-pad may be awful. Untried.
5. **Shell fit.** Printed clearances are guesses, as above.
6. ~~**Audio pin.**~~ **Answered by the move to the S3 board.** There is no codec to address: audio is plain
   I2S to a PCM5101 DAC on BCLK GPIO48, LRCK GPIO38, DOUT GPIO47. Nothing to select in `menuconfig`.
7. **Cart size limit on the device.** A game cart from the SD card may be up to **5 MB**
   (`MB_CART_MAX_BYTES`) and at most 80 files. The 5 MB ceiling and the 2 MB Lua heap are one decision
   and move together - see `docs/DECISIONS_LEDGER.md`. Games are never built into the firmware and load
   from the SD card only; the embedded carts are system software (launcher and diagnostics cart).
   Unmeasured on hardware.
8. **Which touch controller you got.** V1 boards carry a CST328 at 0x1A, V2 boards (since 5 June 2026) a
   CST3530 at 0x58. The firmware probes for both and uses whichever answers, so you do not need to know -
   but if touch does not work, bring-up tells you which one was found.
9. **The shell against the new board outline.** Every opening on the face - screen window, buttons, LEDs,
   speaker, logo patch - is unchanged, because the panel is the same 2.8 inch 240 x 320 part. **The USB-C
   opening, the microSD slot, the edge buttons and the antenna keep-out were positioned against the C6
   board's outline and have not been re-measured against the S3's 73.06 x 50.54 mm.** Offer the board up to a
   printed front before you print anything else.

---

## 9. Safety

This is the part that matters when other people build one.

* Lithium batteries: **this board does not come with one.** If you fit a battery, use a protected 3.7 V LiPo
  with the right MX1.25 plug and the correct polarity for Waveshare's header - check it against their
  documentation, because a reversed cell can vent or catch fire. Charge it as Waveshare says, never leave it
  unattended while charging, and never run a damaged or swollen cell.
* Do not enclose the battery against the antenna keep-out or under the speaker magnet.
* Check your LED wiring twice before power-up; a NeoPixel stick wired backwards gets hot.
* The board is the only part carrying mains-derived power, through USB. Nothing in this build opens a mains
  supply, and nothing here should be modified to.
