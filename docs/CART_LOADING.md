# How a cart loads — from the SD card to running

**Written from the code at 2026-12-26 (UTC), Round 34 Order 4. No behaviour change.**
This page describes the whole path a game takes from the microSD card to running, and the same
path on the emulator. Every claim carries its file and line, or the function name. Where the code
and a document disagree, both are shown in section 11.

## 1. Where carts live on the card

- The card is FAT32 and mounted at `/sdcard` (`firmware/main/hal_storage.c:45`,
  `hal_sd_mount()`). The SD card is on the SDMMC peripheral in 1-bit mode (`hal_storage.c:33-42`).
- Game carts are `.mbc` files in `/sdcard/carts` (`firmware/main/carts.c:57`,
  `opendir("/sdcard/carts")`). On a PC that is the card's `/carts` folder; see
  `docs/DAY_ONE_CARD.md:3-6`.
- A file is listed only if its name ends in `.mbc` (case-insensitive) and its length is at least 5
  and less than 60 characters (`firmware/main/carts.c:62`). The directory is read in `readdir()`
  order (`carts.c:59-75`); no sort is done on the board.
- Games are never embedded in the firmware. Only the launcher (`system.mbc`) and the diagnostics
  cart (`diag.mbc`) are built into the image (`firmware/main/carts.c:14-17`,
  `firmware/main/CMakeLists.txt:5`, `firmware/main/carts/system.mbc`, `firmware/main/carts/diag.mbc`).
- The day-one card layout and its seven sample `.mbc` files are in `docs/DAY_ONE_CARD.md:18-33`.
  That file notes there is no >5 MB test cart and no streaming test image on the card
  (`docs/DAY_ONE_CARD.md:40-41`).

## 2. How the launcher finds carts

The board has two layers: the home-screen system cart (the launcher the player sees), and a plain
fallback list if that cart will not start.

### Scan (`firmware/main/carts.c`)

`carts_scan(out, max, sd_present)` (`carts.c:44-78`):

1. It starts with the built-in list `k_embedded[]` (`carts.c:19-21`). That list contains only
   `DIAGNOSTICS` (`carts.c:19-21`). The launcher `system.mbc` is not an entry in this list: it is
   loaded separately as the home screen by `carts_system()` (`carts.c:30`) and `start_home()`
   (`firmware/main/main.c:237-242`).
2. For each embedded cart it stores its name and pointer and reads its meta title; a cart title
   replaces the built-in name (`carts.c:48-55`).
3. If an SD card is present, it adds every `.mbc` in `/sdcard/carts` after the embedded entries
   (`carts.c:56-77`). The displayed name is the upper-cased file stem (`carts.c:65-66`); if the
   cart's `meta.txt` has a title, that title replaces it (`carts.c:71-72`).

So the list order is: embedded system cart(s) first (DIAGNOSTICS), then SD carts in directory
order. `CARTS_MAX` is 40 (`firmware/main/carts.h:8`).

### Display

- The normal launcher is the home-screen Lua cart loaded from embedded `system.mbc`
  (`firmware/main/main.c:237-242`, `261-268`, `firmware/main/carts.c:30`). It gets a `sys` table
  (`firmware/main/main.c:181-208`) and asks for the scanned list through `sys.cart_count()` /
  `sys.cart_info()`; a cart with no title falls back to the scanned name
  (`firmware/main/main.c:182-187`). Choosing an entry calls `sys.launch(i)`, which stores
  `g_launch_req` (`main.c:189`) and the game loop handles it after the frame
  (`main.c:357-376`).
- `firmware/main/launcher.c` is the plain fallback list: `launcher_draw()` draws up to nine rows,
  the title-bar status text and the message box (`launcher.c:38-58`). `game_task()` calls it only
  when the home screen fails to start (`firmware/main/main.c:336`, `enter_home()` at `main.c:261`).

## 3. The board path from card to running

1. `app_main()` installs the core allocators (`fw_fast` internal SRAM for framebuffer and sheet,
   `fw_bulk` PSRAM for map/palettes; `firmware/main/main.c:418-433`) and starts `game_task()`
   (`main.c:450`).
2. `game_task()` mounts the SD card: `g_sd_present = hal_sd_mount()` (`main.c:272`).
3. `enter_home()` rescans the carts and starts the home screen (`main.c:261-268`). If the home
   screen fails, the plain `launcher_draw()` list takes over.
4. On a launch request, `start_cart()` (`main.c:228-234`) calls `carts_load()`
   (`firmware/main/carts.c:84-118`):
   - embedded carts check `mbfw_system_cart_check()` against
     `CONFIG_MB_SYSTEM_CART_MAX_KB` (default 128 KB; `carts.c:87-89`,
     `firmware/main/Kconfig.projbuild:90-94`, `firmware/main/mb_fw_pure.h:31-33`), then return the
     firmware pointer;
   - SD carts are `stat()`ed (`carts.c:92`) and checked by `mbfw_sd_cart_check()` against
     `MB_CART_MAX_BYTES` (`carts.c:93`, `firmware/main/mb_fw_pure.c:31-39`);
   - a cart larger than 64 KB is allocated explicitly in PSRAM
     (`MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT`); a smaller one uses `MALLOC_CAP_8BIT`
     (`carts.c:82`, `101-110`). The whole file is then read (`carts.c:112-118`);
   - errors are `"cannot read %s"`, `"cart is %u KB, this firmware allows %u KB"`,
     `"a %u KB cart needs PSRAM and there is not %u KB of it free"`,
     `"not enough free memory for a %u KB cart"`, `"cannot open %s"`, `"short read on %s"`
     (`carts.c:92-118`, `mb_fw_pure.c:34-36`).
5. `start_blob()` creates the console with `mb_new(&host)` and calls `mb_load_cart()`
   (`firmware/main/main.c:211-224`, `mb_load_cart` at `main.c:221`). The host callbacks include
   NVS saves (`hal_save_read` / `hal_save_write`, `main.c:215`) and hardware info.
6. `mb_load_cart()` in `core/mb_core.c:191-241`:
   - calls `mb_cart_parse()`; on failure clears the cart pointer and returns −1 (`mb_core.c:196`);
   - hashes the whole cart image with `mb_hash32()` for `cart_id` (`mb_core.c:197`);
   - reads `meta.txt` for the requested screen size (default 320 × 240 when the cart does not ask)
     and sets `mem_limit` (`mb_core.c:199-210`);
   - sets `save_id` to the cart hash, or to the `meta.txt` id when present
     (`mb_core.c:212-215`);
   - opens a cart soundfont `bank.mbsf` if present (`mb_core.c:224-238`, section 7);
   - calls `mb_reset()` (`mb_core.c:239`).
7. `mb_reset()` (`core/mb_core.c:104`) checks the cart files it knows, loads them, then starts Lua
   (`mb_lua_start`, `mb_core.c:180`), runs `main.lua` (`mb_lua_run_main`, `mb_core.c:182`), checks
   that `_update` or `_draw` exists, and calls `_init` (`mb_core.c:188`). A `palette.bin` in a cart
   is refused with a message (`mb_core.c:127-129`).

## 4. The `.mbc` container (`core/mb_cart.c`)

### Header and file table

The container comment is `core/mb_cart.c:1-2`. All integers are little-endian
(`rd32`, `mb_cart.c:7`).

```
"MBC2" | u32 file_count | { u8 name_len | name | u32 len | data } ...
```

`mb_cart_parse()` (`core/mb_cart.c:22-48`) enforces:

| Rule | Code | Error string on failure |
|---|---|---|
| Old header `MBC1` is refused with a rebuild message | `mb_cart.c:26` | `this cart was built for the old 16-colour Moonboy (MBC1); rebuild it with the current SDK` |
| Header must be `MBC2` and cart at least 8 bytes | `mb_cart.c:27` | `not a Moonboy cart (bad header)` |
| Whole cart at most `MB_CART_MAX_BYTES` | `mb_cart.c:28` | `cart is too large` |
| File count 1..`MB_CART_MAX_FILES` (80) | `mb_cart.c:30`, `core/mb_config.h:102` | `cart has a bad file count` |
| Name length 1..31 bytes | `mb_cart.c:34` | `cart has a bad file name` |
| Name has no NUL, `/` or `\` | `mb_cart.c:38` | `cart has an invalid file name` |
| Entry and data fit inside the cart | `mb_cart.c:32,43` | `cart is truncated` |
| `main.lua` must be present | `mb_cart.c:47` | `cart has no main.lua` |

`mb_cart_find()` looks files up by exact name (`core/mb_cart.c:50-56`). `mb_cart_meta()` walks the
same table without loading the whole file (`mb_cart.c:140-178`); it rejects the same bad sizes and
counts (`mb_cart.c:144-156`).

### Packer rules (`host/mb_pack.c`)

`mb_pack_dir()` (`host/mb_pack.c:174`) builds that container:

- magic `MBC2` and file count (`mb_pack.c:56`);
- file names must be 1..31 bytes (`mb_pack.c:59`; folder entries over 31 bytes fail with
  `file name too long (max 31): %s`, `mb_pack.c:185`);
- at most `MB_CART_MAX_FILES - 12` `.lua` files (`mb_pack.c:186`);
- a folder must contain `main.lua` (`mb_pack.c:205-206`; error `folder '%s' has no main.lua`);
  `main.lua` is written first (`mb_pack.c:209-218`);
- `palette.txt` is refused with a message (`mb_pack.c:222`);
- `meta.txt` over 1024 bytes is refused (`mb_pack.c:286`, `MB_META_MAX_BYTES` at
  `core/moonboy.h:129`); missing `meta.txt` is only a warning (`mb_pack.c:299`).

## 5. `meta.txt`

`mb_meta_parse_text()` is `core/mb_cart.c:84-138`. The fields are in `mb_meta_t`
(`core/moonboy.h:131-143`). Lines are trimmed, blank lines and lines starting with `;` or `#` are
skipped (`mb_cart.c:95-97`). Keys are matched case-insensitively (`key_is`, `mb_cart.c:75-82`);
values are trimmed (`put_field`, `mb_cart.c:68-73`). Field limits are the array sizes minus one:
`title[24]`, `author[24]`, `version[12]`, `description[64]`, `id[32]` (`core/moonboy.h:132`).

Keys read:

| Key | Code | Rule |
|---|---|---|
| `title:` | `mb_cart.c:102` | text, max 23 characters |
| `author:` | `mb_cart.c:103` | text, max 23 characters |
| `version:` | `mb_cart.c:104` | text, max 11 characters |
| `description:` | `mb_cart.c:105` | text, max 63 characters |
| `screen:` | `mb_cart.c:106-112` | exactly `320x240` (default) or `160x120`; anything else increments the bad-line count and keeps the default |
| `palette:` | `mb_cart.c:113-119` | 1–2 digits, 0..`MB_NUM_PALETTES`−1 (0..49); sets `icon_pal` for icon/cover; anything else is bad and keeps 0 |
| `id:` | `mb_cart.c:120-126` | non-empty, characters `a-z 0-9 . _ -`, fewer than 31 characters (max 30); sets `has_id` and `save_id = mb_save_id_from_text(id)`; anything else is bad |

Ignored / bad lines:

- A line with a colon whose key is not one of the keys above is counted as bad if it appears
  after a recognised key (`mb_cart.c:128-131`).
- Before any recognised key, up to two plain lines are kept as the old two-line form: first line
  is title, second is description (`mb_cart.c:129`, `132-136`); in that case the bad count is
  cleared to 0.
- `mb_meta_parse_text()` returns the number of unknown/malformed lines
  (`core/moonboy.h:152-153`); the packer prints it as a warning (`host/mb_pack.c:290-291`).
  `mb_cart_meta()` ignores that return value and still returns 0 for a valid container
  (`core/mb_cart.c:157-161`), so bad meta lines do not stop a cart loading.
- `icon.bin` and `cover.bin` are also read by `mb_cart_meta()`; both are validated for size and
  shade range, and a bad one just leaves `has_icon` / `has_cover` false
  (`mb_cart.c:162-176`).

A cart with no `meta.txt`:

- `mb_cart_meta()` leaves the zeroed structure (title empty, `screen_w`/`screen_h` 0,
  `has_id` 0, `save_id` 0) (`mb_cart.c:141-142`, `core/moonboy.h:131-143`);
- `mb_load_cart()` uses the default 320 × 240 screen when `screen_w` is 0 and keys saves by the
  whole-cart hash (`core/mb_core.c:200-215`);
- the launcher shows the upper-cased file name (`firmware/main/carts.c:65-72`), and the emulator
  shows the file stem (`emu/main.c:105`, `92-106`);
- the packer warns `warning: no meta.txt (the cart will show its file name; saves are tied to this
  exact cart file)` (`host/mb_pack.c:299`).

## 6. Budgets and the one-decision rule

| Limit | Value | Where |
|---|---|---|
| Game cart size | 5 MB, `MB_CART_MAX_BYTES` (5 × 1024 × 1024) | `core/mb_config.h:119` |
| Files in a cart | 80, `MB_CART_MAX_FILES` | `core/mb_config.h:102` |
| Lua heap | 2 MB, `MB_LUA_MEM_LIMIT` and `MB_LUA_MEM_LIMIT_SMALL` (both screen sizes) | `core/mb_config.h:150-151` |
| Save data per cart | 4096 bytes, `MB_SAVE_MAX_BYTES` | `core/mb_config.h:120`, `core/mb_lua.c:445` |
| Embedded system carts | `CONFIG_MB_SYSTEM_CART_MAX_KB`, default 128 KB | `firmware/main/Kconfig.projbuild:90-94`, `firmware/main/mb_fw_pure.h:31-33` |

The 5 MB cart and the 2 MB heap are **one decision** (`core/mb_config.h:103-118`). The cart is
held whole in memory and the engine points into it, so it competes with the Lua heap for the same
8 MB of PSRAM:

```
PSRAM 8192 KB - Lua heap 2048 KB - map/palettes 192 KB - IDF/audio/DMA/fragmentation ~200 KB
= 5752 KB left for the cart
```

The comment states that changing either without the other makes a maximum cart unable to load and
nothing warns at compile time (`core/mb_config.h:115-118`). This is Constitution ruling 2c
(`CONSTITUTION.md:56`). On the emulator and desktop hosts the "PSRAM" is ordinary host memory; the
same constants still apply.

The firmware checks the cart size before allocating it (`firmware/main/mb_fw_pure.c:31-39`); the
core checks it again in `mb_cart_parse()` (`core/mb_cart.c:28`); the emulator's file reader rejects
files over the ceiling (`emu/main.c:67`). The Lua heap limit is chosen after `meta.txt` picks the
screen size (`core/mb_core.c:199-210`): both constants are 2 MB today
(`core/mb_config.h:150-151`). Lua allocation is bounded by `MB_LUA_MEM_LIMIT` (`core/mb_config.h:122-152`;
comment says proposed to be measured on hardware).

## 7. The soundfont rule

- A cart may carry `bank.mbsf` (`core/mb_core.c:226`). It is opened in place inside the cart's own
  bytes by `mb_bankblob_open()` (`core/mb_core.c:230`, `core/mb_bankblob.c:81`). Nothing is copied
  or streamed (`mb_core.c:217-219`).
- When present, `mb_soundbank_use(bank)` makes it the active bank, replacing the console's bank
  wholesale (`core/mb_core.c:236`; before that the console bank is restored with
  `mb_soundbank_use(NULL)`, `mb_core.c:224`).
- When absent, the cart falls back to the console's three instruments (`mb_core.c:221-223`). This
  matches `docs/API.md:153`: "A cart's soundfont replaces the console's bank wholesale while the
  cart runs; a cart with no `bank.mbsf` falls back to the console's own three instruments".
- A cart with a broken `bank.mbsf` is refused rather than played; the error comes from
  `mb_bankblob_open()` and is stored as the cart error (`core/mb_core.c:231-234`,
  `core/mb_bankblob.c:84-160`).
- `mb_bankblob_free()` releases the handle when the cart is freed or replaced
  (`core/mb_core.c:72`, `core/mb_bankblob.c:70`).
- The packer copies a project's `bank.mbsf` into the cart (`host/mb_pack.c:307-317`); a cart
  without one packs without it.

## 8. Saves

### Save key

- The core hashes the whole cart image with FNV-1a (`mb_hash32`, `core/mb_cart.c:15-21`) into
  `cart_id` (`core/mb_core.c:197`).
- If `meta.txt` has a valid `id:`, `mb_save_id_from_text(id)` hashes the text
  `"moonboy-save-id:" + id` (FNV-1a, `core/mb_cart.c:59-64`, cap 31 characters) and
  `mb_load_cart()` uses that as `save_id`; otherwise `save_id` is the whole-cart hash
  (`core/mb_core.c:212-215`). `mb_save_id_from_text()` is named in the order and lives at
  `core/mb_cart.c:59`.
- With an `id:` a rebuilt cart keeps its slot; without one every rebuild gets a new slot
  (`docs/API.md:230`, `docs/STATUS_AND_OPEN_ITEMS.md:133`).
- `savedata(str)` writes through `host.save_write(user, save_id, ...)`; `loaddata()` reads
  through `host.save_read(...)` (`core/mb_lua.c:441-458`). The limit is `MB_SAVE_MAX_BYTES`
  (4096); a longer string is a Lua error (`core/mb_lua.c:445`).

### Where saves live

- **Board:** NVS namespace `"moonboy"`, key `s%08lx` of the save id
  (`firmware/main/hal_storage.c:52`), read at `hal_storage.c:54-65`, written at
  `hal_storage.c:67-76`. Settings use the same namespace under key `"settings"`
  (`hal_storage.c:78-102`).
- **Emulator:** a file named `<save-dir>/<8-hex-digit save id>.sav`
  (`emu/main.c:35-47`). `--save-dir DIR` sets the directory
  (`emu/main.c:1435`, `1477`); without it the directory is `SDL_GetPrefPath("WildNatureGames",
  "Moonboy")` (`emu/main.c:1478`), or `./` if SDL returns nothing.

## 9. The emulator path and what differs

- **Inputs:** the emulator accepts either a cart folder or a `.mbc` file
  (`emu/main.c:73-89`). A folder is packed on the fly with `mb_pack_dir()`
  (`emu/main.c:77-79`, `host/mb_pack.c:174`); a `.mbc` is read with `read_any()`
  (`emu/main.c:64-71`). `read_any()` rejects sizes over `MB_CART_MAX_BYTES`
  (`emu/main.c:67`).
- **Same core:** both paths call `mb_load_cart()` (`emu/main.c:85`, `core/mb_core.c:191`), so
  `MBC2` parsing, meta, soundfont, save id and Lua heap limits are identical.
- **Memory:** the emulator uses plain `malloc` on the host for the cart image
  (`emu/main.c:68`); core allocations fall back to `calloc` when no allocators are installed
  (`core/mb_core.c:13-16`). The board explicitly puts large carts in PSRAM and installs
  SPRAM/internal allocators (`firmware/main/carts.c:100-110`,
  `firmware/main/main.c:418-433`). The budget constants are shared, but PSRAM is host memory on
  the emulator.
- **Home screen:** the emulator has its own embedded home screen (`k_system_mbc`,
  `emu/main.c:225`) and its own cart scan in `emu/main.c:108-149` (Android reads
  `carts/index.txt`; desktop searches `--carts-dir`, then `<base>/carts`, `../carts`,
  `../sdk/carts`, `carts`). It sorts the list alphabetically (`cmp_entry`, `emu/main.c:62`,
  `qsort` in `scan_carts`), while the board keeps directory order. `--system-dir` runs the home
  screen from a folder (`emu/main.c:226-229`).
- **Cart folders:** the emulator plays a folder without packing it to a file
  (`emu/main.c:77-79`); the board only reads `.mbc` files from the SD card
  (`firmware/main/carts.c:57-67`).
- **Saves:** files under the preference/`--save-dir` directory (`emu/main.c:35-47`) versus NVS
  on the board (`firmware/main/hal_storage.c:52-76`).
- **Emulator tools:** `--pack <out.mbc> <folder>` (`emu/main.c:1390`, `1462`), `--info`
  (`emu/main.c:1451-1455`), and `--headless --save-dir DIR` (`emu/main.c:1392`, `1435`).

## 10. What is not known yet

Every cart-loading item that is still `[TO VERIFY]` / AWAITING HARDWARE, with its source:

| Open item | Source |
|---|---|
| Game cart ceiling 5 MB is derived, not measured | `docs/BUILD_READINESS_OPEN.md:37` ("Cart ceiling 5 MB unmeasured"); `docs/DECISIONS_LEDGER.md:108`; `docs/HARDWARE_DAY.md:50`, `102`; `docs/HARDWARE_DAY_GAPS.md:36-38` |
| Lua heap 2 MB in PSRAM is unmeasured; frame-rate effect unmeasured | `docs/BUILD_READINESS_OPEN.md:36`; `docs/DECISIONS_LEDGER.md:107`; `docs/HARDWARE_DAY.md:50-51`, `101`; `docs/HARDWARE_DAY_GAPS.md:36` |
| No near-5 MB test cart on the day-one card; a large cart's PSRAM load has not been exercised | `docs/DAY_ONE_CARD.md:40-41`; `docs/HARDWARE_DAY_GAPS.md:37-38`; `docs/HARDWARE_DAY.md:102` |
| SD card read throughput and latency for streaming unmeasured | `docs/BUILD_READINESS_OPEN.md:40`; `docs/DECISIONS_LEDGER.md:113`; `docs/STREAMING_DESIGN.md:49`, `174`, `220`; `docs/HARDWARE_DAY.md:110-124` |
| Streaming reader, measurement harness and emulator slow-card simulator not built | `docs/BUILD_READINESS_OPEN.md:41`; `docs/HARDWARE_DAY_GAPS.md:8-14`; `docs/STREAMING_DESIGN.md:3`, `63-85` |
| Save persistence not tested on hardware (dots best score, Settings) | `docs/BUILD_READINESS_OPEN.md:43`; `docs/HARDWARE_DAY_GAPS.md:52-54`; `docs/DAY_ONE_CARD.md:26` |
| Day-one sample card was packed on the PC and not verified on a board | `docs/HARDWARE_DAY_GAPS.md:55-59`; `docs/DAY_ONE_CARD.md:52-53` |
| SD path and card-slot contacts unmeasured; card removal is only noticed by a read error/timeout | `docs/HARDWARE_DAY_GAPS.md:16-18`; `docs/STREAMING_DESIGN.md:156-163` |
| `[TO VERIFY]` SD alternate D1/D2 labels if the slot is ever put in a wider mode | `docs/BUILD.md:188`; `docs/BUILD_GUIDE.md:298`; `docs/BUILD_READINESS_OPEN.md:61` |

## 11. Code and document disagreements

Both sides are recorded here and as their own UNASSIGNED rows in
`docs/BUILD_READINESS_OPEN.md`. Nothing was fixed in this order.

1. **`docs/API.md` omits the `screen:` key from its `meta.txt` table.**
   - `docs/API.md:270` lists `title:`, `author:`, `version:`, `description:`, `palette:` and
     `id:`, but not `screen:`.
   - The code reads `screen:` (`core/mb_cart.c:106-112`: `320x240` or `160x120`), and
     `docs/API.md:28` itself says a cart may ask for a 160 × 120 screen in its `meta.txt`.
   - Both: the key exists and is read by the code; the table at `docs/API.md:270` should list it.
2. **`docs/MANUAL.md` reads as if `meta.txt` is required; the code does not require it.**
   - `docs/MANUAL.md:179`: "`main.lua` | the game. **This is the only required file** besides
     `meta.txt`".
   - Code: `mb_cart_parse()` requires only `main.lua` (`core/mb_cart.c:47`);
     `mb_pack_dir()` only warns when `meta.txt` is missing (`host/mb_pack.c:299`) and the launcher
     falls back to the file name (`firmware/main/carts.c:65-72`). `docs/API.md:270` calls
     `meta.txt` "Recommended", and `docs/DAY_ONE_CARD.md:30-31` ships carts without it.
   - Both: `meta.txt` is optional in the code and in `docs/API.md`; `docs/MANUAL.md:179` says
     otherwise.
