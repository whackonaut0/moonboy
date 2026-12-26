# Options memo — the legacy engine's trigger labels

**For the Director. Sent 2026-12-18 (UTC), Round 22 Order 2. Nothing in this memo was built when it was sent.**
Facts behind it were gathered at tip `743411b`.

**STATUS (2026-12-26 UTC, Round 34 Order 1): CLOSED — the Director ruled Option B. The legacy
executable, engine and its four tests were retired.**

Editor context (2026-12-22 UTC): Moon Studio is retired as the product plan (`docs/EDITORS.md`);
the `moonstudio/` tree this memo cites still exists and builds.

## The question

The legacy editor target `moonstudio_legacy` (`engine.lua`, generated into `engine.c`) offers six
trigger labels in its When dropdown, but the engine only partly honors them. This is the same class
of lying-label defect that Round 21 fixed in `moonstudio/engine2.lua`. What should be done about the
legacy engine's trigger labels?

## Facts

### a. Is the legacy engine still built and shipped?

- **Built:** yes, in the default CMake build. `CMakeLists.txt:107-108` has `MB_BUILD_MOONSTUDIO` on by
  default and adds `moonstudio/`; `moonstudio/CMakeLists.txt:67` builds the executable with
  `add_executable(moonstudio_legacy moonstudio_legacy.c tabs.c engine.c mu_sdl.c)`. `moonstudio_legacy.c:781` writes the
  embedded `engine.lua` into every cart the legacy editor exports as `main.lua`.
- **CI artifacts:** no, not as a separate binary. `.github/workflows/build.yml:28` uploads the
  Moon Studio product (`build/moonstudio/moon-studio`) in the linux artifact, and
  `.github/workflows/build.yml:58` copies `build/moonstudio/Moon Studio.exe` into the windows
  artifact. The android and firmware jobs do not use it.
- **User bundle:** no. `tools/package_all.sh` packages the Moon Studio product only (lines 31-33, 40-41, 52);
  `tools/package_windows.sh` packages the Moon Studio product only (lines 16, 23). `moonstudio/moonstudio.c` and
  `moonstudio/export.c:38-39,867` use `engine2` instead. No packaging script copies the legacy
  executable.
- **Tests and scripts:** three tests run the legacy executable:
  `moonstudio_budget` (`moonstudio/CMakeLists.txt:123` calling `check_moonstudio_budget.sh`),
  `moonstudio_autotile` (`moonstudio/CMakeLists.txt:124` calling `check_autotile.sh`) and
  `moonstudio_export_runs` (`moonstudio/CMakeLists.txt:132-133` calling
  `check_moonstudio_export.sh`). A fourth test, `moonstudio_engine_current`
  (`moonstudio/CMakeLists.txt:125` calling `check_engine_current.sh`), checks that
  `engine.c` matches `engine.lua`.
- **Docs:** no doc presents the legacy executable as a live tool. `docs/EDITOR_NAMING_MEMO.md:52`
  calls it "the old first-pass editor target `moonstudio` — it is not the product and is not renamed
  here." `CHANGELOG.md:461-462` notes that a legacy `engine.lua` sits beside the shipping engine.

### b. Every fire point in the legacy engine

Labels: `moonstudio_legacy.h:88` defines the six values; `moonstudio_legacy.c:45-46` names them:
0 Player touches, 1 Enemy touches, 2 Shot, 3 Looted, 4 Interacted with, 5 Area entered.
The legacy editor shows all six in its dropdown at `tabs.c:699`.

In `engine.lua`:

- Line 156: on a shot that drops an actor to `hp <= 0`, `fire_trigger_for(a, 3)` fires
  **3 "Looted"** on an actor death.
- Line 194: on an actor box touching the player box, `fire_trigger_for(a, 0)` fires
  **0 "Player touches"**.
- Lines 213-219: `run_trigger(id)` applies the `once` gate.
- Lines 221-225: `fire_trigger_for(a, when)` runs every trigger whose `t.when == when`.
- Line 233: in `update_areas`, an area overlap with `t.when == 0` or `t.when == 5` runs the
  trigger — both **0 "Player touches"** and **5 "Area entered"** fire on overlap.
- Line 234: on overlap with `btnp(A)` and `t.when == 4`, the trigger runs —
  **4 "Interacted with"** needs the button and does not fire on mere overlap.

**1 "Enemy touches"** and **2 "Shot"** never fire anywhere in `engine.lua`.

In the generated `engine.c` the same points are lines 158 (3), 196 (0), 215-221
`run_trigger`, 223-227 `fire_trigger_for`, 235 (0 or 5 on overlap) and 236 (4 with `btnp(A)`).
`gen_engine.py` regenerates `engine.c` from `engine.lua`.

### c. Do any shipped samples or fixtures use trigger types 1-5 with the legacy engine?

- `tests/room.moonstudio:37` has one trigger: `trig|0|0|1|1|Welcome`, which is **when=0** only. This is
  the project `check_moonstudio_export.sh` exports with the legacy editor and runs.
- `tests/project_v1.moon:1160` has **when = 0** only. It is a Moon Studio (moonstudio) project
  fixture, not a legacy editor project.
- `sdk/examples/hello/hello.moonstudio` has no `trig` line; `sdk/examples/hello/hello.moonstudio.world`
  has none either.
- No shipped cart under `sdk/carts/` or `sdk/examples/` contains a legacy trigger record; those
  carts carry their own `main.lua`. A repository search finds no `trig|` line with when 1-5 in any
  fixture.

No sample or fixture depends on the broken labels.

## Options

1. **A — Fix the legacy engine to honor its six labels with defined semantics.** Wire the missing
   meanings: decide what "Enemy touches" and "Shot" should detect, whether "Looted" fires on
   actor death or on pickup, whether "Interacted with" is overlap plus A, and how 0 and 5 differ
   on overlap. Then change `engine.lua`, regenerate `engine.c` with
   `gen_engine.py`, and add legacy-engine tests. Cost: the six legacy meanings are not all
   self-evident and some conflict with the eight labels the shipping engine now uses.
2. **B — Retire the legacy executable and engine.** Remove the `moonstudio` executable target from
   `moonstudio/CMakeLists.txt`, remove it from the CI artifacts, retire its three tests
   (`moonstudio_budget`, `moonstudio_autotile`, `moonstudio_export_runs`) and `moonstudio_engine_current`, and
   remove the legacy source files. The product and the bundle already use `moonstudio` and
   `engine2`. This removes the broken tool from every place it still exists.
3. **C — Leave it as-is and document the limits.** Keep building and uploading the legacy
   executable; add a written note naming which of its six labels work and which never fire. The
   dropdown still offers choices that do nothing, and the executable still travels in CI
   artifacts, so a creator who opens it still meets the defect.

## Recommendation

**Option B — retire the legacy executable and engine.** The facts show that nothing the user
receives ships it: both packaging scripts copy only `moonstudio` (as `Moon Studio.exe` on Windows), and
the docs already call `moonstudio` "not the product". No sample or fixture uses trigger types 1-5, so
no cart breaks when it goes. Fixing it (A) means inventing meanings for two labels that never
fired and reconciling them with the shipping engine's eight-label set, for a tool the product has
left behind. Keeping it (C) preserves a dropdown that lies inside CI artifacts. If the Director
wants the old editor kept as a usable tool, choose A and rule the meanings first; B is the
smallest honest end state.

## Cost of deciding wrong

- **If B is wrong** (someone still uses the legacy executable): a working if partly misleading
  first-pass editor disappears from the CI artifacts; the change touches a build target and four
  tests, so it is reversible in one commit if the Director reverses the ruling. No cart format
  changes and no shipped cart stops running.
- **If A is wrong** (the chosen meanings do not match creator expectations): the legacy engine
  gains behavior that the shipping engine does not share, and the six-label set stays different
  from the editor's eight labels; more work is spent on a tool the bundle does not ship.
- **If C is wrong** (a creator relies on a label that never fires): the defect stays live in the
  CI artifacts and the only protection is a note. This is the same lying-label failure Round 21
  removed from the shipping engine.

## Outcome

The Director ruled **Option B**. The legacy editor and engine were retired in Round 34, Option B
(Order 1). The `moonstudio_legacy` target, its source files, its tools and its four tests were
removed; the product test `moonstudio_legacy_compat` kept only its pre-rename `.apollo` half.
