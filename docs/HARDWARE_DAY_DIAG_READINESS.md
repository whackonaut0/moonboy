# Diag cart readiness pass for hardware day

**Date:** 2026-12-17 (UTC). **Method:** source inspection of `sdk/carts/diag/main.lua`,
`core/mb_lua.c` (`hwinfo`), `core/moonboy.h` (`mb_hwinfo_t`) and `firmware/main/main.c`
(`hardware_report` / `fw_hwinfo`), plus the existing `diag_cart` check. No diag code was
changed: everything missing is reported as a proposal for the Director, not built.

The diagnostics cart has six pages: 1 SCREEN, 2 BUTTONS, 3 TOUCH, 4 PALETTES, 5 SOUND, 6 FACTS.
Page 6 is what the bench photographs when there is no laptop.

## What page 6 FACTS shows today

Source: `sdk/carts/diag/main.lua` `page_facts()` (lines 224-262).

- `BOARD` (`h.board`, e.g. esp32s3)
- `TOUCH CHIP` (`h.touch` or NONE ANSWERED)
- `PSRAM <free> FREE OF <total>` (live, or NONE FOUND)
- `SRAM FREE NOW <bytes>` (live `sram_free`)
- `A GAME GETS <bytes>` (`sram_flat`: the boot-derived internal SRAM left after the tile sheet
  and one framebuffer)
- `THIS CART <bytes>`, `LUA HEAP <used> OF <limit>`, `SCREEN <w>X<h> AT <fps>FPS`
- STOP text if PSRAM reads zero; "FACTS ONLY - THIS PAGE CHANGES NOTHING".

## Readiness against the numbers hardware day depends on

| Bench need | On FACTS today? | Where it is visible | Verdict | Proposal if missing (do not build without an order) |
|---|---|---|---|---|
| Free internal memory at boot | **Partial** | FACTS shows `SRAM FREE NOW` (live, after the diag cart's own allocations) and `A GAME GETS` (`sram_flat`, boot-derived by subtracting sheet+flags+framebuffer). Raw boot internal free is only in the serial boot report line `PSRAM ..., internal <n> free` / `internal SRAM budget: <n> free now`. | Partial. `A GAME GETS` is the boot number hardware day needs, but the raw boot free is not on the screen and live `SRAM FREE NOW` is not the boot value. | Add a `SRAM AT BOOT` value from a new read-only `hwinfo` field (or record raw boot free in firmware's saved facts) and label `SRAM FREE NOW` clearly as live; alternatively note in the FACTS footer that `A GAME GETS` is the boot-derived figure. This touches `hwinfo` / firmware and needs an order. |
| Card presence | **No** | Serial boot log: `SD card mounted: <name>` or `no usable SD card (...)`. Launcher Settings > ABOUT shows `SD CARD IN` / `NO SD CARD` (`sys.get("sd")` in `system/main.lua`). Diag FACTS has no SD line. | Missing from FACTS. | Add `SD CARD` (mounted / not mounted; name/capacity if available) to diag FACTS. Need a firmware fact/hwinfo or a system-cart field; report as proposal, no code changed. |
| Save-slot IO | **No** | No diag page writes or reads a save slot; `hwinfo()` has no save fields. | Missing from FACTS and from diag entirely. | Add a non-destructive save round-trip check to diag (write marker, read back, erase, or report last result) or a second status line on FACTS. Needs a diag change and a safe slot policy; proposal only. Hardware day can use `dots` (savedata/loaddata) for a manual persistence check in the meantime (see `docs/HARDWARE_DAY.md` step 8). |
| Controls read-back | **Yes, on page 2** (and touch on page 3) | Page 2 BUTTONS lights a box for each button as it is held; X/Y also change the page, START held 3 s leaves. Page 3 TOUCH shows live coordinates and the far-corner target `319,239`. FACTS itself has no control state. | Covered on the dedicated pages; acceptable for bring-up. | Optional: show the last button/touch line on FACTS; not required for hardware day. |
| Sound output path | **Partial** | Page 5 SOUND shows the cart soundfont swap (`INSTRUMENT 0: Diag Tone`, `INSTRUMENT 19: NONE`), A = twelve-note cluster, B = sweep; serial boot report prints `I2S -> PCM5101 at 22050 Hz, data out on GPIO47, volume <n>` (or `audio not available`). FACTS has no audio-path/rate/volume line and no programmatic DAC output test. | Partial: soundfont and audible checks exist; the output path facts are serial-only and the speaker check is by ear. | Add audio output facts (I2S rate, volume, GPIO/DAC path, init OK) to FACTS or page 5; a true electrical loopback is out of scope. Proposal only. |
| PSRAM present / total / free | **Yes** | FACTS `PSRAM <free> FREE OF <total>`; NONE FOUND triggers stop text. | Covered. | None. |
| Touch controller | **Yes** | FACTS `TOUCH CHIP`; page 3 coordinate check. | Covered. | None. |
| Board / screen / fps / heap | **Yes** | FACTS board, screen, fps, this cart, Lua heap. | Covered. | None. |

## Other honesty notes for the bench

- The footer says "THESE ARE THE SAME NUMBERS THE SERIAL LOG PRINTS". That is true for the
  boot-derived/static values (`A GAME GETS`/`sram_flat`, board, touch, screen, cart size, heap
  limit), but the free-memory lines are **live** on the diag page and were read **at boot** in the
  serial log, so they can differ. `docs/BRINGUP.md` has been corrected to say this.
- The FACTS page does not show SD card presence, save-slot IO, SD read throughput/latency or the
  audio output path. The first three are proposed above; there is no SD throughput/latency
  measurement in diag at all, and the streaming gates need the separate bench harness described
  in `docs/HARDWARE_DAY.md` and `docs/STREAMING_DESIGN.md`.

## Verification run

- Source read of `sdk/carts/diag/main.lua`, `core/mb_lua.c` (`f_hwinfo`), `core/moonboy.h`
  (`mb_hwinfo_t`), `firmware/main/main.c` (`hardware_report`, `fw_hwinfo`).
- Existing `diag_cart` check (all six pages, 12 voices, soundfont match): logged at
  `/c/tmp/r16_diag_readiness.log`.
