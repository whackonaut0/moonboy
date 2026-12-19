# Palette migration note (2026-12-19)

On **2026-12-19 (UTC)** the Director amended the Round 24 palette ruling. The console's roster is **50 palettes at indices 0–49**:

* Index 0 is **Moon Studio Greyscale (house)** by Moon Studio (the five guide greys: `000000` `404040` `808080` `bfbfbf` `ffffff`), a house palette with no external artist.
* Indices 1–49 are the listed artist palettes, verbatim, in the roster order.
* The palette **Ink** (AprilSundae) is removed; its monochrome job is covered by index 0.
* The live palette is unchanged, and the constitution is not amended. Counts stay 50 fixed palettes × 5 shades + the live palette = 51 × 5 = 255 colour ids.

## What changes for existing carts

Palettes were **reordered** on 2026-12-19. A cart refers to palettes by number (`palette(n)`, `mset`, `spr`, `meta.txt`'s `palette:`, map cells), so **carts built before 2026-12-19 may render with different colours** because the palette indices changed. The cart still runs; only the colours look different.

**Rebuilt carts use the new indices.** Art drawn in the five guide greys is unaffected because it stores shades, not colours. To get a particular look, pick the palette number from the new roster in `docs/PALETTES.md`.
