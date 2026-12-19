/* Sandboxed Lua 5.4 runtime and the Moonboy game API. */
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "mb_internal.h"

#define HOOK_EVERY 1000

static mb_t *getmb(lua_State *L) { return *(mb_t **)lua_getextraspace(L); }

/* ---------- allocator with a hard memory limit ---------- */
static void *l_alloc(void *ud, void *ptr, size_t osize, size_t nsize)
{
    mb_t *mb = ud;
    size_t old = ptr ? osize : 0;
    if (nsize == 0) {
        if (ptr) { mb->mem_used -= old; free(ptr); }
        return NULL;
    }
    if (nsize > old && mb->mem_used - old + nsize > mb->mem_limit) return NULL;
    void *np = realloc(ptr, nsize);
    if (!np) return NULL;
    mb->mem_used = mb->mem_used - old + nsize;
    if (mb->mem_used > mb->mem_peak) mb->mem_peak = mb->mem_used;
    return np;
}

static int l_panic(lua_State *L)
{
    mb_t *mb = getmb(L);
    snprintf(mb->err, sizeof mb->err, "fatal Lua error: %s", lua_tostring(L, -1) ? lua_tostring(L, -1) : "?");
    return 0;   /* returning makes Lua call abort(); only reachable if a call was made outside pcall */
}

/* ---------- argument helpers ---------- */
static int to_int(lua_Number n)
{
    if (n != n) return 0;
    if (n > 1.0e6) n = 1.0e6;
    if (n < -1.0e6) n = -1.0e6;
    return (int)floor((double)n);
}
static int ai(lua_State *L, int i) { return to_int(luaL_checknumber(L, i)); }
static int oi(lua_State *L, int i, int def) { return lua_isnoneornil(L, i) ? def : ai(L, i); }
/* A shade argument (1 = darkest .. 5 = lightest) becomes a colour id in the current palette. Anything else is an error. */
static int shade_arg(lua_State *L, int i)
{
    int sh = ai(L, i);
    if (sh < 1 || sh > MB_PAL_COLORS) luaL_argerror(L, i, "a shade must be 1 (darkest) to 5 (lightest); colours come from palette()");
    return sh;
}
static int col(lua_State *L, int i)
{
    mb_t *mb = getmb(L);
    int sh = lua_isnoneornil(L, i) ? mb->pen : shade_arg(L, i);
    return mb->cur_pal * MB_PAL_COLORS + sh - 1;
}
static int pal_arg(lua_State *L, int i)
{
    int p = ai(L, i);
    /* The system cart may also name the live palette (MB_LIVE_PALETTE), whose colours it sets with sys.tint.
     * A game cannot: the console's colour rule holds for every cart but the console's own. */
    int top = getmb(L)->is_system ? MB_LIVE_PALETTE : MB_NUM_PALETTES - 1;
    if (p < 0 || p > top) {
        /* built from the macro, not typed in: these said 0..44 for a day after the library grew */
        char m[48];
        snprintf(m, sizeof m, "palette must be 0..%d", top);
        luaL_argerror(L, i, m);
    }
    return p;
}

static void alock(mb_t *mb)   { if (mb->host.audio_lock)   mb->host.audio_lock(mb->host.user); }
static void aunlock(mb_t *mb) { if (mb->host.audio_unlock) mb->host.audio_unlock(mb->host.user); }

/* ---------- graphics ---------- */
static int f_cls(lua_State *L)
{
    mb_t *mb = getmb(L);
    int sh = lua_isnoneornil(L, 1) ? 1 : shade_arg(L, 1);          /* cls() clears to shade 1 of the current palette */
    mb_cls(mb, mb->cur_pal * MB_PAL_COLORS + sh - 1);
    return 0;
}
static int f_color(lua_State *L) { getmb(L)->pen = shade_arg(L, 1); return 0; }
static int f_font(lua_State *L)        /* font(n) selects the font for everything drawn next; font() returns it */
{
    mb_t *mb = getmb(L);
    if (lua_isnoneornil(L, 1)) { lua_pushinteger(L, mb->cur_font); return 1; }
    int n = ai(L, 1);
    if (n < 0 || n >= MB_NUM_FONTS) luaL_argerror(L, 1, "font must be 0..7; see FONTS and the font table in docs/API.md");
    mb->cur_font = n;
    return 0;
}
static int f_font_name(lua_State *L)   /* font_name(n) -> the name of console font n */
{
    int n = ai(L, 1);
    lua_pushstring(L, (n >= 0 && n < MB_NUM_FONTS) ? mb_fonts[n].name : "");
    return 1;
}
static int f_fontline(lua_State *L)    /* fontline() -> line height of the current font, in pixels */
{
    lua_pushinteger(L, mb_text_height(getmb(L)));
    return 1;
}
static int f_palette(lua_State *L)     /* palette(p) selects the palette for everything drawn next; palette() returns it */
{
    mb_t *mb = getmb(L);
    if (lua_isnoneornil(L, 1)) { lua_pushinteger(L, mb->cur_pal); return 1; }
    mb->cur_pal = pal_arg(L, 1);
    return 0;
}
static int f_pset(lua_State *L)  { mb_pset(getmb(L), ai(L, 1), ai(L, 2), col(L, 3)); return 0; }
static int f_pget(lua_State *L)        /* pget(x, y) -> the shade (1..5) of that screen pixel; 0 outside the screen */
{
    int c = mb_pget(getmb(L), ai(L, 1), ai(L, 2));
    lua_pushinteger(L, c < 0 ? 0 : c % MB_PAL_COLORS + 1);
    return 1;
}
static int f_ppal(lua_State *L)        /* ppal(x, y) -> the palette (0..MB_NUM_PALETTES-1) of that screen pixel; 0 outside the screen */
{
    int c = mb_pget(getmb(L), ai(L, 1), ai(L, 2));
    lua_pushinteger(L, c < 0 ? 0 : c / MB_PAL_COLORS);
    return 1;
}
static int f_line(lua_State *L)  { mb_line(getmb(L), ai(L, 1), ai(L, 2), ai(L, 3), ai(L, 4), col(L, 5)); return 0; }
static int f_rect(lua_State *L)  { mb_rect(getmb(L), ai(L, 1), ai(L, 2), ai(L, 3), ai(L, 4), col(L, 5)); return 0; }
static int f_rectfill(lua_State *L) { mb_rectfill(getmb(L), ai(L, 1), ai(L, 2), ai(L, 3), ai(L, 4), col(L, 5)); return 0; }
static int f_circ(lua_State *L)  { mb_circ(getmb(L), ai(L, 1), ai(L, 2), ai(L, 3), col(L, 4)); return 0; }
static int f_circfill(lua_State *L) { mb_circfill(getmb(L), ai(L, 1), ai(L, 2), ai(L, 3), col(L, 4)); return 0; }

static int f_text(lua_State *L)
{
    size_t n; const char *s = luaL_tolstring(L, 1, &n);
    int end = mb_text(getmb(L), s, ai(L, 2), ai(L, 3), col(L, 4));
    lua_pushinteger(L, end);
    return 1;
}
static int f_textw(lua_State *L)
{
    size_t n; const char *s = luaL_tolstring(L, 1, &n);
    lua_pushinteger(L, mb_text_width(getmb(L), s));
    return 1;
}
static int f_sprrow(lua_State *L)      /* sprrow(n, x, y, w, h, row [, flip_x, flip_y [, palette]]) */
{
    mb_t *mb = getmb(L);
    int pal = lua_isnoneornil(L, 9) ? mb->cur_pal : pal_arg(L, 9);
    mb_spr_row(mb, ai(L, 1), ai(L, 2), ai(L, 3), oi(L, 4, 1), oi(L, 5, 1), ai(L, 6),
               lua_toboolean(L, 7), lua_toboolean(L, 8), pal);
    return 0;
}
static int f_spr(lua_State *L)         /* spr(n, x, y [, w, h [, flip_x, flip_y [, palette]]]) */
{
    mb_t *mb = getmb(L);
    int pal = lua_isnoneornil(L, 8) ? mb->cur_pal : pal_arg(L, 8);
    mb_spr(mb, ai(L, 1), ai(L, 2), ai(L, 3), oi(L, 4, 1), oi(L, 5, 1), lua_toboolean(L, 6), lua_toboolean(L, 7), pal);
    return 0;
}
static int f_map(lua_State *L)
{
    mb_map(getmb(L), ai(L, 1), ai(L, 2), ai(L, 3), ai(L, 4), oi(L, 5, MB_MAP_W), oi(L, 6, MB_MAP_H));
    return 0;
}
static int f_mget(lua_State *L)        /* mget(x, y) -> the tile number; 0 outside the map */
{
    int x = ai(L, 1), y = ai(L, 2);
    lua_pushinteger(L, (x < 0 || x >= MB_MAP_W || y < 0 || y >= MB_MAP_H) ? 0 : getmb(L)->map[y * MB_MAP_W + x]);
    return 1;
}
static int f_mpal(lua_State *L)        /* mpal(x, y) -> the palette (0..MB_NUM_PALETTES-1) of that map cell; 0 outside the map */
{
    int x = ai(L, 1), y = ai(L, 2);
    lua_pushinteger(L, (x < 0 || x >= MB_MAP_W || y < 0 || y >= MB_MAP_H) ? 0 : getmb(L)->mappal[y * MB_MAP_W + x]);
    return 1;
}
static int f_mset(lua_State *L)        /* mset(x, y, tile [, palette]); without a palette the cell keeps the one it has */
{
    mb_t *mb = getmb(L);
    int x = ai(L, 1), y = ai(L, 2), t = ai(L, 3);
    if (t < 0 || t >= MB_NUM_SPRITES) {
        char m[40];
        snprintf(m, sizeof m, "tile must be 0..%d", MB_NUM_SPRITES - 1);   /* built, not typed */
        luaL_argerror(L, 3, m);
    }
    int p = lua_isnoneornil(L, 4) ? -1 : pal_arg(L, 4);
    if (x >= 0 && x < MB_MAP_W && y >= 0 && y < MB_MAP_H) {
        mb->map[y * MB_MAP_W + x] = (uint8_t)t;
        if (p >= 0) mb->mappal[y * MB_MAP_W + x] = (uint8_t)p;
    }
    return 0;
}
static int f_sget(lua_State *L)        /* sget(x, y) -> 0 (see-through) or a shade 1..5 */
{
    int x = ai(L, 1), y = ai(L, 2);
    lua_pushinteger(L, (x < 0 || x >= MB_SHEET_W || y < 0 || y >= MB_SHEET_H) ? 0 : getmb(L)->sheet[y * MB_SHEET_W + x]);
    return 1;
}
static int f_sset(lua_State *L)        /* sset(x, y, shade): 0 = see-through, 1..5 = shade */
{
    int x = ai(L, 1), y = ai(L, 2), c = ai(L, 3);
    if (c < 0 || c > MB_PAL_COLORS) luaL_argerror(L, 3, "a sprite pixel is 0 (see-through) or a shade 1..5");
    if (x >= 0 && x < MB_SHEET_W && y >= 0 && y < MB_SHEET_H) getmb(L)->sheet[y * MB_SHEET_W + x] = (uint8_t)c;
    return 0;
}
static int f_fget(lua_State *L)
{
    int n = ai(L, 1);
    int f = (n < 0 || n >= MB_NUM_SPRITES) ? 0 : getmb(L)->flags[n];
    if (lua_isnoneornil(L, 2)) lua_pushinteger(L, f);
    else lua_pushboolean(L, (f >> (ai(L, 2) & 7)) & 1);
    return 1;
}
static int f_fset(lua_State *L)
{
    int n = ai(L, 1);
    if (n < 0 || n >= MB_NUM_SPRITES) return 0;
    uint8_t *f = &getmb(L)->flags[n];
    if (lua_gettop(L) == 2) *f = (uint8_t)ai(L, 2);
    else { int bit = 1 << (ai(L, 2) & 7); if (lua_toboolean(L, 3)) *f |= bit; else *f &= (uint8_t)~bit; }
    return 0;
}
static int f_camera(lua_State *L) { mb_t *mb = getmb(L); mb->cam_x = oi(L, 1, 0); mb->cam_y = oi(L, 2, 0); return 0; }
static int f_clip(lua_State *L)
{
    mb_t *mb = getmb(L);
    if (lua_isnoneornil(L, 1)) { mb->clip_x0 = 0; mb->clip_y0 = 0; mb->clip_x1 = mb->sw; mb->clip_y1 = mb->sh; return 0; }
    int x = ai(L, 1), y = ai(L, 2), w = ai(L, 3), h = ai(L, 4);
    int x1 = x + w, y1 = y + h;
    if (x < 0) { x = 0; }
    if (y < 0) { y = 0; }
    if (x1 > mb->sw) { x1 = mb->sw; }
    if (y1 > mb->sh) { y1 = mb->sh; }
    if (x1 < x) { x1 = x; }
    if (y1 < y) { y1 = y; }
    mb->clip_x0 = x; mb->clip_y0 = y; mb->clip_x1 = x1; mb->clip_y1 = y1;
    return 0;
}
/* pal(), palt() and palset() existed in the old 16-colour model. They are gone, and say so, so that code written for other
 * consoles fails with a useful message instead of "attempt to call a nil value". */
static int f_removed(lua_State *L)
{
    return luaL_error(L, "%s() does not exist on Moonboy: the console has %d fixed palettes and games cannot define "
                         "colours. Use palette(n) to choose one, and see docs/API.md",
                      lua_tostring(L, lua_upvalueindex(1)), MB_NUM_PALETTES);
}
/* tone(), note() and duty() belonged to a chip-style synthesizer that Moonboy does not have: all sound comes from the built-in
 * instruments. Same idea: a useful message instead of "attempt to call a nil value". */
static int f_removed_sound(lua_State *L)
{
    return luaL_error(L, "%s() does not exist on Moonboy: every sound is an instrument of the console's bank. Use inote(instrument, midi_note, frames [, volume]) or sfx(n); the instruments are listed in docs/INSTRUMENTS.md", lua_tostring(L, lua_upvalueindex(1)));
}

/* ---------- input ---------- */
static int f_btn(lua_State *L)
{
    mb_t *mb = getmb(L);
    if (lua_isnoneornil(L, 1)) { lua_pushinteger(L, (lua_Integer)mb->btn); return 1; }
    int b = ai(L, 1);
    lua_pushboolean(L, b >= 0 && b < MB_BTN_COUNT && ((mb->btn >> b) & 1));
    return 1;
}
static int f_btnp(lua_State *L)
{
    mb_t *mb = getmb(L);
    if (lua_isnoneornil(L, 1)) { lua_pushinteger(L, (lua_Integer)mb->btn_pressed); return 1; }
    int b = ai(L, 1);
    lua_pushboolean(L, b >= 0 && b < MB_BTN_COUNT && ((mb->btn_pressed >> b) & 1));
    return 1;
}

/* touch() -> x, y while a finger is down, else nil.  touchp() -> x, y only in the frame the touch began.
 * touchr() -> x, y (last position) only in the frame the finger was lifted. */
static int push_touch(lua_State *L, bool on)
{
    mb_t *mb = getmb(L);
    if (!on) { lua_pushnil(L); return 1; }
    lua_pushinteger(L, mb->t_x); lua_pushinteger(L, mb->t_y);
    return 2;
}
static int f_touch(lua_State *L)  { return push_touch(L, getmb(L)->t_down); }
static int f_touchp(lua_State *L) { return push_touch(L, getmb(L)->t_pressed); }
static int f_touchr(lua_State *L) { return push_touch(L, getmb(L)->t_released); }

/* ---------- sound ---------- */
/* inote(instrument, midi_note, frames [, volume]): play a note of an instrument of the console's built-in bank (docs/INSTRUMENTS.md).
 * midi_note 0..127 (60 = middle C), frames = how many game frames the key is held (the instrument's release follows), volume 0..15 (default 15). */
static int f_inote(lua_State *L)
{
    mb_t *mb = getmb(L);
    int inst = ai(L, 1), midi = ai(L, 2), frames = ai(L, 3), vol = oi(L, 4, 15);
    const mb_soundbank_t *bk = mb_soundbank_get();
    if (inst < 0 || inst >= bk->n_instruments || !bk->inst[inst].n_zones)
        return luaL_error(L, "inote: there is no instrument %d (the list is in docs/INSTRUMENTS.md; use instrument_name(n) to ask)", inst);
    if (midi < 0 || midi > 127) return luaL_error(L, "inote: the note must be a MIDI number 0..127 (60 = middle C), found %d", midi);
    alock(mb); mb_audio_inote(mb, inst, midi, frames, vol); aunlock(mb);
    return 0;
}
/* instrument_name(n) -> the name of instrument n of the bank, or nil if there is none */
static int f_instrument_name(lua_State *L)
{
    int n = ai(L, 1);
    const mb_soundbank_t *bk = mb_soundbank_get();
    if (n < 0 || n >= bk->n_instruments || !bk->inst[n].n_zones) lua_pushnil(L); else lua_pushstring(L, bk->inst[n].name);
    return 1;
}
/* instrument_keys(n) -> lowest key, highest key, plays_to_its_end  (the keys the instrument has sound for; nil if there is no such instrument) */
static int f_instrument_keys(lua_State *L)
{
    int n = ai(L, 1);
    const mb_soundbank_t *bk = mb_soundbank_get();
    if (n < 0 || n >= bk->n_instruments || !bk->inst[n].n_zones || (int)bk->inst[n].first_zone + bk->inst[n].n_zones > bk->n_zones) { lua_pushnil(L); return 1; }
    const mb_inst_t *in = &bk->inst[n];
    int lo = 127, hi = 0;
    for (int z = 0; z < in->n_zones; z++) { const mb_zone_t *zn = &bk->zone[in->first_zone + z]; if (zn->lo < lo) lo = zn->lo; if (zn->hi > hi) hi = zn->hi; }
    lua_pushinteger(L, lo); lua_pushinteger(L, hi); lua_pushboolean(L, (in->flags & MB_INST_ONESHOT) != 0);
    return 3;
}
static int f_silence(lua_State *L)
{
    mb_t *mb = getmb(L);
    alock(mb); mb_audio_silence(mb, lua_isnoneornil(L, 1) ? -1 : ai(L, 1)); aunlock(mb);
    return 0;
}
/* sfx(n [, lane [, start_step]]): play sound effect n (0..63). lane -1 or none = pick the least busy lane.
 * sfx(-1 [, lane]): stop the sfx on that lane, or on all lanes. */
static int f_sfx(lua_State *L)
{
    mb_t *mb = getmb(L);
    int n = ai(L, 1), ch = oi(L, 2, -1), start = oi(L, 3, 0);
    alock(mb);
    if (n < 0) mb_sfx_stop(mb, lua_isnoneornil(L, 2) ? -1 : ch); else mb_sfx_play(mb, n, ch, start);
    aunlock(mb);
    return 0;
}
/* music(n [, fade_ms [, lane_mask]]): start music at pattern n. music(-1 [, fade_ms]) stops it. */
static int f_music(lua_State *L)
{
    mb_t *mb = getmb(L);
    int n = ai(L, 1), fade = oi(L, 2, 0), mask = oi(L, 3, 15);
    alock(mb);
    if (n < 0) mb_music_stop(mb, fade); else mb_music_play(mb, n, fade, mask);
    aunlock(mb);
    return 0;
}
/* music_playing() -> pattern number or nil;  sfx_playing(lane) -> sfx number or nil */
static int f_music_playing(lua_State *L)
{
    mb_t *mb = getmb(L);
    alock(mb); int p = mb->mus_pat; aunlock(mb);
    if (p < 0) lua_pushnil(L); else lua_pushinteger(L, p);
    return 1;
}
static int f_sfx_playing(lua_State *L)
{
    mb_t *mb = getmb(L);
    int ch = ai(L, 1);
    if (ch < 0 || ch >= MB_AUDIO_CHANNELS) return luaL_error(L, "sfx_playing: the lane must be 0..%d", MB_AUDIO_CHANNELS - 1);
    alock(mb); int id = mb->sfxv[ch].id; aunlock(mb);
    if (id < 0) lua_pushnil(L); else lua_pushinteger(L, id);
    return 1;
}

/* ---------- LEDs ---------- */
static int clamp255(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }
static int f_led(lua_State *L)
{
    mb_t *mb = getmb(L);
    int i = ai(L, 1);
    if (i < 0 || i >= MB_NUM_LEDS) return luaL_error(L, "led index must be 0..%d", MB_NUM_LEDS - 1);
    mb->led[i][0] = (uint8_t)clamp255(ai(L, 2)); mb->led[i][1] = (uint8_t)clamp255(ai(L, 3)); mb->led[i][2] = (uint8_t)clamp255(ai(L, 4));
    mb->led_dirty = true;
    return 0;
}
static int f_ledall(lua_State *L)
{
    mb_t *mb = getmb(L);
    uint8_t r = (uint8_t)clamp255(ai(L, 1)), g = (uint8_t)clamp255(ai(L, 2)), b = (uint8_t)clamp255(ai(L, 3));
    for (int i = 0; i < MB_NUM_LEDS; i++) { mb->led[i][0] = r; mb->led[i][1] = g; mb->led[i][2] = b; }
    mb->led_dirty = true;
    return 0;
}

/* Lua keeps a line number and a name for every instruction and local it loads, which is what puts
 * "main.lua:214" in an error message. On a desktop that is free; on the console it was 40 KB of a
 * 192 KB heap, charged to the game before the game had done anything. So each chunk is loaded, dumped
 * back out without that information, and the stripped copy is the one that runs. Dumping is done here
 * rather than in the editor because the format is native to the machine - bytecode built on a PC will
 * not load on an ESP32 - and the line numbers survive load, so a chunk that will not even compile
 * still reports where.
 *
 * mb_lua_keep_lines turns it off, for an author who needs the line number more than the memory. */
typedef struct { unsigned char *p; size_t n, cap; int bad; } dumpbuf_t;

static int dump_writer(lua_State *L, const void *b, size_t sz, void *ud)
{
    dumpbuf_t *d = (dumpbuf_t *)ud;
    (void)L;
    if (d->bad) return 1;
    if (d->n + sz > d->cap) {
        size_t want = (d->n + sz) * 2;
        unsigned char *q = (unsigned char *)realloc(d->p, want);
        if (!q) { d->bad = 1; return 1; }
        d->p = q; d->cap = want;
    }
    memcpy(d->p + d->n, b, sz);
    d->n += sz;
    return 0;
}

static int g_keep_lines = 0;
void mb_lua_keep_lines(int on) { g_keep_lines = on; }

/* Takes the function on top of the stack and leaves a stripped copy in its place. The original is
 * thrown away BEFORE the stripped one is loaded, so the two are never alive together: holding both
 * put the high-water mark 50 KB over where it needed to be, and the high-water mark is what an
 * allocation fails against. If the stripped copy will not load, the source is still in the cart, so
 * nothing is lost but the memory. */
static int strip_chunk(lua_State *L, const char *chunkname, const unsigned char *src, size_t srclen)
{
    if (g_keep_lines) return 1;
    dumpbuf_t d = { NULL, 0, 0, 0 };
    if (lua_dump(L, dump_writer, &d, 1) != 0 || d.bad || d.n == 0) { free(d.p); return 1; }
    lua_pop(L, 1);
    lua_gc(L, LUA_GCCOLLECT, 0);
    int ok = luaL_loadbufferx(L, (const char *)d.p, d.n, chunkname, "b") == LUA_OK;
    free(d.p);
    if (!ok) {
        lua_pop(L, 1);
        ok = luaL_loadbufferx(L, (const char *)src, srclen, chunkname, "t") == LUA_OK;
        if (!ok) return 0;
    }
    lua_gc(L, LUA_GCSETPAUSE, MB_LUA_GC_PAUSE);  /* a full collect resets the pause; put ours back */
    return 1;
}

/* ---------- save data / system ---------- */
static int f_savedata(lua_State *L)
{
    mb_t *mb = getmb(L);
    size_t n; const char *s = luaL_checklstring(L, 1, &n);
    if (n > MB_SAVE_MAX_BYTES) return luaL_error(L, "savedata: %d bytes is over the %d byte limit", (int)n, MB_SAVE_MAX_BYTES);
    int ok = mb->host.save_write && mb->host.save_write(mb->host.user, mb->save_id, (const uint8_t *)s, (int)n) == 0;
    lua_pushboolean(L, ok);
    return 1;
}
static int f_loaddata(lua_State *L)
{
    mb_t *mb = getmb(L);
    if (!mb->host.save_read) { lua_pushnil(L); return 1; }
    static uint8_t buf[MB_SAVE_MAX_BYTES];
    int n = mb->host.save_read(mb->host.user, mb->save_id, buf, (int)sizeof buf);
    if (n < 0) lua_pushnil(L); else lua_pushlstring(L, (const char *)buf, (size_t)n);
    return 1;
}
static int f_time(lua_State *L)   { mb_t *mb = getmb(L); lua_pushnumber(L, (lua_Number)mb->frame / (lua_Number)mb->fps); return 1; }
static int f_frames(lua_State *L) { lua_pushinteger(L, (lua_Integer)getmb(L)->frame); return 1; }
static int f_setfps(lua_State *L)
{
    int n = ai(L, 1);
    if (n != 30 && n != 60) return luaL_error(L, "setfps: only 30 or 60 is supported");
    getmb(L)->fps = n;
    return 0;
}
static uint32_t rng_next(mb_t *mb)
{
    uint32_t x = mb->rng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; mb->rng = x; return x;
}
static int f_rnd(lua_State *L)
{
    mb_t *mb = getmb(L);
    lua_Number n = lua_isnoneornil(L, 1) ? 1 : luaL_checknumber(L, 1);
    lua_pushnumber(L, (lua_Number)(rng_next(mb) >> 8) * (lua_Number)(1.0 / 16777216.0) * n);
    return 1;
}
static int f_irnd(lua_State *L)
{
    mb_t *mb = getmb(L);
    int n = ai(L, 1);
    if (n < 1) return luaL_error(L, "irnd: argument must be >= 1");
    lua_pushinteger(L, (lua_Integer)(rng_next(mb) % (uint32_t)n));
    return 1;
}
static int f_srand(lua_State *L)
{
    mb_t *mb = getmb(L);
    uint32_t seed;
    if (lua_isnoneornil(L, 1)) seed = (mb->host.millis ? mb->host.millis(mb->host.user) : 0) * 2654435761u ^ mb->frame;
    else seed = (uint32_t)ai(L, 1);
    mb->rng = seed ? seed : 1;
    return 0;
}
static int f_mem(lua_State *L) { lua_pushnumber(L, (lua_Number)getmb(L)->mem_used / 1024); return 1; }

/* hwinfo() -> a table of read-only facts about the machine this cart is running on.
 *
 * Always there, because the console itself knows them:
 *     cart_bytes  the size of this cart, in bytes
 *     lua_used    Lua heap in use, bytes          lua_limit  the heap this cart is allowed
 *     screen_w    screen_h    fps
 *     hardware    true only on a real board
 *     battery_mv  battery voltage, millivolts; 0 = absent or unknown (always present, also on a
 *                 desktop host that has a battery flag)
 *
 * Only when hardware is true, from the firmware:
 *     sram_free   free internal SRAM, bytes
 *     sram_flat   internal SRAM a game is left with
 *     psram_total psram_free                                  touch    "CST328" / "CST3530" / ""
 *     board       the chip, e.g. "esp32s3"
 *
 * A cart must check `hardware` before reading the second group; on a desktop those keys are absent
 * and reading one gives nil, not a wrong number. This is a report and not a handle: the table is
 * built fresh every call and the console never reads it back, so writing to it changes nothing. */
static int f_hwinfo(lua_State *L)
{
    mb_t *mb = getmb(L);
    lua_createtable(L, 0, 16);
#define HW_INT(k, v) do { lua_pushinteger(L, (lua_Integer)(v)); lua_setfield(L, -2, (k)); } while (0)
    HW_INT("cart_bytes", mb->cart_len);
    HW_INT("lua_used",   mb->mem_used);
    HW_INT("lua_limit",  mb->mem_limit);
    HW_INT("screen_w",   mb->sw);
    HW_INT("screen_h",   mb->sh);
    HW_INT("fps",        mb_fps(mb));

    mb_hwinfo_t hw;
    memset(&hw, 0, sizeof hw);
    int have = mb->host.hwinfo ? mb->host.hwinfo(mb->host.user, &hw) : 0;
    lua_pushboolean(L, have != 0); lua_setfield(L, -2, "hardware");
    HW_INT("battery_mv", hw.battery_mv);   /* always present; 0 = absent or unknown */
    if (have) {
        /* Terminate defensively: a host that filled these with strncpy may have left them unterminated,
           and this string goes straight into Lua. */
        hw.touch[sizeof hw.touch - 1] = 0;
        hw.board[sizeof hw.board - 1] = 0;
        HW_INT("sram_free",   hw.sram_free);
        HW_INT("sram_flat",   hw.sram_flat);
        HW_INT("psram_total", hw.psram_total);
        HW_INT("psram_free",  hw.psram_free);
        lua_pushstring(L, hw.touch); lua_setfield(L, -2, "touch");
        lua_pushstring(L, hw.board); lua_setfield(L, -2, "board");
    }
#undef HW_INT
    return 1;
}
static int f_print(lua_State *L)
{
    mb_t *mb = getmb(L);
    char buf[256]; size_t pos = 0;
    int n = lua_gettop(L);
    for (int i = 1; i <= n; i++) {
        size_t l; const char *s = luaL_tolstring(L, i, &l);
        if (i > 1 && pos < sizeof buf - 1) buf[pos++] = '\t';
        size_t room = sizeof buf - 1 - pos; if (l > room) l = room;
        memcpy(buf + pos, s, l); pos += l;
        lua_pop(L, 1);
    }
    buf[pos] = 0;
    if (mb->host.log) mb->host.log(mb->host.user, buf);
    return 0;
}

/* include("name"): load another Lua file from the cart once; returns what it returned. */
static int f_include(lua_State *L)
{
    mb_t *mb = getmb(L);
    const char *name = luaL_checkstring(L, 1);
    /* include(name) remembers what the file returned, which is what you want for a file read once.
       include(name, false) does not, so a cart can load one map at a time and let the last one go.
       Holding every map at once is what fills the heap: a 32 x 32 map is about 12 KB of ground,
       and a cart with eight of them had no room left for the game. */
    int keep = lua_isnoneornil(L, 2) ? 1 : lua_toboolean(L, 2);
    char fname[40];
    size_t nl = strlen(name);
    if (nl > 31 || strchr(name, '/') || strchr(name, '\\')) return luaL_error(L, "include: bad file name '%s'", name);
    if (nl > 4 && strcmp(name + nl - 4, ".lua") == 0) snprintf(fname, sizeof fname, "%s", name);
    else snprintf(fname, sizeof fname, "%s.lua", name);
    lua_getfield(L, LUA_REGISTRYINDEX, "mb_included");
    if (keep) {
        lua_getfield(L, -1, fname);
        if (!lua_isnil(L, -1)) return 1;                   /* read once already */
        lua_pop(L, 1);
    }
    const mb_file_t *f = mb_cart_find(mb, fname);
    if (!f) return luaL_error(L, "include: no file '%s' in the cart", fname);
    char chunk[48]; snprintf(chunk, sizeof chunk, "=%s", fname);
    if (luaL_loadbufferx(L, (const char *)f->data, f->len, chunk, "t") != LUA_OK) return lua_error(L);
    /* An included file is run once and its chunk is rubbish straight afterwards, so stripping it buys
       no lasting memory and doubles the high-water mark while both copies are alive - which is exactly
       the moment a big data file is at its largest. It is left alone, and collected the instant it has
       run: a 20 KB data file's chunk is 20-odd KB of constants that nothing will ever look at again,
       and leaving it for the collector to notice later is how the high-water mark gets near the roof. */
    lua_call(L, 0, 1);
    if (lua_isnil(L, -1)) { lua_pop(L, 1); lua_pushboolean(L, 1); }
    if (keep) {
        lua_pushvalue(L, -1);
        lua_setfield(L, -3, fname);                          /* mb_included[fname] = result */
    }
    return 1;
}


/* ---------- sys: only in the system cart (home screen) ---------- */
static mb_t *sysmb(lua_State *L) { mb_t *mb = getmb(L); return mb->is_system ? mb : NULL; }
static const char *const k_set_names[] = {"volume", "brightness", "leds", "sd", "theme", "font", NULL};

static int s_count(lua_State *L)
{
    mb_t *mb = sysmb(L);
    lua_pushinteger(L, mb && mb->sys.cart_count ? mb->sys.cart_count(mb->sys.user) : 0);
    return 1;
}
static int s_info(lua_State *L)        /* sys.info(i) -> { title, author, version, description, id, has_icon, has_cover } or nil */
{
    mb_t *mb = sysmb(L); int i = ai(L, 1) - 1;                      /* Lua counts from 1 */
    mb_meta_t *m = mb && mb->sys.cart_info ? calloc(1, sizeof *m) : NULL;
    if (!m || mb->sys.cart_info(mb->sys.user, i, m) != 0) { free(m); lua_pushnil(L); return 1; }
    lua_createtable(L, 0, 7);
    lua_pushstring(L, m->title); lua_setfield(L, -2, "title");
    lua_pushstring(L, m->author); lua_setfield(L, -2, "author");
    lua_pushstring(L, m->version); lua_setfield(L, -2, "version");
    lua_pushstring(L, m->description); lua_setfield(L, -2, "description");
    lua_pushstring(L, m->id); lua_setfield(L, -2, "id");
    lua_pushboolean(L, m->has_icon); lua_setfield(L, -2, "has_icon");
    lua_pushboolean(L, m->has_cover); lua_setfield(L, -2, "has_cover");
    lua_pushinteger(L, m->icon_pal); lua_setfield(L, -2, "palette");
    free(m);
    return 1;
}
static int s_icon(lua_State *L)        /* sys.icon(i, x, y [, scale]): draw cart i's 24x24 icon in the palette its meta.txt names */
{
    mb_t *mb = sysmb(L); int i = ai(L, 1) - 1, x = ai(L, 2), y = ai(L, 3), sc = oi(L, 4, 1);
    if (sc < 1) sc = 1;
    if (sc > 4) sc = 4;
    mb_meta_t *m = mb && mb->sys.cart_info ? calloc(1, sizeof *m) : NULL;
    if (!m) return 0;
    if (mb->sys.cart_info(mb->sys.user, i, m) == 0 && m->has_icon) {
        int base = m->icon_pal * MB_PAL_COLORS - 1;                  /* colour id = base + shade */
        for (int py = 0; py < MB_ICON_H; py++) for (int px = 0; px < MB_ICON_W; px++) {
            int idx = py * MB_ICON_W + px, c = (idx & 1) ? (m->icon[idx >> 1] & 15) : (m->icon[idx >> 1] >> 4);
            if (c == 0) continue;                                    /* 0 = see-through */
            if (sc == 1) mb_pset(mb, x + px, y + py, base + c);
            else mb_rectfill(mb, x + px * sc, y + py * sc, x + px * sc + sc - 1, y + py * sc + sc - 1, base + c);
        }
    }
    free(m);
    return 0;
}
static int s_cover(lua_State *L)       /* sys.cover(i, x, y): draw cart i's 64x96 cover in the palette its meta.txt names */
{
    mb_t *mb = sysmb(L); int i = ai(L, 1) - 1, x = ai(L, 2), y = ai(L, 3);
    mb_meta_t *m = mb && mb->sys.cart_info ? calloc(1, sizeof *m) : NULL;
    if (!m) return 0;
    if (mb->sys.cart_info(mb->sys.user, i, m) == 0 && m->has_cover) {
        int base = m->icon_pal * MB_PAL_COLORS - 1;
        for (int py = 0; py < MB_COVER_H; py++) for (int px = 0; px < MB_COVER_W; px++) {
            int idx = py * MB_COVER_W + px, c = (idx & 1) ? (m->cover[idx >> 1] & 15) : (m->cover[idx >> 1] >> 4);
            if (c == 0) continue;
            mb_pset(mb, x + px, y + py, base + c);
        }
    }
    free(m);
    return 0;
}
static int s_launch(lua_State *L)      /* sys.launch(i): returns true if the host accepted the request */
{
    mb_t *mb = sysmb(L); int i = ai(L, 1) - 1;
    lua_pushboolean(L, mb && mb->sys.launch && mb->sys.launch(mb->sys.user, i) == 0);
    return 1;
}
static int s_get(lua_State *L)
{
    mb_t *mb = sysmb(L); int k = luaL_checkoption(L, 1, NULL, k_set_names);
    lua_pushinteger(L, mb && mb->sys.get ? mb->sys.get(mb->sys.user, k) : 0);
    return 1;
}
static int s_set(lua_State *L)
{
    mb_t *mb = sysmb(L); int k = luaL_checkoption(L, 1, NULL, k_set_names), v = ai(L, 2);
    if (k == MB_SET_SD_PRESENT) return luaL_error(L, "sys.set: 'sd' is read only");
    if (k == MB_SET_LEDS) v = v ? 1 : 0;
    else if (k == MB_SET_THEME) v = v < 0 ? 0 : (v >= MB_NUM_PALETTES ? MB_NUM_PALETTES - 1 : v);
    else if (k == MB_SET_FONT) v = v < 0 ? 0 : (v >= MB_NUM_FONTS ? MB_NUM_FONTS - 1 : v);
    else v = v < 0 ? 0 : (v > 100 ? 100 : v);
    if (mb && mb->sys.set) mb->sys.set(mb->sys.user, k, v);
    return 0;
}
static int s_battery(lua_State *L)     /* sys.battery() -> millivolts (0 = unknown), percent (0..100, nil when unknown) */
{
    mb_t *mb = sysmb(L);
    int mv = mb && mb->sys.battery_mv ? mb->sys.battery_mv(mb->sys.user) : 0;
    lua_pushinteger(L, mv);
    if (mv <= 0) { lua_pushnil(L); return 2; }
    int pct = (mv - 3300) * 100 / (4150 - 3300);                    /* PROPOSED straight-line estimate for a single Li-ion cell */
    lua_pushinteger(L, pct < 0 ? 0 : (pct > 100 ? 100 : pct));
    return 2;
}
static int s_version(lua_State *L) { lua_pushstring(L, MB_VERSION_STR); return 1; }
static int s_palname(lua_State *L)     /* sys.palette_name(p) -> name, author of console palette p (0..MB_NUM_PALETTES-1); empty strings outside */
{
    int p = ai(L, 1);
    lua_pushstring(L, mb_palette_name(p)); lua_pushstring(L, mb_palette_author(p));
    return 2;
}
/* sys.tint(shade, r, g, b) sets one colour of the live palette (MB_LIVE_PALETTE), which the system cart may
 * draw with. This is how the splash fades the logo through colours the library does not hold. */
static int s_tint(lua_State *L)
{
    mb_t *mb = sysmb(L); if (!mb) return 0;
    mb_live_set(mb, ai(L, 1), ai(L, 2), ai(L, 3), ai(L, 4));
    return 0;
}

static const luaL_Reg sys_api[] = {
    {"count", s_count}, {"info", s_info}, {"icon", s_icon}, {"cover", s_cover}, {"launch", s_launch},
    {"get", s_get}, {"set", s_set}, {"battery", s_battery}, {"version", s_version}, {"palette_name", s_palname}, {"tint", s_tint}, {NULL, NULL}
};

static const luaL_Reg api[] = {
    {"cls", f_cls}, {"color", f_color}, {"pset", f_pset}, {"pget", f_pget}, {"ppal", f_ppal}, {"line", f_line}, {"rect", f_rect},
    {"rectfill", f_rectfill}, {"circ", f_circ}, {"circfill", f_circfill}, {"text", f_text}, {"textw", f_textw}, {"font", f_font}, {"font_name", f_font_name}, {"fontline", f_fontline},
    {"spr", f_spr}, {"sprrow", f_sprrow}, {"map", f_map}, {"mget", f_mget}, {"mpal", f_mpal}, {"mset", f_mset}, {"sget", f_sget}, {"sset", f_sset},
    {"fget", f_fget}, {"fset", f_fset}, {"camera", f_camera}, {"clip", f_clip}, {"palette", f_palette},
    {"btn", f_btn}, {"btnp", f_btnp}, {"touch", f_touch}, {"touchp", f_touchp}, {"touchr", f_touchr}, {"silence", f_silence}, {"inote", f_inote}, {"instrument_name", f_instrument_name}, {"instrument_keys", f_instrument_keys}, {"sfx", f_sfx}, {"music", f_music}, {"music_playing", f_music_playing}, {"sfx_playing", f_sfx_playing},
    {"led", f_led}, {"ledall", f_ledall}, {"savedata", f_savedata}, {"loaddata", f_loaddata},
    {"time", f_time}, {"frames", f_frames}, {"setfps", f_setfps}, {"rnd", f_rnd}, {"irnd", f_irnd}, {"srand", f_srand},
    {"mem", f_mem}, {"hwinfo", f_hwinfo}, {"print", f_print}, {"include", f_include},
    {NULL, NULL}
};

static const struct { const char *name; int v; } consts[] = {
    {"LEFT", MB_LEFT}, {"RIGHT", MB_RIGHT}, {"UP", MB_UP}, {"DOWN", MB_DOWN},
    {"A", MB_A}, {"B", MB_B}, {"X", MB_X}, {"Y", MB_Y}, {"START", MB_START},
    {"PALETTES", MB_NUM_PALETTES}, {"LIVE_PALETTE", MB_LIVE_PALETTE}, {"FONTS", MB_NUM_FONTS},
    /* So a cart can work out a tile number from where the art sits in the sheet - tile = row *
       SHEET_COLS + column - instead of writing the number down. Carts that wrote it down all broke
       on the day the sheet went from 16 columns to 64. */
    {"SHEET_COLS", MB_SHEET_COLS}, {"SPRITES", MB_NUM_SPRITES},
    {"MAP_W", MB_MAP_W}, {"MAP_H", MB_MAP_H},
    {NULL, 0}
};

/* ---------- state setup (runs in protected mode) ---------- */
static int open_all(lua_State *L)
{
    luaL_requiref(L, LUA_GNAME, luaopen_base, 1);          lua_pop(L, 1);
    luaL_requiref(L, LUA_COLIBNAME, luaopen_coroutine, 1); lua_pop(L, 1);
    luaL_requiref(L, LUA_TABLIBNAME, luaopen_table, 1);    lua_pop(L, 1);
    luaL_requiref(L, LUA_STRLIBNAME, luaopen_string, 1);   lua_pop(L, 1);
    luaL_requiref(L, LUA_MATHLIBNAME, luaopen_math, 1);    lua_pop(L, 1);

    /* sandbox: no code loading from strings/files (blocks bytecode attacks), no dumps, no non-deterministic RNG */
    static const char *base_remove[] = {"dofile", "loadfile", "load", "loadstring", NULL};
    for (int i = 0; base_remove[i]; i++) { lua_pushnil(L); lua_setglobal(L, base_remove[i]); }
    lua_getglobal(L, "string"); lua_pushnil(L); lua_setfield(L, -2, "dump"); lua_pop(L, 1);
    lua_getglobal(L, "math");
    lua_pushnil(L); lua_setfield(L, -2, "random");
    lua_pushnil(L); lua_setfield(L, -2, "randomseed");
    lua_pop(L, 1);

    lua_pushglobaltable(L);
    luaL_setfuncs(L, api, 0);
    for (int i = 0; consts[i].name; i++) { lua_pushinteger(L, consts[i].v); lua_setfield(L, -2, consts[i].name); }
    /* These two are the cart's own, not the build's: a cart that asked for 160 x 120 must see 160 x 120
     * or it cannot find its own edges. */
    lua_pushinteger(L, getmb(L)->sw); lua_setfield(L, -2, "SCREEN_W");
    lua_pushinteger(L, getmb(L)->sh); lua_setfield(L, -2, "SCREEN_H");
    static const char *const gone[] = {"pal", "palt", "palset", NULL};
    for (int i = 0; gone[i]; i++) { lua_pushstring(L, gone[i]); lua_pushcclosure(L, f_removed, 1); lua_setfield(L, -2, gone[i]); }
    static const char *const gone_sound[] = {"tone", "note", "duty", NULL};
    for (int i = 0; gone_sound[i]; i++) { lua_pushstring(L, gone_sound[i]); lua_pushcclosure(L, f_removed_sound, 1); lua_setfield(L, -2, gone_sound[i]); }
    lua_pop(L, 1);

    if (getmb(L)->is_system) { luaL_newlib(L, sys_api); lua_setglobal(L, "sys"); }

    lua_newtable(L); lua_setfield(L, LUA_REGISTRYINDEX, "mb_included");
    return 0;
}

static void hook(lua_State *L, lua_Debug *ar)
{
    (void)ar;
    mb_t *mb = getmb(L);
    mb->instr_left -= HOOK_EVERY;
    if (mb->instr_left <= 0) {
        mb->instr_left = 1 << 30;                          /* let the error handler run */
        luaL_error(L, "script ran too long (infinite loop?)");
    }
}

static int msgh(lua_State *L)
{
    mb_t *mb = getmb(L);
    mb->instr_left = 1 << 30;
    const char *m = lua_tostring(L, 1);
    if (!m) m = "(error object is not a string)";
    luaL_traceback(L, L, m, 1);
    return 1;
}

static void record_error(mb_t *mb, const char *text)
{
    size_t j = 0;
    for (size_t i = 0; text[i] && j < sizeof mb->err - 1; i++) {
        char c = text[i];
        if (c == '\t') c = ' ';
        if (c == '\n' && j && mb->err[j - 1] == '\n') continue;
        mb->err[j++] = c;
    }
    mb->err[j] = 0;
    if (mb->lua_stripped && j + 40 < (int)sizeof mb->err)
        snprintf(mb->err + j, sizeof mb->err - (size_t)j,
                 "  (no line numbers: this cart is too big to keep them)");
    if (mb->host.log) mb->host.log(mb->host.user, mb->err);
}

int mb_lua_start(mb_t *mb, char *err, size_t errsz)
{
    mb->mem_used = 0; mb->mem_peak = 0;
    /* mem_limit is set when the cart is loaded - two 320 x 240 framebuffers cost it 64 KB - so only
     * fall back to the full heap when nothing has chosen. */
    if (!mb->mem_limit) mb->mem_limit = MB_LUA_MEM_LIMIT;
    mb->L = lua_newstate(l_alloc, mb);
    if (!mb->L) { snprintf(err, errsz, "could not create Lua state (out of memory)"); return -1; }
    /* Lua waits until the heap is twice what it was after the last collect before collecting again.
     * On a desktop that is a fine trade; on a 192 KB ceiling with 100 KB live it means the next
     * collection is due at 200 KB, which never arrives - so rubbish piles up to the roof and the first
     * thing to notice is an allocation that fails. Collecting at a fifth over live keeps a real game's
     * headroom real. */
    lua_gc(mb->L, LUA_GCSETPAUSE, MB_LUA_GC_PAUSE);
    *(mb_t **)lua_getextraspace(mb->L) = mb;
    lua_atpanic(mb->L, l_panic);
    lua_pushcfunction(mb->L, open_all);
    if (lua_pcall(mb->L, 0, 0, 0) != LUA_OK) {
        snprintf(err, errsz, "could not set up Lua: %s", lua_tostring(mb->L, -1));
        lua_close(mb->L); mb->L = NULL; return -1;
    }
    lua_sethook(mb->L, hook, LUA_MASKCOUNT, HOOK_EVERY);
    return 0;
}

void mb_lua_stop(mb_t *mb)
{
    if (mb->L) { lua_close(mb->L); mb->L = NULL; }
    mb->mem_used = 0;
}

bool mb_lua_has(mb_t *mb, const char *fn)
{
    lua_getglobal(mb->L, fn);
    bool ok = lua_isfunction(mb->L, -1);
    lua_pop(mb->L, 1);
    return ok;
}

/* Runs main.lua when fn == NULL, otherwise calls the global function fn. */
static int run_protected(mb_t *mb, int nargs_on_stack_fn_loaded)
{
    (void)nargs_on_stack_fn_loaded;
    lua_State *L = mb->L;
    int base = lua_gettop(L) - 1;                          /* index of the function */
    lua_pushcfunction(L, msgh);
    lua_insert(L, base + 1);
    mb->instr_left = MB_LUA_INSTR_LIMIT;
    int rc = lua_pcall(L, 0, 0, base + 1);
    lua_remove(L, base + 1);
    if (rc != LUA_OK) {
        record_error(mb, lua_tostring(L, -1) ? lua_tostring(L, -1) : "unknown error");
        lua_pop(L, 1);
        return -1;
    }
    return 0;
}

int mb_lua_run_main(mb_t *mb)
{
    const mb_file_t *f = mb_cart_find(mb, "main.lua");
    if (luaL_loadbufferx(mb->L, (const char *)f->data, f->len, "=main.lua", "t") != LUA_OK) {
        record_error(mb, lua_tostring(mb->L, -1));
        lua_pop(mb->L, 1);
        return -1;
    }
    /* Line numbers are worth their memory right up to the point where there is none to spare. A cart
       whose code alone takes a quarter of the heap is in that position; a small one is not, and an
       error that says which line is most of what a beginner has to go on. */
    size_t code = mb->mem_used;
    if (code * 100 > mb->mem_limit * (size_t)MB_LUA_STRIP_ABOVE) {
        if (!strip_chunk(mb->L, "=main.lua", f->data, f->len)) {
            record_error(mb, "main.lua would not load");
            return -1;
        }
        mb->lua_stripped = 1;
    }
    return run_protected(mb, 0);
}

int mb_lua_call(mb_t *mb, const char *fn)
{
    lua_State *L = mb->L;
    lua_getglobal(L, fn);
    if (!lua_isfunction(L, -1)) { lua_pop(L, 1); return 1; }
    return run_protected(mb, 0);
}
