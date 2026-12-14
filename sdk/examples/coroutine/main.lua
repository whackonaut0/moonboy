-- Example 3: a coroutine for a timed sequence, plus a small screen-shake
local co
local shake = 0
function _init()
  co = coroutine.wrap(function()
    for i = 1, 3 do
      for f = 1, 30 do coroutine.yield() end   -- wait 30 frames
      shake = 8
      inote(19, 36, 8, 12)   -- was 26, bass drum; the drum kit left the console bank, see sdk/carts/storm
    end
  end)
end
function _update()
  if co then
    local ok = pcall(co)
    if not ok then co = nil end
  end
  if shake > 0 then shake = shake - 1 end
end
function _draw()
  palette(5)
  cls(1)
  camera(irnd(shake + 1) - shake // 2, irnd(shake + 1) - shake // 2)
  circfill(80, 60, 20, 4)
  camera()
  text("FRAME " .. frames(), 2, 2, 5)
end
