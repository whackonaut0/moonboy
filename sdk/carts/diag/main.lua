-- DIAG: bench diagnostics for the real hardware. Not a game.
-- What to look for on the real board:
--   * TOP arrow and the word TOP must be at the top edge, text must read left-to-right (not mirrored).
--     If not, change CONFIG_MB_LCD_ORIENTATION (menuconfig: Moonboy -> LCD orientation) and rebuild.
--   * The four bars must look ORANGE, GREEN, BLUE, WHITE in that order (each bar is drawn from a different console
--     palette). If the orange bar looks blue and the blue bar looks brown, red and blue are swapped: toggle
--     CONFIG_MB_LCD_SWAP_BYTES.
--   * Every button lights its box. A plays a note, B plays a lower note.
--   * LEDs walk along the bar, one at a time (if the LED bar is fitted).
--   * Touch the screen: a white cross follows your finger and the box shows its x,y (0..159, 0..119). The cross must
--     be exactly under the finger. Touch the four corners to check. If it is mirrored, change
--     CONFIG_MB_TOUCH_MIRROR_X / CONFIG_MB_TOUCH_MIRROR_Y (menuconfig: Moonboy) and rebuild.
-- Press and hold X + Y + START for 1.5 s to go back to the menu.

-- Colours: palette 2 (Ink, greys) draws the page; the bars and highlights borrow shades from other palettes.
local GREY, ORANGE_P, GREEN_P, BLUE_P, WHITE_P, AMBER_P = 2, 5, 13, 7, 0, 5
t = 0

local names = {
  {LEFT, "L", 6, 78}, {RIGHT, "R", 30, 78}, {UP, "U", 18, 66}, {DOWN, "D", 18, 90},
  {A, "A", 132, 82}, {B, "B", 118, 90}, {X, "X", 118, 74}, {Y, "Y", 104, 82}, {START, "ST", 70, 97},
}

function _update()
  if btnp(A) then inote(3, 72, 10, 12) end
  if btnp(B) then inote(3, 60, 10, 12) end
  t = t + 1
end

function _draw()
  palette(GREY)
  cls(1)
  -- orientation: arrow at the top, label, and a marker in the top-left corner
  palette(AMBER_P); rectfill(0, 0, 5, 5, 5)         -- amber square = top-left corner
  palette(GREY)
  line(80, 1, 74, 8, 5); line(80, 1, 86, 8, 5); line(80, 1, 80, 14, 5)
  text("TOP", 70, 17, 5)
  palette(AMBER_P); text("LEFT", 2, 8, 5)
  palette(GREY); text("160X120", 108, 2, 2)
  -- colour bars: orange (palette 5 shade 3), green (palette 13 shade 3), blue (palette 7 shade 2), white (palette 0 shade 5)
  palette(ORANGE_P); rectfill(10, 28, 39, 44, 3)
  palette(GREEN_P);  rectfill(45, 28, 74, 44, 3)
  palette(BLUE_P);   rectfill(80, 28, 109, 44, 2)
  palette(WHITE_P);  rectfill(115, 28, 144, 44, 5)
  palette(GREY)
  for _, bar in ipairs({{"ORANGE", 24}, {"GREEN", 59}, {"BLUE", 94}, {"WHITE", 129}}) do
    text(bar[1], bar[2] - textw(bar[1]) // 2, 48, 5)
  end
  -- buttons
  for _, b in ipairs(names) do
    local w = (b[2] == "ST") and 17 or 11              -- box size: the letters are 5 x 7 pixels
    local on = btn(b[1])
    palette(on and AMBER_P or GREY)
    rectfill(b[3], b[4], b[3] + w - 1, b[4] + 10, on and 5 or 2)
    text(b[2], b[3] + (w - textw(b[2])) // 2, b[4] + 2, on and 1 or 5)
  end
  palette(GREY)
  -- touch: cross under the finger, coordinates in the box
  local tx, ty = touch()
  if tx then
    line(tx - 5, ty, tx + 5, ty, 5); line(tx, ty - 5, tx, ty + 5, 5)
    palette(AMBER_P); circ(tx, ty, 3, 5)
    text(tx .. "," .. ty, 108, 60, 4)
  else
    text("TOUCH ME", 108, 60, 2)
  end
  -- a 1-pixel border to show the whole screen is visible
  palette(GREY)
  rect(0, 0, SCREEN_W - 1, SCREEN_H - 1, 2)
  -- LED walk
  ledall(0, 0, 0)
  local i = (t // 20) % 4
  led(i, 255, 255, 255)
  text("A:NOTE B:LOW NOTE", 4, 111, 2)
end
