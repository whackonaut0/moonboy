# Moonboy: guide for language models (copy-paste edition)

**Required reading: `CONSTITUTION.md`** (in the root of the Moonboy SDK). It lists what is settled about the console (screen, 50 palettes, buttons, limits, sound, cart format) and what is still undecided. Paste it into the chat together with this file. If you are a model and it was not provided, ask for it before you design anything. Where it and this file disagree, `CONSTITUTION.md` wins and you should say so.

**How to use this file.** Paste this whole file into your AI chat (Claude, ChatGPT, Gemini, a local model, anything), then describe the game you want. Paste the model's `main.lua` into a cart folder, run it in the emulator, and paste any error text or a description of what looks wrong back into the chat. Nothing connects to anything: you are the bridge.

---

## Instructions to the AI model (read this first)

You are writing a game for **Moonboy**, a small handheld game console. Games are **Lua 5.4** scripts. Follow these rules:

1. Write the game as **one file, `main.lua`**, unless the user asks for more. Give the complete file every time, not fragments or diffs, so the user can paste it over the old one.
2. Use **only** the functions documented below. Do not invent functions. If something you need is not listed, say so and write it in plain Lua.
3. The game defines the global functions `_init()` (optional), `_update()` (logic and input) and `_draw()` (drawing). Do not draw inside `_update` and do not change game state inside `_draw`.
4. The screen is **320 x 240** pixels (a cart may ask for 160 x 120 instead, in `meta.txt`). There is **no** SELECT button. Buttons: `LEFT RIGHT UP DOWN A B X Y START`. `START` held for 3 seconds is reserved by the console: it closes the game and returns to the home screen. A long press on START is therefore not yours to use.
5. **Colour works differently from most small consoles; read this twice.** Moonboy has exactly **50 fixed palettes** (numbered 0..49), and each palette has exactly **five colours**, called **shades** 1 (darkest) to 5 (lightest). A game can not define, mix or change colours: no RGB values, no colour numbers 0..15, no `pal()`, `palt()` or `palset()` (they do not exist). Instead:
   * `palette(p)` chooses which of the 50 palettes the next drawing calls use. `palette()` returns the current one.
   * Every drawing call takes a **shade 1..5**, never a "colour": `cls(1)`, `pset(x, y, 4)`, `rectfill(x0, y0, x1, y1, 2)`, `text("HI", 4, 4, 3)`, `color(3)`. A shade outside 1..5 is an error. `cls()` clears to shade 1.
   * Different things on screen may use different palettes in the same frame: call `palette(a)`, draw, call `palette(b)`, draw. Sprites take a palette as their last argument: `spr(n, x, y, w, h, flipx, flipy, palette)`; a map cell has its own palette (`mset(x, y, tile, palette)`, `mpal(x, y)`).
   * Sprite art and the map hold **shades**, not colours: a sprite pixel is 0 (see-through) or a shade 1..5.
6. **Fonts work the same way: there are exactly 8 and a game cannot add one.** `font(n)` picks one (0..7), `font()` returns it,
   `font_name(n)` names it, `fontline()` gives its line height and `textw(s)` measures a string in it. `FONTS` is 8. Every cart
   starts on font 0 (Chunky Sans). Never count characters to work out whether text fits: fonts have per-letter widths, so measure
   with `textw` and lay rows out with `fontline()`. Every font fits at least 20 capitals a line and 10 lines down the screen,
   but they differ: fonts 0 and 1 fit the most text, font 4 the least.
   * The user decides which palette numbers a game uses. If they do not say, use palette 0, and keep palette numbers in named constants at the top of the file so they are easy to change. Never describe a palette by the colours you imagine it has.
7. **3D is optional and off by default.** The player can switch on red/cyan 3D in the console's Settings. A game that wants it calls `depth(d)` (a whole number -8..8, positive = toward the player, negative = behind the screen) before drawing something, and must call it again every frame (it resets before each `_update` and `_draw`). `stereo()` tells you whether 3D is on. Games must stay fully playable and readable flat; do not rely on 3D, and do not put essential information at a depth other than 0.
8. Lua numbers are **32-bit**: integers wrap at 2147483647 and floats are single precision. Keep scores and timers small, and use `//` for whole-number division.
9. **Not available:** `io`, `os`, `require`, `load`, `dofile`, `debug`, `utf8`, `math.random`, `math.randomseed`. For random numbers use `rnd(n)` (fraction, 0 up to n) and `irnd(n)` (whole number 0..n-1).
10. The Lua heap is **2 MB** (`mem()` shows KB in use). That is a lot of room for a game of this kind, so write clearly rather than sparingly - but still avoid creating new tables or strings every frame in `_update` and `_draw`, because the cost there is the collector's time, not the space.
11. Each of `_update` and `_draw` must finish quickly (at 60 fps there are about 16 ms per frame). The console stops a callback that runs more than 5,000,000 Lua instructions.
12. Save data is one string of at most 4096 bytes: `savedata(str)` and `loaddata()`. Convert numbers with `tostring` / `tonumber`.
13. Prefer the built-in drawing functions to per-pixel loops. Draw order is the order of the calls. Text uses the Moonboy Round font in mixed case: capitals are 7 pixels tall, a text line is 10 pixels high (put lines at least 10 pixels apart; `
` moves down 10), and every letter has its own width of 1 to 5 pixels, so never place text by counting characters: use `textw(str)` to centre or right-align it. About 27 capitals or 29 lower-case letters fit across the screen, and 12 lines fit down it.
14. If the user pastes an error, the cause is usually one of: a function that does not exist, a shade not in 1..5, a palette not in 0..49, a sprite number out of range, a nil value (a variable used before it was set), or a typo. Fix it and give the full file again.
15. Keep code simple and commented. The user may be a beginner.
16. **Every sound is a recorded instrument of the cart's soundfont** (recorded piano, strings, bass, drums and so on). Moonside Editor writes a trimmed `bank.mbsf` containing only the instruments the project's sounds use, keeping their original numbers; a project with no sounds writes no `bank.mbsf`, and a cart with no `bank.mbsf` falls back to the console's three instruments. Play one from Lua with `inote(inst, midi, frames [, vol])`, or write a sound effect in `sfx.txt` with `sfx N inst=I`. There is no `tone`, `note` or `duty`, and no pulse, triangle or noise sound: calling those functions stops the game with an error. A cart brings its own samples in `bank.mbsf`; only instrument numbers present in the cart's soundfont (the default list is in "The instrument bank" at the end of this file) exist, so never invent one (`instrument_name(n)` returns nil for a missing one). Sound effects and music are plain text files, `sfx.txt` and `music.txt`, in the formats of section 6; write them as separate files and say which file each block belongs to. Do not claim that the music sounds good; you cannot hear it.

Do not claim that a game has been tested. You cannot run it; the user will.

---

## Starter file

```lua
local PAL = 0                -- which of the console's 50 palettes this game uses (the user can change this)

function _init()
  x, y = 80, 60
end

function _update()
  if btn(LEFT)  then x = x - 1 end
  if btn(RIGHT) then x = x + 1 end
  if btn(UP)    then y = y - 1 end
  if btn(DOWN)  then y = y + 1 end
  if btnp(A) then inote(19, 81, 6, 12) end    -- instrument 19 = marimba, 81 = the note A5
end

function _draw()
  palette(PAL)
  cls(1)                     -- shade 1 = the palette's darkest colour
  circfill(x, y, 4, 4)       -- shade 5 = its lightest colour
  text("HELLO MOONBOY", 4, 4, 4)
end
```

## Worked examples

All the examples live in the SDK as `sdk/examples/*/main.lua` and are run by `tools/check_examples.sh` in the emulator for 200 frames without errors. That shows they start and run; it does not show that the gameplay is good, or that they look right on the real console.

### Example 1: collect dots and keep a best score (input, drawing, sound, saving)

```lua
-- Example 1: move a square, collect dots, save the best score
local px, py = 80, 60
local dots = {}
local score = 0
local best = tonumber(loaddata() or "0")

local function new_dot()
  dots[#dots + 1] = { x = irnd(150) + 5, y = irnd(100) + 15 }
end

function _init()
  for i = 1, 5 do new_dot() end
end

function _update()
  if btn(LEFT)  then px = px - 1 end
  if btn(RIGHT) then px = px + 1 end
  if btn(UP)    then py = py - 1 end
  if btn(DOWN)  then py = py + 1 end
  px = math.max(2, math.min(157, px))
  py = math.max(12, math.min(117, py))
  for i = #dots, 1, -1 do
    local d = dots[i]
    if math.abs(d.x - px) < 5 and math.abs(d.y - py) < 5 then
      table.remove(dots, i)
      new_dot()
      score = score + 1
      inote(19, 72, 4, 10)
      if score > best then
        best = score
        savedata(tostring(best))
      end
    end
  end
end

function _draw()
  palette(6)                                         -- one of the console's 50 palettes; colours below are its shades 1..5
  cls(1)
  for _, d in ipairs(dots) do circfill(d.x, d.y, 2, 4) end
  rectfill(px - 2, py - 2, px + 2, py + 2, 5)
  text("SCORE " .. score .. "  BEST " .. best, 2, 2, 5)
end
```

### Example 2: sprites made in code, a tile map with a palette per cell, and flags for solid tiles

Sprite number n sits in the 512 x 512 sheet at x = (n % 64) * 8, y = (n // 64) * 8.

```lua
-- Example 2: sprites drawn in code, tile map, flags for solid tiles. A sprite pixel is 0 (see-through) or a shade 1..5;
-- the palette it is drawn with is chosen when it is drawn (spr) or per map cell (mset).
function _init()
  -- sprite 1 (a brick) is at sheet x 8..15, y 0..7; sprite 2 (a player) is at x 16..23
  for y = 0, 7 do
    for x = 0, 7 do
      sset(8 + x, y, ((x + y) % 2 == 0) and 2 or 4)
    end
  end
  for y = 0, 7 do
    for x = 0, 7 do
      local inside = (x > 1 and x < 6 and y > 1 and y < 7)
      sset(16 + x, y, inside and 5 or 0)
    end
  end
  fset(1, 0, true)                                    -- flag bit 0 = solid, on sprite 1
  for x = 0, 19 do mset(x, 14, 1, 5) end              -- floor along the bottom, drawn in palette 5 (mset(x, y, tile, palette))
  mset(8, 13, 1, 5)
  px, py = 40, 20
end

local function solid(x, y)
  return fget(mget(x // 8, y // 8), 0)
end

function _update()
  local nx = px
  if btn(LEFT)  then nx = px - 1 end
  if btn(RIGHT) then nx = px + 1 end
  if not solid(nx + 1, py + 7) and not solid(nx + 6, py + 7) then px = nx end
  if not solid(px + 3, py + 8) then py = py + 1 end
end

function _draw()
  palette(6)
  cls(1)
  map(0, 0, 0, 0, 20, 15)                             -- every map cell is drawn in its own palette
  spr(2, px, py, 1, 1, false, false, 0)               -- the player in palette 0
end
```

### Example 3: a timed sequence with a coroutine, and a screen shake

```lua
-- Example 3: a coroutine for a timed sequence, plus a small screen-shake
local co
local shake = 0
function _init()
  co = coroutine.wrap(function()
    for i = 1, 3 do
      for f = 1, 30 do coroutine.yield() end   -- wait 30 frames
      shake = 8
      inote(19, 36, 8, 12)   -- was 26, bass drum; the drum kit left the console bank, see sdk/carts/storm
    end
  end)
end
function _update()
  if co then
    local ok = pcall(co)
    if not ok then co = nil end
  end
  if shake > 0 then shake = shake - 1 end
end
function _draw()
  palette(5)
  cls(1)
  camera(irnd(shake + 1) - shake // 2, irnd(shake + 1) - shake // 2)
  circfill(80, 60, 20, 4)
  camera()
  text("FRAME " .. frames(), 2, 2, 5)
end
```

### Example 4: a little 3D (red/cyan), flat when the player has 3D off

```lua
-- Example 4: a little 3D. With the player's 3D setting off this looks flat and works exactly the same.
-- depth(d) says where what you draw next sits: 0 = on the screen, up to 8 = toward the player, down to -8 = behind the screen.
-- It is reset to 0 before every _update and _draw, so call it again each frame.
local t = 0
local ship_x, ship_y = 80, 80

function _update()
  t = t + 1
  if btn(LEFT)  then ship_x = ship_x - 1 end
  if btn(RIGHT) then ship_x = ship_x + 1 end
  if btn(UP)    then ship_y = ship_y - 1 end
  if btn(DOWN)  then ship_y = ship_y + 1 end
end

function _draw()
  palette(2)
  cls(1)
  depth(-6)                                              -- far away: a field of stars behind the screen
  for i = 0, 20 do pset((i * 37 + t // 4) % SCREEN_W, (i * 53) % SCREEN_H, 4) end
  depth(0)                                               -- the player's ship sits on the screen plane
  rectfill(ship_x - 6, ship_y - 3, ship_x + 6, ship_y + 3, 4)
  rectfill(ship_x - 2, ship_y - 7, ship_x + 2, ship_y - 3, 5)
  depth(5)                                               -- a ring that floats in front of the screen
  circ(40, 50, 12, 5)
  depth(0)                                               -- the text stays readable at depth 0
  text(stereo() and "3D ON" or "3D OFF", 4, 4, 5)
end
```

## Common patterns

* **Wait N frames:** keep a counter, `timer = timer - 1`, act when it reaches 0, or use a coroutine as in example 3.
* **Collision of two boxes** (x, y, w, h): `a.x < b.x + b.w and b.x < a.x + a.w and a.y < b.y + b.h and b.y < a.y + a.h`.
* **Game states:** a variable `state = "title"` / `"play"` / `"over"`, with `if state == "title" then ... end` in both `_update` and `_draw`.
* **Several files:** `include("enemies")` runs `enemies.lua` once; the file can return a table.
* **Look of the game:** pick palettes for different jobs (one for the world, one for the player, one for the HUD) and set them with `palette()` before drawing each group. Use the five shades for light and shadow: 1 for the background and outlines, 4 for highlights.
* **Custom art:** the user draws a `sheet.png` (at most 512 x 512) in the five guide greys `000000 404040 808080 bfbfbf ffffff` (shades 1 to 5; transparent pixels are see-through) and gives it to the packer, or the game draws its own sprites with `sset(x, y, shade)` as in example 2. The art has no colours of its own; the palette is chosen when it is drawn.

---

# Full API reference

Games are written in Lua 5.4 and packed into a cartridge (`.mbc`). This page describes everything a cart can call. It was written from the source code of the core (`core/mb_lua.c`, `core/mb_gfx.c`, `core/mb_audio.c`) and checked against it.

Values marked **PROPOSED** in `core/mb_config.h` (screen size, audio rate, Lua heap size) are design choices, not limits measured on the real hardware yet. The colour model (50 palettes of 5 shades) is a fixed design rule of the console, not a proposal.

## 1. The game loop

A cart has a `main.lua`. The console runs it once, then calls these global functions if they exist:

| Function | When | Notes |
|---|---|---|
| `_init()` | once, after `main.lua` has run | optional |
| `_update()` | once per frame | game logic and input |
| `_draw()` | once per frame, right after `_update()` | drawing |

At least one of `_update` / `_draw` must exist, otherwise the console shows an error. The default speed is 60 frames per second; `setfps(30)` selects 30.

**Errors.** Any Lua error stops the cart and shows an error screen with the message and a traceback. Press **A** to restart the cart.

**Runaway guard.** Each callback (`main.lua`, `_init`, `_update`, `_draw`) may run at most 5,000,000 Lua VM instructions; after that the cart stops with "script ran too long". This is a guard against infinite loops, not a speed measure. How much a real device can do per frame has to be measured on the hardware.

**Memory.** The Lua heap is **2 MB**, in PSRAM. `mem()` returns the amount in use, in KB; `hwinfo().lua_limit` returns the limit in bytes. The cart itself may be up to 5 MB. These two are one decision and move together - see `docs/DECISIONS_LEDGER.md`.

## 2. Screen, colours, numbers

* The screen is **320 x 240** pixels, the panel's own resolution. (It was 160 x 120, doubled up to the panel, while the console lived on a board with 512 KB of memory.) (0,0) is the top-left pixel.
* The constants `SCREEN_W` and `SCREEN_H` are available to every cart and hold the screen **this cart asked for**: 320 and 240 unless its `meta.txt` says `screen: 160x120`. Use them rather than writing 320 and 240 into the code, so a cart that changes its mind does not have to be rewritten.
* **Colour model.** The console has exactly **50 palettes**, numbered 0..49 (`PALETTES` is 50). Each palette has **five colours**, called *shades* 1 (darkest) to 5 (lightest), plus **transparency** (shade 0, only in sprite art). Everything on screen is drawn with one of the 50 palettes; a game cannot define or change colours. The 50 palettes and their colours are listed in `docs/PALETTES.md` (the list is provisional until the final set is chosen, so refer to a palette by number through your own constants, not by what it looks like today).
* A drawing call takes a **shade** (1..5), not a colour. The colour you see is that shade of the *current palette*, which you choose with `palette(p)`. Different things on screen can use different palettes in the same frame: select a palette, draw, select another, draw. A shade outside 1..5 is a Lua error (it is not silently clamped).
* Every drawing function that takes a shade uses the current *pen* shade (set with `color(shade)`, initially 4, the lightest) when the argument is left out.
* Numeric arguments may be fractions; they are rounded down. Values are limited to +/- 1,000,000.
* **Lua numbers are 32-bit** on every platform: integers run from -2147483648 to 2147483647 and wrap around when they overflow; floating-point numbers are single precision (about 7 digits). `0.1 + 0.2` is `0.3`; `16777217.0` prints as `1.677722e+07`.

**Palette state.** The current palette (`palette(p)`) and the pen (`color(s)`) are ordinary state: they stay as you left them from one call to the next, also from one frame to the next. They start at palette 0 and shade 4 when the cart starts. Always call `palette()` and `color()` at the start of `_draw` if your drawing depends on them.

| Call | What it does |
|---|---|
| `palette(p)` | Choose palette `p` (0..49) for everything drawn from now on with `pset`, `line`, `rect`, `rectfill`, `circ`, `circfill`, `text`, `cls`. (`spr` takes its own palette argument and `map` uses each cell's palette, see sections 3 and 4.) Anything else is a Lua error. |
| `palette()` | Returns the current palette number. |
| `color(shade)` | Set the pen shade (1..5). |

Colour ids on screen: a pixel drawn with shade `s` in palette `p` is the console colour `p * 5 + s - 1` (0..254). `pget` and `ppal` give you the two parts back.

**Removed:** `pal()`, `palt()` and `palset()` from the first (16-colour) version of the API no longer exist. Calling one is a Lua error that says so. Games cannot change what a shade looks like.

## 3. Drawing

`x, y` are screen coordinates. All drawing is moved by `camera()` and cut off by `clip()`.

| Call | What it does |
|---|---|
| `cls([shade])` | Fill the whole screen with `shade` of the current palette (default: **1**, the darkest, not the pen). Also resets the clip rectangle. |
| `color(shade)` | Set the pen shade (1..5). |
| `pset(x, y [, shade])` | Draw one pixel. |
| `pget(x, y)` | The **shade** (1..5) of the screen pixel at x, y; 0 if outside the screen. |
| `ppal(x, y)` | The **palette** (0..49) of the screen pixel at x, y; 0 if outside the screen. |
| `line(x0, y0, x1, y1 [, shade])` | Line between two points (both end points are drawn). |
| `rect(x0, y0, x1, y1 [, shade])` | Rectangle outline. The arguments are two **corners** (inclusive), not width and height. |
| `rectfill(x0, y0, x1, y1 [, shade])` | Filled rectangle, two corners (inclusive). |
| `circ(cx, cy, r [, shade])` | Circle outline. |
| `circfill(cx, cy, r [, shade])` | Filled circle. |
| `text(str, x, y [, shade])` | Draw text (see below). Returns the x position just after the last character. |
| `textw(str)` | Width of the text in pixels, in the current font. |
| `spr(n, x, y [, w, h [, flipx, flipy [, pal]]])` | Draw sprite `n` (0..4095) with its top-left corner at x, y. `w` and `h` are the size in sprites (default 1 and 1); a 2x2 sprite starting at `n` covers sprites n, n+1, n+SHEET_COLS and n+SHEET_COLS+1 of the sheet (SHEET_COLS is 64). `flipx` / `flipy` are true or false. `pal` is the palette (0..49) the sprite is drawn in; if it is left out the sprite uses the current `palette()`. Sprite pixels with shade 0 are see-through. |
| `sprrow(n, x, y, w, h, row [, flipx, flipy [, pal]])` | Draw **one pixel row** of the sprite block, `row` counted from 0 at its top. Everything else matches `spr`. This is how a cart bends a picture row by row (a flag wave, a ripple, a heat shimmer) without reading and writing every pixel from Lua: one call a row instead of one a pixel. The home screen's splash uses it. |
| `map(cx, cy, sx, sy [, cw, ch])` | Draw part of the 256 x 256 map. `cx, cy` is the first map cell, `sx, sy` is where it is drawn on screen, `cw, ch` is how many cells (default 256 x 256). Tile 0 is empty and is skipped. Each tile is an 8 x 8 sprite and is drawn in **its own cell's palette** (see `mpal`, `mset`). |
| `camera([x, y])` | Shift everything drawn afterwards by (-x, -y). `camera()` resets it. |
| `clip([x, y, w, h])` | Only draw inside this rectangle. `clip()` removes the limit. |

**Text and fonts.** The console carries **eight fonts**, the same way it carries palettes: a game picks
one by number and cannot supply its own. `FONTS` is 8. Every cart starts on font 0.

| Call | What it does |
|---|---|
| `font(n)` | Choose font `n` (0..7) for everything drawn with `text()` from now on. `font()` returns the current one. |
| `font_name(n)` | The name of console font `n`, or an empty string outside 0..7. |
| `fontline()` | Line height of the current font in pixels: how far `\n` moves down, and a sensible gap between rows of text. |
| `textw(str)` | Width of the text **in the current font**, in pixels. Always measure; never count characters. |

`y` in `text()` is the top of the letter box, not the baseline. Each font has its own box height, its own line
height and its own per-letter widths, and the console puts 1 pixel between letters. A character the console
cannot draw (anything outside ASCII 32..126) appears as `?`.

| # | Name | Caps | Line | About |
|---|---|---|---|---|
| 0 | Chunky Sans | 5 px | 8 | The default: the most text on screen, about 26 capitals a line and 15 lines. |
| 1 | Undead Pixel | 6 px | 10 | The narrowest; about 30 capitals a line. |
| 2 | Mono Clean | 7 px | 9 | Monospaced: columns of numbers line up on their own. |
| 3 | Moonboy Round | 7 px | 10 | The console's own font, rounded and friendly. |
| 4 | Sci Mono | 8 px | 12 | Monospaced, technical. |
| 5 | Mono Prophet | 7 px | 9 | Uncial; suits fantasy. |
| 6 | Manuscript | 7 px | 9 | Handwritten. |
| 7 | Crooked | 7 px | 10 | Deliberately askew. |

Every one of the eight fits a whole screen of text: at least 20 capitals across and at least 10 lines down.
Fonts that did not clear that bar were dropped on 2026-12-01, among them Novel 13 and UI Condensed 16, which
left only 8 and 7 lines on screen.

Seven of the eight are by Not Jam and are CC0 (<https://not-jam.itch.io/not-jam-font-pack>). Moonboy Round
is the console's own.

**The player picks the system font** in Settings > FONT, and that is what the home screen uses. It does not change
what a game looks like: a game that calls `font(n)` gets font `n`. A game that wants to follow the player's choice
can read it, but there is no way to do that from a cart today, and that is on purpose: a game should look the same
on every console.

## 4. Sprites, map and flags

* The **sprite sheet** is 512 x 512 pixels = 64 x 64 sprites of 8 x 8 pixels = 4096 sprites, numbered row by row. `SHEET_COLS` is 64, so the sprite at sheet row r, column c is `r * SHEET_COLS + c` - work it out that way rather than writing the number down, because the sheet has already changed size once.
* The **sprite sheet pixels** are shades: 0 (see-through) or 1..5. The sheet itself has no colours; the palette is chosen when a sprite is drawn.
* The **map** is 256 x 256 cells; each cell holds a sprite number 0..4095 (0 = empty) **and a palette 0..49**.
* Each sprite has an 8-bit **flag** byte for your own use (solid, deadly, ...).

| Call | What it does |
|---|---|
| `sget(x, y)` / `sset(x, y, shade)` | Read / write one pixel of the sprite sheet (x, y in 0..511). The value is 0 (see-through) or a shade 1..5; `sset` with anything else is a Lua error. Outside the sheet `sget` returns 0. |
| `mget(x, y)` | The **tile number** of one map cell (x, y in 0..255). Outside the map it returns 0. It returns one value only, so `fget(mget(x, y))` works. |
| `mpal(x, y)` | The **palette** (0..49) of that map cell; 0 outside the map. |
| `mset(x, y, n [, pal])` | Write one map cell: tile `n` (0..4095) and, if given, palette `pal` (0..49). Without `pal` the cell keeps the palette it already has. |
| `fget(n)` | The flag byte of sprite n. |
| `fget(n, bit)` | true or false: is flag bit `bit` (0..7) set? |
| `fset(n, value)` | Set the whole flag byte. |
| `fset(n, bit, true/false)` | Set or clear one bit. |

Changes made with `sset`, `mset`, `fset` live only while the cart runs; they are not saved (use `savedata` for that).

### 3D (red/cyan anaglyph)

The player can switch **3D** on in the console's Settings (and with **F3** in the emulator, or `--3d` on its command line). It is off by default. Your game does not have to do anything: with 3D off, or on a cart that never uses it, the picture is exactly the normal flat one.

A cart that wants depth calls `depth(d)`. While the setting is on, every pixel is drawn twice, once for each eye, shifted in opposite directions; the console mixes the two pictures for red/cyan glasses (**red lens over the left eye**). 

| Call | What it does |
|---|---|
| `depth(d)` | Where everything drawn from now on sits in depth. `d` is a whole number of pixels, -8..8 (anything else is a Lua error). 0 is on the screen's own plane. A positive value comes **toward** the player, a negative one goes **behind** the screen. The left-eye picture is drawn `d` pixels to the right and the right-eye picture `d` pixels to the left. |
| `stereo()` | true if the player's 3D setting is on, otherwise false. You can use it to skip extra work, or to show a hint. It does not tell you whether the player has glasses. |

Rules worth knowing:

* `depth` is reset to 0 at the start of every `_update` and every `_draw`. Set it again each frame.
* The 3D picture is only produced when the setting is on **and** the cart has called `depth()` at least once. A cart that never calls it looks identical with 3D on and off.
* `clip()` and `camera()` work as usual; the clip rectangle applies to each eye's picture separately, after the depth shift.
* `pget(x, y)` reads the pixel `pset(x, y)` would write at the current depth, so what you draw can be read back at the same depth.
* Colours still come from your palettes, but in 3D the console shows the left image only as its *brightness* (in red) and the right image in its green and blue. Colours therefore look different in 3D, not only shifted. Use strong contrast between the shades you draw next to each other and expect a tint. A cart needs no code for this - 3D is a setting the player turns on and the console applies - so look at **MOON SLOPE** (`sdk/carts/slope`) with 3D switched on rather than at any special example.
* The error screen is always flat.
* Both pictures use the same 320 x 240 screen and the same frame budget, but drawing happens twice, so heavy drawing costs more with 3D on (not yet measured on the device).

## 5. Buttons

| Constant | Value | Constant | Value |
|---|---|---|---|
| `LEFT` | 0 | `B` | 5 |
| `RIGHT` | 1 | `X` | 6 |
| `UP` | 2 | `Y` | 7 |
| `DOWN` | 3 | `START` | 8 |
| `A` | 4 | | |

There is no SELECT button.

| Call | What it does |
|---|---|
| `btn(b)` | true while button `b` is held. |
| `btnp(b)` | true only in the frame in which button `b` was pressed (no key repeat). |
| `btn()` / `btnp()` | The same for all buttons as a number: bit `b` is set if button `b` is down / was just pressed. |
| `touch()` | While a finger is on the screen: `x, y` in this cart's own game pixels - `0..SCREEN_W-1`, `0..SCREEN_H-1`, so 0..319 and 0..239 unless the cart asked for the small screen. Otherwise `nil`. One finger only. Use it like `local x, y = touch(); if x then ... end`. |
| `touchp()` | `x, y` only in the frame in which the touch began, otherwise `nil` (use this for taps and on-screen buttons). |
| `touchr()` | `x, y` (last position) only in the frame in which the finger was lifted, otherwise `nil`. |

**Reserved by the console:** holding **START** for 3 seconds (or the BOOT button on the bare board) returns to the cart menu. Games cannot change this.

## 6. Sound

Every sound on the Moonboy is a **recorded instrument**: piano, strings, bass, drums and so on. **A game brings its own instruments.** Moonside Editor exports a trimmed soundfont (`bank.mbsf`) containing only the instruments the project's sounds use, with their original numbers kept; it starts from the 48-instrument `data/soundfonts/default.mbsf`, and the list of instruments with the keys each one has sound for is in `docs/INSTRUMENTS.md`. A project with no sounds carries no `bank.mbsf`. A cart's soundfont replaces the console's bank wholesale while the cart runs; a cart with no `bank.mbsf` falls back to the console's own three instruments (Concert Harp 6, Marimba 19, Vibraphone 20), which exist for the launcher and menu sounds. A game picks an instrument by its number from the soundfont in its cart. Sound is generated with integer maths at 22050 Hz, so every platform produces identical audio.

There are four **lanes**. Music and sound effects (sfx) play on lanes; a sfx that plays on a lane replaces the music on that lane for as long as it lasts. Notes that you play directly with `inote()` do not use a lane. Altogether 12 notes can sound at once (see "Things to know").

Time is counted in **game frames** (1 frame = 1/60 s, or 1/30 s after `setfps(30)`) in Lua calls, and in **ticks** (about 8.3 ms) inside sfx files.

| Call | What it does |
|---|---|
| `inote(inst, midi, frames [, vol])` | Play instrument `inst` at MIDI note `midi` (0..127, 60 = middle C, 69 = A4 = 440 Hz) and let go of the key after `frames` game frames; the sound then dies away with the instrument's release. `vol` is 0..15 (default 15). It does not use a lane, so notes can overlap freely (chords). A key the instrument has no sound for stays silent. An unknown instrument or a note outside 0..127 is an error that names the problem. |
| `instrument_name(inst)` | The name of the instrument, or `nil` if the console has no such instrument. |
| `instrument_keys(inst)` | `lowest, highest, plays_to_end` for the instrument (`nil` if there is none): the MIDI keys it has sound for, and whether the instrument plays to its end whatever the key does (`true` for drum kits). Drum kits have one key per drum (kick 36, snare 38, closed hat 42 ...). |
| `sfx(n [, lane [, start]])` | Play sound effect `n` (0..63). `lane` is 0..3; without it the engine picks the least busy lane (a free lane first, then a lane that only plays music, then a lane that plays another sfx). `start` is the first step (default 0). |
| `sfx(-1 [, lane])` | Stop the sfx on `lane`, or on all lanes. |
| `music(n [, fade_ms [, mask]])` | Start the music at pattern `n`. `fade_ms` fades it in. `mask` says which lanes the music may use (bit 0 = lane 0 ... default 15 = all); the others stay free for your own sounds. |
| `music(-1 [, fade_ms])` | Stop the music, fading out over `fade_ms` milliseconds if given. |
| `music_playing()` | The number of the pattern that is playing, or `nil`. |
| `sfx_playing(lane)` | The number of the sfx playing on `lane`, or `nil`. |
| `silence([lane])` | Stop the sfx and instrument notes on one lane, or everything (all lanes and every `inote()` note) if `lane` is left out. The music keeps playing: use `music(-1)` to stop it. |

The functions `tone()`, `note()` and `duty()` do not exist on the Moonboy. Calling one of them stops the game with an error message that points to `inote()` and `sfx()`, in the same way as the removed palette calls.

### Music and sound effects (sfx.txt and music.txt)

For real sound design, put two text files next to `main.lua`. The packer turns them into data inside the cart. (Moonside Editor, the editor, reads and writes the same files.)

**`sfx.txt`** holds up to 64 sound effects (numbers 0..63). Each starts with a header line, followed by its steps (at most 32):

```
sfx 3 inst=4 speed=6 loop=0-4
  C4:12 E4 G4:15:slide - C4:12:tie
```

* Header: `sfx N inst=I speed=S loop=A-B`. `inst=I` is **required**: it is the number of the instrument that plays this effect (see `docs/INSTRUMENTS.md`). `speed` is how many ticks each step lasts (1..255; one tick is about 8.3 ms, so `speed=12` is about 100 ms). `loop=A-B` repeats steps A up to (not including) B while the sound plays. `speed` and `loop` are optional.
* Step: `NOTE` or `NOTE:VOLUME` or `NOTE:VOLUME:EFFECT`. `NOTE` is C1 to D#6 (sharps with `#`, flats with `b`: `C#4`, `Bb3`). `VOLUME` is 0..15 (default 12). `-` is a rest (silent step). To hold a note, write it again or tie it (below).
* Effects (third part of a step): `none`, `slide` (glide from the previous note), `vibrato`, `drop` (pitch falls), `fadein`, `fadeout` and `tie`. A step can carry one of the pitch/volume effects and also `tie`, joined with `+` (`C4:12:slide+tie`). `tie` keeps the note that is already sounding going instead of starting a new one (the pitch may change).
* A note sounds until a rest (`-`) or the end of the sfx and then dies away with the instrument's own release time; every new step starts a new note (the old one dies away in the background), unless the step is tied. Drum instruments play to their end whatever the step length.
* Lines starting with `;` are comments.
* An sfx without `inst=N` is refused with a message that says so; the packer and the emulator name the file and line.

**`music.txt`** holds up to 64 patterns. A pattern plays four sfx at once, one per lane, and lasts as long as the longest of them; a looping sfx repeats until the pattern ends. Any sfx can be on any lane, so a pattern can carry four different instruments.

```
pattern 0: 2 4 0 6 loopstart
pattern 1: 3 5 1 6 loopend
pattern 2: - - - - stop
```

After `pattern:` write four entries: an sfx number, or `-` for none. Optional flags: `loopstart` marks where a loop begins, `loopend` jumps back to the nearest earlier `loopstart` (or to the pattern `music()` started at), `stop` ends the music after this pattern. Without flags the music continues with the next pattern and stops after the last one.

### Things to know

* There are 12 sampled voices in total, shared by the four lanes of music/sfx, the notes of `inote()` and notes that are still dying away. When all 12 are busy, a note that is dying away is taken first, then the oldest `inote()` note, then the oldest lane note.
* `music(-1)` lets the music's notes die away with the instrument's release.
* All notes are mixed together. Many loud notes at once can clip (distort); lower `vol` for chords.
* A cart's soundfont travels inside the cart, so the same cart sounds the same on every Moonboy. A cart that asks for an instrument its soundfont does not have is refused with a message that names the call.
* The instrument numbers listed in `docs/INSTRUMENTS.md` are those of the default soundfont, Moonboy VCSL (`data/soundfonts/default.mbsf`, CC0 1.0). A cart brings a trimmed copy containing only the instruments its sounds use; trimming keeps the original numbers. Look names up with `instrument_name()` rather than guessing (see `docs/SOUNDBANK.md`).

## 7. LEDs

Four RGB LEDs behind the window under the screen (the emulator draws them; on the real Moonboy they are the planned WS2812B bar, which is not part of the Waveshare board).

| Call | What it does |
|---|---|
| `led(i, r, g, b)` | Set LED `i` (0..3) to colour r, g, b (each 0..255, values outside are limited). Any other `i` is a Lua error. |
| `ledall(r, g, b)` | Set all four LEDs. |

LED changes are sent at the end of the frame. The firmware limits the brightness (default about 50 %) and switches the LEDs off when the battery is low.

## 8. Saving

| Call | What it does |
|---|---|
| `savedata(str)` | Save a string (at most 4096 bytes; longer is a Lua error). Returns true if it worked. One save slot per cart. |
| `loaddata()` | The saved string, or `nil` if nothing was saved. |

Numbers and tables must be turned into a string first (for example `tostring(score)`, then `tonumber(loaddata() or "0")`).

**Important:** put an `id:` line in `meta.txt` (for example `id: yourname.my-game`, letters a-z, digits, `.` `_` `-`, at most 30 characters). The save slot is then chosen by that id, so your players keep their saves when you release an update. Never change the id after release. Without an `id:` the slot is chosen by a checksum of the *whole cart file*: every rebuild of the game gets a new, empty slot (the old save is not lost but is no longer found). Two different carts with the same id share one slot.

## 9. Time and random numbers

| Call | What it does |
|---|---|
| `time()` | Seconds since the cart started (frames divided by frames per second). |
| `frames()` | Number of frames since the cart started. |
| `setfps(n)` | Only 30 or 60 is allowed (anything else is a Lua error). |
| `rnd([n])` | Random number from 0 up to (not including) `n` (default 1), a fraction. |
| `irnd(n)` | Random whole number from 0 to n-1 (`n` must be at least 1). |
| `srand([seed])` | Start the random sequence at `seed`. With no argument the seed comes from the clock. |

`math.random` and `math.randomseed` are **removed**. The generator is deterministic: every start of the same cart gives the same sequence unless you call `srand()`.

## 10. Other

| Call | What it does |
|---|---|
| `mem()` | Lua memory in use, in KB (a fraction). |
| `hwinfo()` | A table of read-only facts about the machine the cart is running on. See below. |
| `print(...)` | Writes to the developer log (the terminal for the emulator, the USB serial console on the device). Arguments are separated by a tab; one message is at most 255 characters. It does not draw anything on the screen. |
| `include(name)` | Run another `.lua` file of the cart once and return what it returns (later calls return the same value). `name` is a plain file name of at most 31 characters, with or without `.lua`; no folders. |

### The diagnostic API: `hwinfo()`

`hwinfo()` returns a **fresh table** describing the machine. It is for diagnostic and "about" screens.

**Facts, not permissions.** Nothing in this table lets a cart do anything it could not do before: there is no setting here, no handle, and no switch. The console never reads the table back, so **a cart cannot write anything through it** - assigning to a field changes a table that is thrown away, and the next call returns the real values again. It is a report.

Always present, because the console knows them wherever it is running:

| Key | Meaning |
|---|---|
| `cart_bytes` | the size of this cart in bytes |
| `lua_used`, `lua_limit` | Lua heap in use and allowed, in bytes |
| `screen_w`, `screen_h`, `fps` | the screen this cart asked for, and its frame rate |
| `stereo` | the player's 3D setting (true/false) |
| `hardware` | **true only on a real Moonboy board** |

Present **only when `hardware` is true**, filled in by the firmware:

| Key | Meaning |
|---|---|
| `sram_free` | free internal SRAM right now, in bytes |
| `sram_flat`, `sram_3d` | internal SRAM a game is left with, measured at boot; `sram_3d` can be negative |
| `psram_total`, `psram_free` | 0 total means no PSRAM was found |
| `touch` | the touch controller that answered: `"CST328"`, `"CST3530"`, or `""` |
| `board` | the chip, e.g. `"esp32s3"` |

**Always check `hardware` before reading the second group.** On a desktop those keys are absent, so reading one gives `nil` rather than a zero that looks like a measurement.

```lua
local h = hwinfo()
if h.hardware and h.psram_total == 0 then
  text("NO PSRAM", 10, 10, 5)      -- a real finding
else
  text("CART " .. h.cart_bytes .. "B", 10, 10, 5)   -- true everywhere
end
```

`sram_flat` and `sram_3d` are taken once at boot, before any cart ran, and are deliberately not recomputed: by the time a cart asks, its own tile sheet and framebuffer are already subtracted, and recomputing would subtract them twice and report a smaller machine than this is. They are the same two numbers the firmware prints to the serial log at boot.

`sdk/carts/diag` is the worked example - it is the cart used on hardware day.

## 11. Standard Lua that is available

Available: the base functions (`pairs`, `ipairs`, `type`, `tostring`, `tonumber`, `select`, `pcall`, `error`, `assert`, `setmetatable`, `collectgarbage`, ...), `string`, `table`, `math` and `coroutine`.

**Not available:** `load`, `loadstring`, `loadfile`, `dofile`, `require`, `string.dump`, `math.random`, `math.randomseed`, and the libraries `io`, `os`, `package`, `debug` and `utf8`. A cart cannot read files, run other programs or load code from strings; bytecode is refused.

## 12. Cartridge contents

A cart is made from a folder with these files and packed with `moonboy-emu --pack out.mbc folder`:

| File | Meaning |
|---|---|
| `main.lua` | Required. |
| `*.lua` | Other scripts, loaded with `include("name")`. |
| `sheet.png` | Optional. PNG, at most 512 x 512. Draw it in the five **guide greys** (`000000` `404040` `808080` `bfbfbf` `ffffff` = shade 1, 2, 3, 4, 5) or in the exact five colours of any one library palette. Fully transparent pixels (alpha below 128) are shade 0, see-through. Any other colour is matched to the nearest guide grey by brightness and the packer prints a warning. See `docs/ART_GUIDE.md`. |
| `map.csv` | Optional. Up to 256 rows of up to 256 cells separated by commas or spaces. A cell is a tile number 0..4095, or `tile:palette` (palette 0..49), for example `12:5`. A cell without a palette uses palette 0. Missing cells are 0. |
| `flags.txt` | Optional. Up to 4096 numbers (0..255), one per sprite, separated by commas, spaces or new lines. |
| `meta.txt` | Recommended. Up to 1024 bytes of `key: value` lines: `title:` (max 23 characters), `author:` (23), `version:` (11), `description:` (63), `palette:` (0..49, the palette the home screen draws the cart's icon in, default 0) and `id:` (see below). Lines starting with `;` or `#` are comments. The console's home screen shows the title. The old two-line form (title, then description) still works. |
| `icon.png` | Optional. At most 24 x 24 (smaller is centred). Same art rules as `sheet.png`; it is shown on the home screen in the palette named by `palette:` in `meta.txt`. Transparent pixels are see-through. |
| `sfx.txt` | Optional. Sound effects, see section 6. |
| `music.txt` | Optional. Music patterns, see section 6. Needs `sfx.txt`. |
| `bank.mbsf` | Optional. The game's own instruments. Moonside Editor puts in a trimmed copy holding only the instruments the project's sounds use; without it a cart can only use the console's three. See "Instruments" below. |

A cart folder with a `palette.txt` (or a cart file that carries a `palette.bin`) is refused: games cannot define colours. Carts packed by the first (16-colour) SDK, format `MBC1`, are refused with a message asking you to repack them; this version writes format `MBC2`.

Limits: at most 80 files and **5 MB** per game cart (`MB_CART_MAX_FILES`, `MB_CART_MAX_BYTES`). A cart is held whole in memory and the engine points straight into it, so a cart competes with the Lua heap for PSRAM rather than with other carts for flash: 5 MB of cart and a 2 MB Lua heap are one decision made together, and neither moves without the other. **Games are never built into the firmware; they load from the SD card only.** The carts built into the firmware are system software only (the launcher and the diagnostics cart), are `const` in flash and cost no RAM; the 5 MB game-cart ceiling does not apply to them. **PROPOSED, to be measured on hardware.**

---

## 13. If you are adding a reader for a binary format

This is a rule for anyone working on the console itself rather than on a game, and it exists because
of a specific near miss.

The cart's soundfont reader was written with a test that checked every table lay inside the file,
every zone named a sample that existed, every loop ended inside its own sample, and that five
different kinds of malformed file were refused. It passed. It passed while reading the root note of
every sample out of the high byte of the sample rate - so every note of every instrument would have
played at the wrong pitch, and nothing in the test had any opinion about that.

**Structural validation proves a file cannot hurt you. It does not prove you read it correctly.**

So: any reader of a binary format the console consumes gets a test that compares what it read
against the same data from a source that did not come through it - the same bank compiled into the
binary, a fixture written by hand, a round trip through the writer. Field by field, byte for byte.
The writer and the reader are usually in different languages, and a field that moves by one byte in
one of them is completely silent until something comes out wrong in a way nobody traces back.

`tests/test_bankblob.c` is the worked example: the first half checks the shape, the second half
checks the values, and the bug above is caught only by the second.

---

# Instruments

**A game brings its own instruments.** This is not like the 50 palettes, which are fixed in the
console and which a game may not change. The console carries three - Concert Harp (6), Marimba (19),
Vibraphone (20) - because that is what its own menus need. Everything a game plays travels with the
game, in its cart, as `bank.mbsf`.

This file lists `data/soundfonts/default.mbsf`, the soundfont Moonside Editor starts every project with.
On export the editor trims it in C to the instruments the project's sounds use, keeping their original
numbers, and writes that as the cart's `bank.mbsf` (a project with no sounds writes none). The full
set is 1,108 KB of a 5 MB cart, and a game needing twelve instruments should not carry forty-eight.

A cart that asks for an instrument it did not bring is refused, with a message naming the call. A cart
with no `bank.mbsf` falls back to the console's three.

- In a sound effect (`sfx.txt`): `sfx 3 inst=0 speed=6` and then notes, for example `C4 E4 G4`.
- Straight from Lua: `inote(instrument, midi_note, frames [, volume])`, for example `inote(3, 60, 30)` plays middle C for half a second.
- Notes in an sfx run from C1 to D#6 (MIDI 24..87); `inote` takes any MIDI note 0..127. C4 = 60 = middle C, A4 = 69 = 440 Hz.
- An instrument only sounds on keys its zones cover; a key outside them is silent.

**Soundfont:** Moonboy VCSL

> **Instrument numbers are part of a game's compatibility, not just a label.** A cart stores
> the number, never the sound, so a game and the soundfont it shipped with belong together.
> Keep them together and nothing can drift; swap in a soundfont with a different order and
> every note changes instrument. For the same reason the console's own three kept their
> original numbers when the built-in bank was cut back: 6, 19 and 20 are what they always were.

**Licence of the bank:** CC0 1.0 (public domain dedication)

- Credit: Versilian Community Sample Library (VCSL), Versilian Studios, CC0 - https://github.com/sgossner/VCSL

| No. | Name | Keys that sound | Attack | Decay | Sustain | Release | Kind | Sample data |
|---:|---|---|---:|---:|---:|---:|---|---:|
| 0 | Grand Piano | C-1-G9 | 0 ms | 1402 ms | 0 % | 184 ms | one sample, fades out | 71.1 KB |
| 1 | Upright Piano | C-1-G9 | 0 ms | 1302 ms | 0 % | 159 ms | one sample, fades out | 43.1 KB |
| 2 | Harpsichord | C-1-G9 | 0 ms | 901 ms | 0 % | 117 ms | one sample, fades out | 38.8 KB |
| 3 | FM Piano | C-1-G9 | 0 ms | 1001 ms | 0 % | 142 ms | one sample, fades out | 38.8 KB |
| 4 | Clavisynth | C-1-G9 | 0 ms | 701 ms | 20 % | 117 ms | one sample, fades out | 25.4 KB |
| 5 | Pipe Organ | C-1-G9 | 33 ms | 0 ms | 100 % | 92 ms | one sample, fades out | 30.1 KB |
| 6 | Concert Harp | C-1-G9 | 0 ms | 1202 ms | 0 % | 159 ms | one sample, fades out | 31.8 KB |
| 7 | Folk Harp | C-1-G9 | 0 ms | 1001 ms | 0 % | 142 ms | one sample, fades out | 37.3 KB |
| 8 | Strumstick | C-1-G9 | 0 ms | 901 ms | 0 % | 117 ms | one sample, fades out | 33.6 KB |
| 9 | Dan Tranh | C-1-G9 | 0 ms | 901 ms | 0 % | 117 ms | one sample, fades out | 34.5 KB |
| 10 | Psaltery | C-1-G9 | 0 ms | 901 ms | 0 % | 134 ms | one sample, fades out | 34.5 KB |
| 11 | Kalimba | C-1-G9 | 0 ms | 801 ms | 0 % | 108 ms | one sample, fades out | 30.1 KB |
| 12 | Tenor Sax | C-1-G9 | 42 ms | 0 ms | 100 % | 108 ms | one sample, fades out | 30.1 KB |
| 13 | Saxello | C-1-G9 | 42 ms | 0 ms | 100 % | 108 ms | one sample, fades out | 30.1 KB |
| 14 | Alto Recorder | C-1-G9 | 25 ms | 0 ms | 100 % | 92 ms | one sample, fades out | 25.8 KB |
| 15 | Bass Recorder | C-1-G9 | 25 ms | 0 ms | 100 % | 92 ms | one sample, fades out | 22.3 KB |
| 16 | Ocarina | C-1-G9 | 25 ms | 0 ms | 100 % | 92 ms | one sample, fades out | 25.8 KB |
| 17 | Harmonica | C-1-G9 | 33 ms | 0 ms | 100 % | 100 ms | one sample, fades out | 25.8 KB |
| 18 | Didgeridoo | C-1-G9 | 42 ms | 0 ms | 100 % | 142 ms | one sample, fades out | 4.0 KB |
| 19 | Marimba | C-1-G9 | 0 ms | 901 ms | 0 % | 108 ms | one sample, fades out | 51.7 KB |
| 20 | Vibraphone | C-1-G9 | 0 ms | 1502 ms | 0 % | 200 ms | one sample, fades out | 47.4 KB |
| 21 | Xylophone | C-1-G9 | 0 ms | 501 ms | 0 % | 83 ms | one sample, fades out | 18.4 KB |
| 22 | Glockenspiel | C-1-G9 | 0 ms | 1202 ms | 0 % | 167 ms | one sample, fades out | 38.8 KB |
| 23 | Balafon | C-1-G9 | 0 ms | 801 ms | 0 % | 108 ms | one sample, fades out | 28.1 KB |
| 24 | Tubular Bells | C-1-G9 | 0 ms | 1802 ms | 0 % | 242 ms | one sample, fades out | 56.0 KB |
| 25 | Hand Chimes | C-1-G9 | 0 ms | 1302 ms | 0 % | 192 ms | one sample, fades out | 43.1 KB |
| 26 | Bass Drum | C-1-G9 | 0 ms | 0 ms | 100 % | 42 ms | plays to its end | 9.7 KB |
| 27 | Snare Drum | C-1-G9 | 0 ms | 0 ms | 100 % | 42 ms | plays to its end | 8.6 KB |
| 28 | Tom High | C-1-G9 | 0 ms | 0 ms | 100 % | 42 ms | plays to its end | 9.7 KB |
| 29 | Tom Low | C-1-G9 | 0 ms | 0 ms | 100 % | 42 ms | plays to its end | 10.8 KB |
| 30 | Bongos | C-1-G9 | 0 ms | 0 ms | 100 % | 42 ms | plays to its end | 6.5 KB |
| 31 | Conga | C-1-G9 | 0 ms | 0 ms | 100 % | 42 ms | plays to its end | 8.6 KB |
| 32 | Darbuka | C-1-G9 | 0 ms | 0 ms | 100 % | 42 ms | plays to its end | 6.5 KB |
| 33 | Timpani | C-1-G9 | 0 ms | 1101 ms | 0 % | 150 ms | one sample, fades out | 19.4 KB |
| 34 | Hi-Hat | C-1-G9 | 0 ms | 0 ms | 100 % | 33 ms | plays to its end | 5.4 KB |
| 35 | Crash Cymbal | C-1-G9 | 0 ms | 0 ms | 100 % | 58 ms | plays to its end | 14.1 KB |
| 36 | Claps | C-1-G9 | 0 ms | 0 ms | 100 % | 33 ms | plays to its end | 5.4 KB |
| 37 | Cowbell | C-1-G9 | 0 ms | 0 ms | 100 % | 42 ms | plays to its end | 7.5 KB |
| 38 | Woodblock | C-1-G9 | 0 ms | 0 ms | 100 % | 33 ms | plays to its end | 4.3 KB |
| 39 | Claves | C-1-G9 | 0 ms | 0 ms | 100 % | 33 ms | plays to its end | 4.3 KB |
| 40 | Tambourine | C-1-G9 | 0 ms | 0 ms | 100 % | 42 ms | plays to its end | 7.5 KB |
| 41 | Shaker | C-1-G9 | 0 ms | 0 ms | 100 % | 33 ms | plays to its end | 6.5 KB |
| 42 | Triangle | C-1-G9 | 0 ms | 0 ms | 100 % | 58 ms | plays to its end | 12.5 KB |
| 43 | Anvil | C-1-G9 | 0 ms | 0 ms | 100 % | 50 ms | plays to its end | 11.8 KB |
| 44 | Gong | C-1-G9 | 0 ms | 0 ms | 100 % | 92 ms | plays to its end | 18.8 KB |
| 45 | Brake Drum | C-1-G9 | 0 ms | 0 ms | 100 % | 42 ms | plays to its end | 9.7 KB |
| 46 | Slit Drum | C-1-G9 | 0 ms | 601 ms | 0 % | 83 ms | one sample, fades out | 10.8 KB |
| 47 | Vibraslap | C-1-G9 | 0 ms | 0 ms | 100 % | 58 ms | plays to its end | 10.9 KB |

Total sample data: 1105.5 KB (75 samples, 75 zones, 48 instruments; budget 1536 KB).

Attack, decay and release are shown in milliseconds, rounded to the engine's 8.3 ms tick. "Sustain" is the level the note holds at after the decay.
