# Streaming design (v1 draft)

**Status: design only. Nothing in this document is built. Nothing has run on real hardware.**

The Director's ruling of 2026-12-16 sets the product vision: games of unlimited size via
SD streaming. Developers should be able to make any game they want — 2 GB games, 1,000
instruments — and Moonboy will support that with streaming, tips and tricks, within the
fixed on-screen limits (colours, screen, voices), which are the console's charm and do not
change. Build order: **design now, full build after hardware day.** This document is that
design, and the list of measurements and fallbacks that must be settled before any build
starts.

---

## 1. What streams and what stays resident

| Category | Streams from the SD card | Stays resident |
|---|---|---|
| Music and sample data | PCM sample bodies, instrument and zone tables, streamed soundfont extensions | The current streaming ring buffers (8 KB per voice in the earlier costing) and the small resident bank header |
| Dialogue and story text | Script/text chunks loaded per scene or per room | Active text buffers and the code that reads them |
| Levels and maps | Map chunks, tile-art chunks | The **current map window** (256 x 256 cells plus per-cell palettes; budgeted at 192 KB in PSRAM) and the **current tile sheet window** (the 512 x 512 sheet, 256 KB in internal SRAM) |
| Game code | Not streamed in v1: `main.lua` and its `include()` files stay in the resident cart core | Engine (Lua VM), Lua heap, running Lua state |
| Screen and audio rules | Not streamed, not changed | Fixed limits: 50 palettes x 5 shades, 320 x 240 (or 160 x 120), 8 fonts, 512 x 512 sprite sheet, 12 voices, 4 lanes |

The resident cart core (`main.lua`, `meta.txt`, icon, small tables, resident bank header) must
still fit the existing **5 MB** cart ceiling (`MB_CART_MAX_BYTES`) and the paired **2 MB** Lua
heap (`MB_LUA_MEM_LIMIT`). Only the streamed payload lives beyond that ceiling, as chunks in
the SD file. On-screen limits do not move: a streamed level still draws through the same map
window, tile sheet window, palettes and voices.

Today the core holds a cart whole in PSRAM and points into it (`core/mb_core.c`,
`core/mb_cart.c`). Streaming needs a cart reader that does not require the whole file in RAM.
That is new code and is not written.

---

## 2. Known constraints (from existing sources, not new measurements)

1. **Earlier sound-streaming costing** (`docs/MANUAL.md`, "Why no streaming"; ledger
   history): 8 KB per voice ring buffer, 32 KB for four voices, about 9% of SD read
   bandwidth, 5–10 ms to start. These are costed figures from earlier work, not measurements
   on the real board.
2. **PSRAM is shared.** 8 MB PSRAM holds the 2 MB Lua heap and the 5 MB cart ceiling as one
   decision (`core/mb_config.h`; CONSTITUTION ruling 2c), plus the map and palettes
   (budgeted 192 KB) and the firmware, audio and DMA estimate (about 200 KB). Streaming buffers must
   come out of that existing budget unless the ceiling and heap move together. Internal
   SRAM (512 KB) holds the framebuffer (75 KB flat, 150 KB in 3D) and tile sheet (256 KB);
   it is not a streaming buffer.
3. **Nothing has run on hardware, and SD card speed is unmeasured.** The firmware uses the
   SD card in 1-bit SD mode, not SPI (`docs/ARCHITECTURE.md`; `firmware/main/hal_storage.c`).
   No sustained throughput or read-latency number exists yet. This design does not assume
   one.

Known format/code limits that a streaming design will have to change (software changes, not
hardware collisions): the current cart requires the whole file in RAM and a maximum of 5 MB
(`MB_CART_MAX_BYTES`); the current soundfont blob (`MBSF` v1) caps instruments at 128
(`MB_BANK_MAX_INSTRUMENTS`), samples/zones at 1023 each, and total sample data at 1536 KB
(`MB_BANK_MAX_BYTES`). 1,000 instruments needs a new blob/index version, not just a bigger
number.

---

## 3. Pessimistic simulated SD card for the emulator (knobs, not built)

Design a throttle on the emulator's SD-card read path so streaming work is tested against a
slow, stalling card from day one. It applies to every SD read (cart load and stream chunk
reads) and is off by default.

Knobs (names are a proposal; implementation is a later order):

| Knob | Meaning | Example presets |
|---|---|---|
| `sd_read_kbps` | Sustained read throughput in KB/s | 512 (modest), 128 (slow), 64 (worst case) |
| `sd_latency_ms` | Base delay added to every read request | 0, 5, 25 |
| `sd_jitter_pct` | Random variation of the delay, 0–100 % | 10 |
| `sd_spike_every` | Add a long stall once every N reads (0 = never) | 50 |
| `sd_spike_ms` | Length of that stall | 100 |
| `sd_seed` | Seed for deterministic jitter and spikes | any integer |
| `sd_log_stalls` | Log each stall and each stream underrun | on/off |

Preset command-line shape (design only):
`moonboy-emu --sd-throttle kbps=128,latency=5,jitter=10,spike_every=50,spike_ms=100,seed=1 cart.mbc`

The emulator should report, at exit, total SD bytes, stall count, longest stall, and stream
underruns. Tests can then check that the streaming layer degrades the same way every run.
The throttle lives in the emulator host layer, not in `core/`, so the console's core stays
platform-free.

---

## 4. Cart format and `meta.txt` for a streamable cart

### Requirements

* A streaming cart larger than 5 MB must be **identifiable** as one.
* A console or firmware that cannot stream must **refuse it gracefully** (no crash, no
  partial run, no silent wrong sound) and must keep running all existing MBC2 carts.
* Existing MBC2 carts must run unchanged on a streaming-capable console.

### Proposed format: `MBCS` v1

Use a new magic, **`MBCS`**, not a flag inside `MBC2`. The current readers accept only exact
`MBC2` (and give `MBC1` its own message), so an old reader that sees `MBCS` takes the existing
"not a Moonboy cart (bad header)" path (`core/mb_cart.c`) and the firmware refuses the load.
That is already a clean refusal without touching old firmware:

* `MBCS` header (proposal): magic 4 bytes, version u16, flags u16, resident size u32,
  chunk-index offset u64, chunk-index length u32, total file size u64, checksum u32.
* **Resident section**: a normal cart's files (`meta.txt`, `main.lua`, icon, small
  tables, resident bank header) using the existing file-entry layout, capped at the
  existing 5 MB game-cart ceiling and 80 files. This is what the console loads into PSRAM.
* **Chunk index**: one entry per streamed chunk — id u32, offset u64, length u32, type u8
  (1 = PCM audio, 2 = text/story, 3 = map chunk, 4 = tile art, 5 = extra instrument data),
  flags u8, reserved u16, checksum u32. Chunk ids are assigned by the packer; offsets are
  absolute in the file.
* **Chunk data**: the streamed bytes.
* 2 GB fits in a single FAT32 file (FAT32's limit is 4 GB - 1); files larger than that would
  need exFAT or a multi-file split and are out of v1 scope.

### `meta.txt` additions

Inside the existing 1024-byte limit:

```
stream: 1
stream_format: 1
```

Unknown keys are already warned about by the packer. The new reader accepts these two keys;
the old reader never reaches them because it rejects the `MBCS` magic first. The resident
`meta.txt` still carries `title:`, `id:`, `palette:`, `screen:` and `depth:` as today, so
the new launcher can show the title and icon before deciding to run the cart.

### Graceful rejection rules

* Old console or old firmware, streaming cart: rejects on the bad magic with its existing
  "not a Moonboy cart (bad header)" message; the launcher cannot read its title and shows
  the file name. It cannot show a streaming-specific message without a firmware update.
* New console, `MBCS` cart with a `stream_format` it does not know, a bad index, an offset
  or length past the end of the file, a checksum mismatch, or a resident section over
  5 MB / 80 files: **refuse before `_init()` runs**, with a message that names the reason.
* New console, `MBC2` cart: runs exactly as today; streaming is not used.
* Any streaming cart must still obey the fixed on-screen limits; a cart cannot change
  palettes, screen size rules, fonts, sprite/map window sizes or voice count.

No new Lua API is decided here. The ledger rule stands: no other new cart API without
asking first. The first implementation should keep streaming internal (engine/editor-owned
chunks) unless the Director orders a Lua call.

---

## 5. Fallbacks (chosen before any measurement)

### Card pulled or read error mid-stream

* Every SD read is bounded: fail after a short timeout (target: error visible within
  500 ms), never block forever.
* Bounded retries (at most 2) for a transient read error; a removed card fails the retry.
* Audio ring-buffer underrun: fade the starved voice to silence within its 8 KB buffer
  window (about 370 ms at 22050 B/s); do not play stale or unwritten memory. Text and map
  chunks: keep the last complete chunk on screen; do not display half a chunk.
* Unrecoverable read error: stop the cart cleanly, keep saves intact, and show an error
  screen: "SD card read failed (chunk N). Reinsert the card and press A to restart." No
  save write happens after the error.

### Stream cart on non-streaming firmware

Refused before run as in section 4 (old firmware: existing bad-header refusal; new firmware
on an unknown `stream_format`: named refusal). Never partially play a streaming cart on old
firmware.

### First hardware-day measurement and pre-agreed gates

The first measurement is a **real SD card read throughput and latency number** on the
Waveshare board, taken with the display running and audio playing, using a test image that
reads one known file of at least 8 MB from the SD card in 4 KB and 16 KB blocks and logs:

* sustained sequential throughput (KB/s);
* per-read latency: p50, p95 and maximum over 60 s;
* count and length of stalls over 20 ms;
* time to report an error after the card is pulled (should be under 500 ms).

**Pre-agreed pass/fail gates (all must pass):**

| Gate | Pass threshold | Why |
|---|---|---|
| Sustained sequential read | **≥ 512 KB/s** | Four raw 22050 Hz, 8-bit voices need 88.2 KB/s; 512 KB/s leaves about 5.8x headroom for text/map chunks and FAT cache misses |
| p95 single 4 KB read latency | **≤ 15 ms** | One 60 fps frame is 16.7 ms; a read at p95 must not cost a whole frame |
| Maximum single read over 60 s | **≤ 50 ms** | Fits inside the 8 KB/voice ring-buffer margin and keeps start-up inside the earlier 5–10 ms costed range with room for one stall |
| Card removal error time | **≤ 500 ms** | The cart must fail visibly, not hang |

**If any gate fails:** do not ship streaming on that result. Fallback order, chosen now:
1. lower the scope — fewer simultaneous streamed voices (start at 2), lower sample rate for
   streamed audio, preload loops into RAM instead of streaming them;
2. re-measure with those changes; if still failing, defer streaming until the SD path or
   card is better;
3. the non-streaming 5 MB cart path stays the shipping path. No streaming build relies on
   unmeasured performance.

These thresholds are proposed in this design for the Director to confirm before hardware
day; they must not be changed after the number is known.

---

## 6. Collisions found while designing

No collision with a structural hardware fact has been proven. These are the constraints
that could collide, and how each is currently classified:

* **2 GB games and 1,000 instruments** exceed software limits, not hardware: current bank
  blob caps at 128 instruments and 1536 KB; a new `MBSF`/stream index version is required.
  2 GB also exceeds the signed 32-bit Lua/integer range by one byte and needs 64-bit file
  offsets in the reader; FAT32's single-file limit is 4 GB - 1, so 2 GB fits in one file.
* **PSRAM 8 MB** is shared with the 2 MB Lua heap and the 5 MB resident cart ceiling
  (`MB_CART_MAX_BYTES`). Streaming does not get new RAM for free; ring buffers and windows
  must fit inside the existing budget, or the ceiling and heap move together. Not a
  collision if the resident core stays small.
* **Internal SRAM 512 KB** already holds the framebuffer and tile sheet; the tile sheet
  may move to PSRAM only under the existing 3D fallback. No new internal-SRAM allocation is
  assumed.
* **SD speed is unmeasured.** Until the hardware-day gates pass, no claim is made that
  streaming works on the real board. This design does not route around unmeasured hardware.

If a bench measurement later shows a hardware wall no trick can route around (for example
the SD path is far below 64 KB/s or card removal hangs the bus), stop and present the
collision to the Director with options rather than designing around it.
