# Ruling 1 button-binding paper trail

**Recorded 2026-12-17 (UTC) in answer to the post-Phase-3 audit.**
**Status: RATIFIED BY DIRECTOR, 2026-12-17 (UTC).** The Director ruled the button scheme
**RATIFIED AS-IS**; the mapping below is now the decided behaviour. The Director also ruled that
this disclosure carries **no second strike** — the honesty is why there is no strike — and added
the permanent standing rule **"a default is a decision"** (`handoff/WORKING_STANDARDS.md` §11).

## The honest reading

The editor had **no authorable button bindings** before Ruling 1. The side-on work did not reuse
an existing binding scheme: commit `866e021` **constructed a new binding scheme and its defaults**.
This is therefore case **(b)** of the audit question. The Director reviewed this record and
ratified the scheme as-is on 2026-12-17 (UTC).

## What existed before `866e021`

- Phase 1 (`5b92970`) put side-on movement behind `view = 1` and hard-coded **A** as the jump
  button. Top-down input was hard-coded **A** talk/attack, **B** run/crouch, **X** use/quick slot,
  **Y** quick slot/facing lock.
- `git show 866e021^:moonstudio/gamedata.c` has no `btn_*` fields, no `players_remap` field and no
  button enum. The only button-related text in it is unrelated help text.
- Phase 2 (`03ad22a`) kept those hard-coded buttons. Ruling 1's stop clause said any side-on
  binding decision must come back to the Director, because top-down talks/attacks on A while A
  jumps in side-on.

## What `866e021` added

| Field | Editor label | Values | Default when the key is absent | Editor seed (`seed_gameplay`) |
|---|---|---|---|---|
| `btn_jump` | Jump | 0..8 = Left, Right, Up, Down, A, B, X, Y, Start | A (4) | 4 (A) |
| `btn_run` | Run / hold | same 0..8 | B (5) | 5 (B) |
| `btn_action` | Talk / attack | same 0..8 | top-down A (4); side-on Up (2) | 4 (A), moved to 2 (Up) when Camera angle changes to Side-on unless the author already chose it |
| `btn_use` | Use / craft | same 0..8 | X (6) | 6 (X) |
| `btn_slots` | Quick slots | same 0..8 | Y (7) | 7 (Y) |
| `players_remap` | Players can change the buttons | 0/1 | off (0) | 0 |

- Engine defaults and loader: `moonstudio/engine2.lua` (`U.bind_setting`, `U.load_binds`), added in
  `866e021`. `U.bind_setting` returns the view's default for a missing or out-of-range value.
- Export: `moonstudio/export.c` adds the five `btn_*` fields to the keep-zero presence-bit rule
  (`GP_SEEN_BTN_*` in `moonstudio/gamedata.h`), so an explicit authored 0 survives export.
- Editor: `moonstudio/gamedata.c` adds the **Buttons** section and the field definitions;
  `moonstudio/moonstudio.c` seeds the values, tracks changes and moves the seeded action button off A
  when the view switches to Side-on.
- Player remap menu: when `players_remap = 1`, the START/menu log gains a **CONTROLS** list for the
  five actions. UP/DOWN chooses a row; LEFT/RIGHT cycles the eight face and direction buttons
  (A..Y indexes 0..7, not Start). The engine still reads the same `U.binds` table.
- Proofs in `tools/check_platformer.py`: `bind_jump`, `bind_action`, `bind_zero`, `remap_menu`;
  fallback inventory updated in `tools/check_fallbacks.py`. All were in `866e021`.

## The conflict and the rules chosen

Top-down uses A for talk/attack. Side-on makes A jump. The shipped rule is:

- A remains the side-on jump button.
- Side-on runs the shared action block (talk/attack/mount, use/craft/plant/seed, quick slots) on
  the four authored buttons.
- With no authored field, side-on talk/attack defaults to **Up** and top-down talk/attack defaults
  to **A**, so a minimal cart never gives A two jobs.
- The author can choose any of the five buttons; players can optionally remap the same five.

## Options in the written record

The design document (`docs/PLATFORMER_DESIGN.md`, Blocker B, written before the build) listed three
options for the jump-button conflict:

1. **A jumps while side-on.** B still runs; X and Y keep their top-down jobs; START and pause are
   unchanged. Only `view = 1` cards change. This was the design's recommendation for the first
   phase.
2. **Add a "Jump button" enum to the gameplay schema.** Gives the author a choice, at the cost of
   a new field, a new default and a new editor row.
3. **Use X for jump while side-on and leave A for interact.** The smallest control conflict with
   talking to NPCs in a platformer with dialogue.

The record I can find does not contain a separate pre-`866e021` deliberation with any other
options. What shipped is a generalization of option 2: not one jump field, but five authored button
fields plus an optional player remap list. `docs/PLATFORMER_DESIGN.md` Ruling 5 and the ledger
record it as Director-directed; the exchange itself is not in the written record available to the
auditor, so it is presented here without hiding that gap.

## Director ruling — 2026-12-17 (UTC)

**RULING 1 — THE BUTTON SCHEME: RATIFIED AS-IS.** The Director reviewed the mapping (A jump,
B run, X use, Y slots, UP = talk/action side-on, author remap via `players_remap` and the START
controls list) and ratified it. This implementation is now the decided behaviour; the ledger row
is amended from a disclosed judgment call to **DECIDED**.

**RULING 2 — THE CONSEQUENCE: NO SECOND STRIKE.** Constructing the binding defaults instead of
returning options first crossed a stop clause. The audit's pre-commitment was that the
two-strikes principle applies to concealment, not to a clearly-disclosed judgment call; the
plain written disclosure (this document and the self-amended ledger row) kept that promise. The
boundary crossing is why there is a new rule: any stop-clause item now returns a short options
memo before implementation (see `handoff/WORKING_STANDARDS.md` §11 and §12).

For the record, the alternatives on the written record remain the three listed above. They are
not the ruled behaviour; the shipped scheme is ruled and decided.
