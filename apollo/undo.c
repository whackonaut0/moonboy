#include "undo.h"
#include "world.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { U_NONE, U_MAP, U_TABLE, U_ACTORS } ukind;

typedef struct {
    ukind kind;
    char  label[40];
    /* U_MAP */
    ucell_t *cell; int ncell;
    /* U_TABLE */
    ui_table *tbl;
    /* U_ACTORS: which map's actors, since they are neither a brush stroke nor a table */
    int   amap;
    char *before, *after;
    unsigned stamp;                 /* for merging a drag into one step */
} entry_t;

static entry_t U[UNDO_DEPTH];
static int top;                     /* how many entries are live */
static int cursor;                  /* how many of them are "done"; redo lives above it */

/* the stroke being collected */
static int    collecting;
static char   coll_label[40];
static ucell_t *coll;
static int    coll_n, coll_cap;

/* the table being watched */
static ui_table *watch_tbl;
static char      watch_label[40];
static char     *watch_before;

static void entry_free(entry_t *e)
{
    free(e->cell); e->cell = NULL; e->ncell = 0;
    free(e->before); e->before = NULL;
    free(e->after);  e->after = NULL;
    e->kind = U_NONE;
}

void undo_init(void) { memset(U, 0, sizeof U); top = cursor = 0; }

void undo_clear(void)
{
    for (int i = 0; i < UNDO_DEPTH; i++) entry_free(&U[i]);
    top = cursor = 0;
    free(watch_before); watch_before = NULL; watch_tbl = NULL;
    free(coll); coll = NULL; coll_n = coll_cap = 0; collecting = 0;
}

/* Anything above the cursor is a future that no longer happened. */
static entry_t *push(void)
{
    for (int i = cursor; i < top; i++) entry_free(&U[i]);
    top = cursor;
    if (top == UNDO_DEPTH) {                       /* drop the oldest */
        entry_free(&U[0]);
        memmove(&U[0], &U[1], (size_t)(UNDO_DEPTH - 1) * sizeof(entry_t));
        memset(&U[UNDO_DEPTH - 1], 0, sizeof(entry_t));
        top--; cursor--;
    }
    entry_t *e = &U[top++];
    cursor = top;
    memset(e, 0, sizeof *e);
    return e;
}

/* ---------------------------------------------------------------- map strokes */

void undo_stroke_begin(const char *label)
{
    if (collecting) return;
    collecting = 1;
    coll_n = 0;
    snprintf(coll_label, sizeof coll_label, "%s", label ? label : "paint");
}

void undo_stroke_cell(int map, int layer, int x, int y,
                      unsigned short ot, unsigned char op,
                      unsigned short nt, unsigned char np)
{
    if (!collecting) return;
    if (ot == nt && op == np) return;              /* nothing actually changed */
    /* painting over the same cell twice in one stroke keeps the ORIGINAL value */
    for (int i = coll_n - 1; i >= 0 && i > coll_n - 64; i--)
        if (coll[i].map == map && coll[i].layer == layer && coll[i].x == x && coll[i].y == y) {
            coll[i].new_t = nt; coll[i].new_p = np;
            return;
        }
    if (coll_n == coll_cap) {
        int nc = coll_cap ? coll_cap * 2 : 256;
        ucell_t *p = realloc(coll, (size_t)nc * sizeof *p);
        if (!p) return;
        coll = p; coll_cap = nc;
    }
    ucell_t *c = &coll[coll_n++];
    c->map = map; c->layer = layer; c->x = x; c->y = y;
    c->old_t = ot; c->old_p = op; c->new_t = nt; c->new_p = np;
}

void undo_stroke_end(void)
{
    if (!collecting) return;
    collecting = 0;
    if (!coll_n) return;
    entry_t *e = push();
    e->kind = U_MAP;
    snprintf(e->label, sizeof e->label, "%s", coll_label);
    e->cell = malloc((size_t)coll_n * sizeof *e->cell);
    if (!e->cell) { entry_free(e); top--; cursor--; return; }
    memcpy(e->cell, coll, (size_t)coll_n * sizeof *e->cell);
    e->ncell = coll_n;
    coll_n = 0;
}

/* ---------------------------------------------------------------- tables */

void undo_watch(ui_table *t, const char *label)
{
    if (watch_tbl == t && watch_before) return;    /* already holding this one */
    free(watch_before);
    watch_tbl = t;
    watch_before = t ? tbl_save_str(t) : NULL;
    snprintf(watch_label, sizeof watch_label, "%s", label ? label : "edit");
}

/* The actors placed on a map are too small to deserve a cell-by-cell record and are not a table, so
 * they get the table treatment: a snapshot before and after, through the same writer the project file
 * uses. Nothing has to be wired up per field, so no placement, drag or setting can be forgotten. */
static int   watch_amap = -1;
static char *watch_abefore;

void undo_watch_actors(void)
{
    if (watch_amap == W.cur && watch_abefore) return;
    free(watch_abefore);
    watch_amap = W.cur;
    watch_abefore = (W.cur >= 0 && W.cur < W.nmaps) ? actors_save_str(&W.map[W.cur]) : NULL;
}

void undo_actors_changed(void)
{
    if (watch_amap < 0 || watch_amap >= W.nmaps || !watch_abefore) return;
    char *now = actors_save_str(&W.map[watch_amap]);
    if (!now) return;
    if (!strcmp(now, watch_abefore)) { free(now); return; }

    unsigned t = SDL_GetTicks();
    if (cursor > 0) {                      /* dragging one across the map is one step, not forty */
        entry_t *p = &U[cursor - 1];
        if (p->kind == U_ACTORS && p->amap == watch_amap && t - p->stamp < 700) {
            free(p->after); p->after = now; p->stamp = t;
            free(watch_abefore); watch_abefore = actors_save_str(&W.map[watch_amap]);
            return;
        }
    }
    entry_t *e = push();
    e->kind = U_ACTORS;
    e->amap = watch_amap;
    e->before = watch_abefore;
    e->after = now;
    e->stamp = t;
    snprintf(e->label, sizeof e->label, "actors");
    watch_abefore = actors_save_str(&W.map[watch_amap]);
}

static void apply_actors(entry_t *e, int redo)
{
    if (e->amap < 0 || e->amap >= W.nmaps) return;
    actors_load_str(&W.map[e->amap], redo ? e->after : e->before);
    if (e->amap == watch_amap) { free(watch_abefore); watch_abefore = actors_save_str(&W.map[e->amap]); }
}

void undo_changed(void)
{
    if (!watch_tbl || !watch_before) return;
    char *now = tbl_save_str(watch_tbl);
    if (!now) return;
    if (!strcmp(now, watch_before)) { free(now); return; }

    unsigned t = SDL_GetTicks();
    /* a drag is one step: fold into the previous entry if it is the same table, very recent */
    if (cursor > 0) {
        entry_t *p = &U[cursor - 1];
        if (p->kind == U_TABLE && p->tbl == watch_tbl && t - p->stamp < 700) {
            free(p->after);
            p->after = now;
            p->stamp = t;
            free(watch_before);
            watch_before = tbl_save_str(watch_tbl);
            return;
        }
    }
    entry_t *e = push();
    e->kind = U_TABLE;
    e->tbl = watch_tbl;
    e->before = watch_before;                       /* handed over */
    e->after = now;
    e->stamp = t;
    snprintf(e->label, sizeof e->label, "%s", watch_label);
    watch_before = tbl_save_str(watch_tbl);
}

/* ---------------------------------------------------------------- doing it */

static void apply_map(entry_t *e, int forward)
{
    for (int i = 0; i < e->ncell; i++) {
        ucell_t *c = &e->cell[i];
        if (c->map < 0 || c->map >= W.nmaps) continue;
        map_t *m = &W.map[c->map];
        unsigned short *p = world_cell(m, c->layer, c->x, c->y);
        if (!p) continue;
        *p = forward ? c->new_t : c->old_t;
        m->pal[c->layer][(size_t)c->y * m->w + c->x] = forward ? c->new_p : c->old_p;
    }
    if (e->ncell && e->cell[0].map < W.nmaps) W.cur = e->cell[0].map;
}

int undo_can(void) { return cursor > 0; }
int redo_can(void) { return cursor < top; }

const char *undo_label(void) { return cursor > 0 ? U[cursor - 1].label : ""; }
const char *redo_label(void) { return cursor < top ? U[cursor].label : ""; }

void undo_do(void)
{
    if (!cursor) return;
    entry_t *e = &U[--cursor];
    if (e->kind == U_MAP) apply_map(e, 0);
    else if (e->kind == U_ACTORS) apply_actors(e, 0);
    else if (e->kind == U_TABLE) {
        tbl_load_str(e->tbl, e->before);
        if (e->tbl == watch_tbl) { free(watch_before); watch_before = tbl_save_str(watch_tbl); }
    }
}

void undo_redo(void)
{
    if (cursor >= top) return;
    entry_t *e = &U[cursor++];
    if (e->kind == U_MAP) apply_map(e, 1);
    else if (e->kind == U_ACTORS) apply_actors(e, 1);
    else if (e->kind == U_TABLE) {
        tbl_load_str(e->tbl, e->after);
        if (e->tbl == watch_tbl) { free(watch_before); watch_before = tbl_save_str(watch_tbl); }
    }
}
