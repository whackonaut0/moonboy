# Moonboy Lua API reference (v0.3)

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
| `print(...)` | Writes to the developer log (the terminal for the emulator, the USB serial console on the device). Arguments are separated by a tab; one message is at most 255 characters. It does not draw anything on the screen. |
| `include(name)` | Run another `.lua` file of the cart once and return what it returns (later calls return the same value). `name` is a plain file name of at most 31 characters, with or without `.lua`; no folders. |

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

A cart folder with a `palette.txt` (or a cart file that carries a `palette.bin`) is refused: games cannot define colours. Carts packed by the first (16-colour) SDK, format `MBC1`, are refused with a message asking you to repack them; this version writes format `MBC2`.

Limits: at most 80 files and **5 MB** per game cart (`MB_CART_MAX_FILES`, `MB_CART_MAX_BYTES`). A cart is held whole in memory and the engine points straight into it, so a cart competes with the Lua heap for PSRAM rather than with other carts for flash: 5 MB of cart and a 2 MB Lua heap are one decision made together, and neither moves without the other. **Games are never built into the firmware; they load from the SD card only.** The carts built into the firmware are system software only (the launcher and the diagnostics cart), are `const` in flash and cost no RAM; the 5 MB game-cart ceiling does not apply to them. **PROPOSED, to be measured on hardware.**
