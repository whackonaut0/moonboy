# Two limits that were mine, not the hardware's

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
| Two, for the 3D mode | 37.5 KB | 150 KB |

Against the ESP32-C6's 512 KB, with no PSRAM:

| | today | 320 x 240 flat | 320 x 240 with 3D |
|---|---|---|---|
| Static firmware RAM | 105 KB | 105 KB | 105 KB |
| Core state | 66 KB | 103 KB | 178 KB |
| Lua heap | 192 KB | 192 KB | 192 KB |
| Display buffers | 26 KB | 26 KB | 26 KB |
| **Total** | **389 KB** | **426 KB** | **501 KB** |
| Left for task stacks | ~123 KB | ~86 KB | **~11 KB - will not fit** |

So 320 x 240 is affordable. 320 x 240 *with the red/cyan 3D mode* is not, unless the Lua heap drops to
about 128 KB.

Note the SPI transfer does not change: the firmware already sends a full 320 x 240 RGB565 frame every
time. What grows is the CPU work to fill four times as many pixels, which is the thing to measure first
when the board arrives.

**Proposal: the cart decides.** A cart declares what it wants in `meta.txt`:

```
screen: 320x240      # or 160x120
depth: on            # the 3D mode, off by default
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
documents, the exporter, and Apollo (which already imports 12 sheets, so its half is largely done).

The framebuffer is indexed in three files and the sheet in five, so this is a contained change rather
than a rewrite - but it is the biggest single change since the colour model, and it should land before
anyone builds a game on the current assumption.
