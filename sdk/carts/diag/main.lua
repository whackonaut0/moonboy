-- DIAG: bench diagnostics for the real hardware. Not a game.
--
-- This is the first thing to run on a board that has just been soldered. Every page checks one
-- thing, so that when something is wrong you know which wire to look at. docs/BRINGUP.md is the
-- order to do them in; this cart is what you look at while you do.
--
--   X = next page      Y = previous page      START held 3 s = back to the menu
--
-- WHAT EACH PAGE IS FOR, and what to change when it looks wrong:
--
--   1 SCREEN    The word TOP and the arrow must be at the top edge and read left to right, not
--               mirrored. If not: CONFIG_MB_LCD_ORIENTATION (menuconfig: Moonboy -> LCD orientation).
--               The four bars must read ORANGE, GREEN, BLUE, WHITE. If orange looks blue and blue
--               looks brown, red and blue are swapped: toggle CONFIG_MB_LCD_SWAP_BYTES.
--   2 BUTTONS   Every button must light its box. X and Y are tested by the page changing.
--   3 TOUCH     The cross must sit exactly under the finger and the numbers must reach 319,239 in
--               the far corner. If it is mirrored: CONFIG_MB_TOUCH_MIRROR_X / _Y.
--   4 PALETTES  All 50 console palettes as columns, then one at a time, five shades each. Looking
--               for a column that is black, or shades in an unexpected order (most run dark to
--               light; some keep the artist's listed order).
--   5 SOUND     A plays twelve notes at once (every voice of the mixer), B sweeps the keyboard.
--               This cart carries its own soundfont, so it also shows that the swap happened.
--   6 FACTS     What the firmware measured at boot: memory, PSRAM, which touch controller answered.
--               The same numbers the serial log prints, for when there is no laptop on the bench.

-- GREY is palette 0 (the house greyscale): dark palettes are for dark areas of games, not UI, and the old palette 2 failed contrast (worst 1.14:1).
local GREY, ORANGE_P, GREEN_P, BLUE_P, WHITE_P, AMBER_P, RED_P = 0, 5, 13, 7, 0, 5, 9
local NPAGE = 6
local W, H = SCREEN_W, SCREEN_H

page = 0
t = 0
pal_show = 0          -- which palette the "one at a time" strip is on
pal_hold = false      -- A pauses the walk
snd_msg = ""
snd_t = 0

-- Every helper is a global on purpose. A local function used above the line that defines it is a nil
-- global and stays silent until the frame that reaches it, which is exactly the wrong way to find out
-- something is broken while you are holding a soldering iron.

function hline(y, shade) line(0, y, W - 1, y, shade) end

function label(s, x, y, shade) text(s, x, y, shade) end

function center(s, y, shade) text(s, (W - textw(s)) // 2, y, shade) end

function kb(bytes)                     -- bytes as KB, one decimal, without floating-point surprises
  local neg = bytes < 0
  local v = neg and -bytes or bytes
  local whole = v // 1024
  local tenth = (v % 1024) * 10 // 1024
  return (neg and "-" or "") .. whole .. "." .. tenth .. "KB"
end

function top_bar(n, name)
  palette(GREY); rectfill(0, 0, W - 1, 11, 2)
  text(n .. "/" .. NPAGE .. " " .. name, 12, 2, 5)   -- clear of the top-left corner marker
  local hint = "X NEXT  Y BACK"
  text(hint, W - textw(hint) - 3, 2, 4)
end

function foot(s)
  palette(GREY); rectfill(0, H - 11, W - 1, H - 1, 1)
  text(s, 3, H - 9, 4)
end

-- ---------------------------------------------------------------- 1 SCREEN
function page_screen()
  palette(GREY); text("LEFT", 2, 14, 5)
  line(W // 2, 16, W // 2 - 8, 26, 5)
  line(W // 2, 16, W // 2 + 8, 26, 5)
  line(W // 2, 16, W // 2, 34, 5)
  center("TOP", 38, 5)
  local size = W .. "X" .. H
  text(size, W - textw(size) - 3, 14, 2)

  local bars = {{ORANGE_P, 3, "ORANGE"}, {GREEN_P, 3, "GREEN"}, {BLUE_P, 2, "BLUE"}, {WHITE_P, 5, "WHITE"}}
  local bw, gap = 68, 8
  local x0 = (W - (bw * 4 + gap * 3)) // 2
  for i, b in ipairs(bars) do
    local x = x0 + (i - 1) * (bw + gap)
    palette(b[1]); rectfill(x, 54, x + bw - 1, 108, b[2])
    palette(GREY); text(b[3], x + (bw - textw(b[3])) // 2, 112, 5)
  end
  palette(GREY)
  center("THE BARS MUST READ LEFT TO RIGHT AS LABELLED", 130, 4)
  center("IF ORANGE LOOKS BLUE: CONFIG_MB_LCD_SWAP_BYTES", 142, 2)
  center("IF TOP IS NOT AT THE TOP: LCD_ORIENTATION", 154, 2)
  foot("EVERY EDGE OF THE BORDER MUST BE VISIBLE")
  -- Last, on top of the bar and the footer: a one-pixel border all the way round, so that a row or
  -- column being cut off anywhere shows. Drawn before them it was painted over, and this page asked
  -- you to look for an edge that was not there.
  palette(GREY)
  rect(0, 0, W - 1, H - 1, 5)
  palette(AMBER_P); rectfill(0, 0, 7, 7, 5)         -- the corner marker goes over the border too
end

-- ---------------------------------------------------------------- 2 BUTTONS
BTNS = {
  {UP,    "U",  70,  60}, {LEFT,  "L",  38,  92}, {RIGHT, "R", 102,  92}, {DOWN,  "D",  70, 124},
  {X,     "X", 232,  60}, {Y,     "Y", 200,  92}, {A,     "A", 264,  92}, {B,     "B", 232, 124},
  {START, "ST", 139, 160},
}

function page_buttons()
  palette(GREY)
  center("PRESS EVERY BUTTON: ITS BOX MUST LIGHT", 20, 4)
  for _, b in ipairs(BTNS) do
    local w = (b[2] == "ST") and 42 or 26
    local on = btn(b[1])
    palette(on and AMBER_P or GREY)
    rectfill(b[3], b[4], b[3] + w - 1, b[4] + 23, on and 5 or 2)
    palette(GREY)
    rect(b[3], b[4], b[3] + w - 1, b[4] + 23, 4)
    text(b[2], b[3] + (w - textw(b[2])) // 2, b[4] + 8, on and 1 or 5)
  end
  palette(GREY)
  center("X AND Y ALSO CHANGE THE PAGE - THAT IS THEIR TEST", 192, 2)
  center("START HELD 3 S LEAVES THIS CART", 204, 2)
  foot("NO BOX LIGHTS AT ALL: CHECK THE MCP23017 AT 0X20")
end

-- ---------------------------------------------------------------- 3 TOUCH
function page_touch()
  palette(GREY)
  -- Shade 2, not 1: the background is shade 1 and a grid the same colour as the background is no
  -- grid at all. Worth saying because it looked fine in code and was invisible on screen.
  for gx = 0, W - 1, 32 do line(gx, 12, gx, H - 12, 2) end
  for gy = 24, H - 12, 24 do line(0, gy, W - 1, gy, 2) end
  -- Corner targets: the four places where a mirrored or mis-scaled panel shows itself first.
  palette(AMBER_P)
  rectfill(0, 12, 9, 21, 4); rectfill(W - 10, 12, W - 1, 21, 4)
  rectfill(0, H - 22, 9, H - 13, 4); rectfill(W - 10, H - 22, W - 1, H - 13, 4)
  palette(GREY)
  text("0,0", 12, 14, 4)
  local far = (W - 1) .. "," .. (H - 1)
  text(far, W - textw(far) - 12, H - 20, 4)

  local tx, ty = touch()
  if tx then
    palette(WHITE_P)
    line(tx - 10, ty, tx + 10, ty, 5); line(tx, ty - 10, tx, ty + 10, 5)
    palette(AMBER_P); circ(tx, ty, 4, 5)
    palette(GREY)
    local s = tx .. "," .. ty
    rectfill(W // 2 - 40, H // 2 - 10, W // 2 + 40, H // 2 + 8, 1)
    center(s, H // 2 - 4, 5)
  else
    palette(GREY)
    center("TOUCH THE SCREEN", H // 2 - 4, 2)
  end
  foot("MIRRORED OR OFFSET? TOUCH_MIRROR_X / TOUCH_MIRROR_Y")
end

-- ---------------------------------------------------------------- 4 PALETTES
function page_palettes()
  palette(GREY)
  center("ALL " .. PALETTES .. " CONSOLE PALETTES, FIVE SHADES EACH", 16, 4)
  -- Every palette at once, as columns. A column that is black is the thing to look for; most
  -- palettes climb from dark at the bottom to light at the top, but some keep the artist's order.
  local cw = W // PALETTES
  local x0 = (W - cw * PALETTES) // 2
  for p = 0, PALETTES - 1 do
    palette(p)
    for sh = 1, 5 do
      local y = 28 + (5 - sh) * 14
      rectfill(x0 + p * cw, y, x0 + p * cw + cw - 2, y + 12, sh)
    end
  end
  palette(GREY)
  hline(102, 1)
  -- One at a time, bigger, with its number.
  local p = pal_show
  palette(GREY)
  center("PALETTE " .. p .. (pal_hold and "  (HELD)" or ""), 110, 5)
  local sw2 = 56
  local sx = (W - sw2 * 5) // 2
  for sh = 1, 5 do
    local x = sx + (sh - 1) * sw2
    palette(p); rectfill(x, 126, x + sw2 - 3, 186, sh)
    -- Outline, because shade 1 of a dark palette is all but the background colour: without this the
    -- darkest swatch simply is not there and the instruction below cannot be followed.
    palette(GREY); rect(x, 126, x + sw2 - 3, 186, 3)
    text(tostring(sh), x + (sw2 - 3 - textw(tostring(sh))) // 2, 190, 4)
  end
  palette(GREY)
  center("LEFT / RIGHT STEP   A HOLDS THE WALK", 206, 2)
  foot("MOST DARK-TO-LIGHT; SOME ARTIST ORDER")
end

-- ---------------------------------------------------------------- 5 SOUND
function page_sound()
  palette(GREY)
  center("SOUND", 18, 5)
  -- This cart carries bank.mbsf, and a cart's soundfont REPLACES the console's bank while it runs.
  -- So instrument 0 must have a name (the console has nothing at 0) and 19 must have none (the
  -- console's Marimba is not in play). Both halves shown, because one alone proves little.
  local own = instrument_name(0)
  local console = instrument_name(19)
  text("CART SOUNDFONT", 16, 40, 4)
  text("INSTRUMENT 0: " .. (own or "MISSING"), 16, 54, own and 5 or 1)
  text(own and "   OK - READ OFF THE CART" or "   FAIL - bank.mbsf DID NOT LOAD", 16, 66, own and 4 or 1)
  text("INSTRUMENT 19: " .. (console or "NONE"), 16, 84, 5)
  text(console and "   UNEXPECTED - console bank still in play" or "   OK - console bank stood aside", 16, 96, console and 1 or 4)

  hline(112, 1)
  text("A   TWELVE NOTES AT ONCE (every voice)", 16, 122, 5)
  text("B   SWEEP THE KEYBOARD", 16, 136, 5)
  text("START IS NOT A SOUND TEST - IT LEAVES", 16, 150, 2)
  if snd_t > 0 then
    palette(AMBER_P); text(snd_msg, 16, 170, 5)
    palette(GREY)
  end
  center("SILENCE ON BOTH: CHECK THE PCM5101 WIRING", 196, 2)
  foot("ONE NOTE INSTEAD OF TWELVE: THE MIXER IS STEALING VOICES")
end

-- ---------------------------------------------------------------- 6 FACTS
function fact(y, k, v, shade)
  palette(GREY)
  text(k, 14, y, 4)
  text(v, 150, y, shade or 5)
end

function page_facts()
  local h = hwinfo()
  palette(GREY)
  center("WHAT THIS MACHINE SAYS IT IS", 16, 5)
  if h.hardware then
    fact(34,  "BOARD",         h.board)
    fact(46,  "TOUCH CHIP",    h.touch ~= "" and h.touch or "NONE ANSWERED", h.touch ~= "" and 5 or 1)
    fact(58,  "PSRAM",         h.psram_total > 0 and (kb(h.psram_free) .. " FREE OF " .. kb(h.psram_total)) or "NONE FOUND",
              h.psram_total > 0 and 5 or 1)
    fact(70,  "SRAM FREE NOW", kb(h.sram_free))
    fact(82,  "A GAME GETS",   kb(h.sram_flat), h.sram_flat > 0 and 5 or 1)
    palette(GREY)
    if h.psram_total == 0 then
      text("PSRAM READS ZERO - STOP AND CHECK THE BOARD", 14, 110, 1)
    else
      text("NOTHING HERE NEEDS A DECISION TODAY", 14, 110, 4)
    end
  else
    palette(GREY)
    center("DESKTOP HOST - NO BOARD FACTS", 40, 2)
    center("THE LINES BELOW ARE STILL REAL", 52, 4)
    center("RUN THIS ON THE BOARD FOR MEMORY AND TOUCH", 70, 2)
  end
  hline(122, 1)
  fact(130, "THIS CART",  kb(h.cart_bytes))
  fact(142, "LUA HEAP",   kb(h.lua_used) .. " OF " .. kb(h.lua_limit))
  fact(154, "SCREEN",     h.screen_w .. "X" .. h.screen_h .. " AT " .. h.fps .. "FPS")
  -- NOT PRESENT means a 0 reading only. It does not prove no cell is fitted: with USB plugged
  -- in, the charger node can read battery-like voltage with no battery connected.
  fact(166, "BATTERY",    h.battery_mv > 0 and (h.battery_mv .. " mV") or "NOT PRESENT",
            h.battery_mv > 0 and 5 or 2)
  palette(GREY)
  center("THESE ARE THE SAME NUMBERS THE SERIAL LOG PRINTS", 190, 2)
  center("SEE docs/BRINGUP.md FOR WHAT STOPS THE DAY", 202, 2)
  foot("FACTS ONLY - THIS PAGE CHANGES NOTHING")
end

-- ---------------------------------------------------------------- frame
function _update()
  t = t + 1
  if snd_t > 0 then snd_t = snd_t - 1 end

  if btnp(X) then page = (page + 1) % NPAGE end
  if btnp(Y) then page = (page - 1) % NPAGE end

  if page == 3 then
    if btnp(A) then pal_hold = not pal_hold end
    if btnp(LEFT)  then pal_show = (pal_show - 1) % PALETTES; pal_hold = true end
    if btnp(RIGHT) then pal_show = (pal_show + 1) % PALETTES; pal_hold = true end
    if not pal_hold and t % 24 == 0 then pal_show = (pal_show + 1) % PALETTES end
  elseif page == 4 then
    if btnp(A) then
      -- Twelve at once: MB_SVOICES is 12, so this is the whole mixer sounding together.
      --
      -- Twelve ADJACENT semitones, not a spread chord, for a reason worth writing down. Spread over
      -- octaves, every note's second harmonic lands exactly on another note of the chord, so a
      -- voice that never sounded is filled in by its neighbour and both the ear and a spectrum
      -- check call it present. Eleven semitones span less than an octave, so nothing any note
      -- produces can stand in for a missing one. It is a cluster rather than a chord; that is what
      -- a test for "did all twelve sound" ought to be.
      for i = 0, 11 do inote(0, 48 + i, 50, 5) end
      snd_msg = "12 NOTES - COUNT THEM, IT SHOULD BE A CHORD"
      snd_t = 90
    end
    if btnp(B) then
      inote(0, 36 + (t // 4) % 60, 20, 9)
      snd_msg = "SWEEPING"
      snd_t = 30
    end
  end
end

function _draw()
  palette(GREY)
  cls(1)
  if     page == 0 then top_bar(1, "SCREEN");   page_screen()
  elseif page == 1 then top_bar(2, "BUTTONS");  page_buttons()
  elseif page == 2 then top_bar(3, "TOUCH");    page_touch()
  elseif page == 3 then top_bar(4, "PALETTES"); page_palettes()
  elseif page == 4 then top_bar(5, "SOUND");    page_sound()
  else                  top_bar(6, "FACTS");    page_facts()
  end
  -- The LED walk runs on every page: if the strip is fitted it should always be moving, so a dead
  -- strip is obvious whichever page you happen to be looking at.
  ledall(0, 0, 0)
  led((t // 20) % 4, 255, 255, 255)
end
