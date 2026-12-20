# Moonboy bring-up: one page (v0.22.0)

Nothing here has been run on a real board. Expected output comes from reading the firmware and the SKU 27690 wiki/schematic/demo, so where reality differs, that difference is the result. Write it down. Anything marked [TO VERIFY] is unverified.

Date: ____________   Board: Waveshare ESP32-S3-Touch-LCD-2.8 (SKU 27690, 240 x 320 ST7789)   Touch: V1 CST328 0x1A / V2 CST3530 0x58

## Stop conditions - decide these before you are tired

| | What you see | What to do |
|---|---|---|
| **STOP** | PSRAM reads 0 in the boot report, or diag page 6 says NONE FOUND. | The build is not configured for the 8 MB part. Nothing below this means anything until it is fixed. |
| **STOP** | Neither 0x1A nor 0x58 answers on the touch bus. | No touch controller. BOOT still works, so the board runs - but do not spend the day testing touch. |

## 0. BEFORE ANY POWER - measure the board, prepare the card

| Step | Result |
|---|---|
| Measure the board: Waveshare lists 73.06 x 50.54 mm. Record what you actually measure (prototype measurement ask). | ____ x ____ mm |
| Fit nothing yet: no LED strip and no button expander for the first run (BOOT = A, hold BOOT = START). | [ ] |
| FAT32 microSD: copy the day-one `carts/` to the card root; insert before boot (optional for board checks). | ____ |
| Battery is fitted LAST. Check cell polarity against J1 (schematic pin 1 = BAT +, pin 2 = GND). | ____ |
| Kit ticked off (docs/BUILD.md section 1): 8-LED strip, boost, MCP23017, SN74AHCT125N, tools. | [ ] |

## 1. BUILD AND FLASH

| Step | Result |
|---|---|
| ESP-IDF 5.5.x.  cd firmware  ->  idf.py set-target esp32s3  ->  idf.py build | app size ____ |
| idf.py -p <PORT> flash monitor   (USB-C is native USB; no CH343P on SKU 27690) | port ____ |
| If flashing fails: hold BOOT, press RESET, try again. | ____ |

## 2. BOOT REPORT - the serial lines that matter

| Step | Result |
|---|---|
| Moonboy firmware 0.22.0           <- must match the build you just flashed | ____ |
| touch bus: CST328 at 0x1A (V1) OR CST3530 at 0x58 (V2)   <- circle which | V1 / V2 |
| PSRAM <n> free of <n>, internal <n> free                 <- 0 means STOP | ____ / ____ |
| SD card mounted: <name>   (or: no usable SD card (...)) | ____ |
| ST7789 ready, landscape 320x240, orientation A | ____ |
| I2S -> PCM5101 at <rate> Hz, data out on GPIO47 | ____ |
| I2C: expect 0x51 (RTC), 0x6B (IMU), 0x7E (wiki), and 0x20 with the expander. Unknown = most interesting line. | ____ |
| battery <n> mV (multimeter ____ mV); battery power hold on / off | ____ mV |

## 3. DIAG - six pages. X = next, Y = back, START held 3 s = leave

| Step | Result |
|---|---|
| 1 SCREEN   TOP arrow at top, amber square top-left; bars ORANGE GREEN BLUE WHITE. Orange looks blue = CONFIG_MB_LCD_SWAP_BYTES; TOP not at top = CONFIG_MB_LCD_ORIENTATION. | [ ] |
| 2 BUTTONS  Every box lights (only BOOT works until the 0x20 expander is fitted); X and Y change the page. | [ ] |
| 3 TOUCH    Cross exactly under the finger; far corner reads 319,239. Mirrored = CONFIG_MB_TOUCH_MIRROR_X / _Y. | [ ] |
| 4 PALETTES All 50 columns present, none black; shades run dark (1) to light (5). | [ ] |
| 5 SOUND    Reads INSTRUMENT 0: Diag Tone and INSTRUMENT 19: NONE; A = twelve notes at once, B = sweep. | [ ] |
| 6 FACTS    PHOTOGRAPH THIS PAGE. PSRAM, touch and screen facts, and BATTERY <n> mV / NOT PRESENT. | [ ] |

## 4. BATTERY AND CHARGING - manual checks, no software task

| Step | Result |
|---|---|
| On battery: hold the power key (GPIO6) while starting; after 100 ms the firmware latches power on GPIO7. On USB it boots regardless. | [ ] |
| Charge check: red LED on while charging, off when full. No charge flag in software. If never on, unplug and check polarity. | [ ] |
| BATTERY / NOT PRESENT reflects a 0 mV reading only; it does not reliably detect an absent cell with USB connected. | [ ] |

## 5. LED STRIP - only after USB boot; 8-LED WS2812B ECO segment (~13.3 cm), 5 V only

| Step | Result |
|---|---|
| Set MT3608-type boost output to 5.0 V with a multimeter BEFORE connecting the strip (rated >= 1 A). | ____ V |
| GPIO18 (J8 pin 11) -> SN74AHCT125N (VCC pin 14 = 5 V, GND pin 7) -> 330-470 ohm -> strip DIN. | [ ] |
| USB: J8 pin 2 VBus 5 V -> strip 5 V + AHCT pin 14. Battery: battery -> boost IN; boost OUT 5 V -> strip 5 V + AHCT pin 14. Common ground. | [ ] |
| NEVER connect strip 5 V to VBus and boost OUT at the same time. NEVER feed boost IN from VBus. | [ ] |
| 8 LEDs: 0.48 A worst case full white, 0.29 A typical ECO, 0.24 A at cap 128; on a 500 mA USB 2.0 port use cap 128. Firmware drives 8 LEDs (TO VERIFY). | [ ] |

## 6. BUTTONS - MCP23017 expander at 0x20 (DECIDED); no direct GPIO buttons

| Step | Result |
|---|---|
| MCP23017: VDD 3V3, GND, SDA GPIO11, SCL GPIO10, A0/A1/A2 GND (0x20). Buttons active-low to GND; internal pull-ups (no external resistors). | [ ] |
| Map (firmware): GPA0-3 Up/Down/Left/Right, GPA4 A, GPA5 B, GPA6 X, GPB0 Y, GPB1 START; no SELECT. No spare GPIO used. | [ ] |

## 7. DAY-ONE CARD, SOUND AND SPEED

| Step | Result |
|---|---|
| DIAGNOSTICS (embedded) then SD carts; SLOPE and STORM are SD samples, not embedded. Games load from SD only, 5 MB max. | [ ] |
| Sound on diag 5: A = twelve notes at once, B = sweep; the boot sound plays on the home screen. | [ ] |
| Monitor line every 240 frames (home / diag / slope / storm): fps ____ core ____ ms present ____ ms | ____ |
| START held 3 s closes the cart and returns home; BOOT held 1.5 s stands in until the expander is fitted. | [ ] |

---

Send back: serial log from reset, this page with notes, photo of diag page 6 FACTS, measured board size.

The long form, with every optional check, is `docs/BRINGUP.md`. What is already settled and what the fallbacks are: `docs/DECISIONS_LEDGER.md`.
