# Moonboy bring-up: one page (v0.22.0)

Nothing here has been run on a real board. Expected output comes from reading the firmware, so where reality differs, that difference is the result. Write it down.

Date: ____________   Board: Waveshare ESP32-S3-Touch-LCD-2.8 (SKU 27690)   Revision: V1 / V2

## Stop conditions - decide these before you are tired

| | What you see | What to do |
|---|---|---|
| **STOP** | PSRAM reads 0 in the boot report, or diag page 6 says NONE FOUND. | The build is not configured for the 8 MB part. Nothing below this means anything until it is fixed. |
| **STOP** | Neither 0x1A nor 0x58 answers on the touch bus. | No touch controller. The buttons still work, so the board runs - but do not spend the day testing touch. |
| **NOTE** | The boot log warns that 3D leaves under 16 KB of internal SRAM. | Expected, decided in advance: write the number down and CARRY ON. This is ruling 2d; the tile sheet moves to PSRAM later. |

## 0. BEFORE ANY POWER - fit the front

| Step | Result |
|---|---|
| Offer the board up to the printed case front. USB-C, microSD, the edge buttons and the antenna keep-out were positioned against the OLD C6 outline. | ____ |
| Measure the board: it should be 73.06 x 50.54 mm. Write what you actually measure. | ____ x ____ mm |
| The 2.8 inch panel and the face are unchanged, so only the edges are in question. | ____ |

## 1. BUILD AND FLASH

| Step | Result |
|---|---|
| ESP-IDF 5.5.4 or 5.5.6.  cd firmware  ->  idf.py set-target esp32s3  ->  idf.py build | app size ____ |
| idf.py -p <PORT> flash monitor      (Ctrl+] leaves the monitor) | port ____ |
| If flashing fails: hold BOOT, press RESET, try again. | ____ |

## 2. BOOT REPORT - the serial lines that matter

| Step | Result |
|---|---|
| Moonboy firmware 0.22.0           <- must match the build you just flashed | ____ |
| touch bus: CST328 at 0x1A (V1) OR CST3530 at 0x58 (V2)   <- circle which | V1 / V2 |
| PSRAM <n> free of <n>, internal <n> free                 <- 0 means STOP | ____ / ____ |
| internal SRAM left after the sheet and screen: <flat>, <3D> | ____ / ____ |
| ST7789 ready, landscape 320x240, orientation A | ____ |
| I2S -> PCM5101 at 22050 Hz, data out on GPIO47 | ____ |
| I2C scan: expect 0x51 (RTC) and 0x6B (IMU). NOT 0x20 yet - the expander is not fitted. | ____ |
| Anything at an address the firmware does not know is the most interesting line on the page. | ____ |

## 3. SPLASH AND MENU

| Step | Result |
|---|---|
| Logo pans down, settles, waves; stars stream right to left; it waits for a button. | [ ] |
| Cart menu appears, text readable and not mirrored. | [ ] |
| BOOT taps move the highlight; BOOT held 0.7 s starts the cart. | [ ] |

## 4. DIAG - six pages. X = next, Y = back, START held 3 s = leave

| Step | Result |
|---|---|
| 1 SCREEN   TOP arrow at the top, amber square top-left, all four border edges visible. | [ ] |
|            Bars read ORANGE GREEN BLUE WHITE. Orange looking blue = CONFIG_MB_LCD_SWAP_BYTES. | [ ] |
|            TOP not at the top = CONFIG_MB_LCD_ORIENTATION. | [ ] |
| 2 BUTTONS  Every box lights. X and Y are tested by the page changing. | [ ] |
| 3 TOUCH    Cross exactly under the finger. Far corner must read 319,239. | [ ] |
|            Mirrored = CONFIG_MB_TOUCH_MIRROR_X / _Y. | [ ] |
| 4 PALETTES All 50 columns present, none black; shades run dark (1) to light (5). | [ ] |
| 5 SOUND    Reads INSTRUMENT 0: Diag Tone and INSTRUMENT 19: NONE. | [ ] |
|            A = twelve notes at once. Count that it is a cluster, not one note.  B = sweep. | [ ] |
| 6 FACTS    PHOTOGRAPH THIS PAGE. Same numbers as step 2, on the screen, with no laptop. | [ ] |

## 5. SPEED - the monitor prints a line every 240 frames

| Step | Result |
|---|---|
| home screen | fps ____  core ____ ms  present ____ ms |
| diag | fps ____  core ____ ms  present ____ ms |
| slope  (most drawing work) | fps ____  core ____ ms  present ____ ms |
| storm  (12 sample voices - this is the voice-count measurement) | fps ____  core ____ ms  present ____ ms |
| Poor frame rate with nothing playing = the Lua heap in PSRAM. Say so; the fallback is decided. | ____ |
| 3D: MOON SLOPE with red/cyan glasses, 3D off then on in Settings. | [ ] |

## 6. LEAVING A CART

| Step | Result |
|---|---|
| START held 3 s closes the cart and returns to the home screen. BOOT held 1.5 s stands in. | [ ] |
| Another cart can be started afterwards. | [ ] |

---

Send back: the whole serial output from reset to the first 240-frame line, this page with your notes, and a photo of diag page 6 FACTS.

The long form, with every optional check, is `docs/BRINGUP.md`. What is already settled and what the fallbacks are: `docs/DECISIONS_LEDGER.md`.
