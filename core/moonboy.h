/* Moonboy core: public C API.
 * The same core is linked into the emulator (desktop/Android) and the ESP32-S3 firmware. */
#ifndef MOONBOY_H
#define MOONBOY_H

#include <stdint.h>
#include <stddef.h>
#include "mb_config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Button indices. Bit n of the button mask = button n. */
enum {
    MB_LEFT = 0, MB_RIGHT, MB_UP, MB_DOWN,
    MB_A, MB_B, MB_X, MB_Y, MB_START,
    MB_BTN_COUNT
};

enum { MB_STATE_EMPTY = 0, MB_STATE_RUNNING, MB_STATE_ERROR };

typedef struct mb mb_t;

/* Read-only facts about the machine a cart is running on, for diagnostic carts (hwinfo() in Lua).
 *
 * Facts, not permissions. Nothing here lets a cart change anything, and nothing in the console ever
 * reads these values back from Lua, so there is no way to write through this. A host that knows none
 * of it - every desktop host - leaves the callback NULL and the Lua side reports hardware = false.
 *
 * sram_flat and sram_3d are the figures from boot, before any cart ran: "what a game would be left
 * with". They are deliberately not recomputed per call, because by then the running cart's own sheet
 * and framebuffer are already subtracted and the subtraction would happen twice. sram_free is live. */
typedef struct {
    uint32_t sram_free;      /* free internal SRAM right now, bytes */
    int32_t  sram_flat;      /* internal SRAM left after the sheet and one framebuffer; may be negative */
    int32_t  sram_3d;        /* the same with two framebuffers (3D); CONSTITUTION.md ruling 2d watches this */
    uint32_t psram_total;    /* 0 = no PSRAM found */
    uint32_t psram_free;
    char     touch[16];      /* the touch controller that answered: "CST328", "CST3530", "" = neither */
    char     board[24];      /* "esp32s3", "" = unknown */
} mb_hwinfo_t;

/* Services the platform provides. Optional callbacks may be NULL. */
typedef struct mb_host {
    uint32_t (*millis)(void *user);                              /* optional, only used for log timestamps */
    void     (*log)(void *user, const char *msg);                /* optional: Lua print() / diagnostics */
    void     (*led_write)(void *user, const uint8_t rgb[MB_NUM_LEDS][3]);   /* optional */
    int      (*save_read)(void *user, uint32_t cart_id, uint8_t *buf, int max);       /* length, or -1 if none */
    int      (*save_write)(void *user, uint32_t cart_id, const uint8_t *buf, int len); /* 0 = ok */
    void     (*audio_lock)(void *user);                          /* optional: guard against audio thread */
    void     (*audio_unlock)(void *user);
    int      (*hwinfo)(void *user, mb_hwinfo_t *out);             /* optional: fill in and return 1; see mb_hwinfo_t */
    void     *user;
} mb_host_t;

mb_t *mb_new(const mb_host_t *host);
void  mb_free(mb_t *mb);

/* Load and start a packed cartridge (.mbc image). The buffer must stay valid while the cart runs.
 * Returns 0 on success; on failure returns non-zero and writes a message to err. */
/* The cart is NOT copied. The console reads its tiles, sound records and patterns straight out of
 * `blob`, which is what keeps a real Moonboy's RAM free, so `blob` must stay alive and unchanged until
 * after mb_free(). Freeing it first is a use-after-free that often still sounds and looks right. */
int   mb_load_cart(mb_t *mb, const uint8_t *blob, size_t len, char *err, size_t errsz);
/* Restart the loaded cart from scratch. */
void  mb_reset(mb_t *mb);

/* Touch input for the next frame: down = finger on the screen, x/y in screen pixels (0..MB_SCREEN_W-1, 0..MB_SCREEN_H-1;
 * values outside are clamped). One touch point only. Call before mb_tick(); if never called, there is no touch. */
void  mb_set_touch(mb_t *mb, int down, int x, int y);

/* Run one frame (_update then _draw). buttons = bitmask of MB_* held right now. */
void  mb_tick(mb_t *mb, uint32_t buttons);

/* Results */
/* The screen this cart asked for. A host must read these rather than assume MB_SCREEN_W/H, because a
 * cart may ask for 160 x 120 and be doubled on the way to the panel. */
int mb_screen_w(const mb_t *mb);
int mb_screen_h(const mb_t *mb);
int mb_set_screen(mb_t *mb, int w, int h, int want_stereo);
size_t mb_mem_limit(const mb_t *mb);   /* the Lua heap this cart is allowed, which its screen choice decides */

const uint8_t *mb_pixels(const mb_t *mb);                        /* mb_screen_w()*mb_screen_h() colour ids 0..MB_NUM_COLORS-1 (left eye when 3D is on) */
const uint8_t *mb_pixels_right(const mb_t *mb);                  /* right-eye image; only meaningful while mb_stereo_active() */
int   mb_fps(const mb_t *mb);                                    /* 30 or 60 */
int   mb_state(const mb_t *mb);
const char *mb_error(const mb_t *mb);
uint32_t mb_cart_id(const mb_t *mb);
uint32_t mb_frame_count(const mb_t *mb);
/* Keep the line numbers in loaded chunks. They cost real heap on the console, so they are thrown away
 * by default and an error says only which file; turn this on while hunting a bug in a cart. */
void mb_lua_keep_lines(int on);
size_t mb_lua_mem_used(const mb_t *mb);
size_t mb_lua_mem_live(mb_t *mb);      /* the same, after collecting: for reports, not for a frame */
size_t mb_lua_mem_peak(const mb_t *mb);

/* Audio: fill n mono signed 16-bit samples at MB_AUDIO_RATE. Safe to call from another thread
 * when the host provides audio_lock/audio_unlock. */
void  mb_audio_render(mb_t *mb, int16_t *out, int n);

/* The palette library. Colour id = palette * MB_PAL_COLORS + (shade - 1). Inside a palette the colours run dark to light. */
/* Where the console's big buffers come from. The default for both is calloc, which is right for a
 * desktop. A device with two kinds of memory sets them before calling mb_new: "fast" is for what is
 * read or written for every pixel - the framebuffer and the tile sheet - and "bulk" is for what is
 * not, chiefly the map. Both must return zeroed memory and must pair with the matching free. */
typedef struct {
    void *(*fast)(size_t n);     /* zeroed; NULL means calloc */
    void  (*fast_free)(void *p);
    void *(*bulk)(size_t n);     /* zeroed; NULL means calloc */
    void  (*bulk_free)(void *p);
} mb_allocators_t;
void  mb_set_allocators(const mb_allocators_t *a);

void  mb_library_rgb(uint8_t out[MB_NUM_COLORS][3]);
/* The live palette's five colours as they stand this frame. A host that has already built its lookup table from
 * mb_library_rgb patches entries MB_LIVE_PALETTE * MB_PAL_COLORS onward with these, once a frame. */
void  mb_live_rgb(const mb_t *mb, uint8_t out[MB_PAL_COLORS][3]);
int   mb_live_changed(const mb_t *mb);      /* 1 if the live palette moved since the last call to this */
const char *mb_palette_name(int palette);                        /* "" when out of range */
const char *mb_palette_author(int palette);
const char *mb_palette_slug(int palette);

/* 3D (anaglyph) mode. The player switches it on in the settings and the host passes that on with mb_set_stereo(); while it is
 * on, the core draws every pixel twice (left and right eye, shifted by the cart's depth()). The host shows the two images as
 * one red/cyan picture only when mb_stereo_active() is true, i.e. the setting is on AND the cart has called depth() at least
 * once; a cart that never uses depth() looks exactly the same with 3D on or off. */
void  mb_set_stereo(mb_t *mb, int on);
int   mb_stereo(const mb_t *mb);                                 /* the setting */
int   mb_stereo_active(const mb_t *mb);
int   mb_anaglyph_red(const uint8_t rgb[3]);                     /* the red channel the left eye contributes: brightness of rgb */
void  mb_anaglyph_rgb(const uint8_t left[3], const uint8_t right[3], uint8_t out[3]);   /* red = brightness(left); green, blue = right */

/* Cart information (title, author, icon, save id) ------------------------------------------------------------------ */
#define MB_ICON_W 24
#define MB_ICON_H 24
#define MB_META_MAX_BYTES 1024            /* largest meta.txt */
typedef struct {
    char title[24], author[24], version[12], description[64], id[32];
    int  has_id;                          /* the cart set "id:"; saves then follow the id and survive repacking */
    uint32_t save_id;                     /* valid when has_id; otherwise saves are keyed by the hash of the whole cart */
    /* The screen and the 3D mode this cart asked for ("screen: 320x240" / "screen: 160x120",
     * "depth: on"). 320 x 240 is the default; a 160 x 120 cart is doubled on the way to the panel and
     * gets the memory it saves back as Lua heap. */
    int  screen_w, screen_h;
    int  want_depth;
    int  has_icon;
    int  icon_pal;                        /* palette 0..MB_NUM_PALETTES-1 the icon is drawn with (meta.txt "palette:"), default 0 */
    uint8_t icon[MB_ICON_W * MB_ICON_H / 2];   /* 4 bits per pixel, high nibble first: 0 = see-through, 1..5 = shade of icon_pal */
} mb_meta_t;

/* Read cart information without loading the cart. rd() copies n bytes at byte offset `offset` of the cart image to buf and
 * returns 0 (it may read from a file); total = size of the image. Returns 0 if the image is a valid container (a cart
 * without meta.txt is fine: every field stays empty), non-zero if it is not. */
typedef int (*mb_read_fn)(void *user, size_t offset, void *buf, size_t n);
int  mb_cart_meta(mb_read_fn rd, void *user, size_t total, mb_meta_t *out);
int  mb_cart_meta_blob(const uint8_t *blob, size_t len, mb_meta_t *out);
/* Parse the text of a meta.txt ("title: ..." lines; the old two-line form "title / description" still works).
 * Returns the number of unknown or malformed lines, which a packer can report. */
int  mb_meta_parse_text(const char *text, size_t len, mb_meta_t *out);
/* The key under which a cart's save data is stored: the id when the cart has one, else the cart hash. */
uint32_t mb_save_id(const mb_t *mb);
uint32_t mb_save_id_from_text(const char *id);

/* The system cart (the home screen) is an ordinary Lua cart that is also given a `sys` table. Only the host can switch
 * this on, so a game on a cartridge can never reach it. The host answers these calls with real data. */
enum { MB_SET_VOLUME = 0, MB_SET_BRIGHTNESS, MB_SET_LEDS, MB_SET_SD_PRESENT /* read only */, MB_SET_3D, MB_SET_THEME /* system palette 0..MB_NUM_PALETTES-1 */, MB_SET_FONT /* system font 0..MB_NUM_FONTS-1 */, MB_SET_COUNT };
typedef struct mb_sys_host {
    int  (*cart_count)(void *user);
    int  (*cart_info)(void *user, int index, mb_meta_t *out);   /* 0 = ok; title falls back to the file name */
    int  (*launch)(void *user, int index);                      /* ask the host to start this cart after the current frame */
    int  (*get)(void *user, int key);                           /* MB_SET_* */
    void (*set)(void *user, int key, int value);
    int  (*battery_mv)(void *user);                             /* 0 = unknown */
    void *user;
} mb_sys_host_t;

void mb_set_system(mb_t *mb, const mb_sys_host_t *sys);   /* call before mb_load_cart; NULL turns it off */

/* Utility */
uint32_t mb_hash32(const void *data, size_t len);                /* FNV-1a, used for cart ids and test checksums */

#ifdef __cplusplus
}
#endif
#endif
