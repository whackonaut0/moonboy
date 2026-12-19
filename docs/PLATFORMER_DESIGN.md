# Platformer engine: design for the Director's decision

**Status:** design approved by the Director on 2026-12-17 (UTC). All three phases have landed:
Phase 1 (movement), Phase 2 (collisions and ground behavior), and Phase 3 (editor-facing honesty
and the synthetic-click platformer acceptance test). The two post-Phase-2 Director rulings are
also landed: Ruling 1 (action-block parity, wired through authored button settings and an optional
START-menu remap list) and Ruling 2 (water splash noise in both views). The design was written
before any engine change; see section 8 for the Phase 3 outcome.

**Scope:** the side-on half of the engine. Top-down games work end to end today and must keep
working without a single changed frame.

**Evidence of the gap:** `moonstudio/engine2.lua` never reads the player's gravity, jump, fall-speed,
jump-count, grace or variable-jump settings. The editor asks every one of those questions and
exports them; the engine ignores them. `docs/DECISIONS_LEDGER.md` has the zero rule ("a field that
is not set reads as zero") and the editor's `name_unread_reason()` list names five of the parked
fields. `sdk/carts/slope` is a hand-written Lua game with its own physics, not engine platformer
support.

---

## Director rulings — RESOLVED 2026-12-17 (UTC)

| Ruling | Resolution |
|---|---|
| 1 — Explicit zero (Blocker A) | **RESOLVED: hybrid keep-zero.** Zero survives export for `gravity_on`, `coyote`, `var_jump` and `jump` when the key is present in the project; a missing key keeps the engine default. `gravity` (0.35), `fall_max` (8) and `jumps` (1) keep safe defaults. Each field has an explicit-zero and an absent-key export test, and hand-written minimal carts are tested to match. |
| 2 — Jump button (Blocker B) | **RESOLVED: A jumps in side-on.** B runs/holds as today; UP/DOWN move vertically only when `gravity_on = 0`. No new editor field for jump binding in this build; the MANUAL controls section will state this. |
| 3 — Enemy physics | **RESOLVED: player-only for v1.** Enemies, actors and mounts keep their current movement in side-on view. This stays a documented known limitation. |
| 4 — Build approval | **RESOLVED: all three phases approved** in the design's order (movement; collisions/ground behaviour; editor-facing honesty), with break-it-watch-it-fail proofs per behavior, the top-down frame trace compared after each phase, `runtime_combat` and existing suites green at each commit, ledger rows in the same commits, and CI green on each phase tip. |
| 5 — Action-block parity and button bindings (post-Phase-2 finding #1) | **RESOLVED: the side-on branch runs the top-down action block.** Talk/attack/mount get-on/off, use/plant/seed/door crafting and quick slots all work in side-on. A stays jump only. Because there is no free button and no binding table, the Director directed that bindings be game settings the author chooses (`btn_jump`, `btn_run`, `btn_action`, `btn_use`, `btn_slots`, with keep-zero presence bits) plus `players_remap`, a game setting that adds a CONTROLS list to the START menu so players can rebind the same buttons. Top-down defaults are A/B/X/Y; the side-on action default is Up when the field is absent so A never does two jobs in a seeded cart. |
| 6 — Water splash noise (post-Phase-2 finding #2) | **RESOLVED: implement in both views.** Moving while overlapping shallow water makes noise in top-down and side-on, using the existing noise system with the same trigger (moving in Shallow water), cadence (`frame_t % 20 == 0`) and value (`noise_run` or `noise_walk`, crouch-halved where crouch exists). No new sound channel or API. A top-down trace change is authorized if needed; the traced carts have no shallow water so the baseline stays byte-identical. |

---

## 1. Two blockers the Director must rule on first

The design found two places where the work cannot start without a decision. Both are listed again
in the STOP-AND-REPORT table at the end.

### Blocker A — a missing field and an explicit zero are the same thing in an exported cart

The cart format contract is: the exporter writes only non-zero values, and the engine reads a
missing key as zero. The only exceptions are `fps` and a faction's `start` (the exporter has an
explicit `keepzero` rule for those two because zero is a real enum choice).

In the editor the seeded gameplay values are non-zero for some platformer fields (`gravity = 0.35`,
`jump = 3.0`, `fall_max = 8.0`, `jumps = 1`, `coyote = 6`, `var_jump = 1`), but `gravity_on` seeds at
`0`, and a hand-written minimal project can omit all of them. Two different author intentions
collide:

- A minimal side-on cart with a floor must be a working platformer, so missing fields need sane
  defaults.
- An author who sets "Things fall" off (flying/swimming game), or "Jumps in a row" to zero for a
  game with no jump, gets `gravity_on=0` or `jumps=0` dropped by the exporter. The engine then sees
  missing and cannot tell "off" from "never set".

**Options:**

1. **Safe defaults, exporter unchanged** (smallest engine change): the side-on engine treats
   missing/zero as the seeded default for the seven fields. A minimal cart works. Flying and
   no-jump games are not expressible in an exported cart; a hand-written `data.lua` can still set
   explicit zeros because an explicit `0` is truthy in Lua. This keeps the zero rule literally in
   the engine (`or 0` then clamp) and matches Phase B's safe-default bucket.
2. **Add the side-on fields to the exporter's `keepzero` rule** (one small `moonstudio/export.c` change,
   same shape as `fps` and faction `start`), and make the engine read `nil` as the default while
   honouring an explicit `0`. This makes "off" expressible in editor-authored carts. It changes
   the exporter's contract for seven fields and needs a `tools/check_fallbacks.py` update.
3. **Both:** option 2 plus a documented rule that an explicit zero now means off for all seven.
   This is the most complete and the largest contract change; it needs the DECIDED zero-rule row
   amended.

**Recommendation:** option 2, with the default table in section 2 written into the docs in the same
commit. If the Director wants the narrowest step, option 1 delivers a working platformer first and
defers the explicit-off question to a later decision.

### Blocker B — there is no authored jump button

The editor has no field for which console button jumps. Top-down uses A for talk/attack, B for
run/crouch, X for use/quick slot, Y for facing lock/quick slots, START for menus. A side-on game
needs a jump input.

**Options:**

1. **A jumps while side-on** (proposal). B still runs; X and Y keep their top-down jobs; start and
   pause unchanged. This changes what A does only for carts with `view = 1`, so no top-down cart
   changes. A is the conventional action button on this console and on the samples.
2. **Add a "Jump button" enum to the gameplay schema** (editor and exporter change). Gives the
   author a choice, at the cost of a new field, a new default and a new editor row.
3. **Use X for jump while side-on** and leave A for interact. X currently uses the quick slot after
   other checks; this is the smallest control conflict with talking to NPCs in a platformer with
   dialogue.

**Recommendation:** option 1 now (A jumps when `view = 1`), with option 2 as the editor follow-up
if the Director wants it authored. The DOC stops here until this is ruled on.

---

## 2. The parked fields, mapped to proposed engine behavior

The editor reveals these fields under the "Gravity and jumping" heading when **Camera angle** is
`Side-on` (`view = 1`, from `GAMEPLAY_F` in `moonstudio/gamedata.c`):

| Field | Editor label | Type and editor range | Exported today | Read by engine today |
|---|---|---|---|---|
| `gravity_on` | Things fall | bool 0/1 | only when 1 (zero is dropped) | no |
| `gravity` | Gravity | float 0..2, step 0.01, px/frame² | when non-zero | no (only projectile `r.gravity` is read) |
| `jump` | Jump height | float 0..12, step 0.1, tiles | when non-zero | no |
| `fall_max` | Fastest fall | float 0..20, step 0.1, px/frame | when non-zero | no |
| `jumps` | Jumps in a row | int 1..4 | when non-zero | no |
| `coyote` | Grace after a ledge | int 0..20 frames | when non-zero | no |
| `var_jump` | Taller jump if held | bool 0/1 | only when 1 | no |

`name_unread_reason()` in `moonstudio/moonstudio.c` lists five of these — `jump`, `jumps`, `fall_max`,
`coyote`, `var_jump` — as "side-on, parked until top-down is finished". `gravity` is not on the list
because the engine source contains the substring `gravity` in the projectile code (`r.gravity`), and
`gravity_on` is not caught because the selftest seeds it as 0 so it is not written to `data.lua`.
That is a hole in the name guard, not a read: no player code uses any of the seven.

The eighth editor-authored side-on item is **ground behaviour**: the tile-kind `Ledge` (`TT_LEDGE =
8` in `moonstudio/world.h`) is exported in every map's `kf` byte string but `T_LEDGE` is declared in
`engine2.lua` and never tested anywhere. The other tile kinds exist and are read in top-down code;
their side-on meaning is proposed in section 2.2.

### 2.1 Proposed behavior for the seven gameplay fields

The zero rule applies in the engine: every read starts from `or 0` and then clamps or defaults.
Where a missing field would make a minimal cart unusable, the safe default is named below and
flagged in STOP-AND-REPORT item 1.

| Field | What it means | Proposed engine behavior | Sane values | Missing field (zero) |
|---|---|---|---|---|
| `gravity_on` | Gravity is on | When 1, downward acceleration `gravity` is added to `vy` every frame while in the air. When 0, no gravity: UP/DOWN move the player vertically at walk speed (flying/swimming) and the jump button is inert. | 0 or 1 | Treated as **on** while `view = 1`; a minimal side-on cart must fall. Explicit 0 is preserved only if the exporter writes it (Blocker A). |
| `gravity` | Pixels added to fall speed each frame | `vy = vy + gravity` when gravity is on, clamped to `fall_max` downward. | 0.05..1.0 feels playable; schema allows 0..2. Default 0.35. | Default **0.35** when 0 or absent. Use `gravity_on = 0` for no gravity; a zero `gravity` is not a second way to say "floating". |
| `jump` | Jump height in tiles (8 px) | On a ground jump, set `vy = -sqrt(2 * gravity * jump * 8)` px/frame. With default gravity 0.35 and jump 3 tiles (24 px), `vy ≈ -4.1`, apex after about 12 frames, about 24 frames in the air at 60 fps. Height is measured in the tile grid the editor painted. | 1..6 tiles; schema allows 0..12. | Default **3.0 tiles**. A zero meaning "cannot jump" needs Blocker A resolved. |
| `fall_max` | Fastest fall, px/frame | Clamp `vy` downward to this value. Movement is substepped (section 3), so values above the 8 px tile size do not tunnel through floors. | 2..8 px/frame; schema allows 0..20. Default 8. | Default **8.0 px/frame**. Zero is not "no cap": it is clamped to the default. |
| `jumps` | Jumps in a row | Ground jump plus `jumps - 1` air jumps. The air-jump count resets on landing (and a successful coyote jump counts as the ground jump). | 1..4; 1 or 2 is the usable range. | Clamped to **1**. Zero would make a side-on game unable to jump. |
| `coyote` | Grace frames after a ledge | A ground jump is still allowed for this many frames after the last frame on the ground. Counts down every frame; cleared when used or when the player lands. | 0..20; 6 is forgiving, 0 is strict. | Default **6**. Explicit 0 ("no grace") needs Blocker A resolved. |
| `var_jump` | Taller jump if held | When 1 and the jump button is released while still rising faster than 40% of the jump speed, the upward speed is cut to that 40%, giving a short hop. When 0, tap and hold reach the same height. | 0 or 1 | Default **1**. Explicit 0 needs Blocker A resolved. |

`fps` is unchanged: the engine already runs 30 or 60 updates per second, and these values are per
frame, exactly like `walk` and `run` today. No time rescaling is proposed; a 30 fps game moves at
half the real-time speed for the same numbers, as top-down already does.

### 2.2 Ground behaviour: the tile kinds in a side-on world

The map stores one kind byte per 8 px cell (`kf`, values `TT_FLOOR..TT_DOOR`) and a sparse value
table (`kv`). The editor's ten behaviours are in `moonstudio/world.c`. In side-on logic:

| Kind | Value | Top-down behavior today | Proposed side-on behavior | Value range |
|---|---|---|---|---|
| Floor (0) | — | Walkable, nothing happens | Empty air / background: no collision; not ground | — |
| Solid (1) | — | Blocks all movement | Solid block: blocks from all four sides, land on top, ceiling above the head | — |
| Shallow water (2) | — | Walkable at half speed, makes noise | Non-solid; horizontal speed halved while overlapping; existing splash noise | — |
| Deep water (3) | — | Blocks crossing on foot | Non-solid, but bottomless in top-down terms: see STOP item 6. Narrow proposal: treat as solid, as top-down does, until pits/hazards are decided | — |
| Hurts (4) | damage/sec | `hp -= value / 60` per frame | Same, when the player's box overlaps a cell | 1..999; default 1 |
| Heals (5) | heal/sec | `hp += value / 60` capped at max | Same | 1..999; default 1 |
| Slows you (6) | % (editor) | Half speed; engine currently ignores the authored percent | Same half-speed multiplier while overlapping | 1..100; engine keeps 0.5 to avoid changing top-down |
| Cover (7) | — | Hides the player from sight in stealth | Same overlap check; works without change | — |
| Ledge (8) | — | Exported but never read; behaves as floor | One-way platform: solid only when the player is moving down and their feet were above the tile's top edge; pass through from below and sideways; optional drop-through with DOWN + jump | — |
| Door (9) | map index | Blocks sight, mount crossing has its own rule; stepping on it does not change maps today (map changes are actions/triggers) | Not a platformer feature; keep existing behavior, do not add map stepping | 0..63 |

A missing kind byte is `0` (Floor), which is the zero rule and gives an empty cell, as today.
No diagonal slope tile exists in the format; see section 4 for what "slopes" currently means.

---

## 3. Collision model: side-on beside top-down, without moving top-down

### 3.1 The one switch and the untouched path

`g.view` is the field that already controls whether the editor shows the side-on fields, so it is
the switch. If it is not 1 (absent or 0), the engine runs the existing top-down player update
**unchanged**. The side-on path is a separate branch inside the same player update, before the
existing movement block:

```
if (g.view or 0) == 1 then <side-on movement> else <existing top-down movement, unchanged> end
```

No shared collision helper changes for top-down:

- `free_box` keeps its corner test and is used only by top-down code, actors and knockback as
  before.
- `solid_px` keeps its meaning for projectiles.
- `kind_at`, `flag_value` keep their signatures and out-of-bounds result (`T_SOLID`).
- `T_LEDGE` stays ignored in top-down; only the side-on branch gives it meaning.
- Actor movement, mounts, projectiles, triggers, pickups, camera, save format and every field
  read keep the same code.

Existing top-down behaviors that must not change, named for the regression check:

| Area | Behavior that must stay identical |
|---|---|
| Input and speed | 8-way/4-way movement, `diagonals`, walk/run, B running, diagonal ×0.7071, accel/friction formulas and their 0 = instant behavior |
| Collision | `free_box` corner test with `D.psize`, axis-separated slide (x then y), knockback x/y slide and decay |
| Tile effects | Shallow water and Slow both ×0.5, Hurt/Heal per-second HP, Cover stealth, Door crafting/sight checks |
| Actors and mounts | Enemy `free_box` movement, chase step, `mount_blocked` by kind, riding speed, projectile `solid_px` bounce/stop, `sees()` line of sight |
| Camera and save | Room-flick/follow/locked/edge camera, deadzone, shake, `start_x`/`start_y` tile coordinates including explicit 0, save/load and respawn |
| Gameplay enums | `fps` 30/60, `screen` 320×240 and 160×120, `max_hp` safe default, status speed multipliers |

### 3.2 Side-on movement and collision

**Coordinates and box.** The player stays `player.x/y` (top-left, pixels) with the tile grid at
8 px. The box is `w = h = D.psize` (set by `player_size`: 8, 16, 32 or 64 px). For side-on collision
the box's overlapped cells are checked by scanning every cell the box touches on the moving edge
(a 64 px box spans eight cells; a four-corner test can miss a one-tile floor under the middle of a
wide box). Top-down keeps the four-corner test.

**Substepping.** `fall_max` goes up to 20 px/frame, which is more than the 8 px tile height. A
single y step could pass through a floor. For the side-on path only, split each frame's motion
into steps of at most 4 px:

```
n = max(1, ceil(max(|dx|, |dy|) / 4))
step dx/n horizontally, then dy/n vertically, n times
```

At `fall_max = 20` that is at most 5 substeps, cheap for the console and the Lua side.

**Order and resolution.** Each substep moves x first, then y:

- Horizontal: if the box would overlap a Solid cell after the step, clamp x to the cell edge and
  set `vx = 0`. Ledge cells do not block horizontal motion.
- Vertical down: if the box would overlap a Solid cell, or a Ledge cell whose top edge is at or
  below the player's previous feet position, land: set `player.y = tile_top - h`, `vy = 0`,
  `on_ground = true`. Otherwise move.
- Vertical up: if the box would overlap a Solid cell, stop below the ceiling and set `vy = 0`.
  Ledge cells never block upward motion.

**Ground, coyote, jumps.** After the move, `on_ground` is true if a Solid cell (or a Ledge cell
for a falling player) is directly under the feet. Leaving the ground starts the `coyote` counter.
Jump input uses `btnp(A)` while `view = 1`:
- if `on_ground` or the coyote timer is running, take the ground jump;
- else if air jumps remain, take one and decrement;
- set `vy = -sqrt(2 * gravity * jump * 8)`; for `var_jump`, cut the rise on button release as
  described in section 2.1.

**Horizontal control.** LEFT/RIGHT sets `vx` toward ±`walk` (B = `run`) using the existing
`accel`/`friction` values so the editor's two movement sliders mean the same thing on both views.
UP/DOWN are used only for flying (`gravity_on = 0`) and the optional ledge drop-through. `move_style`
remains an editor preset; side-on ignores the four-way/grid distinction and always uses left/right
plus jump (STOP item 3).

**Tile effects.** While overlapping a cell, apply the section 2.2 mapping (Slow/Water halve
horizontal speed, Hurt/Heal change HP per second with the existing clamp, Cover uses the existing
stealth check). Deep water is solid under the narrow proposal.

**Camera.** The existing camera already follows both x and y, clamps to map bounds, supports
deadzone and locked-on-player, and works for a side scroller without code changes. The only check
needed is that vertical follow feels right at 30 and 60 fps; no new camera mode is proposed.

**Not in this design:** sloped tiles (the format has only axis-aligned cells), moving platforms,
ladders, enemies or mounts with gravity, pushable blocks, wall jumps, swimming physics. Each would
be a separate decision.

---

## 4. What the engine already has to build on

| Piece | What exists | Used by this design |
|---|---|---|
| Map storage | Ground in the console's C map via `map()`, `kf` behaviour bytes, `kv` sparse values, `kind_at()`/`flag_value()`, out-of-bounds = Solid | Reads the same tile kinds; no format change |
| Top-down movement | 8-way walk/run, accel/friction, `diagonals`, axis-separated `free_box` collision, knockback | The untouched else-branch; side-on adds a parallel branch |
| Tile behaviors | Floor, Solid, Water, Deep, Hurt, Heal, Slow, Cover, Ledge, Door already painted and exported | All ten get a side-on meaning; Ledge is currently declared but unused |
| Gravity-like code | Projectile `r.gravity` (line 866 of `moonstudio/engine2.lua`) and falling effects; nothing on the player | Reuse the projectile's per-frame vertical integration idea, not its code path |
| Camera | Follow/deadzone/room/locked/edge, x and y, clamped to map | Works for side-on with no change |
| Statuses and meters | `speed_pct` multipliers, HP, hurt/heal, statuses, forced movement | Side-on speed uses the same multipliers; knockback keeps its fields |
| Actions, triggers, save/load | Action queue, triggers, `start_x`/`start_y` in tiles, save string `MB1` | Starting position and respawn work as authored; no save format change |
| Sample carts | `sdk/carts/slope` (MOON SLOPE) is hand-written Lua with its own scrolling, heading and jump timer; `storm` is weather; `diag` is hardware checks. `sdk/examples/hello` and `sdk/examples/tiles` show data-driven carts. None uses the platformer fields | MOON SLOPE is not engine support and needs no change. It proves the screen scrolls well at 30 fps, not that the engine has a platformer |
| Editor and guards | "Gravity and jumping" fields already in `moonstudio/gamedata.c`; `moonstudio --selftest` checks every authorable field changes the cart and is named in the engine; `tools/check_fallbacks.py` guards the 38 documented fallback sites; `docs/DECISIONS_LEDGER.md` records the zero rule | The platformer work has a ready guard to extend, not a new pipeline to invent |

"Slopes" in the current tree means the MOON SLOPE sample game (skier heading and downhill speed)
and the one-way `Ledge` tile; there is no slope geometry in the map format or engine.

---

## 5. Evidence plan

### 5.1 Harness

Follow the Phase B pattern: each proof is a minimal cart directory built by a test script:

- `data.lua`: only the fields under test, hand-written (so missing fields are exercised);
- `map0.lua`: a small map with the exact tiles needed;
- `main.lua`: `moonstudio/engine2.lua` plus a short appended probe that records player position,
  `vy`, `on_ground` and HP, prints one line, and raises `error("FAIL: ...")` on a wrong value;
- run the real emulator headless:
  `moonboy-emu --headless --frames N --input "10-40:RIGHT;50:A" <cart>` and read the output.

The script proposes a new tool, `check_platformer.py`, registered as ctest
`runtime_platformer`, reusing the same runner style as the Phase B harness (a temporary cart per
case, PASS/FAIL, non-zero exit on any failure). Where a probe needs engine internals (exact
`on_ground`, `vy`, jump count), add the same assertions to `runtime_combat` in
`tests/engine_test.c` as a second, in-process guard. Every behavior below has a red run before
the fix and a green run after, with logs kept.

### 5.2 Per-behavior minimal-cart proofs

| # | Behavior | Minimal cart | Input and assertion |
|---|---|---|---|
| 1 | Gravity and safe defaults | Side-on cart: `view=1`, `walk=1`, `start_x=1`, `start_y=1`; no gravity or jump keys; Solid floor at row 6 | 60 frames idle: player falls, `y` reaches floor top minus box height, `vy=0`, `state=running`. Proves missing fields give a working fall |
| 2 | Jump height | Same cart with `jump=2`, `gravity=0.35`; floor | Tap A: probe records max rise within ±2 px of 16 px; land back on floor |
| 3 | Variable jump | Same cart with `var_jump=1` then `var_jump=0` | Hold A 30 frames vs tap A 1 frame: `var_jump=1` hold apex > tap apex; `var_jump=0` both apexes equal within 1 px |
| 4 | Jumps in a row | `jumps=2` and `jumps=1`, floor, air space | Two A presses while airborne: with 2 the second press raises the apex; with 1 the second is ignored |
| 5 | Coyote grace | `coyote=6`, a one-tile ledge with open air beyond | Walk off, press A 3 frames later: jump succeeds. Repeat 8 frames later: no jump. Repeat with `coyote=0`: no jump after leaving |
| 6 | fall_max and no tunnelling | `fall_max=20`, `fall_max=8`; player starts 80 px above a one-tile floor | Record y each frame: downward delta per frame never exceeds the cap; player ends on top of the tile, never below it |
| 7 | Gravity off | Hand-written `gravity_on=0` (explicit 0 in `data.lua`) | 60 frames idle: `y` unchanged. Hold UP/DOWN: `y` changes at walk speed, no fall |
| 8 | Walls and ceiling | Solid wall column, ceiling row | Hold RIGHT into the wall: x stops at the wall edge. Jump under the ceiling: upward speed stops at the ceiling, no overlap |
| 9 | One-way Ledge | Ledge row `kf=8` above the player, Solid floor below | Jump up through the Ledge: the player crosses from below and lands on top. Walk sideways past its edge: no block. If drop-through is ordered: DOWN + A drops through |
| 10 | Tile effects side-on | Slow/Water cell, Hurt and Heal cells with `kv`, Deep cell, Cover cell with `stealth=1` | Slow/Water: horizontal distance over 60 frames halves. Hurt/Heal: HP changes by value per second. Deep: x stops at the edge. Cover: stealth hides in it |
| 11 | Top-down unchanged | Existing `runtime_combat` suite, plus a scripted top-down cart (view absent, and `view=0`) with right/diagonal moves, wall slide, knockback, a 30 fps cart | Every existing test stays green. New trace probe records player x/y, camera and HP over 120 scripted frames before and after the change: the traces must be byte-identical |
| 12 | Editor-authored end-to-end | A `.moonstudio` project made by editor actions only: choose Genre = Platformer, Camera angle = Side-on, keep or set the seeded Gravity and Jump values, paint a Solid floor and a Ledge platform on the Map tab, place the player start, save and export | See 5.3 |

### 5.3 End-to-end editor-authored platformer export test

The acceptance bar is: **a creator who never opens a script gets a working platformer from editor
clicks alone.** The test therefore must drive the editor, not write a project file by hand.

Proposed ctest `moonstudio_platformer_export`, built on the existing synthetic-click pattern in
`tests/ui_test.c` and the export/run checks in `tools/check_export.sh`:

1. Start a new project through the editor shell, switch to the GAMEPLAY tab, set Genre = Platformer
   and Camera angle = Side-on by synthetic clicks on the real widgets. Do not touch the jump or
   gravity fields: the seeded values must already be a playable default. Switch to the MAP tab and
   paint a Solid floor row, a wall, and a Ledge platform using the tile-behaviour dropdown. Set the
   player start. Save the project file.
2. Export with the editor's own export path (`moonstudio --export`) and run the resulting `.mbc`
   under `moonboy-emu --headless --frames 120` three ways: idle, with `RIGHT` held, and with `A`
   pressed. Assert every run ends `state=running` (no Lua error) and that the idle, walk and jump
   runs produce different frame CRCs (the picture changed because the player moved and jumped).
3. Assert the exported loose `data.lua` has `view=1` and the platformer fields the editor wrote,
   and that `--selftest` still passes on the same tree (every authorable field still changes the
   cart under a name the engine reads).
4. For numeric landing/jump-height assertions, use a temporary test copy of the exported loose
   files with the probe appended; the original exported `.mbc` is what the run checks above use,
   so the acceptance path stays script-free.

All tests are added to ctest on both Windows and Linux. Test counts change, so the numbers in
`docs/NEWCOMER.md` and the ledger row must move in the same commit.

---

## 6. STOP-AND-REPORT list

Nothing here is decided by this document. Each item needs the Director before or during the build.

| # | Item | What it touches | Why it needs a ruling | Options |
|---|---|---|---|---|
| 1 | Missing field vs explicit zero for the seven side-on fields | DECIDED row "A field that is not set reads as zero"; `moonstudio/export.c` `keepzero`; `tools/check_fallbacks.py` | An exported explicit 0 is dropped, so "no jump", "no gravity", "no grace" cannot reach the engine unless the exporter preserves them; minimal carts need safe defaults at the same time | Section 1, Blocker A (options 1/2/3) |
| 2 | Jump button | Top-down input behavior for A; no editor field exists | A currently talks/attacks; a side-on jump has no button, and A is only safe because the side-on branch is behind `view = 1` | Section 1, Blocker B (A, X, or authored field) |
| 3 | `view` versus `genre` as the switch | Editor preset behavior; `genre = Platformer` is editor enum 1 | The side-on fields are shown by `view`; a project with Genre = Platformer but Camera angle left Top-down must be defined (proposal: physics follows `view` only; genre stays a preset) | Switch on `view` only, or have genre also set the view in the editor |
| 4 | Ledge tile becomes real in side-on | Ground behavior `TT_LEDGE`; top-down currently ignores it | Giving Ledge one-way behavior is new engine behavior; top-down must keep treating it as floor (proposal does) | Side-on only (proposal), or add a top-down meaning separately |
| 5 | Actors, enemies and mounts in a side-on game | Shared actor update and `free_box` movement; mounts | Enemies currently move on the grid without gravity, so in a side-on platformer they float/walk on air. Giving them gravity changes shared actor behavior | Player-only in phases 1–3 (proposal); enemy side-on physics as a later separate order |
| 6 | Pits and map bottom | Out-of-bounds is Solid today; no kill plane or fall-out rule | A platformer usually needs a pit to be dangerous; adding one changes what "outside the map" means | Keep the boundary solid and let authors paint Hurts/Deep water (narrow), or add a ruled pit/fall response |
| 7 | Slow tile percent | Existing top-down ignores the authored value and always halves speed | Side-on consistency must not quietly change the top-down effect | Keep ×0.5 on both views (proposal), or fix Slow for both as a separate decision |
| 8 | `fps` and physics time | DECIDED `fps` behavior (30/60 updates per second) | Gravity and jump are per-frame values like `walk`; at 30 fps real-time motion halves. Rescaling would change existing top-down behavior | Keep per-frame (proposal); any time-based rescale is a separate decision |
| 9 | Unread-field guard and docs | `name_unread_reason()` in `moonstudio/moonstudio.c`; `docs/MANUAL.md`, `handoff/STATE_OF_PLAY.md` say 24 unread fields; selftest | Five lines leave the allowlist; `gravity`'s substring collision with projectile gravity and the unwritten `gravity_on` should be fixed in the guard, not left as a false pass | Fix the guard to match whole names and list `gravity_on` explicitly; update the unread count and docs in the same commit |
| 10 | Side-on art and animations | Editor player animation fields (16 frames: up/right/down/left walking) | There are no side-on jump/fall frames; a minimal platformer can reuse the existing frames, but the look is not authored | Reuse existing frames in phase 1; new side-on animation fields only if separately ordered |
| 11 | Regression checks and test counts | `tests/engine_test.c`, new ctest entries, `docs/NEWCOMER.md`, CI all four jobs | New tests change the Windows/Linux test counts and must pass on all four CI jobs | Update counts and docs in the same commit as each test |
| 12 | No new cart API | DECIDED row "No other new cart API without asking first" | This design adds no cart-facing Lua call: it uses existing data fields and controls only | Keep as designed (no API change) |

---

## 7. Effort estimate and risks

### Effort, in the three phases

| Phase | Work | Estimate |
|---|---|---|
| 1 — Movement first | Side-on branch behind `view = 1`; gravity, fall cap, jump, multiple jumps, coyote, variable jump, gravity-off flight; horizontal walk/run; Solid collision with substepping; default table; probe harness and minimal-cart proofs; top-down frame-trace regression | 1 focused round (about 1 day) |
| 2 — Collisions and ground behavior | One-way Ledge, drop-through if ordered; box-edge scanning for 32/64 px players; side-on mapping of Water/Deep/Slow/Hurt/Heal/Cover/Door; wall and ceiling edge cases; vertical camera check at 30 and 60 fps; pit/hazard ruling if the Director decides one | 1 focused round (about 1 day) |
| 3 — Editor-facing honesty | Remove the five parked entries; fix `gravity`/`gravity_on` in the name guard; selftest coverage; end-to-end editor-authored platformer export test; update `docs/MANUAL.md`, `docs/API.md` notes and regenerate `docs/LLM_GUIDE.md` and `docs/MANUAL.pdf`; update ledger rows, `docs/NEWCOMER.md` counts and STATE_OF_PLAY unread count | Half a round (about half a day) |

Total: **about 2.5 to 3.5 focused rounds**, before Director decisions and before any scope
addition (slopes, enemy physics, moving platforms). Each phase ends with its own commit, evidence
logs and a green tree, so the Director can stop after any phase and still have a usable result.

### Risks ranked

1. **Explicit zero vs missing (highest).** Without a ruling, a minimal cart, a flying game or a
   no-jump game silently gets the same behavior. Fix: settle Blocker A before writing code; test
   both a minimal cart and an explicit-zero hand-written cart.
2. **Top-down regression from shared code.** Touching movement, input or collision can change
   top-down games. Fix: one branch on `view = 1`, no edits to shared helpers, existing
   `runtime_combat` plus a byte-identical top-down frame trace, full CI on all four jobs.
3. **Tunnelling at high fall speeds.** `fall_max` can reach 20 px/frame against 8 px tiles. Fix:
   4 px substeps in the side-on path and the fall_max = 20 one-tile-floor test.
4. **Lua local limit and heap.** `moonstudio/engine2.lua` is a single chunk with a 200-local limit and
   the cart has a 2 MB Lua heap; `engine2_data.c` must be regenerated. Fix: fold side-on state into
   the existing `U` table, rebuild through `tools/gen_engine2.py`, run `moonstudio_engine2_current` and
   `--selftest`.
5. **Control and animation expectations.** A jumping for the first time in side-on, and no jump
   sprite frame, can make a working game look wrong. Fix: Director ruling on Blocker B; document
   the reuse of existing frames; keep new art fields out of scope.
6. **Enemies float in side-on worlds.** A platformer with top-down enemies will look broken. Fix:
   state the player-only scope in the docs now; decide enemy physics as a later order (STOP item 5).
7. **Editor end-to-end test brittleness.** Synthetic clicks through the editor can be fragile.
   Fix: reuse the existing `tests/ui_test.c` click harness, assert on exported files and headless
   runs, keep the script-free acceptance path as the primary check.
8. **Drift in counts and unread lists.** Docs say 24 unread fields; test counts live in the ledger
   and `docs/NEWCOMER.md`. Fix: update them in the same commit as each guard or test change.
   `tools/check_fallbacks.py` must keep passing; write new defaults as `or 0` then clamp so no
   non-zero fallback sneaks past the guard.

---

## 8. Phase 3 outcome — 2026-12-17 (UTC)

* **Guard fixed:** `engine_mentions` matches whole identifiers and skips comments and strings;
  `gravity` no longer collides with `gravity_on`; `gravity_on` is in `ENGINE_MUST_READ` and the
  selftest covers the whole-name rule. The five parked platformer entries left
  `name_unread_reason()`; the fixed guard exposed `title` and `move` as genuinely unread, so the
  honest list is **20 unread fields** (197 names written, 177 read, 20 listed).
* **Preview matches export:** `gameplay_defaults()` fills absent keep-zero and platformer fields to
  engine defaults when a project loads, so an old project with no `gravity_on` previews with
  gravity on, same as its exported cart.
* **Seeded defaults:** a brand-new project switched to Side-on gets gravity on and jump 3 tiles
  (plus coyote, variable jump, fall cap, gravity and button defaults), playable without per-field
  fixing.
* **Editor acceptance test:** `moonstudio_platformer_e2e` (C synthetic clicks plus
  `tools/check_platformer_e2e.py`) selects Genre=Platformer, Camera angle=Side-on, paints Solid
  floor and a Ledge platform, places start, exports, and runs headless: state=running, idle vs RIGHT
  vs A `fb_crc` all differ, loose `data.lua` shows `view=1` and the exported fields, and the old
  project without `gravity_on` falls exactly like the authored cart.
* **Editor dropdown bug fixed while proving the test:** `ui_dropdown` chose on the release frame
  synchronously and wrote its value then (previously callers that passed locals or needed the
  changed return lost the pick); the popup no longer keeps a caller pointer and swallows its
  release frame.
* **Docs regenerated/updated:** MANUAL (controls, side-on notes, honest count 20), LLM_GUIDE via
  `tools/make_llm_guide.py`, STATE_OF_PLAY, NEWCOMER counts (35 of 42 on Windows), ledger rows.
* **Unchanged by scope firewall:** pits (finding #3), top-left cover cell (finding #4), enemy
  physics (Ruling 3), no slopes/ladders/moving platforms/new cart API, sfx 8 and the boot chime.
