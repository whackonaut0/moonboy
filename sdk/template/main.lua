-- TEMPLATE: copy this folder, rename it, and start editing.
-- Pack it into a cart:   moonboy-emu --pack mygame.mbc path/to/this/folder
-- Run it:                moonboy-emu path/to/this/folder      (F5 reloads it after you save)
--
-- COLOUR: Moonboy has 50 fixed palettes (docs/PALETTES.md), each with 5 colours. palette(n) chooses the palette for what you draw
-- next, and a colour in a drawing call is a SHADE of that palette: shades 1 to 5 follow the palette's listed order (usually darkest
-- to lightest; artist-order palettes keep their artist's order). There is no other way to get a colour, and that is what makes
-- every Moonboy game look like it belongs on the same console.

function _init()
  -- runs once when the cart starts
  x, y = 80, 60
end

function _update()
  -- runs once per frame (60 per second unless you call setfps(30)); read buttons and change state here
  if btn(LEFT)  then x = x - 1 end
  if btn(RIGHT) then x = x + 1 end
  if btn(UP)    then y = y - 1 end
  if btn(DOWN)  then y = y + 1 end
  if btnp(A) then inote(19, 81, 6, 12) end    -- btnp = pressed this frame only; instrument 3 = marimba, 81 = the note A5
end

function _draw()
  -- runs once per frame after _update; draw everything here
  palette(0)                                   -- choose palette 0
  cls(1)                                       -- clear to shade 1 (first colour, usually darkest)
  circfill(x, y, 4, 5)                         -- shade 5 (last colour, usually lightest)
  text("HELLO MOONBOY", 4, 4, 5)
  palette(3)                                   -- a different palette for the next things drawn
  circfill(30, 90, 6, 4)
end
