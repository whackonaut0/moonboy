-- The Moonboy engine that Moonside Editor writes into every cart.
--
-- It is a plain readable Lua file on purpose. The console's promise is that you can open what the editor
-- made and change it, so nothing here is a black box: everything the editor knows lives in data.lua, and
-- everything that runs lives here.
--
-- The one hard rule is memory. The console gives a cart 192 KB of Lua heap, and a table per map
-- cell is sixteen thousand tables, which does not fit. So the ground layer goes into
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
                 vx = 0, vy = 0, frame = 0, t = 0,
                 on_ground = false, coyote_t = 0, air_jumps = 0, jump_v = 0 }
local meters, vars, fired = {}, {}, {}
local on_kill                      -- filled in with the quest bookkeeping, which is defined later
local fired_ever = {}              -- the "once ever" triggers, which a new map does not forget
local over = ""            -- the layers drawn above the player, packed four bytes a decoration
local say                                -- the dialogue box, while one is open
local fx = {}                            -- effects playing right now
local acts_q = {}                        -- actions still to run

-- The odds and ends of state, in one table rather than twenty-two locals: the main chunk is allowed
-- two hundred of them and the engine reached the limit.
local U = { shake_t = 0, shake_amp = 0, light_t = 0, light_amt = 0, wipe_mode = 0, wipe_t = 0,
            noise_now = 0, noise_t = 0, craft_open = false, craft_sel = 1, game_over = false,
            acts_wait = 0, msg_t = 0, known = {}, plants = {}, standing = {}, quest_t = {},
            log_open = false, bind_sel = 1,
            trig_prev = {}, trig_var = {}, deaths = {} }
local waiting = {}                       -- triggers counting down their "Wait first"
local talk_q = {}                        -- the boxes of a conversation still to be said
local ask                                -- the question on screen, if the box is asking one
local cam_at, cam_hold = nil, 0          -- somewhere the camera has been told to look, and for how long
local quests, kills = {}, {}             -- what has been taken on, and what has been killed since
local shop                               -- the trader whose shop is open, if any
local resume_save                        -- filled in with the loader, which is defined much further down
local frame_t = 0

-- ---- unpacking ---------------------------------------------------------------------------------------
-- Ground arrives as two byte strings, one tile and one palette per cell. They go straight into the
-- console's map and are dropped, so the grid never exists as Lua values.
-- Every cell is written, empty ones included, so changing map leaves nothing of the last one behind.
-- (There is no mapclear on the console.)
local function load_ground(m)
  local t, p, w, h = m.g, m.gp, m.w, m.h
  local i, j = 1, 1
  for y = 0, h - 1 do
    for x = 0, w - 1 do
      -- Two bytes of tile, low first: the sheet holds 4096 tiles and a tile number stopped fitting
      -- in one byte. The exporter already writes the console's own tile number, where 0 means an
      -- empty cell. Taking one off it here drew every tile as the one before it, and made whichever
      -- tile was interned first - the top-left corner of the first map - invisible in every cart.
      local lo, hi = t:byte(i), t:byte(i + 1)
      mset(x, y, (lo or 0) + (hi or 0) * 256, p:byte(j) or 0)
      i = i + 2
      j = j + 1
    end
  end
end

-- Sparse layers are flat lists of x, y, tile, palette. No table per cell.
-- A sprite is written as the console tiles it is made of: frame by frame, and inside a frame left to
-- right then top to bottom. An 8 x 8 sprite is one tile a frame and a 16 x 16 is four, which is why
-- this draws the little squares itself rather than asking the console for a 2 x 2 block - four tiles
-- interned one after another are not a square on a sheet sixteen tiles wide, and sharing the empty
-- ones between sprites is what keeps a game inside its 256.
local function draw_sprite(L, frame, x, y, pal)
  if not L then return end
  local n = L.sub or 0; if n < 1 then n = 1 end
  local base = frame * n * n
  if n == 1 then
    local t = L[base + 1]
    if t and t > 0 then spr(t, x, y, 1, 1, false, false, pal or 0) end
    return
  end
  for by = 0, n - 1 do
    for bx = 0, n - 1 do
      local t = L[base + by * n + bx + 1]
      if t and t > 0 then spr(t, x + bx * 8, y + by * 8, 1, 1, false, false, pal or 0) end
    end
  end
end

local function spr_size(L)
  local n = L and (L.sub or 0) or 0
  if n < 1 then n = 1 end
  return n * 8
end

local function each_sparse(list, fn)
  if not list then return end
  for i = 1, #list, 4 do fn(list[i], list[i + 1], list[i + 2], list[i + 3]) end
end

-- The map we are standing on. Maps are loaded one at a time: D.maps holds only each map's size and
-- name, and the map itself comes out of its own file when you walk into it. Holding every map at
-- once is what filled the heap - a 32 x 32 map is about 12 KB of ground, palette and flags - and it
-- is what cartridges always did: you only ever bank in the room you are in.
local curmap
local function cur() return curmap end

local function map_load(i)
  curmap = include("map" .. (i - 1), false)   -- false: do not remember it, so the last one is freed
  return curmap
end

local function kind_at(tx, ty)
  local m = cur()
  if tx < 0 or ty < 0 or tx >= m.w or ty >= m.h then return T_SOLID end
  -- What a cell does to you is recorded for the cell, not for the tile drawn in it: two tiles that
  -- look the same are one tile in the cart, and a wall and a floor can share a blank corner.
  return m.kf and m.kf:byte(ty * m.w + tx + 1) or T_FLOOR
end

local function flag_value(tx, ty)
  local m = cur()
  if not m.kv or tx < 0 or ty < 0 or tx >= m.w or ty >= m.h then return 0 end
  return m.kv[ty * m.w + tx] or 0
end

local actors = {}
local drops  = {}       -- what dead things left behind, waiting to be U.picked up
local inv    = {}       -- what the player is carrying: { item = which record, n = how many }

-- How a faction feels about the player. Standing starts where the record says and moves when a
-- quest pleases them; hostile factions attack on sight whatever their own Notice setting says.
local function fac_mood(id)
  local f = D.factions and D.factions[id + 1]
  if not f then return 2 end                    -- Neutral when there is no faction at all
  local start = f.start                     -- the editor's field is "start"; missing means Neutral
  if start == nil then start = 2 end
  return start + ((U.standing[id] or 0) // 25)
end

-- Which record a placed actor came from. Kind 0 is an enemy, 1 an NPC, 2 a mount; the editor keeps
-- them in three tables and the cart carries all three.
local KIND_TABLE = { [0] = "enemies", [1] = "npcs", [2] = "mounts" }
local function arec(a)
  local t = D[KIND_TABLE[a.w.k] or "enemies"]
  return t and t[a.w.id + 1]
end

-- ---- statuses and effects -----------------------------------------------------------------------------
-- A status is held by whoever it was put on. The player and every actor keep the same shaped list, so
-- poison written once works on both. Percentages read as "100 means unchanged", and a field left blank
-- means unchanged too, which is why every one of them is compared against zero first.
local function st_rec(id) return D.statuses and D.statuses[id + 1] end

local function st_find(h, id)
  for i = 1, #(h.st or {}) do if h.st[i].id == id then return i end end
end

local fx_spawn                           -- filled in below; a status can show an effect when it lands

local function st_add(h, id, n)
  local r = st_rec(id)
  if not r then return end
  h.st = h.st or {}
  local i = st_find(h, id)
  if i then
    local most = (r.stacks or 0) ~= 0 and (r.max_stacks or 0) or 1
    if most < 1 then most = 1 end
    local s = h.st[i]
    s.n = s.n + (n or 1)
    if s.n > most then s.n = most end
    s.t = 0                              -- landing it again starts the clock over
    return
  end
  h.st[#h.st + 1] = { id = id, n = n or 1, t = 0 }
  if r.snd_start then sfx(r.snd_start) end
  if r.effect and fx_spawn then fx_spawn(r.effect, h.x, h.y) end
end

local function st_clear(h, id)
  local i = st_find(h, id)
  if not i then return end
  local r = st_rec(h.st[i].id)
  table.remove(h.st, i)
  if r and r.snd_end then sfx(r.snd_end) end
end

local function st_mul(h, key)
  local m = 1
  for i = 1, #(h.st or {}) do
    local r = st_rec(h.st[i].id)
    local p = r and (r[key] or 0) or 0
    if p ~= 0 then m = m * (p / 100) ^ h.st[i].n end
  end
  return m
end

local function st_flashing(h)
  for i = 1, #(h.st or {}) do
    local r = st_rec(h.st[i].id)
    if r and (r.flashes or 0) ~= 0 then return true end
  end
  return false
end

-- Damage and healing over time, the clock, and what the status leaves behind when it runs out. `hurt`
-- is passed in because the player and an actor take damage by different routes; `turn` is how a thing
-- becomes something else, which is the whole point of an infection.
local function st_tick(h, hurt, turn)
  local list = h.st
  if not list or #list == 0 then return end
  for i = #list, 1, -1 do
    local s = list[i]
    local r = st_rec(s.id)
    if not r then
      table.remove(list, i)
    else
      s.t = s.t + 1
      if s.t % 60 == 0 then
        if (r.dps or 0) > 0 then hurt(h,  (r.dps or 0) * s.n) end
        if (r.hps or 0) > 0 then hurt(h, -(r.hps or 0) * s.n) end
      end
      local secs = r.seconds or 0
      if secs > 0 and s.t >= secs * 60 then
        table.remove(list, i)
        if r.snd_end then sfx(r.snd_end) end
        local e = r.on_end or 0
        if e == 1 then hurt(h, 99999)
        elseif e == 2 and r.becomes and turn then turn(h, r.becomes) end
      end
    end
  end
end

-- An effect is a sprite that plays once and goes away. It can also shout: a sound, a shake, damage to
-- everything near it, and a status left on whatever it caught.
function fx_spawn(id, x, y)
  local r = D.effects and D.effects[id + 1]
  if not r then return end
  fx[#fx + 1] = { id = id, x = x, y = y, t = 0, hit = false }
  if r.sound then sfx(r.sound) end
  if (r.shake or 0) > 0 then U.shake_amp, U.shake_t = r.shake, 20 end
  if (r.light or 0) > 0 then U.light_t, U.light_amt = 20, r.light end
end

-- ---- meters ------------------------------------------------------------------------------------------
-- Hunger, fatigue, thirst, stamina: the texture of a survival game. Twelve of these twenty-five
-- fields used to do nothing, so a meter could drain and sit at zero and the game would not notice.
-- Day and night. The settings have offered a day length since the first version and nothing ever
-- got dark, so "extra drain at night" had no night to be extra in.
local function night_now()
  local len = (D.game.day_len or 0)
  if (D.game.daynight or 0) == 0 or len <= 0 then return false end
  local half = len * 60 * 60 / 2            -- the field is minutes; half of it is night
  return (frame_t % (half * 2)) >= half
end

local function meter_max(m) local v = m.maximum or 0 return v > 0 and v or 1 end

local function meter_setup()
  for i, m in ipairs(D.meters or {}) do
    meters[i] = { v = m.start or 0, max = meter_max(m), t = 0, rest = 0, low_t = 0, was_full = false }
  end
end

local function meter_add(i, n)
  local s = meters[i]
  if not s then return end
  s.v = s.v + n
  if s.v < 0 then s.v = 0 end
  if s.v > s.max then s.v = s.max end
  if n < 0 then s.rest = 0 end                 -- spending it is not resting
end

-- Is any meter empty and set to stop the player doing this?
local function meter_blocks(what)
  for i, m in ipairs(D.meters or {}) do
    local s = meters[i]
    if s and s.v <= 0 and (m[what] or 0) ~= 0 then return true end
  end
  return false
end

-- Spend from every meter that charges for a swing or a shot.
local function meters_spend_attack()
  for i, m in ipairs(D.meters or {}) do
    if (m.drain_attacking or 0) > 0 then meter_add(i, -m.drain_attacking) end
  end
end

local function meters_tick()
  for i, m in ipairs(D.meters or {}) do
    local s = meters[i]
    if s then
      s.t = s.t + 1
      s.rest = s.rest + 1
      local drain = m.drain_per_min or 0
      if player.running and (m.drain_running or 0) > 0 then drain = drain + m.drain_running end
      if (m.drain_at_night or 0) > 0 and night_now() then drain = drain + m.drain_at_night end

      -- per minute, applied once a second so the numbers in the editor mean what they say
      if s.t % 60 == 0 then
        if drain > 0 then meter_add(i, -drain / 60) end
        -- coming back waits for the rest the author asked for, and only if the refill rule allows it
        local rk = m.refill_kind or 0
        local may_regen = (rk ~= 0 and rk ~= 3)
        if may_regen and (m.regen_per_min or 0) > 0 and s.v < s.max
           and s.rest >= (m.regen_delay or 0) * 60 then
          meter_add(i, m.regen_per_min / 60)
        end

        if s.v <= 0 then
          local e = m.empty_does or 0
          if e == 1 then
            if not player.dead then
              player.hp, player.dead, player.dead_t = 0, true, 0
              player.deaths = (player.deaths or 0) + 1
            end
          elseif e == 2 then
            local edps = (m.empty_dps or 0); if edps < 1 then edps = 1 end
            player.hp = player.hp - edps
            if player.hp <= 0 and not player.dead then
              player.hp, player.dead, player.dead_t = 0, true, 0
              player.deaths = (player.deaths or 0) + 1
            end
          elseif e == 3 then
            if m.empty_status then st_add(player, m.empty_status) end
          elseif e == 4 then
            if m.empty_meter then meter_add(m.empty_meter + 1, -1) end
          end
        end

        local full = s.v >= s.max
        if full and not s.was_full then
          local fd = m.full_does or 0
          if fd == 1 then
            if m.full_status then st_add(player, m.full_status) end
          elseif fd == 2 then
            player.hp = player.hp + 1
            if player.hp > player.max_hp then player.hp = player.max_hp end
            meter_add(i, -1)
          end
        end
        s.was_full = full
      end

      -- the warning, once a second while it is under the line
      local low = (m.low_at or 0)
      if low > 0 and s.v > 0 and s.v <= low then
        s.low_t = s.low_t + 1
        if m.snd_low and s.low_t % 120 == 1 then sfx(m.snd_low) end
      else
        s.low_t = 0
      end
    end
  end
end

-- A variable can be a flag, a number or a timer that counts down, and can be told to survive a save.
-- All three were in the editor and every variable was a plain number that forgot itself.
local function vars_tick()
  for i, v in ipairs(D.vars or {}) do
    if (v.kind or 0) == 2 then
      local n = vars[i] or 0
      if n > 0 and frame_t % 60 == 0 then vars[i] = n - 1 end
    end
  end
end

local function var_set(i, n)
  local v = D.vars and D.vars[i]
  if v then
    if (v.kind or 0) == 1 then n = (n ~= 0) and 1 or 0     -- a flag is 0 or 1
    else
      local lo, hi = v.minimum or 0, v.maximum or 0
      if hi > lo then
        if n < lo then n = lo end
        if n > hi then n = hi end
      end
    end
  end
  vars[i] = n
end

-- ---- being seen and being heard ------------------------------------------------------------------------
-- The Stealth settings turned on "noise, cover tiles and line of sight" and turned on none of them:
-- "Notices the player by" offered Sight, Sound and Smell and every enemy used a plain circle.

-- Something made a sound. Tiles, and how long anything that hears it stays interested.
local function make_noise(tiles)
  if tiles > U.noise_now or U.noise_t <= 0 then U.noise_now, U.noise_t = tiles, 45 end
end

-- Can a straight line be drawn from one point to the other without crossing something solid?
-- Walked in tile steps, which is close enough at this size and costs almost nothing.
local function sees(ax, ay, bx, by)
  local dx, dy = bx - ax, by - ay
  local steps = (math.abs(dx) > math.abs(dy) and math.abs(dx) or math.abs(dy)) // TILE
  if steps < 1 then return true end
  for i = 1, steps do
    local x, y = ax + dx * i / steps, ay + dy * i / steps
    local k = kind_at(x // TILE, y // TILE)
    if k == T_SOLID or k == T_DOOR then return false end
  end
  return true
end

-- Cover hides you from sight, and crouching hides you better.
local function player_hidden()
  if (D.game.stealth or 0) == 0 then return false end
  local k = kind_at(player.x // TILE, player.y // TILE)
  if k ~= T_COVER then return false end
  return true
end

-- How far away this enemy can notice the player right now, and by what.
local function notices(a, e)
  local spot = e.spot or 0
  if spot == 0 then return false end
  local dx, dy = player.x - a.x, player.y - a.y
  local d2 = dx * dx + dy * dy
  local see = (e.sight or 0) * TILE
  local stealth = (D.game.stealth or 0) ~= 0

  local by_sight = (spot == 1 or spot == 4 or spot == 5)
  local by_sound = (spot == 2 or spot == 4 or spot == 5)
  local by_smell = (spot == 3 or spot == 5)

  if by_sight and see > 0 and d2 < see * see then
    if not stealth then return true end
    -- crouching halves how far you are seen, cover hides you entirely, and a wall is a wall
    local reach = player.crouching and see / 2 or see
    if not player_hidden() and d2 < reach * reach and sees(a.x, a.y, player.x, player.y) then
      return true
    end
  end
  if by_sound and U.noise_t > 0 then
    local heard = U.noise_now * TILE
    if d2 < heard * heard then return true end
  end
  if by_smell and see > 0 and d2 < see * see then
    return true                            -- smell ignores walls and cover, as the field says
  end
  return false
end

-- ---- the player --------------------------------------------------------------------------------------
local function corpse_blocking(px, py)
  for i = 1, #actors do
    local a = actors[i]
    if a.dead and not a.gone then
      local e = arec(a)
      if e and (e.corpse_blocks or 0) ~= 0 then
        if px >= a.x and px < a.x + TILE and py >= a.y and py < a.y + TILE then return true end
      end
    end
  end
  return false
end

local function solid_px(px, py)
  if corpse_blocking(px, py) then return true end
  local k = kind_at(px // TILE, py // TILE)
  return k == T_SOLID or k == T_DEEP
end

local function free_box(px, py, w, h)
  return not (solid_px(px, py) or solid_px(px + w - 1, py)
           or solid_px(px, py + h - 1) or solid_px(px + w - 1, py + h - 1))
end

-- Defined further down with the rest of the combat, but used here: Lua only sees locals declared
-- above the line that mentions them.
local player_attack, inv_use, hurt_player, hit_actor, hurt_player_near, split_actor
local inv_add, inv_remove, inv_count, inv_weight   -- the pockets, reached from the buttons above them
local npc_in_front, npc_talk, update_npcs, update_allies  -- people; written far below, used long before
local ally_hire, carry_bonus
local seed_crop, plant_at_player, plant_harvest, plant_here, craft_list, learn_from
local mount_refuel, mount_armour, mount_lets_you_shoot
local mount_in_front, mount_get_on, mount_get_off, update_riding, mount_blocked, mount_rec     -- filled in further down; the player presses A and X long before
                                 -- the code that answers them appears in this file

-- ---- button bindings ---------------------------------------------------------------------------------
-- The author picks the buttons in the game settings. A missing field gets the view's default so every
-- minimal cart and every older project keeps working: top-down uses A, B, X and Y, and side-on keeps A
-- for jumping and puts talk/attack on Up because A is the jump button there.
U.bind_info = { { "jump", "Jump" }, { "run", "Run / hold" }, { "action", "Talk / attack" },
                { "use", "Use / craft" }, { "slots", "Quick slots" } }
U.btn_label = { "Left", "Right", "Up", "Down", "A", "B", "X", "Y", "Start" }
function U.bind_setting(v, def)
  if v == nil then return def end
  if v < 0 or v > 8 then return def end
  return v
end
function U.load_binds()
  local g = D.game
  local side = (g.view or 0) == 1
  U.binds = {
    jump = U.bind_setting(g.btn_jump, A),
    run = U.bind_setting(g.btn_run, B),
    action = U.bind_setting(g.btn_action, side and UP or A),
    use = U.bind_setting(g.btn_use, X),
    slots = U.bind_setting(g.btn_slots, Y),
  }
end

local function update_player_side()
  local g = D.game
  -- Hybrid keep-zero defaults: an explicit 0 in data.lua is a real author choice for
  -- gravity_on, jump, coyote and var_jump; a missing field gets the playable default.
  local grav_on = g.gravity_on
  if grav_on == nil then grav_on = 1 end
  if (grav_on or 0) == 0 then grav_on = 0 else grav_on = 1 end
  local grav = g.gravity or 0
  if grav <= 0 then grav = 0.35 end
  local jump_h = g.jump
  if jump_h == nil then jump_h = 3.0 end
  if jump_h < 0 then jump_h = 0 end
  local fmax = g.fall_max or 0
  if fmax <= 0 then fmax = 8.0 end
  local jumps_max = g.jumps or 0
  if jumps_max < 1 then jumps_max = 1 end
  local coyote_n = g.coyote
  if coyote_n == nil then coyote_n = 6 end
  if coyote_n < 0 then coyote_n = 0 end
  local vjump = g.var_jump
  if vjump == nil then vjump = 1 end
  if (vjump or 0) == 0 then vjump = 0 else vjump = 1 end

  local w = D.psize or 0
  if w < 1 then w = 8 end
  local h = w
  local function side_solid(k) return k == T_SOLID or k == T_DEEP end

  -- Tile kinds side-on: water and Slow halve horizontal speed on overlap, Hurt and Heal use
  -- the same per-second kv values as top-down, and everything else is resolved by collision.
  local in_water, in_slow = false, false
  local hurt_v, heal_v = 0, 0
  do
    local bx0 = math.floor(player.x / TILE)
    local bx1 = math.floor((player.x + w - 0.0001) / TILE)
    local by0 = math.floor(player.y / TILE)
    local by1 = math.floor((player.y + h - 0.0001) / TILE)
    for ty = by0, by1 do
      for tx = bx0, bx1 do
        local k = kind_at(tx, ty)
        if k == T_WATER then in_water = true
        elseif k == T_SLOW then in_slow = true
        elseif k == T_HURT and hurt_v == 0 then
          hurt_v = flag_value(tx, ty)
          if hurt_v == 0 then hurt_v = 1 end
        elseif k == T_HEAL and heal_v == 0 then
          heal_v = flag_value(tx, ty)
          if heal_v == 0 then heal_v = 1 end
        end
      end
    end
  end

  local lr = 0
  if btn(LEFT) then lr = -1 elseif btn(RIGHT) then lr = 1 end
  local ud = 0
  if btn(UP) then ud = -1 elseif btn(DOWN) then ud = 1 end

  player.running = btn(U.binds.run) and not meter_blocks("blocks_running")
                   and (g.run or 0) > (g.walk or 0)
  local mult = st_mul(player, "speed_pct")
  local sp = ((player.running and g.run or g.walk) or 0) * mult
  local wsp = (g.walk or 0) * mult
  if in_water or in_slow then sp = sp * 0.5 end

  player.moving = (lr ~= 0) or (grav_on == 0 and ud ~= 0)
  if lr ~= 0 then
    player.dx = lr
    player.face = lr > 0 and 1 or 3
  elseif grav_on == 0 and ud ~= 0 then
    player.dx, player.dy = 0, ud
    player.face = ud < 0 and 0 or 2
  end

  if (g.stealth or 0) ~= 0 and player.moving and frame_t % 20 == 0 then
    local heard = player.running and (g.noise_run or 0) or (g.noise_walk or 0)
    if heard > 0 then make_noise(heard) end
  end
  -- Shallow water splashes, the same trigger, cadence and value as top-down.
  if in_water and player.moving and frame_t % 20 == 0 then
    local heard = player.running and (g.noise_run or 0) or (g.noise_walk or 0)
    if heard > 0 then make_noise(heard) end
  end

  local acc, fric = g.accel or 0, g.friction or 0
  if acc > 0 then
    local rate = acc / 60
    player.vx = player.vx + (lr * sp - player.vx) * rate
    if lr == 0 and fric > 0 then
      local drag = 1 - fric / 60
      if drag < 0 then drag = 0 end
      player.vx = player.vx * drag
      if math.abs(player.vx) < 0.05 then player.vx = 0 end
    end
  else
    player.vx = lr * sp
  end

  if grav_on == 0 then
    local ty = ud * wsp
    if acc > 0 then
      local rate = acc / 60
      player.vy = player.vy + (ty - player.vy) * rate
      if ud == 0 and fric > 0 then
        local drag = 1 - fric / 60
        if drag < 0 then drag = 0 end
        player.vy = player.vy * drag
        if math.abs(player.vy) < 0.05 then player.vy = 0 end
      end
    else
      player.vy = ty
    end
  else
    player.vy = player.vy + grav
    if player.vy > fmax then player.vy = fmax end
  end

  -- Taller jump if held: releasing A while still rising cuts the rise to 40% of the jump speed.
  if grav_on ~= 0 and vjump ~= 0 and player.vy < 0 and not btn(U.binds.jump) and (player.jump_v or 0) > 0 then
    local cut = player.jump_v * 0.4
    if player.vy < -cut then player.vy = -cut end
  end

  -- Side-on movement is split into steps of at most 4 pixels, so a fast fall cannot pass through an
  -- 8 pixel tile. Horizontal first, then vertical, with every cell the box touches checked.
  local dx, dy = player.vx, player.vy
  local maxd = math.abs(dx)
  local ady = math.abs(dy)
  if ady > maxd then maxd = ady end
  local n = math.ceil(maxd / 4)
  if n < 1 then n = 1 end
  local sx, sy = dx / n, dy / n
  for i = 1, n do
    if sx ~= 0 then
      local nx = player.x + sx
      local tx0 = math.floor(nx / TILE)
      local tx1 = math.floor((nx + w - 0.0001) / TILE)
      local ty0 = math.floor(player.y / TILE)
      local ty1 = math.floor((player.y + h - 0.0001) / TILE)
      local hit = false
      for ty = ty0, ty1 do
        for tx = tx0, tx1 do
          if side_solid(kind_at(tx, ty)) then hit = true break end
        end
        if hit then break end
      end
      if not hit then
        player.x = nx
      else
        if sx > 0 then
          local cx = math.floor((nx + w - 0.0001) / TILE)
          player.x = cx * TILE - w
        else
          local cx = math.floor(nx / TILE)
          player.x = (cx + 1) * TILE
        end
        player.vx = 0
        sx = 0
      end
    end
    if sy ~= 0 then
      local ny = player.y + sy
      local old_feet = player.y + h
      local tx0 = math.floor(player.x / TILE)
      local tx1 = math.floor((player.x + w - 0.0001) / TILE)
      local ty0 = math.floor(ny / TILE)
      local ty1 = math.floor((ny + h - 0.0001) / TILE)
      local hit = false
      for ty = ty0, ty1 do
        for tx = tx0, tx1 do
          local k = kind_at(tx, ty)
          local hitcell = side_solid(k)
          if not hitcell and sy > 0 and k == T_LEDGE and old_feet <= ty * TILE + 0.0001 then
            hitcell = true
          end
          if hitcell then hit = true break end
        end
        if hit then break end
      end
      if not hit then
        player.y = ny
      else
        if sy > 0 then
          local cy = math.floor((ny + h - 0.0001) / TILE)
          player.y = cy * TILE - h
        else
          local cy = math.floor(ny / TILE)
          player.y = (cy + 1) * TILE
        end
        player.vy = 0
        sy = 0
      end
    end
  end

  if hurt_v > 0 then
    player.hp = player.hp - hurt_v / 60
    if player.hp <= 0 and not player.dead then
      player.hp, player.dead, player.dead_t = 0, true, 0
      player.deaths = (player.deaths or 0) + 1
    end
  elseif heal_v > 0 then
    player.hp = player.hp + heal_v / 60
    if player.hp > player.max_hp then player.hp = player.max_hp end
  end

  local grounded, ground_ledge = false, false
  if player.vy >= 0 then
    local feet = player.y + h
    local gy = math.floor(feet / TILE)
    local tx0 = math.floor(player.x / TILE)
    local tx1 = math.floor((player.x + w - 0.0001) / TILE)
    local ledge_hit = false
    for tx = tx0, tx1 do
      local k = kind_at(tx, gy)
      if side_solid(k) then grounded = true break end
      if k == T_LEDGE and math.abs(feet - gy * TILE) < 0.001 then ledge_hit = true end
    end
    if not grounded and ledge_hit then grounded, ground_ledge = true, true end
  end
  if grounded then
    player.on_ground = true
    player.coyote_t = coyote_n
    player.air_jumps = jumps_max - 1
    player.jump_v = 0
  else
    player.on_ground = false
  end

  if grav_on ~= 0 and btnp(U.binds.jump) then
    if btn(DOWN) and player.on_ground and ground_ledge then
      -- DOWN + A drops through a one-way Ledge: nudge the feet below its top edge so the
      -- same tile no longer counts as ground; gravity takes over from the next frame.
      player.y = player.y + 1
      player.vy = 0
      player.on_ground = false
      player.coyote_t = 0
      player.jump_v = 0
    elseif jump_h > 0 then
      local ground_jump = player.on_ground or player.coyote_t > 0
      if ground_jump or player.air_jumps > 0 then
        if not ground_jump then player.air_jumps = player.air_jumps - 1 end
        player.on_ground = false
        player.coyote_t = 0
        local jv = math.sqrt(2 * grav * jump_h * 8)
        player.vy = -jv
        player.jump_v = jv
      end
    end
  end
  if not player.on_ground and player.coyote_t > 0 then
    player.coyote_t = player.coyote_t - 1
  end
  if player.inv_t > 0 then player.inv_t = player.inv_t - 1 end
  if player.atk_t > 0 then player.atk_t = player.atk_t - 1 end
  if player.swing > 0 then player.swing = player.swing - 1 end

  player.t = player.t + 1
  if player.moving then player.frame = (player.t // 8) % 4 else player.frame = 0 end
end

-- The action block, shared by both camera angles: talk/attack/mount on the action button, X's job on
-- the use button and the quick slots on the slot button. Returns true when a conversation or a mount
-- took over the frame, which is how top-down has always skipped the rest of its player update.
function U.action_block()
  local wep = D.weapons and D.weapons[player.weapon or 0]
  local auto = wep and wep.kind == 4
  if btnp(U.binds.action) then
    local who, rec = npc_in_front()
    if who then npc_talk(who, rec) return true end
    if U.riding then mount_get_off() return true end
    local m = mount_in_front()
    if m and mount_get_on(m) then return true end
  end
  if ((auto and btn(U.binds.action)) or btnp(U.binds.action)) and player.atk_t <= 0
     and not meter_blocks("blocks_attacking") and mount_lets_you_shoot() then
    meters_spend_attack()
    player_attack()
  end
  -- what the use button does depends on what you are standing on and holding: a plant to pull up,
  -- a seed to put in the ground, a workbench at a door, otherwise use what is in the quick slot
  if btnp(U.binds.use) then
    local p = plant_at_player()
    local slot = player.slot or 0; if slot < 1 then slot = 1 end
    local e = inv[slot]
    local seed_of = e and seed_crop(e.item)
    if p and plant_harvest(p) then
    elseif seed_of and plant_here(seed_of) then
      inv_remove(e.item, 1)
    elseif kind_at(player.x // TILE, player.y // TILE) == T_DOOR and #craft_list() > 0 then
      U.craft_open, U.craft_sel = true, 1
    else
      inv_use(slot)
    end
  end
  if btnp(U.binds.slots) then
    local n = D.game.hotbar or 0
    if n > 0 then
      local slot = player.slot or 0; if slot < 1 then slot = 1 end
      player.slot = (slot % n) + 1
    end
  end
  return false
end

local function update_player()
  local g = D.game
  if (g.view or 0) == 1 then update_player_side() U.action_block() return end
  local ax, ay = 0, 0
  if btn(LEFT) then ax = -1 elseif btn(RIGHT) then ax = 1 end
  if btn(UP) then ay = -1 elseif btn(DOWN) then ay = 1 end
  if g.diagonals == 0 and ax ~= 0 and ay ~= 0 then ay = 0 end

  -- Crouching, when the game has it: slower, quieter, and small enough to hide in cover. The run
  -- button does it while you are standing still, which is the only button left - X uses what you are
  -- holding and Y moves along the quick slots, and neither of those can be taken away.
  if (g.stealth or 0) ~= 0 and (g.crouch or 0) ~= 0 and btnp(U.binds.run) and ax == 0 and ay == 0 then
    player.crouching = not player.crouching
  end
  player.running = btn(U.binds.run) and not player.crouching
                   and (g.run or 0) > (g.walk or 0) and not meter_blocks("blocks_running")
  local sp = (player.running and g.run or g.walk) or 0   -- see line above: a missing speed is 0, not nil
  if player.crouching then sp = sp * 0.5 end
  if U.riding then
    local m = mount_rec(U.riding)
    if m then
      local ms = m.speed or 1.5
      -- a mount that tires out can be pushed harder while it has the wind for it
      if player.running and ((m.stamina_on or 0) == 0 or (player.mstam or 0) > 0) then
        ms = ms * 1.5
      end
      sp = ms * st_mul(player, "speed_pct")
    end
  end
  if ax ~= 0 and ay ~= 0 then sp = sp * 0.7071 end      -- no free speed on the diagonal
  sp = sp * st_mul(player, "speed_pct")

  local k = kind_at(player.x // TILE, player.y // TILE)
  if k == T_WATER or k == T_SLOW then sp = sp * 0.5 end

  if (g.stealth or 0) ~= 0 and (ax ~= 0 or ay ~= 0) and frame_t % 20 == 0 then
    local heard = player.running and (g.noise_run or 0) or (g.noise_walk or 0)
    if player.crouching then heard = heard // 2 end
    if heard > 0 then make_noise(heard) end
  end
  -- Shallow water splashes: its tile description promised that walking through it makes noise.
  -- Same cadence and value as the movement noise, and it works even when Stealth is off.
  if k == T_WATER and (ax ~= 0 or ay ~= 0) and frame_t % 20 == 0 then
    local heard = player.running and (g.noise_run or 0) or (g.noise_walk or 0)
    if player.crouching then heard = heard // 2 end
    if heard > 0 then make_noise(heard) end
  end
  player.moving = (ax ~= 0 or ay ~= 0)
  if player.moving then player.dx, player.dy = ax, ay end
  -- "Hold a button to lock your facing" was a setting that never locked anything, so strafing - which
  -- the design asks for by name - was impossible.
  local locked = (g.aim or 0) == 1 and btn(U.binds.slots)
  if not locked then
    if ay < 0 then player.face = 0 elseif ax > 0 then player.face = 1
    elseif ay > 0 then player.face = 2 elseif ax < 0 then player.face = 3 end
  end

  -- Acceleration and friction: movement used to snap to full speed and stop dead, whatever the
  -- settings said. With both at zero it still does, so nothing changes for a game that wants that.
  local acc, fric = g.accel or 0, g.friction or 0
  local tx, ty = ax * sp, ay * sp
  if acc > 0 then
    local rate = acc / 60
    player.vx = player.vx + (tx - player.vx) * rate
    player.vy = player.vy + (ty - player.vy) * rate
    if not player.moving and fric > 0 then
      local drag = 1 - fric / 60
      if drag < 0 then drag = 0 end
      player.vx, player.vy = player.vx * drag, player.vy * drag
      if math.abs(player.vx) < 0.05 then player.vx = 0 end
      if math.abs(player.vy) < 0.05 then player.vy = 0 end
    end
  else
    player.vx, player.vy = tx, ty
  end

  local nx = player.x + player.vx
  local ny = player.y + player.vy
  local w, h = D.psize, D.psize
  -- what stops you: on foot the walls, on a mount whatever that mount cannot cross
  local function may(px, py)
    if U.riding then
      local m = mount_rec(U.riding)
      if m then return not mount_blocked(m, px + w / 2, py + h / 2) end
    end
    return free_box(px // 1, py // 1, w, h)
  end
  if may(nx, player.y) then player.x = nx end
  if may(player.x, ny) then player.y = ny end

  -- The floor can hurt or heal, and it does it to the player's health rather than to the first meter.
  -- It used to call meter_add(1, ...), so in a game with no meters - which is most of them, since
  -- health is not a meter - standing in acid did nothing at all.
  local floor_v = flag_value(player.x // TILE, player.y // TILE)
  if floor_v == 0 then floor_v = 1 end                 -- a hurting floor with no number still hurts
  if k == T_HURT then
    player.hp = player.hp - floor_v / 60
    if player.hp <= 0 and not player.dead then
      player.hp, player.dead, player.dead_t = 0, true, 0
      player.deaths = (player.deaths or 0) + 1
    end
  elseif k == T_HEAL then
    player.hp = player.hp + floor_v / 60
    if player.hp > player.max_hp then player.hp = player.max_hp end
  end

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
  if U.action_block() then return end

  player.t = player.t + 1
  if player.moving then player.frame = (player.t // 8) % 4 else player.frame = 0 end
end

-- ---- the world ---------------------------------------------------------------------------------------
-- Who is standing on this map.
--
-- The record in the editor says what a thing IS; the placement says where this one is and how this
-- one behaves. So one enemy record can be a sleeper in a doorway and a patroller on a rooftop without
-- being two records. Each placed actor is a small table of its own: there are tens of them, not
-- sixteen thousand, so unlike map cells they can afford to be tables.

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
    local ahp = e and (e.hp or 0) or 0
    if ahp < 1 then ahp = 1 end
    a.hp = ahp                              -- health comes off the record, so editing it means something
    actors[#actors + 1] = a
  end
end

-- ---- what you are carrying ------------------------------------------------------------------------
--
-- The editor has an ITEMS tab with a kind, a stack size, a weight, a trade value and what using it
-- does. Until now an item was a row in a table that nothing read: there was no way to hold one, pick
-- one up, or use one. Inventory is a flat list of { item = which record, n = how many }, held to the
-- slot count in the game settings, stacking as far as each item says it stacks.

-- An ally whose job is carrying things doubles what you can take.
function carry_bonus()
  for i = 1, #actors do
    local a = actors[i]
    if a.ally and not a.dead and not a.gone then
      local r = arec(a)
      if r and (r.ally_style or 0) == 5 then return 2 end
    end
  end
  return 1
end

function inv_weight()
  local w = 0
  for i = 1, #inv do
    local it = D.items[inv[i].item + 1]
    w = w + (it and (it.weight or 0) or 0) * inv[i].n
  end
  return w
end

-- Returns how many actually went in, which is not always how many you offered: slots run out and so
-- does what you can carry.
function inv_add(id, n)
  local g, it = D.game, D.items and D.items[id + 1]
  if not it or n <= 0 then return 0 end
  if (g.slots or 0) <= 0 then return 0 end                 -- the inventory is switched off
  local stack = it.stack or 0
  if stack < 1 then stack = 1 end
  local put = 0
  while n > 0 do
    -- What you can carry is checked per item, not per slot: one pass can fill a whole stack, and a
    -- stack of bricks is heavy even when it is tidy.
    if (g.weight_on or 0) ~= 0 and (it.weight or 0) > 0 then
      local spare = (g.weight_max or 999) * carry_bonus() - inv_weight()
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

function inv_count(id)
  local c = 0
  for i = 1, #inv do if inv[i].item == id then c = c + inv[i].n end end
  return c
end

function inv_remove(id, n)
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
function inv_use(slot)           -- fills in the local declared above update_player
  local e = inv[slot]
  if not e then return false end
  if mount_refuel(e.item) then inv_remove(e.item, 1) return true end
  local it = D.items[e.item + 1]
  if not it then return false end
  local taught = learn_from(e.item)
  if (it.use or 0) == 0 then
    -- an item that teaches and does nothing else is still used up by being read
    if taught and (it.consumed or 0) ~= 0 then inv_remove(e.item, 1) end
    return taught
  end
  local amt = it.amount or 0
  if it.use == 1 then                                       -- heals
    player.hp = player.hp + amt
    if player.hp > player.max_hp then player.hp = player.max_hp end
  elseif it.use == 2 then                                   -- cures a status
    -- Which status it cures is the status's own business: each one names the item that treats it and
    -- how often that works, so one bandage can be the answer to three different things.
    for i = #(player.st or {}), 1, -1 do
      local sr = st_rec(player.st[i].id)
      if sr and sr.cured_by == e.item and rnd(100) < (sr.cure_chance or 100) then
        st_clear(player, player.st[i].id)
      end
    end
  elseif it.use == 3 then                                   -- restores stamina: the second meter, by convention
    meter_add(2, amt)
  elseif it.use == 4 then                                   -- buffs for a while
    local dur = it.duration or 0; if dur < 1 then dur = 300 end
    player.buff, player.buff_t = it.amount, dur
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
      local dn = d.n or 0; if dn < 1 then dn = 1 end
      if inv_add(d.item, dn) > 0 then
        U.picked = { item = d.item, t = 90 }                  -- so the HUD can say what you just got
        table.remove(drops, i)
      end
    end
  end
end

local function draw_drops()
  for i = 1, #drops do
    local d = drops[i]
    local it = D.items and D.items[d.item + 1]
    if it and it.sprite then
      -- a gentle bob, so a thing on the floor reads as a thing to pick up rather than scenery
      local bob = ((d.t // 10) % 2 == 0) and 0 or 1
      draw_sprite(it.sprite, 0, d.x // 1, (d.y - bob) // 1, it.pal or 0)
    end
  end
end

-- ---- projectiles --------------------------------------------------------------------------------------
-- A weapon that is not melee fires one of these. The whole PROJECTILES tab was authorable and nothing
-- read it: a shotgun with eight pellets and a spread was a sword that reached a little further.
local shots = {}                               -- what is in the air right now

local STOP_WALLS, STOP_WALLS_ACTORS, STOP_NOTHING = 0, 1, 2

local function proj_rec(id) return D.projectiles and D.projectiles[id + 1] end

local function shot_spawn(id, x, y, dx, dy, from_player, dmg_mul)
  local r = proj_rec(id)
  if not r then return end
  local sp = (r.speed or 2) * TILE / 8
  shots[#shots + 1] = {
    id = id, x = x, y = y,
    vx = dx * sp, vy = dy * sp,
    t = 0, hit = 0,
    life = ((r.range or 6) * TILE) / (sp > 0.01 and sp or 1),
    mine = from_player and true or false,
    dmg = (r.damage or 1) * (dmg_mul or 1),
  }
  if r.snd_fire then sfx(r.snd_fire) end
end

-- The spread of a shot, in radians, applied either side of where you are pointing.
local function aim_spread(dx, dy, spread)
  if (spread or 0) == 0 then return dx, dy end
  local a = (rnd(spread * 2) - spread) * 0.0175      -- the field is in degrees
  local c, s = math.cos(a), math.sin(a)
  return dx * c - dy * s, dx * s + dy * c
end

local function shot_box(r)
  local sz = (r.size or 0)
  return sz > 0 and sz or 2
end

local function update_shots()
  for i = #shots, 1, -1 do
    local p = shots[i]
    local r = proj_rec(p.id)
    local gone = false
    if not r then
      gone = true
    else
      -- it can fall, and it can chase
      if (r.gravity or 0) ~= 0 then p.vy = p.vy + (r.gravity or 0) * 0.02 end
      if (r.homing or 0) ~= 0 then
        local best, bd
        for j = 1, #actors do
          local a = actors[j]
          if not a.dead and not a.gone and (p.mine == (a.w.k == 0)) then
            local dx, dy = a.x - p.x, a.y - p.y
            local d = dx * dx + dy * dy
            if not bd or d < bd then best, bd = a, d end
          end
        end
        if best then
          local dx, dy = best.x - p.x, best.y - p.y
          local d = math.sqrt(dx * dx + dy * dy)
          if d > 0.5 then
            local pull = (r.homing or 0) / 100
            local sp = math.sqrt(p.vx * p.vx + p.vy * p.vy)
            p.vx = p.vx + (dx / d * sp - p.vx) * pull
            p.vy = p.vy + (dy / d * sp - p.vy) * pull
          end
        end
      end

      p.x, p.y = p.x + p.vx, p.y + p.vy
      p.t = p.t + 1
      if (r.snd_fly or nil) and p.t % 12 == 0 then sfx(r.snd_fly) end

      local stop = r.stopped_by or STOP_WALLS
      -- walls
      if stop ~= STOP_NOTHING and solid_px(p.x // 1, p.y // 1) then
        if (r.bounces or 0) > p.hit then
          p.hit = p.hit + 1
          -- turn it round on whichever side it came from
          if solid_px((p.x - p.vx) // 1, p.y // 1) then p.vy = -p.vy else p.vx = -p.vx end
          p.x, p.y = p.x + p.vx, p.y + p.vy
          if r.snd_bounce then sfx(r.snd_bounce) end
        else
          if r.miss_effect then fx_spawn(r.miss_effect, p.x, p.y) end
          if r.snd_miss then sfx(r.snd_miss) end
          gone = true
        end
      end

      -- whatever it was aimed at
      if not gone then
        local box = shot_box(r)
        if p.mine then
          for j = 1, #actors do
            local a = actors[j]
            if a.w.k == 0 and not a.dead and not a.gone then
              if math.abs(a.x + TILE / 2 - p.x) < box + 4 and math.abs(a.y + TILE / 2 - p.y) < box + 4 then
                local d = math.sqrt(p.vx * p.vx + p.vy * p.vy)
                hit_actor(a, p.dmg, d > 0 and p.vx / d or 0, d > 0 and p.vy / d or 0, r.knockback or 0)
                if r.applies then st_add(a, r.applies) end
                if r.hit_effect then fx_spawn(r.hit_effect, p.x, p.y) end
                if r.snd_hit then sfx(r.snd_hit) end
                p.hit = p.hit + 1
                if (r.pierce or 0) < p.hit then gone = true end
                break
              end
            end
          end
        else
          if math.abs(player.x + TILE / 2 - p.x) < box + 4 and math.abs(player.y + TILE / 2 - p.y) < box + 4 then
            hurt_player(p.dmg, p.x, p.y)
            if r.applies then st_add(player, r.applies) end
            if r.hit_effect then fx_spawn(r.hit_effect, p.x, p.y) end
            if r.snd_hit then sfx(r.snd_hit) end
            gone = true
          end
        end
      end

      if not gone and p.t >= p.life then
        if r.miss_effect then fx_spawn(r.miss_effect, p.x, p.y) end
        if r.snd_miss then sfx(r.snd_miss) end
        gone = true
      end
    end
    if gone then table.remove(shots, i) end
  end
end

local function draw_shots()
  for i = 1, #shots do
    local p = shots[i]
    local r = proj_rec(p.id)
    if r and r.sprite then
      local n = (r.frames or 0); if n < 1 then n = 1 end
      local sp = (r.spd_frame or 0); if sp < 1 then sp = 4 end
      local half = spr_size(r.sprite) // 2
      draw_sprite(r.sprite, (p.t // sp) % n, p.x // 1 - half, p.y // 1 - half, r.pal or 0)
    end
  end
end

-- ---- combat --------------------------------------------------------------------------------------
--
-- The editor has always let you give an enemy health, armour, reach, damage and a cooldown, and a
-- weapon its own damage, range, rate and knockback. None of it reached the game: the A button
-- dismissed a text box and nothing in the world could hurt anything. Everything below reads those
-- numbers straight off the records, so what you typed in the editor is what the game does.

function hurt_player(dmg, fromx, fromy)
  if player.inv_t > 0 or player.dead or dmg <= 0 then return end
  dmg = dmg * st_mul(player, "defence_pct")
  dmg = dmg - mount_armour()                     -- the mount takes some of it
  if dmg < 1 then dmg = 1 end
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

-- Death styles. "Explode" and "Split into two" have been offered since the first version of the
-- editor and both behaved as "vanish".
function hurt_player_near(x, y, dmg, tiles)
  local dx, dy = player.x - x, player.y - y
  local r = tiles * TILE
  if dx * dx + dy * dy <= r * r then hurt_player(dmg, x, y) end
end

function split_actor(a)
  local e = arec(a)
  if not e then return end
  for k = 0, 1 do
    local b = {
      w = a.w,
      x = a.x + (k == 0 and -6 or 6), y = a.y,
      hx = a.hx, hy = a.hy,
      face = a.face, frame = 0, t = 0, dir = 1, awake = true,
      kx = 0, ky = 0, hurt_t = 0, swing = 0, cool = 0,
      dead = false, death_t = 0, gone = false,
      split = (a.split or 0) + 1,
      hp = math.max(1, (e.hp or 0) // 2),
    }
    actors[#actors + 1] = b
  end
end

function hit_actor(a, dmg, ux, uy, kb)
  local e = arec(a)
  if not e or a.dead then return end
  local real = (dmg - (e.armour or 0)) * st_mul(a, "defence_pct")
  if real < 1 then real = 1 end              -- armour softens a hit, it never makes a thing immune
  a.hp = a.hp - real
  a.hurt_t = 12
  a.awake = true                             -- being hit wakes anything, whatever it was told to do
  if kb > 0 then a.kx, a.ky = ux * kb, uy * kb end
  -- A headshot kills outright when the blow came from behind or above: the field has been in the
  -- editor from the start and nothing ever read it.
  if (e.headshot or 0) ~= 0 and not a.awake and a.hp > 0 then a.hp = 0 end
  if a.hp <= 0 then
    a.dead, a.death_t = true, 0
    U.deaths[#U.deaths + 1] = { x = a.x // TILE, y = a.y // TILE, k = a.w.k }
    player.xp = (player.xp or 0) + (e.xp or 0)
    -- what it does on the way out
    local dmode = e.death or 0
    if dmode == 3 then                           -- explode
      hurt_player_near(a.x, a.y, (e.damage or 1) * 2, 2)
    elseif dmode == 2 then                       -- split into two
      if (a.split or 0) < 1 then split_actor(a) end
    end
    if on_kill then on_kill(a) end
    if e.drop and rnd(100) < (e.drop_pct or 0) then
      drops[#drops + 1] = { item = e.drop, x = a.x, y = a.y, t = 0 }
    end
  end
end

-- How many rounds of this weapon's ammo are in his pockets, and which item they are.
local function ammo_item(w)
  if not w or (w.ammo or 0) == 0 then return nil end
  for i = 1, #(D.items or {}) do
    local it = D.items[i]
    if it.kind == 3 and (it.ammo or 0) == w.ammo then return i - 1 end
  end
end

local function reload_weapon(w)
  local id = ammo_item(w)
  if not id then return false end
  local mag = (w.mag or 0); if mag < 1 then mag = 1 end
  local want = mag - (player.mag or 0)
  if want <= 0 then return false end
  local have = inv_count(id)
  if have <= 0 then return false end
  local take = have < want and have or want
  inv_remove(id, take)
  player.mag = (player.mag or 0) + take
  return true
end

function player_attack()           -- fills in the local declared above update_player
  local w = D.weapons and D.weapons[player.weapon or 0]
  local kind = w and w.kind or 0

  -- Anything that is not melee throws something. The PROJECTILES tab used to be decoration: a
  -- shotgun with eight pellets and a spread behaved as a sword that reached a little further.
  if kind ~= 0 and w and w.proj then
    if (w.ammo or 0) ~= 0 then
      if (player.mag or 0) <= 0 then
        if not reload_weapon(w) then
          player.atk_t = 20                      -- empty: a pause, not a shot
          return
        end
        player.atk_t = w.reload or 40
        return
      end
      player.mag = player.mag - 1
    end
    player.atk_t = w.rate or 18
    player.swing = 6
    -- a loud weapon is a dinner bell, which is what the Noise field has always promised
    if (D.game.stealth or 0) ~= 0 then
      local loud = (D.game.noise_shot or 0) * ((w.noise or 2) + 1) // 3
      if loud > 0 then make_noise(loud) end
    end
    local fx, fy = 0, 0
    if player.face == 0 then fy = -1 elseif player.face == 1 then fx = 1
    elseif player.face == 2 then fy = 1 else fx = -1 end
    local n = w.pellets or 0
    if n < 1 then n = 1 end
    local dmul = st_mul(player, "damage_pct")
    for _ = 1, n do
      local ax, ay = aim_spread(fx, fy, w.spread or 0)
      shot_spawn(w.proj, player.x + TILE / 2, player.y + TILE / 2, ax, ay, true, dmul)
    end
    return
  end

  local reach = (w and w.range or 1.0) * TILE
  local dmg   = (w and w.damage or 1) * st_mul(player, "damage_pct")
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
      local nd = (e and e.n_death or 0); if nd < 1 then nd = 1 end
      local sd = (e and e.spd_death or 0); if sd < 1 then sd = 6 end
      local anim = nd * sd
      local cs = (e and e.corpse_secs or 0); if cs < 1 then cs = 10 end
      local mode = e and e.corpse_mode or 0
      if a.death_t > anim then
        if mode == 0 then a.gone = true
        elseif mode == 1 and a.death_t > anim + cs * 60 then a.gone = true
        elseif mode == 3 and a.death_t > anim + 120 then a.gone = true end
      end
      goto continue
    end

    do
      local sp = (e and e.speed or 0.4) * TILE / 8 * st_mul(a, "speed_pct")
      local rng = (w.rng or 4) * TILE

      -- has it noticed you? Sight 0 or "never" leaves it asleep until something wakes it.
      if e and (e.spot or 0) ~= 0 then
        if notices(a, e) then a.awake, a.lost = true, 0
        elseif a.awake then
          a.lost = (a.lost or 0) + 1
          if a.lost > (e.lose or 180) then a.awake = false end
        end
      end

      local chasing = a.awake and e and (e.chase_speed or 0) > 0 and w.act ~= 0
                      and (w.k == 0 or (w.k == 1 and not a.ally
                                        and ((e.mood or 0) == 2 or (e.role or 0) == 12)))
      if chasing or w.act == 4 then
        if a.awake and not player.dead then
          local dx, dy = player.x - a.x, player.y - a.y
          local d = math.sqrt(dx * dx + dy * dy)
          local cs = (e and e.chase_speed or 0.8) * TILE / 8 * st_mul(a, "speed_pct")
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
      -- a thing that shouts wakes its neighbours
      if e and (e.calls or 0) ~= 0 and a.awake and not a.called then
        a.called = true
        for j = 1, #actors do
          local b = actors[j]
          if b ~= a and not b.dead and not b.gone and b.w.k == 0 then
            local dx, dy = b.x - a.x, b.y - a.y
            if dx * dx + dy * dy < (e.calls * TILE) * (e.calls * TILE) then b.awake = true end
          end
        end
      end
      local means_harm = w.k == 0 or
          (w.k == 1 and e and not a.ally and ((e.mood or 0) == 2 or (e.role or 0) == 12))
      if e and means_harm and (e.damage or 0) > 0 and a.awake and not player.dead then
        a.cool = a.cool - 1
        local dx, dy = player.x - a.x, player.y - a.y
        local d = math.sqrt(dx * dx + dy * dy)
        -- A spitter or a thrower reaches as far as what it throws, not as far as its arms. The
        -- Attack field has offered both since the first version and both behaved as biting.
        local atk = e.attack or 0
        local ranged = (atk == 3 or atk == 4) and e.proj
        local far = ranged and ((proj_rec(e.proj) and proj_rec(e.proj).range or 6) * TILE)
                           or ((e.reach or 1) * TILE)
        if d <= far and a.cool <= 0 then
          a.cool = e.cooldown or 60
          a.swing = 12
          if ranged then
            local u = d > 0.5 and d or 1
            shot_spawn(e.proj, a.x + TILE / 2, a.y + TILE / 2, dx / u, dy / u, false,
                       st_mul(a, "damage_pct"))
          elseif d <= (e.reach or 1) * TILE then
            hurt_player(e.damage * st_mul(a, "damage_pct"), a.x, a.y)
            -- "Can infect the player" was a tick box that did nothing, in a zombie game
            if e.infects then st_add(player, e.infects) end
          end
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
    local n = e.n_death or 0; if n < 1 then n = 1 end
    local sd = e.spd_death or 0; if sd < 1 then sd = 6 end
    local f = a.death_t // sd
    if f >= n then
      return e.spr_corpse or e.spr_death or a.w.spr, 0, 0   -- a corpse does not face anywhere
    end
    return e.spr_death or a.w.spr, f, 0
  end
  if a.swing > 0 and e.spr_attack then
    local sa = e.spd_attack or 0; if sa < 1 then sa = 6 end
    local na = e.n_attack or 0; if na < 1 then na = 1 end
    return e.spr_attack, ((12 - a.swing) // sa) % na, 1
  end
  if a.hurt_t > 0 and e.spr_hurt then return e.spr_hurt, 0, 1 end
  if e.spr_move then
    local sm = e.spd_move or 0; if sm < 1 then sm = 8 end
    local nm = e.n_move or 0; if nm < 1 then nm = 1 end
    return e.spr_move, (a.t // sm) % nm, 1
  end
  return a.w.spr, 0, 1
end

local function draw_actors()
  for i = 1, #actors do
    local a = actors[i]
    if not a.gone and not a.hidden then
      local list, f, faced = actor_frames(a)
      if list then
        local idx = (faced == 1 and a.face * 4 or 0) + f
        -- a flinching enemy blinks, so a hit reads even when there is no hurt frame drawn for it
        local blink = st_flashing(a) and (a.t // 4) % 2 == 1
        if (a.hurt_t == 0 or (a.hurt_t // 2) % 2 == 0) and not blink then
          draw_sprite(list, idx, a.x // 1, a.y // 1, a.w.pal or 0)
        end
      end
    end
  end
end

-- ---- statuses, ticking --------------------------------------------------------------------------------
-- Poison does not care about armour or invulnerability frames: it is already inside you.
local function st_hurt_player(h, n)
  player.hp = player.hp - n
  local most = D.game.max_hp or 0
  if most < 1 then most = 6 end
  if player.hp > most then player.hp = most end
  if player.hp <= 0 and not player.dead then
    player.hp, player.dead, player.dead_t = 0, true, 0
    player.deaths = (player.deaths or 0) + 1
  end
end

local function st_hurt_actor(a, n)
  local e = arec(a)
  if a.dead then return end
  a.hp = a.hp - n
  local maxhp = e and (e.hp or 0) or 0
  if maxhp < 1 then maxhp = 1 end
  if n < 0 and e and a.hp > maxhp then a.hp = maxhp end
  if a.hp <= 0 then
    a.dead, a.death_t = true, 0
    U.deaths[#U.deaths + 1] = { x = a.x // TILE, y = a.y // TILE, k = a.w.k }
  end
end

-- "The victim turns into something": the body stays where it is and comes back as the named enemy. For
-- the player there is nothing to come back as, so it is simply the end.
local function st_turn_player(h, enemy)
  player.hp, player.dead, player.dead_t = 0, true, 0
  player.deaths = (player.deaths or 0) + 1
end

local function st_turn_actor(a, enemy)
  a.w = { k = 0, id = enemy, x = a.x // TILE, y = a.y // TILE,
          pal = a.w.pal, face = a.face, act = a.w.act }
  local e = arec(a)
  local ahp = e and (e.hp or 0) or 0; if ahp < 1 then ahp = 1 end
  a.hp = ahp
  a.dead, a.death_t, a.gone, a.st = false, 0, false, nil
  a.awake, a.hurt_t, a.cool, a.swing = true, 0, 0, 0
end

local function st_tick_all()
  st_tick(player, st_hurt_player, st_turn_player)
  for i = 1, #actors do
    if not actors[i].gone then st_tick(actors[i], st_hurt_actor, st_turn_actor) end
  end
end

-- ---- effects playing ----------------------------------------------------------------------------------
local function fx_life(r)
  local n = (r.frames or 0); if n < 1 then n = 1 end
  local sp = (r.spd_frame or 0); if sp < 1 then sp = 4 end
  local lo = (r.loops or 0); if lo < 1 then lo = 1 end
  return n * sp * lo
end

-- An effect that hurts does it once, on the frame it appears, to everything inside its radius. Damage
-- every frame would turn a one-second explosion into sixty of them.
local function update_fx()
  for i = #fx, 1, -1 do
    local e = fx[i]
    local r = D.effects and D.effects[e.id + 1]
    if not r then
      table.remove(fx, i)
    else
      e.t = e.t + 1
      if not e.hit and (r.damage or 0) > 0 then
        e.hit = true
        local rad = r.radius or 0; if rad < 1 then rad = 1 end
        rad = rad * TILE
        for j = 1, #actors do
          local a = actors[j]
          if not a.dead then
            local dx, dy = a.x - e.x, a.y - e.y
            if dx * dx + dy * dy <= rad * rad then
              hit_actor(a, r.damage, 0, 0, 0)
              if r.applies then st_add(a, r.applies) end
            end
          end
        end
        local dx, dy = player.x - e.x, player.y - e.y
        if dx * dx + dy * dy <= rad * rad then
          hurt_player(r.damage, e.x, e.y)
          if r.applies then st_add(player, r.applies) end
        end
      end
      if e.t >= fx_life(r) then table.remove(fx, i) end
    end
  end
end

local function draw_fx(above)
  for i = 1, #fx do
    local e = fx[i]
    local r = D.effects and D.effects[e.id + 1]
    if r and r.sprite then
      local up = (r.above or 0) ~= 0
      if up == above then
        local n = (r.frames or 0); if n < 1 then n = 1 end
        local sp = (r.spd_frame or 0); if sp < 1 then sp = 4 end
        local half = spr_size(r.sprite) // 2
        draw_sprite(r.sprite, (e.t // sp) % n, e.x // 1 - half, e.y // 1 - half, r.pal or 0)
      end
    end
  end
end

function load_map()
  local m = map_load(map_i)
  if not m then return end
  load_ground(m)
  over = (m.over[1] or "") .. (m.over[2] or "")
  spawn_actors(m)
  fired = {}
  U.trig_prev, U.deaths = {}, {}
  U.trig_var = {}
  for k = 1, #(D.vars or {}) do U.trig_var[k] = vars[k] or 0 end
end

function _init()
  -- The frame rate setting never reached the console: every game ran at 60 whatever it said.
  if (D.game.fps or 1) == 0 then setfps(30) else setfps(60) end
  meter_setup()
  map_i = (D.game.start_map or 0) + 1
  if not D.maps[map_i] then map_i = 1 end
  load_map()
  -- The cart leaves a zero out to save room, and the engine reads a missing field as zero. These
  -- two read it as two, so a game could not begin at the top-left corner of its first map: 0 went
  -- in and the player came out at 2,2. It also made "start a test run here" impossible at 0,0.
  player.x, player.y = (D.game.start_x or 0) * TILE, (D.game.start_y or 0) * TILE
  player.max_hp = D.game.max_hp or 0
  if player.max_hp < 1 then player.max_hp = 6 end
  player.hp     = player.max_hp
  player.inv_t, player.atk_t, player.swing = 0, 0, 0
  player.kx, player.ky, player.xp = 0, 0, 0
  player.dead, player.dead_t, player.deaths = false, 0, 0
  player.level = 1
  player.weapon = (D.weapons and #D.weapons > 0) and 1 or 0    -- the first weapon, until you can choose
  player.sx, player.sy = player.x, player.y                   -- where this map started, for respawning
  player.st, player.slot = nil, 1
  player.crouching = false
  player.on_ground, player.coyote_t, player.air_jumps, player.jump_v = false, 0, 0, 0
  inv, quests, kills, vars, fired, fired_ever = {}, {}, {}, {}, {}, {}
  U.trig_prev, U.trig_var, U.deaths = {}, {}, {}
  U.quest_t, U.standing = {}, {}
  fx, acts_q, U.acts_wait, U.shake_t, cam_at, cam_hold = {}, {}, 0, 0, nil, 0
  shop, U.game_over, say, ask, talk_q, U.shop_after_talk = nil, false, nil, nil, {}, nil
  U.craft_open, U.known, U.plants, U.riding = false, {}, {}, nil
  U.log_open = false
  U.wipe_t, U.light_t = 0, 0
  U.load_binds()
  while #waiting > 0 do table.remove(waiting) end
  while #shots > 0 do table.remove(shots) end
  player.mag = 0
  if resume_save then resume_save() end        -- a cart that saves comes back where it left off
  if D.game.music_on == 1 then music(0) end
end

-- What happens when you die. The editor has always offered four answers and the game had none of
-- them: you simply stopped moving for ever.
-- ---- talking ------------------------------------------------------------------------------------------
-- A line of dialogue is not a string drawn once. It wraps to the box, arrives at the speed the game
-- settings asked for, pages when it does not fit, names whoever is speaking and shows their face. The
-- action queue waits the whole time, so a conversation is a conversation rather than a flicker.
local SAY_LINES = 3

-- The box is drawn with nine cells the author can replace: four corners, four edges and a middle that
-- tiles. With none chosen it falls back to a plain filled rectangle, so a game works before anyone has
-- drawn a frame for it.
local function frame_art()
  local F = D.frame
  if F and #F >= 9 and (F[1] or 0) > 0 then return F, D.frame_pal or 0 end
end

local function draw_frame(x0, y0, x1, y1)
  local F, p = frame_art()
  if not F then
    palette(D.ui_pal)
    rectfill(x0, y0, x1, y1, 1)
    rect(x0, y0, x1, y1, 4)
    return
  end
  local xr, yb = x1 - TILE + 1, y1 - TILE + 1
  for y = y0 + TILE, yb - 1, TILE do
    for x = x0 + TILE, xr - 1, TILE do spr(F[5], x, y, 1, 1, false, false, p) end
  end
  for x = x0 + TILE, xr - 1, TILE do
    spr(F[2], x, y0, 1, 1, false, false, p)
    spr(F[8], x, yb, 1, 1, false, false, p)
  end
  for y = y0 + TILE, yb - 1, TILE do
    spr(F[4], x0, y, 1, 1, false, false, p)
    spr(F[6], xr, y, 1, 1, false, false, p)
  end
  spr(F[1], x0, y0,  1, 1, false, false, p)
  spr(F[3], xr, y0,  1, 1, false, false, p)
  spr(F[7], x0, yb,  1, 1, false, false, p)
  spr(F[9], xr, yb,  1, 1, false, false, p)
end
local SPEED = { [0] = 0.25, 0.5, 1.5, 999 }    -- slow, normal, fast, instant: characters a frame

local function say_wrap(s, w)
  local lines = {}
  for para in string.gmatch(s .. "\n", "([^\n]*)\n") do
    if para == "" then
      lines[#lines + 1] = ""
    else
      local line = ""
      for word in string.gmatch(para, "%S+") do
        local try = line == "" and word or (line .. " " .. word)
        if textw(try) > w and line ~= "" then
          lines[#lines + 1] = line
          line = word
        else
          line = try
        end
      end
      if line ~= "" then lines[#lines + 1] = line end
    end
  end
  return lines
end

local function say_open(s, who)
  if not s or s == "" then return end
  local box = SW - 12
  if who then box = box - 28 end                 -- room for the face
  say = { lines = say_wrap(s, box), page = 0, shown = 0, who = who }
  say.pages = (#say.lines + SAY_LINES - 1) // SAY_LINES
  if say.pages < 1 then say.pages = 1 end
end

local function say_page_len()
  local n = 0
  for i = say.page * SAY_LINES + 1, math.min((say.page + 1) * SAY_LINES, #say.lines) do
    n = n + #say.lines[i] + 1
  end
  return n
end

-- A question is the last page of a conversation: the words stay up, the answers are listed under
-- them, and whichever one is chosen runs its action. Without this an NPC can only ever be a signpost.
local function ask_open(c)
  local list = {}
  for i = 1, 3 do
    local t = c["ans" .. i]
    if t and t ~= "" then list[#list + 1] = { text = t, act = c["act" .. i] } end
  end
  if #list == 0 then return false end
  say_open(c.question ~= "" and c.question or " ", nil)
  ask = { list = list, sel = 1 }
  return true
end

local function update_ask()
  local n = #ask.list
  if btnp(UP)   then ask.sel = ask.sel > 1 and ask.sel - 1 or n end
  if btnp(DOWN) then ask.sel = ask.sel < n and ask.sel + 1 or 1 end
  if btnp(A) then
    local pick = ask.list[ask.sel]
    ask, say = nil, nil
    if pick and pick.act then acts_q[#acts_q + 1] = { id = pick.act, t = nil } end
  end
end

local function update_say()
  -- the words first, then the answers once they have all arrived
  if ask and say and say.shown >= say_page_len() then return update_ask() end
  local all = say_page_len()
  say.shown = say.shown + (SPEED[D.game.text_speed or 1] or 0.5)
  if say.shown > all then say.shown = all end
  if btnp(A) then
    if say.shown < all then
      say.shown = all                            -- A once to skip the typing
    elseif say.page + 1 < say.pages then
      say.page, say.shown = say.page + 1, 0      -- again for the next page
    elseif ask then
      -- the question itself is read like any other page; the answers come next
    elseif U.shop_after_talk then
      shop = { who = U.shop_after_talk, sel = 1 }
      U.shop_after_talk, say = nil, nil
      player.locked = true
    elseif #talk_q > 0 then
      local nxt = table.remove(talk_q, 1)        -- the next box of the same conversation
      if nxt.ask then ask_open(nxt.ask) else say_open(nxt.text, nxt.who) end
    else
      say = nil                                  -- and again to close it, letting the queue move on
    end
  end
end

local function draw_say()
  local line_h = fontline() + 2
  local h = SAY_LINES * line_h + 8
  local y0 = SH - h - 2
  local x0 = 2
  palette(D.ui_pal)
  draw_frame(x0, y0, SW - 3, SH - 3)
  local tx = x0 + 4
  local who = say.who and D.npcs and D.npcs[say.who + 1]
  if who then
    local face = who.spr_talk or who.sprite
    local fw = spr_size(face)
    if face then draw_sprite(face, 0, x0 + 3, y0 + 3, who.pal or 0) end
    tx = x0 + 4 + fw + 2
    -- The name sits on the top edge of the box with its own little plate behind it. Drawn straight
    -- onto the world it was unreadable over anything but flat ground.
    if who.name then
      local nw, nh = textw(who.name) + 6, fontline() + 2
      local nx = x0 + 6
      rectfill(nx, y0 - nh, nx + nw, y0, 1)
      rect(nx, y0 - nh, nx + nw, y0, 4)
      text(who.name, nx + 3, y0 - nh + 1, 5)
    end
  end
  -- the characters that have arrived so far, counted across the page's lines
  local left = say.shown // 1
  for i = 0, SAY_LINES - 1 do
    local l = say.lines[say.page * SAY_LINES + i + 1]
    if not l then break end
    if left <= 0 then break end
    local part = #l <= left and l or string.sub(l, 1, left)
    text(part, tx, y0 + 4 + i * line_h, 5)
    left = left - #l - 1
  end
  -- the answers, once the question has finished arriving
  if ask and say.shown >= say_page_len() then
    local n = #ask.list
    local ah = n * line_h + 6
    local ay = y0 - ah - 2
    local aw = 0
    for i = 1, n do
      local w = textw(ask.list[i].text)
      if w > aw then aw = w end
    end
    aw = aw + 20
    if aw > SW - 8 then aw = SW - 8 end
    local axx = SW - aw - 4
    draw_frame(axx, ay, axx + aw, ay + ah)
    for i = 1, n do
      local ly = ay + 3 + (i - 1) * line_h
      if i == ask.sel then text(">", axx + 4, ly, 4) end
      text(ask.list[i].text, axx + 12, ly, 5)
    end
    return
  end
  -- the little nudge that says there is more, once the page has finished arriving
  if say.shown >= say_page_len() and (frame_t // 20) % 2 == 0 then
    text(say.page + 1 < say.pages and "..." or "*", SW - 14, SH - 10, 4)
  end
end

-- ---- levels -------------------------------------------------------------------------------------------
-- XP was counted and thrown away: the settings offered a maximum level and a curve and nothing ever
-- levelled. The curve says how much steeper each level is than the last.
local function xp_for(level)
  local curve = D.game.xp_curve or 0
  local step = curve == 2 and 2.0 or (curve == 1 and 1.5 or 1.0)
  local need, total = 10, 0
  for _ = 2, level do
    total = total + need
    need = need * step // 1
  end
  return total
end

local function check_level()
  local g = D.game
  if (g.xp_on or 0) == 0 then return end
  local most = g.max_level or 0
  if most < 1 then most = 1 end
  local lv = player.level or 0; if lv < 1 then lv = 1 end
  while lv < most and (player.xp or 0) >= xp_for(lv + 1) do
    lv = lv + 1
    -- a level is worth something: two more health, filled up
    local mh = player.max_hp or 0; if mh < 1 then mh = 6 end
    player.max_hp = mh + 2
    player.hp = player.max_hp
    U.msg, U.msg_t = "LEVEL " .. lv, 120
  end
  player.level = lv
end

-- ---- triggers and actions -----------------------------------------------------------------------------
-- Actions run from a queue, one trigger's worth at a time, because some of them take time: "Wait" holds
-- the queue for a number of frames and "Show some words" holds it until the box goes away. Running them
-- all in one frame, which is what happened before, made a conversation a single flicker.
local function spawn_at(k, id, tx, ty, many)
  for _ = 1, (many or 1) do
    local a = {
      w = { k = k, id = id, x = tx, y = ty, pal = 0, face = 2, act = nil },
      x = tx * TILE + rnd(TILE * 2) - TILE, y = ty * TILE + rnd(TILE * 2) - TILE,
      hx = tx * TILE, hy = ty * TILE,
      face = 2, frame = 0, t = 0, dir = 1, awake = true,
      kx = 0, ky = 0, hurt_t = 0, swing = 0, cool = 0,
      dead = false, death_t = 0, gone = false,
    }
    local e = arec(a)
    local ahp = e and (e.hp or 0) or 0; if ahp < 1 then ahp = 1 end
    a.hp = ahp
    actors[#actors + 1] = a
  end
end

local function quest_rec(id) return D.quests and D.quests[id + 1] end

local function quest_start(id)
  local r = quest_rec(id)
  if not r or quests[id] then return end
  if (r.kind or 0) == 4 then U.quest_t[id] = 0                 -- survive: count up
  elseif (r.time_limit or 0) > 0 then U.quest_t[id] = r.time_limit * 60 end
  if r.needs and (quests[r.needs] or 0) < 2 then return end   -- its prerequisite is not done
  quests[id] = 1                                                          -- 1 taken on, 2 finished
  kills[id] = 0
end

local function quest_finish(id)
  local r = quest_rec(id)
  if not r or quests[id] == 2 then return end
  quests[id] = 2
  U.quest_t[id] = nil
  if r.faction and (r.standing or 0) ~= 0 then
    U.standing[r.faction] = (U.standing[r.faction] or 0) + r.standing
  end
  if r.reward_item then
    local rc = r.reward_count or 0; if rc < 1 then rc = 1 end
    inv_add(r.reward_item, rc)
  end
  if (r.reward_xp or 0) > 0 then player.xp = (player.xp or 0) + r.reward_xp end
  if r.target_item and (r.count or 0) > 0 then inv_remove(r.target_item, r.count) end
  U.msg, U.msg_t = (r.name or "Done") .. " - done", 120
end

-- A kill quest counts kills; a fetch quest counts what you are carrying. Both numbers were in the
-- editor and neither was ever counted, so a quest could be taken on and never finished.
function on_kill(a)
  if a.w.k ~= 0 then return end                 -- only enemies count towards a kill quest
  for id, state in pairs(quests) do
    if state == 1 then
      local r = quest_rec(id)
      if r and r.target_enemy == a.w.id then
        kills[id] = (kills[id] or 0) + 1
        local need = r.count or 0; if need < 1 then need = 1 end
        if kills[id] >= need then quest_finish(id) end
      end
    end
  end
end

-- A quest with a time limit has to be able to run out of it.
-- Every kind of quest the editor offers, checked where it can be. Fetch and Kill were the only two
-- that counted anything; Reach a place, Talk to someone, Survive for a time and Escort someone were
-- choices in a dropdown and nothing else.
local function quests_check(ev, arg)
  for id, state in pairs(quests) do
    if state == 1 then
      local r = quest_rec(id)
      if r then
        local k = r.kind or 0
        if k == 0 and ev == "item" then
          local need = r.count or 0; if need < 1 then need = 1 end
          if r.target_item and inv_count(r.target_item) >= need then quest_finish(id) end
        elseif k == 2 and ev == "move" then
          if (r.target_map or 0) == map_i - 1 then
            local dx = player.x // TILE - (r.target_x or 0)
            local dy = player.y // TILE - (r.target_y or 0)
            if dx * dx + dy * dy <= 4 then quest_finish(id) end
          end
        elseif k == 3 and ev == "talk" then
          if r.target_npc == arg then quest_finish(id) end
        elseif k == 4 and ev == "tick" then
          -- survive: the clock counts up rather than running out
          U.quest_t[id] = (U.quest_t[id] or 0) + 1
          if U.quest_t[id] >= (r.time_limit or 60) * 60 then quest_finish(id) end
        elseif k == 5 and ev == "escort" then
          if r.target_npc == arg then quest_finish(id) end
        end
      end
    end
  end
end

local function quests_tick()
  quests_check("tick")
  quests_check("move")
  for id, left in pairs(U.quest_t) do
    local r = quest_rec(id)
    if quests[id] == 1 and r and (r.kind or 0) ~= 4 then
      local n = left - 1
      if n <= 0 then
        U.quest_t[id] = nil
        quests[id] = nil                      -- failed: it can be taken on again
        U.msg, U.msg_t = "OUT OF TIME", 120
      else
        U.quest_t[id] = n
      end
    end
  end
end

local function quests_check_items() quests_check("item") end

local function remove_here(t)
  if not t then return end
  for i = #actors, 1, -1 do
    local a = actors[i]
    local tx, ty = a.x // TILE, a.y // TILE
    if tx >= t.x and tx < t.x + t.w and ty >= t.y and ty < t.y + t.h then table.remove(actors, i) end
  end
  for i = #drops, 1, -1 do
    local tx, ty = drops[i].x // TILE, drops[i].y // TILE
    if tx >= t.x and tx < t.x + t.w and ty >= t.y and ty < t.y + t.h then table.remove(drops, i) end
  end
end

-- ---- people -------------------------------------------------------------------------------------------
-- What a person IS, rather than a thing standing in a room. Role, routine, where they live and what
-- they say were all in the editor and none of it was read: every NPC stood exactly where it was put,
-- said nothing, and sold nothing unless a trigger did the work.

-- Where they are, and whether they are here at all. Routines need a day and a night, which the
-- meters brought in.
local function npc_present(a, r)
  if (r.home_map or 0) ~= 0 and r.home_map ~= map_i then return false end
  local sched = r.schedule or 0
  if sched == 3 then return night_now() end            -- only appears at night
  return true
end

local function npc_at_home(a, r)
  local sched = r.schedule or 0
  if sched == 0 then return false end                   -- always in the same place anyway
  if (sched == 1 or sched == 2) and night_now() then return true end
  return false
end

-- Talking to somebody. A is the button, as everywhere else; whoever you are facing and close to
-- answers according to what they are.
function npc_talk(a, r)
  if r.gives and (quests[r.gives] or 0) == 0 then quest_start(r.gives) end
  quests_check("talk", a.w.id)

  local role = r.role or 0
  local shopkeeper = role == 1 or role == 2 or (r.trades or 0) ~= 0
  -- a gun for hire, or somebody who simply comes along
  if (role == 4 or role == 5) and not a.ally then
    if ally_hire(a, r) then
      say_open((r.greeting and r.greeting ~= "") and r.greeting or "Lead on.", a.w.id)
    else
      say_open("Not for that, no.", a.w.id)
    end
    return
  end
  if role == 6 then                                     -- a healer puts you right
    player.hp = player.max_hp
    say_open(r.greeting ~= "" and r.greeting or "You will live.", a.w.id)
    return
  end
  if r.greeting and r.greeting ~= "" then
    say_open(r.greeting, a.w.id)
    if shopkeeper then U.shop_after_talk = a.w.id end     -- the shop opens once the words are read
  elseif shopkeeper then
    shop = { who = a.w.id, sel = 1 }
    player.locked = true
  end
end

-- Whoever is in front of the player and near enough to hear them.
function npc_in_front()
  local fx, fy = 0, 0
  if player.face == 0 then fy = -1 elseif player.face == 1 then fx = 1
  elseif player.face == 2 then fy = 1 else fx = -1 end
  for i = 1, #actors do
    local a = actors[i]
    if a.w.k == 1 and not a.dead and not a.gone then
      local r = arec(a)
      if r and (r.mood or 0) ~= 5 then                  -- 5 is Silent
        local dx = (a.x + TILE / 2) - (player.x + TILE / 2)
        local dy = (a.y + TILE / 2) - (player.y + TILE / 2)
        local d = math.sqrt(dx * dx + dy * dy)
        if d < TILE * 1.6 and (d < TILE or (dx * fx + dy * fy) > 0) then return a, r end
      end
    end
  end
end

-- A person walking their routine: home at night if that is what they do, and standing still if they
-- are asleep.
function update_npcs()
  for i = 1, #actors do
    local a = actors[i]
    if a.w.k == 1 and not a.dead and not a.gone then
      local r = arec(a)
      if r and not a.ally then
        a.hidden = not npc_present(a, r)
        if not a.hidden and npc_at_home(a, r) then
          local sched = r.schedule or 0
          local dx, dy = a.hx - a.x, a.hy - a.y
          local d = math.sqrt(dx * dx + dy * dy)
          if d > 2 then
            local sp = 0.4 * TILE / 8
            local nx, ny = a.x + dx / d * sp, a.y + dy / d * sp
            if free_box(nx // 1, a.y // 1, TILE, TILE) then a.x = nx end
            if free_box(a.x // 1, ny // 1, TILE, TILE) then a.y = ny end
            a.face = math.abs(dx) > math.abs(dy) and (dx > 0 and 1 or 3) or (dy > 0 and 2 or 0)
            a.moving = true
          else
            a.moving = false
            a.asleep = (sched == 2)                     -- works by day, sleeps at night
          end
        else
          a.asleep = false
        end
      end
    end
  end
end

-- ---- people who come with you ---------------------------------------------------------------------
-- Hiring, loyalty, how they fight and whether they can be U.picked back up were all in the editor and
-- an NPC marked "Joins you as an ally" stood exactly where it was put.
function ally_hire(a, r)
  local cost = r.hire_cost or 0
  local money = D.game.money_item
  if r.hire_item then
    if inv_count(r.hire_item) <= 0 then return false end
    inv_remove(r.hire_item, 1)
  elseif cost > 0 then
    if not money or inv_count(money) < cost then return false end
    inv_remove(money, cost)
  end
  a.ally = true
  a.awake = true
  return true
end

-- An ally walks with you and fights the way their record says.
function update_allies()
  for i = 1, #actors do
    local a = actors[i]
    if a.ally and not a.dead and not a.gone then
      local r = arec(a)
      if r then
        -- they leave if the faction they belong to thinks too little of you
        if r.faction and (r.loyalty or 0) ~= 0 and fac_mood(r.faction) * 25 < r.loyalty then
          a.ally = false
        end
        local style = r.ally_style or 0
        local dx, dy = player.x - a.x, player.y - a.y
        local d = math.sqrt(dx * dx + dy * dy)
        local keep = (style == 1) and TILE * 3 or TILE * 1.5
        if style <= 1 and d > keep then                -- follows, close or hanging back
          local sp = 0.9 * TILE / 8
          local nx, ny = a.x + dx / d * sp, a.y + dy / d * sp
          if free_box(nx // 1, a.y // 1, TILE, TILE) then a.x = nx end
          if free_box(a.x // 1, ny // 1, TILE, TILE) then a.y = ny end
          a.face = math.abs(dx) > math.abs(dy) and (dx > 0 and 1 or 3) or (dy > 0 and 2 or 0)
          a.moving = true
        else
          a.moving = false
        end

        -- and they take a swing at whatever is near, if that is their style
        if style ~= 2 and style ~= 5 then
          a.cool = (a.cool or 0) - 1
          if a.cool <= 0 then
            local w = r.ally_weapon and D.weapons and D.weapons[r.ally_weapon + 1]
            local reach = (w and w.range or 1.2) * TILE
            local dmg = (w and w.damage or r.damage or 1)
            for j = 1, #actors do
              local b = actors[j]
              if b.w.k == 0 and not b.dead and not b.gone then
                local bx, by = b.x - a.x, b.y - a.y
                if bx * bx + by * by <= reach * reach then
                  a.cool = (w and w.rate or 40)
                  a.swing = 10
                  local u = math.sqrt(bx * bx + by * by)
                  hit_actor(b, dmg, u > 0 and bx / u or 0, u > 0 and by / u or 0, w and w.knockback or 0)
                  break
                end
              end
            end
          end
        end
      end
    end
  end
end

local save_game                 -- defined with the rest of the saving, below

-- "Only if": something in your pockets, or a variable that has reached some value. A trigger asks it
-- about whether to run at all; a step asks the same question about itself, which is what lets one
-- list of steps say two different things without ceasing to be a list you read from the top.
local VOP = {
  [0] = function(v, w) return v == w end,
  [1] = function(v, w) return v ~= w end,
  [2] = function(v, w) return v >  w end,
  [3] = function(v, w) return v <  w end,
  [4] = function(v, w) return v >= w end,
}

local function cond_ok(item, var, op, val)
  if item and inv_count(item) <= 0 then return false end
  if var then
    local f = VOP[op or 0] or VOP[0]
    if not f(vars[var + 1] or 0, val or 0) then return false end
  end
  return true
end

local function do_action(a, t)
  if not cond_ok(a.only_item, a.only_var, a.only_var_op, a.only_var_val) then return end
  local w = a.what or 0
  if w == 1 then
    say_open(a.text, a.npc)
  elseif w == 2 then if a.item then local c = a.count or 0; if c < 1 then c = 1 end; inv_add(a.item, c) end
  elseif w == 3 then if a.item then local c = a.count or 0; if c < 1 then c = 1 end; inv_remove(a.item, c) end
  elseif w == 4 then if a.meter then meter_add(a.meter + 1, a.amount or 0) end
  elseif w == 5 then if a.status then st_add(player, a.status) end
  elseif w == 6 then if a.status then st_clear(player, a.status) end
  elseif w == 7 then if a.var then var_set(a.var + 1, a.var_val or 0) end
  elseif w == 8 then
    if a.var then var_set(a.var + 1, (vars[a.var + 1] or 0) + (a.var_val or 0)) end
  elseif w == 9  then if a.sound then sfx(a.sound) end
  elseif w == 10 then if a.music then music(a.music) end
  elseif w == 11 then music(-1)
  elseif w == 12 then
    local x, y = player.x, player.y
    if t then x, y = (t.x + t.w / 2) * TILE, (t.y + t.h / 2) * TILE end
    if a.effect then fx_spawn(a.effect, x, y) end
  elseif w == 13 or w == 14 then
    local tx, ty = player.x // TILE, player.y // TILE
    if t then tx, ty = t.x + t.w // 2, t.y + t.h // 2 end
    local many = a.amount2 or 0; if many < 1 then many = 1 end
    if w == 13 then
      if a.enemy then spawn_at(0, a.enemy, tx, ty, many) end
    elseif a.spawn_npc then spawn_at(1, a.spawn_npc, tx, ty, many) end
  elseif w == 15 then remove_here(t)
  elseif w == 16 then
    map_i = (a.target_map or 0) + 1
    if not D.maps[map_i] then map_i = 1 end
    player.x, player.y = (a.tx or 0) * TILE, (a.ty or 0) * TILE
    load_map()
    -- How it changes. Fade, wipe and push were all offered and all came out as a hard cut.
    local tr = a.transition
    if tr == nil then tr = D.game.transition or 0 end
    if tr > 0 then U.wipe_mode, U.wipe_t = tr, 20 end
  elseif w == 17 then
    cam_at = { x = (a.cam_x or 0) * TILE, y = (a.cam_y or 0) * TILE }
    cam_hold = a.frames or 60
  elseif w == 18 then U.shake_amp, U.shake_t = a.shake or 4, a.frames or 20
  elseif w == 19 then player.locked = true
  elseif w == 20 then player.locked = false
  elseif w == 21 then U.acts_wait = a.frames or 60
  elseif w == 22 then if a.quest then quest_start(a.quest) end
  elseif w == 23 then if a.quest then quest_finish(a.quest) end
  elseif w == 24 then
    if a.who then shop = { who = a.who, sel = 1 } player.locked = true end
  elseif w == 28 then
    -- Stop here. Everything still queued for this trigger is dropped, which with "Only if" above
    -- gives you the other half of a fork: do these, and if such-and-such, go no further.
    for i = #acts_q, 1, -1 do table.remove(acts_q, i) end
  elseif w == 25 then if save_game then save_game() end
  elseif w == 26 then U.game_over = true
  elseif w == 27 then
    -- Every box of the conversation, one after another. One trigger slot, one thing to edit.
    local c = a.talk and D.talks and D.talks[a.talk + 1]
    if c then
      talk_q = {}
      local first
      for i = 1, 6 do
        local line = c["line" .. i]
        if line and line ~= "" then
          if first then talk_q[#talk_q + 1] = { text = line, who = c["who" .. i] }
          else first = { text = line, who = c["who" .. i] } end
        end
      end
      if first then
        say_open(first.text, first.who)
        if (c.ask or 0) ~= 0 then talk_q[#talk_q + 1] = { ask = c } end
      elseif (c.ask or 0) ~= 0 then
        ask_open(c)
      end
    end
  end
end

local function run_trigger(t)
  for _, id in ipairs(t.acts) do acts_q[#acts_q + 1] = { id = id, t = t } end
end

local function pump_actions()
  if say then return end                                -- a conversation holds everything behind it
  if U.acts_wait > 0 then
    U.acts_wait = U.acts_wait - 1
    if U.acts_wait > 0 then return end
  end
  while #acts_q > 0 do
    local it = table.remove(acts_q, 1)
    local a = D.actions and D.actions[it.id + 1]
    if a then do_action(a, it.t) end
    if say or U.acts_wait > 0 then return end             -- that one takes time; the rest can queue
  end
end

local function trigger_allowed(t)
  return cond_ok(t.needs_item, t.needs_var, t.needs_var_op, t.needs_var_val)
end

-- Who can set it off. Only the player could, whatever the editor said, so a pressure plate an enemy
-- was meant to stand on never went off.
local function who_inside(t, kinds)
  for i = 1, #actors do
    local a = actors[i]
    if not a.dead and not a.gone then
      local ax, ay = a.x // TILE, a.y // TILE
      if ax >= t.x and ax < t.x + t.w and ay >= t.y and ay < t.y + t.h then
        if kinds == nil or kinds == a.w.k then return true end
      end
    end
  end
  return false
end

local function update_waiting()
  for i = #waiting, 1, -1 do
    waiting[i].left = waiting[i].left - 1
    if waiting[i].left <= 0 then
      run_trigger(waiting[i].t)
      table.remove(waiting, i)
    end
  end
end

local function update_triggers()
  local px, py = player.x // TILE, player.y // TILE
  -- "A variable changes": compare this frame's game variables with the last frame's.
  local var_changed = false
  for k = 1, #(D.vars or {}) do
    local v = vars[k] or 0
    if (U.trig_var[k] or 0) ~= v then var_changed = true end
    U.trig_var[k] = v
  end
  for i, t in ipairs(D.triggers) do
    if t.map == map_i - 1 then
      local by = t.by_who or 0
      local inside = false
      if by == 0 then
        inside = px >= t.x and px < t.x + t.w and py >= t.y and py < t.y + t.h
      elseif by == 1 then
        inside = (px >= t.x and px < t.x + t.w and py >= t.y and py < t.y + t.h) or who_inside(t, nil)
      elseif by == 2 then inside = who_inside(t, 1)      -- only an ally
      else inside = who_inside(t, 0) end                 -- only an enemy
      local when = t.when or 0
      local was = U.trig_prev[i]
      local go = false
      -- The editor's eight When labels, in its own order. The engine used to read only four
      -- values with different meanings: 1 was button press, 2 was map start and 3 was the timer.
      if when == 0 then go = inside                            -- The player steps in
      elseif when == 1 then go = was and not inside            -- The player leaves
      elseif when == 2 then go = inside and btnp(A)            -- The player presses the button here
      elseif when == 3 then go = true                          -- The map starts (once until it has fired)
      elseif when == 4 then                                    -- A timer, over and over
        local ev = t.every_sec or 0; if ev < 1 then ev = 1 end
        local every = ev * 60
        go = (frame_t % every) == 0
      elseif when == 5 then go = var_changed                   -- A variable changes
      elseif when == 6 then                                    -- An actor here dies
        for d = 1, #U.deaths do
          local e = U.deaths[d]
          if e.x >= t.x and e.x < t.x + t.w and e.y >= t.y and e.y < t.y + t.h then
            if by == 0 or by == 1 or (by == 2 and e.k == 1) or (by == 3 and e.k == 0) then
              go = true; break
            end
          end
        end
      elseif when == 7 then go = inside                        -- The player touches it
      end
      U.trig_prev[i] = inside
      if go and not trigger_allowed(t) then go = false end
      -- How often it may go off. These four used to come out as two: "every time" and "while inside"
      -- both fired on every single frame you stood in the box, so one step into a room full of words
      -- queued the same line sixty times a second.
      --   0 once ever - never again, not even on a later visit to the map
      --   1 once each visit - again when the map is loaded afresh
      --   2 every time - again each time you step back in
      --   3 while inside - every frame you are in it
      local rp = t.repeats or 0
      local latched = (rp == 0 and fired_ever[i]) or (rp ~= 0 and rp ~= 3 and fired[i])
      if rp == 2 and not inside then fired[i] = false end
      if go and not latched then
        if rp == 0 then fired_ever[i] = true elseif rp ~= 3 then fired[i] = true end
        -- "Wait first" held nothing back before: a trigger meant to pause a beat fired at once
        if (t.delay or 0) > 0 then
          waiting[#waiting + 1] = { t = t, left = t.delay }
        else
          run_trigger(t)
        end
      end
    end
  end
  U.deaths = {}
end

-- ---- making things and growing things ----------------------------------------------------------------
-- The CRAFTING and FARMING tabs produced records nothing read: a recipe could not be made and a seed
-- could not be planted.
local function recipe_rec(i) return D.recipes and D.recipes[i + 1] end

-- An item can teach a recipe, which the "Taught by item" field has always offered.
function learn_from(item)
  local any = false
  for i = 0, #(D.recipes or {}) - 1 do
    local r = recipe_rec(i)
    if r and r.taught_by == item and not U.known[i] then
      U.known[i], any = true, true
      U.msg, U.msg_t = "LEARNED", 60
    end
  end
  return any
end

-- Which crop this item is the seed for, if any.
function seed_crop(item)
  for i = 0, #(D.crops or {}) - 1 do
    local c = D.crops[i + 1]
    if c and c.seed == item then return i end
  end
end

local function recipe_known(i, r)
  return (r.known or 0) ~= 0 or U.known[i]
end

-- Everything you could make right now, at the station you are standing at.
local function recipe_can(r)
  for k = 1, 4 do
    local it, n = r["in" .. k], r["n" .. k] or 0
    if n < 1 then n = 1 end
    if it and inv_count(it) < n then return false end
  end
  return true
end

local function recipe_make(i)
  local r = recipe_rec(i)
  if not r or not recipe_can(r) then return false end
  for k = 1, 4 do
    local it, n = r["in" .. k], r["n" .. k] or 0
    if n < 1 then n = 1 end
    if it then inv_remove(it, n) end
  end
  if r.out_item then
    local oc = r.out_count or 0; if oc < 1 then oc = 1 end
    inv_add(r.out_item, oc)
  end
  -- a recipe has no sound field of its own; the item it makes can carry one
  return true
end

function craft_list()
  local l = {}
  for i = 0, #(D.recipes or {}) - 1 do
    local r = recipe_rec(i)
    if r and recipe_known(i, r) then l[#l + 1] = { i = i, r = r } end
  end
  return l
end

local function update_craft()
  local l = craft_list()
  if #l == 0 or btnp(B) then U.craft_open = false return end
  if U.craft_sel > #l then U.craft_sel = #l end
  if btnp(UP)   then U.craft_sel = U.craft_sel > 1 and U.craft_sel - 1 or #l end
  if btnp(DOWN) then U.craft_sel = U.craft_sel < #l and U.craft_sel + 1 or 1 end
  if btnp(A) then recipe_make(l[U.craft_sel].i) end
end

local function draw_craft()
  local l = craft_list()
  palette(D.ui_pal)
  draw_frame(2, 2, SW - 3, SH - 3)
  text("MAKE", 8, 6, 5)
  local y = 6 + fontline() + 4
  for i = 1, #l do
    if y < SH - 12 then
      local r = l[i].r
      local ok = recipe_can(r)
      if i == U.craft_sel then text(">", 6, y, 4) end
      text(r.name or "?", 14, y, ok and 5 or 2)
      y = y + fontline() + 1
    end
  end
  if #l == 0 then text("Nothing you know how to make.", 8, y, 4) end
end

-- Planting. A seed goes in the ground where you stand, and comes up over the days the record asks for.
local function plant_key(tx, ty) return map_i * 100000 + ty * 256 + tx end

function plant_here(crop_id)
  local c = D.crops and D.crops[crop_id + 1]
  if not c then return false end
  local tx, ty = player.x // TILE, player.y // TILE
  local k = plant_key(tx, ty)
  if U.plants[k] then return false end
  U.plants[k] = { crop = crop_id, stage = 0, t = 0, watered = 0, x = tx, y = ty }
  return true
end

local function plants_tick()
  local day = (D.game.day_len or 10) * 60 * 60
  if day < 60 then day = 60 end
  for _, p in pairs(U.plants) do
    local c = D.crops[p.crop + 1]
    if c then
      local stages = c.stages or 0; if stages < 1 then stages = 1 end
      if p.stage < stages then
        -- a crop that needs watering only grows on a day it has been watered
        if (c.water or 0) == 0 or p.watered > 0 then
          p.t = p.t + 1
          local days = c.days or 0; if days < 1 then days = 1 end
          if p.t >= days * day then
            p.t, p.stage = 0, p.stage + 1
            p.watered = 0
          end
        end
      end
    end
  end
end

function plant_at_player()
  local tx, ty = player.x // TILE, player.y // TILE
  return U.plants[plant_key(tx, ty)]
end

function plant_harvest(p)
  local c = D.crops[p.crop + 1]
  if not c then return false end
  local stages = c.stages or 0; if stages < 1 then stages = 1 end
  if p.stage < stages then return false end
  if c.yield then
    local yn = c.yield_n or 0; if yn < 1 then yn = 1 end
    inv_add(c.yield, yn)
  end
  if (c.regrows or 0) ~= 0 then p.stage, p.t = math.max(0, stages - 1), 0
  else U.plants[plant_key(p.x, p.y)] = nil end
  return true
end

local function draw_plants()
  for _, p in pairs(U.plants) do
    local c = D.crops[p.crop + 1]
    if c and c.sprite then
      draw_sprite(c.sprite, p.stage, p.x * TILE, p.y * TILE, c.pal or 0)
    end
  end
end

-- ---- U.riding ------------------------------------------------------------------------------------------
-- A mount could be placed on a map and never ridden: speed, fuel, stamina, what it can cross and what
-- it runs over were all authorable and none of it was read.
function mount_rec(a) return D.mounts and D.mounts[a.w.id + 1] end

function mount_get_on(a)
  local m = mount_rec(a)
  if not m then return false end
  U.riding = a
  a.hidden = true                              -- it is under you now
  player.fuel = m.fuel_max or 0
  player.mstam = m.stamina_max or 0
  return true
end

function mount_get_off()
  if U.riding then U.riding.hidden = false
    U.riding.x, U.riding.y = player.x, player.y
  end
  U.riding = nil
end

-- What a mount refuses to cross. The Blocked by field names it; on foot you are stopped by walls
-- alone, so a boat crossing water is the whole point of the thing.
function mount_blocked(m, px, py)
  local k = kind_at(px // TILE, py // TILE)
  local by = m.blocked_by or 0
  if k == T_SOLID then return true end                         -- a wall is a wall
  if k == T_WATER or k == T_DEEP then
    return (m.crosses_water or 0) == 0                         -- a boat is the whole point of this
  end
  if k == T_SLOW then
    return (m.crosses_rubble or 0) == 0 and by >= 1
  end
  if k == T_DOOR then return by >= 3 end
  return by >= 4 and k ~= T_FLOOR
end

function update_riding()
  if not U.riding then return end
  local m = mount_rec(U.riding)
  if not m then mount_get_off() return end
  U.riding.x, U.riding.y = player.x, player.y

  -- fuel burns while you move, stamina goes while you run and comes back while you stand
  if (m.fuel_on or 0) ~= 0 and player.moving and frame_t % 60 == 0 then
    player.fuel = (player.fuel or 0) - (m.fuel_burn or 1)
    if player.fuel <= 0 then
      player.fuel = 0
      U.msg, U.msg_t = "OUT OF FUEL", 90
      mount_get_off()
      return
    end
  end
  if (m.stamina_on or 0) ~= 0 then
    if player.running then
      player.mstam = (player.mstam or 0) - 1 / 60
      if player.mstam <= 0 then player.mstam = 0 end
    elseif not player.moving then
      player.mstam = math.min(m.stamina_max or 0, (player.mstam or 0) + (m.rest_rate or 1) / 60)
    end
  end

  -- anything it runs over gets hurt, if that is what it does
  if (m.run_over or 0) ~= 0 and player.moving then
    for i = 1, #actors do
      local a = actors[i]
      if a.w.k == 0 and not a.dead and not a.gone and a ~= U.riding then
        local dx, dy = a.x - player.x, a.y - player.y
        if dx * dx + dy * dy < (TILE * 1.2) * (TILE * 1.2) then
          hit_actor(a, m.run_over_damage or 1, 0, 0, 2)
        end
      end
    end
  end
  -- and a loud engine is a dinner bell
  if (D.game.stealth or 0) ~= 0 and player.moving and frame_t % 30 == 0 then
    local loud = (m.noise or 0) * 4
    if loud > 0 then make_noise(loud) end
  end
end

-- Topping the tank up with whatever the mount runs on.
function mount_refuel(item)
  if not U.riding then return false end
  local m = mount_rec(U.riding)
  if not m or (m.fuel_on or 0) == 0 or m.fuel_item ~= item then return false end
  player.fuel = m.fuel_max or 0
  U.msg, U.msg_t = "FUELLED", 60
  return true
end

-- What the mount takes off a hit, and whether you may fire from the saddle.
function mount_armour()
  if not U.riding then return 0 end
  local m = mount_rec(U.riding)
  return m and (m.armour or 0) or 0
end

function mount_lets_you_shoot()
  if not U.riding then return true end
  local m = mount_rec(U.riding)
  return not m or (m.shoot_riding or 0) ~= 0
end

-- Whatever you are standing next to that can be ridden.
function mount_in_front()
  for i = 1, #actors do
    local a = actors[i]
    if a.w.k == 2 and not a.gone and not a.hidden then
      local dx, dy = a.x - player.x, a.y - player.y
      if dx * dx + dy * dy < (TILE * 1.6) * (TILE * 1.6) then return a end
    end
  end
end

-- ---- the quest log ------------------------------------------------------------------------------------
-- START opens it. A quest's Description has never been shown anywhere, so a player could be given
-- three things to do and have no way to find out what they were.
local function quest_line(id, r)
  local k = r.kind or 0
  if k == 1 and (r.count or 0) > 0 then
    return (kills[id] or 0) .. " of " .. r.count
  elseif k == 0 and r.target_item and (r.count or 0) > 0 then
    return inv_count(r.target_item) .. " of " .. r.count
  elseif k == 4 then
    local left = ((r.time_limit or 60) * 60 - (U.quest_t[id] or 0)) // 60
    return left .. "s left"
  elseif U.quest_t[id] and (r.time_limit or 0) > 0 then
    return (U.quest_t[id] // 60) .. "s left"
  end
  return ""
end

local function update_log()
  if (D.game.players_remap or 0) == 0 then return end
  local n = #U.bind_info
  if (U.bind_sel or 0) < 1 then U.bind_sel = 1 end
  if btnp(UP) then U.bind_sel = U.bind_sel > 1 and U.bind_sel - 1 or n end
  if btnp(DOWN) then U.bind_sel = U.bind_sel < n and U.bind_sel + 1 or 1 end
  local d = 0
  if btnp(LEFT) then d = -1 elseif btnp(RIGHT) then d = 1 end
  if d ~= 0 then
    local key = U.bind_info[U.bind_sel][1]
    local cur = U.binds[key]
    local idx = 0
    for i = 0, 7 do if i == cur then idx = i end end
    idx = (idx + d) % 8                        -- players cycle the eight face and direction buttons
    if idx < 0 then idx = idx + 8 end
    U.binds[key] = idx
  end
end

local function draw_log()
  palette(D.ui_pal)
  draw_frame(2, 2, SW - 3, SH - 3)
  text("QUESTS", 8, 6, 5)
  if (D.game.xp_on or 0) ~= 0 then
    local lv = player.level or 0; if lv < 1 then lv = 1 end
    text("LV " .. lv, SW - 40, 6, 4)
  end
  local y = 6 + fontline() + 4
  local n = 0
  for id = 0, #(D.quests or {}) - 1 do
    local st = quests[id]
    if st and y < SH - 14 then
      local r = quest_rec(id)
      if r then
        n = n + 1
        text((st == 2 and "x " or "- ") .. (r.name or "?"), 8, y, st == 2 and 3 or 5)
        local prog = quest_line(id, r)
        if prog ~= "" then text(prog, SW - 50, y, 4) end
        y = y + fontline() + 1
        if st == 1 and r.brief and r.brief ~= "" then
          for _, line in ipairs(say_wrap(r.brief, SW - 24)) do
            if y < SH - 14 then
              text(line, 14, y, 4)
              y = y + fontline()
            end
          end
        end
        y = y + 2
      end
    end
  end
  if n == 0 then text("Nothing yet.", 8, y, 4) end
  if (D.game.players_remap or 0) ~= 0 then
    local cy = SH - 12 - (#U.bind_info + 1) * (fontline() + 1) - 8
    text("CONTROLS", 8, cy, 5)
    for i = 1, #U.bind_info do
      local yy = cy + fontline() + 2 + (i - 1) * (fontline() + 1)
      local on = (U.bind_sel == i)
      text((on and ">" or " ") .. U.bind_info[i][2], 8, yy, on and 4 or 5)
      text(U.btn_label[(U.binds[U.bind_info[i][1]] or 0) + 1] or "?", SW - 48, yy, 4)
    end
    text("UP/DOWN row  LEFT/RIGHT button", 8, SH - 11, 4)
  else
    text("START", SW - 36, SH - 11, 4)
  end
end

-- ---- shops and saving ---------------------------------------------------------------------------------
-- A shop charges in whichever item the game settings nominate as money: caps, scrap, coins. With no
-- money item set there is nothing to pay with, so the shop lists its stock and sells nothing.
local SELLS = { "sells1", "sells2", "sells3", "sells4" }

local function shop_stock(r)
  local l = {}
  for i = 1, #SELLS do
    local id = r[SELLS[i]]
    if id then l[#l + 1] = id end
  end
  return l
end

local function shop_price(r, id)
  local it = D.items and D.items[id + 1]
  local v = it and (it.value or 0) or 0
  local mk = r.markup or 0
  if mk < 1 then mk = 100 end
  local p = (v * mk) // 100
  if p < 1 then p = 1 end
  return p
end

local function update_shop()
  local r = D.npcs and D.npcs[shop.who + 1]
  local stock = r and shop_stock(r) or {}
  if not r or #stock == 0 or btnp(B) then
    shop, player.locked = nil, false
    return
  end
  if btnp(UP)   then shop.sel = shop.sel > 1 and shop.sel - 1 or #stock end
  if btnp(DOWN) then shop.sel = shop.sel < #stock and shop.sel + 1 or 1 end
  if btnp(A) then
    local money = D.game.money_item
    local id = stock[shop.sel]
    local price = shop_price(r, id)
    if money and inv_count(money) >= price then
      if inv_add(id, 1) > 0 then inv_remove(money, price) end
    end
  end
end

local function draw_shop()
  local r = D.npcs and D.npcs[shop.who + 1]
  if not r then return end
  local stock = shop_stock(r)
  local money = D.game.money_item
  local w, h = SW - 16, 18 + #stock * 10
  local x, y = 8, (SH - h) // 2
  palette(D.ui_pal)
  draw_frame(x, y, x + w, y + h)
  text(r.name or "SHOP", x + 4, y + 4, 5)
  if money then
    local mi = D.items and D.items[money + 1]
    text(inv_count(money) .. " " .. ((mi and mi.name) or "?"), x + w - 56, y + 4, 5)
  end
  for i = 1, #stock do
    local it = D.items and D.items[stock[i] + 1]
    local ly = y + 14 + (i - 1) * 10
    if i == shop.sel then rectfill(x + 2, ly - 1, x + w - 2, ly + 7, 2) end
    text((it and it.name) or "?", x + 6, ly, 5)
    text(tostring(shop_price(r, stock[i])), x + w - 24, ly, 5)
  end
end

-- The save is a short line of text, which is all the console gives a cart: what was being carried,
-- where the player stood, and which quests and variables had moved. "MB1" at the front is how a later
-- version will know what it is looking at.
function save_game()
  local t = { "MB1", map_i, player.x // 1, player.y // 1, player.hp // 1,
              player.xp or 0, player.deaths or 0 }
  -- Player-remapped buttons ride in the head so old saves without them still load.
  for i = 1, #U.bind_info do t[#t + 1] = U.binds[U.bind_info[i][1]] end
  local s = table.concat(t, ",") .. "|"
  for i = 1, #inv do s = s .. inv[i].item .. "," .. inv[i].n .. ";" end
  s = s .. "|"
  for id, st in pairs(quests) do s = s .. id .. "," .. st .. ";" end
  s = s .. "|"
  for k, v in pairs(vars) do s = s .. k .. "," .. (v // 1) .. ";" end
  if savedata then savedata(s) end
  U.msg, U.msg_t = "SAVED", 60
end

local function split(s, sep)
  local out = {}
  for part in string.gmatch(s, "([^" .. sep .. "]+)") do out[#out + 1] = part end
  return out
end

function resume_save()
  if not loaddata then return false end
  local s = loaddata()
  if not s or s == "" then return false end
  local part = split(s, "|")
  local head = split(part[1] or "", ",")
  if head[1] ~= "MB1" then return false end
  map_i = tonumber(head[2]) or 0
  if map_i < 1 then map_i = 1 end
  if not D.maps[map_i] then map_i = 1 end
  load_map()
  player.x, player.y = tonumber(head[3]) or 0, tonumber(head[4]) or 0
  player.hp = tonumber(head[5]) or player.hp
  player.xp, player.deaths = tonumber(head[6]) or 0, tonumber(head[7]) or 0
  inv, quests, vars = {}, {}, {}
  for _, e in ipairs(split(part[2] or "", ";")) do
    local kv = split(e, ",")
    if kv[2] then inv[#inv + 1] = { item = tonumber(kv[1]), n = tonumber(kv[2]) } end
  end
  for _, e in ipairs(split(part[3] or "", ";")) do
    local kv = split(e, ",")
    if kv[2] then quests[tonumber(kv[1])] = tonumber(kv[2]) end
  end
  for _, e in ipairs(split(part[4] or "", ";")) do
    local kv = split(e, ",")
    if kv[2] then vars[tonumber(kv[1])] = tonumber(kv[2]) end
  end
  if U.binds then
    for i = 1, #U.bind_info do
      local v = tonumber(head[7 + i])
      if v and v >= 0 and v <= 8 then U.binds[U.bind_info[i][1]] = v end
    end
  end
  return true
end

local function update_death()
  player.dead_t = player.dead_t + 1
  if player.dead_t < 90 then return end          -- a moment and a half to see that it happened
  local g = D.game
  if (g.respawn or 0) == 3 then return end       -- game over: the title screen is not ours to show yet
  if (g.permadeath or 0) ~= 0 then return end
  if (g.respawn or 0) == 0 then
    player.x, player.y = (g.start_x or 0) * TILE, (g.start_y or 0) * TILE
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
  frame_t = frame_t + 1
  -- The end of the game, and a shop, both stop the world: nothing else updates behind them.
  if U.game_over then
    if btnp(START) then U.game_over = false; _init() end
    return
  end
  -- START opens the quest log and closes it again; the world waits while it is open
  if btnp(START) and not say and not shop and not U.craft_open then U.log_open = not U.log_open end
  if U.log_open then update_log() return end
  if U.craft_open then update_craft() return end
  if shop then update_shop() return end
  if say then update_say() end
  -- A box being read holds the world: without this, pressing A to read a line also pressed A at
  -- whoever was standing in front of you, and the conversation started over for ever.
  if not player.locked and not player.dead and not say then update_player() end
  if player.dead then update_death() end
  update_actors()
  update_drops()
  quests_tick()
  plants_tick()
  quests_check_items()
  if U.picked and U.picked.t > 0 then U.picked.t = U.picked.t - 1 end
  meters_tick()
  st_tick_all()
  update_npcs()
  update_allies()
  update_riding()
  check_level()
  update_shots()
  update_fx()
  vars_tick()
  update_triggers()
  update_waiting()
  pump_actions()
  if U.shake_t > 0 then U.shake_t = U.shake_t - 1 end
  if U.noise_t > 0 then U.noise_t = U.noise_t - 1 end
  if U.light_t > 0 then U.light_t = U.light_t - 1 end
  if U.wipe_t > 0 then U.wipe_t = U.wipe_t - 1 end
  if cam_hold > 0 then
    cam_hold = cam_hold - 1
    if cam_hold == 0 then cam_at = nil end
  end
  if U.msg_t > 0 then U.msg_t = U.msg_t - 1 end

  local g = D.game
  local m = cur()
  local fx_, fy_ = player.x, player.y
  if cam_at then fx_, fy_ = cam_at.x, cam_at.y
  elseif (g.deadzone or 0) > 0 then
    -- the camera leaves him alone until he is this far from the middle of it
    local dz = g.deadzone
    local cx, cy = cam.x + SW / 2, cam.y + SH / 2
    local dx, dy = player.x - cx, player.y - cy
    fx_ = cx + (dx >  dz and dx - dz or (dx < -dz and dx + dz or 0))
    fy_ = cy + (dy >  dz and dy - dz or (dy < -dz and dy + dz or 0))
  end
  if g.camera == 0 then                      -- one screen at a time
    cam.x = (fx_ // SW) * SW
    cam.y = (fy_ // SH) * SH
  else
    cam.x = fx_ - SW / 2
    cam.y = fy_ - SH / 2
  end
  local maxx, maxy = m.w * TILE - SW, m.h * TILE - SH
  if cam.x < 0 then cam.x = 0 end
  if cam.y < 0 then cam.y = 0 end
  if maxx > 0 and cam.x > maxx then cam.x = maxx end
  if maxy > 0 and cam.y > maxy then cam.y = maxy end
  if U.shake_t > 0 and U.shake_amp > 0 then
    cam.x = cam.x + rnd(U.shake_amp * 2) - U.shake_amp
    cam.y = cam.y + rnd(U.shake_amp * 2) - U.shake_amp
  end
  camera(cam.x // 1, cam.y // 1)
end

-- The decoration layers: five bytes a decoration - x, y, two bytes of tile, palette - rather than
-- four boxed numbers in an array, which cost about thirteen times as much of the console's heap.
local function draw_sparse(s)
  if not s or #s == 0 then return end
  local x0, y0, x1, y1 = cam.x - 8, cam.y - 8, cam.x + SW + 8, cam.y + SH + 8
  for i = 1, #s - 4, 5 do
    local bx, by, lo, hi, p = string.byte(s, i, i + 4)
    local px, py = bx * TILE, by * TILE
    if px >= x0 and px <= x1 and py >= y0 and py <= y1 then
      spr(lo + hi * 256, px, py, 1, 1, false, false, p)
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
  draw_sparse(cur().detail)

  draw_plants()
  draw_drops()
  draw_fx(false)
  draw_actors()
  draw_shots()

  -- the player, blinking while he cannot be hurt, so the safe moment after a hit is visible
  local pblink = st_flashing(player) and (player.t // 4) % 2 == 1
  if not player.dead and not pblink and (player.inv_t == 0 or (player.inv_t // 3) % 2 == 0) then
    if D.player_spr then
      draw_sprite(D.player_spr, player.face * 4 + player.frame, player.x // 1, player.y // 1, D.player_pal)
    else
      -- Nobody has chosen a player sprite yet. Draw a plain box rather than nothing, so a first
      -- export is something you can walk around instead of an empty map with invisible controls.
      local s = D.psize or 0; if s < 1 then s = 8 end
      rectfill(player.x // 1, player.y // 1, player.x // 1 + s - 1, player.y // 1 + s - 1, 3)
      rect(player.x // 1, player.y // 1, player.x // 1 + s - 1, player.y // 1 + s - 1, 1)
    end
  end

  draw_fx(true)
  draw_sparse(over)

  -- the HUD, which is drawn without the camera
  camera(0, 0)
  draw_hud_health()
  -- A meter is drawn the way the author asked for it. "Drawn as" offered a bar, hearts, pips, a
  -- number or hidden, and every meter in every game came out as a bar.
  for i, m in ipairs(D.meters or {}) do
    local s = meters[i]
    local units = m.units or 0
    if (m.hud or 0) ~= 0 and s and units ~= 4 then         -- 4 is Hidden
      local slot = m.hud_slot or 0
      -- below the hearts, which own the top-left corner
      local bx = (slot == 1 or slot == 3) and (SW - 44) or 3
      local by = 3 + (i - 1) * 9 + ((player.max_hp or 0) > 0 and 10 or 0)
      if slot >= 2 and slot <= 3 then by = SH - 10 - (i - 1) * 9 end
      if slot == 4 then bx, by = player.x // 1 - cam.x + 1, player.y // 1 - cam.y - 6 end
      local shade = m.colour_shade or 0
      if shade < 1 then shade = 4 elseif shade > 5 then shade = 5 end
      palette(m.pal or 0)
      if units == 1 then                                   -- hearts, two points each
        local hv, hn = s.v // 2, (s.max + 1) // 2
        for k = 0, hn - 1 do
          local x = bx + k * 9
          rectfill(x, by, x + 6, by + 6, k < hv and shade or 1)
        end
      elseif units == 2 then                               -- pips
        for k = 0, s.max - 1 do
          local x = bx + k * 4
          rectfill(x, by, x + 2, by + 4, k < s.v and shade or 1)
        end
      elseif units == 3 then                               -- a number
        text((s.v // 1) .. "/" .. (s.max // 1), bx, by, shade)
      else                                                 -- a bar
        local w = (40 * (s.max > 0 and s.v / s.max or 0)) // 1
        rect(bx, by, bx + 40, by + 5, 2)
        if w > 0 then rectfill(bx + 1, by + 1, bx + w, by + 4, shade) end
      end
      if m.icon then draw_sprite(m.icon, 0, bx - 9, by - 1, m.pal or 0) end
    end
  end
  if say then draw_say()
  elseif U.msg_t > 0 and U.msg then
    local w = textw(U.msg) + 8
    palette(D.ui_pal)
    rectfill(SW // 2 - w // 2, 2, SW // 2 + w // 2, fontline() + 6, 1)
    text(U.msg, SW // 2 - w // 2 + 4, 4, 5)
  end
  if U.light_t > 0 then
    -- a light is a wash over the picture for a few frames; the console has no real lighting
    local n = (U.light_amt > 1) and 3 or 1
    for y = (frame_t % 2), SH, 2 do
      if (y // 2) % (5 - n) == 0 then line(0, y, SW, y, 5) end
    end
  end
  -- the change between maps, drawn over everything
  if U.wipe_t > 0 then
    local k = U.wipe_t / 20
    if U.wipe_mode == 1 then                       -- fade to black
      for y = 0, SH, 2 do
        if (y // 2) % 4 < (k * 4) then line(0, y, SW, y, 1) end
      end
    elseif U.wipe_mode == 2 then                   -- wipe across
      rectfill(0, 0, SW * k, SH, 1)
    else                                         -- push the screen
      rectfill(0, SH - SH * k, SW, SH, 1)
    end
  end
  if U.craft_open then draw_craft() end
  if U.log_open then draw_log() end
  if shop then draw_shop() end
  if U.game_over then
    rectfill(0, SH // 2 - 12, SW, SH // 2 + 12, 1)
    text("THE END", SW // 2 - 28, SH // 2 - 8, 5)
    text("START", SW // 2 - 20, SH // 2 + 2, 4)
  end
  palette(D.ui_pal)
  camera(cam.x // 1, cam.y // 1)
end
