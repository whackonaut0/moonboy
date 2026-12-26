# Moonboy build status and open items (v0.22.0, reviewed 2026-12-22 UTC)

**Status note (2026-12-26 UTC, Round 34):** the legacy first-pass editor and its four tests were
retired (Order 1), so the counts in section 1 are lower. Sections 2a to 2g are dated history
(2026-11-30) and their test counts and hardware references describe the tree at that date; the
current counts are in section 1.

**The Waveshare board has not arrived. Nothing in this project has run on real hardware.** This page separates what was actually checked from what was not.

## 1. Verified (run or compiled in the build environment)

| Item | How it was checked |
|---|---|
| Core library (50-palette graphics, Lua API, audio mixer, cart loader, saves) | 764 automated checks pass (`ctest`: 389 core + 375 firmware-helper checks, measured 2026-12-26 UTC; plus a check that the embedded home screen matches `system/` and a check that the compiled sound bank matches `data/soundbank/`). `ctest` registers 44 tests on Linux and 37 on Windows |
| Same checks under AddressSanitizer / UBSan | build-asan configuration (memory-error checks) |
| Linux emulator | Built and run headless; screenshots of the sample carts inspected |
| Sample carts (`storm slope diag`), the template, and examples (`dots tiles coroutine hello`) | `tools/check_examples.sh`: each runs headless for 200 frames without Lua errors. This shows they start and run, not that they are fun or that the colours look right on the real panel |
| Cart packer (`--pack`) | Used to build all sample carts; input parsing rules read back from the code |
| ESP32-S3 firmware | Retargeted from the C6 on 2026-12-14. Compiles with ESP-IDF v5.5.x. The app partition is now **4 MB** of a 16 MB flash, with about 12 MB as a FAT `carts` partition. **The image size quoted here was measured on the C6 and has not been re-measured since the retarget.** |

## 2. Built but NOT run

| Item | State |
|---|---|
| Windows emulator (`moonboy-emu.exe` + `SDL2.dll`) | Built and tested on Windows CI (37 of 44 tests) and by hand under MSYS2; headless tests pass. The interactive window has not been reviewed by hand on Windows |
| Android app | Built by the CI `android` job (`./gradlew assembleDebug`) and published as an APK on the `apk` branch; see `.github/workflows/build.yml` and `tools/android_prepare.sh`. Not checked on a device here |
| GitHub Actions workflow (`.github/workflows/build.yml`) | Runs on every push (linux, linux sanitizers, windows, android, firmware jobs) |
| Firmware | Compiled only. Flash/boot/display/audio/buttons/LEDs/SD/battery are all untested |
| ESP-IDF version | Built with v5.5.6. Waveshare's own examples state v5.5.4. Not checked on 5.5.4 |

## 2a. What changed in version 0.3 (colour model)

* **50 palettes of 5 colours.** Every pixel on screen is `palette x 5 + shade - 1` (0..224). Games choose palettes with `palette(p)`, per sprite (`spr(..., palette)`) and per map cell; they cannot define colours (`pal`, `palt`, `palset` and `palette.txt` are gone and say so). Carts from the 16-colour SDK (format MBC1) are refused with a message.
* **The palette roster is the Director's amended ruling dated 2026-12-19 (UTC): 50 palettes at indices 0–49.** Index 0 is Moon Studio Greyscale (house) by Moon Studio; indices 1–49 are the listed artist palettes, verbatim (authors credited in `docs/PALETTES.md`); Ink is removed. The live palette is unchanged and the ceiling stays (50 + 1) × 5 = 255 colour ids within one byte. To change the roster, edit `data/palettes.txt` and run `python3 tools/gen_palettes.py`; palette numbers used by sample carts, the home screen and the diagnostics cart refer to the current list (see `docs/PALETTES_MIGRATION.md`).
* The ski sample (MOON SLOPE) was converted. The Director's SD-only ruling (2026-12-16) says games are never built into the firmware; MOON SLOPE and STORM are SDK sample carts distributed on the SD card, and are no longer embedded in the firmware image.

## 2b. Text font (added 2026-11-30)

* The console now draws the approved **Moonboy Round** font (mixed case, capitals 7 pixels tall, lower case 5, letters 1 to 5 pixels wide, lines 10 pixels apart, about 54 capitals or 58 lower-case letters per 320-pixel line, 24 lines per screen). The font source is `tools/moonboy_font_data.py`; **`tools/gen_fonts.py` generates `core/mb_fonts.c`** (do not edit that file by hand). Note the plural: `tools/gen_font.py` is the *archived* single-font generator and writes a file nothing compiles - see `archive/README.md`.
* It is used by the core (`text()`, `textw()`, the error screen), the emulator's menu and the firmware launcher, the home screen and all sample carts. Checked: 283 core tests (including new text tests), the AddressSanitizer build, all 26 example runs, the firmware build, and rendered screenshots of every screen. Not checked: how it looks on the real panel.
* The old 3 x 5 upper-case font is gone. Carts that placed text by counting 4 pixels per character must use `textw()` instead.

## 2c. System palette setting (added 2026-11-30)

* Settings has a **THEME** row: LEFT/RIGHT (or A, or a tap on the row) steps through the 50 palettes and the home screen changes colour at once; the row shows the five shades, the number, and the palette's name at the bottom (the author is not shown here; see 2f). Palette 0 (Moon Studio Greyscale (house)) is the default. It does not change what games draw with.
* Stored with the other settings (emulator `settings.cfg` has five numbers; the firmware's NVS value is five bytes, an older three-byte value still loads with palette 0 and font 0). Lua: `sys.get("theme")`, `sys.set("theme", n)` (clamped 0..49), `sys.palette_name(p)` returns name and author. Only the home screen has `sys`.
* Checked: tests (a new check for the clamp and the names), the emulator (setting saved to `settings.cfg`), rendered Settings pages in two palettes, firmware build. Not checked: the saved value on the real board, and how every palette looks on the home screen (an artist-order palette whose shade 4 is not the lightest-looking colour can give low-contrast text).
* Fixed in the same pass: a long game description on the home screen scrolled off and never came back; it now holds still, scrolls, and loops.

## 2d. Instrument bank (added 2026-11-30)

* **What it is.** Decision (yours): the console is a "beefed-up Game Boy Color", so it has fixed, built-in palettes and recorded instruments. **A game brings its own instruments** in its cart as `bank.mbsf`; the console carries three (Concert Harp 6, Marimba 19, Vibraphone 20) for the launcher and menu sounds, and a cart's soundfont replaces them wholesale while the cart runs. Games choose instruments by number: `inote(inst, midi, frames [, vol])`, `instrument_name(n)`, `instrument_keys(n)`, and `inst=N` in `sfx.txt` (instrument sfx work in music patterns on any lane; the step's third part may be `tie`). 12 sample voices. Details: `docs/API.md` section 6, `docs/SOUNDBANK.md` and `docs/ARCHITECTURE.md`.
* **The console's bank**: three instruments (Concert Harp 6, Marimba 19, Vibraphone 20), 130.8 KB across 7 samples, `const` in flash and read in place, so it costs no RAM. The earlier formula-only placeholder bank (23 instruments, 55 samples, 220 KB) is gone.
* **Your own bank**: `docs/SOUNDBANK.md` (a folder of WAV files plus `bank.txt`, or a `.sf2` through `import-sf2`). Limits: 128 instruments, 1536 KB of sample data. The default cart soundfont is Moonboy VCSL (`data/soundfonts/default.mbsf`): 48 instruments, 75 samples, 1,108 KB, CC0 1.0. Moon Studio exports a trimmed copy of it, containing only the instruments the project's sounds use (original numbers kept); a project with no sounds carries no `bank.mbsf`. It travels in the cart's own bytes, held whole with the cart in PSRAM. The app partition is 4 MB.
* **Checked:** 379 core checks (pitch, octaves, rates, levels, release timing, envelopes, zones, voice stealing, sfx.txt round trip and error messages, tie, a pinned mix checksum), the AddressSanitizer build, all 26 example runs, the firmware build, rendered screenshots of the jukebox cart (new INSTRUMENTS tab and a band song). Pitch of the SoundFont importer was checked on one third-party SF2 file (not shipped).
* **Not checked:** how it sounds (nobody has listened to it on a speaker), CPU use of 12 voices and the speed of reading samples from flash while drawing on the ESP32-S3, the importer on other SoundFonts, the Windows exe. Many loud voices at once can clip (the sum is clamped).
* **Settled:** the default cart soundfont is Moonboy VCSL (CC0 1.0), and the console's own three instruments are the launcher and menu bank. `docs/SOUNDBANK.md` explains the build. Soundfont trimming on export is implemented in C in the exporter (`mb_banktrim`); measured on `sdk/examples/hello`: `bank.mbsf` 1,134,585 -> 26,151 bytes, cart 1,377,401 -> 268,967 bytes (see the ledger).

## 2e. The beeps and boops are gone (added 2026-11-30)

* **Decision (yours):** "get rid of the beeps and boops. I don't want to see that in the system at all." Every sound on the Moonboy now comes from the instrument bank. Nothing else makes sound.
* **Removed:** the four synthesizer channels in the engine; `tone()`, `note()` and `duty()` (they still exist only to stop the game with an error that names `inote()` and `sfx()`, like the removed `pal()` calls); the sfx types `pulse`, `triangle` and `noise` (an sfx must say `inst=N`, otherwise the packer and emulator refuse it with the file and line); the `WAVE` part of a sfx step; the `major` and `minor` arpeggio effects. The effects that remain are `slide`, `vibrato`, `drop`, `fadein`, `fadeout` and `tie`. The cart file format did not change, but an sfx in a cart packed by an older version that was not an instrument sfx now plays silence.
* **Converted:** the home screen sounds (`system/sfx.txt`), the sample carts and the SDK examples and the template. The jukebox's sounds list: band song (music 0), mallet song (music 4), jump (20), coin (21), hit (22), explosion (23), laser (24), power up (25), menu blip (26). Sound effects such as a laser or an explosion are now played by instruments (bell, marimba, drum kit), so they sound musical or drum-like, not synthetic. A real sound-effects set belongs in your own soundfont.
* **Bank change:** two placeholder instruments that were beeps in disguise were replaced: 14 "Chip Lead" is now "Reed Lead" and 20 "Wave Bass" is now "Round Bass". Their pitches were measured (Reed Lead C4 261.6 Hz and C5 523.3 Hz; Round Bass C3 130.8 Hz and C2 65.4 Hz).
* **Checked:** `ctest` 4 of 4 (379 core and 161 firmware checks), the AddressSanitizer build, all example runs, the firmware build.
* **Not checked:** how any of it sounds (nobody has listened to it; the new instruments are made from formulas and I could only check pitch and level), the speed of 12 voices on the real board, the Windows exe.
* **Open for you:** whether the default cart soundfont contains the sound-effect instruments (hits, lasers, coins) the carts need.

## 2f. Rulings of 2026-11-30 (afternoon)

* **60 fps is the default** (yours). The home screen now runs at 60 too; its animation speeds were rescaled so it looks the same as before, only smoother (checked: frames at the same moment in time are pixel-identical to the old 30 fps version). Not known: whether the real board holds 60.
* **Credits are their own little app** (yours): Settings > CREDITS opens an animated starfield (three layers of stars flying past). The names glide through one at a time (in from the right, hold, out to the left); they move on by themselves and loop; LEFT/RIGHT or a tap on the right/left half of the screen skips, B goes back. **Every palette author is shown in their own palette:** the whole screen uses that palette, and each letter of the name is one of its three lightest colours; the palette's name and its colours are shown under the name. After the 50 palettes come the entries of `system/credits.lua` (sound, software) in the system palette. The THEME row shows only the palette name. Add credits by editing `system/credits.lua`, then run `tools/pack_firmware_carts.sh`. In the 5-colour version the three lightest are shades 3, 4 and 5 (one constant, `SHADES`, in `system/main.lua`). Checked in rendered frames only; the animation was not watched in real time, and some artist-order palettes' dark letters are hard to read.
* **5 colours per palette + transparency** (yours, replaces "4"). **Not implemented yet.** The code, the 50 palettes, the art rules and the documents still say 4. It waits for your new palettes (5 colours each, with credits). What it will touch is listed in the report of that day: the shade range 1..5, five guide greys, colour ids (20 x 5 = 100), the palette generator and data file, the packer's art matching, the icon and sheet formats, the home screen shade usage, tests, all documents and the guide PDF.
* **Touch**: menus can be used with touch (already true on the home screen and Settings, including Credits); buttons always work too; developers may use touch in games. Open: whether a game may *require* touch.
* **The editor is named Moon Studio.** It must have simple touch controls.

## 3. Things I could not confirm and chose defaults for (all PROPOSED)

These are in `firmware/main/Kconfig.projbuild` and can be changed with `idf.py menuconfig`.

| Setting | Default | Why it is a guess |
|---|---|---|
| LCD orientation | A (swap XY + mirror X) | Panel orientation is unverified; the `diag` cart shows a TOP arrow |
| Display byte swap | on | Unverified; wrong value shows wrong colours |
| I2S audio data pin | DOUT GPIO47, BCLK GPIO48, LRCK GPIO38 (PCM5101) | Closed from the Waveshare wiki, schematic and demo in Round 29; see `docs/BUILD.md` section 2 |
| Audio volume | 60 | Not tuned against the real speaker |
| LED brightness cap | 128 of 255 | Current budget of the J4 pin is unknown (open item O-13) |
| LED cut-off battery voltage | 3500 mV (100 mV hysteresis) | Not measured on the real battery |
| I2C speed | 400 kHz | Not checked against all devices |
| Largest cart the firmware loads from SD into RAM | 5 MB (`MB_CART_MAX_BYTES`) | Matches the documented game-cart ceiling; RAM headroom not measured. Embedded system carts have a separate `CONFIG_MB_SYSTEM_CART_MAX_KB` guard, default 128 KB, not a game limit |
| Cart menu: BOOT tap / hold, leave cart by holding BOOT or START for 3 s | | Moonboy design choice |
| Button count and wiring | | **DECIDED Round 30 (2026-12-19 UTC):** MCP23017 I2C expander at 0x20 on the shared I2C bus (GPIO10/11, 3V3, GND, A0/A1/A2 to GND). Active-low buttons to GND on GPA0-GPA3 (D-pad), GPA4 A, GPA5 B, GPA6 X, GPB0 Y, GPB1 START; MCP23017 internal pull-ups enabled by firmware. No direct GPIO buttons; GPIO15/43/44 unaffected, UART0 stays. Without the expander only BOOT works |
| LED data pin | | **DECIDED Round 29:** GPIO18 (12-pin header pin 11) through an SN74AHCT125N level shifter; WS2812B ECO 5 V strip, 8-LED segment (~13.3 cm; `MB_NUM_LEDS` = 8). Strip 5 V from USB J8 pin 2 VBus or an external MT3608-type boost (set 5.0 V, >= 1 A) from the battery on battery power; never both at once. Supersedes the old GPIO4 / J4 pin 7 note |
| LED timing (T0H 0.3 µs, T0L 0.9 µs, T1H 0.9 µs, T1L 0.6 µs, reset 300 µs) | | Firmware timing for 800 kHz WS2812B; not yet tried on hardware |
| Flash image layout | 16 MB: 4 MB app, ~12 MB FAT `carts` partition | Settled by the move to the S3 board (ESP32-S3R8, 16 MB flash / 8 MB PSRAM) |

## 3a. The speaker grille (fixed 2026-12-01, same day)

Recorded here because the mistake is worth keeping, not because anything is outstanding.

The grille came out as one merged opening instead of six slats. The slats on the drawing are tilted, and I
took their size from their **bounding boxes**: for a tilted shape that is much wider than the shape itself, so
the cut width went in as 3.5 mm on a 3.45 mm pitch and the cuts overlapped each other by 0.05 mm.

Measured off the slat's own axis instead of its bounding box: 2.04 mm across, 9.13 mm tip to tip, leaning 14.7
degrees to the right going up (not the 22 degrees first recorded). Rounded to a 2.0 mm cut, which leaves
1.34 mm of material between slots - about three extrusion lines, so it prints.

`tools/gen_shell_stl.py` now counts the separate openings in the face and refuses to write an STL if the
number is wrong, and separately refuses if less than 0.8 mm of material is left between slats. Checked by
putting the old 3.5 mm back: it reports 9 openings where there should be 14, and stops. The earlier checks
compared named features **with each other** and so could never see a feature merging with itself.

## 4. Open problems

### 4.1 I2S data pins contradict working document v0.2

**Closed 2026-12-19 (UTC), Round 29:** the board moved to the ESP32-S3 SKU 27690, which has a
PCM5101 DAC on BCLK GPIO48, LRCK GPIO38 and DOUT GPIO47 (`docs/BUILD.md` section 2). The GPIO2
question belonged to the old codec board. The original note is kept below as history.
The schematic names GPIO2 `I2S_ASDOUT` (the codec's output, i.e. the microphone line) and GPIO20 `I2S_DSDIN` (the codec's input, i.e. the speaker line). Waveshare's example code does the opposite: the ESP32 sends speaker audio on GPIO2 and reads the microphone on GPIO20. Working document v0.2 (pin table) follows the schematic wording and therefore **needs a correction or a note**. The firmware defaults to Waveshare's code; `MB_I2S_DATA_PINS` switches. Only a test on the board can settle it. A question for Waveshare should be added after O-15 in the question list (call it O-16; the list in v0.2 ends at O-15).

### 4.2 RAM fit is not measured
Static RAM use was about 105 KB before this version, measured on the C6. The Lua heap limit is now **2 MB and lives in PSRAM**, paired with a 5 MB cart ceiling because both come out of the same 8 MB, not in internal SRAM; the framebuffer stays internal (75 KB at 320 x 240). **None of these numbers has been re-measured since the move to the S3 board**, which has 8 MB of PSRAM and 512 KB of internal SRAM. The firmware logs free heap and per-240-frame statistics (fps, core time, present time, Lua memory) to the USB serial console. **If it does not fit, the Lua heap limit must be lowered.**

### 4.3 Frame rate
**Decision (yours, 2026-11-30): 60 frames per second is the default** and the goal ("smooth as butter"); the home screen runs at 60 too. Whether the real board reaches it is **not known**: sending a whole 320 x 240 RGB565 frame (153.6 KB) over SPI at 80 MHz takes about 15 ms by calculation, which leaves little room at 60 fps (16.7 ms per frame). Measure first when the board arrives (BRINGUP.md prints the fps). `setfps(30)` stays available for heavy games.

### 4.4 Audio codec driver
**Removed 2026-12-14 with the move to the S3 board.** That board has no codec: audio is plain I2S to a PCM5101 DAC, with volume applied in software, so there is no driver to patch and nothing to configure over I2C.

### 4.5 Saves
A cart's save slot is keyed by the `id:` line of its `meta.txt` when it has one (stable across rebuilds); without an id it is keyed by a checksum of the entire cart file, so a rebuilt cart gets a fresh slot. Changed in SDK v0.2: the sample carts now have ids, so any save made with SDK v0.1 sample carts is not found by v0.2.

### 4.6 Palette credits and licensing
The palette list comes from Lospec. Each palette's author is credited in `docs/PALETTES.md` and `data/palettes.txt`. Lospec's terms and each author's wishes about reuse have not been checked by me; the final list should be checked (or made from your own palettes) before release.

### 4.7 No license chosen yet
Moonboy's own code has **no license file** because that is your decision (the plan says open source and free). Third-party parts keep their licenses: Lua (MIT), SDL2 (zlib), stb (public domain / MIT). Until a license is added, others have no legal right to reuse the code. Common choices: MIT (very permissive) for software; for hardware designs and documents you may want a Creative Commons licence. Tell me which and I will add the files.

## 5. Waveshare questions that still matter for the firmware

From working document v0.2 (unchanged by this version): O-1 to O-4 (power-key chip, behaviour on battery plug-in, software power-off, off-state drain), O-5 (charge current), O-6 and O-7 (spare expander lines, input/interrupt behaviour), O-8 (flash size), O-9 (battery cell data), O-13 (current limit of the LED supply pin) and the new I2S question (4.1).

## 6. Safety notes for builders (first-class requirement)

* Firmware limits LED brightness and switches the LEDs off at low battery, but **that does not replace** correct wiring and a fused, protected battery. Do not publish a build guide until O-2, O-3, O-5 and O-9 are answered.
* Do not rely on the cut-off thresholds above until they are measured with the real battery.
* Never run the LED chain from a pin whose current limit is unknown without measuring (O-13).
