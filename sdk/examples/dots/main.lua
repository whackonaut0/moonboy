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
