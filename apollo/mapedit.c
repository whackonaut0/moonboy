/* The tileset tab and the map tab. */
#include "world.h"
#include "sheets.h"
#include "undo.h"
#include "gamedata.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static float sheet_zoom = 3.0f, map_zoom = 2.0f;
static int   sheet_px, sheet_py, map_px, map_py;
static char  msg[256];

static const char *const TOOLS[]  = { "Paint", "Fill", "Rectangle", "Pick", "Erase" };
static const char *const TOOLTIP[] = {
    "Click or drag to lay tiles down.",
    "Floods everything joined to the cell you click.",
    "Press, drag out a box, let go.",
    "Click a cell to make its tile the one you are painting with.",
    "Click or drag to clear cells on this layer."
};

static void draw_tile(SDL_Renderer *r, int tile, ui_rect dst, int alpha, int pal)
{
    if (tile < 0 || tile >= world_tile_count()) return;
    world_draw_tile(r, tile, dst, alpha, pal);
}

/* ================================================================ TILESET */

void tab_tileset(ui_rect area, SDL_Renderer *r)
{
    int sidew = 330;
    ui_panel(ui_r(area.x, area.y, sidew, area.h), "TILESET");
    {
        if (!NSHEET) {
            ui_row1(24); ui_label("No artwork yet.");
            ui_row1(22); ui_label_dim("Drag a PNG from your folder");
            ui_row1(22); ui_label_dim("and drop it on this window.");
        } else {
            ui_row1(22); ui_label_dim("Which sheet are the tiles on?");
            for (int i = 0; i < NSHEET; i++) {
                ui_row1(24);
                ui_rect b = ui_next();
                int on = (W.tileset == i);
                if (on) ui_fill(b, UI_MINT_DIM);
                else if (ui_hover(b)) ui_fill(b, UI_EDGE);
                ui_line_rect(b, on ? UI_MINT : UI_EDGE);
                char lb[96];
                snprintf(lb, sizeof lb, "%s   %d x %d", SHEET[i].name, SHEET[i].cell, SHEET[i].cell);
                ui_draw_text(b.x + 6, b.y + 2, lb, on ? UI_PALE : UI_MINT);
                if (ui_click(b)) { W.tileset = i; W.sel_tile = 0; }
            }
            ui_row1(22); ui_label_dim("Tile size of this sheet");
            {
                int cells[] = { 8, 16, 32, 64 };
                int ws4[] = { 0, 0, 0, 0 };
                ui_row(4, ws4, 26);
                for (int i = 0; i < 4; i++) {
                    char t[8]; snprintf(t, sizeof t, "%d", cells[i]);
                    int on = world_has_sheet() && SHEET[W.tileset].cell == cells[i];
                    if (ui_toggle(t, &on) && world_has_sheet()) { sheet_set_cell(W.tileset, cells[i]); W.sel_tile = 0; }
                }
            }
            ui_row1(20);
            ui_label_dim("%d tiles  (%d across)", world_tile_count(),
                         world_has_sheet() ? SHEET[W.tileset].cols : 0);
            ui_row1(26); ui_palette_field("Preview in", &W.sel_pal);
            ui_space(4);
            {
                char rep[256];
                sheet_report(W.tileset, rep, sizeof rep);
                sheet_t *sh = world_has_sheet() ? &SHEET[W.tileset] : NULL;
                ui_row1(84);
                ui_rect b = ui_next();
                ui_fill(b, UI_SUNK);
                ui_line_rect(b, sh && sh->verdict == IMP_DIRTY ? UI_WARN : UI_MINT_DIM);
                ui_clip(b);
                /* wrap the report over the lines available */
                const char *t = rep; int y = b.y + 3;
                while (*t && y < b.y + b.h - 2) {
                    char line[64]; int n = 0;
                    while (t[n] && n < 36) n++;
                    if (t[n]) { int k = n; while (k > 0 && t[k] != ' ') k--; if (k > 10) n = k; }
                    snprintf(line, sizeof line, "%.*s", n, t);
                    ui_draw_text(b.x + 4, y, line, sh && sh->verdict == IMP_DIRTY ? UI_WARN : UI_MINT_DIM);
                    t += n; while (*t == ' ') t++;
                    y += ui_line_h() - 2;
                }
                ui_clip_off();
            }
        }

        ui_sep();
        ui_row1(24); ui_title("What this tile does");
        if (W.sel_tile >= 0 && W.sel_tile < world_tile_count()) {
            tileflag_t *fl = &W.flag[W.sel_tile];

            ui_row1(26);
            ui_rect pv = ui_next();
            ui_rect box = ui_r(pv.x, pv.y - 14, 48, 48);
            ui_fill(box, UI_SUNK);
            draw_tile(r, W.sel_tile, box, 255, W.sel_pal);
            ui_line_rect(box, UI_MINT);
            ui_draw_text(box.x + 58, pv.y + 2, "tile", UI_MINT_DIM);
            {
                char n[32]; snprintf(n, sizeof n, "#%d", W.sel_tile);
                ui_draw_text(box.x + 58 + 40, pv.y + 2, n, UI_PALE);
            }
            ui_space(26);

            int t = fl->type;
            ui_row1(26);
            if (ui_dropdown("Behaviour", &t, TT_NAME, TT_COUNT)) fl->type = (unsigned char)t;
            ui_row1(34);
            {
                ui_rect h = ui_next();
                ui_clip(h);
                ui_draw_text(h.x, h.y, TT_HELP[fl->type], UI_MINT_DIM);
                ui_clip_off();
            }
            if (fl->type == TT_HURT || fl->type == TT_HEAL || fl->type == TT_DOOR || fl->type == TT_SLOW) {
                int v = fl->value;
                ui_row1(26);
                const char *lbl = fl->type == TT_DOOR ? "Goes to map" :
                                  fl->type == TT_SLOW ? "Speed (per cent)" : "Amount per second";
                if (ui_int(lbl, &v, fl->type == TT_DOOR ? 0 : 0, fl->type == TT_SLOW ? 100 : 999))
                    fl->value = (short)v;
            }
            ui_space(4);
            ui_row1(26); ui_checkbox("Show colours", &W.show_flags);
            ui_row1(22); ui_label_dim("Shift-click copies this behaviour");
            ui_row1(18); ui_label_dim("onto the tile you click.");
        } else {
            ui_row1(26); ui_label_dim("Load a sheet, then click a tile.");
        }
    }
    ui_panel_end();

    /* ---- the sheet itself ---- */
    ui_panel(ui_r(area.x + sidew + 8, area.y, area.w - sidew - 8, area.h), "SHEET  -  click a tile");
    {
        ui_rect in = ui_panel_rect();
        ui_rect c = ui_canvas("sheetcanvas", in, &sheet_zoom, &sheet_px, &sheet_py);
        if (!world_has_sheet()) {
            ui_clip_off();
            ui_draw_text(c.x + 16, c.y + 16, "No tileset yet.", UI_MINT);
            ui_draw_text(c.x + 16, c.y + 16 + ui_line_h(), "Drag a PNG onto this window, then pick it on the left.", UI_MINT_DIM);
        } else {
            int z = (int)(world_ts() * sheet_zoom);
            if (z < 1) z = 1;
            for (int ty = 0; ty < (world_has_sheet() ? SHEET[W.tileset].rows : 1); ty++)
                for (int tx = 0; tx < (world_has_sheet() ? SHEET[W.tileset].cols : 1); tx++) {
                    int sx = c.x + tx * z - sheet_px, sy = c.y + ty * z - sheet_py;
                    if (sx > c.x + c.w || sy > c.y + c.h || sx + z < c.x || sy + z < c.y) continue;
                    int tile = ty * (world_has_sheet() ? SHEET[W.tileset].cols : 1) + tx;
                    ui_rect d = ui_r(sx, sy, z, z);
                    draw_tile(r, tile, d, 255, W.sel_pal);
                    if (W.show_flags && W.flag[tile].type) ui_fill(d, TT_COL[W.flag[tile].type]);
                    if (W.show_grid) ui_line_rect(d, (ui_col){ 46, 60, 66, 90 });
                    if (tile == W.sel_tile) {
                        ui_line_rect(d, UI_MINT);
                        ui_line_rect(ui_r(d.x - 1, d.y - 1, d.w + 2, d.h + 2), UI_MINT);
                    }
                }
            int cx, cy;
            if (ui_canvas_cell(c, sheet_zoom, sheet_px, sheet_py, world_ts(), &cx, &cy) &&
                cx < (world_has_sheet() ? SHEET[W.tileset].cols : 1) && cy < (world_has_sheet() ? SHEET[W.tileset].rows : 1)) {
                int tile = cy * (world_has_sheet() ? SHEET[W.tileset].cols : 1) + cx;
                ui_rect d = ui_r(c.x + cx * z - sheet_px, c.y + cy * z - sheet_py, z, z);
                ui_line_rect(d, UI_PALE);
                if (ui_down()) {
                    if (ui_shift() && W.sel_tile >= 0) W.flag[tile] = W.flag[W.sel_tile];
                    else W.sel_tile = tile;
                }
            }
            ui_clip_off();
        }
    }
    ui_panel_end();
}

/* ================================================================ MAP */

static int rect_x0, rect_y0, rect_on;

void tab_map(ui_rect area, SDL_Renderer *r)
{
    map_t *m = world_map();
    int sidew = 300, palw = 230;

    /* ---- left: maps, layers, tools ---- */
    ui_panel(ui_r(area.x, area.y, sidew, area.h), "MAPS");
    {
        int ws[] = { 0, 0, 0 };
        ui_row(3, ws, 26);
        if (ui_button("+ new")) { world_add_map("New map", 40, 30); }
        if (ui_button("resize") && m) { /* handled by the fields below */ }
        if (ui_button_col("delete", UI_WARN)) world_del_map(W.cur);

        static const char *names[MAXMAPS];
        for (int i = 0; i < W.nmaps; i++) names[i] = W.map[i].name;
        ui_list("maplist", names, W.nmaps, &W.cur, 110);

        if (m) {
            ui_row1(26); ui_text("Name", m->name, sizeof m->name);
            int w = m->w, h = m->h;
            ui_row1(26); int c1 = ui_int("Width", &w, 1, MAXMAPW);
            ui_row1(26); int c2 = ui_int("Height", &h, 1, MAXMAPH);
            if (c1 || c2) world_resize_map(m, w, h);
            ui_row1(20); ui_label_dim("%d x %d tiles at %dpx", m->w, m->h, world_ts());
        }

        ui_sep();
        ui_row1(24); ui_title("Layers");
        for (int l = NLAYER - 1; l >= 0; l--) {
            int ws2[] = { 34, -1 };
            ui_row(2, ws2, 24);
            char eye[8]; snprintf(eye, sizeof eye, "%s", W.vis[l] ? "on" : "--");
            ui_rect e = ui_next();
            int hov = ui_hover(e);
            ui_line_rect(e, W.vis[l] ? UI_MINT : UI_EDGE);
            ui_draw_text_c(e, eye, W.vis[l] ? UI_MINT : UI_MINT_DIM);
            if (ui_click(e)) W.vis[l] = !W.vis[l];
            ui_rect b = ui_next();
            int sel = (W.layer == l);
            if (sel) ui_fill(b, UI_MINT_DIM);
            else if (ui_hover(b)) ui_fill(b, UI_EDGE);
            char nm[48];
            snprintf(nm, sizeof nm, "%s%s", LAYER_NAME[l], l >= FIRST_OVER ? "  (over player)" : "");
            ui_draw_text(b.x + 6, b.y + 2, nm, sel ? UI_PALE : UI_MINT);
            if (ui_click(b)) W.layer = l;
            if (hov || ui_hover(b)) { }
        }
        ui_row1(32);
        {
            ui_rect h = ui_next();
            ui_clip(h);
            ui_draw_text(h.x, h.y, LAYER_HELP[W.layer], UI_MINT_DIM);
            ui_clip_off();
        }
        ui_row1(26); ui_checkbox("Dim the other layers", &W.dim_others);
        ui_row1(26); ui_checkbox("Show grid", &W.show_grid);
        ui_row1(26); ui_checkbox("Show triggers", &W.show_triggers);
        ui_row1(26); ui_checkbox("Show screen frame", &W.show_screen);
        {
            /* what the player will actually see, at the screen this game chose on the GAME tab */
            ui_table *g = tbl_find("gameplay");
            gameplay_t *gp = g && g->n ? tbl_at(g, 0) : NULL;
            int sw = (gp && gp->screen == 1) ? 160 : 320;
            int sh = (gp && gp->screen == 1) ? 120 : 240;
            int ts = world_ts();
            ui_row1(20);
            ui_label_dim("%d x %d screen = %d x %.1f tiles", sw, sh, sw / ts, (double)sh / ts);
        }

        ui_sep();
        ui_row1(24); ui_title("Palette");
        ui_row1(26); ui_palette_field("Painting in", &W.sel_pal);
        ui_row1(20); ui_label_dim("Every cell remembers its own palette.");
        ui_row1(20); ui_label_dim("Pick tells you what a cell is using.");

        ui_sep();
        ui_row1(24); ui_title("Tool");
        {
            int ws3[] = { 0, 0, 0 };
            for (int i = 0; i < 5; i += 3) {
                ui_row(3, ws3, 26);
                for (int k = i; k < i + 3 && k < 5; k++) {
                    int on = (W.tool == k);
                    if (ui_toggle(TOOLS[k], &on)) W.tool = k;
                    ui_tip(TOOLTIP[k]);
                }
            }
        }
    }
    ui_panel_end();

    /* ---- right: the tile palette ---- */
    ui_panel(ui_r(area.x + area.w - palw, area.y, palw, area.h), "TILES");
    {
        ui_rect in = ui_panel_rect();
        if (!world_has_sheet()) {
            ui_row1(26); ui_label_dim("Load a tileset first.");
        } else {
            int z = world_ts() >= 32 ? world_ts() : world_ts() * 2;
            int per = in.w / (z + 2); if (per < 1) per = 1;
            int n = world_tile_count();
            int rows = (n + per - 1) / per;
            static int pscroll;
            ui_rect box = ui_r(in.x, in.y, in.w, in.h - 30);
            ui_fill(box, UI_SUNK);
            if (ui_hover(box)) pscroll -= ui_scroll_y() * 48;
            int maxs = rows * (z + 2) - box.h; if (maxs < 0) maxs = 0;
            if (pscroll > maxs) pscroll = maxs;
            if (pscroll < 0) pscroll = 0;
            ui_clip(box);
            for (int i = 0; i < n; i++) {
                int px = box.x + (i % per) * (z + 2) + 1;
                int py = box.y + (i / per) * (z + 2) + 1 - pscroll;
                if (py + z < box.y || py > box.y + box.h) continue;
                ui_rect d = ui_r(px, py, z, z);
                draw_tile(r, i, d, 255, W.sel_pal);
                if (W.show_flags && W.flag[i].type) ui_fill(d, TT_COL[W.flag[i].type]);
                if (i == W.sel_tile) ui_line_rect(ui_r(d.x - 1, d.y - 1, d.w + 2, d.h + 2), UI_MINT);
                else if (ui_hover(d) && ui_hover(box)) ui_line_rect(d, UI_PALE);
                if (ui_hover(d) && ui_hover(box) && ui_down()) W.sel_tile = i;
            }
            ui_clip_off();
            ui_line_rect(box, UI_EDGE);
            ui_draw_text(box.x + 2, box.y + box.h + 6, "scroll for more", UI_MINT_DIM);
        }
    }
    ui_panel_end();

    /* ---- middle: the map ---- */
    ui_rect mid = ui_r(area.x + sidew + 8, area.y, area.w - sidew - palw - 16, area.h);
    char title[128];
    snprintf(title, sizeof title, "%s  -  painting on %s", m ? m->name : "no map", LAYER_NAME[W.layer]);
    ui_panel(mid, title);
    {
        ui_rect in = ui_panel_rect();
        ui_rect c = ui_canvas("mapcanvas", in, &map_zoom, &map_px, &map_py);
        int z = (int)(world_ts() * map_zoom); if (z < 1) z = 1;

        if (m) {
            /* the floor under everything, so empty ground reads as a hole rather than as the panel */
            ui_fill(ui_r(c.x - map_px, c.y - map_py, m->w * z, m->h * z), (ui_col){ 8, 10, 12, 255 });

            for (int l = 0; l < NLAYER; l++) {
                if (!W.vis[l]) continue;
                int alpha = 255;
                if (W.dim_others && l != W.layer) alpha = 90;
                if (l >= FIRST_OVER && l != W.layer && !W.dim_others) alpha = 190;
                for (int y = 0; y < m->h; y++) {
                    int sy = c.y + y * z - map_py;
                    if (sy + z < c.y || sy > c.y + c.h) continue;
                    for (int x = 0; x < m->w; x++) {
                        int sx = c.x + x * z - map_px;
                        if (sx + z < c.x || sx > c.x + c.w) continue;
                        unsigned short v = m->cell[l][(size_t)y * m->w + x];
                        if (!v) continue;
                        draw_tile(r, v - 1, ui_r(sx, sy, z, z), alpha, world_cell_pal(m, l, x, y));
                    }
                }
            }
            if (W.show_flags) {
                for (int y = 0; y < m->h; y++)
                    for (int x = 0; x < m->w; x++) {
                        int sx = c.x + x * z - map_px, sy = c.y + y * z - map_py;
                        if (sx + z < c.x || sx > c.x + c.w || sy + z < c.y || sy > c.y + c.h) continue;
                        int top = 0;
                        for (int l = 0; l < NLAYER; l++) {
                            unsigned short v = m->cell[l][(size_t)y * m->w + x];
                            if (v && W.flag[v - 1].type) top = W.flag[v - 1].type;
                        }
                        if (top) ui_fill(ui_r(sx, sy, z, z), TT_COL[top]);
                    }
            }
            /* One screenful, where the mouse is: the frame the player sees, at the size this game chose.
             * Painting a room without knowing what fits in a screen is painting blind. */
            if (W.show_screen) {
                ui_table *g = tbl_find("gameplay");
                gameplay_t *gp = g && g->n ? tbl_at(g, 0) : NULL;
                int pw = (gp && gp->screen == 1) ? 160 : 320;
                int ph = (gp && gp->screen == 1) ? 120 : 240;
                int fw = (int)((float)pw / world_ts() * z), fh = (int)((float)ph / world_ts() * z);
                int fx, fy;
                int cxx, cyy;
                if (ui_canvas_cell(c, map_zoom, map_px, map_py, world_ts(), &cxx, &cyy)) {
                    fx = c.x + cxx * z - map_px - fw / 2;
                    fy = c.y + cyy * z - map_py - fh / 2;
                } else { fx = c.x - map_px; fy = c.y - map_py; }
                ui_rect f = ui_r(fx, fy, fw, fh);
                ui_line_rect(f, UI_PALE);
                ui_line_rect(ui_r(f.x - 1, f.y - 1, f.w + 2, f.h + 2), UI_MINT);
                char lb[48];
                snprintf(lb, sizeof lb, "%d x %d", pw, ph);
                if (fw > 70) ui_draw_text(f.x + 4, f.y + 4, lb, UI_MINT);
            }

            /* triggers, drawn where they will actually fire */
            if (W.show_triggers) {
                ui_table *tg = tbl_find("trigger");
                if (tg) for (int i = 0; i < tg->n; i++) {
                    trigger_t *t = tbl_at(tg, i);
                    if (!t->show_on_map || t->map != W.cur) continue;
                    ui_rect b = ui_r(c.x + t->x * z - map_px, c.y + t->y * z - map_py,
                                     (t->w < 1 ? 1 : t->w) * z, (t->h < 1 ? 1 : t->h) * z);
                    ui_fill(b, (ui_col){ 240, 206, 118, 40 });
                    ui_line_rect(b, UI_GOLD);
                    ui_line_rect(ui_r(b.x + 1, b.y + 1, b.w - 2, b.h - 2), UI_GOLD);
                    if (b.w > 40) ui_draw_text(b.x + 4, b.y + 3, t->name, UI_GOLD);
                }
            }
            if (W.show_grid && z >= 8) {
                for (int x = 0; x <= m->w; x++)
                    ui_fill(ui_r(c.x + x * z - map_px, c.y - map_py, 1, m->h * z), (ui_col){ 46, 60, 66, 70 });
                for (int y = 0; y <= m->h; y++)
                    ui_fill(ui_r(c.x - map_px, c.y + y * z - map_py, m->w * z, 1), (ui_col){ 46, 60, 66, 70 });
            }

            /* ---- painting ---- */
            int cx, cy;
            if (ui_canvas_cell(c, map_zoom, map_px, map_py, world_ts(), &cx, &cy) && cx < m->w && cy < m->h) {
                ui_rect d = ui_r(c.x + cx * z - map_px, c.y + cy * z - map_py, z, z);
                if (W.tool != 4 && world_has_sheet()) draw_tile(r, W.sel_tile, d, 140, W.sel_pal);
                ui_line_rect(d, UI_MINT);

                if (ui_down()) {
                    undo_stroke_begin(W.tool == 4 ? "erase" : "paint");
                    switch (W.tool) {
                    case 0: world_paint(m, W.layer, cx, cy, W.sel_tile, W.sel_pal); break;
                    case 4: world_paint(m, W.layer, cx, cy, -1, 0); break;
                    case 2:
                        if (!rect_on) { rect_on = 1; rect_x0 = cx; rect_y0 = cy; }
                        break;
                    default: break;
                    }
                } else {
                    undo_stroke_end();
                    if (W.tool == 1 && ui_click(c)) {
                        undo_stroke_begin("fill");
                        world_fill(m, W.layer, cx, cy, W.sel_tile, W.sel_pal);
                        undo_stroke_end();
                    }
                    if (W.tool == 3 && ui_click(c)) {
                        unsigned short *p = world_cell(m, W.layer, cx, cy);
                        if (p && *p) { W.sel_tile = *p - 1; W.sel_pal = world_cell_pal(m, W.layer, cx, cy); }
                    }
                    if (W.tool == 2 && rect_on) {
                        int x0 = rect_x0 < cx ? rect_x0 : cx, x1 = rect_x0 > cx ? rect_x0 : cx;
                        int y0 = rect_y0 < cy ? rect_y0 : cy, y1 = rect_y0 > cy ? rect_y0 : cy;
                        undo_stroke_begin("rectangle");
                        for (int y = y0; y <= y1; y++)
                            for (int x = x0; x <= x1; x++) world_paint(m, W.layer, x, y, W.sel_tile, W.sel_pal);
                        undo_stroke_end();
                        rect_on = 0;
                    }
                }
                if (W.tool == 2 && rect_on) {
                    int x0 = rect_x0 < cx ? rect_x0 : cx, x1 = rect_x0 > cx ? rect_x0 : cx;
                    int y0 = rect_y0 < cy ? rect_y0 : cy, y1 = rect_y0 > cy ? rect_y0 : cy;
                    ui_line_rect(ui_r(c.x + x0 * z - map_px, c.y + y0 * z - map_py,
                                      (x1 - x0 + 1) * z, (y1 - y0 + 1) * z), UI_GOLD);
                }
            } else if (!ui_down()) { rect_on = 0; undo_stroke_end(); }
        }
        ui_clip_off();
        ui_draw_text(c.x + 8, c.y + c.h - ui_line_h() - 6,
                     "ctrl+wheel zooms   right-drag pans", UI_MINT_DIM);
    }
    ui_panel_end();
}

const char *mapedit_msg(void) { return msg; }
