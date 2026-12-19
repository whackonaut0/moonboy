# Day-one SD card layout

**Built 2026-12-17 (UTC) from this tree.** Use a microSD card formatted **FAT32**. Copy the
`carts/` folder to the **root** of the card (so the card contains `/carts/*.mbc`); the firmware
scans `/sdcard/carts` and ignores other folders. Keep the card in the slot at power-on so the
launcher sees the carts.

## Build it

```sh
tools/make_day_one_card.sh
```

The script writes `build/day_one_card/` (ignored by git) using the built emulator and Moon Studio
Editor. The result is ready to copy: `build/day_one_card/carts/` plus a short `README.txt`.
On hardware day, copy `carts/` to the card root.

## Contents

| File | Source | What it is | Size (this build) |
|---|---|---|---|
| `carts/slope.mbc` | `sdk/carts/slope` | **MOON SLOPE**, SD-distributed sample (not embedded) | 141,423 B |
| `carts/storm.mbc` | `sdk/carts/storm` | **STORM**, SD-distributed sample (not embedded); 12-voice/music sample | 2,048 B |
| `carts/hello.mbc` | `sdk/examples/hello/hello.moonstudio` exported by `build/moonstudio/Moon Studio.exe` | the smallest game, with its trimmed soundfont | 283,867 B |
| `carts/cover.mbc` | `sdk/examples/cover` | **COVER SAMPLE**: a tiny cart carrying `cover.png` (64 x 96, five guide greys) so the launcher carousel shows real cover art | 4,027 B |
| `carts/dots.mbc` | `sdk/examples/dots` | teaching example; also saves its best score (`savedata`/`loaddata`), useful for the save-persistence check | 1,200 B |
| `carts/tiles.mbc` | `sdk/examples/tiles` | teaching example (sprites and tile map) | 1,391 B |
| `carts/coroutine.mbc` | `sdk/examples/coroutine` | teaching example (coroutine and screen shake) | 725 B |

`dots`, `tiles` and `coroutine` have no `meta.txt`, so the packer warns and the launcher shows
their file names; that is expected. `slope` and `storm` ship their own `meta.txt` and ids.
`cover` carries the only cover art in this layout: the other carts show the dashed placeholder
on the carousel, which is also useful to verify the placeholder path.

## Not on the card

- **Launcher (MOONBOY HOME)** and **DIAGNOSTICS** are system carts built into the firmware
  (`firmware/main/carts/system.mbc`, `diag.mbc`); they are not copied here and do not count as
  games. Games load from SD only.
- There is no >5 MB test cart and no streaming test image (at least 8 MB) on this card. The
  streaming harness is design-only; see `docs/HARDWARE_DAY.md` and `docs/HARDWARE_DAY_GAPS.md`.
- sfx 8 and the boot chime are untouched; no sample here uses sfx 8.

## What the launcher should show

On reset with this card, the launcher lists embedded **DIAGNOSTICS** first and then the SD
carts (read from `/carts`): the SD order is directory order, so treat the exact order as
whatever the card gives. `COVER SAMPLE` shows the cover art; the other carts show the dashed
placeholder. The menu shows the title from `meta.txt` where present, otherwise the upper-cased
file name.

All seven `.mbc` files were packed and run headless in the emulator on 2026-12-17 (see
`/c/tmp/r16_day_one_card.log`); none is over 5 MB (`MB_CART_MAX_BYTES` = 5120 KB).
