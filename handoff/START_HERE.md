# Start here

You are taking over the Moonboy project. This folder is everything you need to pick it up cold.

**Read these four files, in this order, before touching anything:**

| | |
|---|---|
| 1. `handoff/START_HERE.md` | this file — what the project is and how to begin |
| 2. `handoff/GOVERNANCE.md` | who decides what. **Read before your first change.** |
| 3. `handoff/WORKING_STANDARDS.md` | how work is done here. These are not style preferences; they were each paid for with a bug |
| 4. `handoff/STATE_OF_PLAY.md` | where things stand, what is open, and the traps in this codebase |

Then read `docs/DECISIONS_LEDGER.md`, which is the live record of what is settled and what is not,
and `docs/MANUAL.md`, which is the whole system explained with pictures.

---

## What Moonboy is, in one page

A DIY handheld games console — a spiritual successor to the Game Boy Color — built around an
**unmodified commercial dev board**, not a custom PCB. Plus the tools to make games for it:

* **The console** — Waveshare ESP32-S3-Touch-LCD-2.8, 320 × 240, firmware in C/ESP-IDF.
* **Moon Studio** — the free GB-Studio-style editor in this tree (`moonstudio/`). Games can be made in it with no code at all. Moon Studio is retired as the product plan; the Director's editor family and roadmap are in `docs/EDITORS.md`.
* **The SDK** — Lua 5.4, for people who do want code.

Everything is free and open. The project is also explicitly designed so that **people can write
games for it with an AI**: `docs/LLM_GUIDE.md` is written to be pasted into a model's context. The
intended workflow is copy-and-paste between a creator and whichever model they like — *not* a plugin
and *not* a local model wired into the editor.

**The first physical board has not been assembled yet.** Everything works in the emulator. Nothing
has run on real hardware. Treat every hardware claim as an expectation until somebody measures it.

---

## Get it running

```
git clone <the repo>
cd moonboy
cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux
ctest --test-dir build-linux          # 44 tests must pass (37 on Windows)
```

Needs CMake, a C compiler, SDL2, Python 3 with Pillow.

```
build-linux/emu/moonboy-emu sdk/carts/diag        # run the diagnostics cart
build-linux/moonstudio/moon-studio                        # open the editor
```

Make a game:

```
build-linux/moonstudio/moon-studio sdk/examples/hello/hello.moonstudio --export /tmp/hello
build-linux/emu/moonboy-emu /tmp/hello.mbc
```

Firmware (needs ESP-IDF 5.5.4+): `cd firmware && idf.py set-target esp32s3 && idf.py build`.

---

## The shape of the code

| | |
|---|---|
| `core/` | the console itself — portable C, no platform code. Both the firmware and the emulator use it unchanged |
| `firmware/` | ESP32-S3 firmware. The only platform-specific console code |
| `emu/` | desktop emulator. Bit-identical to the console: all audio maths is integer-only |
| `moonstudio/` | the Moon Studio editor (in tree, still builds). SDL2. `engine2.lua` is the game engine that Moon Studio-made carts run on. Editor family roadmap: `docs/EDITORS.md` |
| `sdk/carts/` | `diag` (hardware diagnostics), `slope`, `storm` |
| `sdk/examples/hello/` | the smallest possible game |
| `system/` | the launcher — itself a Moonboy cart, not firmware code |
| `tools/` | generators and checks. Everything generated has a check that it has not drifted |
| `docs/` | the manual, build guide, bring-up, API, LLM guide, the ledger |

**The split between `core/` and `firmware/` is load-bearing.** If you find yourself putting console behaviour in
`firmware/`, it probably belongs in `core/` where the emulator gets it too. Three bugs have been
"works in the emulator, broken on the board" and every one came from logic that lived on one side.

---

## Your first day

1. Build it, run `ctest`, see 44 pass on Linux (37 on Windows).
2. Run `sdk/carts/diag` in the emulator and press X through all six pages.
3. Open `sdk/examples/hello/hello.moonstudio` in Moon Studio, export it, run it.
4. Read the ledger.
5. Then ask the director what he wants.

Do not start by refactoring. The codebase has sharp edges that are deliberate and documented; find
out which is which before you move anything.
