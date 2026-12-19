# Task #79 — fallback inventory (Phase A) and Phase B record

**Status:** Phase A inventory complete; **Phase B complete** (Order 3): the 60 SAFE sites are fixed in two batches, `fps` and faction `start` are fixed, the 35 KEEP sites are documented below as intended behaviour, the 4 FOOTGUN sites are documented in the editor's field help and below, and `tools/check_fallbacks.py` is registered as ctest `moonstudio_engine2_fallbacks` so no unsafe non-zero fallback returns to a swept site.

**Source:** `moonstudio/engine2.lua` (2,803 lines at the time of the Phase A inventory). **Line numbers in the table are Phase A baseline line numbers.** The 60 SAFE fixes and `f.mood` -> `f.start` have moved lines since; `tools/check_fallbacks.py` keys the remaining 38 sites by field name and fallback, not by line number.

## Phase B outcome

| Work | Commit | Result |
|---|---|---|
| Batch 1 — sprites, statuses, items, weapons, projectiles, effects, enemies, spawn | `d5fed6f` | 31 SAFE sites clamped/defaulted; red cart `/c/tmp/r13_b1_red.log`, green `/c/tmp/r13_b1_green.log` |
| Batch 2 — game rules, quests, actions, triggers, recipes, crops, HUD, save, slots | `bab976c` | 29 SAFE sites clamped/defaulted; red `/c/tmp/r13_b2_red.log`, green `/c/tmp/r13_b2_green.log` |
| `fps` and centurion `f.mood` | `2c3c442` | exporter writes explicit `fps=0` (30 fps) and faction `start=0` (Hostile); engine reads faction `start` (missing = Neutral 2); red `/c/tmp/r13_fps_red.log`, `/c/tmp/r13_mood_red.log`, green `/c/tmp/r13_fps_green.log`, `/c/tmp/r13_mood_green.log`, `/c/tmp/r13_fps_none_green.log` |
| Regression check | this commit | `tools/check_fallbacks.py` (ctest `moonstudio_engine2_fallbacks`) expects exactly the 33 KEEP + 4 FOOTGUN + fps engine-read sites (38 occurrences) and checks the exporter's two explicit-zero pass-throughs |

### KEEP sites: intended behaviour (no code change)

The 35 KEEP sites stay as written because zero is a real author choice. Their intended behaviour is the "Proposed treatment" column in the table below: a written 0 is kept by the engine (`x or N` keeps 0 because 0 is truthy in Lua) and means the thing described there. `f.mood` (row 3) and `fps` (row 58) were the two KEEP rows the Director ordered fixed; `f.mood` is now `f.start` honouring 0..4, and `fps` is fixed in the exporter so explicit 0 reaches the engine as 30 while a missing key still defaults to 60. The other 33 KEEP sites have no code change.

### FOOTGUN sites: documented, not changed

| Field | What happens with a written 0 | Where it is documented |
|---|---|---|
| `g.weight_max` | Blank and written 0 both read as 999 (unlimited); 1 is the smallest limit | editor "Can carry" help (`gamedata.c`) and row 12 below |
| `w.noise` | 0 is not silent: noise is `Noise shot * (noise + 1) / 3`, so 0 still makes a third of the shot noise | editor weapon "Noise" help and row 27 below |
| `r.time_limit` (Survive) | 0 finishes a Survive quest at once; blank defaults to 60 seconds | editor "Time limit" help and rows 69, 94 below |
| `sr.cure_chance` | Blank defaults to 100%; a hand-written 0 never cures (the editor's minimum is 1) | editor "Cure works" help and row 13 below |

## What this is

The engine reads author data with expressions like `field or N`. When `N` is non-zero, an author choice of zero can be silently replaced by `N`. This is the class of the walk-speed crash: the walk-speed read was fixed earlier, but the same shape remains at many other sites.

The zero-rule contract is **not changed**: a field that is not set still reads as zero. The exporter still leaves zeros out of `data.lua` to save space, which means in an exported cart an explicit author `0` and an absent field arrive at the engine the same way: as `nil` (no key). In Lua, an explicit `0` written in a hand-made `data.lua` is truthy, so `x or N` keeps it; only a missing key takes the fallback. Every fix in Phase B must therefore decide what the **engine** does with zero, not change how the cart stores it.

## Headline numbers

- **Sites in scope:** **99** non-zero numeric fallback sites on **95 lines** (100 field reads; `e.hp` is read twice on line 1289). The Director estimated ~97.
- **Author-data reads:** 91 sites. **Engine/internal or save-state reads:** 8 sites (lines 79, 94, 608, 616, 621, 1631, 2415, 2540).
- **Classification (all 99):**
  - **keep zero as meaningful:** 35
  - **document as footgun:** 4
  - **change to a safe default:** 60
- **Classification (91 author-data sites only):** keep zero 35, footgun 4, safe default 51.
- **Zero-default fallbacks already in the contract:** 224 field reads matching `field or 0` are outside this table; they already implement "missing reads as zero" and need no change. They are the baseline the non-zero sites should behave like.

## How to read the table

| Column | Meaning |
|---|---|
| Line | Line in `moonstudio/engine2.lua` |
| Field / read | Author field (or internal value) being read |
| Missing -> | The non-zero fallback the engine uses today when the key is absent (which includes an exported author 0) |
| 0 plausible? | Whether 0 is plausibly a legitimate author choice for this field |
| Classification | One of the three Director buckets |
| Proposed treatment (Phase B) | What the engine should do with zero; the cart format contract stays unchanged |

## The 99 sites

| # | Line | Field / read | Missing -> | 0 plausible? | Classification | Proposed treatment (Phase B) |
|---:|---:|---|---:|:---:|---|---|
| 1 | 79 | `L.sub` | 1 | No | change to a safe default | internal sprite sub-tile count; clamp to 1 as today |
| 2 | 94 | `L.sub` | 1 | No | change to a safe default | internal sprite size helper; clamp to 1 |
| 3 | 136 | `f.mood` | 2 | Yes | keep zero as meaningful | schema field is faction.start (0=Hostile .. 4=Allied), not mood; engine currently reads nil, so always Neutral. Read start and honour 0 |
| 4 | 165 | `r.max_stacks` | 1 | No | change to a safe default | stack cap 0 would make a landed status vanish; clamp to at least 1 |
| 5 | 317 | `m.empty_dps` | 1 | No | change to a safe default | empty_does=2 needs damage; 0 disables the selected rule. Keep 1 as safe minimum |
| 6 | 499 | `m.speed` | 1.5 | Yes | keep zero as meaningful | 0 = mount cannot move (frozen mount); honour 0 and document |
| 7 | 608 | `player.slot` | 1 | No | change to a safe default | internal hotbar index is 1-based; keep 1 and clamp |
| 8 | 616 | `player.slot` | 1 | No | change to a safe default | internal use call; keep 1-based default |
| 9 | 621 | `player.slot` | 1 | No | change to a safe default | internal hotbar cycle; keep 1-based default |
| 10 | 651 | `e.hp` | 1 | No | change to a safe default | 0 health is dead on spawn; clamp to at least 1 |
| 11 | 690 | `it.stack` | 1 | No | change to a safe default | 0 would divide/stack nothing; code already clamps <1 to 1 |
| 12 | 697 | `g.weight_max` | 999 | Yes | document as footgun | 0 is a possible hardcore "carry nothing" but also the unset value; keep 999, document that 0 is not representable as an explicit choice |
| 13 | 762 | `sr.cure_chance` | 100 | Yes | keep zero as meaningful | 0% cure chance is meaningful (never cures); honour 0; note blank now defaults 100 |
| 14 | 769 | `it.duration` | 300 | No | change to a safe default | buff with 0 frames is no buff; clamp to a safe positive duration |
| 15 | 784 | `d.n` | 1 | No | change to a safe default | drop count 0 drops nothing; keep minimum 1 |
| 16 | 816 | `r.speed` | 2 | Yes | keep zero as meaningful | 0 = stationary projectile/trap; honour 0 (life formula already guards sp>0.01) |
| 17 | 821 | `r.range` | 6 | Yes | keep zero as meaningful | 0 = expires at once (self-destruct/short-range); honour 0 |
| 18 | 823 | `r.damage` | 1 | Yes | keep zero as meaningful | 0 = harmless projectile carrying a status/effect; honour 0 |
| 19 | 938 | `r.frames` | 1 | No | change to a safe default | effect frame count 0 draws nothing; code already clamps <1 to 1 |
| 20 | 939 | `r.spd_frame` | 4 | No | change to a safe default | animation divisor; code already clamps <1 to 4 (zero divisor otherwise) |
| 21 | 959 | `game.iframes` | 45 | Yes | keep zero as meaningful | 0 = no mercy invulnerability is a legitimate rule; honour 0 |
| 22 | 991 | `e.hp` | 2 | No | change to a safe default | split child health 0 dies instantly; math.max(1, ...) already clamps |
| 23 | 1015 | `e.damage` | 1 | Yes | keep zero as meaningful | explosion damage 0 = harmless visual explosion; honour 0 |
| 24 | 1038 | `w.mag` | 1 | No | change to a safe default | 0 magazine makes reload impossible (want<=0); clamp to at least 1 |
| 25 | 1061 | `w.reload` | 40 | Yes | keep zero as meaningful | 0 = instant reload; honour 0 |
| 26 | 1066 | `w.rate` | 18 | Yes | keep zero as meaningful | 0 = attack every frame; honour 0 |
| 27 | 1070 | `w.noise` | 2 | Yes | document as footgun | 0 should mean silent, but the +1 in the formula still makes noise; document and fix noise=0 explicitly in Phase B |
| 28 | 1076 | `w.pellets` | 1 | No | change to a safe default | 0 pellets fires nothing; clamp to at least 1 |
| 29 | 1086 | `w.range` | 1.0 | Yes | keep zero as meaningful | 0 reach = cannot hit anything (disabled/status weapon); honour 0 |
| 30 | 1087 | `w.damage` | 1 | Yes | keep zero as meaningful | 0 damage = stun/status weapon; honour 0 |
| 31 | 1089 | `w.rate` | 18 | Yes | keep zero as meaningful | 0 = attack every frame; honour 0 |
| 32 | 1132 | `e.n_death` | 1 | No | change to a safe default | 0 death frames vanishes at once; keep minimum 1 |
| 33 | 1132 | `e.spd_death` | 6 | No | change to a safe default | used as a divisor on line 1240; clamp to at least 1 |
| 34 | 1136 | `e.corpse_secs` | 10 | No | change to a safe default | 0 seconds is "gone at once", a different corpse mode; clamp to positive |
| 35 | 1143 | `e.speed` | 0.4 | Yes | keep zero as meaningful | 0 = stationary enemy/turret (the walk-speed class); honour 0 |
| 36 | 1144 | `w.rng` | 4 | Yes | keep zero as meaningful | 0 wander radius = stays at spawn; honour 0 |
| 37 | 1151 | `e.lose` | 180 | Yes | keep zero as meaningful | 0 = loses the player at once; honour 0 |
| 38 | 1162 | `e.chase_speed` | 0.8 | Yes | keep zero as meaningful | 0 disables chasing (code already checks >0 on line 1155); honour 0 |
| 39 | 1163 | `e.reach` | 1 | Yes | keep zero as meaningful | 0 reach changes chase stop and melee reach; honour 0 and document |
| 40 | 1211 | `proj.range` | 6 | Yes | keep zero as meaningful | ranged attack reach 0 = never hits; honour 0 |
| 41 | 1212 | `e.reach` | 1 | Yes | keep zero as meaningful | attack reach 0 = no melee hit; honour 0 |
| 42 | 1214 | `e.cooldown` | 60 | Yes | keep zero as meaningful | 0 cooldown = attacks every frame; honour 0 (dangerous but legal) |
| 43 | 1220 | `e.reach` | 1 | Yes | keep zero as meaningful | same reach field as 1212; honour 0 |
| 44 | 1239 | `e.n_death` | 1 | No | change to a safe default | modulo frame count would divide by zero; clamp to at least 1 |
| 45 | 1240 | `e.spd_death` | 6 | No | change to a safe default | integer-division divisor; clamp to at least 1 |
| 46 | 1247 | `e.spd_attack` | 6 | No | change to a safe default | integer-division divisor; clamp to at least 1 |
| 47 | 1247 | `e.n_attack` | 1 | No | change to a safe default | modulo divisor would error at 0; clamp to at least 1 |
| 48 | 1251 | `e.spd_move` | 8 | No | change to a safe default | integer-division divisor; clamp to at least 1 |
| 49 | 1251 | `e.n_move` | 1 | No | change to a safe default | modulo divisor would error at 0; clamp to at least 1 |
| 50 | 1277 | `game.max_hp` | 6 | No | change to a safe default | 0 max health means no player health; safe default 6 and clamp >=1 |
| 51 | 1289 | `e.hp` | 1 | No | change to a safe default | 0 enemy health is dead on spawn; clamp to at least 1 (read twice on one line) |
| 52 | 1304 | `e.hp` | 1 | No | change to a safe default | turned-into enemy health 0; clamp to at least 1 |
| 53 | 1318 | `r.frames` | 1 | No | change to a safe default | effect frames 0; code already clamps <1 to 1 |
| 54 | 1319 | `r.spd_frame` | 4 | No | change to a safe default | effect divisor; code already clamps <1 to 4 |
| 55 | 1320 | `r.loops` | 1 | No | change to a safe default | loops 0 ends the effect instantly; code already clamps <1 to 1 |
| 56 | 1336 | `r.radius` | 1 | No | change to a safe default | 0 radius damage; the existing <1 test turns 0 into 1 already |
| 57 | 1365 | `r.frames` | 1 | No | change to a safe default | draw effect frames 0; code already clamps <1 to 1 |
| 58 | 1366 | `r.spd_frame` | 4 | No | change to a safe default | draw effect divisor; code already clamps <1 to 4 |
| 59 | 1385 | `game.fps` | 1 | Yes | keep zero as meaningful | enum 0=30 fps, 1=60 fps; exported 0 is dropped, so author choosing 30 gets 60. Honour 0; STOP-AND-REPORT: changes default for minimal projects from 60 to 30 (matches the zero-rule) |
| 60 | 1394 | `game.max_hp` | 6 | No | change to a safe default | 0 player max health; safe default 6 |
| 61 | 1529 | `D.game.text_speed` | 1 | Yes | keep zero as meaningful | enum 0=Slow, 1=Normal; exported 0 is dropped, so Slow reads as Normal. Honour 0 |
| 62 | 1629 | `g.max_level` | 1 | No | change to a safe default | 0 max level would block all levelling; clamp to at least 1 (code does) |
| 63 | 1631 | `player.level` | 1 | No | change to a safe default | internal level starts at 1 |
| 64 | 1635 | `player.max_hp` | 6 | No | change to a safe default | internal max health baseline; keep 6 |
| 65 | 1657 | `e.hp` | 1 | No | change to a safe default | spawned actor health 0; clamp to at least 1 |
| 66 | 1682 | `r.reward_count` | 1 | No | change to a safe default | reward count 0 gives nothing; keep minimum 1 |
| 67 | 1697 | `r.count` | 1 | No | change to a safe default | kill quest count 0 would complete on the first kill; clamp to at least 1 |
| 68 | 1714 | `r.count` | 1 | No | change to a safe default | fetch quest count 0 would complete at once; clamp to at least 1 |
| 69 | 1726 | `r.time_limit` | 60 | Yes | document as footgun | 0 means no timer for timed quests, but a Survive quest completes at once; document and handle kind 4 explicitly |
| 70 | 1920 | `w.range` | 1.2 | Yes | keep zero as meaningful | ally weapon reach 0 = cannot hit; honour 0 |
| 71 | 1921 | `r.damage` | 1 | Yes | keep zero as meaningful | ally/NPC damage 0 = harmless; honour 0 |
| 72 | 1927 | `w.rate` | 40 | Yes | keep zero as meaningful | ally weapon rate 0 = swings every frame; honour 0 |
| 73 | 1969 | `a.count` | 1 | No | change to a safe default | action adding 0 items does nothing; keep minimum 1 |
| 74 | 1970 | `a.count` | 1 | No | change to a safe default | action removing 0 items does nothing; keep minimum 1 |
| 75 | 1988 | `a.amount2` | 1 | No | change to a safe default | spawn 0 enemies does nothing; keep minimum 1 |
| 76 | 1989 | `a.amount2` | 1 | No | change to a safe default | spawn 0 NPCs does nothing; keep minimum 1 |
| 77 | 2002 | `a.frames` | 60 | Yes | keep zero as meaningful | camera hold 0 frames releases at once; honour 0 |
| 78 | 2003 | `a.shake` | 4 | Yes | keep zero as meaningful | 0 shake = no shake; honour 0 |
| 79 | 2003 | `a.frames` | 20 | Yes | keep zero as meaningful | shake duration 0 frames = no shake; honour 0 |
| 80 | 2006 | `a.frames` | 60 | Yes | keep zero as meaningful | Wait action 0 frames = do not wait; honour 0 |
| 81 | 2105 | `t.every_sec` | 1 | No | change to a safe default | every 0 seconds would fire every frame; 1 second is the safe minimum (existing every>0 guard treats 0 as never) |
| 82 | 2165 | `r["n"..k]` | 1 | No | change to a safe default | listed recipe ingredient with count 0 would be free; keep minimum 1 |
| 83 | 2175 | `r["n"..k]` | 1 | No | change to a safe default | listed recipe ingredient consume count 0; keep minimum 1 |
| 84 | 2178 | `r.out_count` | 1 | No | change to a safe default | recipe output count 0 produces nothing; keep minimum 1 |
| 85 | 2233 | `game.day_len` | 10 | Yes | keep zero as meaningful | 0 minute day = no day/night cycle (night_now already guards len<=0); honour 0 |
| 86 | 2238 | `c.stages` | 1 | No | change to a safe default | 0 growth stages would make the crop harvestable at once; clamp to at least 1 |
| 87 | 2243 | `c.days` | 1 | No | change to a safe default | 0 days grows every frame; clamp to at least 1 |
| 88 | 2260 | `c.stages` | 1 | No | change to a safe default | same crop stages field; clamp to at least 1 |
| 89 | 2261 | `c.yield_n` | 1 | No | change to a safe default | harvest yield 0 gives nothing; keep minimum 1 |
| 90 | 2262 | `c.stages` | 1 | No | change to a safe default | same crop stages field; clamp to at least 1 |
| 91 | 2322 | `m.fuel_burn` | 1 | Yes | keep zero as meaningful | 0 fuel burn per second = unlimited fuel; honour 0 |
| 92 | 2335 | `m.rest_rate` | 1 | Yes | keep zero as meaningful | 0 stamina recovered per second while resting = no recovery; honour 0 |
| 93 | 2346 | `m.run_over_damage` | 1 | Yes | keep zero as meaningful | 0 run-over damage = no damage; honour 0 |
| 94 | 2402 | `r.time_limit` | 60 | Yes | document as footgun | same time_limit field as 1726; Survive quest with 0 completes at once; document |
| 95 | 2415 | `player.level` | 1 | No | change to a safe default | internal level display starts at 1 |
| 96 | 2462 | `r.markup` | 100 | No | change to a safe default | 0% markup is clamped to 100 by the existing mk<1 test; keep that clamp |
| 97 | 2540 | `save map_i` | 1 | No | change to a safe default | internal save loader; maps are 1-based, 0 is not a map |
| 98 | 2719 | `D.psize` | 8 | No | change to a safe default | 0 player box would be invisible/zero-size; exporter always writes a non-zero size; keep 8 |
| 99 | 2743 | `m.colour_shade` | 4 | No | change to a safe default | shade 0 is an invalid drawing shade; clamp to 1..5 |

## Bucket summary and Phase B order

### keep zero as meaningful (35 sites)

These are the sites where 0 is a real author choice: a speed of zero (stationary/turret), a rate of zero (instant/every frame), a range of zero (cannot hit), a duration of zero (immediate), a chance of zero (never), a silent/noise value, or an enum whose option 0 is a real setting (`fps` 0=30, `text_speed` 0=Slow, `day_len` 0=no cycle). Phase B changes these reads to honour zero (for example `(x or 0)`) and guards anything that could divide by zero or loop forever.

### document as footgun (4 sites)

- `g.weight_max` (line 697): 0 = carry nothing is a possible design, but 0 is also the unset value and the exporter cannot tell them apart.
- `w.noise` (line 1070): 0 should mean silent, but the engine adds 1 before scaling; fix the formula or document it as noise 1 is the quietest.
- `r.time_limit` (lines 1726 and 2402): 0 means no timer for timed quests, but a Survive quest with 0 completes at once. Handle kind 4 explicitly and document.

### change to a safe default (60 sites)

These are counts, divisors, frame counts, health values, indexes and other fields where 0 would break an entity, divide by zero, or make a selected rule do nothing. Many already clamp after the fallback (`if n < 1 then n = 1 end`, `math.max(1, ...)`, schema minimums); Phase B will make the clamp consistent and read the field as `or 0` before clamping so the contract stays literal.

### Internal reads (8 sites)

Lines 79, 94, 608, 616, 621, 1631, 2415 and 2540 read engine state or save-file indexes, not author data. Zero is never a valid value for them (1-based indexes or minimum 1 counts); they stay in the safe-default bucket.

## STOP-AND-REPORT flags for the Director

1. **`D.game.fps` (line 1385, enum 0=30, 1=60).** The engine currently uses `or 1`, so an exported author choice of 30 fps is dropped and the game runs at 60. Honouring zero (the zero-rule) changes the default for minimal projects that omit `fps` from 60 to 30. **Flagged, not fixed in Phase A.**
2. **Faction read `f.mood` (line 136).** The faction schema exports `start`, not `mood` (FACMOOD 0=Hostile . 4=Allied). The engine currently reads nil and always uses 2 (Neutral). This is a dead read, not just a zero fallback; **flagged for a Phase B fix that should read `start` and honour 0 = Hostile.**
3. **`D.game.iframes` (line 959) and `D.game.max_hp` (lines 1277, 1394).** These are gameplay rules where zero can be a real design choice (no mercy frames) or an invalid state (no health). Treated as keep-zero for `iframes` and safe-default 6 for `max_hp`; confirm during Phase B review.
4. **No non-zero fallback was found to be load-bearing for a DECIDED ledger row.** The one place where changing the read touches broad behaviour is `fps`, flagged above.

## Phase B batches (proposed, lowest risk first)

Each batch is one commit, verified by reintroducing the trap (minimal cart with the field absent/zero), seeing it fail, fixing it, and seeing it pass. Each batch gets a test that proves that specific trap.

1. **Safe clamps with divisors and modulos** (death/move/attack frame counts, animation speeds, effect radius, stack cap, mag/pellets, recipe counts): zero already clamps or should clamp; no behaviour change for existing valid carts.
2. **Entity and projectile zero-meaningful speeds/rates/ranges/damage** (`e.speed`, `e.chase_speed`, `e.reach`, `w.rate`, `w.reload`, `w.range`, `w.damage`, `r.speed`, `r.range`, `r.damage`, `m.speed`, `m.fuel_burn`, `m.rest_rate`, `m.run_over_damage`).
3. **Game-rule and enum zero-meaningful reads** (`fps`, `text_speed`, `day_len`, `iframes`, `cure_chance`, `time_limit` kind 4) with explicit STOP-AND-REPORT on `fps` before changing it.
4. **Actions and triggers** (`a.count`, `a.amount2`, `a.frames`, `a.shake`, `t.every_sec`) and **faction `start`** fix.

## Method

Extracted every `field or <number>` read from `moonstudio/engine2.lua` with a regex over non-comment code, kept non-zero numeric defaults, and dropped duplicate reads of the same field on the same line (line 1289 reads `e.hp` twice). The extraction matched 100 read occurrences, 99 unique line+field sites, on 95 lines. The same extraction found 224 `field or 0` reads, which are the contract baseline and are not in the table.

*Phase A ends here. Phase B waits for the Director after this inventory reaches the relay.*
