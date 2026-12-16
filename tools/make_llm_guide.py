#!/usr/bin/env python3
"""Builds docs/LLM_GUIDE.md: the file a developer pastes into an AI chat.
It is made from three things, so that nothing can drift apart:
  * the instructions below (the only hand-written part),
  * the worked examples, read from sdk/examples/*/main.lua (tools/check_examples.sh runs them),
  * the full API reference, copied from docs/API.md.
Usage: python3 tools/make_llm_guide.py          (run from anywhere)"""
import os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def rd(*p): return open(os.path.join(ROOT, *p), encoding='utf-8').read().rstrip('\n')

HEAD = '''# Moonboy: guide for language models (copy-paste edition)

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
13. Prefer the built-in drawing functions to per-pixel loops. Draw order is the order of the calls. Text uses the Moonboy Round font in mixed case: capitals are 7 pixels tall, a text line is 10 pixels high (put lines at least 10 pixels apart; `\n` moves down 10), and every letter has its own width of 1 to 5 pixels, so never place text by counting characters: use `textw(str)` to centre or right-align it. About 27 capitals or 29 lower-case letters fit across the screen, and 12 lines fit down it.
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
@EX1@
```

### Example 2: sprites made in code, a tile map with a palette per cell, and flags for solid tiles

Sprite number n sits in the 512 x 512 sheet at x = (n % 64) * 8, y = (n // 64) * 8.

```lua
@EX2@
```

### Example 3: a timed sequence with a coroutine, and a screen shake

```lua
@EX3@
```

### Example 4: a little 3D (red/cyan), flat when the player has 3D off

```lua
@EX4@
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

'''

HWINFO_ROW = '| `hwinfo()` | A table of read-only facts about the machine the cart is running on. See below. |'

HWINFO_SECTION = '''### The diagnostic API: `hwinfo()`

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

`sdk/carts/diag` is the worked example - it is the cart used on hardware day.'''

BANK_ROW = '| `bank.mbsf` | Optional. The game\'s own instruments. Moonside Editor puts in a trimmed copy holding only the instruments the project\'s sounds use; without it a cart can only use the console\'s three. See "Instruments" below. |'

BINARY_READER = '''---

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
checks the values, and the bug above is caught only by the second.'''

def main():
    api = rd('docs', 'API.md')
    body = api[api.index('## 1. The game loop'):]
    body = body.replace('| `mem()` | Lua memory in use, in KB (a fraction). |\n',
                        '| `mem()` | Lua memory in use, in KB (a fraction). |\n' + HWINFO_ROW + '\n', 1)
    body = body.replace('\n## 11. Standard Lua that is available',
                        '\n' + HWINFO_SECTION + '\n\n## 11. Standard Lua that is available', 1)
    body = body.replace('| `music.txt` | Optional. Music patterns, see section 6. Needs `sfx.txt`. |\n',
                        '| `music.txt` | Optional. Music patterns, see section 6. Needs `sfx.txt`. |\n' + BANK_ROW + '\n', 1)
    ex = {k: rd('sdk', 'examples', d, 'main.lua') for k, d in (('EX1', 'dots'), ('EX2', 'tiles'), ('EX3', 'coroutine'), ('EX4', 'stereo'))}
    text = HEAD
    for k, v in ex.items(): text = text.replace('@%s@' % k, v)
    intro = api[api.index('Games are written'):api.index('## 1. The game loop')].rstrip('\n')
    bank = rd('docs', 'INSTRUMENTS.md')
    bank = bank[bank.index('**A game brings its own instruments.**'):]
    out = text + intro + '\n\n' + body + '\n\n' + BINARY_READER + '\n\n---\n\n# Instruments\n\n' + bank + '\n'
    open(os.path.join(ROOT, 'docs', 'LLM_GUIDE.md'), 'w', encoding='utf-8', newline='\n').write(out)
    print('wrote docs/LLM_GUIDE.md (%d lines)' % out.count('\n'))
main()
