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

**Required reading: `CONSTITUTION.md`** (in the root of the Moonboy SDK). It lists what is settled about the console (screen, 45 palettes, buttons, limits, sound, cart format) and what is still undecided. Paste it into the chat together with this file. If you are a model and it was not provided, ask for it before you design anything. Where it and this file disagree, `CONSTITUTION.md` wins and you should say so.

**How to use this file.** Paste this whole file into your AI chat (Claude, ChatGPT, Gemini, a local model, anything), then describe the game you want. Paste the model's `main.lua` into a cart folder, run it in the emulator, and paste any error text or a description of what looks wrong back into the chat. Nothing connects to anything: you are the bridge.

---

## Instructions to the AI model (read this first)

You are writing a game for **Moonboy**, a small handheld game console. Games are **Lua 5.4** scripts. Follow these rules:

1. Write the game as **one file, `main.lua`**, unless the user asks for more. Give the complete file every time, not fragments or diffs, so the user can paste it over the old one.
2. Use **only** the functions documented below. Do not invent functions. If something you need is not listed, say so and write it in plain Lua.
3. The game defines the global functions `_init()` (optional), `_update()` (logic and input) and `_draw()` (drawing). Do not draw inside `_update` and do not change game state inside `_draw`.
4. The screen is **160 x 120** pixels. There is **no** SELECT button. Buttons: `LEFT RIGHT UP DOWN A B X Y START`. `START` held for 3 seconds is reserved by the console: it closes the game and returns to the home screen. A long press on START is therefore not yours to use.
5. **Colour works differently from most small consoles; read this twice.** Moonboy has exactly **45 fixed palettes** (numbered 0..44), and each palette has exactly **five colours**, called **shades** 1 (darkest) to 4 (lightest). A game can not define, mix or change colours: no RGB values, no colour numbers 0..15, no `pal()`, `palt()` or `palset()` (they do not exist). Instead:
   * `palette(p)` chooses which of the 45 palettes the next drawing calls use. `palette()` returns the current one.
   * Every drawing call takes a **shade 1..5**, never a "colour": `cls(1)`, `pset(x, y, 4)`, `rectfill(x0, y0, x1, y1, 2)`, `text("HI", 4, 4, 3)`, `color(3)`. A shade outside 1..4 is an error. `cls()` clears to shade 1.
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
10. Memory is small: stay under about 100 KB of Lua data (`mem()` shows KB used; the hard limit is 192 KB). Avoid creating new tables or strings every frame in `_update` and `_draw` where you can; reuse them.
11. Each of `_update` and `_draw` must finish quickly (at 60 fps there are about 16 ms per frame). The console stops a callback that runs more than 5,000,000 Lua instructions.
12. Save data is one string of at most 4096 bytes: `savedata(str)` and `loaddata()`. Convert numbers with `tostring` / `tonumber`.
13. Prefer the built-in drawing functions to per-pixel loops. Draw order is the order of the calls. Text uses the Moonboy Round font in mixed case: capitals are 7 pixels tall, a text line is 10 pixels high (put lines at least 10 pixels apart; `\n` moves down 10), and every letter has its own width of 1 to 5 pixels, so never place text by counting characters: use `textw(str)` to centre or right-align it. About 27 capitals or 29 lower-case letters fit across the screen, and 12 lines fit down it.
14. If the user pastes an error, the cause is usually one of: a function that does not exist, a shade not in 1..5, a palette not in 0..44, a sprite number out of range, a nil value (a variable used before it was set), or a typo. Fix it and give the full file again.
15. Keep code simple and commented. The user may be a beginner.
16. **Every sound is an instrument of the console's built-in bank** (recorded piano, strings, bass, drums and so on). Play one from Lua with `inote(inst, midi, frames [, vol])`, or write a sound effect in `sfx.txt` with `sfx N inst=I`. There is no `tone`, `note` or `duty`, and no pulse, triangle or noise sound: calling those functions stops the game with an error. Games can not add their own samples; only the instrument numbers listed in "The instrument bank" at the end of this file exist, so never invent one (`instrument_name(n)` returns nil for a missing one). Sound effects and music are plain text files, `sfx.txt` and `music.txt`, in the formats of section 6; write them as separate files and say which file each block belongs to. Do not claim that the music sounds good; you cannot hear it.

Do not claim that a game has been tested. You cannot run it; the user will.

---

## Starter file

```lua
local PAL = 0                -- which of the console's 45 palettes this game uses (the user can change this)

function _init()
  x, y = 80, 60
end

function _update()
  if btn(LEFT)  then x = x - 1 end
  if btn(RIGHT) then x = x + 1 end
  if btn(UP)    then y = y - 1 end
  if btn(DOWN)  then y = y + 1 end
  if btnp(A) then inote(3, 81, 6, 12) end    -- instrument 3 = marimba, 81 = the note A5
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

Sprite number n sits in the 128 x 128 sheet at x = (n % 16) * 8, y = (n // 16) * 8.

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
* **Custom art:** the user draws a `sheet.png` (at most 128 x 128) in the five guide greys `000000 404040 808080 bfbfbf ffffff` (shades 1 to 5; transparent pixels are see-through) and gives it to the packer, or the game draws its own sprites with `sset(x, y, shade)` as in example 2. The art has no colours of its own; the palette is chosen when it is drawn.

---

# Full API reference

'''

def main():
    api = rd('docs', 'API.md')
    body = api[api.index('## 1. The game loop'):]
    ex = {k: rd('sdk', 'examples', d, 'main.lua') for k, d in (('EX1', 'dots'), ('EX2', 'tiles'), ('EX3', 'coroutine'), ('EX4', 'stereo'))}
    text = HEAD
    for k, v in ex.items(): text = text.replace('@%s@' % k, v)
    intro = api[api.index('Games are written'):api.index('## 1. The game loop')].rstrip('\n')
    bank = rd('docs', 'INSTRUMENTS.md')
    bank = bank[bank.index('**A game brings its own instruments.**'):]
    out = text + intro + '\n\n' + body + '\n\n---\n\n# The instrument bank\n\n' + bank + '\n'
    open(os.path.join(ROOT, 'docs', 'LLM_GUIDE.md'), 'w', encoding='utf-8').write(out)
    print('wrote docs/LLM_GUIDE.md (%d lines)' % out.count('\n'))
main()
