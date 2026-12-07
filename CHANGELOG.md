# Moonboy changelog

Versions are `MAJOR.MINOR.PATCH`. Before 1.0 the minor number moves whenever a build
adds or changes something you would notice; the patch number moves for fixes alone.
Every binary prints its version and build date (`moonboy-emu --version`), Apollo shows
both in its title bar and in the bottom right corner, and every package is named with
the version, so two zips on a desktop can always be told apart.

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
