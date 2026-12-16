-- The Moonboy game engine the Moonside Editor writes out with every cart.
--
-- It is deliberately a plain readable Lua file rather than a black box: the whole point of the console is
-- that a developer can open what the editor made and change it. Everything the editor knows lives in
-- data.lua; everything that runs lives here.
--
-- Drawing is split by how much there is of it. The ground layer is loaded into the console's own map once
-- and drawn with a single map() call, which is C. The detail and canopy layers are mostly empty, so they are
-- drawn tile by tile but only where there is something and only on screen. Four full layers drawn from Lua
-- every frame would not hold 60 fps.

local D = include("data")

local TILE   = 8
local VIEW_W, VIEW_H = 160, 120

-- tile kinds, in the same order as the editor's list
local K_NORMAL, K_BLOCK, K_WATER, K_GRASS, K_HEAL, K_HURT, K_ICE, K_LEDGE = 0, 1, 2, 3, 4, 5, 6, 7

local cam = { x = 0, y = 0 }
local player = { x = 32, y = 32, dx = 0, dy = 1, face = 1, moving = false, hp = 10, maxhp = 10,
                 strafe = false, cool = 0, slide = 0, sx = 0, sy = 0 }
local shots, actors, fired = {}, {}, {}
local msg, msg_t = nil, 0
local flags = {}

-- ---- unpacking the editor's data ---------------------------------------------------------------------
-- The ground arrives as two byte strings, one tile and one palette per cell, and goes straight into the
-- console's own map so that drawing it costs one C call a frame. The strings are dropped afterwards.
-- A table per cell would be sixteen thousand tables, which does not fit in the console's memory -- that is
-- not a guess, an earlier version of this engine ran out at 196 KB of a 192 KB budget.
--
-- Detail and canopy are sparse: a flat list of x, y, tile, palette, four numbers a cell, only where there
-- is something.

local sparse = { [2] = {}, [4] = {} }     -- keyed by layer, each a map of y*W+x -> {t, p}

local function unpack_sparse(list, into)
  local i = 1
  while i + 3 <= #list do
    into[list[i + 1] * D.W + list[i]] = { t = list[i + 2], p = list[i + 3] }
    i = i + 4
  end
end

local function tile_at(l, x, y)
  if x < 0 or y < 0 or x >= D.W or y >= D.H then return 0, 0 end
  if l == 1 then return mget(x, y), mpal(x, y) end
  local c = sparse[l] and sparse[l][y * D.W + x]
  if c then return c.t, c.p end
  return 0, 0
end

-- What the ground does to whoever stands on it. Set in the editor's Tileset tab, per tile.
local function kind_at(x, y)
  if x < 0 or y < 0 or x >= D.W or y >= D.H then return K_BLOCK, 0 end
  local t = tile_at(1, x, y)
  local info = D.tileinfo[t]
  if not info then return K_NORMAL, 0 end
  return info.kind, info.value
end

-- ---- setting up --------------------------------------------------------------------------------------
function _init()
  -- the ground into the console's map: one byte a cell, then the strings go
  local gt, gp = D.ground_t, D.ground_p
  if gt then
    local i = 1
    for y = 0, D.H - 1 do
      for x = 0, D.W - 1 do
        if x < 64 and y < 64 then mset(x, y, string.byte(gt, i) or 0, string.byte(gp, i) or 0) end
        i = i + 1
      end
    end
  end
  D.ground_t, D.ground_p = nil, nil
  unpack_sparse(D.sparse1 or {}, sparse[2])
  unpack_sparse(D.sparse2 or {}, sparse[4])
  D.sparse1, D.sparse2 = nil, nil

  for i = 1, #D.placed do
    local pl = D.placed[i]
    local def = D.actors[pl.a]
    if def then
      actors[#actors + 1] = { def = def, id = pl.a, x = pl.x * TILE, y = pl.y * TILE,
                              hx = pl.x * TILE, hy = pl.y * TILE, anim = pl.anim or 0,
                              t = 0, dir = 1, hp = def.hp, alive = true }
    end
  end
  setfps(60)
end

-- ---- moving ------------------------------------------------------------------------------------------
local function solid(px, py)
  local k = kind_at(px // TILE, py // TILE)
  return k == K_BLOCK or k == K_WATER
end

local function can_stand(px, py, w, h)
  return not (solid(px, py) or solid(px + w - 1, py) or solid(px, py + h - 1) or solid(px + w - 1, py + h - 1))
end

local function move_box(e, dx, dy, w, h)
  if dx ~= 0 and can_stand(e.x + dx, e.y, w, h) then e.x = e.x + dx end
  if dy ~= 0 and can_stand(e.x, e.y + dy, w, h) then e.y = e.y + dy end
end

local function update_player()
  local sp = 1
  local ix, iy = 0, 0
  if btn(LEFT) then ix = -sp elseif btn(RIGHT) then ix = sp end
  if btn(UP) then iy = -sp elseif btn(DOWN) then iy = sp end

  player.strafe = btn(B)
  if (ix ~= 0 or iy ~= 0) and not player.strafe then
    player.dx, player.dy = ix, iy
    if iy < 0 then player.face = 0 elseif iy > 0 then player.face = 1
    elseif ix < 0 then player.face = 2 else player.face = 3 end
  end
  player.moving = (ix ~= 0 or iy ~= 0)

  -- ice keeps you going after you stop pushing
  local k, v = kind_at(player.x // TILE, player.y // TILE)
  if k == K_ICE then
    if player.moving then player.sx, player.sy = ix, iy end
    if player.sx ~= 0 or player.sy ~= 0 then ix, iy = player.sx, player.sy end
  else
    player.sx, player.sy = 0, 0
  end

  move_box(player, ix, iy, 8, 8)

  if k == K_HURT and (frames() % 30) == 0 then player.hp = math.max(0, player.hp - (v > 0 and v or 1)) end
  if k == K_HEAL and (frames() % 30) == 0 then player.hp = math.min(player.maxhp, player.hp + (v > 0 and v or 1)) end

  if player.cool > 0 then player.cool = player.cool - 1 end
  if btnp(A) and player.cool == 0 then
    player.cool = 10
    local d = { {0,-2}, {0,2}, {-2,0}, {2,0} }
    shots[#shots + 1] = { x = player.x + 2, y = player.y + 2,
                          dx = d[player.face + 1][1], dy = d[player.face + 1][2], life = 40 }
    sfx(0)
  end
end

local function update_shots()
  for i = #shots, 1, -1 do
    local s = shots[i]
    s.x = s.x + s.dx; s.y = s.y + s.dy; s.life = s.life - 1
    local dead = s.life <= 0 or solid(s.x, s.y)
    if not dead then
      for _, a in ipairs(actors) do
        if a.alive and s.x >= a.x and s.x < a.x + a.def.w * TILE
                   and s.y >= a.y and s.y < a.y + a.def.h * TILE then
          a.hp = a.hp - 1
          if a.hp <= 0 then a.alive = false; fire_trigger_for(a, 3) end
          dead = true
          break
        end
      end
    end
    if dead then table.remove(shots, i) end
  end
end

local function update_actors()
  for _, a in ipairs(actors) do
    if a.alive then
      a.t = a.t + 1
      local sp = a.def.speed
      local m = a.def.move
      local r = (a.def.range > 0 and a.def.range or 4) * TILE
      if m == 1 then                                        -- patrol across
        if (a.t // sp) % 2 == 0 then a.dir = 1 else a.dir = -1 end
        if math.abs(a.x + a.dir - a.hx) <= r then move_box(a, a.dir, 0, a.def.w * TILE, a.def.h * TILE) end
      elseif m == 2 then                                    -- patrol up and down
        if (a.t // sp) % 2 == 0 then a.dir = 1 else a.dir = -1 end
        if math.abs(a.y + a.dir - a.hy) <= r then move_box(a, 0, a.dir, a.def.w * TILE, a.def.h * TILE) end
      elseif m == 3 then                                    -- wander
        if a.t % 24 == 0 then a.rx = irnd(3) - 1; a.ry = irnd(3) - 1 end
        if a.t % sp == 0 then move_box(a, a.rx or 0, a.ry or 0, a.def.w * TILE, a.def.h * TILE) end
      elseif m == 4 or m == 5 then                          -- chase or flee
        local s = (m == 4) and 1 or -1
        if a.t % sp == 0 then
          local ddx = (player.x > a.x) and s or ((player.x < a.x) and -s or 0)
          local ddy = (player.y > a.y) and s or ((player.y < a.y) and -s or 0)
          move_box(a, ddx, ddy, a.def.w * TILE, a.def.h * TILE)
        end
      end
      -- touching the player
      if player.x < a.x + a.def.w * TILE and player.x + 8 > a.x
         and player.y < a.y + a.def.h * TILE and player.y + 8 > a.y then
        if (frames() % 30) == 0 and a.def.dmg > 0 then player.hp = math.max(0, player.hp - a.def.dmg) end
        fire_trigger_for(a, 0)
      end
    end
  end
end

-- ---- triggers ----------------------------------------------------------------------------------------
local function do_action(act)
  local k = act.kind
  if k == 1 then msg, msg_t = act.text, 150
  elseif k == 2 then player.x, player.y = act.a * TILE, act.b * TILE
  elseif k == 6 then sfx(act.a)
  elseif k == 7 then music(act.a)
  elseif k == 8 then flags[act.a] = act.b
  elseif k == 9 then player.hp = math.min(player.maxhp, player.hp + (act.a > 0 and act.a or 1))
  elseif k == 10 then player.hp = math.max(0, player.hp - (act.a > 0 and act.a or 1))
  end
end

local function run_trigger(id)
  local t = D.triggers[id]
  if not t then return end
  if t.once == 1 and fired[id] then return end
  fired[id] = true
  for _, a in ipairs(t.acts) do do_action(a) end
end

function fire_trigger_for(a, when)
  for id, t in pairs(D.triggers) do
    if t.when == when then run_trigger(id) end
  end
end

local function update_areas()
  for _, ar in ipairs(D.areas) do
    local t = D.triggers[ar.t]
    if t then
      local inside = player.x + 4 >= ar.x * TILE and player.x + 4 < (ar.x + ar.w) * TILE
                 and player.y + 4 >= ar.y * TILE and player.y + 4 < (ar.y + ar.h) * TILE
      if inside and (t.when == 0 or t.when == 5) then run_trigger(ar.t) end
      if inside and t.when == 4 and btnp(A) then run_trigger(ar.t) end
    end
  end
end

-- ---- the frame ---------------------------------------------------------------------------------------
function _update()
  if msg_t > 0 then
    msg_t = msg_t - 1
    if btnp(A) or btnp(B) then msg_t = 0 end
    if msg_t == 0 then msg = nil end
    return
  end
  update_player()
  update_shots()
  update_actors()
  update_areas()
  cam.x = math.max(0, math.min(player.x - VIEW_W // 2, D.W * TILE - VIEW_W))
  cam.y = math.max(0, math.min(player.y - VIEW_H // 2, D.H * TILE - VIEW_H))
end

local function draw_sparse(l)
  local x0, y0 = cam.x // TILE, cam.y // TILE
  for y = y0, y0 + VIEW_H // TILE + 1 do
    for x = x0, x0 + VIEW_W // TILE + 1 do
      local t, p = tile_at(l, x, y)
      if t > 0 then spr(t, x * TILE - cam.x, y * TILE - cam.y, 1, 1, false, false, p) end
    end
  end
end

function _draw()
  cls(1)
  camera(0, 0)
  map(cam.x // TILE, cam.y // TILE, -(cam.x % TILE), -(cam.y % TILE), VIEW_W // TILE + 2, VIEW_H // TILE + 2)
  draw_sparse(2)

  for _, a in ipairs(actors) do
    if a.alive then
      local an = a.def.anims[(a.anim or 0) + 1]
      if an and #an.f > 0 then
        local fr = an.f[((a.t // an.speed) % #an.f) + 1]
        spr(fr, a.x - cam.x, a.y - cam.y, a.def.w, a.def.h, false, false, a.def.pal)
      else
        rectfill(a.x - cam.x, a.y - cam.y, a.x - cam.x + a.def.w * TILE - 1,
                 a.y - cam.y + a.def.h * TILE - 1, 4)
      end
    end
  end

  rectfill(player.x - cam.x + 1, player.y - cam.y + 1, player.x - cam.x + 6, player.y - cam.y + 6, 5)
  for _, s in ipairs(shots) do pset(s.x - cam.x, s.y - cam.y, 5) end

  draw_sparse(4)

  -- the UI the editor laid out
  for _, e in ipairs(D.ui) do
    local show = e.show
    local on = (show == 0) or (show == 1 and player.hp < player.maxhp)
    if on then
      if e.kind == 0 and e.tile > 0 then
        spr(e.tile, e.x, e.y, math.max(1, e.w // TILE), math.max(1, e.h // TILE), false, false, e.pal)
      elseif e.kind == 1 then
        text(e.text, e.x, e.y, 5)
      elseif e.kind == 2 then
        rectfill(e.x, e.y, e.x + e.w - 1, e.y + e.h - 1, 2)
        local w = (e.w - 2) * player.hp // player.maxhp
        if w > 0 then rectfill(e.x + 1, e.y + 1, e.x + w, e.y + e.h - 2, 5) end
      elseif e.kind == 3 then
        text(e.text .. tostring(e.value), e.x, e.y, 5)
      end
    end
  end

  if msg then
    rectfill(4, VIEW_H - 32, VIEW_W - 5, VIEW_H - 5, 2)
    rect(4, VIEW_H - 32, VIEW_W - 5, VIEW_H - 5, 4)
    text(msg, 9, VIEW_H - 27, 5)
  end
end
