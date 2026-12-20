-- MOON SLOPE: a downhill skiing placeholder game for Moonboy (original; not a copy of any other game).
-- LEFT/RIGHT turn   DOWN straight down   A tuck (faster)   B or UP brake   START pause
-- Outrun the avalanche behind you. The eight LEDs light up as it gets closer.
--
-- ART: sheet.png is a PLACEHOLDER made by tools/make_slope_sprites.py. Replace it with real art that keeps the same layout
-- (see the SPRITES table below). The sheet only holds shades (1 to 5 in the palette's listed order; usually 1 darkest .. 5 lightest);
-- the palette each kind of object is drawn in is chosen in the PALETTES block below, so every kind of object can look different with the same sheet.
-- All tuning numbers are in the block just below; they have not been play-tested on a real device.

setfps(30)

local START_GAP   = 90      -- pixels between you and the avalanche at the start
local MAX_GAP     = 110     -- the gap can never grow beyond this
local BASE_SPEED  = 2.0     -- pixels per frame, going straight down
local TUCK_BONUS  = 1.0
local BRAKE_SPEED = 0.6
local CRASH_TIME  = 24      -- frames you lie in the snow after a crash
local JUMP_TIME   = 22
local DENSITY     = 14      -- percent of 16x16 cells that hold an object

local VY = { 0.25, 0.7, 1.0, 0.7, 0.25 }     -- down-slope share of your speed for heading -2..2
local VX = { -0.9, -0.5, 0.0, 0.5, 0.9 }     -- sideways share of your speed for heading -2..2

-- SPRITES: first sprite number, size in tiles (w, h), and the anchor point inside the picture (ax, ay)
-- that sits on the spot where the object stands on the snow.
local SK_STAND = { 0, 2, 4, 2, 8, 28 }       -- sprites 0, 2, 4 = heading 0, 1, 2 (left turns are mirrored)
local SK_CRASH = { 6, 3, 2, 12, 14 }
local SK_AIR   = { 9, 2, 4, 8, 28 }
local TREES    = { { 12, 4, 8, 16, 61 }, { 64, 4, 4, 16, 29 }, { 68, 4, 4, 16, 29 }, { 72, 4, 4, 16, 29 } }
local ROCKS    = { { 128, 3, 2, 12, 13 }, { 131, 3, 2, 12, 13 }, { 134, 3, 2, 12, 13 } }
local RAMP     = { 137, 4, 2, 16, 13 }
local PUFFS    = { 160, 164 }                -- 4 x 2 tiles each
local TUFTS    = { 192, 193 }                -- 1 x 1 tile each

-- PALETTES (numbers from docs/PALETTES.md) and the shades used in the screens
local P_SNOW, P_SKIER, P_TREE, P_ROCK, P_MOSS, P_RAMP, P_AVAL = 7, 0, 6, 2, 6, 5, 14
local ROCK_PAL = { P_ROCK, P_ROCK, P_MOSS }          -- the three rock sprites
-- shades in the snow palette: 1 dark (ink), 2 deep blue, 4 light blue, 5 pale snow (3 is not used by the art)
local INK, BLUE, SHADE, SNOW = 1, 2, 4, 5

local state, best = "title", tonumber(loaddata() or "0") or 0
local seed, t = 0, 0
local px, py, heading, speed, jump, crash, gap, paused, buried = 0, 0, 0, 0, 0, 0, START_GAP, false, false
local late = {}            -- objects drawn after the skier (they are lower on the slope)

-- ---------------------------------------------------------------- the endless course
local function hash(cx, cy)
  local h = (cx * 73856093) ~ (cy * 19349663) ~ seed
  h = h ~ (h >> 13)
  h = h * 1274126177
  h = h ~ (h >> 16)
  return h & 0x7fffffff
end

-- returns kind (1 tree, 2 rock, 3 ramp), world x, world y, variant for the 16x16 cell, or nil
local function get_obj(cx, cy)
  if cy < 6 then return nil end                  -- clear start area
  local h = hash(cx, cy)
  if (h >> 20) % 100 >= DENSITY then return nil end
  local k = (h >> 12) % 10
  local kind = (k < 6) and 1 or ((k < 8) and 2 or 3)
  return kind, cx * 16 + ((h >> 4) & 15), cy * 16 + ((h >> 8) & 15), (h >> 16) % 4
end

-- ---------------------------------------------------------------- drawing helpers
local function pic(s, x, y, pal)                 -- draw a sprite description {n, w, h, ax, ay} anchored at x, y, in palette pal
  spr(s[1], x - s[4], y - s[5], s[2], s[3], false, false, pal)
end

local function draw_obj(kind, x, y, v)
  if kind == 1 then pic(TREES[v + 1], x, y, P_TREE)
  elseif kind == 2 then pic(ROCKS[v % 3 + 1], x, y, ROCK_PAL[v % 3 + 1])
  else pic(RAMP, x, y, P_RAMP) end
end

local function draw_skier(sx, sy)
  if crash > 0 then
    spr(SK_CRASH[1], sx - SK_CRASH[4], sy - SK_CRASH[5], SK_CRASH[2], SK_CRASH[3], false, false, P_SKIER)
  elseif jump > 0 then
    spr(SK_AIR[1], sx - SK_AIR[4], sy - SK_AIR[5], SK_AIR[2], SK_AIR[3] + 0, heading < 0, false, P_SKIER)
  else
    local a = math.abs(heading)
    spr(a * 2, sx - 8, sy - 28, 2, 4, heading < 0, false, P_SKIER)
  end
end

local function draw_avalanche(fy)
  if fy <= 0 then return end
  palette(P_AVAL)
  rectfill(0, 0, SCREEN_W - 1, fy - 16, 5)
  local off = math.floor(t * 0.5) % 64
  for i = -2, 5 do
    spr(PUFFS[i % 2 + 1], i * 32 + off, fy - 16, 4, 2)
  end
  palette(P_SNOW)
end

local function centered(str, y, c)
  text(str, (SCREEN_W - textw(str)) // 2, y, c)
end

local function panel(x0, y0, x1, y1)
  palette(P_SNOW)
  rectfill(x0, y0, x1, y1, INK); rect(x0 + 1, y0 + 1, x1 - 1, y1 - 1, SHADE)
end

-- ---------------------------------------------------------------- game flow
local function new_run()
  srand()
  seed = irnd(1000000)
  px, py, heading, speed = 0, 0, 0, BASE_SPEED
  jump, crash, gap, paused, buried, t = 0, 0, START_GAP, false, false, 0
  state = "play"
end

local function leds()
  if state ~= "play" then ledall(0, 0, 0); return end
  if crash > 0 then ledall(255, 70, 0); return end
  for i = 0, 7 do
    if gap < 80 - i * 10 then led(i, 120, 180, 255) else led(i, 0, 0, 0) end
  end
end

local HIT_W = { 6, 9 }                           -- how close (sideways) you must be to hit a tree / a rock

local function update_play()
  if btnp(START) then paused = not paused end
  if paused then return end
  t = t + 1

  if crash > 0 then
    crash = crash - 1
    speed = 0
    if crash == 0 then heading = 0; speed = 0.5 end
  else
    if btnp(LEFT)  and heading > -2 then heading = heading - 1; inote(19, 64, 2, 6) end
    if btnp(RIGHT) and heading < 2  then heading = heading + 1; inote(19, 64, 2, 6) end
    if btnp(DOWN) then heading = 0 end
    local base = BASE_SPEED + math.min(py / 4000, 1.0)
    local target = base
    if btn(UP) or btn(B) then target = BRAKE_SPEED elseif btn(A) then target = base + TUCK_BONUS end
    speed = speed + (target - speed) * 0.06
  end

  local vy = speed * VY[heading + 3]
  local vx = speed * VX[heading + 3]
  px = px + vx
  py = py + vy
  -- PLACEHOLDER remaps, as in storm/main.lua: the drum kit is no longer in the console's bank.
  if jump > 0 then jump = jump - 1; if jump == 0 then inote(19, 36, 4, 8) end end   -- was 26, bass drum

  if crash == 0 then
    local c0x, c0y = math.floor(px / 16), math.floor(py / 16)
    for cy = c0y - 1, c0y + 1 do
      for cx = c0x - 1, c0x + 1 do
        local kind, ox, oy = get_obj(cx, cy)
        if kind then
          local dx, dy = math.abs(px - ox), math.abs(py - oy)
          if kind == 3 then
            if jump == 0 and dx < 14 and dy < 3 then jump = JUMP_TIME; inote(19, 79, 14, 10) end
          elseif jump == 0 and dx < HIT_W[kind] and dy < 3 then
            crash = CRASH_TIME; speed = 0
            inote(19, 48, 12, 12)         -- was 27, snare
          end
        end
      end
    end
  end

  local av = 1.0 + math.min(py / 3000, 1.0)
  gap = math.min(gap + vy - av, MAX_GAP)
  if gap < 40 and t % 3 == 0 then inote(19, 84, 3, 5) end   -- was 34, hi-hat
  if gap <= 0 then
    buried = true
    state = "over"; t = 0
    local m = math.floor(py / 8)
    if m > best then best = m; savedata(tostring(best)) end
    silence()
    inote(20, 84, 30, 12)             -- was 35, crash cymbal
  end
end

local function draw_play()
  palette(P_SNOW)
  local camx, camy = px - SCREEN_W // 2, py - 40
  cls(SNOW)
  local sx, sy = SCREEN_W // 2, 40
  local nlate = 0
  for cy = math.floor(camy / 16), math.floor((camy + SCREEN_H + 66) / 16) do
    for cx = math.floor((camx - 24) / 16), math.floor((camx + SCREEN_W + 24) / 16) do
      local h = hash(cx, cy)
      spr(TUFTS[(h >> 9) % 2 + 1], cx * 16 + (h & 15) - camx, cy * 16 + ((h >> 4) & 15) - camy, 1, 1, false, false, P_SNOW)
      local kind, ox, oy, v = get_obj(cx, cy)
      if kind then
        if oy <= py then draw_obj(kind, ox - camx, oy - camy, v)
        else
          nlate = nlate + 1
          late[nlate * 4 - 3] = kind; late[nlate * 4 - 2] = ox - camx; late[nlate * 4 - 1] = oy - camy; late[nlate * 4] = v
        end
      end
    end
  end
  if jump > 0 then
    local lift = math.floor(math.sin(math.pi * (1 - jump / JUMP_TIME)) * 14)
    rectfill(sx - 5, sy, sx + 5, sy + 1, SHADE)
    draw_skier(sx, sy - lift)
  else
    draw_skier(sx, sy)
  end
  for i = 1, nlate do draw_obj(late[i * 4 - 3], late[i * 4 - 2], late[i * 4 - 1], late[i * 4]) end
  draw_avalanche(sy - math.floor(gap))

  local m = math.floor(py / 8)
  text(m .. "M", 3, 3, INK)
  local b = "BEST " .. best .. "M"
  text(b, SCREEN_W - 3 - textw(b), 3, INK)
  if state == "play" and t < 90 and not paused then centered("TURN  LEFT / RIGHT", SCREEN_H - 11, INK) end
  if paused then
    panel(36, 44, 124, 76)
    centered("PAUSED", 52, 5)
    centered("START: GO", 64, 4)
  end
end

local function draw_title()
  palette(P_SNOW)
  cls(SNOW)
  spr(TREES[2][1], 6 - 0, 66, 4, 4, false, false, P_TREE); spr(TREES[3][1], 122, 70, 4, 4, false, false, P_TREE)
  spr(72, 100, 84, 4, 4, false, false, P_TREE)
  pic(RAMP, 66, 100, P_RAMP)
  spr(0, 72, 62, 2, 4, false, false, P_SKIER)
  centered("MOON SLOPE", 12, INK)
  centered("OUTRUN THE AVALANCHE", 24, BLUE)
  if (t // 15) % 2 == 0 then palette(P_SKIER); centered("PRESS A", 40, 2); palette(P_SNOW) end
  centered("BEST " .. best .. "M", 110, INK)
end

local function draw_over()
  draw_play()
  panel(30, 30, 130, 84)
  centered("BURIED!", 37, 4)
  centered(math.floor(py / 8) .. " METERS", 48, 5)
  centered("BEST " .. best .. "M", 59, 5)
  if t > 20 and (t // 15) % 2 == 0 then centered("A: AGAIN", 72, 4) end
end

function _update()
  t = t + (state == "play" and 0 or 1)
  if state == "title" then
    if btnp(A) or btnp(START) then new_run() end
  elseif state == "play" then
    update_play()
  else
    if t > 20 and (btnp(A) or btnp(START)) then new_run() end
  end
  leds()
end

function _draw()
  if state == "title" then draw_title()
  elseif state == "play" then draw_play()
  else draw_over() end
end
