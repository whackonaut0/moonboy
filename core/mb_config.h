/* Moonboy core configuration. Everything platform-independent lives here.
 * Values marked PROPOSED are design defaults, not hardware-verified limits. */
#ifndef MB_CONFIG_H
#define MB_CONFIG_H

#define MB_VERSION_STR      "0.3.0"

/* ---- video ---------------------------------------------------------- */
/* 160x120 is exactly half of the board's 320x240 panel (2x integer scale). PROPOSED. */
/* The panel is 320 x 240. A cart says in meta.txt which of these it draws at ("screen: 320x240" or
 * "screen: 160x120"); 320 x 240 is the default. A 160 x 120 cart is doubled on the way to the glass and
 * hands the memory it saves back to its Lua heap. These two are the largest and the smallest allowed. */
#define MB_SCREEN_W         320       /* the default, and the largest */
#define MB_SCREEN_H         240
#define MB_SCREEN_W_SMALL   160
#define MB_SCREEN_H_SMALL   120
/* Colour model: the console has exactly MB_NUM_PALETTES fixed palettes of MB_PAL_COLORS colours (plus transparency).
 * Whatever is on screen is drawn with one of them; games cannot define colours. A "colour id" is palette * 5 + (shade - 1),
 * so the framebuffer holds 0..224. Shade 1 is the darkest colour of a palette, shade 5 the lightest (two palettes keep their artist's own order). */
#define MB_NUM_PALETTES     45
#define MB_PAL_COLORS       5
/* One more palette sits above the fixed ones: the LIVE palette. Its five colours are not fixed - the console
 * itself sets them while it runs, so it can fade a thing smoothly through colours the library does not hold.
 * This is the one place the console breaks its own colour rule, and it exists for the Moonboy logo on the
 * splash (ruled 2026-12-01). Only the system cart may draw with it; a game cannot reach it at all. */
#define MB_LIVE_PALETTE     MB_NUM_PALETTES
#define MB_NUM_COLORS       ((MB_NUM_PALETTES + 1) * MB_PAL_COLORS)
/* Text: the console carries a fixed set of MB_NUM_FONTS fonts (like the palettes and the instrument bank). A game picks
 * one with font(n); it cannot supply its own. Each font has its own glyph height, line height and per-glyph widths. */
#define MB_NUM_FONTS        8
#define MB_FONT_MAX_ROWS    16      /* the tallest glyph box any console font may use */
#define MB_FONT_MAX_W       16      /* the widest glyph any console font may use (one uint16 per row) */
#define MB_FONT_LINE        10      /* line height of the console's own screens (error screen, fallback menu) */
#define MB_UI_PALETTE       0       /* palette used by screens the console draws itself (error screen, fallback menu) */
#define MB_DEPTH_MAX        8       /* depth() range in pixels, -MB_DEPTH_MAX..MB_DEPTH_MAX (3D anaglyph mode) */
#define MB_SPRITE_SIZE      8
#define MB_SHEET_W          128     /* 16 x 16 sprites of 8x8 */
#define MB_SHEET_H          128
#define MB_SHEET_COLS       (MB_SHEET_W / MB_SPRITE_SIZE)
#define MB_NUM_SPRITES      256
#define MB_MAP_W            64
#define MB_MAP_H            64
#define MB_MAP_CELLS        (MB_MAP_W * MB_MAP_H)

/* ---- input ---------------------------------------------------------- */
/* Moonboy has no SELECT button: D-pad, A, B, X, Y, START. */

/* ---- audio ---------------------------------------------------------- */
#define MB_AUDIO_RATE       22050   /* PROPOSED */
#define MB_AUDIO_CHANNELS   4       /* lanes of sound effects and music (a pattern has one sfx per lane) */
#define MB_SVOICES          12      /* sampled-instrument voices that can sound at once (4 follow the sequencer lanes, the rest serve inote() and ringing-out notes) */

/* Music and sound effects (the sequencer runs on a control tick of MB_TICK_SAMPLES samples, about 119.8 per second). */
#define MB_TICK_SAMPLES     184
#define MB_NUM_SFX          64
#define MB_SFX_STEPS        32
#define MB_SFX_REC_BYTES    69      /* speed, length, loop start, loop end, type, then 32 steps of 2 bytes */
#define MB_NUM_PATTERNS     64
#define MB_PATTERN_REC_BYTES 5      /* 4 sfx numbers (0xFF = none), flags */

/* ---- LEDs ----------------------------------------------------------- */
#define MB_NUM_LEDS         4

/* ---- timing --------------------------------------------------------- */
#define MB_FPS_DEFAULT      60

/* ---- cart / save ---------------------------------------------------- */
/* Six files make a cart, plus one per map: maps are loaded one at a time so the console holds one
   map's ground rather than every map's at once, and Apollo allows 64 maps. A file entry is a name,
   a pointer and a length - 40 bytes - so this ceiling costs under 4 KB of the device's memory. */
#define MB_CART_MAX_FILES   80
/* A cart was capped at 512 KB because the ESP32-C6 board has 4 MB of flash and the app had to fit
   beside it. This board has 16 MB, with 12 MB of it given to carts, so a cart may be 8 MB - which
   is exactly the ceiling of a Game Boy Color cartridge, and a good deal more than the 1 to 2 MB a
   large one actually was. Nothing has to fit in RAM: maps load one at a time. */
#define MB_CART_MAX_BYTES   (8 * 1024 * 1024)
#define MB_SAVE_MAX_BYTES   4096

/* ---- Lua sandbox limits (PROPOSED, to be measured on real hardware) -- */
#ifndef MB_LUA_MEM_LIMIT
/* These numbers used to be an exercise in rationing. The ESP32-C6 board has 512 KB of SRAM and no
 * PSRAM, so the framebuffer and the game's Lua heap came out of the same pot:
 *
 *   320 x 240 flat :  75 + 200 = 275 KB      <- the engine alone needs about 200 KB to compile,
 *   320 x 240 3D   : 150 + 128 = 278 KB         which left nothing for a game
 *   160 x 120 flat :  19 + 256 = 275 KB      <- so this became the default, and 160 x 120 is
 *   160 x 120 3D   :  38 + 240 = 278 KB         FEWER PIXELS THAN A GAME BOY COLOR (160 x 144)
 *
 * The ESP32-S3-Touch-LCD-2.8 has 8 MB of PSRAM, and the rationing is over. The framebuffer stays in
 * internal SRAM, where it belongs - it is written every frame, and PSRAM is slower per access - and
 * costs 75 KB of 512 KB at full 320 x 240, or 150 KB in 3D. The Lua heap goes to PSRAM.
 *
 * So the screen is 320 x 240 again and the heap is no longer set by what the screen costs. 4 MB is
 * a deliberate stop well short of the 8 MB available: it leaves room for the framebuffers, the
 * audio DMA, the cart image and the firmware's own allocations, and it is about forty times what
 * the engine plus a large game was measured to use. A cart that reaches 4 MB has something wrong
 * with it, and a limit that catches a runaway is worth more than the last few megabytes.
 *
 * MEASURE ON HARDWARE (docs/BRINGUP.md): Lua running out of PSRAM takes a cache-miss cost that no
 * amount of arithmetic here will predict. Two cores at 240 MHz against the C6's one at 160 should
 * more than cover it, but that is a claim, not a measurement. If it does not hold, the move is to
 * put the Lua heap in internal SRAM - roughly 300 KB is available once the framebuffer is taken -
 * and spill only cart data to PSRAM. */
#define MB_LUA_MEM_LIMIT          (4 * 1024 * 1024)
#define MB_LUA_MEM_LIMIT_3D       (4 * 1024 * 1024)
#define MB_LUA_MEM_LIMIT_SMALL    (4 * 1024 * 1024)
#define MB_LUA_MEM_LIMIT_SMALL_3D (4 * 1024 * 1024)
#endif
#ifndef MB_LUA_STRIP_ABOVE
#define MB_LUA_STRIP_ABOVE  25                 /* per cent of the heap a cart's code may take before
                                                * its line numbers are thrown away to make room. A
                                                * small cart keeps them, which is what a beginner
                                                * reading an error message needs; a cart with a whole
                                                * engine in it cannot afford them. */
#endif
#ifndef MB_LUA_GC_PAUSE
#define MB_LUA_GC_PAUSE     120                /* per cent of live memory at which Lua collects again.
                                                * Lua's own default is 200, which on this heap means
                                                * never. */
#endif
#ifndef MB_LUA_INSTR_LIMIT
#define MB_LUA_INSTR_LIMIT  5000000            /* VM instructions per callback: runaway-loop guard, not a speed model */
#endif

#endif
