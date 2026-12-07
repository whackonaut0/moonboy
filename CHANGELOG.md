# Moonboy changelog

Versions are `MAJOR.MINOR.PATCH`. Before 1.0 the minor number moves whenever a build
adds or changes something you would notice; the patch number moves for fixes alone.
Every binary prints its version and build date (`moonboy-emu --version`), Apollo shows
both in its title bar and in the bottom right corner, and every package is named with
the version, so two zips on a desktop can always be told apart.

## 0.8.0 - 2026-12-07

**Changed — the phone views, after using them**
- **The d-pad is the director's own art.** It was four thin capsules; it is now four fat buttons,
  drawn from `assets/dpad.png` with a pressed frame per direction. Nearest-neighbour, so pixel art
  stays pixel art at any size.
- **Full screen now means the biggest picture, not a smaller one.** Two separate mistakes made it
  shrink. The two view buttons reserved a strip at the bottom of the shell, squeezing the device to
  make room for them; they float over the lower bezel instead. And the pad view fitted the picture
  into whatever was left above its controls, so FULL SCREEN + PAD could show a smaller Moonboy than
  the shell did - the controls float over the picture now, the way a phone does it.
- **The back button goes home.** In a fullscreen view it brings the shell back and goes to the home
  screen in one press, so the clean view - which draws nothing to aim at - can always be left without
  knowing where the invisible buttons are. X + Y + START still works.
- `--check-views` now holds full screen to being at least as large as the shell showed it, which is
  the rule that was broken, and checks that the two buttons never cover the device's screen.

## 0.7.1 - 2026-12-07

**Fixed**
- The picture sheared diagonally and walked off the right-hand edge after loading a cart whose screen
  size differs from the home screen's. The screen size became the cart's choice in 0.6.0, but the
  emulator built its texture once at startup and kept it, so SDL then wrote rows of the cart's width
  into rows of the old width. That does not fail or log anything - it just slides each row further
  right than the one above it. The texture follows the cart now.
- `--check-screen-sizes` holds the texture to the picture's size across repeated changes, so this
  cannot come back unnoticed.

## 0.7.0 - 2026-12-07

**Added — the sound effects editor**
- A sound effect is one instrument playing up to 32 notes. You could always type those notes, and you
  still can, but nobody finds a laser they like by reasoning about semitones. So the SOUNDS tab now
  has sliders that write the notes for you: starting note, how long, **slide** (how far the pitch
  travels - this one slider is most of what makes a laser a laser), **arpeggio**, **wobble**,
  **fade in / fade out / loudest**, and **scatter** for explosions and static.
- **Keep to** snaps every note to a scale, so a scattered or randomised sound still sounds like music
  rather than noise. That is what makes Randomize usable instead of a novelty.
- **Randomize** rolls a whole new sound and **Mutate** nudges the one you have, so you can walk
  towards what you are after. Both play it immediately.
- Twelve starting points as one click each: Blip, Coin, Jump, Laser, Hurt, Explosion, Powerup,
  Footstep, Pickup, Alarm, Sweep, Thud. You are never looking at zeros.
- Turn the shape off and the notes are yours to place by hand; nothing overwrites them. A new project
  now seeds one sound of each kind so both ways of working are visible.
- `--check-shapes` compiles and renders every starting point, 300 random rolls and 200 mutations in a
  row through the console's own mixer, and fails if any is silent or will not compile. It caught a
  real one on its first run: randomising the length of a looping family left the loop pointing past
  the last note, and the console refused the whole sound.

**Fixed**
- A dropdown whose option list was not the instrument bank drew as empty, showing "-" whatever its
  value was. Four of the new fields hit it at once. A list that ends in NULL now counts itself.
- The include guard in gamedata.h closed a third of the way down the file, leaving everything below
  it unprotected. Nothing had included that header twice, so it had never shown.

## 0.6.0 - 2026-12-07

**Added**
- Two buttons under the device in the emulator, which is the only way into these on a phone:
  **FULL SCREEN** puts the picture up on its own with nothing drawn over it - a Moonboy running on a
  shelf - and **FULL SCREEN + PAD** puts the picture up with touch controls.
- **Hold X + Y + START for three seconds** to come back from either. A bar across the top fills while
  you hold, so the wait does not feel like nothing happening. It is the same chord in both views
  because the clean view draws nothing to aim at: you are pressing where the buttons would be.
  START held on its own still goes home; the chord claims START only when X and Y are held with it.
- In the clean view the controls are NOT passed to the game, so a thumb resting on the glass cannot
  play it by accident. The chord still reads through. In the pad view everything works normally.
- The picture takes whichever hole the pad leaves is larger - above the controls on a tall phone,
  between them on a wide one - rather than always sitting above them.
- `--check-views` checks every layout; `--view-png PREFIX --view-size W H` draws all three.

**Fixed**
- The screen-only view assumed a 160x120 cart. It now uses whatever size the cart asked for.
- A build that does not go through the root CMakeLists (the Android app has its own) no longer fails
  to compile over the new version defines; it reports `0.0.0-dev` instead.

**Known gaps**
- The Android APK is NOT rebuilt in this release. The change is in `emu/main.c`, which the APK
  compiles, so it will appear in the next APK build - but that needs the Android SDK.

## 0.5.0 - 2026-12-07

**Added**
- A real instrument bank. 48 instruments cut from the Versilian Community Sample
  Library (CC0): pianos, harpsichord, FM keys, pipe organ, harps, strumstick, dan
  tranh, psaltery, kalimba, sax, saxello, recorders, ocarina, harmonica, didgeridoo,
  marimba, vibraphone, xylophone, glockenspiel, balafon, tubular bells, hand chimes,
  and a full kit. 1105 KB of the 1536 KB budget.
- `tools/build_vcsl_bank.py` selects and trims the samples; the octave of each one is
  measured from the recording rather than read off its file name, because VCSL names
  octaves inconsistently between instruments.
- `tools/check_bank_pitch.sh` plays nine pitched instruments on the console and fails
  if any sounds an octave from the note it was asked for.
- Version and build date on every binary, and this file.

**Fixed**
- Changing the editor's colours crashed Apollo. Both pickers cleared their own target
  pointer in the middle of drawing their list, and the next row read through it. The
  sprite picker had the same bug. `ui_test` now clicks a colour, so neither can
  come back quietly.

**Changed, and it breaks things**
- **Instrument numbers all moved.** The old bank had 23 synthesised instruments; the
  new one has 48 recordings, in a different order. Any `inst=` in an `sfx.txt`, or any
  `inote()` in Lua, now names a different instrument than it did before 0.5.0.
  The system cart and the SDK carts have been remapped by hand; a game of your own
  written before this build needs the same treatment. `docs/INSTRUMENTS.md` is the
  list. A drum kit used to be one instrument whose note chose the drum - each drum
  now has its own number instead.
- The boot jingle keeps its tune but plays on the new bank: the falling cascade is
  the Vibraphone (the one glassy bell that still sounds like itself three octaves
  down) and the sparkle over it is the Concert Harp.

**Known gaps**
- The sound effects editor, the piano roll and the tracker are not built yet, in that
  order. The SOUND and MUSIC tabs play what is in them but are awkward to author with.
- Actors cannot be placed on maps. Enemies, NPCs and mounts can be authored in full
  with nowhere to put them. This is the largest hole in the editor.
