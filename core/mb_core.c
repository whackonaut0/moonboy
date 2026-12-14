/* Moonboy core: cart lifecycle and per-frame loop. */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "mb_internal.h"

int mb_lua_run_main(mb_t *mb);

/* The framebuffers are allocated, not declared, because their size is the cart's decision. Until a cart
 * is loaded the console is at the default 320 x 240 so the host has something real to show. */
/* Two allocators, because this console now has two kinds of memory to care about. See moonboy.h. */
static mb_allocators_t g_alloc;
static void *afast(size_t n) { return g_alloc.fast ? g_alloc.fast(n) : calloc(n, 1); }
static void *abulk(size_t n) { return g_alloc.bulk ? g_alloc.bulk(n) : calloc(n, 1); }
static void ffast(void *p)   { if (!p) return; if (g_alloc.fast_free) g_alloc.fast_free(p); else free(p); }
static void fbulk(void *p)   { if (!p) return; if (g_alloc.bulk_free) g_alloc.bulk_free(p); else free(p); }

void mb_set_allocators(const mb_allocators_t *a)
{
    if (a) g_alloc = *a; else memset(&g_alloc, 0, sizeof g_alloc);
}

int mb_set_screen(mb_t *mb, int w, int h, int want_stereo)
{
    if (!mb) return 0;
    int small = (w == MB_SCREEN_W_SMALL && h == MB_SCREEN_H_SMALL);
    if (!small && (w != MB_SCREEN_W || h != MB_SCREEN_H)) return 0;

    size_t n = (size_t)w * h;
    uint8_t *a = afast(n);                        /* written for every pixel of every frame */
    uint8_t *b = want_stereo ? afast(n) : NULL;
    if (!a || (want_stereo && !b)) { ffast(a); ffast(b); return 0; }

    ffast(mb->fb); ffast(mb->fbr);
    mb->fb = a; mb->fbr = b;
    mb->sw = w; mb->sh = h;
    mb_gfx_reset(mb);
    return 1;
}

mb_t *mb_new(const mb_host_t *host)
{
    mb_t *mb = calloc(1, sizeof *mb);
    if (!mb) return NULL;
    /* The sheet is read for every pixel drawn, so it goes with the framebuffer in fast memory. The
       map is read once per visible cell - about a thousand times a frame - and does not need to. */
    mb->sheet  = afast((size_t)MB_SHEET_W * MB_SHEET_H);
    mb->flags  = afast(MB_NUM_SPRITES);
    mb->map    = abulk((size_t)MB_MAP_CELLS * sizeof *mb->map);
    mb->mappal = abulk(MB_MAP_CELLS);
    if (!mb->sheet || !mb->flags || !mb->map || !mb->mappal) {
        ffast(mb->sheet); ffast(mb->flags); fbulk(mb->map); fbulk(mb->mappal);
        free(mb); return NULL;
    }
    if (host) mb->host = *host;
    mb->fps = MB_FPS_DEFAULT;
    if (!mb_set_screen(mb, MB_SCREEN_W, MB_SCREEN_H, 1)) { free(mb); return NULL; }
    mb->mem_limit = 0;      /* decided when a cart is loaded */
    mb_audio_reset(mb);
    return mb;
}

size_t mb_mem_limit(const mb_t *mb) { return mb ? mb->mem_limit : 0; }
int mb_screen_w(const mb_t *mb) { return mb ? mb->sw : MB_SCREEN_W; }
int mb_screen_h(const mb_t *mb) { return mb ? mb->sh : MB_SCREEN_H; }

void mb_free(mb_t *mb)
{
    if (!mb) return;
    mb_lua_stop(mb);
    /* The cart's soundfont points into the cart's bytes, and the mixer points at the soundfont.
     * Put the console's own bank back before either goes away. */
    if (mb->bank_handle) { mb_soundbank_use(NULL); mb_bankblob_free(mb->bank_handle); mb->bank_handle = NULL; }
    ffast(mb->fb);
    ffast(mb->fbr);
    ffast(mb->sheet);
    ffast(mb->flags);
    fbulk(mb->map);
    fbulk(mb->mappal);
    free(mb);
}

static void set_error(mb_t *mb, const char *msg)
{
    snprintf(mb->err, sizeof mb->err, "%s", msg);
    mb->state = MB_STATE_ERROR;
}

static void enter_error_state(mb_t *mb)
{
    mb->state = MB_STATE_ERROR;
    if (mb->host.audio_lock) mb->host.audio_lock(mb->host.user);
    mb_audio_silence(mb, -1);
    mb_music_stop(mb, 0);
    if (mb->host.audio_unlock) mb->host.audio_unlock(mb->host.user);
    memset(mb->led, 0, sizeof mb->led); mb->led_dirty = true;
}

static void flush_leds(mb_t *mb)
{
    if (mb->led_dirty && mb->host.led_write) mb->host.led_write(mb->host.user, mb->led);
    mb->led_dirty = false;
}

/* (Re)start the cart from its image: reset every piece of state, load assets, run main.lua and _init. */
void mb_reset(mb_t *mb)
{
    if (!mb->cart) return;
    mb_lua_stop(mb);
    mb_gfx_reset(mb);
    if (mb->host.audio_lock) mb->host.audio_lock(mb->host.user);
    mb_audio_reset(mb);
    if (mb->host.audio_unlock) mb->host.audio_unlock(mb->host.user);
    memset(mb->fb, 0, (size_t)mb->sw * mb->sh);
    if (mb->fbr) memset(mb->fbr, 0, (size_t)mb->sw * mb->sh);
    /* Sizes, not sizeof: these four became pointers when the sheet and the map outgrew a struct, and
       sizeof on a pointer clears eight bytes and leaves the rest of the sheet behind. */
    memset(mb->sheet, 0, (size_t)MB_SHEET_W * MB_SHEET_H);
    memset(mb->map, 0, (size_t)MB_MAP_CELLS * sizeof *mb->map);
    memset(mb->mappal, 0, MB_MAP_CELLS);
    memset(mb->flags, 0, MB_NUM_SPRITES);
    memset(mb->led, 0, sizeof mb->led); mb->led_dirty = true;
    mb->frame = 0; mb->fps = MB_FPS_DEFAULT; mb->btn = mb->btn_prev = mb->btn_pressed = 0;
    mb->t_down = mb->t_pressed = mb->t_released = false; mb->t_x = mb->t_y = 0;
    mb->rng = mb->cart_id ? mb->cart_id : 1;
    mb->err[0] = 0;

    const mb_file_t *f;
    char aerr[160];
    if (mb_cart_find(mb, "palette.bin")) {
        set_error(mb, "this cart carries its own palette (palette.bin). Moonboy carts cannot define colours any more: every cart uses the console's own palettes. Repack it with the current SDK.");
        enter_error_state(mb); return;
    }
    mb_audio_attach_banks(mb);
    if ((f = mb_cart_find(mb, "sheet.bin"))) {
        if (f->len != (MB_SHEET_W * MB_SHEET_H) / 2) {
            snprintf(aerr, sizeof aerr, "sheet.bin is %u bytes, expected %d", (unsigned)f->len, (MB_SHEET_W * MB_SHEET_H) / 2);
            set_error(mb, aerr); enter_error_state(mb); return;
        }
        for (uint32_t i = 0; i < f->len; i++) {            /* 4 bits per pixel, high nibble = left pixel; 0 = transparent, 1..5 = shade */
            int hi = f->data[i] >> 4, lo = f->data[i] & 15;
            if (hi > MB_PAL_COLORS || lo > MB_PAL_COLORS) {
                snprintf(aerr, sizeof aerr, "sheet.bin pixel %u holds %d: a sprite pixel must be 0 (see-through) or a shade 1..%d",
                         (unsigned)(i * 2 + (hi > MB_PAL_COLORS ? 0 : 1)), hi > MB_PAL_COLORS ? hi : lo, MB_PAL_COLORS);
                set_error(mb, aerr); enter_error_state(mb); return;
            }
            mb->sheet[i * 2] = (uint8_t)hi; mb->sheet[i * 2 + 1] = (uint8_t)lo;
        }
    }
    if ((f = mb_cart_find(mb, "map.bin"))) {                /* 4096 tile numbers, then 4096 palette numbers */
        /* Three bytes a cell now, not two: a tile number stopped fitting in one when the sheet grew
           to 4096 tiles. Tiles first, low byte then high byte, then one palette byte per cell. */
        if (f->len != MB_MAP_CELLS * (MB_TILE_BYTES + 1)) {
            snprintf(aerr, sizeof aerr, "map.bin is %u bytes, expected %d (two bytes of tile per cell, then a palette for every cell)",
                     (unsigned)f->len, MB_MAP_CELLS * (MB_TILE_BYTES + 1));
            set_error(mb, aerr); enter_error_state(mb); return;
        }
        const uint8_t *pal = f->data + (size_t)MB_MAP_CELLS * MB_TILE_BYTES;
        for (int i = 0; i < MB_MAP_CELLS; i++) {
            unsigned t = (unsigned)f->data[i * 2] | ((unsigned)f->data[i * 2 + 1] << 8);
            if (t >= MB_NUM_SPRITES) {
                snprintf(aerr, sizeof aerr, "map.bin cell %d uses tile %u: the console has tiles 0..%d", i, t, MB_NUM_SPRITES - 1);
                set_error(mb, aerr); enter_error_state(mb); return;
            }
            if (pal[i] >= MB_NUM_PALETTES) {
                snprintf(aerr, sizeof aerr, "map.bin cell %d uses palette %d: the console has palettes 0..%d", i, pal[i], MB_NUM_PALETTES - 1);
                set_error(mb, aerr); enter_error_state(mb); return;
            }
        }
        for (int i = 0; i < MB_MAP_CELLS; i++)
            mb->map[i] = (uint16_t)(f->data[i * 2] | (f->data[i * 2 + 1] << 8));
        memcpy(mb->mappal, pal, MB_MAP_CELLS);
    }
    if ((f = mb_cart_find(mb, "flags.bin"))) {
        if (f->len != MB_NUM_SPRITES) {
            snprintf(aerr, sizeof aerr, "flags.bin is %u bytes, expected %d", (unsigned)f->len, MB_NUM_SPRITES);
            set_error(mb, aerr); enter_error_state(mb); return;
        }
        memcpy(mb->flags, f->data, f->len);
    }

    char err[160];
    if (mb_lua_start(mb, err, sizeof err) != 0) { set_error(mb, err); enter_error_state(mb); return; }
    mb->state = MB_STATE_RUNNING;
    if (mb_lua_run_main(mb) != 0) { enter_error_state(mb); return; }
    if (!mb_lua_has(mb, "_update") && !mb_lua_has(mb, "_draw")) {
        set_error(mb, "main.lua must define function _update() and/or function _draw()");
        enter_error_state(mb);
        return;
    }
    if (mb_lua_call(mb, "_init") < 0) enter_error_state(mb);
}

int mb_load_cart(mb_t *mb, const uint8_t *blob, size_t len, char *err, size_t errsz)
{
    mb_lua_stop(mb);
    mb->state = MB_STATE_EMPTY;
    mb->cart = blob; mb->cart_len = len;
    if (mb_cart_parse(mb, err, errsz) != 0) { mb->cart = NULL; mb->cart_len = 0; mb->nfiles = 0; return -1; }
    mb->cart_id = mb_hash32(blob, len);
    /* The cart chooses its screen and whether it wants the 3D mode, and the heap it may use follows:
     * two 320 x 240 framebuffers cost 150 KB, which 192 KB of Lua on top of will not fit in 512 KB. */
    { mb_meta_t *m = malloc(sizeof *m);
      if (m && mb_cart_meta_blob(blob, len, m) == 0) {
          int w = m->screen_w ? m->screen_w : MB_SCREEN_W;
          int h = m->screen_h ? m->screen_h : MB_SCREEN_H;
          int big = (w == MB_SCREEN_W);
          if (!mb_set_screen(mb, w, h, m->want_depth)) {
              free(m);
              set_error(mb, "not enough memory for the screen this cart asked for");
              return -1;
          }
          if (big) mb->mem_limit = m->want_depth ? MB_LUA_MEM_LIMIT_3D : MB_LUA_MEM_LIMIT;
          else mb->mem_limit = m->want_depth ? MB_LUA_MEM_LIMIT_SMALL_3D : MB_LUA_MEM_LIMIT_SMALL;
      }
      free(m); }

    { mb_meta_t *m = malloc(sizeof *m);                        /* saves follow the cart's id when it has one */
      mb->save_id = mb->cart_id;
      if (m) { if (mb_cart_meta_blob(blob, len, m) == 0 && m->has_id) mb->save_id = m->save_id; free(m); } }

    /* The cart's own instruments, if it brought any. The console keeps three, for its own menus;
     * everything else a game plays comes with the game. Read in place out of the cart - the bytes
     * are already here and already have to stay put, so there is nothing to copy and nothing to
     * stream.
     *
     * A cart with no soundfont falls back to the console's three, which is what the system cart
     * itself does. A cart with a broken one is refused rather than played: a soundfont that failed
     * its bounds checks is somebody else's memory. */
    if (mb->bank_handle) { mb_soundbank_use(NULL); mb_bankblob_free(mb->bank_handle); mb->bank_handle = NULL; }
    {
        const mb_file_t *bf = mb_cart_find(mb, "bank.mbsf");
        if (bf) {
            const mb_soundbank_t *bank = NULL;
            char why[200] = "";
            mb->bank_handle = mb_bankblob_open(bf->data, bf->len, &bank, why, sizeof why);
            if (!mb->bank_handle) {
                set_error(mb, why[0] ? why : "this cart's soundfont could not be read");
                if (err && errsz) snprintf(err, errsz, "%s", why[0] ? why : "this cart's soundfont could not be read");
                return -1;
            }
            mb_soundbank_use(bank);
        }
    }
    mb_reset(mb);
    return 0;
}

void mb_set_system(mb_t *mb, const mb_sys_host_t *sys)
{
    if (sys) { mb->sys = *sys; mb->is_system = true; } else { memset(&mb->sys, 0, sizeof mb->sys); mb->is_system = false; }
}

void mb_set_touch(mb_t *mb, int down, int x, int y)
{
    mb->t_in_down = down != 0;
    if (x < 0) x = 0;
    if (x > mb->sw - 1) x = mb->sw - 1;
    if (y < 0) y = 0;
    if (y > mb->sh - 1) y = mb->sh - 1;
    mb->t_in_x = x; mb->t_in_y = y;
}

void mb_tick(mb_t *mb, uint32_t buttons)
{
    bool was_down = mb->t_down;
    mb->t_down = mb->t_in_down;
    if (mb->t_down) { mb->t_x = mb->t_in_x; mb->t_y = mb->t_in_y; }
    mb->t_pressed = mb->t_down && !was_down;
    mb->t_released = !mb->t_down && was_down;

    mb->btn_prev = mb->btn;
    mb->btn = buttons & ((1u << MB_BTN_COUNT) - 1u);
    mb->btn_pressed = mb->btn & ~mb->btn_prev;

    if (mb->state == MB_STATE_EMPTY) { memset(mb->fb, 0, (size_t)mb->sw * mb->sh); return; }
    if (mb->state == MB_STATE_ERROR) {
        mb_draw_error_screen(mb);
        flush_leds(mb);
        if (mb->btn_pressed & (1u << MB_A)) mb_reset(mb);
        return;
    }
    mb->depth = 0;                                           /* depth() only lasts for one _update or _draw */
    int rc = mb_lua_call(mb, "_update");
    if (rc < 0) { enter_error_state(mb); mb_draw_error_screen(mb); flush_leds(mb); return; }
    mb->depth = 0;
    rc = mb_lua_call(mb, "_draw");
    if (rc < 0) { enter_error_state(mb); mb_draw_error_screen(mb); flush_leds(mb); return; }
    mb->frame++;
    if (mb->host.audio_lock) mb->host.audio_lock(mb->host.user);
    mb_audio_frame_tick(mb);
    if (mb->host.audio_unlock) mb->host.audio_unlock(mb->host.user);
    flush_leds(mb);
}

const uint8_t *mb_pixels(const mb_t *mb) { return mb->fb; }
const uint8_t *mb_pixels_right(const mb_t *mb) { return mb->fbr ? mb->fbr : mb->fb; }
int mb_fps(const mb_t *mb) { return mb->fps; }

void mb_live_rgb(const mb_t *mb, uint8_t out[MB_PAL_COLORS][3])
{
    for (int s = 0; s < MB_PAL_COLORS; s++)
        for (int k = 0; k < 3; k++) out[s][k] = mb ? mb->live[s][k] : 0;
}

int mb_live_changed(const mb_t *mb)
{
    if (!mb || !mb->live_dirty) return 0;
    ((mb_t *)mb)->live_dirty = false;
    return 1;
}

void mb_live_set(mb_t *mb, int shade, int r, int g, int b)
{
    if (!mb || shade < 1 || shade > MB_PAL_COLORS) return;
    uint8_t *c = mb->live[shade - 1];
    uint8_t nr = (uint8_t)(r < 0 ? 0 : r > 255 ? 255 : r);
    uint8_t ng = (uint8_t)(g < 0 ? 0 : g > 255 ? 255 : g);
    uint8_t nb = (uint8_t)(b < 0 ? 0 : b > 255 ? 255 : b);
    if (c[0] != nr || c[1] != ng || c[2] != nb) { c[0] = nr; c[1] = ng; c[2] = nb; mb->live_dirty = true; }
}
int mb_state(const mb_t *mb) { return mb->state; }
const char *mb_error(const mb_t *mb) { return mb->err; }
uint32_t mb_cart_id(const mb_t *mb) { return mb->cart_id; }
uint32_t mb_save_id(const mb_t *mb) { return mb->save_id; }
uint32_t mb_frame_count(const mb_t *mb) { return mb->frame; }
size_t mb_lua_mem_used(const mb_t *mb) { return mb->mem_used; }
/* What the cart would still be holding with nothing left to collect. mem_used counts rubbish the
 * collector has not got to yet, which can be a fifth of the heap, so a budget judged on it is a
 * guess. This one collects first, which is why it is for reports and tests and not for a frame. */
size_t mb_lua_mem_live(mb_t *mb)
{
    if (!mb->L) return mb->mem_used;
    lua_gc(mb->L, LUA_GCCOLLECT, 0);
    lua_gc(mb->L, LUA_GCSETPAUSE, MB_LUA_GC_PAUSE);
    return mb->mem_used;
}
size_t mb_lua_mem_peak(const mb_t *mb) { return mb->mem_peak; }
