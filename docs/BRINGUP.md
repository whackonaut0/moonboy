# Moonboy firmware: first power-on checklist (v0.1)

Print this page and write the results on it. **Nothing here has been run on the real board yet**; the expected outputs come from reading the firmware source. If reality differs, that is useful information, so write it down.

**Before you start, read `docs/DECISIONS_LEDGER.md`.** It says what is already settled, what this
page is measuring, and - for every row that could fail here - what the fallback is, decided in
advance so nobody has to improvise one at a bench at midnight.

Date: ______________  Board: Waveshare **ESP32-S3-Touch-LCD-2.8 (SKU 27690)**  Module marking / flash size: ______________

Board revision, from the touch line in section B: **V1 (CST328)** / **V2 (CST3530)** - circle one. You do not
need to know before you start; the firmware works it out.

## Safety first

* This checklist does not cover the battery. **No battery comes with this board.** If you fit one, use a protected 3.7 V LiPo with the correct MX1.25 plug and polarity for Waveshare's header, checked against their documentation - a reversed cell can vent or catch fire. The power-key and battery behaviour is still an open question to Waveshare (O-1 to O-5, O-9).
* Do not attach the LED strip or the button expander for the first run. The firmware works without them (BOOT button = A).
* Do not leave a charging battery unattended during bring-up.

## A. Install and build (any PC)

1. Install ESP-IDF **v5.5.4** (Waveshare's stated version) or v5.5.6 (the version this firmware was compiled with), following Espressif's install guide. Open the IDF terminal.
2. In the Moonboy folder: `cd firmware`
3. `idf.py set-target esp32s3`
4. `idf.py build`  - expect it to finish without errors. Write down the final "Project build complete" lines and the app size: ______________
5. Plug the board into the PC with the USB-C port. Find the serial port (Windows: COMx in Device Manager; Linux: /dev/ttyACM0).
6. `idf.py -p <PORT> flash monitor`  (to leave the monitor: Ctrl + ])

If flashing fails, hold BOOT while pressing RESET (or while plugging in USB) and try again. Write down what you had to do: ______________

## B. Boot report (serial monitor)

The firmware prints a hardware report between `---- hardware report ----` lines. Tick what you see:

| Expected line | OK | Value / notes |
|---|---|---|
| `Moonboy firmware <version>` | [ ] | version: ____________ |
| `I2C scan (shared bus): N device(s)` | [ ] | N = ____ ; addresses: __________ |
| ...with `0x51  (PCF85063 RTC, expected)` | [ ] | |
| ...with `0x6B  (QMI8658 IMU, expected)` | [ ] | |
| ...and **no** `0x20 (MCP23017 button expander, ours)` yet - the expander is not attached for the first run | [ ] | |
| `touch bus: CST328 at 0x1A (V1 board)` **or** `CST3530 at 0x58 (V2 board)` | [ ] | which: __________ |
| `battery <n> mV`, or `no battery reading on this board` if nothing is fitted | [ ] | reads ____ mV (multimeter: ____ mV) |
| `ST7789 ready, landscape 320x240, orientation A` | [ ] | |
| `I2S -> PCM5101 at <rate> Hz, data out on GPIO47, volume <n>` | [ ] | rate ____ volume ____ |
| `no usable SD card (...)` or `SD card mounted: ...` | [ ] | card in slot? Y / N |
| `free heap ... bytes, largest block ... bytes` | [ ] | free ____  largest ____ |
| `PSRAM <n> bytes free of <n>, internal <n> free` | [ ] | **PSRAM free ____ of ____** - if PSRAM reads 0, stop: the build is not configured for the 8 MB part and nothing else on this page will mean anything |

Anything at an address the firmware does not know prints `(not in the address table for this board)`. Write
those down - they are the most interesting thing on the page.

Error lines to report exactly as printed: `display failed to start`, `touch bus: nothing answered`,
`home screen could not start`, `NVS needs erasing`.

## C. Screen and menu

Backlight comes on after the first frame is drawn.

| Check | OK | Notes |
|---|---|---|
| A cart menu appears | [ ] | |
| Text is readable and not mirrored | [ ] | |
| BOOT tap moves the highlight; BOOT hold 0.7 s starts the highlighted cart | [ ] | |

Choose the cart **diag** (diagnostics). It is six pages; **X** moves to the next page, **Y** back, and START held 3 s leaves. Page 1 SCREEN (TOP arrow, amber top-left marker, four colour bars, a one-pixel border), 2 BUTTONS, 3 TOUCH, 4 PALETTES, 5 SOUND, 6 FACTS.

**Page 6 FACTS is the one to photograph.** It shows what the firmware measured at boot - PSRAM, free internal SRAM, what a game is left with flat and in 3D, which touch controller answered, the cart size and the Lua heap - the same numbers as the serial lines in section B. If you are at a bench with no laptop, that page is the boot report.

| Check | If wrong, change in `idf.py menuconfig` -> Moonboy | OK |
|---|---|---|
| The TOP arrow is at the top and the amber marker top-left | LCD orientation A <-> B | [ ] |
| The bars look orange, green, blue and white in that order (not noise). If the orange bar looks blue and the blue bar looks brown, red and blue are swapped | Display byte swap on/off | [ ] |
| Colours are not inverted | (tell me; there is no setting yet) | [ ] |
| The page background is black with grey text, with no stray colour cast | (tell me) | [ ] |
| Image fills the whole panel, no shifted edge | (tell me) | [ ] |

**Splash.** The console shows its own splash before the menu.

| Check | OK | Notes |
|---|---|---|
| The logo pans down from above the screen and settles in the middle | [ ] | |
| Once it lands it waves gently, like a flag | [ ] | |
| The logo fades smoothly through colours, the whole wordmark at once, with no bands or stripes | [ ] | |
| Stars stream right to left behind it, each one a different colour | [ ] | |
| The LED strip twinkles along with them (needs the strip connected) | [ ] | |
| It waits there until you press a button, however long you leave it | [ ] | |

**System font.** Settings > FONT lists eight fonts.

| Check | OK | Notes |
|---|---|---|
| Every font is readable on the panel at arm's length | [ ] | the hard ones: |
| No font runs off the right edge or crowds the rows together anywhere in Settings | [ ] | |
| The chosen font is still selected after powering off and on | [ ] | |

**System palette.** On the home screen open Settings, go to THEME and press RIGHT a few times.

| Check | OK | Notes |
|---|---|---|
| The whole home screen changes colour each time, and the name at the bottom changes (no author is shown here) | [ ] | |
| Settings > CREDITS opens the starfield: each palette author's name glides through in that palette's colours, then the software credits; the names advance by themselves; LEFT/RIGHT or a tap on the right/left half skips; B or the arrow at the top right goes back | [ ] | |
| The home screen and Settings move smoothly (60 fps; the monitor line shows the real fps) | [ ] | |
| After powering off and on again the palette you left is still selected | [ ] | |

**3D (red/cyan).** You need red/cyan glasses (red lens over the left eye). Open **MOON SLOPE** with 3D switched off: it is flat. Hold START for 3 s (or hold BOOT, which stands in for START until the buttons are wired) to return to the home screen, open Settings, switch 3D on, then start MOON SLOPE again.

| Check | OK | Notes |
|---|---|---|
| With 3D off the cart is flat and readable | [ ] | |
| With 3D on and glasses on, the far scenery sits behind the screen and the sledge in front of it | [ ] | |
| Without glasses the 3D picture is a readable red/cyan double image (no wrong colours, no garbage) | [ ] | |
| Frame rate with 3D on is acceptable (the monitor line shows fps; drawing is done twice) | [ ] | |

After changing a setting: `idf.py build flash monitor` again. Final settings that worked: orientation ____ byte swap ____

## D. Sound

| Check | OK | Notes |
|---|---|---|
| On diag page 5 SOUND, press A: **twelve notes at once**, one semitone apart, like a cluster on a piano. Count that it is a chord and not a single note | [ ] | |
| Page 5 must read `INSTRUMENT 0: Diag Tone` and `INSTRUMENT 19: NONE`. That is the cart's own soundfont in play instead of the console's - diag carries one, so it is a plain tone and **not** a marimba | [ ] | |
| Press B on the same page: the tone sweeps up the keyboard | [ ] | |
| If silent: check the speaker is in the board's own speaker socket. There is no codec to configure and no pin to choose on this board - audio is I2S straight to a PCM5101 on BCLK GPIO48, LRCK GPIO38, DOUT GPIO47 | [ ] | |
| Volume comfortable, no loud clicks or hiss | [ ] | |
| The boot sound plays on the splash screen: a shooting star, falling fast | [ ] | |
| STORM: thunder (drum-kit crash) and wind play without crackle or dropouts | [ ] | |
| While STORM plays, the screen and buttons stay smooth (12 sample voices reading from flash: CPU and flash speed are unmeasured) | [ ] | fps shown in the monitor line: |
| The Lua heap runs from PSRAM on this board, which is slower per access than internal SRAM. If the frame rate is poor while nothing is playing, say so - the fallback is to move the heap into internal SRAM and spill only cart data to PSRAM (`MB_LUA_MEM_LIMIT` in `core/mb_config.h`) | [ ] | |

## E. Speed and memory

Start each cart in turn: **slope** (MOON SLOPE: a scrolling course, the most drawing work of the samples), **storm** (thunder: drum-kit crash and wind; its LED flashes need the LED strip, which is not connected yet) and **diag**. Pack slope and storm onto the SD card first (they are SDK samples, not embedded). After about 4 seconds of running, the monitor prints a line every 240 frames:
`240 frames in ... ms (... fps); core ... ms, present ... ms per frame; lua ... B (peak); free heap ... (min ...)`

| Cart | fps | core ms | present ms | Lua bytes | free heap min |
|---|---|---|---|---|---|
| home screen (splash + menu) | | | | | |
| diag | | | | | |
| slope | | | | | |
| storm | | | | | |

If a cart does not start and the monitor says "out of memory", write down the message. That tells us the Lua heap limit has to be lowered.

## F. Leaving a cart

| Check | OK |
|---|---|
| Holding START for 3 s closes the cart and returns to the home screen, with the boot sound and the splash | [ ] |
| Holding BOOT for 1.5 s does the same (BOOT stands in for START until the buttons are wired) | [ ] |
| After returning, another cart can be started | [ ] |

## G. Optional: SD card

1. Format a card FAT32, create a folder `carts`, copy `.mbc` files into it (packed on the PC with `moonboy-emu --pack out.mbc path/to/cartfolder`).
2. Insert, reset the board. The carts should be listed in the menu after the system carts (the launcher and DIAGNOSTICS; games load from the SD card only and are never built in). Carts above the documented 5 MB game-cart ceiling (`MB_CART_MAX_BYTES`) are refused with a message (`cart is X KB, this firmware allows 5120 KB`). Embedded system carts have a separate `CONFIG_MB_SYSTEM_CART_MAX_KB` guard (default 128 KB); it is not a game limit.

Result: ______________

## What to send back

Copy the whole serial monitor output from reset to the first 240-frame line (select, copy, paste), plus this page with your notes, plus a photo of the diag cart on the screen.
