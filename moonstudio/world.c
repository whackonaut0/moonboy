#include "world.h"
#include "undo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

world_t W;

const char *const TT_NAME[TT_COUNT] = {
    "Floor", "Solid", "Shallow water", "Deep water", "Hurts", "Heals", "Slows you", "Cover", "Ledge", "Door"
};
const char *const TT_HELP[TT_COUNT] = {
    "Walk over it. Nothing happens.",
    "Cannot be walked through. Bullets stop here too.",
    "Walkable, slower, and it makes noise. Anything that listens hears splashing.",
    "Cannot be crossed on foot.",
    "Takes health while you stand on it. Value = damage per second.",
    "Gives health while you stand on it. Value = heal per second.",
    "Walkable at half speed. Mud, rubble, tall grass.",
    "Walkable and hides you. Anything that hunts by sight cannot see you here.",
    "You can jump or drop down it one way only.",
    "Steps to another map. Value = which map."
};
ui_col TT_COL[TT_COUNT] = {
    {   0,   0,   0,   0 }, { 236, 118, 110, 150 }, { 110, 180, 236, 130 }, {  70, 110, 220, 170 },
    { 240, 140,  60, 150 }, { 126, 232, 186, 150 }, { 190, 160, 100, 140 }, {  90, 200, 120, 120 },
    { 200, 200, 200, 110 }, { 240, 206, 118, 160 }
};

const char *const LAYER_NAME[NLAYER] = { "Ground", "Detail", "Objects", "Over 1", "Over 2" };
const char *const LAYER_HELP[NLAYER] = {
    "The floor. Paint this one solid, with no gaps.",
    "Things lying on the floor: rubble, grass, cracks.",
    "Things standing on the floor: crates, bushes, barrels. Still behind the player.",
    "Drawn OVER the player. Tree canopies, roofs, the top of a doorway.",
    "Drawn over the player too, for anything that must sit above Over 1."
};

/* Every map holds five calloc'd layers. world_init is called again on a new project and on a reload,
 * so without this the old maps were simply dropped on the floor each time. */
void world_free(void)
{
    for (int i = 0; i < W.nmaps; i++)
        for (int l = 0; l < NLAYER; l++) { free(W.map[i].cell[l]); W.map[i].cell[l] = NULL;
                                           free(W.map[i].pal[l]);  W.map[i].pal[l]  = NULL; }
    W.nmaps = 0;
}

void world_init(void)
{
    world_free();
    memset(&W, 0, sizeof W);
    W.tileset = -1;
    W.show_grid = 1;
    W.show_triggers = 1;
    W.show_screen = 1;
    W.dim_others = 1;
    for (int i = 0; i < NLAYER; i++) W.vis[i] = 1;
    W.sel_tile = 0;
    world_add_map("Start", 30, 24);
    W.cur = 0;
}

/* ---------------------------------------------------------------- the sheet */

int world_has_sheet(void) { return W.tileset >= 0 && W.tileset < NSHEET; }
int world_ts(void)        { return world_has_sheet() ? SHEET[W.tileset].cell : 16; }
int world_tile_count(void){ return world_has_sheet() ? sheet_cells(W.tileset) : 0; }

void world_draw_tile(SDL_Renderer *r, int tile, ui_rect dst, int alpha, int pal)
{
    if (!world_has_sheet()) return;
    spr_draw(r, spr_encode(W.tileset, tile), dst, alpha, pal);
}

/* ---------------------------------------------------------------- maps */

map_t *world_map(void) { return W.nmaps ? &W.map[W.cur] : NULL; }

int world_add_map(const char *name, int w, int h)
{
    if (W.nmaps >= MAXMAPS) return -1;
    if (w < 1) w = 1;
    if (w > MAXMAPW) w = MAXMAPW;
    if (h < 1) h = 1;
    if (h > MAXMAPH) h = MAXMAPH;
    map_t *m = &W.map[W.nmaps];
    memset(m, 0, sizeof *m);
    snprintf(m->name, sizeof m->name, "%s", name && *name ? name : "Map");
    m->w = w; m->h = h;
    for (int l = 0; l < NLAYER; l++) {
        m->cell[l] = calloc((size_t)w * h, sizeof(unsigned short));
        m->pal[l]  = calloc((size_t)w * h, 1);
        if (!m->cell[l] || !m->pal[l]) return -1;
    }
    W.cur = W.nmaps;
    return W.nmaps++;
}

void world_del_map(int i)
{
    if (i < 0 || i >= W.nmaps || W.nmaps <= 1) return;
    for (int l = 0; l < NLAYER; l++) { free(W.map[i].cell[l]); free(W.map[i].pal[l]); }
    memmove(&W.map[i], &W.map[i + 1], (size_t)(W.nmaps - i - 1) * sizeof(map_t));
    W.nmaps--;
    if (W.cur >= W.nmaps) W.cur = W.nmaps - 1;
}

/* Resizing keeps what is already painted, anchored at the top left. */
void world_resize_map(map_t *m, int w, int h)
{
    if (!m || w < 1 || h < 1 || w > MAXMAPW || h > MAXMAPH) return;
    if (w == m->w && h == m->h) return;
    for (int l = 0; l < NLAYER; l++) {
        unsigned short *n = calloc((size_t)w * h, sizeof(unsigned short));
        unsigned char  *q = calloc((size_t)w * h, 1);
        if (!n || !q) { free(n); free(q); return; }
        int cw = w < m->w ? w : m->w, chh = h < m->h ? h : m->h;
        for (int y = 0; y < chh; y++) {
            memcpy(n + (size_t)y * w, m->cell[l] + (size_t)y * m->w, (size_t)cw * sizeof(unsigned short));
            memcpy(q + (size_t)y * w, m->pal[l]  + (size_t)y * m->w, (size_t)cw);
        }
        free(m->cell[l]); free(m->pal[l]);
        m->cell[l] = n;  m->pal[l] = q;
    }
    m->w = w; m->h = h;
}

unsigned short *world_cell(map_t *m, int layer, int x, int y)
{
    if (!m || layer < 0 || layer >= NLAYER) return NULL;
    if (x < 0 || y < 0 || x >= m->w || y >= m->h) return NULL;
    return m->cell[layer] + (size_t)y * m->w + x;
}

void world_paint(map_t *m, int layer, int x, int y, int tile, int pal)
{
    unsigned short *c = world_cell(m, layer, x, y);
    if (!c) return;
    unsigned char *pp = &m->pal[layer][(size_t)y * m->w + x];
    unsigned short ot = *c; unsigned char op = *pp;
    *c = (unsigned short)(tile < 0 ? 0 : tile + 1);
    if (tile >= 0 && pal >= 0 && pal < NPAL) *pp = (unsigned char)pal;
    undo_stroke_cell((int)(m - W.map), layer, x, y, ot, op, *c, *pp);
}

int world_cell_pal(map_t *m, int layer, int x, int y)
{
    if (!m || layer < 0 || layer >= NLAYER || x < 0 || y < 0 || x >= m->w || y >= m->h) return 0;
    return m->pal[layer][(size_t)y * m->w + x];
}

/* Flood fill, one row-span at a time.
 *
 * The obvious version pushes all four neighbours of every cell and overran its stack on anything bigger
 * than a small room - a fill on a 40x30 map stopped after about four fifths of it. This fills a whole run
 * of matching cells at once and only seeds the rows above and below, so the stack holds spans rather than
 * cells and stays small however large the map is. */
void world_fill(map_t *m, int layer, int x, int y, int tile, int pal)
{
    unsigned short *start = world_cell(m, layer, x, y);
    if (!start) return;
    unsigned short from = *start, to = (unsigned short)(tile < 0 ? 0 : tile + 1);
    unsigned char topal = (unsigned char)(tile >= 0 && pal >= 0 && pal < NPAL ? pal : 0);
    if (from == to) {                       /* same tile: only a palette change is worth doing */
        if (tile < 0 || m->pal[layer][(size_t)y * m->w + x] == topal) return;
    }

    int cap = m->w * m->h + 16, top = 0;
    int *stack = malloc((size_t)cap * 2 * sizeof(int));
    if (!stack) return;
    stack[top++] = x; stack[top++] = y;

    while (top) {
        int cy = stack[--top], cx = stack[--top];
        unsigned short *row = m->cell[layer] + (size_t)cy * m->w;
        if (row[cx] != from) continue;

        int x1 = cx; while (x1 > 0        && row[x1 - 1] == from) x1--;
        int x2 = cx; while (x2 < m->w - 1 && row[x2 + 1] == from) x2++;

        for (int i = x1; i <= x2; i++) {
            unsigned char *pp = &m->pal[layer][(size_t)cy * m->w + i];
            unsigned char op = *pp;
            row[i] = to;
            if (tile >= 0) *pp = topal;
            undo_stroke_cell((int)(m - W.map), layer, i, cy, from, op, to, *pp);
        }

        for (int dy = -1; dy <= 1; dy += 2) {
            int ny = cy + dy;
            if (ny < 0 || ny >= m->h) continue;
            unsigned short *nr = m->cell[layer] + (size_t)ny * m->w;
            int i = x1;
            while (i <= x2) {
                while (i <= x2 && nr[i] != from) i++;
                if (i > x2) break;
                if (top + 2 <= cap * 2) { stack[top++] = i; stack[top++] = ny; }
                while (i <= x2 && nr[i] == from) i++;      /* one seed per run */
            }
        }
    }
    free(stack);
}

/* ---------------------------------------------------------------- placed actors */

const char *const ACT_KIND_NAME[ACT_KINDS] = { "Enemy", "NPC", "Mount" };
/* The same order the sprite sheet uses: a sheet's rows run up, right, down, left, and the player
 * already faced that way. Having the editor name them in another order meant a placed actor looked
 * the wrong way the moment it was drawn. */
const char *const FACE_NAME[4] = { "Up", "Right", "Down", "Left" };
const char *const AB_NAME[AB_COUNT] = { "Stand still", "Patrol left and right", "Patrol up and down",
                                        "Wander", "Chase on sight", "Asleep" };
const char *const AB_HELP[AB_COUNT] = {
    "Stays where you put it, facing the way you set.",
    "Walks back and forth, turning at the ends of its range.",
    "Walks up and down, turning at the ends of its range.",
    "Drifts about at random, never leaving its range.",
    "Holds still until the player comes within its range, then follows.",
    "Does nothing until something wakes it - a trigger, a noise, or being hit."
};

int world_act_add(map_t *m, int kind, int id, int x, int y)
{
    if (!m || m->nact >= MAXACT) return -1;
    if (x < 0 || y < 0 || x >= m->w || y >= m->h) return -1;
    actor_t *a = &m->act[m->nact];
    memset(a, 0, sizeof *a);
    a->kind = (unsigned char)kind; a->id = (short)id;
    a->x = (short)x; a->y = (short)y;
    a->facing = 0; a->behave = AB_STAND; a->range = 4; a->pal = -1;
    return m->nact++;
}

void world_act_del(map_t *m, int i)
{
    if (!m || i < 0 || i >= m->nact) return;
    m->act[i] = m->act[--m->nact];      /* order does not matter, so fill the hole from the end */
}

int world_act_at(map_t *m, int x, int y)
{
    if (!m) return -1;
    for (int i = m->nact - 1; i >= 0; i--)     /* the last one placed wins, which is what a click expects */
        if (m->act[i].x == x && m->act[i].y == y) return i;
    return -1;
}

/* A record was deleted, so every copy of it standing in the world has to go with it, and everything
 * placed after it in that table has shifted down one. Leaving them would point at whatever record
 * slid into the gap - a deleted zombie quietly becoming a shopkeeper. */
void world_act_drop_kind(int kind, int id)
{
    for (int mi = 0; mi < W.nmaps; mi++) {
        map_t *m = &W.map[mi];
        for (int i = m->nact - 1; i >= 0; i--) {
            if (m->act[i].kind != kind) continue;
            if (m->act[i].id == id) world_act_del(m, i);
            else if (m->act[i].id > id) m->act[i].id--;
        }
    }
}

/* The actors of one map as text, and back again. Used by the project file and by undo, which keeps
 * a before and an after of anything too small to be worth a cell-by-cell record. One writer means
 * the two can never drift apart. */
char *actors_save_str(const map_t *m)
{
    if (!m) return NULL;
    size_t cap = 64 + (size_t)m->nact * 80, n = 0;
    char *out = malloc(cap);
    if (!out) return NULL;
    n += (size_t)snprintf(out + n, cap - n, "%d\n", m->nact);
    for (int i = 0; i < m->nact && n < cap; i++) {
        const actor_t *a = &m->act[i];
        n += (size_t)snprintf(out + n, cap - n, "%d %d %d %d %d %d %d %d %s\n", a->kind, a->id,
                              a->x, a->y, a->facing, a->behave, a->range, a->pal, a->tag);
    }
    return out;
}

void actors_load_str(map_t *m, const char *s)
{
    if (!m || !s) return;
    m->nact = 0;
    const char *p = strchr(s, '\n');
    if (!p) return;
    p++;
    while (*p && m->nact < MAXACT) {
        int kind, id, x, y, fac, beh, rng, pal; char tag[64] = "";
        if (sscanf(p, "%d %d %d %d %d %d %d %d %63[^\n]", &kind, &id, &x, &y, &fac, &beh, &rng, &pal, tag) >= 8) {
            actor_t *a = &m->act[m->nact++];
            memset(a, 0, sizeof *a);
            a->kind = (unsigned char)(kind < 0 || kind >= ACT_KINDS ? 0 : kind);
            a->id = (short)id; a->x = (short)x; a->y = (short)y;
            a->facing = (unsigned char)(fac & 3);
            a->behave = (unsigned char)(beh < 0 || beh >= AB_COUNT ? 0 : beh);
            a->range = (short)rng; a->pal = (short)pal;
            snprintf(a->tag, sizeof a->tag, "%.23s", tag);
        }
        const char *nl = strchr(p, '\n');
        if (!nl) break;
        p = nl + 1;
    }
}

/* ---------------------------------------------------------------- saving */

int world_save(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    fprintf(f, "# Moonboy world. Tiles are one number per cell, row by row.\n");
    fprintf(f, "[tileset]\nsheet = %d\n\n", W.tileset);
    for (int i = 0; i < 4096; i++)
        if (W.flag[i].type || W.flag[i].value)
            fprintf(f, "flag %d = %d %d\n", i, W.flag[i].type, W.flag[i].value);
    fputc('\n', f);
    for (int i = 0; i < W.nmaps; i++) {
        map_t *m = &W.map[i];
        fprintf(f, "[map %d]\nname = %s\nsize = %d %d\n", i, m->name, m->w, m->h);
        for (int l = 0; l < NLAYER; l++) {
            fprintf(f, "layer %d\n", l);
            for (int y = 0; y < m->h; y++) {
                for (int x = 0; x < m->w; x++)
                    fprintf(f, "%u:%u%s", m->cell[l][y * m->w + x], m->pal[l][y * m->w + x],
                            x == m->w - 1 ? "" : ",");
                fputc('\n', f);
            }
        }
        for (int k = 0; k < m->nact; k++) {
            actor_t *a = &m->act[k];
            fprintf(f, "actor %d %d %d %d %d %d %d %d %s\n", a->kind, a->id, a->x, a->y,
                    a->facing, a->behave, a->range, a->pal, a->tag);
        }
        fputc('\n', f);
    }
    fclose(f);
    return 1;
}

int world_load(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    for (int i = 0; i < W.nmaps; i++) {
        for (int l = 0; l < NLAYER; l++) { free(W.map[i].cell[l]); W.map[i].cell[l] = NULL;
                                           free(W.map[i].pal[l]);  W.map[i].pal[l]  = NULL; }
        W.map[i].nact = 0;
    }
    W.nmaps = 0; W.cur = 0;
    memset(W.flag, 0, sizeof W.flag);

    char line[8192];
    map_t *m = NULL;
    int layer = -1, row = 0;
    while (fgets(line, sizeof line, f)) {
        char *nl = strpbrk(line, "\r\n"); if (nl) *nl = 0;
        if (!line[0] || line[0] == '#') continue;

        if (!strncmp(line, "[map", 4)) {
            int i = world_add_map("Map", 8, 8);
            m = i >= 0 ? &W.map[i] : NULL;
            layer = -1; row = 0;
            continue;
        }
        if (!strncmp(line, "sheet = ", 8))  { W.tileset = atoi(line + 8); continue; }
        if (!strncmp(line, "flag ", 5)) {
            int i, t, v;
            if (sscanf(line, "flag %d = %d %d", &i, &t, &v) == 3 && i >= 0 && i < 4096) {
                W.flag[i].type = (unsigned char)t; W.flag[i].value = (short)v;
            }
            continue;
        }
        if (m && !strncmp(line, "name = ", 7)) { snprintf(m->name, sizeof m->name, "%.47s", line + 7); continue; }
        if (m && !strncmp(line, "size = ", 7)) {
            int w = 8, h = 8;
            sscanf(line + 7, "%d %d", &w, &h);
            world_resize_map(m, w, h);
            continue;
        }
        if (m && !strncmp(line, "layer ", 6)) { layer = atoi(line + 6); row = 0; continue; }
        if (m && !strncmp(line, "actor ", 6)) {
            int kind, id, x, y, fac, beh, rng, pal; char tag[64] = "";
            int n = sscanf(line + 6, "%d %d %d %d %d %d %d %d %63[^\n]",
                           &kind, &id, &x, &y, &fac, &beh, &rng, &pal, tag);
            if (n >= 8 && m->nact < MAXACT) {
                actor_t *a = &m->act[m->nact++];
                memset(a, 0, sizeof *a);
                a->kind = (unsigned char)(kind < 0 || kind >= ACT_KINDS ? 0 : kind);
                a->id = (short)id; a->x = (short)x; a->y = (short)y;
                a->facing = (unsigned char)(fac & 3);
                a->behave = (unsigned char)(beh < 0 || beh >= AB_COUNT ? 0 : beh);
                a->range = (short)rng; a->pal = (short)pal;
                snprintf(a->tag, sizeof a->tag, "%.23s", tag);
            }
            continue;
        }
        if (m && layer >= 0 && layer < NLAYER && row < m->h) {
            const char *s = line;
            for (int x = 0; x < m->w; x++) {
                m->cell[layer][(size_t)row * m->w + x] = (unsigned short)atoi(s);
                const char *colon = strchr(s, ':'), *comma = strchr(s, ',');
                if (colon && (!comma || colon < comma))
                    m->pal[layer][(size_t)row * m->w + x] = (unsigned char)atoi(colon + 1);
                if (!comma) break;
                s = comma + 1;
            }
            row++;
        }
    }
    fclose(f);
    if (!W.nmaps) world_add_map("Start", 30, 24);
    W.cur = 0;
    return 1;
}
