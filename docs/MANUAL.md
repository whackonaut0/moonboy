![](manual/cover.png)

# Moonboy — the manual

**Version 0.22.0 · reviewed 2026-12-26 (UTC)**

Moonboy is a handheld games console you build yourself, and the tools to make games for it. This
manual covers all three pieces: the **console** (hardware and firmware), the **SDK** (what a game
can do), and **Moon Studio**, the editor in this tree you make games in. The Director's wider
editor family and roadmap are in `docs/EDITORS.md`.

> **Nothing in this manual has been run on real hardware yet.** Everything described here works in
> the emulator and is built from the firmware source, but the first board has not been assembled.
> Where something is an expectation rather than a measurement, it says so.

The screenshots throughout use **Moon of the Dead**'s real sprite and tile work, because an editor
full of grey boxes teaches nothing.

---

## Contents

1. [What Moonboy is](#1-what-moonboy-is)
2. [The hardware](#2-the-hardware)
3. [The firmware](#3-the-firmware)
4. [The cart](#4-the-cart)
5. [The SDK: what a game can do](#5-the-sdk-what-a-game-can-do)
6. [Moon Studio: the editor](#6-moonstudio-editor-the-editor)
7. [Making a game, start to finish](#7-making-a-game-start-to-finish)
8. [Sound](#8-sound)
9. [Running and testing](#9-running-and-testing)
10. [Reference](#10-reference)

---

## 1. What Moonboy is

Moonboy sits between a Game Boy Color and a Game Boy Advance. It is deliberately not a modern
machine with retro styling — the limits are real, they are fixed in the console, and every game
made for it lives inside the same ones.

**The three pieces:**

| | What it is | Where it runs |
|---|---|---|
| **The console** | an ESP32-S3 dev board in a printed shell, 320 × 240 screen | in your hands |
| **Moon Studio** | the editor in this tree (`moonstudio/`) — maps, sprites, sound, game logic, no code required (editor family roadmap: `docs/EDITORS.md`) | your computer |
| **The SDK** | the Lua API a cart can call, for people who do want code | inside a cart |

### The one rule that shapes everything

**A game cannot define its own colours.** The console has **50 palettes of 5 shades each** — 250
colours — and they are fixed in the firmware. A game picks a palette per sprite, per tile, per
drawing call. It cannot invent a colour.

This is the charm and it is not negotiable. It is why Moonboy games look like they belong to the
same machine, the way Game Boy Color games do. A pixel is one byte: `palette × 5 + shade`.

Most palettes run **1 (darkest) to 5 (lightest)**; artist-order palettes keep their artist's listed order. Shade **0** means transparent.

On 2026-12-19 (UTC) the palette roster was amended and the palettes were reordered. Carts built before that date may render with different colours because palette indices changed; rebuilt carts use the new indices. See `docs/PALETTES_MIGRATION.md`.

### What the three names mean

* **Moonboy** — the console.
* **Moon Studio** — the editor in this tree (`moonstudio/`); the Director's editor family and roadmap are in `docs/EDITORS.md`.
* **Moon of the Dead** — the game being made to prove the whole chain works. Its art is in this manual.

---

## 2. The hardware

The console is an **unmodified commercial dev board**. There is no custom circuit board, because the
goal is that somebody else can build one from a parts list and a guide, not fabricate a PCB.

**Board: Waveshare ESP32-S3-Touch-LCD-2.8 (SKU 27690)**, about $26.

| | |
|---|---|
| Chip | ESP32-S3R8, dual core, 240 MHz |
| PSRAM | 8 MB — where the cart and the Lua heap live |
| Internal SRAM | 512 KB — where the screen and the tile sheet live, because it is fast |
| Flash | 16 MB — firmware, the built-in sounds, and a ~12 MB cart partition |
| Screen | 2.8 inch, 240 × 320 panel driven sideways as **320 × 240** |
| Touch | capacitive. Two revisions exist: **CST328** at address 0x1A, **CST3530** at 0x58. The firmware probes for both |
| Sound | PCM5101 DAC — a real audio chip, not a buzzer |
| Size | 73.06 × 50.54 mm |

**What you add:** a short 5 V WS2812B ECO LED segment (8 LEDs, about 13.3 cm) with an SN74AHCT125N level
shifter and an MT3608-type 5 V boost module (set to 5.0 V, rated 1 A or more) for battery
power, a 3.7 V lithium battery, and an MCP23017 I2C button expander with a button set. The
speaker comes with the board. This is a bench prototype for now: no case. The build guide is
`docs/BUILD.md`; the first-power-on checklist is `docs/BRINGUP_ONE_PAGE.pdf`.

**LED strip power:** the strip runs from USB 5 V (J8 pin 2 VBus) or, on battery, from the
boost module. Set the boost output to 5.0 V with a multimeter before connecting the strip.
Never connect the strip 5 V to VBus and to the boost output at the same time (see
`docs/BUILD.md` §4).

**Buttons:** the prototype uses an MCP23017 I2C expander at 0x20 on the shared I2C bus
(GPIO10/11), with active-low buttons to GND on GPA0-GPA6, GPB0 and GPB1: D-pad (GPA0-3), A
(GPA4), B (GPA5), X (GPA6), Y (GPB0), START (GPB1). The firmware enables the expander's
internal pull-ups, so no external resistors are needed. No spare GPIO is spent on buttons;
GPIO15, GPIO43 and GPIO44 stay free and UART0 stays. Until the expander is fitted, BOOT
stands in for A / START.

### How it compares

| | Game Boy Color | **Moonboy** | Game Boy Advance |
|---|---|---|---|
| Screen | 160 × 144 | **320 × 240** | 240 × 160 |
| Colours on screen | 56 | **250** | 32,768 |
| Game size | up to 8 MB | **5 MB** | up to 32 MB |
| Sound | 4 chip channels | **12 sample voices** | 2 chip + 2 sample |
| Written in | assembly / C | **Lua**, or no code at all | C |

Moonboy's screen is bigger than either, its colour count sits between them, and its sound is closer
to an SNES than a Game Boy — it plays **recorded samples**, not synthesised chip tones.

---

## 3. The firmware

The firmware is C, built with ESP-IDF 5.5.4 or newer. Its job is to put a cart on the screen and
get out of the way.

### What happens when you switch it on

1. **Hardware report.** The firmware logs what it found over USB serial: PSRAM size, free internal
   SRAM, which touch controller answered, the screen mode, the audio rate, and an I²C scan. This is
   the single most useful thing on the console and it is why the bring-up checklist is built around
   reading it.
2. **Memory allocators are installed.** Moonboy splits memory in two and tells the core which is
   which:
   * **fast** — internal SRAM, for the framebuffer and the tile sheet. These are touched every
     frame, so they must not sit on the slower PSRAM bus.
   * **bulk** — PSRAM, for the map, the palette map, and the cart itself.
3. **The system cart loads.** The launcher is itself a Moonboy cart (`system/`), not special
   firmware code. It draws the three-panel cart gallery, the selector meter, the info panel, and the settings screen.
4. **You pick a game cart** and it is read off the SD card, validated, and run. (The launcher and the diagnostics cart are system software built into the firmware; games are never built in and load from the SD card only.)

### The memory budget, and the one number that matters

A game needs, in internal SRAM:

| | |
|---|---|
| Tile sheet | 256 KB |
| Sprite flags | 4 KB |
| Framebuffer | 75 KB |
| DMA strips | ~25 KB |
| **Total** | **~335 KB**, of 512 KB |

The firmware measures the remainder at boot. The framebuffer stays in internal SRAM
unconditionally.

### When something looks wrong

The firmware has `menuconfig` options for the things that commonly come out wrong on a hand-built
board. The diagnostics cart names the right one on screen for each symptom:

| Symptom | Option |
|---|---|
| Image upside down or mirrored | `CONFIG_MB_LCD_ORIENTATION` |
| Orange looks blue, blue looks brown | `CONFIG_MB_LCD_SWAP_BYTES` |
| Touch is mirrored or offset | `CONFIG_MB_TOUCH_MIRROR_X` / `_Y` |

---

## 4. The cart

A cart is a `.mbc` file — a folder of files packed into one. A game cart goes on the microSD card in
a folder called `carts`. Games load from the SD card only and are never built into the firmware.

**What is in one:**

| File | What it is |
|---|---|
| `main.lua` | the game. **This is the only required file** |
| `meta.txt` | recommended: title, author, screen size, palette and id. A cart without it still loads |
| `sheet.png` | the sprite and tile art |
| `map0.lua` … | the maps |
| `data.lua` | everything Moon Studio authored — enemies, items, triggers, dialogue |
| `bank.mbsf` | the game's own instruments (see [Sound](#8-sound)) |
| `cover.png` | optional cover art, at most 64 x 96, shown on the cart's panel in the launcher carousel (same art rules as `sheet.png`). Without one the panel shows a clean placeholder; a cart without a cover works unchanged. Make it look good — it is what players see when they browse their games. Moon Studio copies a `cover.png` kept beside the project on export. |

### The limits

| | |
|---|---|
| Cart size | **5 MB** |
| Files in a cart | 80 |
| Lua heap | **2 MB** |
| Save data | 4 KB |
| Tile sheet | 512 × 512 |
| Map | up to 256 × 256 tiles |

The 5 MB cart and the 2 MB heap are **one decision**. They both come out of the same 8 MB of PSRAM
and neither moves without the other.

### The rule that catches everyone once

**A field that is not set reads as zero.** Not nil, not an error — zero. The exporter leaves zero
values out of the cart to save space, and the engine reads a missing field as zero.

This is a real contract, and it has a real consequence: *if you do not set a walk speed, your player
does not move, and nothing warns you.* That is not a bug. It is the single most likely reason a
first game seems broken.

---

## 5. The SDK: what a game can do

Games are written in **Lua 5.4**. A cart has two functions:

```lua
function _update()   -- called 60 times a second: read buttons, move things
end

function _draw()     -- called 60 times a second: draw the frame
end
```

That is the whole lifecycle. There is no main loop to write.

### A game in twelve lines

```lua
local x, y = 160, 120

function _update()
  if btn(LEFT)  then x = x - 2 end
  if btn(RIGHT) then x = x + 2 end
  if btn(UP)    then y = y - 2 end
  if btn(DOWN)  then y = y + 2 end
  if btnp(A)    then sfx(0) end
end

function _draw()
  palette(13)              -- choose a palette
  cls(1)                   -- fill with its darkest shade
  spr(0, x, y)             -- draw sprite 0 where the player is
  text("MOONBOY", 8, 8, 5) -- lightest shade
end
```

### The API, by what it is for

**Drawing**
`cls` `color` `pset` `pget` `ppal` `line` `rect` `rectfill` `circ` `circfill` `camera` `clip`
`palette`

**Text**
`text` `textw` `font` `font_name` `fontline` — eight fonts are built in.

**Sprites and tiles**
`spr` `sprrow` `sget` `sset` `fget` `fset`

**Maps**
`map` `mget` `mset` `mpal`

**Input**
`btn` (held) `btnp` (pressed this frame) `touch` `touchp` `touchr`

**Sound**
`sfx` `music` `inote` `silence` `sfx_playing` `music_playing` `instrument_name` `instrument_keys`

**Lights**
`led` `ledall` — the eight LEDs the firmware drives (`led` index 0..7).

**Saving**
`savedata` `loaddata` — 4 KB per cart.

**Time and chance**
`time` `frames` `setfps` `rnd` `irnd` `srand`

**About the machine**
`mem` `hwinfo` `print` `include`

### Constants a cart gets for free

`LEFT RIGHT UP DOWN A B X Y START` · `SCREEN_W SCREEN_H` · `PALETTES` (50) · `FONTS` ·
`SHEET_COLS SPRITES` · `MAP_W MAP_H`

> **Use `SCREEN_W`, never `320`.** A cart may ask for a 160 × 120 screen in its `meta.txt`, and
> carts that wrote the number down all broke the day the screen changed.

### `hwinfo()` — asking the machine about itself

Returns a table of read-only facts. It is a **report, not a handle**: nothing a game writes to it
changes anything.

```lua
local h = hwinfo()
if h.hardware then
  -- only on a real board: sram_free, sram_flat,
  -- psram_total, psram_free, touch, board
  text("PSRAM " .. h.psram_free, 8, 8, 5)
end
-- always available, everywhere:
-- cart_bytes, lua_used, lua_limit, screen_w, screen_h, fps
```

**Always check `h.hardware` first.** On a desktop the hardware keys are absent, so you get `nil`
rather than a zero that looks like a measurement.

---

## 6. Moon Studio: the editor

> **Note (2026-12-22 UTC):** Moon Studio is retired as the product plan; the Director's editor
> family and roadmap are in `docs/EDITORS.md`. The `moonstudio/` tree and the Moon Studio editor
> described in this section still exist and still build.

Moon Studio is where games get made. You can build a complete Moonboy game in it without writing a line
of code — and if you want code, the Lua is right there underneath.

### How it is laid out

Moon Studio has **23 tabs**, which would be an obstacle as one long row. They are grouped into **seven
families** along the top. Pick a family, and its tabs appear on the second row.

```
  WORLD      RULES       ACTORS     THINGS        SOUND     LOGIC      PLAY
  ───────    ────────    ───────    ──────────    ──────    ────────   ────────
  ART        GAME        ENEMIES    WEAPONS       SOUNDS    TRIGGERS   QUESTS
  TILES      METERS      NPCs       PROJECTILES   MUSIC     ACTIONS    CRAFTING
  MAP        VARIABLES   MOUNTS     ITEMS                   TALK       FARMING
                                    EFFECTS                            FACTIONS
                                    STATUSES
```

* **WORLD** is where you build.
* **RULES** is how the game behaves.
* **ACTORS** is what moves.
* **THINGS** is what they use.
* **SOUND** is what you hear.
* **LOGIC** is what happens when.
* **PLAY** is what the player is doing it all for.

Top right stays put wherever you are: `export`, `play`, `undo`, `redo`, `save`, `reload`, and a skin
picker.

> **Empty tabs explain themselves.** A tab with nothing in it tells you what the thing *is*, why you
> would want one, and puts the button right where you are looking. You do not have to already know
> what a Status or a Faction is for.

---

### 6.1 ART — getting your pictures in

![The ART tab, with Moon of the Dead's sheet imported](manual/art.png)

**Drag a PNG onto the window. That is the whole import.** Drop the same file again after editing it
and it refreshes in place — no re-importing, no re-assigning.

**Project cover.** The ART tab also holds the project's cover, the picture the launcher carousel
shows. Drag a PNG onto the **PROJECT COVER** box on the right; drop it on the box for the cover, or
anywhere else on the window for a sheet. The maximum is 64 × 96: a bigger image is refused with a
plain message and the cover you already had stays. As with art, colours outside the five guide greys
bring the same warning box and are snapped to the nearest grey, but the cover is still allowed. The
cover shows in the box as soon as it is imported, re-dropping it refreshes it in place, and the file
is kept as `cover.png` beside the project for export to copy into the cart.

Down the left:

* **Cut into squares of** — `8`, `16`, `32`, `64`. Moon of the Dead's sheet is cut at 16, giving
  10,000 pictures in a 100 × 100 grid.
* **Show in** — which palette to preview the art through.
* **Shades** — how the art's greys become the console's five shades:

| Mode | What it does | When |
|---|---|---|
| **Nearest** | snap each pixel to the closest of five | art already drawn in the five console greys |
| **Spread** | stretch the art's own light-to-dark range across all five | photos, anti-aliased art, anything that collapses to two shades under Nearest |
| **Silhouette** | everything solid becomes one shade | shadows, masks |

* **Nothing is** — what counts as transparent: the alpha channel, the corner pixel, the darkest, or
  the lightest colour.
* **Levels** — shifts the banding when a reduction lands badly.

**The warning box matters.** In the screenshot it reads *"4770 pixels are not console colours"* and
names them. Those pixels were snapped to the nearest shade, which usually looks fine — but if your
art comes back muddy, this is why. Redraw in the five guide greys and the import becomes exact:

```
#000000   #404040   #808080   #BFBFBF   #FFFFFF
```

At the bottom: **Use as the map tileset**, which hands this sheet to the TILES tab.

---

### 6.2 TILES — telling the floor from the wall

![The TILES tab, Moon of the Dead's tiles with behaviours](manual/tiles.png)

The sheet on the right is the same art. Click a tile and say what it *does*:

* **Floor** — walk over it, nothing happens.
* **Wall** — you cannot walk through it.
* …and the rest of the behaviours in the dropdown.

**Shift-click copies the behaviour you just set onto the tile you click.** For a dungeon wall drawn
as twelve pieces, that turns twelve clicks into one plus eleven.

This is the difference between a picture of a room and a room. Until a tile is marked as a wall, the
player walks straight through it.

---

### 6.3 MAP — building the place

![The MAP tab with a room painted and actors placed](manual/map-painted.png)

The heart of the editor.

**The toolbar across the top of the canvas** — Paint, Fill, Rectangle, Pick, Erase, **Actors**,
**Triggers**. The last two switch what you are placing rather than how you are painting, and the
title above the map always says which mode you are in: *"placing actors"*, *"drawing triggers"*,
*"painting on Ground"*.

**Layers**, down the left, bottom to top:

| Layer | What goes on it |
|---|---|
| Over 2 | in front of the player |
| Over 1 | in front of the player |
| Objects | furniture, barrels, things that sit on the floor |
| Detail | cracks, stains, rugs |
| **Ground** | the floor. **Paint this one solid, with no gaps** |

*Dim the other layers* makes the one you are on readable while you work.

**Play from here.** `ctrl+click` anywhere on the map sets a test-start marker, then press
**> Play from here** and the game starts at that spot. You do not walk from the entrance every time
you want to test the room at the far end.

---

### 6.4 GAME — the rules of the whole game

![The GAME tab](manual/game.png)

One screen, and it decides more than any other.

* **Game title**, the player's **first frame**, **size**, and **palette**.
* **Genre** — Action RPG, platformer, and so on. *This changes which fields the editor shows you.*
  Fields that do not apply to your genre stay hidden rather than cluttering the page.
* **Camera angle** — top-down or side-on.
* **Movement** — free in 8 directions, 4 directions, grid.
* **Walk speed** and **Run speed**, in tiles per frame.

**Side-on platformers work end to end.** Pick Genre *Platformer* and Camera angle *Side-on*: a new
project seeds gravity on, jump 3 tiles, coyote time and variable jump so it plays without fixing
fields first. Paint the floor with a **Solid** tile and platforms with **Ledge** (one-way: stand on
top, pass through from below and the sides, DOWN+A drops through). Side-on controls: **A** jumps,
**B** runs, **Up** talks/attacks/gets on mounts, **X** uses items/crafts/plants, **Y** changes quick
slots. Authors can change those buttons in the GAME tab (Jump, Run, Talk/attack, Use, Quick slots).
Turn on **Players can change the buttons** and the START menu gets a **CONTROLS** list so players can
rebind them. Enemies and mounts keep their top-down movement in side-on (a known limitation).

> **Set the walk speed.** A game whose walk speed is left at zero has a player who does not move,
> and nothing warns you. See [the zero rule](#the-rule-that-catches-everyone-once).

Every field has a **`?`** beside it. Click it for a plain-language explanation of what that field
does — written for somebody who has not used an editor like this before.

---

### 6.5 SOUNDS and MUSIC

![The SOUNDS tab with the piano roll](manual/sounds.png)

**The piano roll** is the main surface. Click to write a note, drag to draw a run, click again to
take it out. The wheel moves up and down the keyboard.

Above it, two ways to work:

* **Sliders** — pick a starting point (*Laser*, *Blip*, *Coin*, *Jump*, *Hurt*, *Explosion*,
  *Powerup*, *Footstep*, *Pickup*, *Alarm*, *Sweep*, *Thud*), then push sliders around. **The notes
  rewrite themselves as you move a slider**, so you can hear the shape change.
* **Draw it in by hand** on the roll, and the notes are yours.

**randomize** and **mutate** are there for when you do not know what you want yet: randomize throws
a new sound at you, mutate nudges the one you have.

Each sound names an **Instrument** — one of the console's, or one your cart carries.

---

### 6.6 TRIGGERS and ACTIONS — making things happen

A **trigger** is a box you draw on the map that says *when*. An **action** is a step that says
*what*. A trigger holds a list of up to 16 steps, run in order.

The **When** dropdown offers eight choices: **The player steps in** (inside the box), **The player
leaves** (crosses from inside to outside), **The player presses the button here** (inside the box
and A is pressed), **The map starts** (once, on the first frame after the map loads), **A timer,
over and over** (every number of seconds set in Every), **A variable changes** (any game variable
changes value), **An actor here dies** (an enemy or NPC inside the box dies), and **The player
touches it** (overlapping the box, without pressing A).

**To make something happen:** go to the MAP tab, switch to **Triggers**, drag a box over the spot,
and the panel on the left fills in — name, when it fires, size, and a line per step. Press
**"Say what happens >"** and it takes you to the step list.

**Each step can have its own "Only if"** — an item the player must hold, or a variable that must
have a certain value. The condition shows in gold on the step's own row, so you can read a whole
trigger at a glance without opening anything.

`Stop here` is a step like any other: when it runs, the rest of the list does not.

![The TRIGGERS tab](manual/triggers.png)

---

### 6.7 The rest, in brief

| Tab | What it is for |
|---|---|
| **METERS** | health, stamina, hunger — anything with a bar |
| **VARIABLES** | numbers the game remembers; what triggers test and set |
| **ENEMIES / NPCs / MOUNTS** | who is in the world and how they behave |
| **WEAPONS / PROJECTILES** | what hits what, and what flies |
| **ITEMS / EFFECTS / STATUSES** | what you carry, what it does, what it does to you |
| **MUSIC** | longer pieces, same roll as SOUNDS |
| **TALK** | dialogue |
| **QUESTS / CRAFTING / FARMING / FACTIONS** | the long game |

> **Honest note:** top-down games and side-on platformers both work end to end today, including
> items, NPCs, combat, crafting, mounts and quick slots in both views, and shallow water makes noise
> when you move through it in both views. A new Side-on project is seeded with gravity on and jump
> 3 tiles. A project saved before the side-on fields existed previews the same as it exports (falls).
> Enemy and mount movement stays top-down in side-on; pits and the top-left cover cell stay
> reported-only for now. There are 20 fields the editor can author that the engine does not read
> yet; each is listed with its reason in the source, the guard matches whole field names, and the
> build fails if anyone adds a new one without saying why.

---

## 7. Making a game, start to finish

### The smallest thing that works

`sdk/examples/hello/` is a complete game in about **25 lines** of project file, against the ~1,300
Moon Studio writes when it saves. It is small because **a field that is not there takes its default**.

```
sdk/examples/hello/
  hello.moonstudio          the project — open this in Moon Studio
  hello.moonstudio.world    the maps — Moon Studio finds it by name, beside the project
  README.md             every line of it explained
```

Try it without the editor at all:

```
build-linux/moonstudio/moon-studio sdk/examples/hello/hello.moonstudio --export /tmp/hello
build-linux/emu/moonboy-emu /tmp/hello.mbc
```

![The hello example running](manual/console-hello.png)

> The first time you press **save**, Moon Studio rewrites the project at full length and any comments in
> the file disappear. That is expected — explanations belong in a README beside it, not inside it.

### The nine steps

1. **Draw your art** as a PNG, in the five console greys, cut to a grid of 8, 16, 32 or 64.
2. **ART tab** — drag the PNG on. Check the warning box is quiet. Press *Use as the map tileset*.
3. **TILES tab** — mark which tiles are walls. Shift-click to spread a behaviour.
4. **MAP tab** — paint the Ground layer solid, then the Detail and Objects on top.
5. **GAME tab** — title, the player's first frame, genre, **and the walk speed**.
6. **MAP tab, Actors mode** — place the player's start and anyone else who belongs there.
7. **SOUNDS tab** — make a few sounds. Start from a preset and push sliders.
8. **MAP tab, Triggers mode** — draw a box where something should happen, give it steps.
9. **export**, then **play**. Or `ctrl+click` a spot and press **> Play from here**.

### What you get

Exporting writes a cart folder and packs it to a `.mbc`.

**Your game's instruments travel with it, trimmed to what you use.** The editor starts from the
48-instrument default soundfont (1.1 MB), but on export it writes only the instruments your
project's sounds name, keeping their original numbers. A game with one sound and one instrument
comes out in tens of kilobytes, not a megabyte; a project with no sounds carries no `bank.mbsf` at
all and falls back to the console's three instruments.

---

## 8. Sound

Moonboy is a **sampler**, not a sound chip. It plays recorded 8-bit samples, which is why it sounds
closer to an SNES than a Game Boy.

| | |
|---|---|
| Output | 22,050 Hz mono, through the PCM5101 DAC |
| Voices | **12** playing at once |
| Lanes | 4, for sound effects and music |

### Two banks, and only one at a time

**The console's own bank is three instruments** — Harp, Marimba, Vibraphone — about 131 KB, living
in flash. It is deliberately small: it exists for the launcher's boot chime and menu sounds, not for
your game.

**Your game brings its own.** A cart can carry a `bank.mbsf` file with its own instruments, and
Moon Studio writes a trimmed copy of the default 48-instrument soundfont in every cart it
exports: only the instruments the project's sounds use, with their original numbers kept. A cart
whose project has no sounds has no `bank.mbsf` and uses the console's three.

> **A cart's soundfont replaces the console's bank entirely while that cart runs.** It does not
> overlay it. A cart with its own instruments cannot reach the console's three, and does not need to.

### Why no streaming

A cart is held whole in memory already, so a soundfont inside one costs its own bytes and nothing
more. There is nothing to stream *from*. If a game one day needs music that will not fit in 5 MB,
streaming has been costed and written down — 8 KB a voice, ~9% of SD bandwidth — but it buys
nothing today.

---

## 9. Running and testing

### The emulator

`moonboy-emu` runs carts on your computer, bit-identically to the console — all the audio maths is
integer-only so every platform gives the same result.

```
moonboy-emu path/to/cart.mbc          run it
moonboy-emu --pack out.mbc folder/    pack a folder into a cart
moonboy-emu --home                    the launcher, as the console shows it
```

**Keys:** arrows = D-pad, Z = A, X = B, A = X, S = Y, Enter = START, F5 restart,
F9 screenshot, F11 fullscreen, Tab fast-forward, Esc menu.

**Headless, for scripts and tests:**

```
moonboy-emu cart.mbc --headless --frames 60 \
    --input "10-20:A+RIGHT;30:START" --png shot.png --wav out.wav
```

### The diagnostics cart

`sdk/carts/diag` is what you run on a board you have just soldered. Six pages — **X** forward,
**Y** back, START held 3 s to leave. Each page tests one thing and names the `menuconfig` option to
change when it looks wrong.

| | | |
|---|---|---|
| ![](manual/console-screen.png) | ![](manual/console-touch.png) | ![](manual/console-palettes.png) |
| **1 SCREEN** — orientation, colour order, every edge of the border visible | **3 TOUCH** — the cross must sit under your finger and reach 319,239 | **4 PALETTES** — all 50, then one at a time |

![The FACTS page](manual/console-facts.png)

**Page 6 FACTS is the one to photograph.** It shows what the firmware measured at boot — PSRAM, free
internal SRAM, what a game is left with, which touch chip answered, the cart size and
the Lua heap. These are the same numbers the serial log prints, on the screen, with no laptop on the
bench.

### On real hardware

`docs/BRINGUP_ONE_PAGE.pdf` is one printable page with blanks to write in. Its two stop conditions
are agreed in advance so nobody improvises at midnight:

* **STOP** — PSRAM reads 0.
* **STOP** — neither touch address answers.

---

## 10. Reference

### Build it

```
cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux
ctest --test-dir build-linux
```

Needs CMake, a C compiler, SDL2, and Python 3 with Pillow. **45 tests must pass** on Linux (Windows registers 38 of 45; the seven UNIX-only tests are in `emu/CMakeLists.txt:24-37`).

Firmware: `cd firmware && idf.py set-target esp32s3 && idf.py build`, then
`idf.py -p <PORT> flash monitor`.

### Moon Studio on the command line

| Flag | What it does |
|---|---|
| `<project.moonstudio>` | open a project |
| `--export DIR` | export a cart and quit |
| `--import FILE.png` | import art |
| `--tab N` / `--skin N` | open on a tab / with a skin |
| `--shot FILE.png` `--frames N` | screenshot after N frames |
| `--write-demo FILE` | write a full demo project |
| `--selftest` and the `--check-*` family | the editor's own tests |

There is no `--help`; running it with no arguments opens the editor.

### Where things are

| | |
|---|---|
| `core/` | the console — portable C, no platform code |
| `firmware/` | ESP32-S3 firmware |
| `emu/` | the desktop emulator |
| `moonstudio/` | the editor |
| `sdk/carts/` | diag, slope, storm |
| `sdk/examples/hello/` | the smallest game |
| `system/` | the launcher, itself a cart |
| `docs/` | this manual, BUILD, BRINGUP, API, LLM_GUIDE, the ledger |
| `tools/` | generators and checks |

### The documents worth knowing

| | |
|---|---|
| `docs/DECISIONS_LEDGER.md` | what is decided, what waits for hardware, what nobody has decided. **Read this first.** |
| `CONSTITUTION.md` | the rulings, with reasons |
| `docs/BRINGUP_ONE_PAGE.pdf` | hardware day, one page |
| `docs/LLM_GUIDE.md` | hand this to a language model to have it write a Moonboy game |
| `docs/API.md` | every call, in detail |

### Writing a game with an AI

Moonboy is built for it. `docs/LLM_GUIDE.md` is written to be pasted into a model's context — it
holds the limits, the palette rules, the API and the traps. The intended workflow is copy and paste
between you and whichever model you like, not a plugin and not a local model wired into Moon Studio.
