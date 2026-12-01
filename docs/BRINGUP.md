# Moonboy firmware: first power-on checklist (v0.1)

Print this page and write the results on it. **Nothing here has been run on the real board yet**; the expected outputs come from reading the firmware source. If reality differs, that is useful information, so write it down.

Date: ______________  Board: Waveshare ESP32-C6-Touch-LCD-2.8 (SKU 35065)  Module marking / flash size: ______________

## Safety first

* This checklist does not cover the battery. Connect and charge it only as Waveshare's own instructions say, and use only the battery that came with the board. The power-key and battery behaviour is still an open question to Waveshare (O-1 to O-5, O-9).
* Do not attach the LED strip or the button expander for the first run. The firmware works without them (BOOT button = A).
* Do not leave a charging battery unattended during bring-up.

## A. Install and build (any PC)

1. Install ESP-IDF **v5.5.4** (Waveshare's stated version) or v5.5.6 (the version this firmware was compiled with), following Espressif's install guide. Open the IDF terminal.
2. In the Moonboy folder: `cd firmware`
3. `idf.py set-target esp32c6`
4. `idf.py build`  - expect it to finish without errors. Write down the final "Project build complete" lines and the app size: ______________
5. Plug the board into the PC with the USB-C port. Find the serial port (Windows: COMx in Device Manager; Linux: /dev/ttyACM0).
6. `idf.py -p <PORT> flash monitor`  (to leave the monitor: Ctrl + ])

If flashing fails, hold BOOT while pressing RESET (or while plugging in USB) and try again. Write down what you had to do: ______________

## B. Boot report (serial monitor)

The firmware prints a hardware report between `---- hardware report ----` lines. Tick what you see:

| Expected line | OK | Value / notes |
|---|---|---|
| `Moonboy firmware 0.3.0` | [ ] | |
| `I2C scan: N device(s)` with devices at 0x18 (audio codec) and 0x24 (board helper chip) | [ ] | N = ____ ; addresses: __________ |
| `CH32V003 reg 0x02 (direction)` and `reg 0x03 (output)` printed | [ ] | 0x02 = ____  0x03 = ____ |
| `battery ADC raw ... -> ... mV` | [ ] | raw ____ mV ____ (measure the battery with a multimeter: ____ mV) |
| `ST7789 ready, landscape 320x240, orientation A` | [ ] | |
| `I2S + ES8311 running ... data out on GPIO2` | [ ] | |
| `no button expander at 0x20: BOOT button acts as A` (expected for now) | [ ] | |
| `no usable SD card` or `SD card mounted` | [ ] | card in slot? Y / N |
| `free heap ... bytes, largest block ... bytes` | [ ] | free ____  largest ____ |

Error lines to report exactly as printed: `I/O chip not answering`, `display failed to start`, `ES8311 init failed`, `LED output not available`, `audio not available`.

## C. Screen and menu

Backlight comes on after the first frame is drawn.

| Check | OK | Notes |
|---|---|---|
| A cart menu appears | [ ] | |
| Text is readable and not mirrored | [ ] | |
| BOOT tap moves the highlight; BOOT hold 0.7 s starts the highlighted cart | [ ] | |

Choose the cart **diag** (diagnostics). It shows: an arrow marked TOP, an amber marker in the top-left, four colour bars (orange, green, blue and white; each is drawn from a different console palette, so none is a "pure" colour), boxes for each button, and plays notes on A and B.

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
| Press BOOT in the diag cart (acts as A): a marimba note is heard | [ ] | |
| If silent: set "Audio data line" to the schematic option, rebuild, test again | [ ] | worked with: GPIO2 / GPIO20 |
| Volume comfortable, no loud clicks or hiss | [ ] | |
| The boot sound plays on the splash screen: a shooting star, falling fast | [ ] | |
| STORM: thunder (drum-kit crash) and wind play without crackle or dropouts | [ ] | |
| While STORM plays, the screen and buttons stay smooth (12 sample voices reading from flash: CPU and flash speed are unmeasured) | [ ] | fps shown in the monitor line: |

## E. Speed and memory

Start each cart in turn: **slope** (MOON SLOPE: a scrolling course, the most drawing work of the samples), **storm** (thunder: drum-kit crash and wind; its LED flashes need the LED strip, which is not connected yet) and **diag**. After about 4 seconds of running, the monitor prints a line every 240 frames:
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
2. Insert, reset the board. The carts should be listed in the menu after the built-in ones. Carts above the size limit (default 128 KB) are refused with a message.

Result: ______________

## What to send back

Copy the whole serial monitor output from reset to the first 240-frame line (select, copy, paste), plus this page with your notes, plus a photo of the diag cart on the screen.
