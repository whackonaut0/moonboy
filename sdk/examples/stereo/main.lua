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
