/* Turning a project into a cart you can play.
 *
 * The editor's job ends here: every tab becomes one of five files the console already understands, and
 * then mb_pack turns those into a .mbc. Nothing in this file is clever - the value is that it refuses
 * loudly rather than quietly producing a cart that will not run.
 *
 * Three budgets it checks, because all three are invisible until the hardware says no:
 *   - the console's map is 64 x 64 cells of 8 pixels, so a map is at most 512 x 512 pixels
 *   - a cart gets 4096 distinct 8 x 8 tiles, shared between scenery and actors
 *   - the sheet is 512 x 512 pixels, which is exactly those 4096 tiles
 */
#include "moonboy.h"
#include "gamedata.h"
#include "world.h"
#include "sheets.h"
#include "sound.h"
#include "mb_soundbank.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#ifdef _WIN32
#  include <windows.h>
#  include <direct.h>
#  define MKDIR(p) _mkdir(p)
#else
#  include <sys/stat.h>
#  define MKDIR(p) mkdir((p), 0777)
#endif

/* Taken from the console's own header rather than written down again. These four were separate
   numbers that happened to agree, until the day the console's sheet grew and Moon Studio's did not. */
#define CONSOLE_MAP   MB_MAP_W            /* cells, of 8 pixels */
#define CONSOLE_TILES MB_NUM_SPRITES
#define SHEET_SIDE    MB_SHEET_W
#define SHEET_COLS    MB_SHEET_COLS

extern const unsigned char moonstudio_engine2_lua[];
extern const unsigned int  moonstudio_engine2_lua_len;

typedef struct { unsigned char px[64]; int slot; } block_t;

/* About 280 KB at 4096 tiles. The one instance of this is static (see moonstudio_export), which keeps
   it out of a stack frame - it would not survive one on Windows, where the main thread gets 1 MB
   rather than the 8 MB Linux hands out. */
typedef struct {
    block_t blk[CONSOLE_TILES + 64];
    int n;
    char msg[1024];
    int  fail;
} pack_t;

static void sayf(pack_t *P, const char *fmt, ...)
{
    va_list a; va_start(a, fmt);
    size_t k = strlen(P->msg);
    vsnprintf(P->msg + k, sizeof P->msg - k, fmt, a);
    va_end(a);
}

/* One 8 x 8 block of shades out of a sheet, at a pixel offset. */
static void read_block(int sheet, int px, int py, unsigned char *out)
{
    memset(out, 0, 64);
    if (sheet < 0 || sheet >= NSHEET) return;
    sheet_t *s = &SHEET[sheet];
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            int sx = px + x, sy = py + y;
            out[y * 8 + x] = (sx < s->w && sy < s->h) ? s->shade[(size_t)sy * s->w + sx] : 0;
        }
}

/* Give a block a console tile number, reusing one if the same eight-by-eight has been seen before.
 * This is why flat colour is nearly free and fine noise is expensive. */
static int intern(pack_t *P, const unsigned char *px)
{
    int blank = 1;
    for (int i = 0; i < 64; i++) if (px[i]) { blank = 0; break; }
    if (blank) return 0;                                   /* tile 0 is always the empty one */
    for (int i = 0; i < P->n; i++)
        if (!memcmp(P->blk[i].px, px, 64)) return P->blk[i].slot;
    if (P->n >= CONSOLE_TILES + 63) { P->fail = 1; return 0; }
    memcpy(P->blk[P->n].px, px, 64);
    P->blk[P->n].slot = P->n + 1;                          /* 1.. ; 0 is empty */
    return P->blk[P->n++].slot;
}


/* ------------------------------------------------------------------ writing a PNG
 *
 * Moon Studio used stb_image_write for this. That encoder crashes on Windows in this project - it is
 * why art_write_copy keeps a byte copy of the author's original file rather than re-encoding it -
 * and the sheet is the one picture we have no original of, because we build it.
 *
 * So: a PNG writer of our own, about seventy lines, with no compression at all. Deflate's "stored"
 * block type is a length and the bytes, which is legal zlib that every decoder reads. The sheet
 * comes out around a megabyte instead of a few kilobytes, and that costs nothing worth having:
 * sheet.png is an intermediate that the packer turns into sheet.bin, and never reaches a cart.
 * What it buys is an encoder whose every branch is visible on this page. */
static void png_be32(FILE *f, unsigned long v)
{
    fputc((int)(v >> 24) & 255, f); fputc((int)(v >> 16) & 255, f);
    fputc((int)(v >> 8) & 255, f);  fputc((int)v & 255, f);
}

static unsigned long png_crc_tab[256];
static int png_crc_ready;

static unsigned long png_crc(unsigned long c, const unsigned char *b, size_t n)
{
    if (!png_crc_ready) {
        for (unsigned long i = 0; i < 256; i++) {
            unsigned long v = i;
            for (int k = 0; k < 8; k++) v = (v & 1) ? 0xedb88320UL ^ (v >> 1) : (v >> 1);
            png_crc_tab[i] = v;
        }
        png_crc_ready = 1;
    }
    for (size_t i = 0; i < n; i++) c = png_crc_tab[(c ^ b[i]) & 255] ^ (c >> 8);
    return c;
}

static void png_chunk(FILE *f, const char *type, const unsigned char *data, size_t n)
{
    png_be32(f, (unsigned long)n);
    unsigned long c = png_crc(0xffffffffUL, (const unsigned char *)type, 4);
    fwrite(type, 1, 4, f);
    if (n) { c = png_crc(c, data, n); fwrite(data, 1, n, f); }
    png_be32(f, c ^ 0xffffffffUL);
}

/* w x h RGBA, top row first. Returns 1 on success. */
int png_write_rgba(const char *path, int w, int h, const unsigned char *rgba)
{
    if (w <= 0 || h <= 0) return 0;
    size_t rowbytes = (size_t)w * 4, rawlen = (size_t)h * (rowbytes + 1);
    unsigned char *raw = malloc(rawlen);
    if (!raw) return 0;
    for (int y = 0; y < h; y++) {                       /* filter 0 (none) on every row */
        raw[(size_t)y * (rowbytes + 1)] = 0;
        memcpy(raw + (size_t)y * (rowbytes + 1) + 1, rgba + (size_t)y * rowbytes, rowbytes);
    }
    /* adler32 of the raw stream, which zlib puts at the end */
    unsigned long a = 1, b = 0;
    for (size_t i = 0; i < rawlen; i++) { a = (a + raw[i]) % 65521; b = (b + a) % 65521; }

    size_t nblocks = (rawlen + 65534) / 65535;
    size_t zlen = 2 + nblocks * 5 + rawlen + 4;
    unsigned char *z = malloc(zlen);
    if (!z) { free(raw); return 0; }
    size_t o = 0;
    z[o++] = 0x78; z[o++] = 0x01;                       /* zlib header, no preset dictionary */
    for (size_t i = 0, left = rawlen; i < nblocks; i++) {
        size_t n = left > 65535 ? 65535 : left;
        z[o++] = (i + 1 == nblocks) ? 1 : 0;            /* BFINAL, BTYPE 00 = stored */
        z[o++] = (unsigned char)(n & 255);  z[o++] = (unsigned char)(n >> 8);
        z[o++] = (unsigned char)(~n & 255); z[o++] = (unsigned char)((~n >> 8) & 255);
        memcpy(z + o, raw + (rawlen - left), n);
        o += n; left -= n;
    }
    z[o++] = (unsigned char)(b >> 8); z[o++] = (unsigned char)b;
    z[o++] = (unsigned char)(a >> 8); z[o++] = (unsigned char)a;
    free(raw);

    FILE *f = fopen(path, "wb");
    if (!f) { free(z); return 0; }
    static const unsigned char SIG[8] = { 137, 'P', 'N', 'G', 13, 10, 26, 10 };
    fwrite(SIG, 1, 8, f);
    unsigned char ihdr[13];
    ihdr[0] = (unsigned char)(w >> 24); ihdr[1] = (unsigned char)(w >> 16);
    ihdr[2] = (unsigned char)(w >> 8);  ihdr[3] = (unsigned char)w;
    ihdr[4] = (unsigned char)(h >> 24); ihdr[5] = (unsigned char)(h >> 16);
    ihdr[6] = (unsigned char)(h >> 8);  ihdr[7] = (unsigned char)h;
    ihdr[8] = 8;        /* 8 bits a channel */
    ihdr[9] = 6;        /* truecolour with alpha */
    ihdr[10] = ihdr[11] = ihdr[12] = 0;
    png_chunk(f, "IHDR", ihdr, sizeof ihdr);
    png_chunk(f, "IDAT", z, o);
    png_chunk(f, "IEND", NULL, 0);
    int ok = (ferror(f) == 0);
    if (fclose(f) != 0) ok = 0;
    free(z);
    return ok;
}

/* ------------------------------------------------------------------ the sheet */

static int write_sheet_png(pack_t *P, const char *path)
{
    static const unsigned char GREY[6] = { 0, 0x00, 0x40, 0x80, 0xBF, 0xFF };
    unsigned char *rgba = calloc((size_t)SHEET_SIDE * SHEET_SIDE * 4, 1);
    if (!rgba) return 0;
    /* intern() deliberately keeps counting 63 tiles past the budget so the report can say how far
       over a project is rather than merely that it is over. Those extra tiles have no square on the
       sheet: slot 4096 lands one row below the bottom of a 512 x 512 image, and writing it would
       walk off the end of this buffer.
       Today that cannot happen - going over sets P->fail and moonstudio_export returns before it gets
       here, which the address sanitizer confirms - so this guard is belt and braces, not a fix for
       a live bug. It is here because the thing standing between an overrun and a corrupted heap is
       one early return in another function, and that is too thin a thread to leave untied. */
    const int fits = (SHEET_SIDE / 8) * (SHEET_SIDE / 8);
    for (int i = 0; i < P->n; i++) {
        int slot = P->blk[i].slot;
        if (slot < 0 || slot >= fits) continue;
        int bx = (slot % SHEET_COLS) * 8, by = (slot / SHEET_COLS) * 8;
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) {
                int sh = P->blk[i].px[y * 8 + x];
                unsigned char *q = rgba + (((size_t)(by + y) * SHEET_SIDE) + bx + x) * 4;
                if (!sh) { q[3] = 0; continue; }
                q[0] = q[1] = q[2] = GREY[sh]; q[3] = 255;
            }
    }
    int ok = png_write_rgba(path, SHEET_SIDE, SHEET_SIDE, rgba);
    free(rgba);
    return ok;
}

/* ------------------------------------------------------------------ data.lua */

static void lua_str_bytes(FILE *f, const unsigned char *b, int n)
{
    fputc('"', f);
    for (int i = 0; i < n; i++) fprintf(f, "\\%d", b[i]);
    fputc('"', f);
}

static int ts_of_tileset(void) { return world_has_sheet() ? SHEET[W.tileset].cell : 16; }

/* Layers lo..hi of one map, packed as five bytes a decoration: x, y, two bytes of tile, palette.
   Written as a Lua string so the console holds five bytes a decoration rather than four boxed
   numbers, which cost about sixty-four. */
static void write_deco(pack_t *P, FILE *f, const map_t *m, int lo, int hi, int ts, int sub)
{
    unsigned char *buf = NULL;
    size_t n = 0, cap = 0;
    for (int l = lo; l <= hi; l++)
        for (int y = 0; y < m->h; y++)
            for (int x = 0; x < m->w; x++) {
                unsigned short v = m->cell[l][(size_t)y * m->w + x];
                if (!v) continue;
                int tile = v - 1, cols = world_has_sheet() ? SHEET[W.tileset].cols : 1;
                int pal = m->pal[l][(size_t)y * m->w + x];
                /* Every 8 x 8 block of the editor's cell, each interned on its own. A 16-pixel
                   decoration is four of the console's tiles; only its top left corner used to be
                   written, so three quarters of every large decoration was missing from the cart. */
                for (int by = 0; by < sub; by++)
                    for (int bx = 0; bx < sub; bx++) {
                        unsigned char blk[64];
                        read_block(W.tileset, (tile % cols) * ts + bx * 8,
                                              (tile / cols) * ts + by * 8, blk);
                        int slot = intern(P, blk);
                        if (slot <= 0) continue;              /* an empty corner draws nothing */
                        if (n + 5 > cap) {
                            cap = cap ? cap * 2 : 256;
                            unsigned char *g = realloc(buf, cap);
                            if (!g) { free(buf); return; }
                            buf = g;
                        }
                        buf[n++] = (unsigned char)(x * sub + bx);
                        buf[n++] = (unsigned char)(y * sub + by);
                        buf[n++] = (unsigned char)slot;            /* two bytes of tile, low first */
                        buf[n++] = (unsigned char)(slot >> 8);
                        buf[n++] = (unsigned char)pal;
                    }
            }
    lua_str_bytes(f, buf ? buf : (const unsigned char *)"", (int)n);
    free(buf);
}

/* An editor cell of 16 pixels is FOUR of the console's 8 x 8 map cells, so a map is expanded on the way
 * out. That is also why a 16-pixel map can only be 32 x 32: the console's map is 512 pixels square. */
/* A run of animation frames, interned in a row so the engine can walk them by adding to the first.
 * A sprite in the editor is a position on a sheet; a cart holds tiles, so the two have to be joined
 * here or an animation arrives as one still frame. */
/* Every frame of an animation, as the console tiles it is made of.
 *
 * This used to return one tile number and read one 8 x 8 block per frame, which quietly assumed every
 * sprite in the game was 8 x 8. A 16 x 16 character lost three quarters of itself, and the player -
 * whose sixteen frames WERE interned in full - came out scrambled, because four tiles interned one
 * after another are not a 2 x 2 square on a sheet sixteen tiles wide.
 *
 * So a sprite is written as the list of tiles it is made of, frame by frame and within a frame left to
 * right then top to bottom, and the engine draws the little squares itself. Which also keeps the
 * sharing: a 16 x 16 sprite whose corners are empty costs the empty tile once, not once per corner,
 * and that is the difference between two characters fitting in the 256 and not. */
/* Writes nothing at all when there is no sprite, and says so, because what came before it in the
   file depends on that. An unset player sprite used to leave a bare "D." on a line of its own,
   which is a syntax error, so a project exported before anyone had chosen a player sprite produced
   a cart that would not load - and the error pointed at the line after it. An unset sprite field in
   any record left a stray comma inside the table, which is a syntax error too. The prefix is
   written here rather than by the caller so that it cannot be left behind on its own. */
static int write_sprite(pack_t *P, FILE *f, const char *prefix, const char *key, int spr, int frames)
{
    if (!spr_valid(spr) || frames < 1) return 0;
    int sh = spr_sheet(spr), ix = spr_index(spr);
    int cols = SHEET[sh].cols ? SHEET[sh].cols : 1, cs = SHEET[sh].cell;
    int sub = cs / 8; if (sub < 1) sub = 1;
    if (prefix) fputs(prefix, f);
    fprintf(f, "%s={sub=%d,", key, sub);
    for (int fr = 0; fr < frames; fr++) {
        int k = ix + fr;
        if (k >= sheet_cells(sh)) break;              /* ran off the end of the sheet */
        for (int by = 0; by < sub; by++)
            for (int bx = 0; bx < sub; bx++) {
                unsigned char blk[64];
                read_block(sh, (k % cols) * cs + bx * 8, (k / cols) * cs + by * 8, blk);
                fprintf(f, "%d,", intern(P, blk));
            }
    }
    fputc('}', f);
    return 1;
}

/* Every record of a table, written out from its schema rather than by hand.
 *
 * The four tables the cart carried were each written by their own block of fprintf, which is why
 * there were four: enemies, weapons, items, statuses, effects, projectiles and quests all had
 * complete editor tabs and nothing in the cart at all, so the engine could not have honoured them
 * even if it wanted to. The schema already knows every field's name, type and offset - the same
 * knowledge that builds the forms and saves the project - so one writer covers every table, and a
 * field added in the editor appears in the cart without anyone remembering to come here.
 *
 * Sprites are the one thing that cannot be copied straight across: a cart stores tiles, not sheet
 * positions. An F_SPRITE field is interned, and where a field called n_<thing> sits beside
 * spr_<thing> - which is how the editor names its animations - that many frames are interned in a
 * row so the run survives. */
/* One record, as `key=value,` pairs. Walking the schema is the whole point: a field added to the
   editor reaches the console without anyone remembering to come here and add a line. The hand-written
   version of this carried 8 of the 69 game settings and 10 of the 23 action fields, which is why the
   runtime could not honour what the editor let you author. */
/* A map tile in the editor can be 16 or 32 pixels; the console's grid is always 8. Everything that
   names a place on the map is multiplied by that ratio on the way out - actors and triggers already
   were, and the player's start and the actions that name a spot were not, so a game placed at tile 20
   started at tile 10 and the camera looked at the wrong half of the map. */
static int g_sub = 1;

static int tilekey(const char *const *keys, const char *k)
{
    for (int i = 0; keys && keys[i]; i++) if (!strcmp(keys[i], k)) return 1;
    return 0;
}

static void write_rec_fields(pack_t *P, FILE *f, const ui_schema *sc, const void *rec, ui_table *t,
                             const char *const *tilekeys)
{
    {
        for (int fi = 0; fi < sc->nf; fi++) {
            const ui_field *fl = &sc->f[fi];
            if (!fl->key || !fl->key[0] || fl->type == F_TITLE || fl->type == F_ANIM) continue;
            const char *v = (const char *)rec + fl->off;
            /* A zero is left out and read back as `rec.thing or 0` in Lua. Writing every field of
               every record cost 54 KB of the console's 192 KB on a demo project with a handful of
               records, because a Lua table pays for each key; most fields of most records are zero,
               and a key that is not there costs nothing. */
            switch (fl->type) {
                case F_INT: case F_BOOL: case F_ENUM: case F_PALETTE: {
                    int iv = *(const int *)v;
                    if (tilekey(tilekeys, fl->key)) iv *= g_sub;
                    /* Explicit zero is a real choice for these gameplay settings and faction
                       attitude: 30 fps, flight, no grace, fixed-height jump, no jump, Hostile.
                       For gameplay keys a missing key in the project is not written, so the
                       engine's missing-key default still applies; only a key that was present
                       in the project (typed as 0, or set by the editor) is preserved. */
                    int keepzero = sc->kind && fl->key &&
                        ((!strcmp(sc->kind, "gameplay") && !strcmp(fl->key, "fps")) ||
                         (!strcmp(sc->kind, "faction") && !strcmp(fl->key, "start")) ||
                         (!strcmp(sc->kind, "gameplay") && !strcmp(fl->key, "gravity_on")) ||
                         (!strcmp(sc->kind, "gameplay") && !strcmp(fl->key, "coyote")) ||
                         (!strcmp(sc->kind, "gameplay") && !strcmp(fl->key, "var_jump")) ||
                         (!strcmp(sc->kind, "gameplay") && !strcmp(fl->key, "btn_jump")) ||
                         (!strcmp(sc->kind, "gameplay") && !strcmp(fl->key, "btn_run")) ||
                         (!strcmp(sc->kind, "gameplay") && !strcmp(fl->key, "btn_action")) ||
                         (!strcmp(sc->kind, "gameplay") && !strcmp(fl->key, "btn_use")) ||
                         (!strcmp(sc->kind, "gameplay") && !strcmp(fl->key, "btn_slots")));
                    if (keepzero && !strcmp(sc->kind, "gameplay")) {
                        unsigned bit = 0;
                        if (!strcmp(fl->key, "fps")) bit = GP_SEEN_FPS;
                        else if (!strcmp(fl->key, "gravity_on")) bit = GP_SEEN_GRAVITY_ON;
                        else if (!strcmp(fl->key, "coyote")) bit = GP_SEEN_COYOTE;
                        else if (!strcmp(fl->key, "var_jump")) bit = GP_SEEN_VAR_JUMP;
                        else if (!strcmp(fl->key, "btn_jump")) bit = GP_SEEN_BTN_JUMP;
                        else if (!strcmp(fl->key, "btn_run")) bit = GP_SEEN_BTN_RUN;
                        else if (!strcmp(fl->key, "btn_action")) bit = GP_SEEN_BTN_ACTION;
                        else if (!strcmp(fl->key, "btn_use")) bit = GP_SEEN_BTN_USE;
                        else if (!strcmp(fl->key, "btn_slots")) bit = GP_SEEN_BTN_SLOTS;
                        if (!(((const gameplay_t *)rec)->seen & bit)) keepzero = 0;
                    }
                    if (iv || keepzero) fprintf(f, "%s=%d,", fl->key, iv);
                    break;
                }
                /* A reference is -1 when the author left it blank and 0 when they picked the very first
                   record, so this one cannot use the zero rule: -1 is left out, and the engine reads a
                   missing reference as nothing at all. Treating 0 as blank made record 0 of every table
                   unpickable - the first item you ever add could never be a drop or a reward. */
                case F_REF: {
                    int iv = *(const int *)v;
                    if (iv >= 0) fprintf(f, "%s=%d,", fl->key, iv);
                    break;
                }
                case F_FLOAT: case F_SLIDER: {
                    float fv = *(const float *)v;
                    int keepzero = sc->kind && fl->key &&
                        (!strcmp(sc->kind, "gameplay") && !strcmp(fl->key, "jump")) &&
                        (((const gameplay_t *)rec)->seen & GP_SEEN_JUMP) != 0;
                    if (fv != 0.0f || keepzero) fprintf(f, "%s=%.4f,", fl->key, (double)fv);
                    break;
                }
                case F_SPRITE: {
                    int spr = *(const int *)v, frames = 1;
                    if (!spr_valid(spr)) break;
                    if (!strncmp(fl->key, "spr_", 4)) {
                        char nk[48];
                        snprintf(nk, sizeof nk, "n_%s", fl->key + 4);
                        frames = tbl_field_int(sc, rec, nk, 1);
                        if (frames < 1) frames = 1;
                        /* Walking, swinging and flinching are drawn facing four ways, so "4 frames"
                           means four frames each way round: sixteen cells, laid out the way the
                           player's are. Dying and lying there are not: a corpse faces nowhere. Only
                           the first quarter was being written, so every enemy asked for a frame past
                           the end of its own animation the moment it turned, and drew nothing at all. */
                        if (!strcmp(fl->key, "spr_move") || !strcmp(fl->key, "spr_attack") ||
                            !strcmp(fl->key, "spr_hurt"))
                            frames *= 4;
                    } else {
                        /* a sprite field that is not an animation may still say how many frames it
                           has: an effect's "sprite" is paired with "frames" */
                        frames = tbl_field_int(sc, rec, "frames", 1);
                        if (frames < 1) frames = 1;
                    }
                    if (write_sprite(P, f, NULL, fl->key, spr, frames)) fputc(',', f);
                    break;
                }
                case F_TEXT: case F_NOTE: {
                    if (!strcmp(fl->key, "notes")) break;        /* for the author, not the console */
                    if (!*v) break;
                    fprintf(f, "%s=\"", fl->key);
                    for (const char *c = v; *c; c++) {
                        if (*c == '"' || *c == '\\') fputc('\\', f);
                        if (*c == '\n') { fputs("\\n", f); continue; }
                        if (*c == '\r') continue;
                        fputc(*c, f);
                    }
                    fputs("\",", f);
                    break;
                }
                default: break;
            }
        }
    }
}

static const char *const ACTION_TILEKEYS[] = { "tx", "ty", "cam_x", "cam_y", NULL };
static const char *const GAME_TILEKEYS[]   = { "start_x", "start_y", NULL };

static void write_records(pack_t *P, FILE *f, const char *luaname, ui_table *t)
{
    const char *const *tk = (t && t->s && !strcmp(t->s->kind, "action")) ? ACTION_TILEKEYS : NULL;
    fprintf(f, "D.%s = {\n", luaname);
    for (int i = 0; t && i < t->n; i++) {
        fputs(" {", f);
        write_rec_fields(P, f, t->s, tbl_at(t, i), t, tk);
        fputs(" },\n", f);
    }
    fputs("}\n", f);
}

static int write_data(pack_t *P, const char *dir, const char *path, ui_table *T[], gameplay_t *g)
{
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    int ts = ts_of_tileset(), sub = ts / 8;
    if (sub < 1) sub = 1;
    g_sub = sub;

    fputs("-- Written by Moon Studio. Everything the editor knows; engine in main.lua.\nlocal D = {}\n", f);

    /* the tiles' behaviour, indexed by console tile number + 1 */
    /* What a tile does to whoever stands on it used to be written here as 257 pairs of zeros: the
       flags the map editor lets you paint never reached the game at all, so nothing was ever solid
       and a room had no walls. They are written per map cell instead of per tile, because identical
       8x8 blocks are shared between tiles - the blank corner of a wall and the blank corner of a
       floor are one tile in the cart - so a flag hung on a tile number would belong to both. 257
       empty pairs also cost 26 KB of the console's heap, which is a lot to pay for nothing. */

    /* One map per file, and data.lua carries only what the game can know without loading one.
       Every map used to live in data.lua, so the console held all of them at once: a 32 x 32 map is
       about 12 KB of ground, palette and flags, and a cart with eight of them had nothing left for
       the game. The console loads a map with include("mapN", false) - the false means do not
       remember it - so the one you walked out of is collected. */
    fputs("D.maps = {\n", f);
    for (int mi = 0; mi < W.nmaps; mi++) {
        map_t *m = &W.map[mi];
        FILE *mf = NULL;
        int cw = m->w * sub, ch = m->h * sub;
        if (cw > CONSOLE_MAP || ch > CONSOLE_MAP) {
            sayf(P, "Map \"%s\" is %d x %d tiles of %dpx = %d x %d pixels. The console's map is "
                    "%d x %d pixels, so at %dpx a map can be at most %d x %d tiles.\n",
                 m->name, m->w, m->h, ts, m->w * ts, m->h * ts,
                 CONSOLE_MAP * 8, CONSOLE_MAP * 8, ts, CONSOLE_MAP / sub, CONSOLE_MAP / sub);
            P->fail = 1;
            continue;
        }
        {
            char mp[1100];
            snprintf(mp, sizeof mp, "%s/map%d.lua", dir, mi);
            mf = fopen(mp, "wb");
            if (!mf) { sayf(P, "Could not write map%d.lua\n", mi); P->fail = 1; continue; }
        }
        fputs("-- One map, written by Moon Studio. Loaded on its own so the console holds one at a time.\n",
              mf);
        fputs("return {\n", mf);
        /* and in data.lua, the little the game needs before it has loaded this map */
        fprintf(f, "   {w=%d,h=%d,name=\"", cw, ch);
        for (const char *c = m->name; *c; c++) {
            if (*c == '"' || *c == '\\') fputc('\\', f);
            if (*c == '\n' || *c == '\r') continue;
            fputc(*c, f);
        }
        fputs("\"},\n", f);

        unsigned char *gt = calloc((size_t)cw * ch, 2), *gp = calloc((size_t)cw * ch, 1);
        unsigned char *kf = calloc((size_t)cw * ch, 1);
        short *kv = calloc((size_t)cw * ch, sizeof *kv);
        if (!gt || !gp || !kf || !kv) { free(gt); free(gp); free(kf); free(kv); fclose(mf); fclose(f); return 0; }

        /* Every layer the player walks through can carry a flag, not just the ground: a wall painted
           on the middle layer is still a wall. Solid wins over everything; otherwise the highest
           layer that says anything is the one that counts. */
        for (int l = 0; l <= 2; l++)
            for (int y = 0; y < m->h; y++)
                for (int x = 0; x < m->w; x++) {
                    unsigned short v = m->cell[l][(size_t)y * m->w + x];
                    if (!v) continue;
                    tileflag_t fl = W.flag[(v - 1) & 4095];
                    if (!fl.type && !fl.value) continue;
                    for (int by = 0; by < sub; by++)
                        for (int bx = 0; bx < sub; bx++) {
                            size_t o = (size_t)(y * sub + by) * cw + (x * sub + bx);
                            if (kf[o] == TT_SOLID) continue;
                            kf[o] = fl.type;
                            kv[o] = fl.value;
                        }
                }

        for (int y = 0; y < m->h; y++)
            for (int x = 0; x < m->w; x++) {
                unsigned short v = m->cell[0][(size_t)y * m->w + x];
                unsigned char pal = m->pal[0][(size_t)y * m->w + x];
                if (!v) continue;
                int tile = v - 1;
                int tx = (tile % (world_has_sheet() ? SHEET[W.tileset].cols : 1)) * ts;
                int ty = (tile / (world_has_sheet() ? SHEET[W.tileset].cols : 1)) * ts;
                for (int by = 0; by < sub; by++)
                    for (int bx = 0; bx < sub; bx++) {
                        unsigned char blk[64];
                        read_block(W.tileset, tx + bx * 8, ty + by * 8, blk);
                        int slot = intern(P, blk);
                        size_t o = (size_t)(y * sub + by) * cw + (x * sub + bx);
                        /* two bytes a tile, low first: the sheet holds 4096 of them */
                        gt[o * 2] = (unsigned char)slot;
                        gt[o * 2 + 1] = (unsigned char)(slot >> 8);
                        gp[o] = pal;
                    }
            }

        fprintf(mf, " w=%d, h=%d,\n   g=", cw, ch);
        lua_str_bytes(mf, gt, cw * ch * 2);
        fputs(",\n   gp=", mf);
        lua_str_bytes(mf, gp, cw * ch);
        fputs(",\n   kf=", mf);
        lua_str_bytes(mf, kf, cw * ch);
        /* A value - damage a second, a door's target - is rare, so it goes in sparsely by cell. */
        fputs(",\n   kv={", mf);
        for (size_t o = 0; o < (size_t)cw * ch; o++)
            if (kv[o]) fprintf(mf, "[%zu]=%d,", o, kv[o]);
        fputc('}', mf);
        /* The decoration layers, five bytes a decoration: x, y, two bytes of tile, palette. These
           used to go out as flat Lua arrays, where four numbers cost about sixty-four bytes of the
           console's heap instead of five, which made a decorated map the most expensive thing a
           cart could carry. A cell number fits a byte because the console's map is 256 cells
           square; a tile number needs two, because the sheet holds 4096 of them. */
        fputs(",\n   detail=", mf);
        write_deco(P, mf, m, 1, 2, ts, sub);
        fputs(",\n   over={", mf);
        for (int l = 3; l < NLAYER; l++) {
            write_deco(P, mf, m, l, l, ts, sub);
            fputs(l == NLAYER - 1 ? "}" : ",", mf);
        }
        fputs(",\n", mf);

        /* Who stands on this map. The record says what it is; this says where it is and how this one
         * behaves, so one enemy record can be a sleeper in a doorway and a patroller on a rooftop.
         * Its sprite is interned like any other art, so a placed actor costs no extra budget beyond
         * the frames it uses. */
        fputs("   who={", mf);
        for (int ai = 0; ai < m->nact; ai++) {
            const actor_t *a = &m->act[ai];
            static const char *const KINDKEY[ACT_KINDS] = { "enemy", "npc", "mount" };
            ui_table *t = tbl_find(KINDKEY[a->kind]);
            if (!t || a->id < 0 || a->id >= t->n) continue;
            void *rec = tbl_at(t, a->id);
            int spr = tbl_field_int(t->s, rec, "sprite", SPR_NONE);
            int pal = a->pal >= 0 ? a->pal : tbl_field_int(t->s, rec, "pal", 0);
            fprintf(mf, "{k=%d,id=%d,x=%d,y=%d,pal=%d,face=%d,act=%d,rng=%d,tag=%s%s%s,",
                    a->kind, a->id, a->x * sub, a->y * sub, pal, a->facing, a->behave, a->range,
                    a->tag[0] ? "\"" : "", a->tag[0] ? a->tag : "nil", a->tag[0] ? "\"" : "");
            write_sprite(P, mf, NULL, "spr", spr, 1);
            fputs("},", mf);
        }
        fputs("},\n}\n", mf);
        fclose(mf);
        free(gt); free(gp); free(kf); free(kv);
    }
    fputs("}\n", f);

    /* the player's sixteen frames - four each way round - interned into the same 256 as everything else */
    if (write_sprite(P, f, "D.", "player_spr", g->player_spr, 16)) fputs("\n", f);
    fprintf(f, "D.player_pal = %d\nD.psize = %d\n",
            g->player_pal, 8 << (g->player_size > 3 ? 3 : g->player_size));
    fprintf(f, "D.ui_pal = %d\n", g->ui_pal);

    /* Meters used to be hand-written here, like the game settings and the actions were, and carried
       12 of their 25 fields. They go out with everything else now. */
    /* Everything the editor can author, by name rather than by index, so adding a tab to the editor
       does not need a change here. The engine looks these up the same way. */
    { static const struct { const char *kind, *lua; } TBL[] = {
        { "enemy", "enemies" }, { "npc", "npcs" }, { "mount", "mounts" },
        { "weapon", "weapons" }, { "projectile", "projectiles" }, { "item", "items" },
        { "effect", "effects" }, { "status", "statuses" }, { "quest", "quests" },
        { "recipe", "recipes" }, { "crop", "crops" }, { "faction", "factions" },
        { "variable", "vars" }, { "action", "actions" }, { "talk", "talks" },
        { "meter", "meters" },
      };
      /* These names have to match the schema's own "kind" exactly, and two of them did not: this
         list said "proj" and "var" where the schemas say "projectile" and "variable". tbl_find
         returned nothing, write_records wrote an empty list, and the cart went out with every
         variable and every projectile in the game missing - no error, no warning, a game that
         simply had no flags, no counters and nothing that could be fired. A name that finds no
         table is now a refused export rather than a silent empty list. */
      for (size_t k = 0; k < sizeof TBL / sizeof TBL[0]; k++) {
          ui_table *t = tbl_find(TBL[k].kind);
          if (!t) {
              sayf(P, "Nothing in the editor is called \"%s\", so D.%s would go out empty.\n",
                   TBL[k].kind, TBL[k].lua);
              P->fail = 1;
              fclose(f);
              return 0;
          }
          write_records(P, f, TBL[k].lua, t);
      }
    }

    ui_table *tg = tbl_find("trigger");
    fputs("D.triggers = {\n", f);
    for (int i = 0; tg && i < tg->n; i++) {
        trigger_t *t = tbl_at(tg, i);
        /* Written out by hand, and the hand-written list had fallen behind the form: the whole
           "Only if" half of a trigger - who sets it off, the item it needs, the variable it tests
           and what it tests for - was asked for in the editor and then dropped on the floor, along
           with the delay and the repeat interval. */
        fprintf(f, " { map=%d, x=%d, y=%d, w=%d, h=%d, when=%d, repeats=%d,"
                   " every_sec=%d, delay=%d, by_who=%d,"
                   " needs_var_op=%d, needs_var_val=%d,",
                t->map, t->x * sub, t->y * sub, (t->w < 1 ? 1 : t->w) * sub,
                (t->h < 1 ? 1 : t->h) * sub, t->when, t->repeat,
                t->every_sec, t->delay, t->by_who,
                t->needs_var_op, t->needs_var_val);
        /* A blank reference is -1, and -1 is true in Lua: written out, "needs no item" would read
           as "needs item number -1", which nothing can ever be holding, and every trigger in the
           game would stop working. Blank references are left out, as everywhere else in the cart. */
        if (t->needs_item >= 0) fprintf(f, " needs_item=%d,", t->needs_item);
        if (t->needs_var  >= 0) fprintf(f, " needs_var=%d,",  t->needs_var);
        fputs(" acts={", f);
        /* Read through the schema, which already says where this list starts and how long it is, so
           that lengthening it is one number in one place rather than a row of names repeated here
           and a loop bound to go with them. */
        int acts[32];
        int na = script_steps(&TRIGGER_S, t, acts, 32);
        for (int k = 0; k < na; k++) fprintf(f, "%d,", acts[k]);
        fputs("} },\n", f);
    }
    fputs("}\n", f);

    /* The dialogue box's frame: nine cells read as a 3 x 3 block out of the sheet, in reading order,
       so the author draws it the way it looks rather than as a strip. Interned like any other art, so
       a frame costs nine tiles of the budget and nothing else. */
    fputs("D.frame = {", f);
    if (spr_valid(g->frame_spr)) {
        int sh = spr_sheet(g->frame_spr), ix = spr_index(g->frame_spr);
        int cols = SHEET[sh].cols ? SHEET[sh].cols : 1, cs = SHEET[sh].cell;
        /* 24 x 24 pixels from this cell's top-left corner, in 8 pixel steps - not three cells across,
           because a sheet drawn in 16 pixel cells would then lose three quarters of the frame. */
        int px = (ix % cols) * cs, py = (ix / cols) * cs;
        for (int ry = 0; ry < 3; ry++)
            for (int rx = 0; rx < 3; rx++) {
                unsigned char blk[64];
                read_block(sh, px + rx * 8, py + ry * 8, blk);
                fprintf(f, "%d,", intern(P, blk));
            }
    }
    fputs("}\n", f);
    fprintf(f, "D.frame_pal = %d\n", g->frame_pal);

    fputs("D.game = {", f);
    write_rec_fields(P, f, &GAMEPLAY_S, g, NULL, GAME_TILEKEYS);
    fputs(" }\n", f);
    fputs("return D\n", f);
    fclose(f);
    return 1;
}

/* ------------------------------------------------------------------ the rest of the cart */

/* An optional cover.png kept beside the project travels into the exported cart folder. A project
 * without one exports without one, and a stale cover from an earlier export is removed. */
int moonstudio_export_cover(const char *dir, const char *proj)
{
    char pdir[600]; size_t dl = 0;
    const char *slash = NULL;
    for (const char *c = proj; *c; c++) if (*c == '/' || *c == '\\') slash = c;
    if (slash) {
        dl = (size_t)(slash - proj) + 1;
        if (dl >= sizeof pdir) dl = sizeof pdir - 1;
        memcpy(pdir, proj, dl);
    }
    pdir[dl] = 0;
    char src[700], dst[700];
    snprintf(src, sizeof src, "%scover.png", pdir);
    snprintf(dst, sizeof dst, "%s/cover.png", dir);
    FILE *in = fopen(src, "rb");
    if (!in) { remove(dst); return 1; }
    FILE *out = fopen(dst, "wb");
    if (!out) { fclose(in); return 0; }
    unsigned char buf[8192]; size_t n;
    int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0)
        if (fwrite(buf, 1, n, out) != n) { ok = 0; break; }
    if (ferror(in)) ok = 0;
    fclose(in);
    if (fclose(out) != 0) ok = 0;
    return ok;
}

static int write_text(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    fputs(text, f);
    fclose(f);
    return 1;
}

static int write_sound_files(const char *dir, ui_table *so, ui_table *pa, char *err, size_t errcap)
{
    char p[1024];

    /* The instruments travel with the game. The console keeps three, for its own menus; everything
     * a game plays it brings itself, so the soundfont the editor composed against goes in the cart
     * beside the notes. Only the instruments the project's sounds actually name are written: the
     * exporter trims the default soundfont in C (mb_banktrim) and keeps the original instrument
     * numbers, so a trimmed cart still cannot reach an instrument it did not ship - including the
     * console's three. A project with no sounds carries no bank.mbsf and falls back to the console's
     * three instruments. Any old bank.mbsf in the output folder is removed first. */
    snprintf(p, sizeof p, "%s/bank.mbsf", dir);
    remove(p);
    {
        int used[128], nu = 0;
        for (int i = 0; i < so->n && i < 64; i++) {
            sound_t *s = tbl_at(so, i);
            int inst = s->inst;
            if (inst < 0) continue;
            int seen = 0;
            for (int k = 0; k < nu; k++) if (used[k] == inst) { seen = 1; break; }
            if (!seen && nu < 128) used[nu++] = inst;
        }
        size_t flen = 0;
        const unsigned char *fbytes = soundfont_bytes(&flen);
        if (nu > 0 && fbytes && flen) {
            size_t tlen = 0;
            char why[160] = "";
            unsigned char *trim = mb_banktrim(fbytes, flen, used, nu, &tlen, why, sizeof why);
            if (!trim) {
                snprintf(err, errcap, "Could not trim the soundfont: %s", why);
                return 0;
            }
            FILE *bf = fopen(p, "wb");
            if (!bf) { free(trim); return 0; }
            size_t put = fwrite(trim, 1, tlen, bf);
            fclose(bf);
            free(trim);
            if (put != tlen) return 0;
        }
    }

    snprintf(p, sizeof p, "%s/sfx.txt", dir);
    FILE *f = fopen(p, "wb");
    if (!f) return 0;
    fputs("; written by Moon Studio\n", f);
    for (int i = 0; i < so->n && i < 64; i++) {
        sound_t *s = tbl_at(so, i);
        fprintf(f, "sfx %d inst=%d speed=%d", i, s->inst, s->speed > 0 ? s->speed : 6);
        if (s->loop_b > s->loop_a) fprintf(f, " loop=%d-%d", s->loop_a, s->loop_b);
        fprintf(f, "\n  %s\n", s->steps[0] ? s->steps : "-");
    }
    fclose(f);

    snprintf(p, sizeof p, "%s/music.txt", dir);
    f = fopen(p, "wb");
    if (!f) return 0;
    fputs("; written by Moon Studio\n", f);
    for (int i = 0; i < pa->n && i < 64; i++) {
        pattern_t *q = tbl_at(pa, i);
        int lane[4] = { q->lane1, q->lane2, q->lane3, q->lane4 };
        fprintf(f, "pattern %d:", i);
        for (int l = 0; l < 4; l++) {
            if (lane[l] >= 0 && lane[l] < so->n) fprintf(f, " %d", lane[l]);
            else fputs(" -", f);
        }
        if (q->flag == 1) fputs(" loopstart", f);
        if (q->flag == 2) fputs(" loopend", f);
        if (q->flag == 3) fputs(" stop", f);
        fputc('\n', f);
    }
    fclose(f);
    return 1;
}

/* ------------------------------------------------------------------ the whole thing */

int moonstudio_export(const char *dir, ui_table *T[], gameplay_t *g, char *report, int rcap)
{
    static pack_t P;
    memset(&P, 0, sizeof P);
    char path[1024];

    MKDIR(dir);

    snprintf(path, sizeof path, "%s/data.lua", dir);
    /* An export that stopped for a reason it had already written down used to report "Could not
       write into <dir>" instead, which points at the disk when the fault is in the project. */
    if (!write_data(&P, dir, path, T, g)) {
        if (P.msg[0]) snprintf(report, (size_t)rcap, "%s", P.msg);
        else          snprintf(report, (size_t)rcap, "Could not write into %s", dir);
        return 0;
    }

    if (P.n > CONSOLE_TILES) {
        /* intern() stops counting 63 past the budget, so P.n is a floor, not the true total: a
           project twice over the line reports the same number as one just over it. Say "at least",
           rather than a precise figure that is only precise when you are barely over. */
        sayf(&P, "This game needs at least %d different 8x8 tiles. A cart holds %d, shared between "
                 "scenery and actors - that is at least %d too many. Flat colour is free (identical "
                 "blocks are stored once); fine noise and large sprites are what costs.\n",
             P.n, CONSOLE_TILES, P.n - CONSOLE_TILES);
        P.fail = 1;
    }
    if (P.fail) { snprintf(report, (size_t)rcap, "%s", P.msg); return 0; }

    snprintf(path, sizeof path, "%s/sheet.png", dir);
    if (!write_sheet_png(&P, path)) { snprintf(report, (size_t)rcap, "Could not write sheet.png"); return 0; }

    snprintf(path, sizeof path, "%s/main.lua", dir);
    { FILE *f = fopen(path, "wb");
      if (!f) { snprintf(report, (size_t)rcap, "Could not write main.lua"); return 0; }
      fwrite(moonstudio_engine2_lua, 1, moonstudio_engine2_lua_len, f);
      fclose(f); }

    /* An id may only hold a-z 0-9 . _ - so the title is folded down into one. Saves follow the id, which
     * is what lets a player keep their progress when you rebuild the cart. */
    char id[32]; int k = 0;
    for (const char *c = g->title; *c && k < 20; c++) {
        char ch = *c;
        if (ch >= 'A' && ch <= 'Z') ch = (char)(ch - 'A' + 'a');
        if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) id[k++] = ch;
        else if (k && id[k - 1] != '-') id[k++] = '-';
    }
    while (k && id[k - 1] == '-') k--;
    id[k] = 0;
    if (!k) snprintf(id, sizeof id, "game");

    char meta[1024];
    snprintf(meta, sizeof meta,
             "title: %.22s\nid: moonstudio.%.20s\nversion: 1\nscreen: %s\npalette: %d\n",
             g->title[0] ? g->title : "UNTITLED",
             id,
             g->screen == 1 ? "160x120" : "320x240",
             g->ui_pal);
    snprintf(path, sizeof path, "%s/meta.txt", dir);
    if (!write_text(path, meta)) { snprintf(report, (size_t)rcap, "Could not write meta.txt"); return 0; }

    { char werr[256] = "";
      if (!write_sound_files(dir, T[10], T[11], werr, sizeof werr)) {
          snprintf(report, (size_t)rcap, "%s", werr[0] ? werr : "Could not write the sound files");
          return 0;
      } }

    snprintf(report, (size_t)rcap,
             "Exported to %s\n%d of %d tiles used (%d left)\n%d map%s, %d sound%s, %d pattern%s\n"
             "Screen %s",
             dir, P.n, CONSOLE_TILES, CONSOLE_TILES - P.n,
             W.nmaps, W.nmaps == 1 ? "" : "s",
             T[10]->n, T[10]->n == 1 ? "" : "s",
             T[11]->n, T[11]->n == 1 ? "" : "s",
             g->screen == 1 ? "160x120" : "320x240");
    return 1;
}
