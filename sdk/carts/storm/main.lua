-- STORM: the LED strip as a lightning flash, plus thunder from the drum kit and the wind.
-- Press A for a bolt now. B toggles the automatic storm. Palette 14 (Torchflame): the flash uses its shades.
auto = true
timer = 90
flash = 0
rain = {}
for i = 1, 40 do rain[i] = { x = irnd(SCREEN_W), y = irnd(SCREEN_H), s = 2 + irnd(3) } end

function bolt()
  flash = 10
  ledall(220, 230, 255)
-- PLACEHOLDER. The console's bank was cut back to the three instruments its own menus need;
-- the drum kit went with it, because games bring their own samples now. These calls were
-- remapped onto what is left so the cart still runs. It does not sound like it did, and it
-- is not meant to: this is a sample cart waiting to be replaced.
  inote(20, 84, 4, 15)               -- crack: was the crash cymbal (35), now a vibraphone, struck high
  inote(19, 36, 40, 12)              -- rumble: was the timpani (33), now a marimba, as low as it goes
end

function _update()
  if btnp(A) then bolt() end
  if btnp(B) then auto = not auto end
  if auto then
    timer = timer - 1
    if timer <= 0 then bolt(); timer = 60 + irnd(150) end
  end
  if flash > 0 then
    flash = flash - 1
    local v = flash * 22
    ledall(v, v, math.min(255, v + 30))
  end
  for _, d in ipairs(rain) do
    d.y = d.y + d.s
    d.x = d.x - 1
    if d.y > SCREEN_H or d.x < 0 then d.y = 0; d.x = irnd(SCREEN_W + 20) end
  end
end

function _draw()
  palette(14)
  local lit = flash > 5
  cls(lit and 5 or 1)
  for _, d in ipairs(rain) do line(d.x, d.y, d.x - 1, d.y + 3, lit and 2 or 4) end
  if flash > 6 then                                    -- zig-zag bolt
    local x = 60 + irnd(40)
    for y = 0, 90, 10 do
      local nx = x + irnd(14) - 7
      line(x, y, nx, y + 10, 1)
      x = nx
    end
  end
  text("STORM", 3, 3, lit and 1 or 5)
  text("A BOLT  B AUTO " .. (auto and "ON" or "OFF"), 3, SCREEN_H - 10, lit and 2 or 4)
end
