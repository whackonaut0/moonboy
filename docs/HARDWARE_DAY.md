# Hardware day: measurement plan

**Status: plan only. Nothing in this document has run on a real board.** Board: Waveshare
ESP32-S3-Touch-LCD-2.8 (SKU 27690); firmware 0.22.0; date: ____________.

Write every threshold down before measuring. Do not change a threshold after seeing a number.
If a measurement fails, use the fallback already chosen in this plan, the streaming design
(`docs/STREAMING_DESIGN.md`) or the ledger (`docs/DECISIONS_LEDGER.md`). Stop conditions come
first. Record the raw value, not only pass/fail.

## Equipment

- Waveshare ESP32-S3-Touch-LCD-2.8 board, its speaker in the speaker socket, USB-C data cable.
- Printed case front and a ruler or calipers (step 0).
- PC with ESP-IDF 5.5.4/5.5.6 and a serial monitor; `cd firmware && idf.py build` ready.
- microSD card formatted FAT32 with the day-one sample card copied to its root
  (`docs/DAY_ONE_CARD.md`; built at `build/day_one_card/carts/`). For the streaming gates,
  a known test file of at least 8 MB and the bench harness described in `docs/STREAMING_DESIGN.md`.
- Optional later, not for the first power-on: MCP23017 button expander and 8-LED WS2812B ECO 5 V strip (SN74AHCT125N shifter, MT3608 boost for battery; see docs/BUILD.md sections 3 and 4)
  (see `docs/BRINGUP.md` safety first). Record what was fitted.
- No battery is needed for first power-on. If a protected LiPo is fitted, follow the safety rules
  in `docs/BRINGUP.md` and never leave charging unattended.

## Bench order

### 0. Physical fit (before any power)

| What | How | Pass / fail threshold (fixed before measuring) | On fail |
|---|---|---|---|
| Shell fit and board size | Offer the board to the printed front. Measure the board. | Board measures 73.06 x 50.54 mm; USB-C, microSD, edge buttons and antenna keep-out clear the printed front. Record the actual size. | Write down the actual size and which opening misses. Do not force the board. The shell was positioned against the old C6 outline; re-measure the S3 outline and report. |

### 1. Boot report and stop conditions

| What | How | Pass / fail threshold (fixed before measuring) | On fail |
|---|---|---|---|
| PSRAM present | Serial boot report: `PSRAM <n> bytes free of <n>, internal <n> free`; diag page 6 FACTS: `PSRAM <n> FREE OF <n>` | PSRAM total and free are non-zero; expected 8 MB part. | **STOP.** If PSRAM reads 0 or diag says NONE FOUND, the build is not configured for the 8 MB part. Nothing below means anything until it is fixed. |
| Touch controller answer | Serial line `touch bus: CST328 at 0x1A (V1 board)` or `CST3530 at 0x58 (V2 board)`; diag FACTS `TOUCH CHIP`. | One of 0x1A or 0x58 answers. Record V1/V2 and the chip name. | **STOP touch testing.** If neither answers, buttons/BOOT still work; do not spend the day on touch. Record the exact error line. |
| Screen and audio init | Serial lines `ST7789 ready, landscape 320x240, orientation A` and `I2S -> PCM5101 at 22050 Hz, data out on GPIO47, volume <n>`. | Both lines appear without an error line. | Record the exact error (`display failed to start`, `audio not available`); continue only with what works. |

### 2. Boot memory report and budgets

The boot-time memory report is the serial lines `free heap ...`, `PSRAM ...`, and
`internal SRAM budget: <n> free now; a game needs <n>` / `internal SRAM left after the sheet and
screen: <flat>`. The 3D squeeze warning threshold and tile-sheet fallback rows were deleted (see
verification below); do not expect or look for them.

| What | How | Pass / fail threshold (fixed before measuring) | On fail |
|---|---|---|---|
| Internal SRAM budget | Read `internal SRAM budget` and `internal SRAM left after the sheet and screen` from serial; compare diag page 6 `SRAM FREE NOW` and `A GAME GETS`. | `A GAME GETS` (`sram_flat`, taken at boot) is at least 0 bytes. A game needs about 335 KB of the 512 KB internal SRAM (tile sheet 256 KB + flags 4 KB + framebuffer 75 KB; DMA strips ~25 KB separate; ESP-IDF ~60 KB estimated). | Record the number. A negative `flat` means the game framebuffer/sheet budget does not fit; stop and report. Do not improvise a PSRAM tile-sheet fallback on the bench. |
| PSRAM budget | Read `PSRAM <free> free of <total>` at boot and with no game running. | PSRAM total is about 8 MB; free after boot leaves room for the 2 MB Lua heap and the 5 MB cart ceiling. Record the ledger arithmetic: 8192 KB - 2048 KB heap - 192 KB map/palettes - ~200 KB IDF/audio/DMA/fragmentation = ~5752 KB; 5 MB cart is 5120 KB. | Record actual values. If a game cannot load or runs out of memory, move the heap and cart ceiling **together**, never one alone; report the arithmetic before changing either. |
| Lua heap as seen by a game | Diag FACTS `LUA HEAP <used> OF <limit>` and serial `lua <n>/<n> B (peak)`. | Limit is 2 MB (2097152 B); a small cart runs without error. | If a cart says out of memory, record the exact message; lower the Lua heap limit (paired with the cart ceiling rule) and report. |

### 3. Display

Diag page 1 SCREEN (X moves pages; START held 3 s leaves; BOOT is the fallback button).

| What | How | Pass / fail threshold (fixed before measuring) | On fail |
|---|---|---|---|
| Orientation, mirror, colour order, edges | Look at diag page 1: TOP arrow at top; text reads left to right; bars read ORANGE, GREEN, BLUE, WHITE; all four border edges and the amber top-left marker are visible. | All checks pass; panel is `320X240`, landscape. | TOP not at the top -> `CONFIG_MB_LCD_ORIENTATION`. Orange looks blue/blue looks brown -> `CONFIG_MB_LCD_SWAP_BYTES`. Rebuild, flash, re-check. Inverted colours or shifted edge: record and report. |

### 4. Buttons, touch and navigation

| What | How | Pass / fail threshold (fixed before measuring) | On fail |
|---|---|---|---|
| Button read-back | Diag page 2 BUTTONS: press every button; its box lights. X and Y change the page. | Every fitted button lights its box; X/Y change pages; START held 3 s leaves. Record if the expander is not fitted. | No box lights -> check MCP23017 at 0x20 and wiring. Without the expander only BOOT works (BOOT = A; hold = START): record that and continue. |
| Touch coordinates | Diag page 3 TOUCH: touch the centre and each corner. | Cross sits under the finger; far corner reads `319,239`. | Mirrored or offset -> `CONFIG_MB_TOUCH_MIRROR_X` / `_Y`, rebuild, re-check. No controller -> stop touch testing (step 1). |
| Launcher controls | On the home screen press LEFT/RIGHT, START/A, Y/gear tap; tap BOOT. | Selection and meter move; START/A launches; Y or gear opens Settings; BOOT tap moves selection; BOOT held 0.7 s starts the selected cart. | Record which control fails; continue with touch if it works, and report. |

### 5. Launcher, SD card and the day-one sample card

Insert the FAT32 day-one card (root has a `carts/` folder; see `docs/DAY_ONE_CARD.md`) before
resetting. The launcher and DIAGNOSTICS are built into the firmware; every game loads from SD.

| What | How | Pass / fail threshold (fixed before measuring) | On fail |
|---|---|---|---|
| SD mount | Serial line `SD card mounted: <name>`; launcher Settings > ABOUT shows `SD CARD IN`. | Card mounts and is named in the log. | `no usable SD card (...)` -> check FAT32 format, card seated, `carts` folder at root; reinsert and reset. Games cannot run without SD: use embedded DIAGNOSTICS to finish board checks and record. |
| Cart list and covers | Home screen with the day-one card: DIAGNOSTICS (embedded) first, then the SD `.mbc` carts; use LEFT/RIGHT. | SD carts are listed with title/author; `cover` (COVER SAMPLE) shows its real cover art; carts without a cover show the dashed placeholder; empty slots stay dark. | Check `.mbc` files are in `/carts` and names are under the limits. Missing cover on the cover sample: record; missing cover elsewhere is expected placeholder. |
| Launch and leave | Launch `slope`, `storm`, `hello`, `cover` and one teaching example; hold START 3 s to leave; launch another. | Every cart starts with no error screen; START held 3 s (or BOOT 1.5 s) returns to home; another cart starts afterwards. | Record the exact error screen/message. BOOT held 1.5 s stands in for START. |
| 5 MB SD cart ceiling | Launch the day-one carts (all well under 5 MB). If a >5 MB `.mbc` is placed on a card, try launching it. | Day-one carts load; an SD cart over 5 MB (`MB_CART_MAX_BYTES`, 5120 KB) is refused with the documented `cart is X KB, this firmware allows 5120 KB` message; games are never embedded. Embedded system carts are exempt under the separate 128 KB guard. | Record the message. If an over-5 MB cart runs or crashes instead of a clean refusal, stop and report the firmware guard failure. |

### 6. Sound output path and voices

| What | How | Pass / fail threshold (fixed before measuring) | On fail |
|---|---|---|---|
| Soundfont swap and output | Diag page 5 SOUND: check `INSTRUMENT 0: Diag Tone` and `INSTRUMENT 19: NONE`; press A (twelve-note cluster) and B (sweep). Boot line `I2S -> PCM5101 ...`. Boot sound plays on home. | Both instrument labels correct; A is twelve notes at once, not one; B sweeps; boot sound plays; no loud clicks, hiss, crackle or dropouts. Volume comfortable. | Silence: check speaker is in the board's speaker socket; audio is I2S straight to PCM5101 on BCLK GPIO48, LRCK GPIO38, DOUT GPIO47; there is no codec to configure. Record what was silent. Crackle/dropouts: record and use the voice-count fallback in step 7. |

### 7. Speed, voice count and memory under load

Let each run for about 4 seconds. Record the serial line every 240 frames:
`240 frames in ... ms (... fps); core ... ms, present ... ms per frame; lua ... B (peak); free heap ... (min ...)`.

| Cart | fps | core ms | present ms | Lua bytes | free heap min |
|---|---|---|---|---|---|
| home screen (launcher) | | | | | |
| diag | | | | | |
| slope (most drawing work) | | | | | |
| storm (12 sample voices) | | | | | |

| What | How | Pass / fail threshold (fixed before measuring) | On fail |
|---|---|---|---|
| Frame rate | Read the four rows above; watch STORM (12 sample voices) and the home screen with nothing playing. | 60 fps is the documented target/default (`setfps(30)` remains a per-cart option). Record actual fps and times; note any cart that cannot hold 60. | STORM with 12 voices slows: lower `MB_SVOICES` first — the 22050 Hz audio rate is fixed, so the voice count moves first. Poor frame rate with nothing playing: move the Lua heap from PSRAM to internal SRAM (~300 KB free after framebuffer) and spill only cart data to PSRAM. Record every change. |
| Large-cart PSRAM line | Load a cart near the 5 MB ceiling and read the PSRAM free line. | A near-5 MB cart loads and runs with PSRAM free still positive; 5 MB + 2 MB heap are one decision. | Move the cart ceiling **with** the heap, never alone; redo the PSRAM arithmetic and report. (No near-5 MB test cart is on the day-one card yet; see known gaps.) |

### 8. Save persistence

| What | How | Pass / fail threshold (fixed before measuring) | On fail |
|---|---|---|---|
| Save slot and settings | Run `dots` (from the day-one card), collect at least one dot so `BEST` saves; leave the cart, power-cycle the board, relaunch `dots`. Also change a Settings value (volume/theme/font), wait 1 s for the save, power-cycle. | Saved `BEST` survives the power cycle; the changed setting is still selected. | Record the failure and exact value. Check the cart has an `id:` in `meta.txt` (dots uses its file checksum if no id, so use the same cart file); report the NVS/save failure. |

### 9. SD streaming gates (pre-agreed; all must pass)

This is the `docs/STREAMING_DESIGN.md` section 5 measurement: one known file of at least 8 MB
read from the SD card in 4 KB and 16 KB blocks, with the display running and audio playing, over
60 s. Log sustained throughput, per-read latency (p50, p95, max), stalls over 20 ms (count and
length), and time to report an error after the card is pulled.

| Gate | Pass threshold (fixed in advance) | If it fails |
|---|---|---|
| Sustained sequential read | **≥ 512 KB/s** over ≥ 8 MB | No streaming release on that card. Lower scope first: fewer simultaneous streamed voices (start at 2), lower sample rate for streamed audio, preload loops into RAM; re-measure. If still failing, defer streaming. The non-streaming 5 MB cart path stays the shipping path. |
| p95 single 4 KB read latency | **≤ 15 ms** | Same fallback order. Record p50, p95 and max; do not change the gate after seeing the number. |
| Maximum single read over 60 s | **≤ 50 ms** | Same fallback order. Record the longest stall and stall count/length over 20 ms. |
| Card removal error time | **≤ 500 ms** | Same fallback order. A removed card must fail visibly, not hang. Bounded retries (at most 2) are the design; no streaming build ships on an unmeasured card. |

**Harness status:** the streaming measurement image/harness and the emulator's pessimistic
slow-card simulator are **design-only** in this tree (see `docs/HARDWARE_DAY_GAPS.md`). They must
be built and ordered before this row can be measured; do not substitute a stopwatch guess.

### 10. Optional open items (record only; no bench decision)

| What | How | Expected / threshold | On fail / note |
|---|---|---|---|
| I2C scan, battery, LEDs | Boot report I2C scan; battery line; LED strip if fitted. | 0x51 RTC, 0x6B IMU and 0x7E (Waveshare wiki lists 0x7E as an occupied onboard address; device unnamed) expected; 0x20 only if the expander is fitted; battery `battery <n> mV` or `battery not present (0 mV)` (`no battery reading on this board` if the ADC fails); LEDs off unless fitted. | Record unknown addresses. Battery/power-key questions remain open with Waveshare (O-1..O-5, O-9); LED current limit open (O-13). No fallback decided for the battery reading. **On battery, hold the power key while booting** - the firmware drives GPIO7 high to latch power when GPIO6 reads low after 100 ms (Waveshare demo `PWR_Init`, `PWR_Key.c` lines 50-58). On USB no key is needed. The boot hold is NOT power management: no shutdown, no sleep, no charge logic |

## Boot-time memory report verification (3D squeeze deleted)

Verified 2026-12-17 at this tip:

- `firmware/main/main.c` `hardware_report()` prints free heap, PSRAM free/total, internal free,
  `internal SRAM budget: <n> free now; a game needs <n>` and `internal SRAM left after the sheet
  and screen: <flat>`. It has no 3D warning threshold and no tile-sheet fallback row.
- `tools/make_bringup_onepage.py` has no `NOTE` row and no 3D line. For comparison, the version
  before commit `94ba9e2` had a `NOTE` row ("The boot log warns that 3D leaves under 16 KB of
  internal SRAM") and 3D checks; the current generator and `docs/BRINGUP_ONE_PAGE.md` have none.
- `docs/BRINGUP.md`, `docs/BRINGUP_ONE_PAGE.md`, `docs/MANUAL.md` and `tools/make_bringup_onepage.py`
  contain no 3D/anaglyph/stereo/squeeze checklist line. The only remaining mentions in the tree
  are the ledger's historical "3D anaglyph removal" row and a non-3D comment in `firmware/main/hal.h`
  saying the 8 MB board does not squeeze a game.
- Evidence log: `/c/tmp/r16_boot_memory_report_check.log`.

## Slow-card simulator dry run

The emulator has no SD throttle implementation: `sd_read_kbps`, `sd_latency_ms`, `sd_jitter_pct`,
`sd_spike_every`, `sd_spike_ms`, `sd_seed`, `sd_log_stalls` exist only as proposed knobs in
`docs/STREAMING_DESIGN.md`; those names do not occur in `emu/`, `core/`, `firmware/` or `tools/`.
No streaming reader exists either. A dry run against the simulator therefore cannot be run in
this tree, and its absence is recorded in the known-gaps sheet rather than hidden.
