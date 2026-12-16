# Moonboy architecture (v0.3)

## One core, three hosts

All game logic lives in one portable C library, `core/`. It knows nothing about windows, speakers or pins. A *host* supplies those through the callbacks in `mb_host_t` (see `core/moonboy.h`).

```
            cart (.mbc)  ->  core/  (Lua 5.4, graphics, audio mixer, cart loader)
                                |
              +-----------------+------------------+
              |                 |                  |
        emu/ (SDL2)        android/ (SDL2)    firmware/ (ESP-IDF)
     Windows and Linux     Java shell + JNI    ESP32-S3 drivers
```

* **Emulator (`emu/`)** uses SDL2 for the window, keyboard, sound and files. The same source builds for Linux and Windows. It also contains the cart packer (`host/mb_pack.c`) and a headless mode for automated tests and screenshots.
* **Android (`android/`)** wraps the same emulator code in an SDL2 Android project (touch controls drawn on screen). It has **not been built yet**; see `STATUS_AND_OPEN_ITEMS.md`.
* **Firmware (`firmware/`)** is an ESP-IDF 5.5 project. Its component `moonboy_core` compiles the very same `core/*.c` files plus Lua. Everything else in `firmware/main/` is hardware code (the "HAL").

Because the core is shared, a cart that runs in the emulator runs the same logic on the device. What can differ is **speed and memory**, which only measurements on the real board can settle.

## Core limits (all in `core/mb_config.h`, PROPOSED values)

| Item | Value |
|---|---|
| Screen | 320 x 240, one byte per pixel holding a colour id (50 palettes x 5 shades: id = palette x 5 + shade - 1). 160 x 120 is still available for a cart that wants it. The 250 colours are fixed in the console (`data/palettes.txt` is the only source; `tools/gen_palettes.py` generates `core/mb_palettes.c` and `docs/PALETTES.md`) |
| 3D | a second framebuffer for the right eye (75 KB at 320 x 240); used only when the player's 3D setting is on |
| Sprite sheet / map | 512 x 512 pixels of shades 0..4 (4096 sprites of 8 x 8) / 256 x 256 cells, each a tile and a palette (0..49), 256 flag bytes |
| Audio | 22050 Hz mono, integer maths so output is identical everywhere. 12 sampled-instrument voices. The console's bank has three instruments (`core/mb_soundbank.c`, generated from `data/soundbank/` by `tools/make_soundbank.py`); a cart brings its own soundfont (`bank.mbsf`), and Moonside Editor writes a trimmed copy of the default 48-instrument one, keeping only the instruments the game's sounds use (see `docs/SOUNDBANK.md`) |
| Lua | 5.4.8 with 32-bit integers and 32-bit floats; heap limit 2 MB, in PSRAM on the device; 5,000,000 instruction guard per callback |
| Cart | at most 80 files, 5 MB for a game cart from the SD card; format "MBC2" (the old 16-colour "MBC1" is refused with a message). Held whole in PSRAM and pointed into, so it is paired with the 2 MB Lua heap. Games are never built into the firmware; embedded carts are system software only (launcher and diagnostics cart) |
| Save | 4096 bytes per cart, keyed by a checksum (FNV-1a) of the whole cart file |

## Host interface

The host gives the core a small set of callbacks (`mb_host_t` in `core/moonboy.h`): `log` (Lua `print`), `led_write` (new LED colours), `save_read` / `save_write` (one save slot per cart id), `audio_lock` / `audio_unlock` (the mixer runs on another thread or task) and `millis` (used only for log timestamps and for `srand()` with no argument). All of them are optional. Game time (`time()`, `frames()`) counts frames, not clock time.

Each frame the host:

1. calls `mb_tick(mb, buttons)` with the button bitmask, which runs `_update` and then `_draw`,
2. passes the player's 3D setting with `mb_set_stereo()` before the tick, reads the framebuffer of colour ids with `mb_pixels()` and turns ids into RGB with `mb_library_rgb()`. If `mb_stereo_active()` is true it also reads the right-eye image with `mb_pixels_right()` and mixes the two for red/cyan glasses (`mb_anaglyph_rgb()`: red from the brightness of the left pixel, green and blue from the right pixel); otherwise it shows the one image,
3. receives LED changes through the `led_write` callback,
4. separately, the audio thread calls `mb_audio_render()` to pull samples.

## Firmware structure (`firmware/main/`)

| File | Job |
|---|---|
| `main.c` | startup, the game task, the battery task, the cart menu loop and the "leave cart" chord |
| `hal.h` | pin numbers, I2C addresses and the HAL function list |
| `hal_i2c.c` | shared I2C bus (new ESP-IDF driver API) |
| `hal_panel.c` | backlight through LEDC, the panel and touch reset lines, and the battery reading (this board has no helper chip: the C6 board's CH32V003 is gone, and with it `hal_ch32.c`) |
| `hal_display.c` | ST7789 over SPI; a 320 x 240 frame goes out pixel for pixel in 20-row strips with DMA, double-buffered, and a 160 x 120 cart is doubled into the same panel. In 3D it uses two lookup tables (red bits from the left image, green and blue bits from the right) and ORs them per pixel |
| `hal_buttons.c` | MCP23017 expander reader (proposed hardware) with the BOOT button as a fallback |
| `hal_leds.c` | WS2812B-V6 LED chain on GPIO18 through the RMT peripheral, brightness cap |

### Where memory comes from, and what happens if 3D does not fit

Two pots, and the core asks for the right one through `mb_set_allocators` (installed in `main.c`).

**Internal SRAM, 512 KB.** Whatever is written every frame: the framebuffer (75 KB at 320 x 240,
150 KB in 3D), the tile sheet (256 KB) and the sprite flags (4 KB), plus about 25 KB of DMA strips
for the display. A game needs **335 KB flat and 410 KB in 3D** before task stacks and ESP-IDF, whose
own use is estimated at roughly 60 KB and **has never been measured**. The firmware prints both
figures and the remainder at boot, so the first board to run replaces the estimate with a number.

**PSRAM, 8 MB.** The Lua heap (2 MB), the map and its palettes (192 KB), and the cart, which is held
whole and pointed into. The cart ceiling and the heap are one decision for that reason - see
CONSTITUTION.md ruling 2c.

**If 3D overflows internal SRAM on hardware, the tile sheet moves to PSRAM.** That decision is made
(ruling 2d); only its execution waits for the measurement. The sheet is read while drawing rather
than written per pixel, so it survives the slower bus. **The framebuffer stays in internal SRAM
unconditionally** - it is written for every pixel of every frame, and putting it across a slow bus
is the mistake this whole split exists to prevent.
| `hal_audio.c` | I2S straight out to a PCM5101 DAC. There is no codec on this board and nothing to configure over I2C; volume is applied in software. The audio task is pinned to core 1 |
| `hal_touch.c` | probes for a CST328 at 0x1A (V1 boards) and a CST3530 at 0x58 (V2 boards, June 2026 onward) and uses whichever answers |
| `hal_storage.c` | NVS saves and the SD card (1-bit SD mode, not SPI - faster, and it keeps card reads off the display's SPI bus) |
| `carts.c`, `launcher.c` | system carts and SD-card game carts, and the menu |
| `mb_fw_pure.c` | hardware-free helper functions (colour table to RGB565, 3D lookup tables, pixel doubling, battery maths, debounce, LED scaling, exit chord). These are unit-tested on the PC |

Tasks: `game` (priority 5), `battery` (checks every 5 s and switches the LEDs off below a voltage threshold), an audio task (priority 10).

## Sound: the instrument bank

Audio is mono, 22050 Hz, integer-only. The sequencer ticks every 184 samples (about 8.3 ms). Every sound is a note of a sampled instrument; the console has no other sound source (an earlier version had four synthesizer channels; they were removed on request, so `tone()`, `note()` and `duty()` only raise an error that names `inote()` and `sfx()`).

* **Sampled instruments**: the bank (`mb_soundbank_t`) holds 8-bit mono samples, key zones that map keys to samples, and per instrument an ADSR (attack, decay, sustain level, release; times in sequencer ticks) and a `oneshot` flag (drums: a note-off is ignored). An sfx whose type byte is 128 + N plays instrument N, on any of the four lanes; an sfx with a type byte below 128 (only possible in a cart packed by an older version) is invalid and plays silence. `inote()` plays a note outside the sequencer.
* 12 sample voices (`MB_SVOICES`) are shared by the four sequencer lanes, `inote()` and notes that are releasing. When all are busy a releasing voice is stolen first, then the oldest `inote()` note, then the oldest lane note. A retriggered lane note ramps the old voice out (3 ms) while a new voice starts, so notes do not click. A step with the tie flag (bit 15 of the step) keeps the sounding note.
* Voices read their sample with linear interpolation at a Q16 position; the pitch ratio comes from the key's frequency and the sample's root key and rate. Each voice is divided by four before the sum and the sum is clamped, so many loud voices can clip.
* The console's bank is data in flash: three instruments, about 131 KB (budget `MB_BANK_MAX_BYTES` 1536 KB). A cart's soundfont is read in place from the cart's bytes (`core/mb_bankblob.c`) and replaces the console bank while that cart runs. Hosts and tests can swap the bank with `mb_soundbank_use()`; `NULL` restores the built-in one.

## Tests

`ctest` in the Linux build runs four tests: the core tests (cart loading and the art rules, the 20-palette graphics, the palette/map/sheet API, 3D, Lua API, the sequencer and instrument audio, the sfx/music text formats, saves, limits), the firmware-helper tests, a check that the embedded home screen matches `system/`, and a check that `core/mb_soundbank.c` and `docs/INSTRUMENTS.md` match `data/soundbank/`. Together 540 checks (379 core, 161 firmware helpers). `tools/check_examples.sh` also runs every SDK example and sample cart for 200 frames, flat and in 3D. The firmware's hardware code cannot be tested on a PC; it is compile-checked only.

## Settings and the home screen

The home screen is itself a cart (`system/`) with a privileged `sys` table (cart list, icons, launch, settings, battery). The home screen runs at 60 frames per second. Its Settings screen has volume, brightness, LEDs, **3D**, **THEME** and **CREDITS** (the system palette: the palette the home screen is drawn in, 0 to 19, default 0 = T-Lollipop; games are not affected). The CREDITS row opens a small starfield app in which the names glide past one at a time: the author of every system palette (read from the console's palette table, so it always matches), shown in that palette's own colours, then the entries of `system/credits.lua`. Credits are deliberately not shown on the THEME row. The host stores the settings (the emulator in `settings.cfg`, five numbers; the firmware as one 5-byte NVS value; a 3-byte or 4-byte value from an older build is still read, with 3D off and palette 0 where missing) and hands the 3D setting to the core with `mb_set_stereo()` every frame.

## Tags used in the code

* `[WS]` taken from Waveshare's own code or documents
* `[SCH]` taken from the official schematic
* `[PROP]` a Moonboy proposal that nobody has confirmed on hardware

Every unconfirmed value is also listed in `STATUS_AND_OPEN_ITEMS.md`.
