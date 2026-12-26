# Build readiness: the running open-items list

**Status: open list as of 2026-12-26 (UTC), Round 34. Nothing here has run on a real board.**

This is the one place to look to see what is deliberately still open before the bench day. It
gathers every item that was deliberately left unchanged or reported out of scope in Rounds 28-31,
plus the open rows already recorded in `docs/DECISIONS_LEDGER.md` (AWAITING HARDWARE and
UNASSIGNED), the 12 hardware-day `[TO VERIFY]` items in `docs/BUILD.md` section 8, and the
documented streaming and diag gaps.

## Triggers

| Trigger | Meaning |
|---|---|
| **fix before soldering day** | Resolve before the strip or expander is soldered or wired. None of the current rows has this trigger. |
| **after self-test gate** | Not a safety or bench blocker. Do the item after the device self-test gate is defined and the board passes its first run. |
| **parked feature** | A product idea or a boundary waiting on a later ruling or release; not part of the feature-frozen build. |
| **hardware-day** | Needs the board, a part, or a measurement in hand. |
| **UNASSIGNED** | No trigger fits yet, or the item is a record kept as history. Nobody has decided to act on it. |

## Open items

| Item | File/source | Why it was left | Trigger |
|---|---|---|---|
| Emulator shell window draws only the first four LED positions (`LED_XS[4]`, shell draw loop bound 4); `docs/API.md` says the shell shows four positions | `emu/main.c` (`LED_XS`, shell draw); `docs/API.md`; `docs/LED_DESIGN_SURVEY.md` | Round 30 raised `MB_NUM_LEDS` to 8; Round 31 deliberately left shell geometry unchanged and kept the truthful shell description | after self-test gate |
| STORM cart uses only `ledall()`, never individual LEDs | `sdk/carts/storm/main.lua` | Works as written; individual-LED behaviour in STORM was out of scope of the Round 31 walk fixes | UNASSIGNED |
| `% 4` in `docs/ART_GUIDE.md` is sprite animation frames, not an LED count | `docs/ART_GUIDE.md` | Not an LED bug; Round 31 deliberately left it unchanged | UNASSIGNED |
| Historical "four LEDs" text in ledger history | `docs/DECISIONS_LEDGER.md` (historical rows) | Kept as history; Round 31 left it unchanged | UNASSIGNED |
| `PIN_SPARE_IO` = GPIO15 unassigned | `docs/DECISIONS_LEDGER.md` (UNASSIGNED); firmware pin constants | Only free 12-pin header GPIO left after the LED line takes GPIO18 (GPIO43/44 also free if UART0 is given up); no decision needed yet | UNASSIGNED |
| Wiki I2C `0x7E` device unnamed | `docs/BUILD.md` section 7 (I2C scan); `docs/BRINGUP.md`; `docs/BRINGUP_ONE_PAGE.md` | Waveshare wiki lists `0x7E` as an occupied onboard address but names no device; Round 31 did not guess | hardware-day |
| Battery status read-only; no charging logic in software | `docs/DECISIONS_LEDGER.md` (Round 28 DECIDED); `docs/BUILD.md` | Director ruled battery status read-only and charging hardware-only; the charge LED is the only charge indication | parked feature |
| No power management beyond the boot-time battery latch: no shutdown, sleep or deep-sleep, no long-press menu; the power button is not a power-management feature | `docs/DECISIONS_LEDGER.md` (Round 28 and 28b DECIDED); `docs/HARDWARE_DAY_GAPS.md` | Round 28/28b approved only the boot-time GPIO6/GPIO7 latch; everything else was ruled out of scope | parked feature |
| No case or enclosure work in the prototype round; battery stays loose on the bench | `docs/DECISIONS_LEDGER.md` (Round 29 campaign rules); `docs/HARDWARE_DAY_GAPS.md` | Director ruled bench build first; no enclosure work this round | parked feature |
| Shell openings (USB-C, microSD, edge buttons, antenna keep-out) positioned against the old C6 outline | `docs/DECISIONS_LEDGER.md` (AWAITING HARDWARE); `docs/HARDWARE_DAY_GAPS.md` | Mechanical shell was not remeasured in Round 29; the 2.8-inch face is unchanged | hardware-day |
| `MB_SVOICES` = 12 never measured | `docs/DECISIONS_LEDGER.md` (AWAITING HARDWARE); `docs/HARDWARE_DAY.md` section 7 | Voice count needs STORM on the board; fallback is to lower the voice count first | hardware-day |
| Lua heap in PSRAM (2 MB) unmeasured | `docs/DECISIONS_LEDGER.md` (AWAITING HARDWARE); `docs/HARDWARE_DAY.md` section 2 | Needs board memory readings and frame-rate check; fallback written in the ledger | hardware-day |
| Cart ceiling 5 MB unmeasured | `docs/DECISIONS_LEDGER.md` (AWAITING HARDWARE); `docs/HARDWARE_DAY.md` sections 2 and 7 | No near-5 MB test cart on the day-one card; needs a large-cart load on the board | hardware-day |
| Touch controller revision unknown until boot (CST328 at `0x1A` or CST3530 at `0x58`) | `docs/DECISIONS_LEDGER.md` (AWAITING HARDWARE); `docs/HARDWARE_DAY.md` section 1 | Firmware probes both; board revision is not known until the boot log prints it | hardware-day |
| 60 fps, speaker volume, LED brightness, panel orientation and colour order assumed | `docs/DECISIONS_LEDGER.md` (AWAITING HARDWARE); `docs/HARDWARE_DAY.md` sections 3, 6 and 7 | All need the panel, speaker and strip on the bench | hardware-day |
| SD card read throughput and latency for streaming unmeasured | `docs/DECISIONS_LEDGER.md` (AWAITING HARDWARE); `docs/STREAMING_DESIGN.md`; `docs/HARDWARE_DAY.md` section 9 | Unmeasured; the bench harness is not built yet | hardware-day |
| Streaming measurement harness and emulator slow-card simulator not built | `docs/STREAMING_DESIGN.md`; `docs/HARDWARE_DAY_GAPS.md`; `docs/DECISIONS_LEDGER.md` (AWAITING HARDWARE) | Design only in this tree; no streaming reader or throttle knobs exist | after self-test gate |
| Diag FACTS gaps: no SD card line, no save-slot IO check, no audio output path/rate/volume line | `docs/HARDWARE_DAY_DIAG_READINESS.md` | Passed as proposals only; no diag or firmware change made without an order | after self-test gate |
| Save persistence not tested on hardware (`dots` best score, Settings values) | `docs/HARDWARE_DAY_GAPS.md`; `docs/HARDWARE_DAY.md` section 8 | Needs a power-cycle test on the board | hardware-day |
| Battery/power-key questions open with Waveshare (O-1 to O-5, O-9) and LED current limit open (O-13) | `docs/HARDWARE_DAY.md` section 10; `docs/HARDWARE_DAY_GAPS.md` | Vendor questions and current-limit measurement are not answered in the docs | hardware-day |
| Error sound, sfx 8 reserved and unwritten | `docs/DECISIONS_LEDGER.md` (UNASSIGNED); `docs/CONSOLE_SOUNDS.md` | Director is writing it in Moon Studio; deliberately left untouched | parked feature |
| Physical cartridge not specified | `docs/DECISIONS_LEDGER.md` (UNASSIGNED) | Carts are `.mbc` files on a microSD; no physical cartridge design exists | parked feature |
| Tile budget distinct-block counting has no test with known answers after `moonstudio_budget` retired | `moonstudio/export.c` (`intern()`, tile budget report); `docs/DECISIONS_LEDGER.md` (Round 34 Order 1) | Round 34 Order 1 retired the legacy editor's known-answer budget test (repeated 8x8 blocks cost once: 45/400/0). `moonstudio_export_cart` checks the report line and refuses an over-budget project, but does not assert that repeated blocks are counted once | UNASSIGNED |
| LED event/menu action in Moon Studio | `docs/DECISIONS_LEDGER.md` (Round 34 Order 2 DECIDED direction, NOT BUILT); `docs/LED_ACTION_MEMO.md` | Director ruled 2026-12-26: full customisable LED action system, many actions per scene, in every Moonboy-related editor (beyond the memo's A/B/C fork); direction decided, build is a parked feature under the feature freeze | parked feature |
| Moonbase | `docs/DECISIONS_LEDGER.md` (UNASSIGNED); `docs/MOONBASE_IDEAS.md` | Vision only; not designed until after v1 | parked feature |
| Board dimensions: Waveshare lists 73.06 x 50.54 mm; measure the board and record | `docs/BUILD.md` section 8 item 1 | `[TO VERIFY]`; hardware-day item | hardware-day |
| Board current draw (USB and battery) against the section 4 budget | `docs/BUILD.md` section 8 item 2 | `[TO VERIFY]`; hardware-day item | hardware-day |
| Battery reading vs a multimeter at the cell | `docs/BUILD.md` section 8 item 3; `docs/DECISIONS_LEDGER.md` (AWAITING HARDWARE) | `[TO VERIFY]`; divider/offset is implemented but not measured | hardware-day |
| Actual LED current of the 8-LED strip at cap 128 and full white | `docs/BUILD.md` section 8 item 4 | `[TO VERIFY]`; hardware-day item | hardware-day |
| Boost battery input current higher than output (efficiency unmeasured) | `docs/BUILD.md` section 8 item 5 | `[TO VERIFY]`; hardware-day item | hardware-day |
| MCP23017 breakout RESET pull-up: confirm whether the breakout has its own pull-up | `docs/BUILD.md` section 8 item 6; section 3 table | Datasheet requires external bias; bare chip is tied to 3V3, breakout unknown | hardware-day |
| Strip spool actual LED pitch (nominal 16.7 mm) and cut-pad markings/silkscreen | `docs/BUILD.md` section 8 item 7 | `[TO VERIFY]`; hardware-day item | hardware-day |
| Battery plug polarity vs J1 and the board silkscreen | `docs/BUILD.md` section 8 item 8 | `[TO VERIFY]`; check before plugging the cell in | hardware-day |
| Charge LED on while charging, off when full, including with no battery fitted | `docs/BUILD.md` section 8 item 9 | `[TO VERIFY]`; hardware-day item | hardware-day |
| Battery-only boot: hold the power key to latch power; confirm it stays on | `docs/BUILD.md` section 8 item 10 | `[TO VERIFY]`; hardware-day item | hardware-day |
| Firmware drives all 8 LEDs on the real strip (indices 0 to 7) | `docs/BUILD.md` section 8 item 11; `docs/BRINGUP_ONE_PAGE.md` | `[TO VERIFY]`; emulator checks pass, real strip not fitted yet | hardware-day |
| SD alternate D1/D2 labels on IO15/IO18 if the card slot is ever put in a wider mode | `docs/BUILD.md` section 8 item 12 | `[TO VERIFY]`; schematic and wiki disagree; 1-bit mode is used now | hardware-day |
| Waveshare board connector positions on the build-guide board figure | `docs/BUILD_GUIDE.md` Step 2 figure; `docs/BUILD_GUIDE.pdf` | Nobody has measured connector positions on the board; the figure is labelled not to scale and draws the board outline only. Block diagrams elsewhere are also labelled not to scale | hardware-day (after the board is measured) |
| One-pager footer link to `docs/BUILD_GUIDE.md` | `tools/make_bringup_onepage.py`; `docs/BRINGUP_ONE_PAGE.md` | Round 33 Order 3: adding the build-guide link to the one-page footer made the checklist run 7 pt past the one-page margin, so the one-pager was left unchanged; the link lives in `docs/BUILD.md` and `README.md` | UNASSIGNED |
| `docs/API.md` meta.txt table omits the `screen:` key | `docs/API.md:270`; `core/mb_cart.c:106-112`; `docs/CART_LOADING.md` section 11 | Round 34 Order 4: code reads `screen:` (`320x240` / `160x120`) and `docs/API.md:28` mentions it, but the table at `docs/API.md:270` does not list it; reported not fixed | UNASSIGNED |
| `docs/MANUAL.md` reads as if `meta.txt` is required | `docs/MANUAL.md:179`; `core/mb_cart.c:47`; `host/mb_pack.c:299`; `docs/CART_LOADING.md` section 11 | Round 34 Order 4: code requires only `main.lua` and the packer only warns when `meta.txt` is missing; `docs/API.md:270` calls it Recommended; `docs/MANUAL.md:179` says "the only required file besides `meta.txt`"; reported not fixed | UNASSIGNED |
| `moonstudio/` tree: rename / repurpose to Questboy | `docs/DECISIONS_LEDGER.md` (UNASSIGNED); `docs/EDITORS.md`; `docs/MOONSTUDIO.md` | Round 33 Order 2: Moon Studio is retired as the plan, but no folder, file, symbol, target or format renames while the pause holds; the tree keeps its name and code untouched | UNASSIGNED |

## Rules

- This list is the single place to look to know what is still open before the bench day.
- Every row has a reason and a trigger. Do not add an item without both.
- An item that does not fit a trigger stays **UNASSIGNED**.
- When an item is closed, remove its row here and update the source document and the ledger in the
  same commit.
