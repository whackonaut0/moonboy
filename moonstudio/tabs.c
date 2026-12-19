/* Moon Studio - the seven tabs.
 *
 * Each tab is two functions: a panel of controls drawn with microui, and a canvas drawn straight with SDL
 * underneath it. The canvas is separate because none of this is widgets -- it is a tile sheet, a map, a
 * screen preview -- and drawing it directly is both faster and gives the editor its own look.
 */
#include "moonstudio_legacy.h"
#include <math.h>

/* ---- shared bits ------------------------------------------------------------------------------------- */
static int map_dirty = 1;
static SDL_Texture *map_tex;        /* the whole map, rebuilt only when it changes */

void moonstudio_map_changed(void) { map_dirty = 1; A.dirty = 1; }

/* ---- autotiles --------------------------------------------------------------------------------------- */
/* Which of the four neighbours belong to the same set. Neighbours are a whole brush cell away, not an 8x8
 * one: at 16x16 the four tiles inside a block are all the same terrain, so counting them would make every
 * cell look surrounded. Outside the map counts as the same, so terrain running off the edge does not get a
 * pointless border drawn along it. */
int autotile_variant(int layer, int x, int y)
{
    int me = A.p.map[layer][y][x].autoset;
    if (!me) return -1;
    int step = A.scale / 8;
    static const int DX[4] = { 0, 1, 0, -1 }, DY[4] = { -1, 0, 1, 0 };
    int bits = 0;
    for (int i = 0; i < 4; i++) {
        int nx = x + DX[i] * step, ny = y + DY[i] * step;
        if (nx < 0 || ny < 0 || nx >= MAP_W || ny >= MAP_H) { bits |= 1 << i; continue; }
        if (A.p.map[layer][ny][nx].autoset == me) bits |= 1 << i;
    }
    return bits;
}

/* Put the right picture in a cell, given its neighbours. Does nothing to a cell that is not autotiled. */
void autotile_fix(int layer, int x, int y)
{
    if (x < 0 || y < 0 || x >= MAP_W || y >= MAP_H) return;
    mapcell_t *c = &A.p.map[layer][y][x];
    if (!c->autoset) return;
    autoset_t *a = &A.p.autoset[c->autoset - 1];
    if (!a->used) { c->autoset = 0; return; }
    int v = autotile_variant(layer, x, y);
    if (v < 0) return;
    int step = A.scale / 8;
    int bx = a->tx + (v % 4) * step, by = a->ty + (v / 4) * step;
    for (int j = 0; j < step; j++)
        for (int i = 0; i < step; i++) {
            int cx = x + i, cy = y + j, sx = bx + i, sy = by + j;
            if (cx >= MAP_W || cy >= MAP_H || sx >= A.p.tw || sy >= A.p.th) continue;
            A.p.map[layer][cy][cx].tile = (unsigned short)(sy * MAX_TILES + sx + 1);
        }
}

static void panel_begin(mu_Context *ctx, const char *name, int w, int h)
{
    mu_begin_window_ex(ctx, name, mu_rect(w - SIDE_W, TOPBAR_H, SIDE_W, h - TOPBAR_H),
                       MU_OPT_NORESIZE | MU_OPT_NOCLOSE);
    mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
}

/* a row of buttons where one is lit */
static int choice(mu_Context *ctx, const char **names, int n, int cur, int per_row)
{
    int out = cur;
    int widths[8];
    for (int i = 0; i < per_row && i < 8; i++) widths[i] = -1;
    mu_layout_row(ctx, per_row, widths, 0);
    for (int i = 0; i < n; i++) {
        mu_Color sb = ctx->style->colors[MU_COLOR_BUTTON], st = ctx->style->colors[MU_COLOR_TEXT];
        if (i == cur) {
            ctx->style->colors[MU_COLOR_BUTTON] = MINT;
            ctx->style->colors[MU_COLOR_TEXT]   = INK;
        }
        if (mu_button(ctx, names[i])) out = i;
        ctx->style->colors[MU_COLOR_BUTTON] = sb;
        ctx->style->colors[MU_COLOR_TEXT]   = st;
    }
    mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
    return out;
}

static void int_row(mu_Context *ctx, const char *label, int *v, int lo, int hi)
{
    mu_layout_row(ctx, 2, (int[]){ 150, -1 }, 0);
    mu_label(ctx, label);
    mu_Real r = (mu_Real)*v;
    if (mu_slider_ex(ctx, &r, (mu_Real)lo, (mu_Real)hi, 1, "%.0f", 0)) { *v = (int)r; A.dirty = 1; }
    mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
}

static void text_row(mu_Context *ctx, const char *label, char *buf, int cap)
{
    mu_layout_row(ctx, 2, (int[]){ 150, -1 }, 0);
    mu_label(ctx, label);
    if (mu_textbox(ctx, buf, cap) & MU_RES_CHANGE) A.dirty = 1;
    mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
}

/* ---- 1. Tileset -------------------------------------------------------------------------------------- */
void tab_tileset(mu_Context *ctx, int w, int h)
{
    panel_begin(ctx, "Tileset", w, h);

    if (!A.p.shade) {
        mu_text(ctx, "No artwork open. Press \"Art...\" above.\n\n"
                     "Draw in the five import greys and nothing else: 000000, 404040, 808080, BFBFBF, "
                     "FFFFFF, plus real transparency. They are in the palette pack as \"Moonboy import "
                     "greys\".\n\n"
                     "You never draw in colour. Every tile names which of the 50 palettes it is drawn in, "
                     "so the same artwork can look like any of them.");
        mu_end_window(ctx);
        return;
    }

    if (A.p.distinct > TILE_LIMIT) {
        char s[200];
        snprintf(s, sizeof s, "OVER BUDGET by %d tiles. The console's sheet holds %d, and a tileset past "
                              "that cannot be exported. Repeat more blocks or cut it down.",
                 A.p.distinct - TILE_LIMIT, TILE_LIMIT);
        mu_text(ctx, s);
    }
    if (A.p.off_palette) {
        char s[220];
        snprintf(s, sizeof s, "%.1f%% of pixels were not on the import palette and have been snapped to the "
                              "nearest grey.", A.p.off_palette * 100.0 / (A.p.total_px ? A.p.total_px : 1));
        mu_text(ctx, s);
    }

    if (mu_header_ex(ctx, "Sheet", MU_OPT_EXPANDED)) {
        char s[220];
        snprintf(s, sizeof s, "%.110s\n%d x %d px -- %d x %d tiles of 8\n%d x %d cells at %d",
                 A.p.sheet_path, A.p.px_w, A.p.px_h, A.p.tw, A.p.th,
                 A.p.px_w / A.scale, A.p.px_h / A.scale, A.scale);
        mu_text(ctx, s);
    }

    if (mu_header_ex(ctx, "Selected tile", MU_OPT_EXPANDED)) {
        if (A.sel_x < 0) {
            mu_text(ctx, "Click a cell in the sheet.");
        } else {
            int step = A.scale / 8, tx = A.sel_x * step, ty = A.sel_y * step;
            cellprop_t *p = &A.p.prop[ty * MAX_TILES + tx];
            char s[80];
            snprintf(s, sizeof s, "cell %d, %d   (tile %d, %d)", A.sel_x, A.sel_y, tx, ty);
            mu_label(ctx, s);
            int t = choice(ctx, TYPE_NAME, T_COUNT, p->type, 2);
            if (t != p->type) { p->type = (unsigned char)t; p->value = TYPE_DEFAULT[t]; A.dirty = 1; }
            if (TYPE_FIELD[p->type]) int_row(ctx, TYPE_FIELD[p->type], &p->value, 0, 100);
        }
    }

    if (mu_header_ex(ctx, "Autotiles", MU_OPT_EXPANDED)) {
        mu_text(ctx, "An autotile picks its own picture from its neighbours. Draw the 16 variants as a "
                     "4 x 4 block in your sheet, left to right then down, then pick the block's top-left "
                     "cell and press Make.");
        mu_text(ctx, "Order: 0 is alone on all four sides. Add 1 if the tile above is the same terrain, "
                     "2 for the right, 4 for below, 8 for the left. So 15, the last one, is surrounded.");
        mu_layout_row(ctx, 2, (int[]){ -1, -1 }, 0);
        for (int i = 0; i < MAX_AUTO; i++) {
            if (!A.p.autoset[i].used) continue;
            mu_Color sb = ctx->style->colors[MU_COLOR_BUTTON], st = ctx->style->colors[MU_COLOR_TEXT];
            if (A.cur_auto == i) {
                ctx->style->colors[MU_COLOR_BUTTON] = MINT;
                ctx->style->colors[MU_COLOR_TEXT] = INK;
            }
            mu_push_id(ctx, &i, sizeof i);
            if (mu_button(ctx, A.p.autoset[i].name)) A.cur_auto = i;
            mu_pop_id(ctx);
            ctx->style->colors[MU_COLOR_BUTTON] = sb;
            ctx->style->colors[MU_COLOR_TEXT] = st;
        }
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
        if (mu_button(ctx, "Make one from the selected cell")) {
            if (A.sel_x < 0) note("Pick the top-left cell of the 4 x 4 block first.");
            else {
                int step = A.scale / 8;
                int tx = A.sel_x * step, ty = A.sel_y * step;
                if (tx + 4 * step > A.p.tw || ty + 4 * step > A.p.th)
                    note("A 4 x 4 block of %dx%d tiles will not fit starting there.", A.scale, A.scale);
                else {
                    int slot = -1;
                    for (int i = 0; i < MAX_AUTO; i++) if (!A.p.autoset[i].used) { slot = i; break; }
                    if (slot < 0) note("All %d autotile slots are used.", MAX_AUTO);
                    else {
                        A.p.autoset[slot].used = 1;
                        A.p.autoset[slot].tx = tx; A.p.autoset[slot].ty = ty;
                        snprintf(A.p.autoset[slot].name, sizeof A.p.autoset[slot].name, "terrain %d", slot + 1);
                        A.cur_auto = slot; A.dirty = 1;
                        note("Autotile %d made from the block at %d, %d. Paint with it on the Map tab.",
                             slot + 1, tx, ty);
                    }
                }
            }
        }
        if (A.p.autoset[A.cur_auto].used) {
            text_row(ctx, "Name", A.p.autoset[A.cur_auto].name, sizeof A.p.autoset[A.cur_auto].name);
            if (mu_button(ctx, "Delete this autotile")) {
                A.p.autoset[A.cur_auto].used = 0;
                for (int l = 0; l < L_COUNT; l++)
                    for (int y = 0; y < MAP_H; y++)
                        for (int x = 0; x < MAP_W; x++)
                            if (A.p.map[l][y][x].autoset == A.cur_auto + 1) A.p.map[l][y][x].autoset = 0;
                if (A.brush_auto == A.cur_auto + 1) A.brush_auto = 0;
                moonstudio_map_changed();
            }
        }
    }

    if (mu_header_ex(ctx, "Behaviours used", MU_OPT_EXPANDED)) {
        int count[T_COUNT] = { 0 };
        for (int i = 0; i < MAX_TILES * MAX_TILES; i++) count[A.p.prop[i].type]++;
        for (int t = 1; t < T_COUNT; t++)
            if (count[t]) {
                char s[64]; snprintf(s, sizeof s, "%-12s %d", TYPE_NAME[t], count[t]);
                mu_label(ctx, s);
            }
    }
    mu_end_window(ctx);
}

void canvas_tileset(SDL_Renderer *r, int win_w, int win_h)
{
    SDL_Rect area = canvas_area(win_w, win_h);
    SDL_SetRenderDrawColor(r, 16, 21, 17, 255);
    SDL_RenderFillRect(r, &area);
    SDL_SetRenderDrawColor(r, 60, 92, 62, 255);
    SDL_RenderDrawRect(r, &area);
    if (!A.p.shade || !A.tex) return;

    int z = A.zoom;
    SDL_Rect dst = { area.x + (area.w - A.p.px_w * z) / 2, area.y + (area.h - A.p.px_h * z) / 2,
                     A.p.px_w * z, A.p.px_h * z };
    if (dst.x < area.x) dst.x = area.x;
    if (dst.y < area.y) dst.y = area.y;
    SDL_RenderSetClipRect(r, &area);
    SDL_RenderCopy(r, A.tex, NULL, &dst);

    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 18);
    for (int x = 0; x <= A.p.px_w; x += 8)
        SDL_RenderDrawLine(r, dst.x + x * z, dst.y, dst.x + x * z, dst.y + dst.h);
    for (int y = 0; y <= A.p.px_h; y += 8)
        SDL_RenderDrawLine(r, dst.x, dst.y + y * z, dst.x + dst.w, dst.y + y * z);
    if (A.scale == 16) {
        SDL_SetRenderDrawColor(r, 255, 255, 255, 46);
        for (int x = 0; x <= A.p.px_w; x += 16)
            SDL_RenderDrawLine(r, dst.x + x * z, dst.y, dst.x + x * z, dst.y + dst.h);
        for (int y = 0; y <= A.p.px_h; y += 16)
            SDL_RenderDrawLine(r, dst.x, dst.y + y * z, dst.x + dst.w, dst.y + y * z);
    }

    int step = A.scale / 8, tab = z * 2 < 4 ? 4 : z * 2;
    for (int ty = 0; ty < A.p.th; ty += step)
        for (int tx = 0; tx < A.p.tw; tx += step) {
            cellprop_t *p = &A.p.prop[ty * MAX_TILES + tx];
            if (!p->type) continue;
            mu_Color c = TYPE_COL[p->type];
            SDL_SetRenderDrawColor(r, c.r, c.g, c.b, 235);
            SDL_Rect t = { dst.x + tx * 8 * z + 2, dst.y + ty * 8 * z + 2, tab, tab };
            SDL_RenderFillRect(r, &t);
        }

    if (A.sel_x >= 0) {
        SDL_SetRenderDrawColor(r, 199, 249, 195, 255);
        SDL_Rect s = { dst.x + A.sel_x * A.scale * z, dst.y + A.sel_y * A.scale * z, A.scale * z, A.scale * z };
        SDL_RenderDrawRect(r, &s);
        s.x--; s.y--; s.w += 2; s.h += 2;
        SDL_RenderDrawRect(r, &s);
    }
    SDL_RenderSetClipRect(r, NULL);
}

/* ---- 2. Map ------------------------------------------------------------------------------------------ */
/* The whole map is drawn into one texture and rebuilt only when it changes. Drawn cell by cell every frame
 * it would be a quarter of a million little rectangles, which no amount of care makes fast. */
static void rebuild_map_texture(SDL_Renderer *r)
{
    map_dirty = 0;
    if (map_tex) { SDL_DestroyTexture(map_tex); map_tex = NULL; }
    if (!A.p.shade) return;

    const int W = MAP_W * 8, H = MAP_H * 8;
    Uint32 *px = (Uint32 *)calloc((size_t)W * H, 4);
    if (!px) return;
    uint8_t lib[MB_NUM_COLORS][3];
    mb_library_rgb(lib);

    for (int l = 0; l < L_COUNT; l++) {
        if (!A.layer_shown[l] || l == L_ACTORS) continue;
        for (int my = 0; my < MAP_H; my++)
            for (int mx = 0; mx < MAP_W; mx++) {
                mapcell_t *c = &A.p.map[l][my][mx];
                if (!c->tile) continue;
                int src = c->tile - 1, stx = src % MAX_TILES, sty = src / MAX_TILES;
                if (stx >= A.p.tw || sty >= A.p.th) continue;
                for (int y = 0; y < 8; y++)
                    for (int x = 0; x < 8; x++) {
                        unsigned char s = A.p.shade[(sty * 8 + y) * A.p.px_w + stx * 8 + x];
                        if (!s) continue;                 /* transparent: whatever is under shows through */
                        const uint8_t *q = lib[c->pal * MB_PAL_COLORS + (s - 1)];
                        px[(my * 8 + y) * W + mx * 8 + x] =
                            0xFF000000u | ((Uint32)q[0] << 16) | ((Uint32)q[1] << 8) | q[2];
                    }
            }
    }
    map_tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, W, H);
    if (map_tex) {
        SDL_UpdateTexture(map_tex, NULL, px, W * 4);
        SDL_SetTextureBlendMode(map_tex, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(map_tex, SDL_ScaleModeNearest);
    }
    free(px);
}

void tab_map(mu_Context *ctx, int w, int h)
{
    panel_begin(ctx, "Map", w, h);

    if (!A.p.shade) {
        mu_text(ctx, "Open some artwork first: the Tileset tab is where tiles come from.");
        mu_end_window(ctx);
        return;
    }

    if (mu_header_ex(ctx, "Layers", MU_OPT_EXPANDED)) {
        for (int l = 0; l < L_COUNT; l++) {
            mu_layout_row(ctx, 2, (int[]){ 74, -1 }, 0);
            int shown = A.layer_shown[l];
            if (mu_button(ctx, shown ? "eye" : "--")) A.layer_shown[l] = !shown, map_dirty = 1;
            mu_Color sb = ctx->style->colors[MU_COLOR_BUTTON], st = ctx->style->colors[MU_COLOR_TEXT];
            if (A.layer == l) {
                ctx->style->colors[MU_COLOR_BUTTON] = MINT;
                ctx->style->colors[MU_COLOR_TEXT]   = INK;
            }
            if (mu_button(ctx, LAYER_NAME[l])) A.layer = l;
            ctx->style->colors[MU_COLOR_BUTTON] = sb;
            ctx->style->colors[MU_COLOR_TEXT]   = st;
        }
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
        if (A.layer == L_ACTORS)
            mu_text(ctx, "Layer 3 is not painted. It is where actors and trigger areas are placed; the "
                         "engine draws them. Use the modes below.");
        else if (A.layer == L_GROUND)
            mu_text(ctx, "Ground is opaque. Anything transparent here shows as black, because there is "
                         "nothing underneath it.");
        else
            mu_text(ctx, "This layer is sparse: only the cells you paint cost anything in the cart.");
    }

    if (mu_header_ex(ctx, "Painting", MU_OPT_EXPANDED)) {
        static const char *MODES[3] = { "Tiles", "Actors", "Triggers" };
        A.place_mode = choice(ctx, MODES, 3, A.place_mode, 3);
        if (A.place_mode == 0) {
            char s[120];
            if (A.brush_tx < 0) snprintf(s, sizeof s, "Brush: eraser");
            else snprintf(s, sizeof s, "Brush: tile %d, %d at %dx%d", A.brush_tx, A.brush_ty, A.scale, A.scale);
            mu_label(ctx, s);
            mu_layout_row(ctx, 2, (int[]){ -1, -1 }, 0);
            if (mu_button(ctx, "Pick on Tileset tab")) A.tab = TAB_TILESET;
            if (mu_button(ctx, A.brush_tx < 0 ? "Use tile" : "Use eraser"))
                A.brush_tx = A.brush_tx < 0 ? 0 : -1;
            mu_layout_row(ctx, 1, (int[]){ -1 }, 0);

            mu_label(ctx, "Autotile brush");
            mu_layout_row(ctx, 2, (int[]){ -1, -1 }, 0);
            {
                mu_Color sb = ctx->style->colors[MU_COLOR_BUTTON], st = ctx->style->colors[MU_COLOR_TEXT];
                if (!A.brush_auto) { ctx->style->colors[MU_COLOR_BUTTON] = MINT;
                                     ctx->style->colors[MU_COLOR_TEXT] = INK; }
                if (mu_button(ctx, "plain tile")) A.brush_auto = 0;
                ctx->style->colors[MU_COLOR_BUTTON] = sb; ctx->style->colors[MU_COLOR_TEXT] = st;
            }
            for (int i = 0; i < MAX_AUTO; i++) {
                if (!A.p.autoset[i].used) continue;
                mu_Color sb = ctx->style->colors[MU_COLOR_BUTTON], st = ctx->style->colors[MU_COLOR_TEXT];
                if (A.brush_auto == i + 1) { ctx->style->colors[MU_COLOR_BUTTON] = MINT;
                                             ctx->style->colors[MU_COLOR_TEXT] = INK; }
                mu_push_id(ctx, &i, sizeof i);
                if (mu_button(ctx, A.p.autoset[i].name)) A.brush_auto = i + 1;
                mu_pop_id(ctx);
                ctx->style->colors[MU_COLOR_BUTTON] = sb; ctx->style->colors[MU_COLOR_TEXT] = st;
            }
            mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
            if (A.brush_auto)
                mu_text(ctx, "Painting terrain. Each cell picks its own picture, and its neighbours redraw "
                             "themselves to match.");

            int_row(ctx, "Painted palette", &A.paint_pal, 0, MB_NUM_PALETTES - 1);
            char pn[80];
            snprintf(pn, sizeof pn, "   %02d  %s", A.paint_pal, mb_palette_name(A.paint_pal));
            mu_label(ctx, pn);
        } else if (A.place_mode == 1) {
            char s[90];
            snprintf(s, sizeof s, "Placing: %s", A.p.actor[A.cur_actor].used
                     ? A.p.actor[A.cur_actor].name : "(no actor defined)");
            mu_label(ctx, s);
            mu_text(ctx, "Click the map to drop one. Define actors on the Actors tab.");
            if (mu_button(ctx, "Go to Actors")) A.tab = TAB_ACTORS;
        } else {
            char s[90];
            snprintf(s, sizeof s, "Placing: %s", A.p.trigger[A.cur_trig].used
                     ? A.p.trigger[A.cur_trig].name : "(no trigger defined)");
            mu_label(ctx, s);
            mu_text(ctx, "Click the map to drop a 1x1 trigger area. Define triggers on the Triggers tab.");
            if (mu_button(ctx, "Go to Triggers")) A.tab = TAB_TRIGGERS;
        }
    }

    if (mu_header_ex(ctx, "View", MU_OPT_EXPANDED)) {
        int_row(ctx, "Zoom", &A.map_zoom, 1, 8);
        mu_layout_row(ctx, 2, (int[]){ -1, -1 }, 0);
        if (mu_button(ctx, A.show_grid ? "Grid on" : "Grid off")) A.show_grid = !A.show_grid;
        if (mu_button(ctx, "Centre")) { A.map_ox = A.map_oy = 0; }
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
        char s[130];
        int filled = 0;
        for (int l = 0; l < L_COUNT; l++)
            for (int y = 0; y < MAP_H; y++)
                for (int x = 0; x < MAP_W; x++) if (A.p.map[l][y][x].tile) filled++;
        snprintf(s, sizeof s, "%d cells painted\n%d actors, %d trigger areas placed",
                 filled, A.p.nplaced, A.p.nptrig);
        mu_text(ctx, s);
        if (mu_button(ctx, "Clear this layer")) {
            memset(A.p.map[A.layer], 0, sizeof A.p.map[A.layer]);
            moonstudio_map_changed();
        }
    }
    mu_end_window(ctx);
}

static SDL_Rect map_dst(int win_w, int win_h)
{
    SDL_Rect area = canvas_area(win_w, win_h);
    int z = A.map_zoom;
    SDL_Rect dst = { area.x + A.map_ox, area.y + A.map_oy, MAP_W * 8 * z, MAP_H * 8 * z };
    return dst;
}

void canvas_map(SDL_Renderer *r, int win_w, int win_h)
{
    SDL_Rect area = canvas_area(win_w, win_h);
    SDL_SetRenderDrawColor(r, 10, 14, 11, 255);
    SDL_RenderFillRect(r, &area);
    SDL_SetRenderDrawColor(r, 60, 92, 62, 255);
    SDL_RenderDrawRect(r, &area);
    if (!A.p.shade) return;
    if (map_dirty) rebuild_map_texture(r);

    SDL_RenderSetClipRect(r, &area);
    SDL_Rect dst = map_dst(win_w, win_h);
    int z = A.map_zoom;

    SDL_SetRenderDrawColor(r, 16, 21, 17, 255);
    SDL_RenderFillRect(r, &dst);
    if (map_tex) SDL_RenderCopy(r, map_tex, NULL, &dst);

    if (A.show_grid) {
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r, 255, 255, 255, 14);
        for (int x = 0; x <= MAP_W; x++)
            SDL_RenderDrawLine(r, dst.x + x * 8 * z, dst.y, dst.x + x * 8 * z, dst.y + dst.h);
        for (int y = 0; y <= MAP_H; y++)
            SDL_RenderDrawLine(r, dst.x, dst.y + y * 8 * z, dst.x + dst.w, dst.y + y * 8 * z);
        if (A.scale == 16) {
            SDL_SetRenderDrawColor(r, 255, 255, 255, 34);
            for (int x = 0; x <= MAP_W; x += 2)
                SDL_RenderDrawLine(r, dst.x + x * 8 * z, dst.y, dst.x + x * 8 * z, dst.y + dst.h);
            for (int y = 0; y <= MAP_H; y += 2)
                SDL_RenderDrawLine(r, dst.x, dst.y + y * 8 * z, dst.x + dst.w, dst.y + y * 8 * z);
        }
    }

    /* actors and trigger areas sit on top, since the engine draws them above the ground */
    for (int i = 0; i < A.p.nplaced; i++) {
        placed_t *q = &A.p.placed[i];
        actor_t *a = &A.p.actor[q->actor];
        if (!a->used) continue;
        SDL_Rect b = { dst.x + q->x * 8 * z, dst.y + q->y * 8 * z, a->w * 8 * z, a->h * 8 * z };
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r, 232, 148, 90, 70);
        SDL_RenderFillRect(r, &b);
        SDL_SetRenderDrawColor(r, 232, 148, 90, 230);
        SDL_RenderDrawRect(r, &b);
    }
    for (int i = 0; i < A.p.nptrig; i++) {
        placedtrig_t *q = &A.p.ptrig[i];
        SDL_Rect b = { dst.x + q->x * 8 * z, dst.y + q->y * 8 * z, q->w * 8 * z, q->h * 8 * z };
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r, 201, 167, 240, 60);
        SDL_RenderFillRect(r, &b);
        SDL_SetRenderDrawColor(r, 201, 167, 240, 220);
        SDL_RenderDrawRect(r, &b);
    }

    /* the screen the player will actually see, so a room can be composed to fit it */
    SDL_SetRenderDrawColor(r, 199, 249, 195, 120);
    SDL_Rect v = { dst.x, dst.y, SCREEN_W * z, SCREEN_H * z };
    SDL_RenderDrawRect(r, &v);
    SDL_RenderSetClipRect(r, NULL);
}

/* ---- 3. Actors --------------------------------------------------------------------------------------- */
void tab_actors(mu_Context *ctx, int w, int h)
{
    panel_begin(ctx, "Actors", w, h);
    project_t *p = &A.p;

    if (mu_header_ex(ctx, "The cast", MU_OPT_EXPANDED)) {
        mu_layout_row(ctx, 3, (int[]){ -1, -1, -1 }, 0);
        for (int i = 0; i < MAX_ACTORS; i++) {
            if (!p->actor[i].used) continue;
            mu_Color sb = ctx->style->colors[MU_COLOR_BUTTON], st = ctx->style->colors[MU_COLOR_TEXT];
            if (A.cur_actor == i) {
                ctx->style->colors[MU_COLOR_BUTTON] = MINT;
                ctx->style->colors[MU_COLOR_TEXT]   = INK;
            }
            if (mu_button(ctx, p->actor[i].name)) A.cur_actor = i;
            ctx->style->colors[MU_COLOR_BUTTON] = sb;
            ctx->style->colors[MU_COLOR_TEXT]   = st;
        }
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
        if (mu_button(ctx, "New actor")) {
            for (int i = 0; i < MAX_ACTORS; i++)
                if (!p->actor[i].used) {
                    memset(&p->actor[i], 0, sizeof p->actor[i]);
                    p->actor[i].used = 1; p->actor[i].w = p->actor[i].h = 2;
                    p->actor[i].hp = 3; p->actor[i].move_speed = 8; p->actor[i].move_range = 4;
                    p->actor[i].solid = 1;
                    snprintf(p->actor[i].name, sizeof p->actor[i].name, "actor %d", i);
                    A.cur_actor = i; A.dirty = 1;
                    break;
                }
        }
    }

    actor_t *a = &p->actor[A.cur_actor];
    if (!a->used) {
        mu_text(ctx, "No actor selected. Make one above.\n\nActors are everything that is not a tile: "
                     "zombies, survivors, bosses, signs, pickups. Define one here, then drop copies of it "
                     "on the Map tab.");
        mu_end_window(ctx);
        return;
    }

    if (mu_header_ex(ctx, "This actor", MU_OPT_EXPANDED)) {
        text_row(ctx, "Name", a->name, sizeof a->name);
        int_row(ctx, "Width in tiles", &a->w, 1, 8);
        int_row(ctx, "Height in tiles", &a->h, 1, 8);
        int_row(ctx, "Palette", &a->pal, 0, MB_NUM_PALETTES - 1);
        char pn[80]; snprintf(pn, sizeof pn, "   %02d  %s", a->pal, mb_palette_name(a->pal));
        mu_label(ctx, pn);
        int_row(ctx, "Health", &a->hp, 0, 50);
        int_row(ctx, "Damage on touch", &a->damage, 0, 20);
        mu_layout_row(ctx, 2, (int[]){ 150, -1 }, 0);
        mu_label(ctx, "Blocks the player");
        if (mu_button(ctx, a->solid ? "yes" : "no")) { a->solid = !a->solid; A.dirty = 1; }
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
    }

    if (mu_header_ex(ctx, "How it moves", MU_OPT_EXPANDED)) {
        int m = choice(ctx, MOVE_NAME, MOVE_COUNT, a->move, 2);
        if (m != a->move) { a->move = m; A.dirty = 1; }
        if (a->move != MOVE_STILL) {
            int_row(ctx, "How far (tiles)", &a->move_range, 1, 32);
            int_row(ctx, "Ticks a step", &a->move_speed, 1, 60);
        }
    }

    if (mu_header_ex(ctx, "Animations", MU_OPT_EXPANDED)) {
        for (int k = 0; k < a->nanims; k++) {
            mu_layout_row(ctx, 2, (int[]){ -1, 56 }, 0);
            mu_Color sb = ctx->style->colors[MU_COLOR_BUTTON];
            if (A.cur_anim == k) ctx->style->colors[MU_COLOR_BUTTON] = MINT;
            char s[64]; snprintf(s, sizeof s, "%s  (%d frames)", a->anim[k].name, a->anim[k].nframes);
            if (mu_button(ctx, s)) A.cur_anim = k;
            ctx->style->colors[MU_COLOR_BUTTON] = sb;
            mu_push_id(ctx, &k, sizeof k);
            if (mu_button(ctx, "remove")) {
                for (int j = k; j < a->nanims - 1; j++) a->anim[j] = a->anim[j + 1];
                a->nanims--; A.dirty = 1;
                mu_pop_id(ctx);
                break;
            }
            mu_pop_id(ctx);
        }
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
        if (a->nanims < MAX_ANIMS && mu_button(ctx, "New animation")) {
            anim_t *an = &a->anim[a->nanims];
            memset(an, 0, sizeof *an);
            snprintf(an->name, sizeof an->name, "anim %d", a->nanims);
            an->speed = 8; an->nframes = 0;
            for (int i = 0; i < MAX_FRAMES; i++) an->frame[i] = -1;
            A.cur_anim = a->nanims++; A.dirty = 1;
        }

        if (A.cur_anim < a->nanims) {
            anim_t *an = &a->anim[A.cur_anim];
            text_row(ctx, "Animation name", an->name, sizeof an->name);
            int_row(ctx, "Ticks a frame", &an->speed, 1, 60);
            mu_text(ctx, "Frames come from the sheet. Pick a cell on the Tileset tab, then add it.");
            mu_layout_row(ctx, 2, (int[]){ -1, -1 }, 0);
            if (mu_button(ctx, "Add selected cell")) {
                if (A.sel_x < 0) note("Pick a cell on the Tileset tab first.");
                else if (an->nframes >= MAX_FRAMES) note("That animation is full at %d frames.", MAX_FRAMES);
                else {
                    int step = A.scale / 8;
                    an->frame[an->nframes++] = (A.sel_y * step) * MAX_TILES + (A.sel_x * step);
                    A.dirty = 1;
                }
            }
            if (mu_button(ctx, "Remove last") && an->nframes > 0) { an->nframes--; A.dirty = 1; }
            mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
        }
    }
    mu_end_window(ctx);
}

void canvas_actors(SDL_Renderer *r, int win_w, int win_h)
{
    SDL_Rect area = canvas_area(win_w, win_h);
    SDL_SetRenderDrawColor(r, 16, 21, 17, 255);
    SDL_RenderFillRect(r, &area);
    SDL_SetRenderDrawColor(r, 60, 92, 62, 255);
    SDL_RenderDrawRect(r, &area);
    actor_t *a = &A.p.actor[A.cur_actor];
    if (!A.p.shade || !a->used) return;
    SDL_RenderSetClipRect(r, &area);

    /* the chosen animation, playing, at the size it will be in the game and then much larger */
    anim_t *an = (A.cur_anim < a->nanims) ? &a->anim[A.cur_anim] : NULL;
    int frame = 0;
    if (an && an->nframes > 0) {
        int t = (int)(SDL_GetTicks() / 16);
        frame = an->frame[(t / (an->speed ? an->speed : 8)) % an->nframes];
    }
    int tx = frame % MAX_TILES, ty = frame / MAX_TILES;

    int big = 8;
    int cx = area.x + area.w / 2 - a->w * 8 * big / 2;
    int cy = area.y + area.h / 2 - a->h * 8 * big / 2;
    SDL_SetRenderDrawColor(r, 24, 32, 26, 255);
    SDL_Rect pad = { cx - 12, cy - 12, a->w * 8 * big + 24, a->h * 8 * big + 24 };
    SDL_RenderFillRect(r, &pad);
    if (an && an->nframes > 0) draw_sheet_block(r, tx, ty, a->w, a->h, cx, cy, big, a->pal);

    /* and at life size beside it, because an actor that reads at 8x may be mush at 1x */
    int sx = area.x + 24, sy = area.y + 24;
    SDL_SetRenderDrawColor(r, 24, 32, 26, 255);
    SDL_Rect pad2 = { sx - 6, sy - 6, a->w * 8 * 3 + 12, a->h * 8 * 3 + 12 };
    SDL_RenderFillRect(r, &pad2);
    if (an && an->nframes > 0) draw_sheet_block(r, tx, ty, a->w, a->h, sx, sy, 3, a->pal);
    SDL_RenderSetClipRect(r, NULL);
}

/* ---- 4. Triggers ------------------------------------------------------------------------------------- */
void tab_triggers(mu_Context *ctx, int w, int h)
{
    panel_begin(ctx, "Triggers", w, h);
    project_t *p = &A.p;

    if (mu_header_ex(ctx, "Triggers", MU_OPT_EXPANDED)) {
        mu_layout_row(ctx, 2, (int[]){ -1, -1 }, 0);
        for (int i = 0; i < MAX_TRIGGERS; i++) {
            if (!p->trigger[i].used) continue;
            mu_Color sb = ctx->style->colors[MU_COLOR_BUTTON], st = ctx->style->colors[MU_COLOR_TEXT];
            if (A.cur_trig == i) {
                ctx->style->colors[MU_COLOR_BUTTON] = MINT;
                ctx->style->colors[MU_COLOR_TEXT]   = INK;
            }
            if (mu_button(ctx, p->trigger[i].name)) A.cur_trig = i;
            ctx->style->colors[MU_COLOR_BUTTON] = sb;
            ctx->style->colors[MU_COLOR_TEXT]   = st;
        }
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
        if (mu_button(ctx, "New trigger")) {
            for (int i = 0; i < MAX_TRIGGERS; i++)
                if (!p->trigger[i].used) {
                    memset(&p->trigger[i], 0, sizeof p->trigger[i]);
                    p->trigger[i].used = 1;
                    snprintf(p->trigger[i].name, sizeof p->trigger[i].name, "trigger %d", i);
                    A.cur_trig = i; A.dirty = 1;
                    break;
                }
        }
    }

    trigger_t *t = &p->trigger[A.cur_trig];
    if (!t->used) {
        mu_text(ctx, "No trigger selected.\n\nA trigger is a thing that happens when something else does. "
                     "Define it here; drop it on the map from the Map tab, with the Triggers mode.");
        mu_end_window(ctx);
        return;
    }

    if (mu_header_ex(ctx, "When", MU_OPT_EXPANDED)) {
        text_row(ctx, "Name", t->name, sizeof t->name);
        int wn = choice(ctx, WHEN_NAME, WHEN_COUNT, t->when, 2);
        if (wn != t->when) { t->when = wn; A.dirty = 1; }
        mu_layout_row(ctx, 2, (int[]){ 150, -1 }, 0);
        mu_label(ctx, "Only once");
        if (mu_button(ctx, t->once ? "yes" : "no")) { t->once = !t->once; A.dirty = 1; }
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
    }

    if (mu_header_ex(ctx, "Then", MU_OPT_EXPANDED)) {
        for (int k = 0; k < t->nact; k++) {
            action_t *act = &t->act[k];
            char hdr[60]; snprintf(hdr, sizeof hdr, "%d. %s", k + 1, DO_NAME[act->kind]);
            mu_label(ctx, hdr);
            mu_push_id(ctx, &k, sizeof k);
            int kind = choice(ctx, DO_NAME, DO_COUNT, act->kind, 3);
            if (kind != act->kind) { act->kind = kind; A.dirty = 1; }
            if (act->kind == DO_TEXT || 0)
                text_row(ctx, "Words", act->text, sizeof act->text);
            else if (act->kind == DO_WARP) {
                int_row(ctx, "To tile x", &act->a, 0, MAP_W - 1);
                int_row(ctx, "To tile y", &act->b, 0, MAP_H - 1);
            } else if (act->kind != DO_NOTHING) {
                int_row(ctx, "Value", &act->a, 0, 64);
            }
            if (mu_button(ctx, "Remove this step")) {
                for (int j = k; j < t->nact - 1; j++) t->act[j] = t->act[j + 1];
                t->nact--; A.dirty = 1;
                mu_pop_id(ctx);
                break;
            }
            mu_pop_id(ctx);
        }
        if (t->nact < MAX_ACTIONS && mu_button(ctx, "Add a step")) {
            memset(&t->act[t->nact], 0, sizeof t->act[0]);
            t->nact++; A.dirty = 1;
        }
    }

    if (mu_header_ex(ctx, "Where it is", MU_OPT_EXPANDED)) {
        int n = 0;
        for (int i = 0; i < p->nptrig; i++) if (p->ptrig[i].trig == A.cur_trig) n++;
        char s[120];
        snprintf(s, sizeof s, "Placed %d time%s on the map.", n, n == 1 ? "" : "s");
        mu_text(ctx, s);
        if (mu_button(ctx, "Place on the map")) { A.tab = TAB_MAP; A.place_mode = 2; }
    }
    mu_end_window(ctx);
}

/* ---- 5. UI ------------------------------------------------------------------------------------------- */
void tab_ui(mu_Context *ctx, int w, int h)
{
    panel_begin(ctx, "UI", w, h);
    project_t *p = &A.p;

    mu_text(ctx, "The screen is 160 x 120. Drag elements on the preview; they snap to 8 px, because 120 "
                 "does not divide by 16 and a 16 px grid would not reach the bottom edge.");

    if (mu_header_ex(ctx, "Elements", MU_OPT_EXPANDED)) {
        mu_layout_row(ctx, 2, (int[]){ -1, -1 }, 0);
        for (int i = 0; i < MAX_UI; i++) {
            if (!p->ui[i].used) continue;
            mu_Color sb = ctx->style->colors[MU_COLOR_BUTTON], st = ctx->style->colors[MU_COLOR_TEXT];
            if (A.cur_ui == i) {
                ctx->style->colors[MU_COLOR_BUTTON] = MINT;
                ctx->style->colors[MU_COLOR_TEXT]   = INK;
            }
            if (mu_button(ctx, p->ui[i].name)) A.cur_ui = i;
            ctx->style->colors[MU_COLOR_BUTTON] = sb;
            ctx->style->colors[MU_COLOR_TEXT]   = st;
        }
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
        if (mu_button(ctx, "New element")) {
            for (int i = 0; i < MAX_UI; i++)
                if (!p->ui[i].used) {
                    memset(&p->ui[i], 0, sizeof p->ui[i]);
                    p->ui[i].used = 1; p->ui[i].x = 8; p->ui[i].y = 8;
                    p->ui[i].w = 32; p->ui[i].h = 8; p->ui[i].tile = -1;
                    snprintf(p->ui[i].name, sizeof p->ui[i].name, "ui %d", i);
                    snprintf(p->ui[i].text, sizeof p->ui[i].text, "HP");
                    A.cur_ui = i; A.dirty = 1;
                    break;
                }
        }
    }

    uielem_t *u = &p->ui[A.cur_ui];
    if (!u->used) { mu_text(ctx, "No element selected."); mu_end_window(ctx); return; }

    if (mu_header_ex(ctx, "This element", MU_OPT_EXPANDED)) {
        text_row(ctx, "Name", u->name, sizeof u->name);
        int k = choice(ctx, UI_KIND_NAME, UI_KIND_COUNT, u->kind, 2);
        if (k != u->kind) { u->kind = k; A.dirty = 1; }
        int_row(ctx, "x", &u->x, 0, SCREEN_W - 8);
        int_row(ctx, "y", &u->y, 0, SCREEN_H - 8);
        int_row(ctx, "width", &u->w, 8, SCREEN_W);
        int_row(ctx, "height", &u->h, 8, SCREEN_H);
        if (u->kind == UI_TEXT || u->kind == UI_COUNTER) text_row(ctx, "Words", u->text, sizeof u->text);
        if (u->kind == UI_SPRITE) {
            mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
            if (mu_button(ctx, "Use the cell picked on the Tileset tab")) {
                if (A.sel_x < 0) note("Pick a cell on the Tileset tab first.");
                else { int st = A.scale / 8; u->tile = (A.sel_y * st) * MAX_TILES + (A.sel_x * st); A.dirty = 1; }
            }
        }
        int_row(ctx, "Palette", &u->pal, 0, MB_NUM_PALETTES - 1);
        mu_label(ctx, "Shown");
        int sh = choice(ctx, SHOW_NAME, SHOW_COUNT, u->show, 2);
        if (sh != u->show) { u->show = sh; A.dirty = 1; }
        if (mu_button(ctx, "Delete this element")) { u->used = 0; A.dirty = 1; }
    }
    mu_end_window(ctx);
}

void canvas_ui(SDL_Renderer *r, int win_w, int win_h)
{
    SDL_Rect area = canvas_area(win_w, win_h);
    SDL_SetRenderDrawColor(r, 16, 21, 17, 255);
    SDL_RenderFillRect(r, &area);
    SDL_SetRenderDrawColor(r, 60, 92, 62, 255);
    SDL_RenderDrawRect(r, &area);
    SDL_RenderSetClipRect(r, &area);

    int z = 4;
    while (SCREEN_W * (z + 1) < area.w - 40 && SCREEN_H * (z + 1) < area.h - 40) z++;
    int ox = area.x + (area.w - SCREEN_W * z) / 2, oy = area.y + (area.h - SCREEN_H * z) / 2;

    uint8_t lib[MB_NUM_COLORS][3];
    mb_library_rgb(lib);
    const uint8_t *bg = lib[A.pal * MB_PAL_COLORS];
    SDL_SetRenderDrawColor(r, bg[0], bg[1], bg[2], 255);
    SDL_Rect screen = { ox, oy, SCREEN_W * z, SCREEN_H * z };
    SDL_RenderFillRect(r, &screen);

    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 16);
    for (int x = 0; x <= SCREEN_W; x += 8) SDL_RenderDrawLine(r, ox + x*z, oy, ox + x*z, oy + SCREEN_H*z);
    for (int y = 0; y <= SCREEN_H; y += 8) SDL_RenderDrawLine(r, ox, oy + y*z, ox + SCREEN_W*z, oy + y*z);

    for (int i = 0; i < MAX_UI; i++) {
        uielem_t *u = &A.p.ui[i];
        if (!u->used) continue;
        SDL_Rect b = { ox + u->x * z, oy + u->y * z, u->w * z, u->h * z };
        if (u->kind == UI_SPRITE && u->tile >= 0) {
            draw_sheet_block(r, u->tile % MAX_TILES, u->tile / MAX_TILES,
                             u->w / 8 > 0 ? u->w / 8 : 1, u->h / 8 > 0 ? u->h / 8 : 1, b.x, b.y, z, u->pal);
        } else {
            const uint8_t *c = lib[u->pal * MB_PAL_COLORS + 2];
            SDL_SetRenderDrawColor(r, c[0], c[1], c[2], 160);
            SDL_RenderFillRect(r, &b);
        }
        SDL_SetRenderDrawColor(r, 199, 249, 195, i == A.cur_ui ? 255 : 90);
        SDL_RenderDrawRect(r, &b);
    }

    SDL_SetRenderDrawColor(r, 199, 249, 195, 200);
    SDL_RenderDrawRect(r, &screen);
    SDL_RenderSetClipRect(r, NULL);
}

/* ---- 6 & 7. Sound and Music -------------------------------------------------------------------------- */
/* Auditioning goes through the console's own mixer rather than something that sounds nearly right: the
 * editor builds a one-sound cart in memory, loads it into a real mb_t and renders its audio. What you hear
 * here is exactly what the hardware will play, including the instrument bank's quirks. */
#include "mb_pack.h"
#include "mb_sound.h"
#include "mb_soundbank.h"

/* the bank's own names, so the editor never invents an instrument the console does not have */
static const char *inst_name(int n)
{
    const mb_soundbank_t *bk = mb_soundbank_get();
    if (!bk || n < 0 || n >= bk->n_instruments || !bk->inst[n].n_zones) return "(none)";
    return bk->inst[n].name;
}

static mb_t *audition;
static SDL_AudioDeviceID audio_dev;
static SDL_mutex *audio_lock;

static void au_lock(void *u)   { (void)u; if (audio_lock) SDL_LockMutex(audio_lock); }
static void au_unlock(void *u) { (void)u; if (audio_lock) SDL_UnlockMutex(audio_lock); }

static void audio_cb(void *user, Uint8 *stream, int len)
{
    (void)user;
    int16_t *out = (int16_t *)stream;
    int n = len / 2;
    SDL_LockMutex(audio_lock);
    if (audition) mb_audio_render(audition, out, n);
    else memset(out, 0, (size_t)len);
    SDL_UnlockMutex(audio_lock);
}

static const char *NOTE_NAME[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };

static void note_text(char *buf, size_t cap, int n)
{
    if (n < 0) { snprintf(buf, cap, "--"); return; }
    snprintf(buf, cap, "%s%d", NOTE_NAME[n % 12], n / 12 + 1);
}

/* write the steps as the console's own sfx.txt syntax */
static void steps_to_text(char *out, size_t cap, int inst, int speed, const step_t *s, int n)
{
    size_t k = (size_t)snprintf(out, cap, "sfx 0 inst=%d speed=%d\n  ", inst, speed > 0 ? speed : 4);
    for (int i = 0; i < n && k < cap - 24; i++) {
        if (s[i].note < 0) { k += (size_t)snprintf(out + k, cap - k, "- "); continue; }
        char nb[8]; note_text(nb, sizeof nb, s[i].note);
        k += (size_t)snprintf(out + k, cap - k, "%s:%d", nb, s[i].vol ? s[i].vol : 10);
        if (s[i].fx) k += (size_t)snprintf(out + k, cap - k, ":%s", FX_NAME[s[i].fx]);
        k += (size_t)snprintf(out + k, cap - k, " ");
    }
    snprintf(out + k, cap - k, "\n");
}

static void audition_steps(int inst, int speed, const step_t *s, int n)
{
    char sfxtxt[4096];
    steps_to_text(sfxtxt, sizeof sfxtxt, inst, speed, s, n);

    static const char *MAIN =
        "function _init() sfx(0) end\nfunction _update() end\nfunction _draw() cls(1) end\n";
    mb_pack_file_t files[3];
    files[0].name = "main.lua";  files[0].data = (const uint8_t *)MAIN;   files[0].len = strlen(MAIN);
    files[1].name = "sfx.txt";   files[1].data = (const uint8_t *)sfxtxt; files[1].len = strlen(sfxtxt);
    files[2].name = "meta.txt";  files[2].data = (const uint8_t *)"title: audition\nid: moonstudio-audition\n";
    files[2].len = strlen((const char *)files[2].data);

    uint8_t *blob = NULL; size_t blen = 0; char msg[256] = { 0 };
    if (!mb_pack_build(files, 3, &blob, &blen, msg, sizeof msg)) { note("Could not build: %s", msg); return; }

    mb_host_t host; memset(&host, 0, sizeof host);
    host.audio_lock = au_lock; host.audio_unlock = au_unlock;
    mb_t *m = mb_new(&host);
    char err[256] = { 0 };
    if (!m || !mb_load_cart(m, blob, blen, err, sizeof err)) {
        note("Could not load: %s", err);
        if (m) mb_free(m);
        free(blob);
        return;
    }
    free(blob);
    mb_tick(m, 0);                                    /* _init runs, which fires the sound */

    SDL_LockMutex(audio_lock);
    mb_t *old = audition;
    audition = m;
    SDL_UnlockMutex(audio_lock);
    if (old) mb_free(old);
    SDL_PauseAudioDevice(audio_dev, 0);
}

void moonstudio_audio_init(void)
{
    audio_lock = SDL_CreateMutex();
    SDL_AudioSpec want, have;
    memset(&want, 0, sizeof want);
    want.freq = MB_AUDIO_RATE; want.format = AUDIO_S16SYS; want.channels = 1;
    want.samples = 512; want.callback = audio_cb;
    audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
}

void moonstudio_audio_shutdown(void)
{
    if (audio_dev) SDL_CloseAudioDevice(audio_dev);
    SDL_LockMutex(audio_lock);
    if (audition) { mb_free(audition); audition = NULL; }
    SDL_UnlockMutex(audio_lock);
    if (audio_lock) SDL_DestroyMutex(audio_lock);
}

/* one editable row of steps; returns 1 if anything changed */
static int step_grid(mu_Context *ctx, step_t *s, int n, int tag)
{
    int changed = 0;
    mu_push_id(ctx, &tag, sizeof tag);
    for (int row = 0; row < (n + 7) / 8; row++) {
        mu_layout_row(ctx, 8, (int[]){ -1,-1,-1,-1,-1,-1,-1,-1 }, 0);
        for (int c = 0; c < 8; c++) {
            int i = row * 8 + c;
            if (i >= n) { mu_label(ctx, ""); continue; }
            char lab[12]; note_text(lab, sizeof lab, s[i].note);
            mu_push_id(ctx, &i, sizeof i);
            mu_Color sb = ctx->style->colors[MU_COLOR_BUTTON];
            if (s[i].note >= 0) ctx->style->colors[MU_COLOR_BUTTON] = mu_color(40, 70, 44, 255);
            if (mu_button(ctx, lab)) {
                /* click walks up the scale, right-click would be nicer but one button is enough here */
                if (s[i].note < 0) { s[i].note = 36; s[i].vol = 10; }
                else if (s[i].note >= 63) s[i].note = -1;
                else s[i].note += 1;
                changed = 1;
            }
            ctx->style->colors[MU_COLOR_BUTTON] = sb;
            mu_pop_id(ctx);
        }
    }
    mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
    mu_pop_id(ctx);
    return changed;
}

void tab_sound(mu_Context *ctx, int w, int h)
{
    panel_begin(ctx, "Sound", w, h);
    project_t *p = &A.p;

    mu_text(ctx, "Sounds are built from the console's instrument bank. There is no synthesiser and no "
                 "importing audio -- every sound on the Moonboy is one of its own instruments, shaped. "
                 "That is the rule the whole console is built on.");

    if (mu_header_ex(ctx, "Effects", MU_OPT_EXPANDED)) {
        mu_layout_row(ctx, 4, (int[]){ -1,-1,-1,-1 }, 0);
        for (int i = 0; i < MAX_SFX; i++) {
            if (!p->sfx[i].used) continue;
            mu_Color sb = ctx->style->colors[MU_COLOR_BUTTON];
            if (A.cur_sfx == i) sb = sb, ctx->style->colors[MU_COLOR_BUTTON] = mu_color(125,149,222,255);
            char lab[24]; snprintf(lab, sizeof lab, "%d", i);
            mu_push_id(ctx, &i, sizeof i);
            if (mu_button(ctx, lab)) A.cur_sfx = i;
            mu_pop_id(ctx);
            ctx->style->colors[MU_COLOR_BUTTON] = sb;
        }
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
        if (mu_button(ctx, "New effect")) {
            for (int i = 0; i < MAX_SFX; i++)
                if (!p->sfx[i].used) {
                    memset(&p->sfx[i], 0, sizeof p->sfx[i]);
                    p->sfx[i].used = 1; p->sfx[i].speed = 4; p->sfx[i].nsteps = 8;
                    for (int k = 0; k < MAX_STEPS; k++) p->sfx[i].step[k].note = -1;
                    snprintf(p->sfx[i].name, sizeof p->sfx[i].name, "sound %d", i);
                    A.cur_sfx = i; A.dirty = 1;
                    break;
                }
        }
    }

    sfxdef_t *s = &p->sfx[A.cur_sfx];
    if (!s->used) { mu_text(ctx, "No effect selected. Make one above."); mu_end_window(ctx); return; }

    if (mu_header_ex(ctx, "This effect", MU_OPT_EXPANDED)) {
        text_row(ctx, "Name", s->name, sizeof s->name);
        int_row(ctx, "Instrument", &s->instrument, 0, 22);
        char in[80]; snprintf(in, sizeof in, "   %s", inst_name(s->instrument));
        mu_label(ctx, in);
        int_row(ctx, "Ticks a step", &s->speed, 1, 32);
        int_row(ctx, "Steps", &s->nsteps, 1, MAX_STEPS);
        mu_text(ctx, "Click a step to raise its note; past the top it goes back to a rest.");
        if (step_grid(ctx, s->step, s->nsteps, 1)) A.dirty = 1;
        if (mu_button(ctx, "Play it")) audition_steps(s->instrument, s->speed, s->step, s->nsteps);
    }
    mu_end_window(ctx);
}

void tab_music(mu_Context *ctx, int w, int h)
{
    panel_begin(ctx, "Music", w, h);
    project_t *p = &A.p;

    mu_text(ctx, "Four lanes play at once, each with its own instrument from the bank. A pattern is up to "
                 "32 steps; songs are built by chaining patterns.");

    if (mu_header_ex(ctx, "Patterns", MU_OPT_EXPANDED)) {
        mu_layout_row(ctx, 4, (int[]){ -1,-1,-1,-1 }, 0);
        for (int i = 0; i < MAX_PATTERNS; i++) {
            if (!p->pat[i].used) continue;
            mu_Color sb = ctx->style->colors[MU_COLOR_BUTTON];
            if (A.cur_pat == i) ctx->style->colors[MU_COLOR_BUTTON] = mu_color(125,149,222,255);
            char lab[24]; snprintf(lab, sizeof lab, "%d", i);
            mu_push_id(ctx, &i, sizeof i);
            if (mu_button(ctx, lab)) A.cur_pat = i;
            mu_pop_id(ctx);
            ctx->style->colors[MU_COLOR_BUTTON] = sb;
        }
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
        if (mu_button(ctx, "New pattern")) {
            for (int i = 0; i < MAX_PATTERNS; i++)
                if (!p->pat[i].used) {
                    memset(&p->pat[i], 0, sizeof p->pat[i]);
                    p->pat[i].used = 1; p->pat[i].speed = 8; p->pat[i].nsteps = 16;
                    for (int l = 0; l < 4; l++)
                        for (int k = 0; k < MAX_STEPS; k++) p->pat[i].lane[l][k].note = -1;
                    snprintf(p->pat[i].name, sizeof p->pat[i].name, "pattern %d", i);
                    A.cur_pat = i; A.dirty = 1;
                    break;
                }
        }
    }

    pattern_t *q = &p->pat[A.cur_pat];
    if (!q->used) { mu_text(ctx, "No pattern selected. Make one above."); mu_end_window(ctx); return; }

    if (mu_header_ex(ctx, "This pattern", MU_OPT_EXPANDED)) {
        text_row(ctx, "Name", q->name, sizeof q->name);
        int_row(ctx, "Ticks a step", &q->speed, 1, 32);
        int_row(ctx, "Steps", &q->nsteps, 1, MAX_STEPS);
    }

    for (int l = 0; l < 4; l++) {
        char hdr[40]; snprintf(hdr, sizeof hdr, "Lane %d", l + 1);
        if (mu_header_ex(ctx, hdr, l == 0 ? MU_OPT_EXPANDED : 0)) {
            mu_push_id(ctx, &l, sizeof l);
            int_row(ctx, "Instrument", &q->instrument[l], 0, 22);
            char in[80]; snprintf(in, sizeof in, "   %s", inst_name(q->instrument[l]));
            mu_label(ctx, in);
            if (step_grid(ctx, q->lane[l], q->nsteps, 100 + l)) A.dirty = 1;
            if (mu_button(ctx, "Play this lane"))
                audition_steps(q->instrument[l], q->speed, q->lane[l], q->nsteps);
            mu_pop_id(ctx);
        }
    }
    mu_end_window(ctx);
}

/* ---- clicking on a canvas ---------------------------------------------------------------------------- */
void click_canvas(int mx, int my, int win_w, int win_h, int down)
{
    SDL_Rect area = canvas_area(win_w, win_h);
    if (mx < area.x || my < area.y || mx >= area.x + area.w || my >= area.y + area.h) return;

    if (A.tab == TAB_TILESET) {
        if (!A.p.shade || down != 1) return;
        int z = A.zoom;
        int ox = area.x + (area.w - A.p.px_w * z) / 2, oy = area.y + (area.h - A.p.px_h * z) / 2;
        if (ox < area.x) ox = area.x;
        if (oy < area.y) oy = area.y;
        int px = (mx - ox) / z, py = (my - oy) / z;
        if (px < 0 || py < 0 || px >= A.p.px_w || py >= A.p.px_h) return;
        A.sel_x = px / A.scale; A.sel_y = py / A.scale;
        int step = A.scale / 8;
        A.brush_tx = A.sel_x * step; A.brush_ty = A.sel_y * step;    /* picking also loads the brush */
        return;
    }

    if (A.tab == TAB_MAP) {
        if (!A.p.shade) return;
        int z = A.map_zoom;
        SDL_Rect dst = { area.x + A.map_ox, area.y + A.map_oy, MAP_W * 8 * z, MAP_H * 8 * z };
        int cx = (mx - dst.x) / (8 * z), cy = (my - dst.y) / (8 * z);
        if (cx < 0 || cy < 0 || cx >= MAP_W || cy >= MAP_H) return;

        if (A.place_mode == 1) {
            if (down != 1 || !A.p.actor[A.cur_actor].used) return;
            if (A.p.nplaced >= MAX_PLACED) { note("No room for more actors on this map."); return; }
            A.p.placed[A.p.nplaced].actor = A.cur_actor;
            A.p.placed[A.p.nplaced].x = cx; A.p.placed[A.p.nplaced].y = cy;
            A.p.placed[A.p.nplaced].anim = 0;
            A.p.nplaced++; A.dirty = 1;
            note("Placed %s at %d, %d", A.p.actor[A.cur_actor].name, cx, cy);
            return;
        }
        if (A.place_mode == 2) {
            if (down != 1 || !A.p.trigger[A.cur_trig].used) return;
            if (A.p.nptrig >= MAX_PLACED) { note("No room for more trigger areas."); return; }
            A.p.ptrig[A.p.nptrig].trig = A.cur_trig;
            A.p.ptrig[A.p.nptrig].x = cx; A.p.ptrig[A.p.nptrig].y = cy;
            A.p.ptrig[A.p.nptrig].w = A.scale / 8; A.p.ptrig[A.p.nptrig].h = A.scale / 8;
            A.p.nptrig++; A.dirty = 1;
            note("Placed %s at %d, %d", A.p.trigger[A.cur_trig].name, cx, cy);
            return;
        }

        if (A.layer == L_ACTORS) { note("Layer 3 is not painted; the engine draws it."); return; }

        /* Painting. At 16x16 one click fills the four 8x8 cells of that block, which is what makes the
         * scale a brush setting rather than a format. */
        int step = A.scale / 8;
        int bx = (cx / step) * step, by = (cy / step) * step;
        for (int j = 0; j < step; j++)
            for (int i = 0; i < step; i++) {
                int tx = bx + i, ty = by + j;
                if (tx >= MAP_W || ty >= MAP_H) continue;
                mapcell_t *c = &A.p.map[A.layer][ty][tx];
                if (A.brush_auto) {              /* terrain: the picture is chosen below, from neighbours */
                    c->autoset = (unsigned char)A.brush_auto;
                    c->pal = (unsigned char)A.paint_pal;
                } else if (A.brush_tx < 0) { c->tile = 0; c->pal = 0; c->autoset = 0; }
                else {
                    c->autoset = 0;
                    int stx = A.brush_tx + i, sty = A.brush_ty + j;
                    if (stx >= A.p.tw || sty >= A.p.th) continue;
                    c->tile = (unsigned short)(sty * MAX_TILES + stx + 1);
                    c->pal = (unsigned char)A.paint_pal;
                }
            }
        /* A painted cell and everything it touches redraw themselves, so a coastline closes up as you go. */
        for (int j = -step; j <= step * 2; j += step)
            for (int i = -step; i <= step * 2; i += step)
                autotile_fix(A.layer, bx + i, by + j);
        moonstudio_map_changed();
        return;
    }

    if (A.tab == TAB_UI) {
        if (down != 1) return;
        int z = 4;
        while (SCREEN_W * (z + 1) < area.w - 40 && SCREEN_H * (z + 1) < area.h - 40) z++;
        int ox = area.x + (area.w - SCREEN_W * z) / 2, oy = area.y + (area.h - SCREEN_H * z) / 2;
        int px = (mx - ox) / z, py = (my - oy) / z;
        if (px < 0 || py < 0 || px >= SCREEN_W || py >= SCREEN_H) return;
        /* pick whatever is under the pointer, else move the current one here */
        for (int i = MAX_UI - 1; i >= 0; i--) {
            uielem_t *u = &A.p.ui[i];
            if (!u->used) continue;
            if (px >= u->x && px < u->x + u->w && py >= u->y && py < u->y + u->h) { A.cur_ui = i; return; }
        }
        uielem_t *u = &A.p.ui[A.cur_ui];
        if (u->used) {
            u->x = (px / 8) * 8; u->y = (py / 8) * 8;      /* snapped to 8, since 120 does not divide by 16 */
            A.dirty = 1;
        }
    }
}
