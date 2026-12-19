# Hardware day: known gaps and things that could surprise the bench

**Status: honest list as of 2026-12-17 (UTC). Nothing here has been measured on real hardware.**
Walk in with eyes open; record surprises instead of explaining them away.

1. **Nothing has run on the board.** Firmware has only been compiled. Every expected output in
   `docs/BRINGUP.md` and `docs/BRINGUP_ONE_PAGE.md` comes from reading the firmware source.
2. **Streaming measurement harness is not built.** `docs/STREAMING_DESIGN.md` is design only:
   there is no `MBCS` reader, no test image/cart/firmware for the ≥ 8 MB sequential read and
   4 KB/16 KB latency test, and no card-removal timing code. The streaming gates cannot be
   measured until that harness is built and ordered.
3. **Emulator slow-card simulator is not built.** The `sd_read_kbps` / `sd_latency_ms` /
   `sd_jitter_pct` / `sd_spike_*` knobs exist only as a proposal in `docs/STREAMING_DESIGN.md`;
   no emulator code implements them. The requested dry run against the simulator was therefore
   not possible.
4. **SD path and card-slot contacts are unmeasured.** Card read throughput/latency in 1-bit SD
   mode is unknown; card brand/variant may change it. The board has no card-detect line, so
   removal is only noticed by a read error/timeout (not implemented in the design's streaming
   path yet). Contact quality on a hand-built shell/card slot could surprise the bench.
5. **Power draw, battery life, charging, heat and the power key are unmeasured.** Battery voltage
   is readable directly on GPIO8 (ADC1 channel 7, 3:1 divider); charging is hardware-only and its
   status is the red LED, not an MCU pin. The firmware implements the documented boot-time battery
   power hold only (GPIO6 key, GPIO7 hold; hold the key while booting on battery) - no shutdown,
   sleep or charge logic. Battery/power-key questions remain open with Waveshare (O-1..O-5, O-9).
   No current meter or thermal measurement is in the day-one equipment list.
6. **Screen timing and 60 fps are assumptions.** Sending a full 320 x 240 RGB565 frame
   (~153.6 KB) over SPI at 80 MHz is calculated at about 15 ms against a 16.7 ms 60 fps frame.
   Whether the panel holds 60 fps, tears, or shows PWM/backlight switching noise is unknown.
   Panel orientation, byte swap and colour order are set from source, not measured; diag page 1
   checks them.
7. **Audio has never been heard.** No one has listened to the PCM5101 path, boot sound, 12-voice
   chord, STORM, or the cart soundfont on this board. Volume, clipping, hiss, speaker fit and
   CPU/flash speed for 12 voices are unmeasured. There is no codec on I2C; I2S is straight to
   PCM5101 on BCLK GPIO48, LRCK GPIO38, DOUT GPIO47.
8. **Memory numbers are estimates or derived.** Internal SRAM free after ESP-IDF/tasks
   (~60 KB estimated) has not been measured; PSRAM performance for the 2 MB Lua heap is
   unmeasured; the paired 5 MB cart ceiling + 2 MB Lua heap is derived, and no near-5 MB test
   cart is on the day-one card. A large cart's PSRAM load has not been exercised on hardware.
9. **Touch revision is unknown until boot.** V1 boards carry CST328 at 0x1A; V2 boards carry
   CST3530 at 0x58. The firmware probes both. Mirroring/scaling may need `CONFIG_MB_TOUCH_*`
   changes. The MCP23017 button expander is not fitted for the first power-on, so initially
   only BOOT stands in for A/START unless the expander is wired; the LED strip is not fitted
   first run (brightness/current limit O-13 open).
10. **Shell fit is against the old C6 outline.** USB-C, microSD, edge buttons and the antenna
    keep-out were positioned against the C6; the board is 73.06 x 50.54 mm and the 2.8" face is
    unchanged. Print/offer the front and measure before trusting the openings; print clearances
    are guesses.
11. **Diag FACTS does not show everything.** It has no raw boot internal-free number (only
    boot-derived `A GAME GETS` and live `SRAM FREE NOW`), no SD card presence, no save-slot IO
    test, and no audio output path/rate/volume line; live free numbers can differ from the
    boot serial log. See `docs/HARDWARE_DAY_DIAG_READINESS.md` for the pass and proposals.
12. **No save persistence test yet on hardware.** `dots` saves its best score and Settings save
    volume/theme/font via NVS, but neither has been power-cycle tested on the board; diag has no
    save-slot page.
13. **The day-one sample card is packed on the PC.** All cart binaries in
    `build/day_one_card/` are generated from this tree; their sizes are small except hello
    (about 284 KB with its trimmed soundfont). They have been run in the emulator, not on the
    board. `slope.mbc` and `storm.mbc` are SD-distributed samples and are not embedded in the
    firmware; the launcher and DIAGNOSTICS are embedded. A >5 MB cart refusal is implemented in
    firmware but has not been tried with a physical oversized file.
14. **Untouched by order:** sfx 8 and the boot chime remain the Director's; do not judge them
    at the bench as if they were finished. Historical 3D anaglyph mentions remain only in
    history/ledger text; no 3D line remains in the boot report or bring-up checklist.
