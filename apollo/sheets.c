#include "sheets.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

sheet_t SHEET[MAXSHEETS];
int     NSHEET;

unsigned char *stbi_load_from_memory(const unsigned char *, int, int *, int *, int *, int);

static void recut(sheet_t *s)
{
    if (s->cell < 8) s->cell = 8;
    s->cols = s->w / s->cell;
    s->rows = s->h / s->cell;
    if (s->cols < 1) s->cols = 1;
    if (s->rows < 1) s->rows = 1;
}

/* A sensible first guess at the cell size, so a dropped sheet usually looks right straight away. */
static int guess_cell(int w, int h)
{
    const int try[] = { 16, 8, 32, 64 };
    for (unsigned i = 0; i < sizeof try / sizeof *try; i++)
        if (w % try[i] == 0 && h % try[i] == 0) return try[i];
    return 16;
}

static const char *base_name(const char *p)
{
    const char *a = strrchr(p, '/'), *b = strrchr(p, '\\');
    const char *s = a > b ? a : b;
    return s ? s + 1 : p;
}

int sheet_import(const char *path, SDL_Renderer *r)
{
    if (!path || !*path) return -1;

    /* re-importing the same file refreshes it in place, so you can redraw in Aseprite and drop it again */
    int slot = -1;
    for (int i = 0; i < NSHEET; i++) if (!strcmp(SHEET[i].path, path)) { slot = i; break; }
    if (slot < 0) {
        if (NSHEET >= MAXSHEETS) return -1;
        slot = NSHEET;
    }

    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0 || n > 64L * 1024 * 1024) { fclose(f); return -1; }
    unsigned char *buf = malloc((size_t)n);
    if (!buf) { fclose(f); return -1; }
    size_t got = fread(buf, 1, (size_t)n, f);
    fclose(f);
    if (got != (size_t)n) { free(buf); return -1; }

    int w, h, comp;
    unsigned char *px = stbi_load_from_memory(buf, (int)n, &w, &h, &comp, 4);
    free(buf);
    if (!px) return -1;

    sheet_t *s = &SHEET[slot];
    int keep_cell = (slot < NSHEET) ? s->cell : 0;
    if (s->tex) SDL_DestroyTexture(s->tex);
    free(s->px);
    memset(s, 0, sizeof *s);

    s->px = px; s->w = w; s->h = h;
    snprintf(s->path, sizeof s->path, "%s", path);
    snprintf(s->name, sizeof s->name, "%s", base_name(path));
    s->cell = keep_cell ? keep_cell : guess_cell(w, h);
    recut(s);

    if (r) {
        s->tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w, h);
        if (s->tex) {
            SDL_UpdateTexture(s->tex, NULL, px, w * 4);
            SDL_SetTextureBlendMode(s->tex, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(s->tex, SDL_ScaleModeNearest);
        }
    }
    if (slot == NSHEET) NSHEET++;
    return slot;
}

void sheet_set_cell(int i, int cell)
{
    if (i < 0 || i >= NSHEET) return;
    SHEET[i].cell = cell;
    recut(&SHEET[i]);
}

void sheet_remove(int i)
{
    if (i < 0 || i >= NSHEET) return;
    if (SHEET[i].tex) SDL_DestroyTexture(SHEET[i].tex);
    free(SHEET[i].px);
    memmove(&SHEET[i], &SHEET[i + 1], (size_t)(NSHEET - i - 1) * sizeof(sheet_t));
    NSHEET--;
    memset(&SHEET[NSHEET], 0, sizeof SHEET[NSHEET]);
}

int sheet_cells(int i) { return (i < 0 || i >= NSHEET) ? 0 : SHEET[i].cols * SHEET[i].rows; }

int spr_valid(int id)
{
    int sh = spr_sheet(id), ix = spr_index(id);
    return id >= 0 && sh >= 0 && sh < NSHEET && ix >= 0 && ix < sheet_cells(sh);
}

void spr_draw(SDL_Renderer *r, int id, ui_rect dst, int alpha)
{
    (void)r;
    if (!spr_valid(id)) return;
    sheet_t *s = &SHEET[spr_sheet(id)];
    if (!s->tex) return;
    int ix = spr_index(id);
    ui_rect src = ui_r((ix % s->cols) * s->cell, (ix / s->cols) * s->cell, s->cell, s->cell);
    SDL_SetTextureAlphaMod(s->tex, (Uint8)alpha);
    ui_tex(s->tex, src, dst);
    SDL_SetTextureAlphaMod(s->tex, 255);
}

void spr_name(int id, char *out, int n)
{
    if (!spr_valid(id)) { snprintf(out, (size_t)n, "none"); return; }
    snprintf(out, (size_t)n, "%s #%d", SHEET[spr_sheet(id)].name, spr_index(id));
}

/* ------------------------------------------------------------------ the picker */

static int *g_target;
static int  g_sheet, g_scroll;

void spr_pick_open(int *target) { g_target = target; g_scroll = 0;
                                  if (target && spr_valid(*target)) g_sheet = spr_sheet(*target); }
int  spr_pick_active(void) { return g_target != NULL; }

void spr_pick_draw(SDL_Renderer *r, int winw, int winh)
{
    if (!g_target) return;

    ui_rect box = ui_r(winw / 2 - 420, winh / 2 - 300, 840, 600);
    if (box.x < 10) { box.x = 10; box.w = winw - 20; }
    if (box.y < 10) { box.y = 10; box.h = winh - 20; }

    ui_fill(ui_r(0, 0, winw, winh), (ui_col){ 0, 0, 0, 150 });
    ui_modal_set(box);
    ui_panel(box, "CHOOSE A PICTURE");

    if (!NSHEET) {
        ui_row1(26); ui_label("You have not imported any artwork yet.");
        ui_row1(26); ui_label_dim("Drag a PNG from your folder and drop it on this window.");
        ui_row1(30);
        if (ui_button("Close")) g_target = NULL;
        ui_panel_end();
        ui_modal_clear();
        return;
    }

    /* which sheet */
    ui_rect in = ui_panel_rect();
    int tx = in.x;
    for (int i = 0; i < NSHEET; i++) {
        int tw = ui_text_w(SHEET[i].name) + 20;
        ui_rect t = ui_r(tx, in.y, tw, 26);
        int hov = ui_hover(t);
        if (i == g_sheet) ui_fill(t, UI_MINT_DIM);
        else if (hov) ui_fill(t, UI_EDGE);
        ui_line_rect(t, i == g_sheet ? UI_MINT : UI_EDGE);
        ui_draw_text_c(t, SHEET[i].name, i == g_sheet || hov ? UI_PALE : UI_MINT);
        if (ui_click(t)) { g_sheet = i; g_scroll = 0; }
        tx += tw + 4;
    }
    if (g_sheet >= NSHEET) g_sheet = 0;
    sheet_t *s = &SHEET[g_sheet];

    /* the grid */
    ui_rect grid = ui_r(in.x, in.y + 34, in.w, in.h - 34 - 40);
    ui_fill(grid, UI_SUNK);
    int z = s->cell >= 48 ? s->cell : (s->cell >= 24 ? s->cell * 2 : s->cell * 3);
    int per = grid.w / (z + 4); if (per < 1) per = 1;
    int n = sheet_cells(g_sheet);
    int rows = (n + per - 1) / per;
    int maxs = rows * (z + 4) - grid.h; if (maxs < 0) maxs = 0;
    if (ui_hover(grid)) g_scroll -= ui_scroll_y() * 48;
    if (g_scroll > maxs) g_scroll = maxs;
    if (g_scroll < 0) g_scroll = 0;

    ui_clip(grid);
    for (int i = 0; i < n; i++) {
        int px = grid.x + (i % per) * (z + 4) + 2;
        int py = grid.y + (i / per) * (z + 4) + 2 - g_scroll;
        if (py + z < grid.y || py > grid.y + grid.h) continue;
        ui_rect d = ui_r(px, py, z, z);
        int id = spr_encode(g_sheet, i);
        ui_fill(d, (ui_col){ 18, 22, 26, 255 });
        spr_draw(r, id, d, 255);
        int hov = ui_hover(d) && ui_hover(grid);
        if (*g_target == id) ui_line_rect(ui_r(d.x - 2, d.y - 2, d.w + 4, d.h + 4), UI_MINT);
        else if (hov) ui_line_rect(d, UI_PALE);
        if (hov && ui_click(d)) { *g_target = id; g_target = NULL; }
    }
    ui_clip_off();
    ui_line_rect(grid, UI_EDGE);

    /* the foot */
    ui_rect foot = ui_r(in.x, in.y + in.h - 32, in.w, 30);
    char lbl[128];
    snprintf(lbl, sizeof lbl, "%d pictures, %d x %d each", n, s->cell, s->cell);
    ui_draw_text(foot.x, foot.y + 6, lbl, UI_MINT_DIM);

    int cells[] = { 8, 16, 32, 64 };
    int cx = foot.x + 230;
    ui_draw_text(cx, foot.y + 6, "size:", UI_MINT_DIM);
    cx += 44;
    for (int i = 0; i < 4; i++) {
        char t[8]; snprintf(t, sizeof t, "%d", cells[i]);
        ui_rect b = ui_r(cx, foot.y, 38, 26);
        int on = (s->cell == cells[i]);
        ui_fill(b, on ? UI_MINT_DIM : UI_PANEL);
        ui_line_rect(b, on ? UI_MINT : UI_EDGE);
        ui_draw_text_c(b, t, on ? UI_PALE : UI_MINT);
        if (ui_click(b)) sheet_set_cell(g_sheet, cells[i]);
        cx += 42;
    }
    ui_rect none = ui_r(foot.x + foot.w - 190, foot.y, 88, 26);
    ui_line_rect(none, UI_EDGE);
    ui_draw_text_c(none, "no picture", ui_hover(none) ? UI_PALE : UI_MINT_DIM);
    if (ui_click(none)) { *g_target = SPR_NONE; g_target = NULL; }

    ui_rect cancel = ui_r(foot.x + foot.w - 96, foot.y, 88, 26);
    ui_line_rect(cancel, UI_MINT);
    ui_draw_text_c(cancel, "cancel", ui_hover(cancel) ? UI_PALE : UI_MINT);
    if (ui_click(cancel)) g_target = NULL;

    ui_panel_end();
    ui_modal_clear();
}

/* ------------------------------------------------------------------ the field */

int ui_sprite_field(const char *label, int *id, SDL_Renderer *r)
{
    ui_rect row = ui_next();
    int lw = row.w * 46 / 100; if (lw > 300) lw = 300; if (lw < 54) lw = 54;
    ui_rect lab = ui_r(row.x, row.y, lw - 6, row.h);
    ui_rect ctl = ui_r(row.x + lw, row.y, row.w - lw, row.h);

    ui_draw_text(lab.x, lab.y + (lab.h - ui_line_h() + 4) / 2, label, UI_PALE);

    int th = row.h + 18;
    ui_rect thumb = ui_r(ctl.x, ctl.y - 9, th, th);
    ui_fill(thumb, UI_SUNK);
    if (spr_valid(*id)) spr_draw(r, *id, thumb, 255);
    int hov = ui_hover(thumb);
    ui_line_rect(thumb, hov ? UI_MINT : UI_EDGE);

    ui_rect btn = ui_r(thumb.x + th + 6, ctl.y, ctl.w - th - 6, row.h);
    int bhov = ui_hover(btn);
    ui_line_rect(btn, bhov || hov ? UI_MINT : UI_EDGE);
    char nm[96];
    spr_name(*id, nm, sizeof nm);
    char shown[128];
    snprintf(shown, sizeof shown, "%s%s", spr_valid(*id) ? "" : "click to choose  -  ", nm);
    ui_clip(btn);
    ui_draw_text(btn.x + 6, btn.y + (btn.h - ui_line_h() + 4) / 2, shown, bhov || hov ? UI_PALE : UI_MINT);
    ui_clip_off();

    if (ui_click(thumb) || ui_click(btn)) { spr_pick_open(id); return 1; }
    return 0;
}
