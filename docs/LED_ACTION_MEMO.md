# Options memo — how LED behavior surfaces in Moon Studio

**CLOSING NOTE (2026-12-26 UTC, Round 34 Order 2): ANSWERED BY THE DIRECTOR — nothing built.**
The Director ruled that LED behaviour is to be fully customizable in every editor that relates to
Moonboy: a developer can send many actions to the LED board in a single scene, and the list of
possibilities is nuanced, not one effect. This is beyond the A/B/C fork below — a full LED action
system with many actions per scene. The build is frozen (feature freeze); direction only.

**For the Director. Sent 2026-12-18 (UTC), Round 20 Order 3. Nothing in this memo has been built.**
Facts behind it are in `docs/LED_DESIGN_SURVEY.md`.

Editor context (2026-12-22 UTC): Moon Studio is retired as the product plan (`docs/EDITORS.md`);
the `moonstudio/` tree this memo cites still exists and builds.

## The question

The Director ruled that LED strip behavior in Moon Studio becomes a product priority once the
editor can make full games, and that it is menu-programmed: a creator who never touches Lua can wire
strip reactions to game events. The engine has no LED action or LED rule today, and its discrete
events are not exposed to game data.

Two choices are needed before any build:

1. **Where the creator authors LED behavior** in the editor's menus.
2. **What kind of response it is:** a discrete reaction when an event happens, a continuous light
   that follows a game state, or both.

## Options for where it is authored

1. **One "LED" action type with parameters.** Add an LED entry to the "What happens" action list
   (`WHAT` in `moonstudio/gamedata.c`), with fields for which LEDs, colours, and duration. Triggers and
   conversations pick it like "Play a sound" today. This is the smallest change and reuses the
   existing trigger → action flow, but it only expresses reactions that a trigger or action can
   fire; it has no natural place for an always-on state mapping such as "enemy approaching".
2. **An LED tab/section with its own rule list.** Add a new tab in the LOGIC group (beside TRIGGERS
   and ACTIONS) holding a list of LED rules. Each rule names its source (a discrete event or a
   continuous state), the LEDs and colour/timing response, and its conditions. This fits the
   data-driven tab/form pattern and keeps every strip behavior visible in one place; it needs a new
   record type and schema, plus engine evaluators for the chosen sources.
3. **Per-event LED columns on existing trigger forms.** Add LED fields to triggers and other
   existing records (for example, a colour on a trigger, a status or an effect). This spreads LED
   controls across several forms, duplicates fields, and still has no place for a continuous state
   that is not a trigger box.

## Behavior fork

- **A — Flash on event only.** Discrete reactions fire when something happens (hit, spawn, pickup,
  death, transition, monster evolves). Simple to author; an enemy approaching has no discrete
  moment unless it is reduced to a box trigger, which gives a hard switch rather than a fade.
- **B — Always-on state mapping only.** The strip reflects a game state every frame (for example,
  distance to the nearest enemy, low HP, a status). Matches "enemy approaches" and the "light that
  extends the game into the room" feel; misses one-shot moments unless the state changes.
- **C — Both: a state base with event overlays.** The strip has a continuous base from game state,
  and discrete event rules briefly overlay it (a flash when hit, a pulse on pickup). Covers all
  three of the Director's examples, at the cost of defining precedence between base and overlay.

## Recommendation

**Where: Option 2 — an LED tab/section with its own rule list.** It fits the editor's existing
data-driven tab and form pattern, keeps the feature in one place a creator can find, and can hold
both discrete sources and continuous states without stretching triggers or repeating fields on
other forms. Option 1 is the cheapest first step if the Director wants only discrete reactions now;
Option 3 is not recommended.

**Behavior: Option C — both.** The Director's own examples mix the two: "a sprite acts" and "a
monster evolves" are discrete moments, while "an enemy approaches" is continuous proximity state.
One mechanism cannot cover both cleanly; a continuous base with event overlays lets the strip feel
"magical" while still flashing on one-shot events. If the Director wants to cut scope, B covers the
continuous examples and A covers the discrete ones; choose one only if the other example set is
dropped.

## Cost of deciding wrong

- Choosing Option 1 and later needing continuous state means adding a second authoring surface and
  carrying two places a creator looks for LED behavior; no saved project has to break, but the
  editor and export format gain a migration if the action fields were already saved.
- Choosing Option 3 means moving fields again if the Director later wants continuous rules or a
  single LED list; each field added to existing trigger records becomes part of saved projects.
- Choosing A only, then wanting continuous light, adds a per-frame evaluator and new data later;
  choosing B only, then wanting flashes, adds event overlays later.
- In every case the console-side API does not change (`led()`/`ledall()` already exist), and no
  user-created game format breaks if the new LED data is added as its own optional records. The
  cost is rework of editor forms, export data and engine hook code, plus one extra layer creators
  must learn if the surface is split in two.

## Not decided here

Effect presets, menu wording, LED feature naming, and emulator simulation of the firmware
brightness cap / LED on-off setting / low-battery cut-off remain memo candidates. Nothing is built
until the Director rules.
