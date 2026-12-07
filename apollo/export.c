/* Turning a project into a cart you can play.
 *
 * The editor's job ends here: every tab becomes one of five files the console already understands, and
 * then mb_pack turns those into a .mbc. Nothing in this file is clever - the value is that it refuses
 * loudly rather than quietly producing a cart that will not run.
 *
 * Three budgets it checks, because all three are invisible until the hardware says no:
 *   - the console's map is 64 x 64 cells of 8 pixels, so a map is at most 512 x 512 pixels
 *   - a cart gets 256 distinct 8 x 8 tiles, shared between scenery and actors
 *   - the sheet is 128 x 128 pixels, which is exactly those 256 tiles
 */
#include "gamedata.h"
#include "world.h"
#include "sheets.h"
#include "sound.h"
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
int stbi_write_png(char const *filename, int w, int h, int comp, const void *data, int stride_in_bytes);

#define CONSOLE_MAP   64          /* cells, of 8 pixels */
#define CONSOLE_TILES 256
#define SHEET_SIDE    128
#define SHEET_COLS    16

extern const unsigned char apollo_engine2_lua[];
extern const unsigned int  apollo_engine2_lua_len;

typedef struct { unsigned char px[64]; int slot; } block_t;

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

/* ------------------------------------------------------------------ the sheet */

static int write_sheet_png(pack_t *P, const char *path)
{
    static const unsigned char GREY[6] = { 0, 0x00, 0x40, 0x80, 0xBF, 0xFF };
    unsigned char *rgba = calloc((size_t)SHEET_SIDE * SHEET_SIDE * 4, 1);
    if (!rgba) return 0;
    for (int i = 0; i < P->n; i++) {
        int slot = P->blk[i].slot;
        int bx = (slot % SHEET_COLS) * 8, by = (slot / SHEET_COLS) * 8;
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) {
                int sh = P->blk[i].px[y * 8 + x];
                unsigned char *q = rgba + (((size_t)(by + y) * SHEET_SIDE) + bx + x) * 4;
                if (!sh) { q[3] = 0; continue; }
                q[0] = q[1] = q[2] = GREY[sh]; q[3] = 255;
            }
    }
    int ok = stbi_write_png(path, SHEET_SIDE, SHEET_SIDE, 4, rgba, SHEET_SIDE * 4);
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

/* An editor cell of 16 pixels is FOUR of the console's 8 x 8 map cells, so a map is expanded on the way
 * out. That is also why a 16-pixel map can only be 32 x 32: the console's map is 512 pixels square. */
/* A run of animation frames, interned in a row so the engine can walk them by adding to the first.
 * A sprite in the editor is a position on a sheet; a cart holds tiles, so the two have to be joined
 * here or an animation arrives as one still frame. */
static int intern_anim(pack_t *P, int spr, int frames)
{
    if (!spr_valid(spr)) return 0;
    int sh = spr_sheet(spr), ix = spr_index(spr);
    int cols = SHEET[sh].cols ? SHEET[sh].cols : 1, cs = SHEET[sh].cell;
    int first = 0;
    for (int fr = 0; fr < frames; fr++) {
        int k = ix + fr;
        if (k >= sheet_cells(sh)) break;              /* ran off the end of the sheet */
        unsigned char blk[64];
        read_block(sh, (k % cols) * cs, (k / cols) * cs, blk);
        int tile = intern(P, blk);
        if (fr == 0) first = tile;
    }
    return first;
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
static void write_rec_fields(pack_t *P, FILE *f, const ui_schema *sc, const void *rec, ui_table *t)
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
                    if (iv) fprintf(f, "%s=%d,", fl->key, iv);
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
                    if (fv != 0.0f) fprintf(f, "%s=%.4f,", fl->key, (double)fv);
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
                    }
                    fprintf(f, "%s=%d,", fl->key, intern_anim(P, spr, frames));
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

static void write_records(pack_t *P, FILE *f, const char *luaname, ui_table *t)
{
    fprintf(f, "D.%s = {\n", luaname);
    for (int i = 0; t && i < t->n; i++) {
        fputs(" {", f);
        write_rec_fields(P, f, t->s, tbl_at(t, i), t);
        fputs(" },\n", f);
    }
    fputs("}\n", f);
}

static int write_data(pack_t *P, const char *path, ui_table *T[], gameplay_t *g)
{
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    int ts = ts_of_tileset(), sub = ts / 8;
    if (sub < 1) sub = 1;

    fputs("-- Written by Apollo. Everything the editor knows; engine in main.lua.\nlocal D = {}\n", f);

    /* the tiles' behaviour, indexed by console tile number + 1 */
    /* What a tile does to whoever stands on it used to be written here as 257 pairs of zeros: the
       flags the map editor lets you paint never reached the game at all, so nothing was ever solid
       and a room had no walls. They are written per map cell instead of per tile, because identical
       8x8 blocks are shared between tiles - the blank corner of a wall and the blank corner of a
       floor are one tile in the cart - so a flag hung on a tile number would belong to both. 257
       empty pairs also cost 26 KB of the console's heap, which is a lot to pay for nothing. */

    fputs("D.maps = {\n", f);
    for (int mi = 0; mi < W.nmaps; mi++) {
        map_t *m = &W.map[mi];
        int cw = m->w * sub, ch = m->h * sub;
        if (cw > CONSOLE_MAP || ch > CONSOLE_MAP) {
            sayf(P, "Map \"%s\" is %d x %d tiles of %dpx = %d x %d pixels. The console's map is "
                    "%d x %d pixels, so at %dpx a map can be at most %d x %d tiles.\n",
                 m->name, m->w, m->h, ts, m->w * ts, m->h * ts,
                 CONSOLE_MAP * 8, CONSOLE_MAP * 8, ts, CONSOLE_MAP / sub, CONSOLE_MAP / sub);
            P->fail = 1;
            continue;
        }
        unsigned char *gt = calloc((size_t)cw * ch, 1), *gp = calloc((size_t)cw * ch, 1);
        unsigned char *kf = calloc((size_t)cw * ch, 1);
        short *kv = calloc((size_t)cw * ch, sizeof *kv);
        if (!gt || !gp || !kf || !kv) { free(gt); free(gp); free(kf); free(kv); fclose(f); return 0; }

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
                        gt[o] = (unsigned char)(slot > 255 ? 0 : slot);
                        gp[o] = pal;
                    }
            }

        fprintf(f, " { name=%s, w=%d, h=%d,\n   g=", "\"\"", cw, ch);
        lua_str_bytes(f, gt, cw * ch);
        fputs(",\n   gp=", f);
        lua_str_bytes(f, gp, cw * ch);
        fputs(",\n   kf=", f);
        lua_str_bytes(f, kf, cw * ch);
        /* A value - damage a second, a door's target - is rare, so it goes in sparsely by cell. */
        fputs(",\n   kv={", f);
        for (size_t o = 0; o < (size_t)cw * ch; o++)
            if (kv[o]) fprintf(f, "[%zu]=%d,", o, kv[o]);
        fputc('}', f);
        fputs(",\n   detail={", f);
        /* the three layers below the player that are not the ground, flattened to x,y,tile,pal */
        for (int l = 1; l <= 2; l++)
            for (int y = 0; y < m->h; y++)
                for (int x = 0; x < m->w; x++) {
                    unsigned short v = m->cell[l][(size_t)y * m->w + x];
                    if (!v) continue;
                    int tile = v - 1, cols = world_has_sheet() ? SHEET[W.tileset].cols : 1;
                    unsigned char blk[64];
                    read_block(W.tileset, (tile % cols) * ts, (tile / cols) * ts, blk);
                    int slot = intern(P, blk);
                    fprintf(f, "%d,%d,%d,%d,", x * sub, y * sub, slot,
                            m->pal[l][(size_t)y * m->w + x]);
                }
        fputs("},\n   over={{", f);
        for (int l = 3; l < NLAYER; l++) {
            for (int y = 0; y < m->h; y++)
                for (int x = 0; x < m->w; x++) {
                    unsigned short v = m->cell[l][(size_t)y * m->w + x];
                    if (!v) continue;
                    int tile = v - 1, cols = world_has_sheet() ? SHEET[W.tileset].cols : 1;
                    unsigned char blk[64];
                    read_block(W.tileset, (tile % cols) * ts, (tile / cols) * ts, blk);
                    int slot = intern(P, blk);
                    fprintf(f, "%d,%d,%d,%d,", x * sub, y * sub, slot,
                            m->pal[l][(size_t)y * m->w + x]);
                }
            fputs(l == NLAYER - 1 ? "}" : "},{", f);
        }
        fputs("},\n", f);

        /* Who stands on this map. The record says what it is; this says where it is and how this one
         * behaves, so one enemy record can be a sleeper in a doorway and a patroller on a rooftop.
         * Its sprite is interned like any other art, so a placed actor costs no extra budget beyond
         * the frames it uses. */
        fputs("   who={", f);
        for (int ai = 0; ai < m->nact; ai++) {
            const actor_t *a = &m->act[ai];
            static const char *const KINDKEY[ACT_KINDS] = { "enemy", "npc", "mount" };
            ui_table *t = tbl_find(KINDKEY[a->kind]);
            if (!t || a->id < 0 || a->id >= t->n) continue;
            void *rec = tbl_at(t, a->id);
            int spr = tbl_field_int(t->s, rec, "sprite", SPR_NONE);
            int pal = a->pal >= 0 ? a->pal : tbl_field_int(t->s, rec, "pal", 0);
            int first = 0;
            if (spr_valid(spr)) {
                int sh = spr_sheet(spr), ix = spr_index(spr);
                int cols = SHEET[sh].cols ? SHEET[sh].cols : 1, cs = SHEET[sh].cell;
                unsigned char blk[64];
                read_block(sh, (ix % cols) * cs, (ix / cols) * cs, blk);
                first = intern(P, blk);
            }
            fprintf(f, "{k=%d,id=%d,x=%d,y=%d,spr=%d,pal=%d,face=%d,act=%d,rng=%d,tag=%s%s%s},",
                    a->kind, a->id, a->x * sub, a->y * sub, first, pal, a->facing, a->behave, a->range,
                    a->tag[0] ? "\"" : "", a->tag[0] ? a->tag : "nil", a->tag[0] ? "\"" : "");
        }
        fputs("},\n   },\n", f);
        free(gt); free(gp); free(kf); free(kv);
    }
    fputs("}\n", f);

    /* the player's sixteen frames, interned so they live in the same 256 */
    int pfirst = 0;
    if (spr_valid(g->player_spr)) {
        int sh = spr_sheet(g->player_spr), ix = spr_index(g->player_spr);
        sheet_t *s = &SHEET[sh];
        int psub = s->cell / 8; if (psub < 1) psub = 1;
        for (int fr = 0; fr < 16; fr++) {
            int k = ix + fr;
            if (k >= s->cols * s->rows) break;
            for (int by = 0; by < psub; by++)
                for (int bx = 0; bx < psub; bx++) {
                    unsigned char blk[64];
                    read_block(sh, (k % s->cols) * s->cell + bx * 8, (k / s->cols) * s->cell + by * 8, blk);
                    int slot = intern(P, blk);
                    if (fr == 0 && bx == 0 && by == 0) pfirst = slot;
                }
        }
    }
    fprintf(f, "D.player_spr = %d\nD.player_pal = %d\nD.psize = %d\n",
            pfirst, g->player_pal, 8 << (g->player_size > 3 ? 3 : g->player_size));
    fprintf(f, "D.ui_pal = %d\n", g->ui_pal);

    /* meters */
    fputs("D.meters = {\n", f);
    ui_table *me = T[0];
    for (int i = 0; i < me->n; i++) {
        meter_t *m = tbl_at(me, i);
        fprintf(f, " { start=%d, max=%d, drain=%d, drain_run=%d, regen=%d, empty=%d, empty_dps=%d,"
                   " empty_meter=%d, hud=%d, slot=%d, pal=%d, shade=%d },\n",
                m->start, m->maximum < 1 ? 1 : m->maximum, m->drain_per_min, m->drain_running,
                m->regen_per_min, m->empty_does, m->empty_dps, m->empty_meter + 1,
                m->hud, m->hud_slot, m->pal, m->colour_shade < 1 ? 4 : m->colour_shade);
    }
    fputs("}\n", f);

    /* Everything the editor can author, by name rather than by index, so adding a tab to the editor
       does not need a change here. The engine looks these up the same way. */
    { static const struct { const char *kind, *lua; } TBL[] = {
        { "enemy", "enemies" }, { "npc", "npcs" }, { "mount", "mounts" },
        { "weapon", "weapons" }, { "proj", "projectiles" }, { "item", "items" },
        { "effect", "effects" }, { "status", "statuses" }, { "quest", "quests" },
        { "recipe", "recipes" }, { "crop", "crops" }, { "faction", "factions" },
        { "var", "vars" }, { "action", "actions" }, { "talk", "talks" },
      };
      for (size_t k = 0; k < sizeof TBL / sizeof TBL[0]; k++)
          write_records(P, f, TBL[k].lua, tbl_find(TBL[k].kind));
    }

    ui_table *tg = tbl_find("trigger");
    fputs("D.triggers = {\n", f);
    for (int i = 0; tg && i < tg->n; i++) {
        trigger_t *t = tbl_at(tg, i);
        fprintf(f, " { map=%d, x=%d, y=%d, w=%d, h=%d, when=%d, repeats=%d, acts={",
                t->map, t->x * sub, t->y * sub, (t->w < 1 ? 1 : t->w) * sub,
                (t->h < 1 ? 1 : t->h) * sub, t->when, t->repeat);
        int acts[8] = { t->act1, t->act2, t->act3, t->act4, t->act5, t->act6, t->act7, t->act8 };
        for (int k = 0; k < 8; k++) if (acts[k] >= 0) fprintf(f, "%d,", acts[k]);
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
    write_rec_fields(P, f, &GAMEPLAY_S, g, NULL);
    fputs(" }\n", f);
    fputs("return D\n", f);
    fclose(f);
    return 1;
}

/* ------------------------------------------------------------------ the rest of the cart */

static int write_text(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    fputs(text, f);
    fclose(f);
    return 1;
}

static int write_sound_files(const char *dir, ui_table *so, ui_table *pa)
{
    char p[1024];
    snprintf(p, sizeof p, "%s/sfx.txt", dir);
    FILE *f = fopen(p, "wb");
    if (!f) return 0;
    fputs("; written by Apollo\n", f);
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
    fputs("; written by Apollo\n", f);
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

int apollo_export(const char *dir, ui_table *T[], gameplay_t *g, char *report, int rcap)
{
    static pack_t P;
    memset(&P, 0, sizeof P);
    char path[1024];

    MKDIR(dir);

    snprintf(path, sizeof path, "%s/data.lua", dir);
    if (!write_data(&P, path, T, g)) { snprintf(report, (size_t)rcap, "Could not write into %s", dir); return 0; }

    if (P.n > CONSOLE_TILES) {
        sayf(&P, "This game needs %d different 8x8 tiles. A cart holds %d, shared between scenery and "
                 "actors - that is %d too many. Flat colour is free (identical blocks are stored once); "
                 "fine noise and large sprites are what costs.\n", P.n, CONSOLE_TILES, P.n - CONSOLE_TILES);
        P.fail = 1;
    }
    if (P.fail) { snprintf(report, (size_t)rcap, "%s", P.msg); return 0; }

    snprintf(path, sizeof path, "%s/sheet.png", dir);
    if (!write_sheet_png(&P, path)) { snprintf(report, (size_t)rcap, "Could not write sheet.png"); return 0; }

    snprintf(path, sizeof path, "%s/main.lua", dir);
    { FILE *f = fopen(path, "wb");
      if (!f) { snprintf(report, (size_t)rcap, "Could not write main.lua"); return 0; }
      fwrite(apollo_engine2_lua, 1, apollo_engine2_lua_len, f);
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
             "title: %.22s\nid: apollo.%.20s\nversion: 1\nscreen: %s\ndepth: %s\npalette: %d\n",
             g->title[0] ? g->title : "UNTITLED",
             id,
             g->screen == 1 ? "160x120" : "320x240",
             g->depth_on ? "on" : "off",
             g->ui_pal);
    snprintf(path, sizeof path, "%s/meta.txt", dir);
    if (!write_text(path, meta)) { snprintf(report, (size_t)rcap, "Could not write meta.txt"); return 0; }

    if (!write_sound_files(dir, T[10], T[11])) { snprintf(report, (size_t)rcap, "Could not write the sound files"); return 0; }

    snprintf(report, (size_t)rcap,
             "Exported to %s\n%d of %d tiles used (%d left)\n%d map%s, %d sound%s, %d pattern%s\n"
             "Screen %s%s",
             dir, P.n, CONSOLE_TILES, CONSOLE_TILES - P.n,
             W.nmaps, W.nmaps == 1 ? "" : "s",
             T[10]->n, T[10]->n == 1 ? "" : "s",
             T[11]->n, T[11]->n == 1 ? "" : "s",
             g->screen == 1 ? "160x120" : "320x240",
             g->depth_on ? ", 3D on (code memory 128 KB)" : "");
    return 1;
}
