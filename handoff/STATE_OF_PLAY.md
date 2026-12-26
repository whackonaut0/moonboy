# State of play — reviewed 2026-12-22 (UTC), v0.22.0

**38 tests green on Windows (45 on Linux; 764 checks: 389 core + 375 firmware helpers). Nothing has run on real hardware.**

---

## Where the project actually is

| Piece | State |
|---|---|
| **Core console** | works. Drawing, sprites, maps, input, sound, save |
| **Emulator** | works, bit-identical to the console by design |
| **Firmware** | builds; **never flashed to a board** |
| **Moon Studio** | 23 tabs, authoring works end to end for top-down games and side-on platformers. Retired as the product plan (2026-12-22 UTC); the `moonstudio/` tree still exists and builds. Editor family and roadmap: `docs/EDITORS.md` |
| **Engine (`engine2.lua`)** | top-down games and side-on platformers work end to end (player physics; actors stay top-down in side-on — see below) |
| **Launcher** | works, 320 × 240 |
| **Sound** | works. 3 console instruments, carts bring their own |
| **Docs** | manual, build guide, one-page bring-up, API, LLM guide, ledger |

**The next real event is hardware day.** The board has been specified and the parts list exists; the
one-page checklist (`docs/BRINGUP_ONE_PAGE.pdf`) is written and the diagnostics cart is built for it.

---

## The honest gaps

**The platformer half now works end to end, with scoped limits.** All three phases are complete,
plus Ruling 1 (side-on runs the top-down action block; authored button bindings and the optional
START-menu remap list) and Ruling 2 (shallow-water movement noise in both views). The synthetic-click
editor acceptance test authors a platformer, exports it, and runs it headless. Known limits kept
deliberately: enemies and mounts stay top-down in side-on (Director Ruling 3), pits and the top-left
cover cell are reported-only (Phase 2 findings #3 and #4), and no slopes, ladders, moving platforms
or new cart API were added.

**20 authorable fields are not read by the engine.** Each is listed with a reason in
`name_unread_reason()` in `moonstudio/moonstudio.c`, the guard matches whole field names (it no longer
lets `gravity` hide behind `gravity_on` or comments, and `gravity_on` is explicitly required), and
**the build fails if anyone adds a new unread field without giving a reason.** The five parked
platformer entries are gone; `title` and `move` were exposed as genuinely unread by the fixed guard.

**There is no LED action in Moon Studio.** The console drives its eight LEDs from Lua, but the editor has
no event for them, so a game made entirely in the editor cannot light them. In the ledger as
UNASSIGNED.

**Exported soundfonts are trimmed** (implemented in C in the exporter, `mb_banktrim`): `bank.mbsf`
carries only the instruments the project's sounds use, original numbers kept. Measured on `hello`:
`bank.mbsf` 26,151 B, cart 268,967 B (the full 48-instrument set is 1,108 KB). The editor starts
every project from the 48-instrument default, so the full set is what it starts with, not what ships.

**Task #79 is complete** (Phase B): 60 SAFE sites fixed, 35 KEEP and 4 FOOTGUN documented, and
`tools/check_fallbacks.py` (ctest `moonstudio_engine2_fallbacks`) guards the swept sites. See
`docs/TASK79_FALLBACK_INVENTORY.md`.

---

## Traps in this codebase

These will bite you. They have all bitten somebody.

### `engine2.lua` is one long chunk of locals

A function written **below** its caller is a nil global, and it stays silent until the line that
calls it runs. A strict `_ENV` metatable guard in `tests/engine_test.c` catches it — keep that guard.

Related: Lua has a **200-local limit** per chunk. It has been hit once already and was solved by
folding ~22 state variables into one table.

### Blank references are `-1`, and `-1` is truthy in Lua

`F_REF` fields default to `-1` meaning "blank". Writing `-1` into a cart makes every condition using
it fire, because in Lua only `nil` and `false` are falsy. **The exporter must omit blank refs, not
write them.** This nearly shipped: every trigger would have demanded a nonexistent item.

### Moon Studio writes every field when it saves

~1,300 lines, whether you set them or not. Consequences:

* Comments you put in a `.moonstudio` file disappear on the first save. Explanations go in a README beside it.
* **Code paths that handle missing fields are never exercised by a saved project.** Only a
  hand-written minimal one reaches them. That is what `sdk/examples/hello` is for.

### A cart's soundfont replaces the console's bank wholesale

It does not overlay. A cart carrying `bank.mbsf` cannot reach the console's three instruments at
all. Instrument numbers are never renumbered, and gaps are emitted as empty slots.

### Core vs firmware

Console behaviour in `firmware/` does not reach the emulator, and the divergence shows up only on
hardware. The touch mapping lived there and silently broke small-screen carts on the board while
working perfectly on a laptop. **If both the emulator and the console need it, it belongs in `core/`.**

### Windows CI runs MSYS2 with native binaries

`moonboy-emu` and `moonstudio` are native Windows programs; the shell is MSYS. A `/tmp/...` path means
nothing to them. `tools/_winpath.sh` translates — use it for every path handed to a native binary.
`cygpath` is **not** present in that shell, so the `pwd -W` fallback is the one that actually works.

### The cart pays for what it does not use

`MB_CART_MAX_BYTES` (5 MB) and `MB_LUA_MEM_LIMIT` (2 MB) are **one decision**. They come out of the
same 8 MB of PSRAM. Never move one without the other. There is a long comment in `core/mb_config.h`
with the arithmetic.

---

## Working disk: one copy, one build

Director rule (2026-12-26 UTC, Round 34 Order 3):

- **One working tree:** `moonboy-git/` is the live tree and the only source tree on the disk.
- **One build directory:** keep only the current build (`build-r33/` at this tree). `build/` holds the
  round logs the ledger cites and stays.
- **One older copy as backup:** `C:\moonboy\Moonboy-0.22.0\` (the shipped bundle).
- **Delete the oldest build each time a new build is made.**

---

## Things in flight that nobody has picked up

| | |
|---|---|
| Error sound, sfx 8 | reserved and deliberately unwritten — **the director is writing it himself** in Moon Studio. Leave it alone |
| Boot chime | a placeholder. The director is rewriting it. **Do not "improve" it on your own initiative** |
| Placeholder sprite spec | written (`claude/placeholder-art-spec.md`), art not yet delivered |
| NPC dialogue step list | proposed, never selected |

---

## Open question for the new team

CI artifact upload was blocked by a full storage quota. All 270 old artifacts were deleted on
2026-12-15 at ~11:05 UTC; GitHub recalculates usage every 6–12 hours. At the last check (6h45m in)
it was still reporting the quota. **Every job passes build-and-test; upload is the only failing
step.** Confirm it clears, and if it has not after 12 hours, it is worth raising with GitHub.
