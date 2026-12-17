-- Cover sample: a tiny cart that carries a 64x96 launcher cover.png.
-- It exists so the day-one SD card shows real cover art in the launcher carousel.
local t = 0

function _init()
  t = 0
end

function _update()
  t = t + 1
  if btnp(A) then inote(19, 72, 8, 10) end
end

function _draw()
  palette(0)
  cls(1)
  -- the same moon-and-hills picture as cover.png, drawn in the console palette
  rectfill(0, 0, SCREEN_W - 1, 110, 2)
  circfill(110, 70, 36, 4)
  circfill(126, 56, 30, 2)
  rectfill(0, 170, SCREEN_W - 1, SCREEN_H - 1, 3)
  rectfill(0, 196, SCREEN_W - 1, SCREEN_H - 1, 4)
  text("COVER SAMPLE", (SCREEN_W - textw("COVER SAMPLE")) // 2, 210, 1)
  if (t // 30) % 2 == 0 then
    text("PRESS A", (SCREEN_W - textw("PRESS A")) // 2, 224, 2)
  end
end
