# Moonboy limits

Every number here is read from the source, not from memory. `core/mb_config.h` and
`core/mb_soundbank.h` are the authority; if they change, this page is wrong until it is regenerated.
Anything marked **PROPOSED** has not been measured on real hardware, because the board has not arrived.

## Picture

| | Limit | Where it comes from |
|---|---|---|
| Panel | **320 x 240** | hardware |
| Screen a game draws at | **320 x 240 by default**, or 160 x 120 if the cart says so | `meta.txt` `screen:` |
| 160 x 120 carts | doubled on the way to the panel | `mb_set_screen` |
| Palettes | **50**, of **5 colours** each, plus transparency | `MB_NUM_PALETTES`, `MB_PAL_COLORS` |
| Colour id | `palette * 5 + shade - 1`, so 0..254. One byte per screen pixel, which is why the library stops at 50 palettes | `MB_NUM_COLORS` |
| Live palette | one more (number 50), system carts only | `MB_LIVE_PALETTE` |
| Sprite sheet | **512 x 512 pixels = 4096 sprites of 8 x 8** | `MB_SHEET_W/H`, `MB_NUM_SPRITES` |
| Tile map | **256 x 256 cells** | `MB_MAP_W/H` |
| Fonts | 8 built in | `MB_NUM_FONTS` |
| Frame rate | **60** by default, `setfps(30)` available | `MB_FPS_DEFAULT` (PROPOSED on hardware) |
| 3D depth | -8 to +8 pixels; the cart must ask with `depth: on` or there is no second eye | `MB_DEPTH_MAX` |

### The 256-tile budget, which is the one that bites

A cart holds **4096 distinct 8 x 8 tiles in total** - every map tile *and* every sprite frame, out of one
sheet. At 16 x 16 that is 1024 unique pieces of art for a whole game; a Game Boy Color held about 512
tiles and a Game Boy Advance about a thousand. Identical 8 x 8 blocks are deduplicated on export, so flat colour is nearly free and fine noise is
expensive.

| Sprite size | Costs | A six-frame cycle costs |
|---|---|---|
| 8 x 8 | 1 tile | 6 |
| 16 x 16 | 4 tiles | 24 |
| 32 x 32 | 16 tiles | 96 |
| 64 x 64 | 64 tiles | 384 - over budget by itself |

## Sound

| | Limit | Where |
|---|---|---|
| Sample rate | **22050 Hz**, 8-bit samples | `MB_AUDIO_RATE` (PROPOSED) |
| Voices at once | **12** | `MB_SVOICES` |
| Sequencer lanes | 4 (a pattern plays one sfx per lane) | `MB_AUDIO_CHANNELS` |
| One tick | 184 samples, about 8.3 ms, 120 a second | `MB_TICK_SAMPLES` |
| Sound effects | **64**, at most **32 steps** each | `MB_NUM_SFX`, `MB_SFX_STEPS` |
| Note range | C1 to D#6 | `docs/API.md` |
| Step volume | 0 to 15 | `docs/API.md` |
| Music patterns | **64** | `MB_NUM_PATTERNS` |
| Instruments in the bank | **128** | `MB_BANK_MAX_INSTRUMENTS` |
| Samples / zones | 1023 each, 255 zones per instrument | `MB_BANK_MAX_SAMPLES/ZONES` |
| Longest single sample | 65535 frames (about 3 seconds at 22050) | `MB_BANK_MAX_SAMPLE_FRAMES` |
| All sample data together | **1536 KB** | `MB_BANK_MAX_BYTES` |

The bank budget is for the console's **instruments**, not for a game's music. Music is notes: sixty
patterns is on the order of 25 KB.

## Carts and memory

| | Limit | Where |
|---|---|---|
| Files in a game cart | 80 | `MB_CART_MAX_FILES` |
| Game cart size (loaded from the SD card) | **5 MB**, at most **80 files** | `MB_CART_MAX_BYTES`, `MB_CART_MAX_FILES`. Held whole in PSRAM, so it is paired with the 2 MB Lua heap; neither moves alone |
| System carts built into the firmware | launcher and diagnostics cart only. Games are never built in; they load from the SD card only. Not copied to RAM, not limited by the 5 MB game-cart ceiling | firmware; Director ruling 2026-12-16 |
| Lua heap | **2 MB** (all screen-size and 3D variants) | `MB_LUA_MEM_LIMIT`, `MB_LUA_MEM_LIMIT_3D`, `MB_LUA_MEM_LIMIT_SMALL`, `MB_LUA_MEM_LIMIT_SMALL_3D` |
| Lua instructions per callback | 5,000,000 (a runaway-loop guard, not a speed model) | `MB_LUA_INSTR_LIMIT` |
| Save data per cart | 4096 bytes | `MB_SAVE_MAX_BYTES` |
| Board RAM | 512 KB internal SRAM **plus 8 MB PSRAM** | ESP32-S3R8. The framebuffer stays internal; the Lua heap goes to PSRAM |
| Firmware SD cart acceptance cap | none below the game-cart ceiling: SD carts are accepted up to **5 MB** (`MB_CART_MAX_BYTES`) | firmware `carts.c` (`mbfw_sd_cart_check`). Embedded system carts (launcher, diagnostics) have a separate `CONFIG_MB_SYSTEM_CART_MAX_KB` guard, default 128 KB; it is not a game limit |

## Controls

Nine buttons - left, right, up, down, A, B, X, Y, start - plus the touch screen.
Four LEDs (`MB_NUM_LEDS`).

## What Moonside Editor allows on top

These are the editor's own limits, not the console's. The console's limits above always win, and export
checks them.

| | Limit |
|---|---|
| Imported sheets | 12, up to 4096 cells each |
| Cell sizes | 8, 16, 32 or 64 - width and height should divide evenly |
| Maps | 64, up to 256 x 256 cells each, 5 layers |
| Enemies / NPCs | 128 each |
| Items | 255 |
| Weapons / projectiles / effects / sounds / patterns / quests / recipes | 64 each |
| Mounts / statuses | 32 each |
| Meters | 16 |
| Variables | 128 |
| Triggers | 128, up to 8 actions each |
| Actions | 255 |
| Undo history | 64 steps |

A map bigger than 256 x 256 cells is fine to paint in Moonside Editor but the console's tile map is 256 x 256, so large maps
are for the Moonbase or for export in sections.
