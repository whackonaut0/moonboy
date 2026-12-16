# Hello: the smallest Moonboy game

Two files make a game here, and this folder holds both:

| File | What it is |
|---|---|
| `hello.apollo` | the project. Open this in Moonside Editor. |
| `hello.apollo.world` | the maps. Moonside Editor looks for it beside the project, by name. |

Open `hello.apollo` in Moonside Editor, press **Export**, and you have a cart you can run.

## Why this is worth reading

Moonside Editor writes every field it knows about whenever you save, so a project saved from the editor is
about 1,300 lines even when the game is tiny. This one is about 25, because **a field that is not
there takes its default**. That is the whole trick, and it is why this file is readable.

The first time you press save, Moonside Editor will rewrite it at full length and these comments will go.
That is expected. This README is the copy that lasts.

## What is actually in it

**`[gameplay 0]`** — the game itself.

* `title` is what the home screen shows.
* `player_spr` is which sprite the player is. 4096 is the first sprite of the second sheet page.
* `start_x`, `start_y` are the tile the player starts on. Tiles, not pixels.
* `walk` and `run` are tiles per frame. **Leave them out and the player does not move.** That is not
  an error and nothing will warn you: a field that is not set reads as zero everywhere in Moonboy.
  It is the single most likely reason a first game seems broken.

**`[sound 0]`** — one sound effect. `steps` is the tune, as `note:length` pairs. `shape` picks the
kind of noise. Everything else about a sound has a default worth starting from.

**`hello.apollo.world`** — one 10 x 8 map. Each cell is `tile:palette`, comma separated, row by row.
Tile 7 is the wall around the edge, tile 1 is the floor. The whole map is the twelve lines under
`layer 0` and you can read it like a picture, which is the point.

## Things that will surprise you

**The exported cart is about 1.4 MB and almost none of that is your game.** Your half of it is a few
kilobytes. The rest is the default soundfont (1.1 MB, the 48 instruments every Moonside Editor project ships
with) and a blank sprite sheet. A cart may be up to 5 MB, so there is plenty of room - but do not be
alarmed that "hello" is not 4 KB.

**There is no LED action in Moonside Editor.** The console has four LEDs under the screen and a cart can
drive them from Lua with `led()` and `ledall()`, but the editor has no event for it yet. If you want
the lights, that part has to be written by hand for now.

## Where to go next

* Change `title`, press Export, and watch the home screen change. Smallest possible round trip.
* Paint on the map in Moonside Editor and look at `hello.apollo.world` afterwards to see what changed.
* `docs/APOLLO.md` is the editor. `docs/API.md` is what a cart can do. `docs/LLM_GUIDE.md` is the
  one to hand to a language model if you want it to write a game for this console.
