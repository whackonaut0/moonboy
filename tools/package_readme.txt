MOONBOY 0.10.0
==============

Apollo.exe is the Moonside Editor (the file is still named Apollo.exe until the rename finishes). moonboy-emu.exe is the console. Keep them in the same folder - the
editor's "play" button looks for the emulator right next to itself, and SDL2.dll has to stay here
for both of them.

MAKING A GAME AND PLAYING IT
  1. Open Apollo.exe. It starts a new project with a few things already in it.
  2. Build something: ART to bring in sprites, TILES and MAP to paint, then tick "Place actors on
     this map" to put enemies and NPCs down in it.
  3. Press "save" first. The editor saves next to itself as project.moon (and project.moon.world).
  4. Press "export". That writes project.mbc beside it - that is the cart.
  5. Press "> play" to open it straight away, or drop project.mbc on moonboy-emu.exe any time.

IF IT SAYS "NO GAMES FOUND"
  The emulator looks in the carts folder beside moonboy-emu.exe. Its window title says exactly which
  folder it looked in. Put .mbc files there and press F5 - it looks again without restarting.

THE GAMES IN carts/
  The emulator finds anything in the carts folder beside it, so it opens with a list rather than
  "NO GAMES FOUND". MOON SLOPE is the downhill one. These samples are hand-written Lua, not Moonside Editor
  projects - there is no way to open them in the editor, because Moonside Editor writes Lua out and has
  never read any in. Your own games, made in Moonside Editor, stay editable in Moonside Editor: the .moon file is the
  thing you keep, and the .mbc is what it builds.

YOUR PROJECT FILE
  project.moon is plain text, safe to keep in version control, and it carries a format number.
  A project saved by this build opens in later ones, and a project from a later build opens here
  with a note about anything this build has never heard of. There is a real saved project frozen
  into the source tree that every build has to be able to open, so this does not quietly rot.

THE EMULATOR, ON A DESKTOP
  Alt+Enter   full screen, and again to leave it
  F2          show or hide the handheld around the screen
  F5          reload the cart          F9  screenshot
  Arrows      D-pad     Z=A  X=B  A=X  S=Y  Enter=START     Esc  menu, or quit
  There are no on-screen buttons here; those are for the phone build.
