# Starting Moon of the Dead today

What works, what does not, and the order to do things in. Everything here is measured from the build you
have, not promised.

Editor context: the Moon Studio editor in `moonstudio/` still builds; the Director's editor family
and roadmap are in `docs/EDITORS.md`.

---

## The five numbers to hold in your head

| | Limit | What it means for you |
|---|---|---|
| **4096 tiles** | distinct 8x8 blocks, whole game | scenery and every sprite frame share this |
| **512 x 512 px** | the console's map | at 16px tiles that is **32 x 32 tiles a map** |
| **320 x 240** | the screen | **20 x 15 tiles** visible at once |
| **2 MB** | your game's Lua memory | in PSRAM, shared with the cart ceiling |
| **12 sheets** | what the Moon Studio editor imports | they all merge into the one 256 at export |

The tile budget is the one that will bite. Export prints where you stand every time:

```
52 of 4096 tiles used (4044 left)
```

**A 16x16 sprite costs 4 tiles. A four-direction walk cycle of four frames costs 64** - a quarter of
everything - unless frames share blocks. Identical 8x8 blocks are stored once, so a flat-coloured sprite
costs far less than a noisy one. This is the single biggest thing to design around.

---

## What works today

* **Art** - drag a PNG onto the window. Must be the five guide greys (`000000 404040 808080 BFBFBF
  FFFFFF`) plus transparency, or the exact colours of one of the 50 palettes. Anything else is named and
  refused in red.
* **Tiles** - pick which sheet is the map's, set 8/16/32/64, give each tile a behaviour: solid, water,
  deep, hurts, heals, slows, cover, ledge, door.
* **Map** - five layers, the top two drawn over the player. Paint, fill, rectangle, pick, erase. Per-cell
  palette. A frame follows your cursor showing exactly one screenful.
* **Game** - screen size, movement, camera, health, inventory, stealth, day and night.
* **Meters** - health, hunger, stamina, anything. They draw on the HUD and they tick in the exported game.
* **Triggers and actions** - regions that do things. Words, items, meters, variables, sounds, music,
  going to another map. **These run in the exported cart.**
* **Sounds and music** - written in the console's own notation, played through the console's own mixer.
  Exported as `sfx.txt` and `music.txt` unchanged.
* **Export** - builds a cart, checks both budgets, refuses with a reason. Then `moonboy-emu --pack` and
  you are playing it.

## What does NOT work yet, so do not plan around it

* **Enemies, NPCs and mounts are authored but not placed.** You can define a Shambler completely -
  frames, speed, senses, corpse - and there is no way to put one on a map yet. The tabs are real; the
  placement is not.
* **One sheet per game.** The shared-bank/per-area-bank change is agreed but not built. 256 total.
* **No menu, HUD layout or cutscene editors.** The HUD draws meters in corners and that is all.
* **No dialogue trees.** The "Show some words" action is a single box.
* **Quests, crafting, farming, factions, statuses, projectiles** are authored and saved but the engine
  does not act on them yet.

---

## A first session, in order

1. **Draw one tileset first, not your best one.** 128 x 96 pixels, 16px cells, 48 tiles: grass, road,
   wall, floor, water, rubble, door, a few bits of detail. Guide greys only. Drop it on the window.
2. **TILES tab** - mark the wall and water solid. Everything else floor for now. This is what makes the
   map walkable.
3. **MAP tab** - make a map **no bigger than 32 x 32**. Paint a street and a building you can walk into.
   Put the roof on **Over 1** so you can walk under it.
4. **GAME tab** - set the title to Moon of the Dead. Leave the screen at 320 x 240. Set the player's
   first frame and where they start.
5. **Draw the player**: 16 frames in a row - four walking frames each for up, right, down, left, in that
   order. At 16x16 that is 64 tiles, so keep it simple and reuse shapes.
6. **METERS** - Health is already there. Add Ammo if you like. They will show up in the game.
7. **TRIGGERS** - put one on the building door: when the player steps in, show some words.
8. **Export.** Read the tile count. Then pack and play it.

```
moonboy-emu --pack game.mbc <your project>-cart
moonboy-emu game.mbc
```

---

## Drawing to the budget

Three habits that pay for themselves:

* **Reuse 8x8 blocks on purpose.** A 16x16 wall whose four quarters are identical costs 1 tile, not 4.
* **Keep sprites flat.** Noise is what makes blocks distinct, and distinct blocks are what cost.
* **Draw in one palette's colours** rather than the greys if you want to see the real look while you
  work - Moon Studio recognises it and tells you which palette it was.

---

## What to send me when something is wrong

The export report, the tile count, and what you expected to happen instead. If the editor does something
stupid, say which tab and what you clicked - that is usually enough for me to find it, and it is a lot
faster than me guessing.
