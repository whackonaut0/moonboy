# Moonboy art guide (sprites, tiles, icons, palettes)

For artists making graphics for Moonboy games. Every number here is a hard limit of the console.
The editor in this tree is Moon Studio (`moonstudio/`); the Director's editor family and roadmap
are in `docs/EDITORS.md`. Print the template sheets (`tools/make_art_templates.py`, or the `Moonboy_art_templates.pdf` in the package) to sketch on paper first.

## The screen

* **320 x 240 game pixels** - the panel's own resolution, one game pixel to one screen pixel. A cart may ask for 160 x 120 instead (`screen:` in `meta.txt`), and then each game pixel is shown as a sharp 2 x 2 block. The small screen was the default while the console lived on a board with 512 KB of memory and no PSRAM; on the S3 board it is a choice, not a limit.
* **Colour comes from 50 fixed palettes of 5 colours** (see "Colour: palettes and shades"). Everything on screen, every tile, sprite, shape and letter, is drawn with one of them, and different things can use different palettes in the same frame.
* Pixels are square. There is no sub-pixel drawing, no scaling and no rotation: everything you draw is a hand-placed pixel.

## Colour: palettes and shades

* The console has exactly **50 palettes** (`docs/PALETTES.md` lists them; the printable template has them on one page). Each palette has **five colours** and **transparency**. **A game cannot add, change or mix colours.** This is what makes every Moonboy game look like it belongs on the same console.
* The five colours of a palette are its **shades**, in the palette's listed order: most palettes run from dark to light (**shade 1 is the darkest, shade 5 the lightest**), while artist-order palettes keep their artist's order. **Shade 0 is transparent**: see-through in sprites and map tiles.
* Your art does not contain colours of its own. It contains shades, and the palette is chosen when the art is drawn: `spr(n, x, y, w, h, flipx, flipy, palette)`, and per cell of the map. The same sprite can be drawn in any of the 50 palettes, so design it so that it reads well in all of them: use shade 1 and shade 5 for the strongest contrast, and never rely on two neighbouring shades being very different.
* Draw `sheet.png` and `icon.png` in the **five guide greys**:

  | Shade | Grey |
  |---|---|
  | 1 (darkest) | `#000000` |
  | 2 | `#404040` |
  | 3 | `#808080` |
  | 4 | `#BFBFBF` |
  | 5 (lightest) | `#FFFFFF` |
  | 0 (see-through) | transparent (alpha below 50 %) |

* You may also paint with the **exact five colours of one library palette** (so you can see the look you want while you draw); the packer recognises them and turns them into shades 1..5. Use only one palette's colours in one image. If the colours also fit another palette or the guide greys equally well, the packer says so and reads them as the first match; the guide greys are the way to be certain.
* Any other colour is matched to the nearest guide grey **by brightness**, and the packer prints a warning with the first such pixel. That is a safety net, not a way to paint.
* A game picks palettes by number, so the palette list is the one thing every game depends on. The roster was ruled by the Director on 2026-12-19 (UTC): index 0 is Moon Studio Greyscale (house), indices 1-49 are the listed artist palettes. Palette indices changed in that amendment; carts built before that date may render with different colours (rebuilt carts use the new indices). When the roster changes, games keep working but look different.

## Sprite sheet

* One sheet per cart: **512 x 512 pixels = 64 x 64 cells of 8 x 8 = 4096 sprites**, numbered row by row (sprite 0 is the top-left cell, sprite 1 is next to it, sprite 64 is below sprite 0).
* **What 4096 buys you.** A Game Boy Color holds about 512 tiles; a Game Boy Advance about a thousand. If you draw at 16 x 16, one piece of your art is four of these cells, so 4096 is **1024 unique 16 x 16 pieces for the whole game** - characters, monsters, tiles, items and any lettering you draw yourself, all out of the same 4096. A screen with no repeated cell anywhere uses 1200.
* **Identical cells are free.** The exporter gives every different 8 x 8 block one number and reuses it everywhere it appears, so flat colour, repeated edges and mirrored shapes cost almost nothing. Fine noise and a different dither in every corner are what fill the sheet. The Moon Studio editor tells you how much of the 4096 a project is using every time you export.
* Save it as `sheet.png` in the cart folder. Smaller PNGs are fine (the rest is empty). Transparent pixels (alpha below 50 %) become shade 0, see-through.
* **Bigger characters:** `spr(n, x, y, w, h)` draws a block of cells, `w` cells wide and `h` tall, starting at sprite `n`. A 16 x 16 monster is a 2 x 2 block: it uses cells n, n+1, n+64 and n+65 (n + SHEET_COLS is the cell below n). Keep big characters aligned on the grid so they are one `spr` call.
* **Flipping:** `spr` can flip a sprite left to right or top to bottom, so draw a character once facing one way.
* **Animation:** put the frames in neighbouring cells and choose the frame from a counter, for example `spr(8 + (t // 8) % 4, x, y)` for four frames that change every 8 game frames. The default speed is 60 frames per second (`setfps(30)` selects 30), so 8 game frames is about an eighth of a second.
* **Palettes per sprite:** the palette is an argument of `spr`, so one sprite can be a red monster in one palette and a blue one in another: draw one sprite, get 20 colour variants for free.
* **Per-sprite flags:** each sprite has one flag byte (8 on/off switches) for your own rules, such as "solid" or "deadly". Write them in `flags.txt`.

## Tile maps

* The map is **256 x 256 cells = 2048 x 2048 pixels**; each cell holds a sprite number (0 = empty) **and a palette (0..49)**. A cell is drawn as the 8 x 8 sprite with that number, so a full screen is 40 x 30 cells and one area is about six screens across by eight down - a town, or a floor of a dungeon, rather than a room.
* Plan tiles so they repeat without visible seams: matching edges on the left and right, top and bottom.
* Save the map as `map.csv`: rows of comma-separated cells. A cell is a tile number (`12`) or a tile number and palette (`12:5`). A cell without a palette uses palette 0.

## Icons for the home screen

* `icon.png`, **24 x 24 pixels** (smaller is centred). It is shown on the home screen above the title.
* Draw it in the five guide greys like any other art. The home screen draws it in the palette named in the cart's `meta.txt` (`palette: 5`); without that line it uses palette 0. If you paint the icon in the exact colours of one palette and `meta.txt` names a different one, the packer warns you.
* Transparent pixels are see-through.
* Simple, bold shapes read best: the icon is shown small, and on the home screen it is selected with a bright frame around it.

## Tips

* Work at 1:1 or an exact multiple (400 %, 800 %). Never resize, rotate or anti-alias.
* Use the editor's **indexed colour** mode with the five guide greys as the palette (or the five colours of one console palette from the template page). Export PNG with no colour management.
* Outline characters with shade 1 so they stay visible on any background; use transparency only for see-through.
* Test early: `moonboy-emu folder --watch` reloads the cart every time you save `sheet.png`.

## Paper templates

`python3 tools/make_art_templates.py out.pdf` makes a printable PDF (US Letter):

1. **Sprite sheet map**: the 16 x 16 grid with every sprite number, to plan which cell holds what.
2. **8 x 8 sprites**: large pixel grids, nine to a page.
3. **16 x 16 characters**: four to a page.
4. **24 x 24 icons**: four to a page.
5. **Screen**: the full screen as a grid, with the 8 x 8 tile lines marked - 320 x 240 is 40 x 30 tiles, 160 x 120 is 20 x 15.
6. **The 50 palettes**: every palette with its five shades and hex codes (read from `data/palettes.txt`, so it always matches the console).
7. **The five guide greys**, and a shade planner.

Photograph or scan a finished page, then redraw it pixel by pixel in an editor.
