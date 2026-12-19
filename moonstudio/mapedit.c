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

/* A panel that tells you what is missing should also be able to take you to where you fix it.
 * "Load a tileset first." was a full stop: true, unhelpful, and no clue that the answer is on
 * another tab. The editor's tab index lives in main, so leave the request here and let it collect. */
static int s_goto = -1;
static int s_play = 0;      /* the map panel asking for a test run from the marker */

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

            /* Trying a scene used to mean playing the game from its beginning until you reached
               the scene. The marker says where a test run starts; the real start of the game is
               not touched. */
            ui_space(4);
            ui_row(2, (const int[]){ -1, 1 }, 28);
            if (ui_button("> Play from here")) {
                if (!W.test_set || W.test_map != W.cur) {
                    W.test_set = 1; W.test_map = W.cur;
                    W.test_x = m->w / 2; W.test_y = m->h / 2;
                }
                s_play = 1;
            }
            ui_tip("Build the game and start it on this map, at the marker. "
                   "ctrl+click the map to move the marker.");
            ui_next();
            if (W.test_set && W.test_map == W.cur)
                ui_label_wrap("Starts at %d,%d. ctrl+click the map to move it.", W.test_x, W.test_y);
            else
                ui_label_wrap("ctrl+click the map to say where a test run begins.");
        }

        if (W.trigmode) {
            ui_sep();
            ui_row1(24); ui_title("Triggers");
            ui_table *tg = tbl_find("trigger");
            trigger_t *t = (tg && W.trig_sel >= 0 && W.trig_sel < tg->n) ? tbl_at(tg, W.trig_sel) : NULL;
            if (t && t->map != W.cur) t = NULL;
            if (!t) {
                ui_label_wrap("Drag a box on the map where something should happen. Click one you "
                              "have already drawn to pick it up.");
            } else {
                ui_row(2, (const int[]){ -1, 20 }, 26);
                ui_text("Name", t->name, (int)sizeof t->name);
                ui_next();
                ui_row(2, (const int[]){ -1, 20 }, 26);
                ui_dropdown("When", &t->when, moonstudio_when_list(), moonstudio_when_count());
                ui_next();
                ui_row1(20);
                ui_label_dim("%d x %d tiles at %d,%d", t->w < 1 ? 1 : t->w, t->h < 1 ? 1 : t->h, t->x, t->y);
                ui_space(4);
                ui_row(2, (const int[]){ -1, 1 }, 28);
                if (ui_button("Say what happens >")) { tg->sel = W.trig_sel; s_goto = 16; }
                ui_tip("Opens this trigger on the TRIGGERS tab, where its steps are.");
                ui_next();
                ui_space(2);
                {   /* what it does now, so you can see it without leaving the map */
                    int steps[8];
                    int n = script_steps(&TRIGGER_S, t, steps, 8);
                    ui_table *at = tbl_find("action");
                    for (int i = 0; i < n; i++) {
                        if (!at || steps[i] >= at->n) continue;
                        char sum[160];
                        action_summary((const action_t *)tbl_at(at, steps[i]), sum, sizeof sum);
                        ui_row1(20);
                        ui_label_dim("%d. %s", i + 1, sum);
                    }
                    if (!n) { ui_row1(20); ui_label_dim("Nothing happens yet."); }
                }
            }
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
        ui_label_wrap("%s", LAYER_HELP[W.layer]);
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
            /* "15.0 tiles" reads like a rounding error; say 15 when it is 15, and wrap, because
               this line used to lose the word it ended with in a narrow panel */
            char tall[16];
            if (sh % ts) snprintf(tall, sizeof tall, "%.1f", (double)sh / ts);
            else         snprintf(tall, sizeof tall, "%d", sh / ts);
            ui_label_wrap("%d x %d screen = %d x %s tiles", sw, sh, sw / ts, tall);
        }


        /* ---- actors ---- */

        ui_sep();
        ui_row1(24); ui_title("Actors");
        if (!W.actmode) {
            ui_label_wrap("Press \"Actors\" over the map to put people, enemies and mounts down.");
        }
        if (W.actmode && m) {
            static const char *const KINDKEY[ACT_KINDS] = { "enemy", "npc", "mount" };
            ui_row1(26);
            ui_dropdown("Kind", &W.act_kind, ACT_KIND_NAME, ACT_KINDS);
            if (W.act_kind < 0 || W.act_kind >= ACT_KINDS) W.act_kind = 0;
            ui_table *t = tbl_find(KINDKEY[W.act_kind]);
            if (!t || !t->n) {
                ui_row1(36);
                ui_label_dim("No %ss yet. Make one on its own tab first.", ACT_KIND_NAME[W.act_kind]);
                W.act_pick = -1;
            } else {
                static const char *names[256];
                int n = t->n > 256 ? 256 : t->n;
                for (int i = 0; i < n; i++) names[i] = tbl_name(t, i);
                if (W.act_pick >= n) W.act_pick = n - 1;
                if (W.act_pick < 0) W.act_pick = 0;
                ui_list("actpick", names, n, &W.act_pick, 90);
                ui_row1(20); ui_label_dim("Click the map to put one down.");
            }

            if (W.act_sel >= 0 && W.act_sel < m->nact) {
                actor_t *a = &m->act[W.act_sel];
                ui_table *at = tbl_find(KINDKEY[a->kind]);
                ui_sep();
                char hdr[80];
                snprintf(hdr, sizeof hdr, "%s at %d, %d",
                         (at && a->id >= 0 && a->id < at->n) ? tbl_name(at, a->id) : ACT_KIND_NAME[a->kind],
                         a->x, a->y);
                ui_row1(22); ui_title(hdr);
                int v;
                v = a->facing; ui_row1(26); if (ui_dropdown("Facing", &v, FACE_NAME, 4)) a->facing = (unsigned char)v;
                v = a->behave; ui_row1(26); if (ui_dropdown("Does", &v, AB_NAME, AB_COUNT)) a->behave = (unsigned char)v;
                ui_row1(30); { ui_rect hh = ui_next(); ui_clip(hh);
                    ui_draw_text(hh.x, hh.y, AB_HELP[a->behave < AB_COUNT ? a->behave : 0], UI_MINT_DIM);
                    ui_clip_off(); }
                if (a->behave != AB_STAND && a->behave != AB_ASLEEP) {
                    v = a->range; ui_row1(26); if (ui_int("Range in tiles", &v, 1, 64)) a->range = (short)v;
                }
                v = a->pal; ui_row1(26);
                if (ui_int("Palette (-1 = its own)", &v, -1, NPAL - 1)) a->pal = (short)v;
                ui_row1(26); ui_text("Tag", a->tag, sizeof a->tag);
                ui_row1(20); ui_label_dim("A tag lets a trigger mean this one in particular.");
                ui_row1(26);
                if (ui_button_col("remove this one", UI_WARN)) {
                    world_act_del(m, W.act_sel);
                    W.act_sel = -1;
                }
            } else {
                ui_row1(20); ui_label_dim("Click one on the map to change it.");
            }
            ui_row1(20); ui_label_dim("%d of %d placed here.", m->nact, MAXACT);
        }

        ui_sep();
        ui_row1(24); ui_title("Palette");
        ui_row1(26); ui_palette_field("Painting in", &W.sel_pal);
        ui_row1(20); ui_label_dim("Every cell remembers its own palette.");
        ui_row1(20); ui_label_dim("Pick tells you what a cell is using.");

    }
    ui_panel_end();

    /* ---- right: the tile palette ---- */
    ui_panel(ui_r(area.x + area.w - palw, area.y, palw, area.h), "TILES");
    {
        ui_rect in = ui_panel_rect();
        if (!world_has_sheet()) {
            ui_label_wrap("No tiles yet. Drop a PNG anywhere on this window, or open the ART tab "
                          "and import one there.");
            ui_space(6);
            ui_row1(28);
            if (ui_button("Go to ART")) s_goto = 0;      /* 0 is the ART tab */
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
    /* It said "painting on Ground" while you were placing actors, which is not what you were doing. */
    if (W.trigmode)
        snprintf(title, sizeof title, "%s  -  drawing triggers", m ? m->name : "no map");
    else if (W.actmode)
        snprintf(title, sizeof title, "%s  -  placing actors", m ? m->name : "no map");
    else
        snprintf(title, sizeof title, "%s  -  %s on %s", m ? m->name : "no map",
                 W.tool == 4 ? "erasing" : W.tool == 3 ? "picking from" : "painting", LAYER_NAME[W.layer]);
    ui_panel(mid, title);
    {
        ui_rect in = ui_panel_rect();
        /* The tool used to be the last thing in the left-hand panel, under the layers, the actors
           and the palette - the control you reach for most often, below the fold, where a map
           editor has never put it. It sits over the map now, which is where you are looking. The
           six are one choice: five ways of laying tiles down and one for putting actors on top. */
        int barh = 0;
        if (m) {
            int ws7[7] = { 0, 0, 0, 0, 0, 0, 0 };
            ui_row(7, ws7, 26);
            for (int k = 0; k < 5; k++) {
                int on = (W.tool == k && !W.actmode && !W.trigmode);
                if (ui_toggle(TOOLS[k], &on)) { W.tool = k; W.actmode = 0; W.trigmode = 0; }
                ui_tip(TOOLTIP[k]);
            }
            {
                int on = W.actmode;
                if (ui_toggle("Actors", &on)) { W.actmode = on; if (on) W.trigmode = 0; }
                ui_tip("Put people, enemies and mounts on the map, and drag them about.");
            }
            {
                int on = W.trigmode;
                if (ui_toggle("Triggers", &on)) { W.trigmode = on; if (on) W.actmode = 0; }
                ui_tip("Draw a box where something should happen, then say what happens.");
            }
            barh = 26 + 8;
        }
        ui_rect cv = ui_r(in.x, in.y + barh, in.w, in.h - barh);
        ui_rect c = ui_canvas("mapcanvas", cv, &map_zoom, &map_px, &map_py);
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
                /* Pin the label inside the canvas. It was drawn at the frame's own corner, and when
                   the frame hung off the left edge the label went with it: "320 x 240" arrived as
                   "9 x 240", which looks like a bug in the number rather than in the placing. */
                int lx = f.x + 4, ly = f.y + 4;
                if (lx < c.x + 4) lx = c.x + 4;
                if (ly < c.y + 4) ly = c.y + 4;
                if (fw > 70) ui_draw_text(lx, ly, lb, UI_MINT);
            }

            /* triggers, drawn where they will actually fire */
            if (W.show_triggers) {
                ui_table *tg = tbl_find("trigger");
                if (tg) for (int i = 0; i < tg->n; i++) {
                    trigger_t *t = tbl_at(tg, i);
                    if (!t->show_on_map || t->map != W.cur) continue;
                    ui_rect b = ui_r(c.x + t->x * z - map_px, c.y + t->y * z - map_py,
                                     (t->w < 1 ? 1 : t->w) * z, (t->h < 1 ? 1 : t->h) * z);
                    int picked = (W.trigmode && i == W.trig_sel);
                    ui_fill(b, picked ? (ui_col){ 240, 206, 118, 80 } : (ui_col){ 240, 206, 118, 40 });
                    ui_line_rect(b, UI_GOLD);
                    ui_line_rect(ui_r(b.x + 1, b.y + 1, b.w - 2, b.h - 2), UI_GOLD);
                    if (picked) ui_line_rect(ui_r(b.x - 2, b.y - 2, b.w + 4, b.h + 4), UI_PALE);
                    if (b.w > 40) ui_draw_text(b.x + 4, b.y + 3, t->name, UI_GOLD);
                }
            }
            if (W.show_grid && z >= 8) {
                for (int x = 0; x <= m->w; x++)
                    ui_fill(ui_r(c.x + x * z - map_px, c.y - map_py, 1, m->h * z), (ui_col){ 46, 60, 66, 70 });
                for (int y = 0; y <= m->h; y++)
                    ui_fill(ui_r(c.x - map_px, c.y + y * z - map_py, m->w * z, 1), (ui_col){ 46, 60, 66, 70 });
            }

            /* ---- the actors standing on this map ---- */
            {
                static const char *const KINDKEY[ACT_KINDS] = { "enemy", "npc", "mount" };
                for (int i = 0; i < m->nact; i++) {
                    actor_t *a = &m->act[i];
                    ui_table *t = tbl_find(KINDKEY[a->kind]);
                    ui_rect d = ui_r(c.x + a->x * z - map_px, c.y + a->y * z - map_py, z, z);
                    int spr = SPR_NONE, pal = a->pal;
                    if (t && a->id >= 0 && a->id < t->n) {
                        spr = tbl_field_int(t->s, tbl_at(t, a->id), "sprite", SPR_NONE);
                        if (pal < 0) pal = tbl_field_int(t->s, tbl_at(t, a->id), "pal", 0);
                    }
                    if (spr != SPR_NONE) spr_draw(r, spr, d, 255, pal);
                    else { ui_fill(d, (ui_col){ 226, 120, 120, 90 }); ui_line_rect(d, UI_WARN); }
                    if (W.actmode) {
                        ui_col mark = (i == W.act_sel) ? UI_PALE : UI_MINT_DIM;
                        ui_line_rect(d, mark);
                        if (i == W.act_sel) ui_line_rect(ui_r(d.x - 1, d.y - 1, d.w + 2, d.h + 2), UI_MINT);
                        /* which way it faces, and how far it ranges, drawn where it will happen */
                        if (a->behave == AB_PATROL_H || a->behave == AB_PATROL_V) {
                            int horiz = (a->behave == AB_PATROL_H);
                            ui_rect rr = horiz ? ui_r(d.x - a->range * z, d.y + d.h / 2, (a->range * 2 + 1) * z, 1)
                                               : ui_r(d.x + d.w / 2, d.y - a->range * z, 1, (a->range * 2 + 1) * z);
                            ui_fill(rr, (ui_col){ 126, 232, 186, 90 });
                        } else if (a->behave == AB_WANDER || a->behave == AB_CHASE) {
                            ui_line_rect(ui_r(d.x - a->range * z, d.y - a->range * z,
                                              (a->range * 2 + 1) * z, (a->range * 2 + 1) * z),
                                         (ui_col){ 126, 232, 186, 70 });
                        }
                    }
                }
            }

            /* ---- painting ---- */
            int cx, cy;
            if (ui_canvas_cell(c, map_zoom, map_px, map_py, world_ts(), &cx, &cy) && cx < m->w && cy < m->h) {
                ui_rect d = ui_r(c.x + cx * z - map_px, c.y + cy * z - map_py, z, z);
                if (W.tool != 4 && world_has_sheet()) draw_tile(r, W.sel_tile, d, 140, W.sel_pal);
                ui_line_rect(d, UI_MINT);

                if (ui_ctrl() && ui_press(c)) {
                    /* Whatever tool is in hand: ctrl says "start a test run here", not "paint". */
                    W.test_set = 1; W.test_map = W.cur; W.test_x = cx; W.test_y = cy;
                    snprintf(msg, sizeof msg, "A test run will start at %d,%d.", cx, cy);
                } else if (W.trigmode) {
                    /* A trigger is a place on the map where something happens, so it is drawn on
                       the map. Typing x, y, width and height into four boxes and then going to look
                       at where they landed is not editing, it is arithmetic. */
                    ui_table *tg = tbl_find("trigger");
                    int over = -1;
                    if (tg) for (int i = tg->n - 1; i >= 0; i--) {
                        trigger_t *t = tbl_at(tg, i);
                        if (t->map != W.cur) continue;
                        int tw = t->w < 1 ? 1 : t->w, th = t->h < 1 ? 1 : t->h;
                        if (cx >= t->x && cx < t->x + tw && cy >= t->y && cy < t->y + th) { over = i; break; }
                    }
                    if (ui_press(c)) {
                        if (over >= 0) {
                            W.trig_sel = over; W.trig_move = 1;
                            trigger_t *t = tbl_at(tg, over);
                            W.trig_x0 = cx - t->x; W.trig_y0 = cy - t->y;   /* where you took hold */
                        } else {
                            W.trig_draw = 1;
                            W.trig_x0 = W.trig_x1 = cx; W.trig_y0 = W.trig_y1 = cy;
                        }
                    }
                    if (W.trig_draw && ui_down()) { W.trig_x1 = cx; W.trig_y1 = cy; }
                    if (W.trig_move && ui_down() && tg && W.trig_sel >= 0 && W.trig_sel < tg->n) {
                        trigger_t *t = tbl_at(tg, W.trig_sel);
                        int nx = cx - W.trig_x0, ny = cy - W.trig_y0;
                        if (nx < 0) nx = 0;
                        if (ny < 0) ny = 0;
                        if (nx != t->x || ny != t->y) {
                            undo_stroke_begin("move a trigger");
                            t->x = nx; t->y = ny;
                        }
                    }
                    /* the box being drawn, shown as it is dragged out */
                    if (W.trig_draw) {
                        int ax = W.trig_x0 < W.trig_x1 ? W.trig_x0 : W.trig_x1;
                        int ay = W.trig_y0 < W.trig_y1 ? W.trig_y0 : W.trig_y1;
                        int bw = (W.trig_x0 > W.trig_x1 ? W.trig_x0 : W.trig_x1) - ax + 1;
                        int bh = (W.trig_y0 > W.trig_y1 ? W.trig_y0 : W.trig_y1) - ay + 1;
                        ui_rect b = ui_r(c.x + ax * z - map_px, c.y + ay * z - map_py, bw * z, bh * z);
                        ui_fill(b, (ui_col){ 240, 206, 118, 50 });
                        ui_line_rect(b, UI_PALE);
                    }
                } else if (W.actmode) {
                    /* Placing actors takes the canvas over entirely: paint tools would fight it for
                     * the same clicks, and a stray brush stroke while you are arranging enemies is
                     * exactly the kind of thing that makes an editor feel like an obstacle. */
                    int over = world_act_at(m, cx, cy);
                    ui_line_rect(ui_r(c.x + cx * z - map_px, c.y + cy * z - map_py, z, z),
                                 over >= 0 ? UI_PALE : UI_MINT);
                    if (ui_click(c)) {
                        if (over >= 0) { W.act_sel = over; W.act_drag = 1; }
                        else if (W.act_pick >= 0) {
                            int k = world_act_add(m, W.act_kind, W.act_pick, cx, cy);
                            if (k >= 0) { W.act_sel = k; snprintf(msg, sizeof msg, "Placed one."); }
                            else snprintf(msg, sizeof msg, "This map already holds %d actors.", MAXACT);
                        } else {
                            W.act_sel = -1;
                            snprintf(msg, sizeof msg, "Choose something on the left first.");
                        }
                    }
                    if (W.act_drag && ui_down() && W.act_sel >= 0 && W.act_sel < m->nact) {
                        m->act[W.act_sel].x = (short)cx; m->act[W.act_sel].y = (short)cy;
                    }
                    if (!ui_down()) W.act_drag = 0;
                } else if (ui_down()) {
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

        /* Letting go finishes whatever was being dragged. This sits outside the "is the mouse over
           a cell" test on purpose: releasing the button past the edge of the map must still end the
           drag, or the box follows the mouse around afterwards. */
        if (!ui_down()) {
            if (W.trig_move) { W.trig_move = 0; undo_stroke_end(); }
            if (W.trig_draw) {
                W.trig_draw = 0;
                int ax = W.trig_x0 < W.trig_x1 ? W.trig_x0 : W.trig_x1;
                int ay = W.trig_y0 < W.trig_y1 ? W.trig_y0 : W.trig_y1;
                int bw = (W.trig_x0 > W.trig_x1 ? W.trig_x0 : W.trig_x1) - ax + 1;
                int bh = (W.trig_y0 > W.trig_y1 ? W.trig_y0 : W.trig_y1) - ay + 1;
                ui_table *tg = tbl_find("trigger");
                if (tg && m) {
                    int k = tbl_add(tg);
                    if (k < 0) {
                        snprintf(msg, sizeof msg, "That is all %d triggers a game can hold.", TRIGGER_S.max);
                    } else {
                        trigger_t *t = tbl_at(tg, k);
                        snprintf(t->name, sizeof t->name, "Trigger %d", k + 1);
                        t->map = W.cur;
                        t->x = (short)ax; t->y = (short)ay;
                        t->w = (short)bw; t->h = (short)bh;
                        t->show_on_map = 1;
                        W.trig_sel = k;
                        snprintf(msg, sizeof msg,
                                 "Made \"%s\". Say what happens to it on the left.", t->name);
                    }
                }
            }
        }
        /* Where a test run begins, if it is on this map. Drawn last so nothing hides it. */
        if (W.test_set && W.test_map == W.cur && m) {
            int z = world_ts() * map_zoom / 100;
            if (z < 1) z = 1;
            ui_rect b = ui_r(c.x + W.test_x * z - map_px, c.y + W.test_y * z - map_py, z, z);
            ui_fill(b, (ui_col){ 120, 230, 170, 90 });
            ui_line_rect(b, UI_MINT);
            ui_line_rect(ui_r(b.x - 2, b.y - 2, b.w + 4, b.h + 4), UI_MINT);
            ui_draw_text(b.x + z + 4, b.y + 1, "start", UI_MINT);
        }
        ui_clip_off();
        ui_draw_text(c.x + 8, c.y + c.h - ui_line_h() - 6,
                     "ctrl+wheel zooms   right-drag pans", UI_MINT_DIM);
    }
    ui_panel_end();
}

const char *mapedit_msg(void) { return msg; }

int mapedit_take_goto(void) { int t = s_goto; s_goto = -1; return t; }
int mapedit_take_play(void) { int t = s_play; s_play = 0; return t; }
