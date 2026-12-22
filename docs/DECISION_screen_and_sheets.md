# Two limits that were mine, not the hardware's

**STATUS NOTE (2026-12-22 UTC, Round 33): historical memo, partly settled. Do not read the
numbers below as current.**

* **Hardware:** this memo was written for the ESP32-C6 board (512 KB SRAM, no PSRAM). The console
  moved to the Waveshare ESP32-S3-Touch-LCD-2.8 (SKU 27690) on 2026-12-14: ESP32-S3R8, 8 MB
  PSRAM, 16 MB flash (see `docs/DECISIONS_LEDGER.md`, Board row). The C6 RAM arithmetic below
  therefore describes the old board, not the current one.
* **Screen:** settled. The screen is 320 x 240 by default and a cart may ask for 160 x 120
  (`screen:` in `meta.txt`); see `core/mb_config.h`, `docs/API.md` and `docs/ARCHITECTURE.md`.
  The 160 x 120-doubled world is gone.
* **Sheets:** not adopted. The console still holds one 512 x 512 sheet per cart (4096 sprites of
  8 x 8); the shared-bank/map-bank proposal in section 2 below was not built. See
  `docs/ARCHITECTURE.md` Core limits.
* The rest of this page is kept as the original memo text.

---

Both of these were choices I made without putting them in front of you, and both cap what anyone can
build on this console. This is what changing them actually costs, measured rather than guessed.

---

## 1. The screen should be the panel

**How it works today.** The game draws into a 160 x 120 buffer and the firmware doubles every pixel on
the way to the glass (`firmware/main/hal_display.c`). A developer who wants fine detail cannot have it.

**What it should be.** The panel is 320 x 240 and a game should be able to use it. Whether sprites are
big and chunky or small and detailed is the developer's decision, not the console's.

**What it costs.** The framebuffer is colour ids, one byte a pixel.

| | 160 x 120 | 320 x 240 |
|---|---|---|
| One framebuffer | 19,200 B (18.8 KB) | 76,800 B (75 KB) |

Against the ESP32-C6's 512 KB, with no PSRAM:

| | today | 320 x 240 |
|---|---|---|
| Static firmware RAM | 105 KB | 105 KB |
| Core state | 66 KB | 103 KB |
| Lua heap | 192 KB | 192 KB |
| Display buffers | 26 KB | 26 KB |
| **Total** | **389 KB** | **426 KB** |
| Left for task stacks | ~123 KB | ~86 KB |

So 320 x 240 is affordable.

Note the SPI transfer does not change: the firmware already sends a full 320 x 240 RGB565 frame every
time. What grows is the CPU work to fill four times as many pixels, which is the thing to measure first
when the board arrives.

**Proposal: the cart decides.** A cart declares what it wants in `meta.txt`:

```
screen: 320x240      # or 160x120
```

The loader allocates to suit and refuses a combination that cannot fit, naming what to change. A chunky
160 x 120 game gets the RAM it saves back as Lua heap. A detailed 320 x 240 game spends it on pixels.
Nobody inherits my preference.

At 320 x 240 a 16 x 16 tile gives a **20 x 15 tile screen** instead of today's 10 x 7.5, which is a
proper playfield for a top-down RPG.

---

## 2. One 256-tile sheet per game was indefensible

**How it works today.** `spr(n)` takes n = 0..4095. One 512 x 512 sheet holds every tile and every actor
frame in the entire game. For a large RPG that is not a budget, it is a wall.

**Why it is there.** One byte of sprite number, and nothing else. It is not a hardware limit: a cart may
be 128 KB and a sheet costs 16 KB, or 8 KB packed.

**What it costs to fix.** Sheet shades are stored one byte per pixel and only ever hold 0..5, so packing
two pixels to a byte halves them for free:

| | a byte a pixel | packed to 4 bits |
|---|---|---|
| One 256-sprite sheet | 16 KB | 8 KB |
| Two resident sheets | 32 KB | **16 KB** |

**Two resident sheets, packed, cost exactly what one unpacked sheet costs today.**

**Proposal: a shared bank and a map bank.** This is how real cartridges did it.

* A cart may hold up to **16 sheets**.
* **Two are resident**: a shared bank (the player, the HUD, common enemies) and the current map's bank.
* `spr(n)` takes **0..511** - the first 256 are the shared bank, the next 256 the map's.
* Each map names which sheet it loads. Changing map swaps the second bank.
* Export checks that everything a map refers to is in one of its two banks, and says which actor is
  missing from which map if not.

Total art in a game becomes unlimited. Art on screen at once goes from 256 to 512. RAM does not move.

The cost is a brief swap when the map changes, and that anything which crosses maps - the player, a
following ally, a projectile - must live in the shared bank. That is a real constraint but it is the
right one: it is about what is on screen together, not about how big the game is.

---

## What this touches

Core (`mb_gfx.c`, the sheet readers, cart loading), firmware (display, launcher), the SDK and its
documents, the exporter, and Moon Studio (which already imports 12 sheets, so its half is largely done).

The framebuffer is indexed in three files and the sheet in five, so this is a contained change rather
than a rewrite - but it is the biggest single change since the colour model, and it should land before
anyone builds a game on the current assumption.
