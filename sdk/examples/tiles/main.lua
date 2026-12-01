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
