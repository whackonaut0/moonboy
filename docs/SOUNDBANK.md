# The Moonboy sound bank: how to replace it with your own

**Games carry their own instruments.** The console's own bank is three instruments - Concert Harp (6), Marimba (19) and Vibraphone (20), about 131 KB in flash - for its launcher and menu sounds, unlike the 50 palettes, which are fixed and which a game may not change. A game picks an instrument by number (`inote(inst, midi, frames)` in Lua, `inst=N` in `sfx.txt`) out of the soundfont it shipped in its own cart, in `bank.mbsf` (the cart carries it in the format `core/mb_bankblob.c` reads). The soundfont the Moon Studio editor starts a project from is the 48-instrument `data/soundfonts/default.mbsf`, 1,108 KB, listed in `docs/INSTRUMENTS.md`. On export it writes a trimmed copy into `bank.mbsf`: only the instruments the project's sounds use, with their original instrument numbers kept (unused slots below the highest kept number stay empty). A project with no sounds writes no `bank.mbsf` at all and falls back to the console's three instruments.

**A cart's soundfont replaces the console's bank wholesale while that cart runs.** The console's three are not available to that cart, and the cart's instruments are not added to them. A cart with no `bank.mbsf` falls back to the console's three.

**The default cart soundfont is Moonboy VCSL.** It is `data/soundfonts/default.mbsf`, the full 48-instrument Versilian Community Sample Library set (75 samples, 1,108 KB), listed in `docs/INSTRUMENTS.md`. Its licence is CC0 1.0 (public domain dedication). A smaller game can ship a smaller soundfont; the exporter trims down to the instruments your sounds use, and you can replace the starting soundfont or build your own with the routes below.

## What you need to know before you build your own

| Limit | Value |
|---|---|
| Instruments | up to 128 (numbered 0..127) |
| Samples / zones in total | up to 1023 each |
| Zones per instrument | up to 255 |
| Length of one sample | up to 65535 frames (about 3 seconds at 22050 Hz) |
| Total sample data | 1536 KB (the builder stops with a message when it is exceeded). The app partition of the firmware is 4 MB; the console's own three-instrument bank is about 131 KB |
| Sample format in the console | 8-bit mono, at most 22050 Hz. The builder converts whatever you give it (16/24-bit, stereo, other rates) |
| Sample voices at once | 12, shared by music lanes, `inote()` and notes that are dying away |

The console's own bank is compiled into the firmware (`core/mb_soundbank.c`, generated from `data/soundbank/`), so changing it means a new firmware image and a new emulator build. A cart cannot change the console's bank; it can carry its own `bank.mbsf`, which replaces the console bank while the cart runs. Build a cart soundfont with `tools/make_soundbank.py build <folder> --blob out.mbsf`.

## Route 1: a folder of WAV files (any source you own or that is CC0)

1. Make a folder (copy `data/soundbank/` as a model). Put the WAV files in `samples/`.
2. Write `bank.txt` (`;` starts a comment):

```
bank "My bank"
license "CC0 1.0 (public domain dedication)"      ; write what is really true for YOUR files
credit "Sample set name, author, link"             ; may be repeated
maxrate 22050

instrument 0 "Soft Piano" attack=0 decay=1500 sustain=0 release=160
    zone C-1-B3 samples/piano_c3.wav
    zone C4-G9  samples/piano_c5.wav
instrument 1 "Drum Kit" release=40 oneshot
    zone C2 samples/kick.wav                       ; one key = one drum
```

* `attack`, `decay`, `release` are milliseconds, each 0 to 2128 (the engine rounds to its 8.3 ms tick), `sustain` is a percentage. Defaults: attack 0, decay 0, sustain 100, release 40.
* The instrument name is 1 to 23 plain ASCII characters.
* `oneshot` means the sample always plays to its end, whatever the length of the step (use it for drums).
* `zone LO-HI file.wav` says which keys play that file. Keys are written `C4` (middle C), `F#3`, `Bb2`, or a MIDI number. Zones inside one instrument must not overlap.
* The root key (which key the recording is at), the tuning and the loop points are read from the WAV's `smpl` chunk (sample editors write it). You can give them in `bank.txt` instead: `root=C3`, `loop=1200-8800` (frames) or `loop=none`, `tune=CENTS`, `rate=HZ` (store at a lower rate to save space).
* A sample without a loop plays once and then ends (after a short fade of at most 64 frames). A sample with a loop sustains for as long as the key is held.

3. Build and check:

```
python3 tools/make_soundbank.py build MYFOLDER --out /tmp/mybank   # look at the result first; the console's own bank is left alone
python3 tools/make_soundbank.py build MYFOLDER                     # writes core/mb_soundbank.c and docs/INSTRUMENTS.md
```

`python3 tools/make_soundbank.py build --check` (run by `ctest` as `soundbank_current`) fails if `core/mb_soundbank.c` and `docs/INSTRUMENTS.md` no longer match `data/soundbank/`.

Each sample is resampled with a windowed-sinc filter to at most `maxrate`, and scaled so its loudest point is full scale (every instrument therefore starts at a similar loudness; the volume of a note is set per step or per `inote()` call).

## Route 2: a SoundFont (.sf2) file

```
python3 tools/make_soundbank.py import-sf2 MYFONT.sf2 data/soundbank_mine --list        # what is inside
python3 tools/make_soundbank.py import-sf2 MYFONT.sf2 data/soundbank_mine --gm            # General MIDI layout (programs 0..127; the drum kit replaces 127)
python3 tools/make_soundbank.py import-sf2 MYFONT.sf2 data/soundbank_mine --map 0:0=0 --map 0:24=1 --map 128:0=21   # BANK:PRESET=INSTRUMENT
```

Without `--gm` or `--map`, the presets are numbered in the order they appear in the file. `--gm` and `--map` are alternatives. This writes WAV files and a `bank.txt` into the output folder so you can read and edit them before building (Route 1, step 3).

What the importer takes: key ranges, root key, fine tuning, loop points and the volume envelope (attack, decay, sustain, release; read from the zone closest to middle C, each clamped to 2 seconds). What it ignores: filters, reverb and chorus, LFOs, modulators, panning, hold and delay times, and velocity layers (it uses the layer that answers to velocity 100). Only the left channel of a stereo pair is used. Drum kits (bank 128) are imported as `oneshot` and their loops are ignored. Overlapping zones are resolved, and neighbouring identical zones are merged.

It was tested on one third-party SoundFont for pitch (two keys checked against the expected frequency by FFT); that file is not shipped with Moonboy. A full General MIDI font is usually bigger than the 1536 KB budget; the builder then reports the size and stops, and you reduce it with `--map` (choose fewer instruments) or `rate=` (a lower sample rate).

## Licence checklist for the final bank

* The bank's licence is whatever applies to the samples you put in. `bank.txt` carries a `license` line and `credit` lines; they are copied into `docs/INSTRUMENTS.md`. Fill them in truthfully.
* CC0 sources need no credit by law, but crediting them is polite and makes the build guide honest. If any source is CC BY or similar, the credit is required.
* Check each source's own terms before it goes in; a pack that is "free to use" is not always CC0.

## Not checked yet

* How the bank sounds on the real speaker, how much CPU 12 voices take on the ESP32-S3, and the speed of reading samples from flash while the screen is drawing: all untested until the board arrives (see `docs/BRINGUP.md`, section D).
* The console's three instruments are checked by `tools/check_soundbank.sh` and `tools/check_bank_pitch.sh`; nobody has listened to the default soundfont on a speaker.
