# Device self-test gate

**Status: the single pass/fail checklist the bench runs, Round 32 Task 3, 2026-12-19 (UTC).
Nothing here has run on a real board.**

Use this gate to decide whether the firmware is ready for the bench. Each row is one named check
with a pass condition and the evidence source. Where an emulator test or existing script covers
the row, the test or script is named. Where the check needs the board, the row is marked
**HARDWARE-DAY**. A row with neither is listed under **Gaps** below and is not given invented
coverage.

STOP conditions: **PSRAM reads 0** (or diag FACTS says NONE FOUND), or **neither touch address
answers** (0x1A or 0x58). Stop that part of the bench and record the exact line.

## Gate table

| Subsystem | Named check | Pass condition | Evidence source | Coverage |
|---|---|---|---|---|
| Screen: ST7789, 240 x 320 panel, 320 x 240 landscape | G1: diag pages render and screen facts are right | Emulator: all six diag pages draw and the cart stays running; the FACTS screenshot is 320 x 240. Hardware: diag page 1 shows TOP arrow at the top, text left to right, bars ORANGE GREEN BLUE WHITE, all four border edges and the amber top-left marker. | Emulator: `diag_cart` (`tools/check_diag_cart.sh`), `system_cart_runs` (`tools/check_system_cart_runs.sh`), `sample_carts` (`tools/check_examples.sh`). HARDWARE-DAY: `docs/HARDWARE_DAY.md` section 3. | Emulator + HARDWARE-DAY |
| Touch: CST328 at 0x1A; 0x58 = V2 (CST3530) | G2: touch bus answers; diag page 3 TOUCH coordinates | Boot log prints `touch bus: CST328 at 0x1A (V1 board)` or `touch bus: CST3530 at 0x58 (V2 board)`; record V1/V2. **STOP if neither answers.** Diag page 3: cross sits under the finger; far corner reads 319,239. | Emulator: `firmware_helpers` (`mbfw_cst328_parse`, `mbfw_cst3530_parse`, `mbfw_touch_to_game`), `core` (`test_touch`), `system_cart_runs` (touch runs: side panel, settings). HARDWARE-DAY: `docs/HARDWARE_DAY.md` section 1 (STOP) and section 4. | Parse/mapping emulator; real controller HARDWARE-DAY |
| Buttons via MCP23017 expander at 0x20 (9 buttons; no SELECT); fallback BOOT = A when absent | G3: diag page 2 lights each button box; fallback BOOT navigates and launches | Hardware: every one of UP, DOWN, LEFT, RIGHT, A, B, X, Y, START lights its box on diag page 2; X/Y change the page; START held 3 s leaves. If the expander is not fitted, BOOT = A and BOOT held = START still navigate and launch. | Emulator: `firmware_helpers` (`mbfw_buttons_from_mcp`: all 9 map, spare bits ignored), `system_cart_runs` (button input scenes), `launcher_edges` (`tools/check_launcher_edges.sh`), `diag_cart` (page walk). HARDWARE-DAY: `docs/HARDWARE_DAY.md` section 4; fallback in `docs/BUILD.md` section 2 and `docs/BRINGUP_ONE_PAGE.md`. | Map and input emulator; MCP23017 wiring and each box HARDWARE-DAY. Per-button box lighting is not scripted |
| LED strip: 8 LEDs, walk 0..7, ledall, brightness; power states USB VBus vs MT3608 boost | G4: LED walks address all 8 and brightness is capped; real strip shows all 8 | Emulator: diag LED walk lights mask 0xFF; slope LED walk covers all eight LEDs; home LED indicator addresses 0xFF and lights only LED 0; `MB_NUM_LEDS == 8`, GRB conversion covers LEDs 0..7, brightness cap clamped, `led(4)` valid and `led(8)` a Lua error. Hardware: strip lights all 8 LEDs, `ledall` works, cap 128 works; USB uses J8 pin 2 VBus 5 V; battery uses MT3608 boost output set to 5.0 V with a multimeter before connecting; never connect both at once. | Emulator: `diag_cart`, `sample_carts` (slope LED check), `system_cart` (`tools/check_system_cart.sh`), `firmware_helpers`, `core`. HARDWARE-DAY: `docs/BUILD.md` section 8 items 4, 5, 7, 11; `docs/BUILD.md` section 4 and `docs/BRINGUP_ONE_PAGE.md` step 5; `docs/HARDWARE_DAY.md` section 10. | Emulator + HARDWARE-DAY |
| Sound: PCM5101 / APA2068 speaker output and volume knob | G5: diag page 5 SOUND plays 12 notes and sweep; speaker is audible; volume knob changes level | Emulator: 12 of 12 voices in the chord sound. Boot line `I2S -> PCM5101 at 22050 Hz, data out on GPIO47, volume <n>` (not `audio not available`). Diag page 5 reads `INSTRUMENT 0: Diag Tone` and `INSTRUMENT 19: NONE`; A is twelve notes at once, B sweeps; boot sound plays; no clicks, hiss or dropouts. Volume knob changes the level and is comfortable. | Emulator: `diag_cart` (12-voice spectral check), `bank_pitch`, `cart_soundfont`, `soundbank_current`, `moonstudio_sound_audible`, `sample_carts`. HARDWARE-DAY: `docs/HARDWARE_DAY.md` section 1 (audio init) and section 6; `docs/HARDWARE_DAY_GAPS.md` item 7. | Speaker and output path HARDWARE-DAY; volume knob manual only, see Gaps |
| SD card: SDMMC 1-bit, CLK GPIO14, CMD GPIO17, D0 GPIO16 | G6: SD card mounts, carts list, a cart is read and launched | Boot log prints `SD card mounted: <name>` (or `no usable SD card (...)`); launcher Settings > ABOUT shows `SD CARD IN`; day-one card lists DIAGNOSTICS first, then SD carts with titles and covers/placeholders; slope, storm, hello, cover and a teaching example launch; START held 3 s returns home; a cart over 5 MB is refused with the documented message. | Emulator: `launcher_edges`, `system_cart_runs`, `sample_carts`, `firmware_carts`, `firmware_helpers` (`mbfw_sd_cart_check` 5 MB ceiling). HARDWARE-DAY: `docs/HARDWARE_DAY.md` section 5 and section 9. | Cart handling emulator; real SDMMC mount/read HARDWARE-DAY |
| PSRAM 8 MB | G7: PSRAM present; memory budgets | Boot line `PSRAM <n> bytes free of <n>, internal <n> free` has non-zero total and free, total about 8 MB; diag page 6 FACTS shows `PSRAM <n> FREE OF <n>`. **STOP if PSRAM reads 0 or FACTS says NONE FOUND.** `A GAME GETS` is at least 0. | Emulator: `core` (`test_hwinfo` stubs the hwinfo fields; it does not model the real 8 MB part). HARDWARE-DAY: `docs/HARDWARE_DAY.md` section 1 (STOP) and section 2. | HARDWARE-DAY only for the real part and the STOP path |
| IMU QMI8658 at 0x6B, RTC PCF85063 at 0x51 | G8: I2C scan shows the expected devices | Boot log I2C scan shows 0x51 `(PCF85063 RTC, expected)` and 0x6B `(QMI8658 IMU, expected)`, plus 0x7E (Waveshare wiki lists it as occupied; firmware names no device), and 0x20 `(MCP23017 button expander, ours)` only if the expander is fitted. | HARDWARE-DAY: `docs/HARDWARE_DAY.md` section 10; `docs/BUILD.md` section 7; boot scan in `firmware/main/main.c` `hardware_report()`. No emulator I2C model or test exists. | HARDWARE-DAY only |
| Battery: boot on battery with power-key hold, voltage vs multimeter, charge LED | G9: battery boot latches, reading matches multimeter, charge LED behaves | On battery, hold the power key while starting; the firmware latches power on GPIO7 after 100 ms and the board stays on. Boot log `battery <n> mV` (or `battery not present (0 mV)`) agrees with a multimeter at the cell. Red charge LED is on while charging and off when full, including with no battery fitted. Battery plug polarity is checked against J1 before plugging in. | Emulator: `diag_cart` (`hwinfo().battery_mv` follows `--battery`), `firmware_helpers` (`mbfw_battery_mv` formula, `mbfw_battery_latch_on` helper). HARDWARE-DAY: `docs/BUILD.md` section 8 items 3, 8, 9, 10; `docs/HARDWARE_DAY.md` section 10. | Emulator read path; real latch, cell voltage, polarity and charge LED HARDWARE-DAY |
| Other: diag FACTS battery line | G10: FACTS page shows the battery value, not a blank | Emulator: FACTS value column has ink for `--battery 3710` and for `--battery 0`, and the two screens differ. Hardware: diag page 6 shows `BATTERY <n> mV` or `NOT PRESENT` and is photographed. | Emulator: `diag_cart` (`tools/check_diag_cart.sh` battery row screenshot check). HARDWARE-DAY: `docs/HARDWARE_DAY.md` section 2 and section 10; `docs/BRINGUP_ONE_PAGE.md` step 3 page 6. | Emulator + HARDWARE-DAY |
| Other: firmware boot log lines | G11: boot report lines appear without errors | Boot log prints `Moonboy firmware <version>`, the touch bus line, `PSRAM ...`, `SD card mounted: ...`, `ST7789 ready, landscape 320x240, orientation A`, `I2S -> PCM5101 ...`, I2C scan, battery line, free heap and internal SRAM budget lines; record them for the bench record. | HARDWARE-DAY: `docs/HARDWARE_DAY.md` sections 1 and 2; expected lines in `docs/BUILD.md` section 7 and `docs/BRINGUP_ONE_PAGE.md` step 2. Source-side checks: `version_matches` (VERSION vs `MB_VERSION_STR`), `firmware_carts`, `firmware_helpers`. No CI test parses the firmware boot log. | HARDWARE-DAY only for the real log |

## Gaps found (reported, not fixed in this round)

1. **Volume knob:** no emulator test and no named hardware-day item cover it. The only source
   is the wiring note in `docs/BUILD.md` section 2 (analog, APA2068 VOLUME pin 7, pin 8 to GND;
   not a GPIO). G5 lists the manual bench check; it needs a hardware-day item if the Director
   wants it tracked.
2. **Diag page 2 per-button box lighting:** the emulator tests the MCP23017 button map in
   `firmware_helpers` and button-driven navigation, but no script presses every one of the 9
   buttons on diag page 2 and checks that each box lights. HARDWARE-DAY covers the real check.
3. **PSRAM = 0 STOP path:** no emulator test drives the STOP text or a zero-PSRAM board. The
   check is HARDWARE-DAY only.
4. **I2C scan and the 0x51/0x6B/0x7E/0x20 devices:** no emulator I2C model or test exists;
   presence is HARDWARE-DAY only.
5. **Real SDMMC, touch controller, MCP23017 and battery hardware paths:** the emulator tests
   the cart and firmware-helper logic, not the real board interfaces. Those are HARDWARE-DAY.
6. **Firmware boot log lines:** no CI test parses the board log; only the source-side version
   and embedded-cart checks exist. The boot lines are HARDWARE-DAY.

## Existing test map

- `diag_cart` (`tools/check_diag_cart.sh`): walks all six diag pages, checks the FACTS battery
  row, the diag LED walk (all 8 LEDs), and 12 of 12 voices.
- `sample_carts` (`tools/check_examples.sh`): runs every SDK example and sample cart headless,
  including the slope LED walk (all 8 LEDs) and hello export/run.
- `system_cart` (`tools/check_system_cart.sh`) and `system_cart_runs`
  (`tools/check_system_cart_runs.sh`): embedded home screen matches its source, home LED
  indicator, and home/touch/button scenes.
- `firmware_helpers` (`tests/test_fw_pure.c`): MCP23017 button map, battery formula, battery
  latch helper, LED byte order/cap/count, touch parsing and mapping, SD 5 MB ceiling.
- `core` (`tests/test_core.c`): Lua API and `hwinfo()` read-only fields with a stub,
  `led`/`ledall`, `touch`, audio, system API.
- `launcher_edges`, `firmware_carts`, `version_matches`, `bank_pitch`, `cart_soundfont`,
  `soundbank_current`, `moonstudio_sound_audible`: launcher library shapes, embedded cart
  freshness, version match, pitch, soundfont and sound checks.
