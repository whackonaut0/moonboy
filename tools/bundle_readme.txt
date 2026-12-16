MOONBOY @VER@
Built @DATE@

A handheld games console you build yourself, and the tools to make games for it.
Everything here is free.

START WITH docs/MANUAL.pdf. It is the whole system with pictures - the console, the
firmware, the SDK, and a tab-by-tab tour of the Apollo editor.


WHAT IS IN HERE
---------------

  windows/        Apollo.exe          the editor - double-click it
                  moonboy-emu.exe     the console, on your computer
                  SDL2.dll            needed by both; keep it beside them
                  default.mbsf        the 48 instruments Apollo composes with
                  carts/              sample games

  linux/          apollo2             the editor
                  moonboy-emu         the console
                  default.mbsf        same as above
                  carts/              sample games

  docs/           MANUAL.pdf              read this first
                  BRINGUP_ONE_PAGE.pdf    for the day you power up real hardware
                  HANDOFF.pdf             for anyone taking the project over
                  API.md                  every call a game can make
                  LLM_GUIDE.md            paste into an AI to have it write a game
                  BUILD.md                building the physical console
                  DECISIONS_LEDGER.md     what is settled and what is not

  examples/hello/ the smallest possible game - open hello.apollo in Apollo

  source/         the complete source, exactly as committed


TO RUN A GAME

  windows:  moonboy-emu.exe carts\diag.mbc
  linux:    ./moonboy-emu carts/diag.mbc

Or run it with no arguments for the console's own home screen and cart list.

  arrows = D-pad    Z = A    X = B    A = X    S = Y    Enter = START
  F5 restart   F3 3D on/off   F9 screenshot   F11 fullscreen   Esc menu

"diag" is the diagnostics cart: colour bars, every button, the touch grid, all 50
palettes, a twelve-voice sound test, and what the machine says it is. X moves
forward a page, Y back.


TO MAKE A GAME

Open Apollo, or open examples/hello/hello.apollo in it. Section 7 of the manual
walks through it in nine steps. Keep default.mbsf beside Apollo or there will be
no instruments to compose with.


WHAT IS NOT IN HERE, AND WHY

  The ESP32 firmware .bin     needs ESP-IDF, which was not installed on the machine
                              that built this bundle
  The Android .apk            needs the Android SDK and access to Google's servers

Both are built automatically on every push, and both can be built from source/ on a
machine that has those tools. docs/BUILD.md has the steps.


A NOTE ON WHAT IS FINISHED

Nothing here has run on real hardware yet. Everything works in the emulator and the
firmware builds, but the first board has not been assembled. Top-down games work end
to end; side-on platformers can be authored in the editor but the engine does not
read those settings yet. docs/DECISIONS_LEDGER.md is the honest list.


Wild Nature Games
