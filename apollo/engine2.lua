-- The Moonboy engine that Apollo writes into every cart.
--
-- It is a plain readable Lua file on purpose. The console's promise is that you can open what the editor
-- made and change it, so nothing here is a black box: everything the editor knows lives in data.lua, and
-- everything that runs lives here.
--
-- The one hard rule is memory. The console gives a cart 192 KB of Lua heap (128 KB if it asked for 3D),
-- and a table per map cell is sixteen thousand tables, which does not fit. So the ground layer goes into
-- the console's own map once and is drawn with a single map() call, which is C; the other layers are flat
-- sparse lists, not grids. An earlier engine learned that the hard way.

local D = include("data")

local TILE = 8

-- how a tile behaves, in the editor's own order
local T_FLOOR, T_SOLID, T_WATER, T_DEEP, T_HURT, T_HEAL, T_SLOW, T_COVER, T_LEDGE, T_DOOR =
      0, 1, 2, 3, 4, 5, 6, 7, 8, 9

local SW, SH = SCREEN_W, SCREEN_H

local map_i = 1
local cam = { x = 0, y = 0 }
local player = { x = 0, y = 0, dx = 0, dy = 1, face = 2, moving = false,
                 vx = 0, vy = 0, frame = 0, t = 0 }
local meters, vars, fired = {}, {}, {}
local over = {}            -- the layers drawn above the player, flattened
local msg, msg_t = nil, 0

-- ---- unpacking ---------------------------------------------------------------------------------------
-- Ground arrives as two byte strings, one tile and one palette per cell. They go straight into the
-- console's map and are dropped, so the grid never exists as Lua values.
-- Every cell is written, empty ones included, so changing map leaves nothing of the last one behind.
-- (There is no mapclear on the console.)
local function load_ground(m)
  local t, p, w, h = m.g, m.gp, m.w, m.h
  local i = 1
  for y = 0, h - 1 do
    for x = 0, w - 1 do
      local v = t:byte(i) or 0
      mset(x, y, v > 0 and v - 1 or 0, p:byte(i) or 0)
      i = i + 1
    end
  end
end

-- Sparse layers are flat lists of x, y, tile, palette. No table per cell.
local function each_sparse(list, fn)
  if not list then return end
  for i = 1, #list, 4 do fn(list[i], list[i + 1], list[i + 2], list[i + 3]) end
end

local function cur() return D.maps[map_i] end

local function kind_at(tx, ty)
  local m = cur()
  if tx < 0 or ty < 0 or tx >= m.w or ty >= m.h then return T_SOLID end
  local v = mget(tx, ty)
  if v == 0 then return T_FLOOR end
  local f = D.tileflags[v + 1]
  return f and f[1] or T_FLOOR
end

local function flag_value(tx, ty)
  local v = mget(tx, ty)
  local f = D.tileflags[v + 1]
  return f and f[2] or 0
end

-- ---- meters ------------------------------------------------------------------------------------------
local function meter_setup()
  for i, m in ipairs(D.meters) do
    meters[i] = { v = m.start, max = m.max, t = 0, hurt_t = 0 }
  end
end

local function meter_add(i, n)
  local s = meters[i]
  if not s then return end
  s.v = s.v + n
  if s.v < 0 then s.v = 0 end
  if s.v > s.max then s.v = s.max end
end

local function meters_tick()
  for i, m in ipairs(D.meters) do
    local s = meters[i]
    s.t = s.t + 1
    local drain = m.drain
    if player.running and m.drain_run > 0 then drain = drain + m.drain_run end
    -- per minute, applied once a second so the numbers in the editor mean what they say
    if s.t % 60 == 0 then
      if drain > 0 then meter_add(i, -drain / 60) end
      if m.regen > 0 and s.v < s.max then meter_add(i, m.regen / 60) end
      if s.v <= 0 then
        if m.empty == 1 then player.dead = true
        elseif m.empty == 2 then meter_add(1, -m.empty_dps)
        elseif m.empty == 4 and m.empty_meter > 0 then meter_add(m.empty_meter, -1) end
      end
    end
  end
end

-- ---- the player --------------------------------------------------------------------------------------
local function solid_px(px, py)
  local k = kind_at(px // TILE, py // TILE)
  return k == T_SOLID or k == T_DEEP
end

local function free_box(px, py, w, h)
  return not (solid_px(px, py) or solid_px(px + w - 1, py)
           or solid_px(px, py + h - 1) or solid_px(px + w - 1, py + h - 1))
end

local function update_player()
  local g = D.game
  local ax, ay = 0, 0
  if btn(LEFT) then ax = -1 elseif btn(RIGHT) then ax = 1 end
  if btn(UP) then ay = -1 elseif btn(DOWN) then ay = 1 end
  if g.diagonals == 0 and ax ~= 0 and ay ~= 0 then ay = 0 end

  player.running = btn(B) and g.run > g.walk
  local sp = player.running and g.run or g.walk
  if ax ~= 0 and ay ~= 0 then sp = sp * 0.7071 end      -- no free speed on the diagonal

  local k = kind_at(player.x // TILE, player.y // TILE)
  if k == T_WATER or k == T_SLOW then sp = sp * 0.5 end

  player.moving = (ax ~= 0 or ay ~= 0)
  if player.moving then player.dx, player.dy = ax, ay end
  if ay < 0 then player.face = 0 elseif ax > 0 then player.face = 1
  elseif ay > 0 then player.face = 2 elseif ax < 0 then player.face = 3 end

  local nx = player.x + ax * sp
  local ny = player.y + ay * sp
  local w, h = D.psize, D.psize
  if free_box(nx // 1, player.y // 1, w, h) then player.x = nx end
  if free_box(player.x // 1, ny // 1, w, h) then player.y = ny end

  -- the floor can hurt or heal
  if k == T_HURT then meter_add(1, -flag_value(player.x // TILE, player.y // TILE) / 60) end
  if k == T_HEAL then meter_add(1,  flag_value(player.x // TILE, player.y // TILE) / 60) end

  player.t = player.t + 1
  if player.moving then player.frame = (player.t // 8) % 4 else player.frame = 0 end
end

-- ---- triggers ----------------------------------------------------------------------------------------
local function do_action(a)
  local w = a[1]
  if w == 1 then msg, msg_t = a.text, 180
  elseif w == 4 then meter_add(a.meter, a.amount)
  elseif w == 7 then vars[a.var] = a.val
  elseif w == 8 then vars[a.var] = (vars[a.var] or 0) + a.val
  elseif w == 9 then sfx(a.sound)
  elseif w == 10 then music(a.music)
  elseif w == 11 then music(-1)
  elseif w == 16 then
    map_i = a.map + 1
    if not D.maps[map_i] then map_i = 1 end
    player.x, player.y = a.tx * TILE, a.ty * TILE
    load_map()
  elseif w == 19 then player.locked = true
  elseif w == 20 then player.locked = false
  end
end

local function run_trigger(t)
  for _, id in ipairs(t.acts) do
    local a = D.actions[id + 1]
    if a then do_action(a) end
  end
end

local function update_triggers()
  local px, py = player.x // TILE, player.y // TILE
  for i, t in ipairs(D.triggers) do
    if t.map == map_i - 1 then
      local inside = px >= t.x and px < t.x + t.w and py >= t.y and py < t.y + t.h
      if t.when == 0 and inside and not fired[i] then
        fired[i] = (t.repeats == 0 or t.repeats == 1)   -- "once" styles latch; "every time" does not
        run_trigger(t)
      elseif not inside and t.repeats >= 2 then
        fired[i] = false
      end
    end
  end
end

-- ---- the world ---------------------------------------------------------------------------------------
-- Who is standing on this map.
--
-- The record in the editor says what a thing IS; the placement says where this one is and how this
-- one behaves. So one enemy record can be a sleeper in a doorway and a patroller on a rooftop without
-- being two records. Each placed actor is a small table of its own: there are tens of them, not
-- sixteen thousand, so unlike map cells they can afford to be tables.
local actors = {}

local function spawn_actors(m)
  actors = {}
  for i = 1, #(m.who or {}) do
    local w = m.who[i]
    actors[#actors + 1] = {
      w = w,
      x = w.x * TILE, y = w.y * TILE,          -- where it is now, in pixels
      hx = w.x * TILE, hy = w.y * TILE,        -- home, so patrol and wander know where to come back to
      face = w.face or 0, frame = 0, t = 0,
      dir = 1, awake = (w.act ~= 5),           -- 5 is asleep
    }
  end
end

-- One step of whatever this actor was told to do. Deliberately plain: the point of placement is that
-- a level is arranged, not that every enemy has an AI.
local function update_actors()
  for i = 1, #actors do
    local a, w = actors[i], actors[i].w
    a.t = a.t + 1
    local sp, rng = 0.35, (w.rng or 4) * TILE
    if w.act == 1 then                          -- patrol left and right
      a.x = a.x + sp * a.dir
      if a.x > a.hx + rng then a.x, a.dir = a.hx + rng, -1
      elseif a.x < a.hx - rng then a.x, a.dir = a.hx - rng, 1 end
      a.face = a.dir > 0 and 2 or 1
    elseif w.act == 2 then                      -- patrol up and down
      a.y = a.y + sp * a.dir
      if a.y > a.hy + rng then a.y, a.dir = a.hy + rng, -1
      elseif a.y < a.hy - rng then a.y, a.dir = a.hy - rng, 1 end
      a.face = a.dir > 0 and 0 or 3
    elseif w.act == 3 then                      -- wander, never leaving its range
      if a.t % 40 == 0 then a.dir = math.floor(rnd(4)) end
      local dx = (a.dir == 2 and sp or a.dir == 1 and -sp or 0)
      local dy = (a.dir == 0 and sp or a.dir == 3 and -sp or 0)
      if math.abs((a.x + dx) - a.hx) < rng then a.x = a.x + dx end
      if math.abs((a.y + dy) - a.hy) < rng then a.y = a.y + dy end
      if dx ~= 0 or dy ~= 0 then a.face = a.dir end
    elseif w.act == 4 and a.awake then          -- chase, once the player is close enough
      local dx, dy = player.x - a.x, player.y - a.y
      if dx * dx + dy * dy < rng * rng then
        local d = math.sqrt(dx * dx + dy * dy)
        if d > 1 then
          a.x = a.x + sp * dx / d; a.y = a.y + sp * dy / d
          a.face = math.abs(dx) > math.abs(dy) and (dx > 0 and 2 or 1) or (dy > 0 and 0 or 3)
        end
      end
    end
    if w.act ~= 0 and w.act ~= 5 then a.frame = (a.t // 8) % 4 end
  end
end

local function draw_actors()
  for i = 1, #actors do
    local a, w = actors[i], actors[i].w
    if w.spr and w.spr > 0 then
      spr(w.spr + a.face * 4 + a.frame, a.x // 1, a.y // 1, 1, 1, false, false, w.pal or 0)
    end
  end
end

function load_map()
  local m = cur()
  load_ground(m)
  over = {}
  for li = 1, 2 do
    local l = m.over[li]
    if l then for i = 1, #l do over[#over + 1] = l[i] end end
  end
  spawn_actors(m)
  fired = {}
end

function _init()
  meter_setup()
  map_i = (D.game.start_map or 0) + 1
  if not D.maps[map_i] then map_i = 1 end
  load_map()
  player.x, player.y = (D.game.start_x or 2) * TILE, (D.game.start_y or 2) * TILE
  if D.game.music_on == 1 then music(0) end
end

function _update()
  if not player.locked and not player.dead then update_player() end
  update_actors()
  meters_tick()
  update_triggers()
  if msg_t > 0 then
    msg_t = msg_t - 1
    if btnp(A) then msg_t = 0 end
  end

  local g = D.game
  local m = cur()
  if g.camera == 0 then                      -- one screen at a time
    cam.x = (player.x // SW) * SW
    cam.y = (player.y // SH) * SH
  else
    cam.x = player.x - SW / 2
    cam.y = player.y - SH / 2
  end
  local maxx, maxy = m.w * TILE - SW, m.h * TILE - SH
  if cam.x < 0 then cam.x = 0 end
  if cam.y < 0 then cam.y = 0 end
  if maxx > 0 and cam.x > maxx then cam.x = maxx end
  if maxy > 0 and cam.y > maxy then cam.y = maxy end
  camera(cam.x // 1, cam.y // 1)
end

local function draw_sparse(list)
  local x0, y0, x1, y1 = cam.x - 8, cam.y - 8, cam.x + SW + 8, cam.y + SH + 8
  for i = 1, #list, 4 do
    local px, py = list[i] * TILE, list[i + 1] * TILE
    if px >= x0 and px <= x1 and py >= y0 and py <= y1 then
      spr(list[i + 2], px, py, 1, 1, false, false, list[i + 3])
    end
  end
end

function _draw()
  palette(D.ui_pal)
  cls(1)
  map(0, 0, 0, 0, cur().w, cur().h)
  draw_sparse(cur().detail or {})

  draw_actors()

  -- the player
  local base = D.player_spr + player.face * 4
  spr(base + player.frame, player.x // 1, player.y // 1, D.psize // 8, D.psize // 8, false, false, D.player_pal)

  draw_sparse(over)

  -- the HUD, which is drawn without the camera
  camera(0, 0)
  for i, m in ipairs(D.meters) do
    if m.hud == 1 then
      local s = meters[i]
      local bx, by = 3, 3 + (i - 1) * 8
      if m.slot == 1 then bx = SW - 43 end
      if m.slot >= 2 then by = SH - 10 - (i - 1) * 8 end
      local w = (40 * (s.v / m.max)) // 1
      palette(m.pal)
      rect(bx, by, bx + 40, by + 5, 2)
      if w > 0 then rectfill(bx + 1, by + 1, bx + w, by + 4, m.shade) end
    end
  end
  if msg_t > 0 and msg then
    local h = 30
    palette(D.ui_pal)
    rectfill(2, SH - h - 2, SW - 3, SH - 3, 1)
    rect(2, SH - h - 2, SW - 3, SH - 3, 4)
    text(msg, 6, SH - h + 2, 5)
  end
  palette(D.ui_pal)
  camera(cam.x // 1, cam.y // 1)
end
