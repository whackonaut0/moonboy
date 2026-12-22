# Moon Studio bug hunt — Round 18, Wave 1 and the polish wave

Adversarial sweep of the editor, the launcher and the day-one sample carts, 2026-12-17 (UTC).
Polish wave: 2026-12-18 (UTC).
Findings are ranked by severity. Fixed items each have a regression test that was seen to fail
before the fix and pass after it (break-it-watch-it-fail, `handoff/WORKING_STANDARDS.md` §1).

The four-word rubric for every judgment: **easy, intuitive, feature-rich, efficient.**

## Fixed in this wave

| # | Severity | Finding | Fix | Regression test | Evidence |
|---|---|---|---|---|---|
| 1 | Critical (crash) | `--tab 999` and `--tab -3` segfaulted the editor before the first frame: the tab number indexed past the tab arrays. A typo on a test flag was a crash. `--skin` had no range check either. | Clamp `--tab` and `--skin` at parse time and guard the tab index again at the top of `editor_frame` (`moonstudio/moonstudio.c`). | `tools/check_cli_args.sh` (ctest `moonstudio_cli_args`), 5 invocations under SDL's dummy driver, including `--frames -5` with `--shot`, which used to never quit. | red `/c/tmp/r18_cli_args_red.log` (`--tab 999 exited 139`); green `/c/tmp/r18_cli_args.log` |
| 2 | High (silent wrong value) | **Reference dropdowns shared one list.** Every `F_REF` field in a form wrote its choices into one `static const char *names[257]`. A later reference field in the same frame overwrote it, so an open list showed another table's names and picking a row wrote an index from the wrong table. The TRIGGERS form has a dozen such fields. This is the `ui_dropdown` species: the value looked set and was not the one shown. | One choice list per field slot in `ui_form` (`moonstudio/schema.c`). | `moonstudio_widgets_respond` (`moonstudio/ui_test.c`) — a two-field form: open the first list, read its labels back through `ui_popup_label`, pick row 2, check only the first record's field changed. | red `/c/tmp/r18_ui_red.log` (`the open reference list shows [New other 1]`); green `/c/tmp/r18_ui_green.log` |
| 3 | High (stuck UI) | **An open dropdown survived a tab switch.** `ui_end` said in its comment it closed a list whose owner was not drawn that frame, but it did not. Switch tabs with the keyboard while a list was open and the list stayed painted over the new tab forever; clicks on it did nothing and nothing closed it. | `ui.c`: the owner marks the list as seen each frame it is drawn; `ui_end` closes a list that was not seen. Also closes one scrolled out of view. | Same test file: open a dropdown, draw a frame without its owner, require `!ui_popup_open()`. | red `/c/tmp/r18_ui_red.log` (`a dropdown stayed open after its owner stopped being drawn`); green `/c/tmp/r18_ui_green.log` |
| 4 | Medium (stale data shown as fresh) | **Reload reloaded only the project file.** It kept the old map, actors and cover on screen while the status line said "Reloaded". A map edited or replaced on disk did not appear; worse, an export after "Reloaded" used the stale map in memory. | Reload now also reads the `.world` file and `cover.png`, and clamps the sheet selection (`moonstudio/moonstudio.c`). | `moonstudio_platformer_e2e` (`moonstudio/moonstudio.c`, `tools/check_platformer_e2e.py`) now edits a cell in the saved world file, clicks reload, and requires the map in memory to match the file. | red `/c/tmp/r18_e2e_reload_red.log` (`reload kept the old map cell (0, expected 8)`); green `/c/tmp/r18_e2e_reload.log` |
| 5 | Medium (silent wrong value) | **A typed number past its maximum snapped silently.** Typing `25` in a field whose maximum is 20 showed `25` while typing and `20` after Enter, with no word that the value had been clamped. | `number_box` (`moonstudio/ui.c`) keeps showing the typed digits while typing; on commit it applies the clamped value and posts a one-line status message: `clamped to 20`. `ui_notice_take` carries the message to the editor status line (`moonstudio/moonstudio.c`). | `moonstudio_widgets_respond` (`moonstudio/ui_test.c`): type `25` into a field with maximum 20, require no message while typing, then press Enter and require value 20 and notice `clamped to 20`. | red `/c/tmp/r19_ui_red.log` (`number clamp gave notice [(none)], wanted [clamped to 20]`); green `/c/tmp/r19_ui_green.log` |
| 6 | Low (invisible insertion point) | **Multi-line text boxes drew the caret at the start of the first line.** Home/End moved the insertion point with no visible change. | `edit_run` multiline branch (`moonstudio/ui.c`) computes the caret line and column from the insertion point and draws the caret there. | Same test file: click into the multi-line box, type `AA`, press Enter, type `BB`; require `ui_caret_rect` to match the second-line position after `BB`. | red `/c/tmp/r19_ui_red.log` (`multiline caret y = 309, wanted 331 (second line)`); green `/c/tmp/r19_ui_green.log` |
| 7 | Low (silent refusal) | **A full text field ignored further typing silently.** No message, no counter, no hint. | `edit_run` (`moonstudio/ui.c`) posts `field is full` through the same status-line mechanism when typed text does not fit; the multiline Return path does the same. | Same test file: fill the field to its limit, type once more, require the text not to grow and a notice saying the field is full. | red `/c/tmp/r19_ui_red.log` (`full text field posted [(none)]`); green `/c/tmp/r19_ui_green.log` |
| 8 | Low (stray `--flag` taken as filename) | **`--tab` with no value, and any unrecognised `--flag`, was taken as a project filename.** | `main` (`moonstudio/moonstudio.c`) rejects unknown or valueless options with `unknown or incomplete option: <flag>` on stderr and exit code 2; valid-flag paths are unchanged. | `tools/check_cli_args.sh` (ctest `moonstudio_cli_args`) adds `--tab` with no value and unknown `--frobnicate`; both must exit nonzero and name the flag. | red `/c/tmp/r19_cli_args_red.log` (`--tab with no value exited 0, wanted a refusal`); green `/c/tmp/r19_cli_args.log` |

## Found, not fixed in this wave

None. All four findings (typed-number snap, multiline caret, silent full text field, stray `--flag` as filename) are fixed in the polish wave above.

## Sweeps that came back clean

| Sweep | What was tried | Result |
|---|---|---|
| Hostile project files | Extreme ints, NaN/inf floats, 2000-character title, 5000-character text, an unknown section, art pointing at missing files, 200 KB of random bytes as both `.moon` and `.moon.world`, 5000 duplicate `[enemy 0]` records, maps sized 0, negative and 99999, layer numbers 99 and −4, an actor line with 500-character tag | All four exported without a crash and packed a cart (`/c/tmp/r18_adv/w1.log`–`w4.log`) |
| Save/load round trip | `moonstudio_selftest` (tables, cover, art, undo, names) | Pass |
| Every field reaches the cart | `moonstudio_export_covers` / `moonstudio_export_cart` | Pass |
| Sample carts smoke suite | `slope`, `storm`, `hello` (exported from the project, then run), `dots`, `tiles`, `coroutine`, `cover`, plus `diag` and `template` — headless, 200 frames each | All nine run (`/c/tmp/r18_sample_carts.log`). Now a permanent ctest: `sample_carts` (`tools/check_examples.sh`, `CMakeLists.txt`) |
| Launcher: zero games | Directions, A, START, settings, back | Running, exits 0 (`/c/tmp/r18_launcher_edges.log`) |
| Launcher: one game | Hero centred, both neighbour panels empty; settings round trip; launch | Running, exits 0 |
| Launcher: two games | Neighbour one side, empty the other; wrap both ways; launch | Running, exits 0 |
| Launcher: many games (7) | Carousel wrap past both ends, selector meter, settings, launch | Running, exits 0 |
| Launcher: corrupt cart only | Select it, launch it, open settings | Falls back to the home screen with "cannot start …", exits 0, no blank screen |
| Launcher: corrupt and valid together | Refuse the bad card, then launch the good one | Running, exits 0 |
| Launcher: volume/brightness at the ends | Volume 100 + RIGHT, LEFT | Clamped to 0–100 in `core/mb_lua.c` `sys.set`; no overflow |

Not driven headlessly: removing a cart file while the Settings screen is open. The launcher only
re-reads the card list at start and on F5, and the failure path when a listed cart is gone is the
same `load_cart` failure that the corrupt-cart case exercises and that falls back to the launcher.
This is stated as a limit of the test, not as a pass.

## Standing reminders in this wave

- `sfx 8` and the boot chime untouched.
- Internal Pass 2 identifiers untouched. (Historical note from that wave: the user-facing rename to
  Moon Studio was ruled in Round 27, 2026-12-19 UTC. Editor family and roadmap: `docs/EDITORS.md`.)
- No engine, physics or cart-API change.
- No tool attribution anywhere.
