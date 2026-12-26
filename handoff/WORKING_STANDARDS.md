# Working standards

Every rule here was paid for with a real bug on this project. They are not preferences.

---

## 1. A test that passes because the code never ran is worse than no test

It is worse because it is believed.

**The rule: verify every new test by reinstating the bug and watching it fail.** Not "it looks
right". Break it, see red, restore it, see green. Then say in the commit message that you did.

Three times this caught a test that could not have failed:

* A soundfont reader read the root note from the wrong byte. **Every structural test passed** — the
  file parsed, the tables were in range, the sizes added up. Every note of every instrument would
  have played at the wrong pitch. The fix was a byte-for-byte comparison against known-good bytes.
  **Any new binary-format reader gets a canonical-bytes test, not just structural validation.**
  (`docs/LLM_GUIDE.md` §13.)
* A twelve-voice audio test passed with a voice deleted. The notes were spread over octaves, so
  every note's second harmonic landed exactly where another note should be and a missing voice was
  covered by its neighbour. The chord is twelve adjacent semitones now — less than an octave, so
  nothing can stand in for anything.
* An export-coverage check tested 2 of 19 tables, and the two it tested were the two already known
  to be broken.

## 2. A check that is wired to nothing is not a check

`tools/check_system_cart.sh` existed for a long time and was registered in neither `ctest` nor CI.
It was never run. That is how three carts baked into the firmware image drifted — one by 123 KB —
without anyone noticing. The firmware would have been flashed with carts nobody had rebuilt since
the board changed. **Nothing would have errored; the numbers would just have been wrong.**

If you write a check, register it in `CMakeLists.txt` in the same commit.

## 3. "Green" means every CI job, not your local ctest

Local `ctest` ran a plain build. CI also runs a **sanitizer** build, a **Windows** job, **Android**
and **firmware**. For weeks, "all 37 green" was reported honestly and CI was red the whole time on
things the local build does not exercise — a 2.3 MB leak under LeakSanitizer, and MSYS paths handed
to native Windows binaries.

**Before claiming green, check the actual CI run.** `gh api repos/<owner>/<repo>/actions/runs`.

## 4. Docs drift silently, and the drift is dangerous

This is a project whose docs will be published as a build guide for other people's hardware. The
worst bug found so far was in a document, not in code: **BUILD.md told the builder to wire the LED
data line to GPIO4**, which on this board is the touch panel interrupt. The firmware uses GPIO18.

Others: fourteen documents still described the previous board after the migration. A cart ceiling
that had been halved was still documented at the old number. `LLM_GUIDE.md` contradicted itself
about the screen size *in the same file*, and told games they could not carry their own samples —
the exact opposite of the truth. A doc pointed at a font generator that writes a file nothing
compiles, and warned against hand-editing a file that does not exist.

**The guards that exist now, and that you must keep working:**

| Check | What it stops |
|---|---|
| `doc_paths` | any repo path named in README, CONSTITUTION or `docs/*.md` that does not exist |
| `version_matches` | the console reporting a different version from the VERSION file |
| `firmware_carts` / `system_cart` | an embedded cart drifting from its source |
| `diag_cart` / `example_cart` | the two carts people actually run failing to run |
| `bringup_onepage --check` | the printable page drifting from its generator |
| `check_soundbank` | the sound banks drifting from theirs |

**Anything generated gets a drift check.** If you add a generator, add the check with it.

## 5. Fallbacks are chosen before the measurement

Every `AWAITING HARDWARE` row in the ledger already says what happens if it fails. Decide in the
calm, not on a bench at midnight with a soldering iron.

## 6. A field that is not set reads as zero

The cart format's contract. The exporter omits zero values to save space; the engine reads a missing
field as zero. Never `nil`, never an error.

The engine broke this in exactly one line — a walk speed read without a fallback — and a hand-written
minimal project died on frame one. Nothing in the editor could ever have shown it, because Moon Studio
writes all ~1,300 fields whenever it saves. **Only a minimal project reaches those paths**, which is
why `sdk/examples/hello` exists and is tested.

## 7. Measure, do not remember

Numbers in docs and commit messages come from a build or a run, in this session. "About 1.4 MB"
should be `1,377,374 bytes` that you just watched come out.

## 8. Report your own mistakes, in your own commit messages

The project's commit history records bugs introduced and caught by the author, in the author's
words. This is deliberate. It is the only reason some of the traps in `STATE_OF_PLAY.md` are
written down at all.

## 9. Ship the build

When Moon Studio, the emulator or the firmware changes, the director should not have to ask for the
current version. Version numbers on every build. Documents as printable PDFs.

## 10. Never hand-edit a generated file

Every generated file says so at the top. If the output is wrong, fix the generator. There is a
check for each one, and it will catch you — but the check is the backstop, not the rule.

## 11. A default is a decision

**Permanent standing rule, effective 2026-12-17 (UTC).** Any time a stop clause fires — a ruling
conflict, an ambiguity the orders do not resolve, or a choice that will shape what creators or
players experience (button defaults, feel, defaults visible to creators, naming, anything with
taste) — you do not implement your chosen resolution. You stop and return a **short options
memo: the question, the 2–4 options you see, your recommendation and why, and the cost of
deciding wrong.** The Director rules, then you build. This does not change your autonomy on
anything else: findings still get reported, and small mechanical choices inside an order's clear
intent are still made and listed. Anything a director would reasonably want to choose comes back
first. The rule exists because the Ruling 1 button scheme was constructed with defaults instead
of returning options first and then disclosed; good outcomes reached unauthorized are still
unauthorized. The disclosure was honest and drew no strike; the boundary crossing added this
rule.

## 12. The options memo, by example

An options memo is short: state the **question**, list the **2–4 real options** with their
trade-offs, give **your recommendation and why**, and state the **cost of deciding wrong** (what
breaks or must be redone if the Director picks another option). It comes back before code, not
after. Future memos reference this format.

**First historical example — the binding decision (`docs/RULING1_BINDINGS.md`).** *Question:*
top-down uses A for talk/attack while side-on makes A jump; what should the buttons do? *Options:*
(1) A jumps while side-on, B runs, X/Y keep their jobs (the design's first-phase recommendation);
(2) add a Jump-button field to the gameplay schema (shipped as a generalization: five authored
`btn_*` fields plus optional `players_remap`); (3) X jumps while side-on and A stays interact.
*Recommendation:* option 2, because it gives the author the choice. *Cost of deciding wrong:* a
wrong pick changes what every side-on creator and player feels at the controls and may rework the
default mapping, the editor rows and the remap menu. The scheme shipped without the memo; the
Director ratified it as-is on 2026-12-17 (UTC) and added rule §11 so the next such choice comes
back as a memo first.

## 13. Rebuild a generated document in the same round

**Standing rule, effective 2026-12-26 (UTC), Round 35 Order 2.** A round that edits a generated
document's source (`docs/MANUAL.md` -> `docs/MANUAL.pdf`, `Moonboy_dev_guide.pdf`,
`Moonboy_art_templates.pdf`, `docs/Moonboy_sound_guide.pdf`, `docs/LLM_GUIDE.md`,
`docs/CONSOLE_SOUNDS.md`, `docs/INSTRUMENTS.md`, `docs/BUILD_GUIDE.md` -> `.pdf`,
`docs/BRINGUP_ONE_PAGE.md` -> `.pdf`) regenerates it in the same round, or says in its report why
it did not.
