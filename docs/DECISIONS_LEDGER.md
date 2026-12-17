# The ledger — what is decided, what waits for hardware, what is nobody's yet

One page, kept current, so bring-up day does not start by reading a year of commit messages.

Three states and nothing in between:

| | |
|---|---|
| **DECIDED** | settled and built. Changing it is a new decision with a reason. |
| **AWAITING HARDWARE** | the design is chosen; a measurement on a real board confirms or breaks it. The fallback is written down *before* the measurement, so nobody improvises on a bench at midnight. |
| **UNASSIGNED** | nobody has decided. Not a bug, not an oversight — just open. |

Last reviewed: **2026-12-17 (UTC)**, at v0.22.0. Nothing in here has run on a real board.

Dates here are UTC, which is what GitHub and CI show. Worth stating: v0.22.0 was committed at 23:23 on the 14th in US Eastern time, so a local clock and this line disagree by a day. The footer below applies to this line too.

---

## DECIDED

| What | Value | Where | Note |
|---|---|---|---|
| Board | Waveshare ESP32-S3-Touch-LCD-2.8, SKU 27690 | CONSTITUTION §2 | ESP32-S3R8, 8 MB PSRAM, 16 MB flash, PCM5101 DAC, CST328/CST3530 touch, 73.06 × 50.54 mm. Changed from the C6 on 2026-12-14 |
| Screen | 320 × 240 | `MB_SCREEN_W/H` | A cart may ask for 160 × 120 |
| Palettes | 50 × 5 shades, fixed in the console | CONSTITUTION §4.3 | A game may not define colours. This is the charm |
| Audio output rate | 22050 Hz | ruling 2b | Output and mixing rate only; each sample carries its own, so samples are stored at 16000 where the top octave is not needed |
| Built-in instruments | 3 — Harp (6), Marimba (19), Vibraphone (20), 130.8 KB | ruling 2 | `const` in flash, read in place, no RAM. Numbers never renumbered |
| Game instruments | carried by the cart, `bank.mbsf` | `claude/cart-soundfont-spec.md` | Proven end to end by `cart_brings_its_own_sound` |
| Cart ceiling | **5 MB** | ruling 2c | **Paired with the Lua heap. Never move one alone** |
| Lua heap | **2 MB**, in PSRAM | ruling 2c | ~20× what a large game measured; it catches a runaway |
| Cart blob allocation | `MALLOC_CAP_SPIRAM` above 64 KB | `carts.c` | Was letting the allocator choose, which was a config-dependent crash |
| Memory split | framebuffer and tile sheet internal, map and cart in PSRAM | `main.c` | `mb_set_allocators` — written during the board migration and never actually installed until now |
| Launcher resolution | 320 × 240, composition scaled | `system/meta.txt` | Same layout as approved at 160 × 120, which stays byte-identical |
| Launcher redesign | **Director's launcher v1.1, layout locked, sprites pending** | `system/main.lua` | Director order 2026-12-16. 320×240 black-dominant; slim dark status strip with grayscale placeholder glyphs; three portrait panels with thick gray frames; center panel = selected cart's cover art, left and right panels = its neighbours' covers, empty slots stay dark; cart without a cover shows a dashed-frame placeholder; segmented white-on-black selector meter and arrows; full-width light info panel with title and author. LEFT/RIGHT navigates; START or A launches; Y or gear tap opens Settings (VOLUME, BRIGHTNESS, LEDS, THEME, FONT, CREDITS, ABOUT). No splash, animations or transitions. Grayscale uses the live palette (no fixed palette is neutral); all placeholder coordinates and drawing helpers stay isolated in one clearly marked section for the Director's future sprite art. **Amended 2026-12-16:** v1's solid-red center panel was a placeholder marker, not the design; removed. Cover art drives the panels (see Cover art row) |
| Launcher cover art | optional `cover.png`, at most 64×96 px, indexed like `sheet.png`/`icon.png` | `docs/API.md` §12, `host/mb_pack.c`, `apollo/cover.c` | Director order 2026-12-16. Packed into the cart as `cover.bin` (3,072 B, 4bpp high nibble first, 0 = transparent, 1..5 = cart palette shades). Smaller covers are centred; larger ones are refused. A cart without `cover.png` works unchanged and renders the dashed placeholder. The exporter copies `cover.png` from beside the project file and removes a stale one in the output folder. Cover-picker delivered 2026-12-16 (Order 4): the ART tab has a PROJECT COVER box; drop a PNG on it to import/refresh `cover.png` beside the project, oversized images are refused with a plain message, non-guide greys warn like ART but are allowed, the cover shows in the project, and export pass-through is unchanged |
| No tool attribution anywhere | permanent standing rule | repo, history, docs, metadata, messages | Director ruling 2026-12-16. No tool attribution in commit footers, code comments, docs, metadata or messages; if unsure whether something counts, it counts. All commits that carried tool footers were rewritten by force-push with identical trees, authors and dates: the two named commits (`38c936a`, `1dff80c`) became `123584f`, `ca9b03f`, and 144 older commits had the same footer lines removed; the remote log now has no attribution footer text. Author-email purge 2026-12-16 rewrote 177 commits whose author/committer was `@noreply.anthropic.com` to Gremlincode (155 had both lines), new head `300c9dc`; all-refs grep clean |
| History surgery | **Explicit-order-only, per operation** | git history on the remote | Director ruling 2026-12-16. Rewriting, amending or force-pushing anything already on the remote needs the Director's explicit authorization for that specific operation, every time, no matter how small; one-time authorizations are per-operation, never per-class; if unsure whether it counts, it counts |
| Task #79 fallback inventory | Phase B complete: 60 SAFE sites fixed in two batches; 35 KEEP documented as intended; 4 FOOTGUN documented; `fps` and faction `start` fixed | `docs/TASK79_FALLBACK_INVENTORY.md`, `tools/check_fallbacks.py` | Director order 2026-12-16. Batch 1 (`d5fed6f`) and batch 2 (`bab976c`) verified red then green with minimal carts. `2c3c442` exports explicit `fps=0` (30 fps) and faction `start=0` (Hostile), engine reads `f.start`; missing fps stays 60. `4dda0e6` adds ctest `apollo_engine2_fallbacks`, which expects exactly the 33 KEEP + 4 FOOTGUN + fps engine-read sites (38 occurrences) and the exporter's two explicit-zero pass-throughs |
| Launcher embedded-cap exemption | **INTENDED:** `system.mbc` loads via `carts_system`, not `carts_load`, and is exempt from `CONFIG_MB_SYSTEM_CART_MAX_KB` by design — it is firmware, not a guest | `firmware/main/carts.c`, `firmware/main/main.c` | Recorded 2026-12-16 by Director order. The 128 KB embedded-system-cart guard is not a game-cart limit; games load from SD only and use the 5 MB `MB_CART_MAX_BYTES` ceiling |
| 3D anaglyph removal | **Removed entirely; no traces, no stubs.** `stereo()`, `depth()`, the 3D setting, `sram_3d`, the second framebuffer, F3 and `--3d` cease to exist | core, emu, firmware, SDK, docs, tests, tools | Director order 2026-12-16. Core, hosts, firmware, Apollo data and export, SDK examples and diagnostics, docs and generators were cleaned boundary by boundary; the old launcher died with the rebuild. Historical ledger rows and CHANGELOG are retained as history |
| Binary format readers | must have a canonical-bytes test | LLM_GUIDE §13 | Structure passing is not the same as reading it right |
| Diagnostic API `hwinfo()` | read-only facts: SRAM, PSRAM, touch chip, cart size, Lua heap, screen | LLM_GUIDE §10, `core/mb_lua.c` | Approved 2026-12-14, narrowly: facts, not permissions. A fresh table each call, nothing read back, so a cart cannot write through it. Desktop hosts report `hardware = false` rather than zeros. **No other new cart API without asking first** |
| Project handed to a new team | Freebuff implements, Lumo + manages and audits, Gremlincode directs | `handoff/` | Decided 2026-12-15. The separation is the point: the director owns the product, the auditor checks claims, the implementer proposes and does not decide. `handoff/GOVERNANCE.md` is the whole arrangement |
| CI must be green on all four jobs | linux (with sanitizers), windows, android, firmware | `.github/workflows` | Three failures were found on 2026-12-15 that all predated this session: a 2.3 MB leak under LeakSanitizer, MSYS paths handed to native Windows binaries, and artifact storage full. A local `ctest` does not run the sanitizer build, so "all green" locally said nothing about CI |
| Artifact-storage quota | cleared; uploads work | run 49866119221 on `fc080ed` | Confirmed 2026-12-16: all four jobs and all artifact uploads succeeded. Closes the open question in `handoff/STATE_OF_PLAY.md` |
| A field that is not set reads as zero | engine and exporter alike | `apollo/engine2.lua` | Already the cart format's contract; the engine broke it in one place and a hand-written project died on frame one. Moonside Editor writes every field when it saves, so only a minimal project reaches it. Found 2026-12-15 by writing one |
| Touch is scaled to the cart's screen | `mbfw_touch_to_game` takes `screen_w/h` | `mb_fw_pure.c` | The firmware mapped the panel to 320 × 240 whatever the cart asked for, so a 160 × 120 cart's touch died outside the top-left quarter — on the board only, since the emulator always scaled correctly. Found 2026-12-14 |
| Editor name | **Moonside Editor** (was Apollo Editor) | `README.md`, `docs/MANUAL.md`, `apollo/brand.c` and other visible strings | Decided by the Director, 2026-12-16. Rename is split: Pass 1 (this change) renames visible strings only — window title, splash, tooltips, and the documents including generated PDFs. Internal identifiers (`apollo2` executable, `engine2.lua` paths, file formats such as `.apollo`, the `claude/` directory) stay until a separate Pass 2 |
| Games load from the SD card only | Games are never built into the firmware. Embedded carts are system software (the launcher and the diagnostics cart), not games. The 128 KB firmware setting is not a game-size rule. **Amended 2026-12-16:** the SD-cart cap is the documented 5 MB (`MB_CART_MAX_BYTES`); the embedded-system-cart guard is a separate setting, `CONFIG_MB_SYSTEM_CART_MAX_KB` (default 128 KB) | Director ruling, 2026-12-16 | Reason: the Director ruled games load from SD only; embedded carts are system software, not games. Amendment (firmware cap fix): docs promised 5 MB; firmware enforced 128 KB — a 40x divergence caught by the doc sweep. `carts.c` now checks SD carts with `mbfw_sd_cart_check` against `MB_CART_MAX_BYTES` and embedded system carts with `mbfw_system_cart_check` against `CONFIG_MB_SYSTEM_CART_MAX_KB`; the old `CONFIG_MB_CART_MAX_KB` (default 128 KB) is removed. Amendment 2 (no embedded games): no games ship embedded; the two former embedded games become SD-distributed samples. `firmware/main/carts.c` and `firmware/main/CMakeLists.txt` now embed only the launcher and DIAGNOSTICS; `slope.mbc` and `storm.mbc` are removed from the firmware image and remain in `sdk/carts` |
| Director persona | **Gremlincode** makes the tools; **whackonaut** makes the games | docs, `handoff/GOVERNANCE.md`, `CONSTITUTION.md` | Director ruling 2026-12-16. Every doc now names the Director Gremlincode; the old personal name is gone from the repo. Reason: gremlincode makes the tools; whackonaut makes the games; no personal names in the repo. References to the whackonaut account (repos, URLs, packages) stay untouched, and the `claude/` directory stays frozen until the Director's pre-release decision |
| Unlimited-size games via SD streaming (product vision) | Design now, full build after hardware day. Games of any size (for example 2 GB) and up to 1,000 instruments supported by streaming; the fixed on-screen limits (colours, screen, voices) do not change | Director ruling, 2026-12-16; `docs/STREAMING_DESIGN.md` | Reason: developers should be able to make any game they want. Design only this round; nothing built; no hardware measurement yet |
| Newcomer path from a distribution bundle | **Documented in `docs/NEWCOMER.md`**, linked from `README.md`: bundle versus source, the build directory is created by `cmake` and not shipped, tested first-day commands for each shape, and the Windows test count | `docs/NEWCOMER.md`, `README.md` | Director order 2026-12-17 (the 2026-12-16 finding, approved at commit review). Reason: the newcomer path was written as if every checkout is a built-from-source repo, but the bundle ships prebuilt `windows/` and `linux/` binaries and no `build-linux/`. Windows `ctest` registers 34 of 41 tests at this tree (30 of 37 in the 0.22.0 bundle) because `emu/CMakeLists.txt` gates 7 tests on UNIX; the 7 names and their hand-run MSYS2 commands are in `docs/NEWCOMER.md`. `bringup_onepage` now registers against the Python interpreter CMake finds (`4a87969`), so it cannot fail for a missing shell `python3` alias |
| Platformer engine — Director rulings and build approval | **Approved all three phases; four rulings dated 2026-12-17 (UTC).** (1) Hybrid keep-zero: explicit zero survives export for `gravity_on`, `coyote`, `var_jump`, `jump`; missing key uses default; safe defaults `gravity=0.35`, `fall_max=8`, `jumps=1`. (2) Side-on A jumps, B runs; UP/DOWN only when `gravity_on=0`; no new binding field. (3) Enemies/actors/mounts stay player-only v1 (known limitation). (4) Build in three phases with break-it-watch-it-fail proofs and a byte-identical top-down frame trace after every phase. | `docs/PLATFORMER_DESIGN.md`, `apollo/engine2.lua`, `apollo/export.c` | Reason: the last large gap in the console's engine. Scope firewall: no slopes, ladders, moving platforms, enemy gravity, pushables or new cart API. Design resolution table marked RESOLVED 2026-12-17 |
| Platformer Phase 1 — movement | **Complete.** Side-on branch behind `view=1`: gravity, jump/jumps/var_jump/coyote/fall_max/gravity_on, horizontal walk/run, solid collision with 4 px substeps, hybrid keep-zero defaults; top-down path untouched; `runtime_platformer`, `topdown_trace` and in-process `runtime_combat` guards | `apollo/engine2.lua`, `tests/engine_test.c`, `tools/check_platformer.py`, `tools/check_topdown_trace.py` | Phase 1 of Director ruling 4, 2026-12-17. Red proof `/c/tmp/r15_phase1_red.log` (0 passed, 12 failed); green `/c/tmp/r15_phase1_green.log` (12 passed); top-down trace byte-identical `/c/tmp/r15_trace_after_phase1.log`; `runtime_combat` `/c/tmp/r15_runtime_combat.log` |
| Platformer Ruling 1 — action-block parity, authored buttons, player remap menu | **Complete.** Side-on runs the shared top-down action block: talk/attack/mount, use/craft/plant/seed, quick slots; A stays jump. Bindings are game settings (`btn_jump`, `btn_run`, `btn_action`, `btn_use`, `btn_slots`) with keep-zero presence bits, plus `players_remap` adding a CONTROLS list to the START menu; top-down defaults stay A/B/X/Y, side-on action defaults to Up when absent, and switching Camera angle to Side-on moves the seeded action off the jump button unless the author chose one | `apollo/engine2.lua`, `apollo/gamedata.c`, `apollo/gamedata.h`, `apollo/apollo2.c`, `apollo/export.c`, `tools/check_platformer.py`, `tools/check_fallbacks.py` | Director ruling on Phase 2 finding #1, 2026-12-17 (UTC). Red proof against Phase 2 engine `/c/tmp/r15_r1_red.log` (11 failed: talk, attack, mount, use, plant, craft, slots, bind_jump, bind_action, bind_zero, remap_menu); green `/c/tmp/r15_r1_green.log` (37 passed); top-down trace byte-identical `/c/tmp/r15_r1_trace.log`; `runtime_combat` green `/c/tmp/r15_r1_runtime_combat.log`; break proofs `/c/tmp/r15_break_r1_actionblock.log` (9 failed), `/c/tmp/r15_break_r1_remapgate.log` (menu-off failed), `/c/tmp/r15_break_r1_topdown_action.log` (`runtime_combat` failed), `/c/tmp/r15_break_r1_keepzero.log` (fallback guard failed); ctest 34/34 `/c/tmp/r15_r1_ctest.log` |
| Platformer Phase 2 — collisions and ground behavior | **Complete.** One-way Ledge (solid from above only, pass-through from below and sideways, DOWN+A drop-through); full side-on tile mapping: Solid, Floor air, Shallow water and Slow halve horizontal speed on overlap, Deep stays solid, Hurt/Heal per-second kv with death and max clamp, Cover stealth unchanged, Door non-solid and out of scope; full overlapped-cell box scan for 16/32/64 px players plus wall/ceiling polish; vertical camera follow proven on a tall map at 60 and 30 fps; top-down path and `free_box` untouched | `apollo/engine2.lua`, `tools/check_platformer.py`, `docs/PLATFORMER_DESIGN.md` | Phase 2 of Director ruling 4, 2026-12-17. Red proof against Phase 1 engine `/c/tmp/r15_phase2_red.log` (7 failed: ledge_from_below, ledge_drop, tile_water, tile_slow, tile_deep, tile_hurt, tile_heal); green `/c/tmp/r15_phase2_green.log` (26 passed); top-down trace byte-identical `/c/tmp/r15_trace_after_phase2.log` (364 lines); deliberate-break logs `/c/tmp/r15_break_large_player.log`, `/c/tmp/r15_break_topdown_ledge.log`, `/c/tmp/r15_break_ledge_sideways.log`, `/c/tmp/r15_break_floor.log`, `/c/tmp/r15_break_cover.log`, `/c/tmp/r15_break_door.log`, `/c/tmp/r15_break_camera.log`; `check_fallbacks` 38 KEEP/60 SAFE, no allowlist change `/c/tmp/r15_fallbacks_phase2.log` |

---

## AWAITING HARDWARE

Each row says what is measured, and what happens if the measurement goes the wrong way. **The fallback is already chosen.**

| What | Value now | How it is measured | If it fails |
|---|---|---|---|
| `MB_SVOICES` = 12 | never measured | BRINGUP §B: play STORM and watch the frame rate | lower the voice count, or lower the audio rate — but the rate is fixed, so the voice count moves first |
| Lua heap in PSRAM | 2 MB | BRINGUP: frame rate with nothing playing | move the heap to internal SRAM (~300 KB free once the framebuffer is taken) and spill only cart data to PSRAM |
| Cart ceiling 5 MB | derived, not measured | load a large cart and read the PSRAM line | move it **with** the heap, never alone |
| Touch controller | CST328 at 0x1A or CST3530 at 0x58 | the firmware probes both and logs which answered | neither answers → BRINGUP §B error line |
| Battery reading | `ESP_ERR_NOT_SUPPORTED` | there is no helper chip on this board | open question to Waveshare, O-1..O-5, O-9 |
| 60 fps, speaker volume, LED brightness, panel orientation and colour order | all assumed | BRINGUP §A and §B | — |
| Shell: USB-C, microSD, edge buttons, antenna keep-out | positioned against the **C6** outline | offer the board up to a printed front | re-measure against 73.06 × 50.54 mm. **The face is unchanged** — same 2.8″ panel |
| SD card read throughput for streaming | unmeasured. Design assumption from existing sources: 8 KB per voice ring buffer, 32 KB for four voices, ~9% of SD read bandwidth, 5–10 ms start | Hardware day: run the bench test in `docs/STREAMING_DESIGN.md` (sustained sequential read plus per-read latency, with display and audio running) | Proposed gates, all must pass: sustained ≥ 512 KB/s over ≥ 8 MB; p95 single 4 KB read ≤ 15 ms; max single read ≤ 50 ms over 60 s; card removal returns an error within 500 ms. If any gate fails: no streaming release on that card; lower the scope first (fewer simultaneous streams, lower sample rate, preload loops into RAM), then re-measure |

---

## UNASSIGNED

Nobody has decided these. They are not waiting on anything.

| What | State |
|---|---|
| `PIN_LED_DATA` = GPIO18 | `[PROP]` — our choice, a pin you solder to. Not Waveshare's wiring |
| `I2C_ADDR_MCP23017` = 0x20 | `[PROP]` — our choice; confirmed clear of the IMU (0x6B) and RTC (0x51) |
| `PIN_SPARE_IO` = GPIO15 | `[PROP]` — unassigned, no purpose yet |
| Final palette list | 50 in place; lock before anything ships publicly |
| Error sound, sfx 8 | reserved and deliberately unwritten — the director is writing it in Moonside Editor |
| Physical cartridge | carts are `.mbc` files on a microSD; a physical cartridge is not specified |
| LED event in Moonside Editor | the console drives its four LEDs from Lua with `led()` and `ledall()`, but the editor has **no action for them at all** — a game made entirely in Moonside Editor cannot light them. Found 2026-12-15 while writing the hello example |
| Moonbase | vision only, not designed until after v1 |

---

## REVISIT IF THE LIBRARY GROWS

Decided against for now, for reasons that could change. Not dead ideas — standing options.

| Idea | Why not now | What would change it |
|---|---|---|
| **Denser multi-card launcher** — smaller cards, three or four games on screen instead of the selected one and a neighbour | the library stays small, so density buys nothing; the panel is 2.8″, so readability wins; and the scaled composition is the layout already approved | a library large enough that scrolling one card at a time is tedious |
| Soundfont trimming on export | Implemented in C in the exporter (`mb_banktrim` in `core/mb_bankblob.c`): `bank.mbsf` carries only the instruments the project's sounds use, with their original instrument numbers kept (unused slots below the highest kept number are empty). Wholesale-replacement semantics do not change: a cart cannot reach instruments it did not ship, including the console's three. A project with no sounds omits `bank.mbsf` and falls back to the console's three. Canonical-bytes test against an independently generated fixture (`tests/trim_inst4.mbsf`) | Director order, 2026-12-16 | Reason: cart size win. **Measured 2026-12-16:** `sdk/examples/hello` (`data/soundfonts/default.mbsf` 1,134,585 B) exports `bank.mbsf` **26,151 B** (instrument 4, 2 zones, 2 samples; Marimba-only instrument 19 is 53,284 B). Hello cart `.mbc` **1,377,401 -> 268,967 B** (saves 1,108,434 B, about 1.06 MB). A cart with no sounds: no `bank.mbsf` |
| **Lifting Moonside Editor's editor shell as a shared base** for another console's editor | Moonside Editor is mid-flight and foundational bugs are still surfacing; a fork would inherit today's bugs and none of tomorrow's fixes | Moonside Editor settling |

---

## How to keep this honest

A row moves out of AWAITING HARDWARE only when someone has the number. Not when it seems fine.

A row moves out of UNASSIGNED only when someone decides, and the decision gets a reason and a date.

When a value changes, change it here in the same commit. A ledger that lags is worse than none,
because it is believed.
