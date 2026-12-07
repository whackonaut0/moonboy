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

-- Defined further down with the rest of the combat, but used here: Lua only sees locals declared
-- above the line that mentions them.
local player_attack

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

  -- knockback from being hit carries you whatever you are holding down
  if player.kx ~= 0 or player.ky ~= 0 then
    if free_box((player.x + player.kx) // 1, player.y // 1, w, h) then player.x = player.x + player.kx end
    if free_box(player.x // 1, (player.y + player.ky) // 1, w, h) then player.y = player.y + player.ky end
    player.kx, player.ky = player.kx * 0.75, player.ky * 0.75
    if math.abs(player.kx) < 0.1 then player.kx = 0 end
    if math.abs(player.ky) < 0.1 then player.ky = 0 end
  end

  if player.inv_t > 0 then player.inv_t = player.inv_t - 1 end
  if player.atk_t > 0 then player.atk_t = player.atk_t - 1 end
  if player.swing > 0 then player.swing = player.swing - 1 end
  if btnp(A) and player.atk_t <= 0 then player_attack() end
  -- X uses what is in the chosen quick slot, Y moves along the quick slots
  if btnp(X) then inv_use(player.slot or 1) end
  if btnp(Y) then
    local n = D.game.hotbar or 0
    if n > 0 then player.slot = ((player.slot or 1) % n) + 1 end
  end

  player.t = player.t + 1
  if player.moving then player.frame = (player.t // 8) % 4 else player.frame = 0 end
end

-- ---- triggers ----------------------------------------------------------------------------------------
local function do_action(a)
  local w = a[1]
  if w == 1 then msg, msg_t = a.text, 180
  elseif w == 2 then inv_add(a.item, a.count or 1)
  elseif w == 3 then inv_remove(a.item, a.count or 1)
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
local drops  = {}       -- what dead things left behind, waiting to be picked up
local inv    = {}       -- what the player is carrying: { item = which record, n = how many }
local picked            -- the last thing picked up, so the HUD can name it for a moment

-- Which record a placed actor came from. Kind 0 is an enemy, 1 an NPC, 2 a mount; the editor keeps
-- them in three tables and the cart carries all three.
local KIND_TABLE = { [0] = "enemies", [1] = "npcs", [2] = "mounts" }
local function arec(a)
  local t = D[KIND_TABLE[a.w.k] or "enemies"]
  return t and t[a.w.id + 1]
end

local function spawn_actors(m)
  actors = {}
  for i = 1, #(m.who or {}) do
    local w = m.who[i]
    local a = {
      w = w,
      x = w.x * TILE, y = w.y * TILE,
      hx = w.x * TILE, hy = w.y * TILE,
      face = w.face or 0, frame = 0, t = 0,
      dir = 1, awake = (w.act ~= 5),
      kx = 0, ky = 0,                        -- knockback still to be worked off
      hurt_t = 0, swing = 0, cool = 0,
      dead = false, death_t = 0, gone = false,
    }
    local e = arec(a)
    a.hp = e and e.hp or 1                   -- health comes off the record, so editing it means something
    actors[#actors + 1] = a
  end
end

-- ---- what you are carrying ------------------------------------------------------------------------
--
-- The editor has an ITEMS tab with a kind, a stack size, a weight, a trade value and what using it
-- does. Until now an item was a row in a table that nothing read: there was no way to hold one, pick
-- one up, or use one. Inventory is a flat list of { item = which record, n = how many }, held to the
-- slot count in the game settings, stacking as far as each item says it stacks.

local function inv_weight()
  local w = 0
  for i = 1, #inv do
    local it = D.items[inv[i].item + 1]
    w = w + (it and (it.weight or 0) or 0) * inv[i].n
  end
  return w
end

-- Returns how many actually went in, which is not always how many you offered: slots run out and so
-- does what you can carry.
local function inv_add(id, n)
  local g, it = D.game, D.items and D.items[id + 1]
  if not it or n <= 0 then return 0 end
  if (g.slots or 0) <= 0 then return 0 end                 -- the inventory is switched off
  local stack = it.stack or 1
  if stack < 1 then stack = 1 end
  local put = 0
  while n > 0 do
    -- What you can carry is checked per item, not per slot: one pass can fill a whole stack, and a
    -- stack of bricks is heavy even when it is tidy.
    if (g.weight_on or 0) ~= 0 and (it.weight or 0) > 0 then
      local spare = (g.weight_max or 999) - inv_weight()
      local fits = math.floor(spare / it.weight)
      if fits <= 0 then break end
      if fits < n then n = fits end
    end
    local slot
    for i = 1, #inv do
      if inv[i].item == id and inv[i].n < stack then slot = i break end
    end
    if not slot then
      if #inv >= g.slots then break end
      inv[#inv + 1] = { item = id, n = 0 }
      slot = #inv
    end
    local room = stack - inv[slot].n
    local take = n < room and n or room
    inv[slot].n = inv[slot].n + take
    n = n - take
    put = put + take
  end
  return put
end

local function inv_count(id)
  local c = 0
  for i = 1, #inv do if inv[i].item == id then c = c + inv[i].n end end
  return c
end

local function inv_remove(id, n)
  local took = 0
  for i = #inv, 1, -1 do
    if inv[i].item == id and n > took then
      local take = inv[i].n < (n - took) and inv[i].n or (n - took)
      inv[i].n = inv[i].n - take
      took = took + take
      if inv[i].n <= 0 then table.remove(inv, i) end
    end
  end
  return took
end

-- Using one. What it does comes off the record, so an item that heals 3 heals 3 because somebody
-- typed 3, not because the engine has a notion of bandages.
local function inv_use(slot)
  local e = inv[slot]
  if not e then return false end
  local it = D.items[e.item + 1]
  if not it or (it.use or 0) == 0 then return false end
  local amt = it.amount or 0
  if it.use == 1 then                                       -- heals
    player.hp = player.hp + amt
    if player.hp > player.max_hp then player.hp = player.max_hp end
  elseif it.use == 2 then                                   -- cures a status
    player.status = nil
  elseif it.use == 3 then                                   -- restores stamina: the second meter, by convention
    meter_add(2, amt)
  elseif it.use == 4 then                                   -- buffs for a while
    player.buff, player.buff_t = it.amount, it.duration or 300
  elseif it.use == 5 then                                   -- unlocks something
    player.key_used = e.item
  end
  if (it.consumed or 0) ~= 0 then inv_remove(e.item, 1) end
  return true
end

-- Something lying on the ground, waiting to be walked over.
local function update_drops()
  for i = #drops, 1, -1 do
    local d = drops[i]
    d.t = d.t + 1
    local dx, dy = (player.x + TILE / 2) - (d.x + TILE / 2), (player.y + TILE / 2) - (d.y + TILE / 2)
    if dx * dx + dy * dy < (TILE * 0.8) * (TILE * 0.8) and not player.dead then
      if inv_add(d.item, d.n or 1) > 0 then
        picked = { item = d.item, t = 90 }                  -- so the HUD can say what you just got
        table.remove(drops, i)
      end
    end
  end
end

local function draw_drops()
  for i = 1, #drops do
    local d = drops[i]
    local it = D.items and D.items[d.item + 1]
    if it and (it.sprite or 0) > 0 then
      -- a gentle bob, so a thing on the floor reads as a thing to pick up rather than scenery
      local bob = ((d.t // 10) % 2 == 0) and 0 or 1
      spr(it.sprite, d.x // 1, (d.y - bob) // 1, 1, 1, false, false, it.pal or 0)
    end
  end
end

-- ---- combat --------------------------------------------------------------------------------------
--
-- The editor has always let you give an enemy health, armour, reach, damage and a cooldown, and a
-- weapon its own damage, range, rate and knockback. None of it reached the game: the A button
-- dismissed a text box and nothing in the world could hurt anything. Everything below reads those
-- numbers straight off the records, so what you typed in the editor is what the game does.

local function hurt_player(dmg, fromx, fromy)
  if player.inv_t > 0 or player.dead or dmg <= 0 then return end
  player.hp = player.hp - dmg
  player.inv_t = D.game.iframes or 45
  if (D.game.knockback or 0) ~= 0 then
    local dx, dy = player.x - fromx, player.y - fromy
    local d = math.sqrt(dx * dx + dy * dy)
    if d > 0.5 then player.kx, player.ky = dx / d * 2.5, dy / d * 2.5 end
  end
  if player.hp <= 0 then
    player.hp, player.dead, player.dead_t = 0, true, 0
    player.deaths = (player.deaths or 0) + 1
  end
end

local function hit_actor(a, dmg, ux, uy, kb)
  local e = arec(a)
  if not e or a.dead then return end
  local real = dmg - (e.armour or 0)
  if real < 1 then real = 1 end              -- armour softens a hit, it never makes a thing immune
  a.hp = a.hp - real
  a.hurt_t = 12
  a.awake = true                             -- being hit wakes anything, whatever it was told to do
  if kb > 0 then a.kx, a.ky = ux * kb, uy * kb end
  if a.hp <= 0 then
    a.dead, a.death_t = true, 0
    player.xp = (player.xp or 0) + (e.xp or 0)
    if (e.drop or 0) > 0 and rnd(100) < (e.drop_pct or 0) then
      drops[#drops + 1] = { item = e.drop, x = a.x, y = a.y, t = 0 }
    end
  end
end

function player_attack()           -- fills in the local declared above update_player
  local w = D.weapons and D.weapons[player.weapon or 0]
  local reach = (w and w.range or 1.0) * TILE
  local dmg   = (w and w.damage or 1)
  local kb    = (w and w.knockback or 0)
  player.atk_t = (w and w.rate or 18)
  player.swing = 10
  local fx, fy = 0, 0
  if player.face == 0 then fy = -1 elseif player.face == 1 then fx = 1
  elseif player.face == 2 then fy = 1 else fx = -1 end
  for i = 1, #actors do
    local a = actors[i]
    if a.w.k == 0 and not a.dead and not a.gone then
      local dx = (a.x + TILE / 2) - (player.x + TILE / 2)
      local dy = (a.y + TILE / 2) - (player.y + TILE / 2)
      local d = math.sqrt(dx * dx + dy * dy)
      if d <= reach then
        local u = d > 0 and d or 1
        -- in front of you, or close enough that facing should not matter: a thing standing near
        -- enough to bite you is near enough to be hit back, whichever way you are looking
        if d < TILE * 1.25 or (dx * fx + dy * fy) > d * 0.35 then
          hit_actor(a, dmg, dx / u, dy / u, kb)
        end
      end
    end
  end
end

-- One step of whatever this actor was told to do, then whatever it does about the player.
local function update_actors()
  for i = 1, #actors do
    local a, w = actors[i], actors[i].w
    local e = arec(a)
    a.t = a.t + 1
    if a.hurt_t > 0 then a.hurt_t = a.hurt_t - 1 end
    if a.swing > 0 then a.swing = a.swing - 1 end

    -- knockback runs down whatever else is happening, including being dead
    if a.kx ~= 0 or a.ky ~= 0 then
      if free_box((a.x + a.kx) // 1, a.y // 1, TILE, TILE) then a.x = a.x + a.kx end
      if free_box(a.x // 1, (a.y + a.ky) // 1, TILE, TILE) then a.y = a.y + a.ky end
      a.kx, a.ky = a.kx * 0.75, a.ky * 0.75
      if math.abs(a.kx) < 0.1 then a.kx = 0 end
      if math.abs(a.ky) < 0.1 then a.ky = 0 end
    end

    if a.dead then
      a.death_t = a.death_t + 1
      local anim = (e and e.n_death or 1) * (e and e.spd_death or 6)
      local mode = e and e.corpse_mode or 0
      if a.death_t > anim then
        if mode == 0 then a.gone = true
        elseif mode == 1 and a.death_t > anim + (e.corpse_secs or 10) * 60 then a.gone = true
        elseif mode == 3 and a.death_t > anim + 120 then a.gone = true end
      end
      goto continue
    end

    do
      local sp = (e and e.speed or 0.4) * TILE / 8
      local rng = (w.rng or 4) * TILE

      -- has it noticed you? Sight 0 or "never" leaves it asleep until something wakes it.
      if e and (e.spot or 0) ~= 0 and (e.sight or 0) > 0 then
        local dx, dy = player.x - a.x, player.y - a.y
        local d2 = dx * dx + dy * dy
        local see = (e.sight * TILE)
        if d2 < see * see then a.awake, a.lost = true, 0
        elseif a.awake then
          a.lost = (a.lost or 0) + 1
          if a.lost > (e.lose or 180) then a.awake = false end
        end
      end

      local chasing = a.awake and e and (e.chase_speed or 0) > 0 and w.act ~= 0
      if chasing or w.act == 4 then
        if a.awake and not player.dead then
          local dx, dy = player.x - a.x, player.y - a.y
          local d = math.sqrt(dx * dx + dy * dy)
          local cs = (e and e.chase_speed or 0.8) * TILE / 8
          if d > (e and e.reach or 1) * TILE * 0.8 then
            local nx, ny = a.x + cs * dx / d, a.y + cs * dy / d
            if free_box(nx // 1, a.y // 1, TILE, TILE) then a.x = nx end
            if free_box(a.x // 1, ny // 1, TILE, TILE) then a.y = ny end
          end
          a.face = math.abs(dx) > math.abs(dy) and (dx > 0 and 1 or 3) or (dy > 0 and 2 or 0)
        end
      elseif w.act == 1 then
        a.x = a.x + sp * a.dir
        if a.x > a.hx + rng then a.x, a.dir = a.hx + rng, -1
        elseif a.x < a.hx - rng then a.x, a.dir = a.hx - rng, 1 end
        a.face = a.dir > 0 and 1 or 3
      elseif w.act == 2 then
        a.y = a.y + sp * a.dir
        if a.y > a.hy + rng then a.y, a.dir = a.hy + rng, -1
        elseif a.y < a.hy - rng then a.y, a.dir = a.hy - rng, 1 end
        a.face = a.dir > 0 and 2 or 0
      elseif w.act == 3 then
        if a.t % 40 == 0 then a.dir = math.floor(rnd(4)) end
        local dx = (a.dir == 2 and sp or a.dir == 1 and -sp or 0)
        local dy = (a.dir == 0 and sp or a.dir == 3 and -sp or 0)
        if math.abs((a.x + dx) - a.hx) < rng and free_box((a.x + dx) // 1, a.y // 1, TILE, TILE) then a.x = a.x + dx end
        if math.abs((a.y + dy) - a.hy) < rng and free_box(a.x // 1, (a.y + dy) // 1, TILE, TILE) then a.y = a.y + dy end
        if dx ~= 0 then a.face = dx > 0 and 1 or 3 elseif dy ~= 0 then a.face = dy > 0 and 2 or 0 end
      end

      -- hitting you, if it is the sort of thing that does
      if e and (e.damage or 0) > 0 and a.awake and not player.dead then
        a.cool = a.cool - 1
        local dx, dy = player.x - a.x, player.y - a.y
        local d = math.sqrt(dx * dx + dy * dy)
        if d <= (e.reach or 1) * TILE and a.cool <= 0 then
          a.cool = e.cooldown or 60
          a.swing = 12
          hurt_player(e.damage, a.x, a.y)
        end
      end

      if w.act ~= 0 and w.act ~= 5 then a.frame = (a.t // 8) % 4 end
    end
    ::continue::
  end
end

-- Which frames to draw it with: dying, lying there, swinging, flinching, or walking about.
local function actor_frames(a)
  local e = arec(a)
  if not e then return a.w.spr, 0, 1 end
  if a.dead then
    local n = e.n_death or 1
    local f = a.death_t // (e.spd_death or 6)
    if f >= n then
      local corpse = (e.spr_corpse or 0) ~= 0 and e.spr_corpse or e.spr_death
      return corpse or a.w.spr, 0, 0            -- a corpse does not face anywhere
    end
    return e.spr_death or a.w.spr, f, 0
  end
  if a.swing > 0 and (e.spr_attack or 0) ~= 0 then
    return e.spr_attack, ((12 - a.swing) // (e.spd_attack or 6)) % (e.n_attack or 1), 1
  end
  if a.hurt_t > 0 and (e.spr_hurt or 0) ~= 0 then return e.spr_hurt, 0, 1 end
  if (e.spr_move or 0) ~= 0 then
    return e.spr_move, (a.t // (e.spd_move or 8)) % (e.n_move or 1), 1
  end
  return a.w.spr, 0, 1
end

local function draw_actors()
  for i = 1, #actors do
    local a = actors[i]
    if not a.gone then
      local base, f, faced = actor_frames(a)
      if base and base > 0 then
        local idx = base + (faced == 1 and a.face * 4 or 0) + f
        -- a flinching enemy blinks, so a hit reads even when there is no hurt frame drawn for it
        if a.hurt_t == 0 or (a.hurt_t // 2) % 2 == 0 then
          spr(idx, a.x // 1, a.y // 1, 1, 1, false, false, a.w.pal or 0)
        end
      end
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
  player.max_hp = D.game.max_hp or 6
  player.hp     = player.max_hp
  player.inv_t, player.atk_t, player.swing = 0, 0, 0
  player.kx, player.ky, player.xp = 0, 0, 0
  player.dead, player.dead_t, player.deaths = false, 0, 0
  player.weapon = (D.weapons and #D.weapons > 0) and 1 or 0    -- the first weapon, until you can choose
  player.sx, player.sy = player.x, player.y                   -- where this map started, for respawning
  if D.game.music_on == 1 then music(0) end
end

-- What happens when you die. The editor has always offered four answers and the game had none of
-- them: you simply stopped moving for ever.
local function update_death()
  player.dead_t = player.dead_t + 1
  if player.dead_t < 90 then return end          -- a moment and a half to see that it happened
  local g = D.game
  if (g.respawn or 0) == 3 then return end       -- game over: the title screen is not ours to show yet
  if (g.permadeath or 0) ~= 0 then return end
  if (g.respawn or 0) == 0 then
    player.x, player.y = (g.start_x or 2) * TILE, (g.start_y or 2) * TILE
  elseif (g.respawn or 0) == 1 then
    player.x, player.y = player.sx, player.sy    -- the last door, which is where this map began
  end                                            -- 2 is where you fell, so nothing moves
  if (g.drop_on_death or 0) ~= 0 then
    -- everything out of your pockets, where you fell, which is the whole point of the setting
    for i = 1, #inv do
      drops[#drops + 1] = { item = inv[i].item, n = inv[i].n, x = player.x, y = player.y, t = 0 }
    end
    inv = {}
  end
  player.hp = player.max_hp
  player.dead, player.dead_t = false, 0
  player.inv_t = 90                              -- a breath of safety, or you die in the same jaws
  player.kx, player.ky = 0, 0
  if (g.respawn or 0) ~= 2 then load_map() end   -- back at the start means the map is fresh again
end

function _update()
  if not player.locked and not player.dead then update_player() end
  if player.dead then update_death() end
  update_actors()
  update_drops()
  if picked and picked.t > 0 then picked.t = picked.t - 1 end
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

-- Health, drawn the way the game settings asked for it: a row of hearts, or a number.
local function draw_hud_health()
  local g = D.game
  local max = player.max_hp or 0
  if max <= 0 then return end
  if (g.hearts or 0) ~= 0 then
    -- half a heart per point, so an odd number of hearts is possible without half-sprites
    local full = player.hp // 2
    local half = player.hp % 2
    for i = 0, (max + 1) // 2 - 1 do
      local x = 4 + i * 9
      local lit = (i < full) and 5 or (i == full and half == 1 and 3 or 1)
      rectfill(x, 4, x + 6, 10, lit)
    end
  else
    text(player.hp .. "/" .. max, 4, 4, 5)
  end
  if player.dead then
    text("YOU DIED", SW // 2 - 32, SH // 2 - 4, 5)
  end
end

function _draw()
  palette(D.ui_pal)
  cls(1)
  map(0, 0, 0, 0, cur().w, cur().h)
  draw_sparse(cur().detail or {})

  draw_drops()
  draw_actors()

  -- the player, blinking while he cannot be hurt, so the safe moment after a hit is visible
  if not player.dead and (player.inv_t == 0 or (player.inv_t // 3) % 2 == 0) then
    local base = D.player_spr + player.face * 4
    spr(base + player.frame, player.x // 1, player.y // 1, D.psize // 8, D.psize // 8, false, false, D.player_pal)
  end

  draw_sparse(over)

  -- the HUD, which is drawn without the camera
  camera(0, 0)
  draw_hud_health()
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
