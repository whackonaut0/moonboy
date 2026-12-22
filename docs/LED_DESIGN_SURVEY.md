# LED design survey — what the editor and engine have to build on

**Round 20, Order 2. Survey only: facts with file and line citations, no design decisions.**
Date: 2026-12-18 (UTC).

Editor context (2026-12-22 UTC): Moon Studio is retired as the product plan (`docs/EDITORS.md`);
the `moonstudio/` tree this survey cites still exists and builds.

The Director's ruling is recorded in `docs/DECISIONS_LEDGER.md`: LED strip behavior in Moon Studio
Editor becomes a product priority once the editor can make full games; behavior is menu-programmed;
the console-side Lua calls (`led()` and `ledall()`) already exist. Hardware note: the strip is still
`[PROP]` and LED brightness is in AWAITING HARDWARE, so everything here is emulator-verified until
hardware day.

## 1. Engine hooks in `moonstudio/engine2.lua` today

There is **no event bus, no callback table and no generic "hook" API** in the engine. The points
below are ordinary code locations where a game event happens. To carry an LED response, a new call
or event record would have to be added at these points (or in the editor/export data that reaches
them). `led()` and `ledall()` are global cart Lua calls (`core/mb_lua.c:369-385`, registered at
`core/mb_lua.c:725`); the engine does not call them anywhere today.

| Director's event | Hook point in `moonstudio/engine2.lua` | What exists there | What it carries |
|---|---|---|---|
| Spawn | `spawn_actors` 949; `spawn_at` 1981-1997; action spawn enemy/NPC in `do_action` 2325-2331 | Actors are created from the map (on `load_map`, 1705-1710) or by a trigger action (kind 13/14) | Position, enemy/NPC id, count. No outward signal |
| Spawn (projectiles/effects) | `shot_spawn` 1130-1143; `fx_spawn` 242-250; `split_actor` 1296-1312; `st_turn_actor` 1629-1637 | Projectiles, one-shot effects, split deaths, status turn-into | Position, id. `fx_spawn` also plays its sound and sets shake/light (`U.shake_*`, `U.light_*`) |
| Hit (actor takes damage) | `hit_actor` 1314-1342; called from melee `player_attack` 1366-1428 (hit test 1407-1425) and projectile hits in `update_shots` 1158-1248 (`hit_effect` at 1221, 1233; `miss_effect` at 1204, 1241) | HP subtraction, hurt flash, knockback, death, XP, drop | Actor record, damage, direction. No outward signal |
| Hit (player takes damage) | `hurt_player` 1270-1287; `hurt_player_near` 1290-1293; actor melee/ranged attack in `update_actors` 1519-1545 | HP subtraction, invulnerability frames, knockback, death, infection | Damage, source position. No outward signal |
| HP change (other paths) | Status damage/heal `st_tick` 214-239; status hurt `st_hurt_player` 1601-1610, `st_hurt_actor` 1612-1622; tile Hurt/Heal `update_player_side` 708-715 and `update_player` 913-920; item healing `inv_use` 1069-1071; level-up max HP `check_level` 1960-1979 | All modify `player.hp` / `a.hp` directly | No signal; no HP-change event |
| Proximity | Sight/sound/smell test `notices(a, e)` 422-450, run per actor per frame in `update_actors` 1468-1474; attack reach test 1519-1545; trigger box membership `who_inside` 2406-2417 and `update_triggers` 2429-2476; pickup radius `update_drops` 1094-1108; talk-in-front `npc_in_front` 2162-2180; quest reach check 2057-2062 | Distances and overlap are computed inside loops and then discarded. Nothing exposes "nearest enemy", "distance" or an "approaching" flag | Position, radius/reach. No continuous state is stored |
| State change | Statuses `st_add` 166-184, `st_clear` 185-189, stack/expiry and `on_end` in `st_tick` 214-238 (expiry 229-235); turn-into `st_turn_actor` 1629-1637 (status `on_end == 2` + `becomes`); `player.dead` set in 320-329, 708-715, 913-920, 1282-1285, 1601-1610, 1624-1627, 2957-2980; player lock `do_action` 2350-2351; game over `do_action` 2358; level-up `check_level` 1960-1979; `player.locked`, `say`, `shop`, `U.craft_open`, `U.log_open` gates in `_update` 2982-2998 | There is no per-actor generic state machine; states are statuses, flags and table fields | Status id/stacks/time, dead flag, lock flag, level. No outward signal |
| Pickup | `update_drops` 1094-1108 sets `U.picked = { item, t }` 1102 and calls `inv_add`; `inv_add` 1001-1034; drops created on kill 1337-1339; action give item 2310; quest reward 2016-2020 | Item enters inventory when within 0.8 tile of player (1098-1099) | Item id and count. `U.picked` is HUD state, not an event |
| Death | Enemy: `hit_actor` 1334-1341 (death, XP, explode/split, `on_kill` 2029-2045, drop); `st_hurt_actor` 1612-1622; death animation/corpse in `update_actors` 1449-1460. Player: death set at 320-329, 708-715, 913-920, 1282-1285, 1601-1610, 1624-1627; respawn/death screen in `update_death` 2957-2980; game over action 2358 | Death and respawn logic | Actor record; `player.deaths`; respawn mode. No outward signal |
| Transition | Action "Go to another map" `do_action` 2333-2341 (loads map, sets `U.wipe_mode`, `U.wipe_t`); `load_map` 1705-1712 (loads ground, spawns actors, clears fired triggers); `_init` 1714-1758 (full reset); action "Show an effect here" 2321-2324; action "Have a conversation" 2359-2378 | Map change is a discrete action; wipe fade is display state | Map index, arrival tile, transition style, wipe timer |
| Other discrete action points | `do_action` 2305-2380: words 2308-2309, items 2310-2311, meter 2312, status 2313-2314, variable 2315-2317, sound 2318, music 2319-2320, effect 2321-2324, spawn 2325-2331, remove 2332, map 2333-2341, camera 2342-2344, shake 2345, lock/unlock 2346-2347, wait 2348, quest 2349-2350, shop 2351-2352, stop 2353-2356, save 2357, game over 2358, talk 2359-2378 | Action queue `run_trigger` 2382-2384, `pump_actions` 2386-2398 | Action record from `D.actions`; no LED action exists |
| Triggers | `update_triggers` 2429-2476; repeat rules 2459-2463; delay 2464-2469; `update_waiting` 2419-2427; `trigger_allowed` 2400-2404; `cond_ok` 2296-2303 | Trigger fires a list of actions | Box, who, repeat mode, delay, conditions |

### Trigger "when" collision — STOP-AND-REPORT

The editor's "When" dropdown offers eight labels (`moonstudio/gamedata.c:713-716`, field range 0..7 at
`moonstudio/gamedata.c:855`) and `moonstudio/export.c:663-668` writes `when` straight through. The engine
reads only four values (`moonstudio/engine2.lua:2443-2448`):

- `when == 0` → inside box (matches label 0, "The player steps in")
- `when == 1` → inside and `btnp(A)` (label 1 is "The player leaves"; label 2 is press button)
- `when == 2` → true / map starts (label 2 is press button; label 3 is map starts)
- `when == 3` → timer every `every_sec` seconds (label 3 is map starts; label 4 is timer)
- `when` 4..7 (variable changes, actor here dies, player touches it, and the shifted timer/leaves
  meanings) have no branch in the engine.

So the editor labels for indices 1-7 do not match what the engine does, and "a variable changes",
"an actor here dies" and "the player touches it" do not fire at all in `moonstudio/engine2.lua`. This is
a pre-existing trigger defect, not an LED feature, and is reported here only because the survey
relies on trigger behavior as a possible carrier for discrete LED events.

**Resolved in Round 21 (2026-12-18, UTC).** `moonstudio/engine2.lua` now honors all eight labels in
the editor's order: 0 The player steps in (inside the box), 1 The player leaves (inside-to-outside
edge), 2 The player presses the button here (`inside and btnp(A)`), 3 The map starts, 4 A timer,
over and over, 5 A variable changes, 6 An actor here dies, 7 The player touches it. The existing
condition, repeat and delay gates still apply. Red and green proofs are in `tests/engine_test.c`.

## 2. Coverage of the Director's examples

| Example | Existing code point | Covered by an existing editor-visible hook? | Needs new plumbing |
|---|---|---|---|
| "a sprite acts" | Player attack `player_attack` 1366-1428; actor attack `update_actors` 1519-1545; projectile hit/miss `update_shots` 1158-1248; spawn `spawn_at` 1981; action points in `do_action` 2305-2380 | No action or event exposes these to a menu rule; the engine has no generic actor-action event | Yes: a defined event (or continuous state) and an LED action/rule that reads it |
| "an enemy approaches" | Distances computed in `notices` 422-450, `update_actors` 1468-1474 and 1519-1545; trigger boxes `update_triggers` 2429-2476 | No. Trigger boxes are discrete/repeat entry tests, not distance or approach state. Trigger "when" mapping is also mismatched (see collision above) | Yes: continuous proximity state (e.g. nearest-enemy distance or an `approaching` flag) evaluated each frame, with no editor field today |
| "a monster evolves" | Status expiry `st_tick` 229-235 (`on_end == 2` with `becomes`) calls `st_turn_actor` 1629-1637; status `on_end`/`becomes` fields are `moonstudio/gamedata.c:633-634` | The code point exists and is authorable through a status record, but the engine emits no event; an editor trigger cannot listen for it | Yes: wire the turn-into point to an LED rule or event |
| Spawn | `spawn_actors` 949, `spawn_at` 1981, `do_action` 2325-2331, `shot_spawn` 1130, `fx_spawn` 242 | Only through triggers/actions, and only the actions listed above exist | Yes for an LED response |
| Hit / HP change | `hit_actor` 1314, `hurt_player` 1270, status/tile/item paths listed above | No event; statuses/effects can play a sound today (`status_t` sounds `moonstudio/gamedata.c:629-630`, `effect_t` sound 598, projectile sounds 579-583) | Yes |
| Pickup | `update_drops` 1094-1108, `U.picked` 1102, `inv_add` 1001 | No event; only a HUD message field `U.picked` | Yes |
| Death | `hit_actor` 1334-1341, `update_death` 2957-2980, game over 2358 | No event | Yes |
| Transition | `do_action` 2333-2341, `load_map` 1705-1712, `_init` 1714 | Trigger action "Go to another map" exists; no event out | Yes for an LED response |

Summary of the three named examples: **none is fully covered end to end today.** "A monster
evolves" has the closest internal code point (status turn-into); "a sprite acts" has no generic hook;
"an enemy approaches" needs continuous state that the engine computes but does not store or expose.
The discrete events (spawn, hit, pickup, death, transition) exist as code points but no event is
emitted and the editor has no LED action or rule.

## 3. How editor actions are authored today (the pattern an LED action can fit)

- **Tabs are data-driven.** `moonstudio/moonstudio.c:95-104` defines the 23 tab names, including SOUNDS
  (14), MUSIC (15), TRIGGERS (16), ACTIONS (17); `moonstudio/moonstudio.c:107-116` puts them in groups
  (LOGIC holds triggers, actions, talk; SOUND holds sounds, music). The empty-tab text for triggers
  and actions is `moonstudio/moonstudio.c:79-83`.
- **Records and forms come from schema tables.** `moonstudio/gamedata.c` declares each record's fields
  once; the form is drawn by `ui_form(T[d].s, tbl_sel(&T[d].t))` (`moonstudio/moonstudio.c:2887`), and the
  exporter writes the same records through the schema (`moonstudio/export.c:640-653`).
- **An action is one "What happens" dropdown plus fields shown by kind.** `ACTION_F`
  (`moonstudio/gamedata.c:766-812`) has `what` as an enum of 29 choices, `WHAT[0..28]`
  (`moonstudio/gamedata.c:722-736`):
  - index 9 = "Play a sound" (`moonstudio/gamedata.c:728`); its field is `sound`, an `F_REF` to the
    `sound` table shown only when `what == 9` via `W_SOUND` (`moonstudio/gamedata.c:752`,
    field at 784). The engine runs it at `moonstudio/engine2.lua:2318` (`sfx(a.sound)`).
  - index 10/11 = "Play music"/"Stop the music" (`moonstudio/gamedata.c:728`), engine 2319-2320.
  - index 12 = "Show an effect here" (`moonstudio/gamedata.c:729`), engine 2321-2324; effects have
    their own sound field (`moonstudio/gamedata.c:598`).
  - index 13/14 = spawn enemy/NPC (`moonstudio/gamedata.c:729-730`), engine 2325-2331.
  - index 16 = "Go to another map" (`moonstudio/gamedata.c:731`), fields `target_map`, `tx`, `ty`,
    `transition` (`moonstudio/gamedata.c:792-795`), engine 2333-2341.
  Adding an LED action would be a new index in `WHAT` plus its parameter fields with a bitmask,
  plus a branch in `do_action` (`moonstudio/engine2.lua:2305-2380`). The schema drives the form; fields
  in `action_t` (`moonstudio/gamedata.h:267-280`) must match the schema.
- **Triggers choose actions in a list.** `TRIGGER_F` (`moonstudio/gamedata.c:853-893`) has `when`,
  `repeat`, `every_sec`, `delay`, map box, `by_who`, item/variable conditions, and   `act1..act16` as `F_REF` to `action`; `TRIGGER_S` marks `act1` as a 16-step script list
  (`moonstudio/gamedata.c:894-896`). Conversations also reference actions (`talk_t` `act1..act3`,
  `moonstudio/gamedata.h:305-306`, fields `moonstudio/gamedata.c:839-845`).
- **Sfx themselves are records on the SOUNDS tab.** `sound_t` fields (`moonstudio/gamedata.c:518-547`)
  include shape sliders and a piano roll; the SOUNDS tab renders `shape_bar` and the optional piano
  roll above the form (`moonstudio/moonstudio.c:2843-2860`). Other tables point at a sound through
  `F_REF` fields (status start/end 629-630, effect 598, projectile 579-583, meter low 686, action
  784).
- **Noise is a separate stealth concept, not a sound record.** The game settings have
  `noise_walk`, `noise_run`, `noise_shot` in tiles (`moonstudio/gamedata.c:433-435`), weapons have a
  `noise` enum (`moonstudio/gamedata.c:142`), and mounts have `noise` (`moonstudio/gamedata.c:497`). The
  engine computes `make_noise` (`moonstudio/engine2.lua:395-397`) from movement/splash (587-593,
  853-862), gunshots (1388-1389) and mounts (2707-2708); enemies check it in `notices`
  (442-447). It is not an editor action and has no sound-event hook.

So an LED action would fit the existing action/trigger pattern as a new `WHAT` entry with fields
(or another schema record with its own tab). The editor has no LED fields, no LED actions and no
LED menu strings anywhere today.

## 4. What the emulator shows of the strip today

The strip is **already drawn on screen** in the emulator's shell view. Measured from the source:

- **Lua → core.** `led(i, r, g, b)` and `ledall(r, g, b)` are in `core/mb_lua.c:369-385`, registered
  at `core/mb_lua.c:725`; they write `mb->led[i][0..2]` and set `mb->led_dirty = true`. The core
  flushes changed colours once per frame through the optional host callback:
  `flush_leds` in `core/mb_core.c:96-100`, callback type in `core/moonboy.h:47`. On a cart error the
  core clears all LEDs and marks them dirty (`core/mb_core.c:92-95`). The documented API is
  `docs/API.md:210-218`.
- **Emulator.** `h_led` copies all eight RGB values (`MB_NUM_LEDS`) into `g_led`
  (`emu/main.c:32-33`), wired as `host.led_write` at `emu/main.c:1473`. The shell draws a dark
  LED window and the first four LED positions with an additive halo using `g_led`
  (`emu/main.c:1155-1172`); the window and LED positions are in `emu/shell_layout.h:18-21`
  (`LED_Y`, `LED_CX`, `LED_HH`, `LED_XS[4]`), so the shell geometry still shows four positions. The window is part of the
  shell view; `F2` toggles shell/clean view (`emu/main.c:1566`) and fullscreen forces the clean
  view (`emu/main.c:1567-1573`), so the strip is not visible in clean view. `--view-png` writes
  `shell`, `clean` and `pad` pictures (`emu/main.c:1494-1505`).
- **Emulator versus firmware.** The emulator shows the raw 0..255 colours from Lua. The firmware
  applies a brightness cap (default `CONFIG_MB_LED_BRIGHTNESS_CAP = 128`, about 50%;
  `firmware/main/Kconfig.projbuild:69-76`) in `hal_leds_write` via `mbfw_leds_to_grb`
  (`firmware/main/hal_leds.c:109-117`, `firmware/main/mb_fw_pure.c:74-83`), honours a player LED
  on/off setting (`firmware/main/main.c:65`, `196-197`), and switches the LEDs off below the
  battery threshold (`firmware/main/Kconfig.projbuild:77-84`, `firmware/main/main.c:158-159`).
  Those firmware-side limits are **not** simulated in the emulator. The strip hardware itself is
  `[PROP]` (WS2812B ECO 8-LED segment on GPIO18, `firmware/main/hal_leds.c:1-2`; Round 29/30
  rulings), and LED brightness is an AWAITING HARDWARE row in the ledger.
- The editor itself has no live LED preview and no LED strings (`moonstudio/` has no LED references);
  its test run opens the exported cart in `moonboy-emu` (`moonstudio/moonstudio.c:259-261`).

## Memo candidates (taste calls, not decided here)

These are listed for the Director, not decided by this survey:

- Effect presets (steady colour, pulse, flash, fade, chase, rainbow, etc.) and their names.
- Menu wording and labels for LED controls or any new tab/section.
- Whether LED parameters are authored on actions, on a new LED tab, or on trigger forms (the
  subject of the separate LED action options memo).
- Whether LED rules map to continuous game state, fire on discrete events, or both (also in the
  separate LED action options memo).
- Whether the emulator should simulate the firmware brightness cap, LED on/off setting and
  low-battery cut-off for preview fidelity.
- Naming of the editor's LED feature, state variables and preset palette.

## STOP-AND-REPORT

- **Trigger "when" labels 1-7 do not match engine behavior** (see the collision note in section 1).
  This is a pre-existing defect in `moonstudio/engine2.lua` against `moonstudio/gamedata.c`; fixed in
  Round 21 (2026-12-18, UTC).
