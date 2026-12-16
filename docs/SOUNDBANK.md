# The Moonboy sound bank: how to replace it with your own

**Games carry their own instruments.** The console keeps three for its own menus - unlike the 50 palettes, which are fixed and which a game may not change. A game picks an instrument by number (`inote(inst, midi, frames)` in Lua, `inst=N` in `sfx.txt`) out of the soundfont it shipped in its own cart. The default one Moonside Editor provides is listed in `docs/INSTRUMENTS.md`; the format a cart carries it in is `core/mb_bankblob.c`.

**The bank in this package is a placeholder.** It was made by `tools/synth_placeholder_bank.py` purely from formulas (sine sums, filtered noise, plucked-string simulation). No recording, sample or soundfont from anywhere else is in it. It is deliberately lo-fi (8-bit, at most 22050 Hz). Its licence line says *Unassigned*: the project owner chooses the licence. It is **not** declared CC0 or anything else.

## What you need to know before you build your own

| Limit | Value |
|---|---|
| Instruments | up to 128 (numbered 0..127) |
| Samples / zones in total | up to 1023 each |
| Zones per instrument | up to 255 |
| Length of one sample | up to 65535 frames (about 3 seconds at 22050 Hz) |
| Total sample data | 1536 KB (the builder stops with a message when it is exceeded). The app partition of the firmware is 3 MB; the whole firmware image with the 220 KB placeholder bank is about 0.86 MB |
| Sample format in the console | 8-bit mono, at most 22050 Hz. The builder converts whatever you give it (16/24-bit, stereo, other rates) |
| Sample voices at once | 12, shared by music lanes, `inote()` and notes that are dying away |

The bank is compiled into the firmware (`core/mb_soundbank.c`), so a new bank means a new firmware image and a new emulator build. A cart cannot change it.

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
* The placeholder instruments have been checked by measurement (pitch within about 0.1 cent, seamless loops, level) but nobody has listened to them on a speaker.
