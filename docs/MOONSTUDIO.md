# Moon Studio — first-pass design, and where it meets the hardware

**STATUS (2026-12-26 UTC, Round 34 Order 1):** the legacy first-pass editor target
`moonstudio_legacy` and its engine (`engine.lua`/`engine.c`), `tabs.c` and `mu_sdl.c` were retired
under the Director's Option B ruling (`docs/LEGACY_ENGINE_MEMO.md`). The Moon Studio product
(`moonstudio` / `Moon Studio.exe`) still builds unchanged.

**STATUS (2026-12-22 UTC, Round 33): SUPERSEDED as the product plan by `docs/EDITORS.md`.**
Moon Studio is retired as the plan; the Director's roadmap (`docs/WHACKO_WORLD_ROADMAP.md`) replaces
it with a family of editors. This page is kept as the record of the retired Moon Studio editor
and the `moonstudio/` tree it documents. **The `moonstudio/` tree still exists, still builds and
is unchanged** (executable `Moon Studio.exe` / `moon-studio`); nothing in Round 33 renames or
retires the code. Some limits quoted in this historical memo (128 x 128 sprite sheet, 128 KB
cart, 160 x 120 screen) predate later decisions; current limits are in `docs/LIMITS.md` and
`docs/ARCHITECTURE.md`, and current editor plans are in `docs/EDITORS.md`.

The director's brief, 2026-12-01, and the rulings needed to build it. He asked for the technical kinks
ironed out rather than handed back, so the rulings below are made, not proposed. Any of them can be changed;
none of them should be changed silently.

**The target game**, which the editor is designed around and will then be generalised from: a top-down action
RPG in a world ruined by a zombie apocalypse. A GBC Pokémon overworld with GBC Zelda gameplay. 16×16 scale,
four-directional movement and shooting with strafing, looting, crafting, zombie and boss AI, and a real
soundtrack. Open world.

**The standard the editor is held to:** a sixty-year-old who has never written code should be able to make a
game with it. GB Studio, but easier and with more in it. Every capability must be *visible* — a feature
nobody can find is a feature that does not exist.

---

## The five collisions, and what was done about them

Each of these is the brief meeting a real limit of the console. The numbers are worked, not estimated.

### 1. 16×16 tiles against a 256-sprite sheet

The sheet is 128×128 px — 256 sprites of 8×8. A 16×16 tile is four of them. Naively that is **64 distinct
tiles for the whole game**, with nothing left over for actors. One 47-piece blob autotile would eat 188
sprites, 73% of the sheet, on its own. The brief as written does not fit.

**Ruling: tile scale is a brush setting, not a format. The console only ever stores 8×8.**

The director asked (2026-12-01) whether the editor could switch between 8×8 and 16×16, and that is the
better answer. The map is always a 64×64 grid of 8×8 tiles, because that is what the hardware draws. "16×16
mode" is a *lens*: the brush paints 2×2 blocks and the Tileset tab groups tiles into metatiles. Same project
file, same export, switchable at any moment.

Which dissolves the problem rather than working around it. The 8×8 subtiles were never a trick to save
space — they are simply what a tile *is*. A 16×16 tileset that reuses a grass corner forty times stores that
corner once because it was always one tile.

It also buys something that was not asked for: since scale is a brush setting, **one map can be painted at
both scales** — ground laid in fast 16×16 strokes, detail picked out at 8×8 where it matters. That falls out
free and is worth putting in front of people.

Real tilesets reuse tiles constantly — a grass corner, a wall edge, a blank. The editor finds every distinct
8×8 block and stores each one once, which is exactly what GBC games did by hand. A tileset of 120 metatiles
routinely fits well under 4096 tiles once the blanks and repeats collapse.

It turns a hard wall into a budget, so the budget has to be **visible**: a live meter in the Tileset tab
reading *"178 / 4096 tiles used"*, updating as you draw, and going red before you are in trouble. That meter
is not a nicety. It is the thing that stops someone building a tileset that cannot be exported.

### 2. Four tile layers against a 128 KB cart

Four 64×64 layers as `tile:palette` text is **96 KB** — three quarters of a device cart, for one map.

**Ruling: four layers, but only the bottom two are full grids.**

| Layer | What it is | How it is stored |
|---|---|---|
| 1 Ground | Opaque, every cell filled. Transparent here reads as black. | Full grid |
| 2 Detail | Scenery, paths, edges. Mostly empty. | Sparse |
| 3 Actors | Not a tile layer at all — drawn by the engine from the Actors tab | — |
| 4 Canopy | What the player walks under. Mostly empty. | Sparse |

A sparse layer stores only its non-empty cells. At a realistic 12% fill the four layers come to **under
20 KB** a chunk instead of 96. The director's four layers survive intact; only the storage changed.

Layer 3 being the engine's rather than a tile layer is the important part: it is what makes the Map tab
"where everything happens and nothing is defined", because actors placed there are instances of things
defined in the Actors tab.

### 3. "Open world" against 128 KB

One map is 64×64 cells = 32×32 metatiles = 512×512 px, which is **3.2 × 4.3 screens**. That is a district,
not a world.

**Ruling: the editor presents one continuous world; the exporter cuts it into chunks and streams them from
the SD card as the player crosses.** The seam is the exporter's problem, not the designer's. Nobody painting
a map should have to think about where a chunk boundary falls.

### 4. Tile types against an 8-bit flag byte

`flags.txt` gives 8 bits per *8×8 sprite*. The brief wants water, blocking, tall grass, healing zones,
hurting zones, ice and more, each with submenus — and wants them on the **16×16 tile**, which is the thing
the designer actually thinks in.

**Ruling: tile behaviour moves to a metatile property table**, one record per 16×16 tile, carrying a type
and that type's own settings (how much a healing zone heals, how fast ice slides). The old per-sprite flag
byte stays for games that want it; it is not where the editor writes.

### 5. "Make sound effects with sliders" against a fixed instrument bank

The console's rule is that every sound is an instrument of the built-in bank — no imported audio, no
synthesis. Sliders that build new timbres would break it.

**Ruling: the Sound tab is a designer over the bank, not a synthesiser.** The sliders are real, and there
are plenty: instrument, pitch, bend, volume envelope, speed, and the per-step effects the engine already has
(slide, vibrato, drop, fade in, fade out, tie). That is a wide sound-design surface — it is how chiptune
sound effects have always been made — and it stays inside the rule. It is labelled honestly as what it is.

If the bank cannot make a sound the game needs, that is an argument about **the bank**, which is still a
placeholder and still an open deliverable. It is not an argument for a synthesiser.

---

## Consequences for the cart format

Three of those rulings change a format the Constitution lists as settled. Doing it now, before any game
exists, costs nothing; doing it after costs every game.

* **`map.csv` is superseded** by a multi-layer binary map with a chunk index. The CSV form stays readable
  for simple carts and hand-written tests.
* **A metatile table is new**: subtile indices, palette per subtile, and the property record from ruling 4.
* **Chunk streaming** is new: carts gain the ability to load map chunks from the SD card on the fly.

## What the editor is built as

**A native Windows and Linux program**, in C with SDL2, built by the same CMake project as the emulator and
linked against the console's own core.

The first pass of this document said a web app, and the director overruled it the same day. He was right,
for reasons that are worth writing down so nobody revisits it:

* An editor's whole job is reading and writing the user's project and cart folders. A browser page cannot
  touch the disk. Export would have been copy-and-paste.
* The console's core is already C, already built for both platforms by this project. Linking it means the
  editor can eventually **run the game being made, inside the editor, exactly as the console would** — the
  single most valuable thing an editor of this kind can do. A web page would have needed that core compiled
  to WebAssembly, and that toolchain is not here.
* The palettes, the PNG loader, the shade rules and the cart packer already exist in this repo. Native reuses
  them. A web app would have been a second implementation of each, free to drift from the console.

The UI is microui (MIT, vendored), which is about a thousand lines and draws through SDL, so the editor's
look is the editor's own rather than a toolkit's. File dialogs are built in rather than native: SDL2 has no
file dialog, and one that needs GTK on Linux and COM on Windows is two more ways to fail on someone else's
machine.

---

## The tabs

Built in this order. Each is useful on its own, and the first two are where a game actually gets made.

**1. Tileset.** Import artwork in the import palette — five greys plus transparency, which is already
exactly what the console uses, so no conversion and no colour-matching rules to learn. Assemble 16×16
metatiles, set each one's type and its settings, build autotiles from frames or a sheet. The subtile meter
lives here.

**2. Map.** Paint with the tiles. Four layers, each with an eye icon to hide it. Per-cell palette choice on
every layer, which is where the console's 50 palettes stop being a constraint and start being a paintbox.
Place actors and triggers; define neither here. Set an actor's patrol path by drawing it.

**3. Actors.** Everything that is not a tile: NPCs, zombies, bosses, signs. All of an actor's animations
live here. The Map tab only places instances.

**4. Triggers.** What happens when: the player touches this, an enemy touches this, this is shot, this is
looted. Defined here, placed in the Map tab.

**5. UI.** Import UI sprites, drag them on a screen preview, say when they show and hide. Snapping is to the
8 px grid rather than 16, because the screen is 160×120 and 120 does not divide by 16 — the visible area is
10 × 7½ tiles, so a 16 px grid would not reach the bottom edge.

**6. Sound.** The designer from ruling 5.

**7. Music.** Visual arrangement over the bank, with a traditional tracker for anyone who wants one.

---

## Open, and genuinely open

* **The target game is big.** Looting, crafting, shooting, zombie AI, boss AI and an open world is a lot for
  a first title on an unproven console. The editor does not care, but the *schedule* does. Worth agreeing
  early what the smallest version that proves the chain is.
* **Entity count at 60 fps** on a 160 MHz chip running Lua is unmeasured. Shooting plus hordes is the
  stress case. It may set a cap on zombies on screen, and that cap is not known yet.
* **The instrument bank** is still a placeholder, and ruling 5 leans on it.

## Ruling 6: the editor obeys the colour model, at the door

The console has no free colour. Art is five shades plus transparency; the 50 palettes colour it at
runtime. An editor that let you import a 24-bit PNG and paint a whole map with it would be lying to you
until the moment the cart ran on hardware.

So Moon Studio does not store imported art as a picture. It stores **shade numbers, 0 to 5**, exactly as the
packer does, and it decides them at import:

* a pixel in the five guide greys (`000000 404040 808080 BFBFBF FFFFFF`) is that shade;
* a pixel in the exact colours of one of the 50 palettes is that palette's shade, and the sheet is
  reported as drawn in that palette (this is how most people want to work - you can see the look while
  you draw);
* anything else is counted, **named in the report**, and snapped to the nearest grey by brightness.

The report sits beside the sheet on the ART and TILES tabs, in red when the art is off-palette, listing
the first offending colours so they can be found in Aseprite. Importing off-palette art jumps to the ART
tab rather than letting it pass unnoticed. `tools/check_import_rules.sh` holds Moon Studio to this with three
fixtures in `tests/art/`: guide greys, palette 6, and an off-palette sheet.

Because art is only shades, **everything drawn in the editor is drawn through a palette**, and the
palette is a thing you choose:

* every map cell carries its own palette, painted with whatever is selected on the Map tab (the Pick tool
  reads a cell's palette back);
* every enemy, weapon, item, NPC and crop has a Palette field;
* each sheet has a preview palette for the ART and TILES tabs and the sprite picker.

The palette chooser lists all 50 in their own colours with names and authors. There is no way to pick a
colour that is not one of them, which is the point.
