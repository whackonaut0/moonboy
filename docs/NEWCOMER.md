# Newcomer path: the bundle and the source tree

Moonboy comes in two shapes, and the first command is different for each. This page is the short
path from "I have the files" to "the console runs".

The rest of `README.md` assumes a source checkout when it talks about `build-linux/`. That is true
for a git clone and for the source zip inside the bundle, but not for the download bundle itself.

The editor in this tree is **Moon Studio** (`moonstudio/`). The Director's editor family and
roadmap are in `docs/EDITORS.md`; Moon Studio is retired as the product plan but still exists
and builds.

## The two shapes

| | Distribution bundle (`Moonboy-<version>/`) | Source tree (git clone, or the bundle's source zip unpacked) |
|---|---|---|
| What it is | Ready to run. No compiler needed | Everything needed to build |
| What it holds | `windows/` (`Moon Studio.exe`, `moonboy-emu.exe`, `SDL2.dll`, `default.mbsf`, `carts/`), `linux/` (`moon-studio`, `moonboy-emu`, `default.mbsf`, `carts/`), `docs/`, `examples/hello/`, `CHANGELOG.md`, `VERSION`, `READ-ME-FIRST.txt`, and `source/moonboy-source-<version>.zip` | `CMakeLists.txt`, `core/`, `emu/`, `moonstudio/`, `firmware/`, `sdk/`, `docs/`, `data/`, `tools/`, `tests/` |
| Does it have a `build-linux/` folder? | No | No |
| To run a game | Use the binaries in `windows/` or `linux/` | Build first, then use `build-linux/emu/moonboy-emu` |
| To build | Unpack `source/moonboy-source-<version>.zip` into a new folder, then follow the source steps below | Follow the source steps below |

The bundle does not include the ESP32 firmware `.bin` or the Android `.apk`. Both are built by CI
and can be built from source; see `docs/BUILD.md`.

## Where the build directory comes from

`build-linux/` is **created by `cmake`**, not shipped in the bundle and not stored in git. The same
is true of `build/` in the CI workflow. The name is just a name: `cmake -S . -B <folder>` creates
`<folder>` and writes the build there.

If `build-linux/` does not exist before your first command, that is normal. The folder appears when
you run `cmake -S . -B build-linux`.

The build commands in `README.md`, `docs/BUILD.md` and `docs/MANUAL.md` are for a folder that has
`CMakeLists.txt` at its top. Run them from the bundle's top folder and they fail with:

```
CMake Error: The source directory ".../Moonboy-0.22.0" does not appear to contain CMakeLists.txt.
```

That is not a broken download. You are in the bundle, not in the source tree.

## First day with the distribution bundle

No build is needed. Run these from the top folder of the unpacked bundle.

**Windows** (cmd or PowerShell):

```
windows\moonboy-emu.exe windows\carts\diag.mbc
windows\Moon Studio.exe examples\hello\hello.moonstudio
```

Keep `SDL2.dll` and `default.mbsf` beside the two `.exe` files. The editor looks for `default.mbsf`
beside itself; without it there are no instruments to compose with.

**Linux**:

```
linux/moonboy-emu linux/carts/diag.mbc
linux/moon-studio examples/hello/hello.moonstudio
```

To export the hello example and run the cart without opening the editor window:

```
windows\Moon Studio.exe examples\hello\hello.moonstudio --export out_hello
windows\moonboy-emu.exe out_hello.mbc
```

Linux uses the same command with `linux/moon-studio` and `linux/moonboy-emu`. `--export out_hello`
writes the loose files to `out_hello/` and the cart to `out_hello.mbc`.

## First day from source

Use this for a git clone, or for the source zip inside the bundle:

```
unzip source/moonboy-source-0.22.0.zip -d moonboy-src
cd moonboy-src
```

**Linux** (Debian/Ubuntu packages: `sudo apt install build-essential cmake libsdl2-dev python3`):

```
cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux
ctest --test-dir build-linux
build-linux/emu/moonboy-emu sdk/carts/diag
```

**Windows under MSYS2** (UCRT64 shell). Install the same packages the Windows CI job uses:

```
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-SDL2 \
  mingw-w64-ucrt-x86_64-python-pillow diffutils
```

Then, from the top of the source tree:

```
cmake -S . -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux
ctest --test-dir build-linux
build-linux/emu/moonboy-emu.exe sdk/carts/diag
```

To try the hello example from the command line after a build:

```
build-linux/moonstudio/moon-studio sdk/examples/hello/hello.moonstudio --export out_hello
build-linux/emu/moonboy-emu out_hello.mbc
```

On Windows the two binaries end in `.exe` (`build/moonstudio/Moon Studio.exe` and `build/emu/moonboy-emu.exe`).

## Windows: why ctest shows fewer tests than Linux

`emu/CMakeLists.txt:24-37` registers seven tests only when the host is UNIX. On Windows, `ctest` registers
**41 of the 48 tests** at this tree (measured 2026-12-22 UTC; the 0.22.0 bundle's source zip registered 30 of 37; Round 14's
tree registered 32 of 39 before the two platformer regression tests). This is the same seven tests
missing in both cases, and it is deliberate, not a defect:

- `emu_views`
- `emu_screen_sizes`
- `system_cart_current`
- `soundbank_current`
- `shell_dims_current`
- `shell_layout`
- `system_cart_runs`

All seven run by hand under MSYS2 from the top of the source tree, after the build. In an MSYS2
UCRT64 shell:

```
build-linux/emu/moonboy-emu.exe --check-views
build-linux/emu/moonboy-emu.exe --check-screen-sizes
bash tools/check_system_cart.sh build-linux/emu/moonboy-emu.exe
bash tools/check_soundbank.sh
bash tools/check_shell_layout_current.sh
build-linux/emu/moonboy-emu.exe --check-layout
bash tools/check_system_cart_runs.sh build-linux/emu/moonboy-emu.exe sdk/carts
```

The shell scripts use `python3`; make sure the MSYS2 environment has a Python on `PATH`. CI uses the
same commands.

## What was run for this page

On 2026-12-17 these commands were run from fresh extractions on Windows under MSYS2 UCRT64:

- The bundle's prebuilt `windows/moonboy-emu.exe` ran `carts/diag.mbc` headless for 60 frames
  (`state=running`), the bundle's `windows/Moon Studio.exe` exported `examples/hello/hello.moonstudio` to
  `out_hello.mbc`, and the emulator ran that cart (`state=running`). The README build command run
  from the bundle root failed as described above.
- The bundle's `source/moonboy-source-0.22.0.zip` was extracted into a new folder, built into
  `build-linux/` with the MSYS2 commands above, and all 30 registered tests passed.
- A fresh archive of the Round 14 tip was extracted the same way. All 32 tests then registered
  passed, including `bringup_onepage`, which now uses the Python interpreter CMake finds. The
  current tree adds `topdown_trace`, `runtime_platformer`, `moonstudio_platformer_e2e`, `sample_carts`,
  `launcher_edges`, `moonstudio_cli_args` and `build_guide_check`, so Windows registers 41 of 48 tests (measured 2026-12-22 UTC).
- The seven UNIX-gated tests were run by hand under MSYS2 and all seven passed.

The Linux commands are the same commands the Linux CI job runs. They were not run on a Linux host
here because the test machine is Windows.
