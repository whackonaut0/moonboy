#include "sheets.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

sheet_t SHEET[MAXSHEETS];
int     NSHEET;

/* The console's own palette table. This used to say "so the editor can never drift from the
   hardware" directly above its own copies of MB_PAL_COLORS, MB_NUM_COLORS and the prototype of
   mb_library_rgb - which is exactly how it drifted. They come from moonboy.h now (via sheets.h). */

static unsigned char LIB[MB_NUM_COLORS][3];

void sheets_init(void) { mb_library_rgb(LIB); }

/* Forget every imported sheet. Opening a project loads the project's own art, so without this the
 * second project you open would stack its sheets on top of the first one's - and a tile number carries
 * which sheet it came from in its top bits, so every tile in the new project would point at the old
 * project's art. */
void sheets_clear(void)
{
    while (NSHEET > 0) sheet_remove(NSHEET - 1);
}

const unsigned char *pal_rgb(int pal, int shade)
{
    if (pal < 0 || pal >= NPAL) pal = 0;
    if (shade < 1) shade = 1;
    if (shade > MB_PAL_COLORS) shade = MB_PAL_COLORS;
    return LIB[pal * MB_PAL_COLORS + (shade - 1)];
}
const char *pal_name(int p)   { return mb_palette_name(p); }
const char *pal_author(int p) { return mb_palette_author(p); }

/* The five guide greys, in shade order. */
static const unsigned char GREY[5] = { 0x00, 0x40, 0x80, 0xBF, 0xFF };

unsigned char *stbi_load_from_memory(const unsigned char *, int, int *, int *, int *, int);

static int grey_shade(int r, int g, int b)
{
    if (r != g || g != b) return 0;
    for (int i = 0; i < 5; i++) if (r == GREY[i]) return i + 1;
    return 0;
}

/* Which palette, if any, uses exactly this colour, and as which shade. */
static int palette_shade(int r, int g, int b, int pal)
{
    for (int s = 0; s < MB_PAL_COLORS; s++) {
        const unsigned char *c = LIB[pal * MB_PAL_COLORS + s];
        if (c[0] == r && c[1] == g && c[2] == b) return s + 1;
    }
    return 0;
}

static int lum_of(int r, int g, int b) { return (r * 30 + g * 59 + b * 11) / 100; }

/* Spread what the art actually uses across the five shades, rather than snapping each pixel to
 * whichever of five fixed greys it happens to sit nearest. Most art is drawn in the middle of the
 * range: snapping sends nearly all of it to one or two shades and the picture comes out flat.
 * Stretching the art's own darkest-to-lightest across the five keeps the drawing readable. */
static int spread_shade(int lum, int lo, int hi, int levels)
{
    if (hi <= lo) return 3;
    int t = (lum - lo) * 1000 / (hi - lo);       /* 0..1000 across what the art uses */
    t += levels * 90;                            /* the slider, about a fifth of a shade a step */
    if (t < 0) t = 0;
    if (t > 1000) t = 1000;
    int sh = 1 + t * 5 / 1001;
    return sh < 1 ? 1 : sh > 5 ? 5 : sh;
}

static int nearest_grey(int r, int g, int b)
{
    int lum = (r * 30 + g * 59 + b * 11) / 100, best = 1, bd = 1 << 30;
    for (int i = 0; i < 5; i++) {
        int d = lum - GREY[i]; if (d < 0) d = -d;
        if (d < bd) { bd = d; best = i + 1; }
    }
    return best;
}

static void drop_cache(sheet_t *s)
{
    for (int i = 0; i < PALCACHE; i++)
        if (s->cache[i].tex) { SDL_DestroyTexture(s->cache[i].tex); s->cache[i].tex = NULL; s->cache[i].pal = -1; }
}

static void recut(sheet_t *s)
{
    if (s->cell < 8) s->cell = 8;
    s->cols = s->w / s->cell; if (s->cols < 1) s->cols = 1;
    s->rows = s->h / s->cell; if (s->rows < 1) s->rows = 1;
}

static int guess_cell(int w, int h)
{
    const int t[] = { 16, 8, 32, 64 };
    for (unsigned i = 0; i < sizeof t / sizeof *t; i++)
        if (w % t[i] == 0 && h % t[i] == 0) return t[i];
    return 16;
}

static const char *base_name(const char *p)
{
    const char *a = strrchr(p, '/'), *b = strrchr(p, '\\');
    const char *s = a > b ? a : b;
    return s ? s + 1 : p;
}

/* ------------------------------------------------------------------ import */

int sheet_import(const char *path, SDL_Renderer *r)
{
    if (!path || !*path) return -1;
    int slot = -1;
    for (int i = 0; i < NSHEET; i++) if (!strcmp(SHEET[i].path, path)) { slot = i; break; }
    if (slot < 0) { if (NSHEET >= MAXSHEETS) return -1; slot = NSHEET; }

    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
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

    /* The choices made about this sheet last time, so that changing one of them re-reads the file
     * with the rest left alone. */
    int keep_reduce = RED_SPREAD, keep_levels = 0, keep_bg = BG_ALPHA;
    for (int i = 0; i < NSHEET; i++) if (!strcmp(SHEET[i].path, path)) {
        keep_reduce = SHEET[i].reduce; keep_levels = SHEET[i].levels; keep_bg = SHEET[i].bg;
        break;
    }

    /* Which palette, if any, does this art appear to be painted in? Count exact hits per palette. */
    long hits[NPAL]; memset(hits, 0, sizeof hits);
    long opaque = 0;
    for (long i = 0; i < (long)w * h; i++) {
        if (px[i * 4 + 3] < 128) continue;
        opaque++;
        int R = px[i * 4], G = px[i * 4 + 1], B = px[i * 4 + 2];
        if (grey_shade(R, G, B)) continue;
        for (int p = 0; p < NPAL; p++) if (palette_shade(R, G, B, p)) hits[p]++;
    }
    int best = -1; long bestn = 0;
    for (int p = 0; p < NPAL; p++) if (hits[p] > bestn) { bestn = hits[p]; best = p; }

    sheet_t *s = &SHEET[slot];
    int keep_cell = (slot < NSHEET) ? s->cell : 0;
    int keep_pal  = (slot < NSHEET) ? s->pal  : 0;
    drop_cache(s);
    free(s->shade);
    memset(s, 0, sizeof *s);
    for (int i = 0; i < PALCACHE; i++) s->cache[i].pal = -1;

    s->w = w; s->h = h;
    s->reduce = keep_reduce; s->levels = keep_levels; s->bg = keep_bg;
    s->shade = malloc((size_t)w * h);
    if (!s->shade) { free(px); return -1; }

    /* What counts as nothing. Art drawn without transparency - and most art scanned, exported from
     * an old tool, or pulled off a sheet is - needs to be told which colour is the backdrop. */
    int bg_r = -1, bg_g = 0, bg_b = 0;
    if (s->bg == BG_CORNER && w > 0 && h > 0) {
        bg_r = px[0]; bg_g = px[1]; bg_b = px[2];
    } else if (s->bg == BG_DARKEST || s->bg == BG_LIGHTEST) {
        int want = (s->bg == BG_DARKEST) ? 1 << 30 : -1;
        for (long i = 0; i < (long)w * h; i++) {
            if (px[i * 4 + 3] < 128) continue;
            int l = lum_of(px[i * 4], px[i * 4 + 1], px[i * 4 + 2]);
            if ((s->bg == BG_DARKEST && l < want) || (s->bg == BG_LIGHTEST && l > want)) {
                want = l; bg_r = px[i * 4]; bg_g = px[i * 4 + 1]; bg_b = px[i * 4 + 2];
            }
        }
    }

    /* The light and dark ends the art actually uses, for spreading across the five shades. The
     * backdrop is left out of this, or a black background would drag the whole range down. */
    int lo = 255, hi = 0;
    for (long i = 0; i < (long)w * h; i++) {
        if (px[i * 4 + 3] < 128) continue;
        int R = px[i * 4], G = px[i * 4 + 1], B = px[i * 4 + 2];
        if (bg_r >= 0 && R == bg_r && G == bg_g && B == bg_b) continue;
        int l = lum_of(R, G, B);
        if (l < lo) lo = l;
        if (l > hi) hi = l;
    }
    if (hi < lo) { lo = 0; hi = 255; }
    s->lum_lo = lo; s->lum_hi = hi;

    /* Read every pixel into a shade, and keep count of anything that was not a legal colour. */
    for (long i = 0; i < (long)w * h; i++) {
        int A = px[i * 4 + 3];
        if (A < 128) { s->shade[i] = 0; continue; }
        int R = px[i * 4], G = px[i * 4 + 1], B = px[i * 4 + 2];
        if (bg_r >= 0 && R == bg_r && G == bg_g && B == bg_b) { s->shade[i] = 0; continue; }
        int sh = grey_shade(R, G, B);
        if (!sh && best >= 0) sh = palette_shade(R, G, B, best);
        if (!sh) {
            s->bad_px++;
            unsigned rgb = ((unsigned)R << 16) | ((unsigned)G << 8) | (unsigned)B;
            int seen = 0;
            for (int k = 0; k < s->nbad; k++) if (s->bad_rgb[k] == rgb) seen = 1;
            if (!seen && s->nbad < 4) s->bad_rgb[s->nbad++] = rgb;
            switch (s->reduce) {
            case RED_SPREAD:  sh = spread_shade(lum_of(R, G, B), lo, hi, s->levels); break;
            case RED_FLAT:    sh = 4; break;        /* a silhouette: every solid pixel one shade */
            default:          sh = nearest_grey(R, G, B); break;
            }
        }
        s->shade[i] = (unsigned char)sh;
    }
    free(px);

    s->verdict     = s->bad_px ? IMP_DIRTY : (bestn > 0 ? IMP_PALETTE : IMP_GREYS);
    s->matched_pal = s->bad_px ? -1 : (bestn > 0 ? best : -1);
    if (s->verdict == IMP_PALETTE) keep_pal = best;           /* show it as it was drawn */
    (void)opaque;

    snprintf(s->path, sizeof s->path, "%s", path);
    snprintf(s->name, sizeof s->name, "%s", base_name(path));
    s->cell = keep_cell ? keep_cell : guess_cell(w, h);
    s->pal  = keep_pal;
    recut(s);
    (void)r;
    if (slot == NSHEET) NSHEET++;
    return slot;
}

int art_classify_rgba(const unsigned char *px, int w, int h, unsigned char *shade,
                      long *bad_px, unsigned bad_rgb[4], int *nbad, int *matched_pal)
{
    long hits[NPAL]; memset(hits, 0, sizeof hits);
    for (long i = 0; i < (long)w * h; i++) {
        if (px[i * 4 + 3] < 128) continue;
        int R = px[i * 4], G = px[i * 4 + 1], B = px[i * 4 + 2];
        if (grey_shade(R, G, B)) continue;
        for (int p = 0; p < NPAL; p++) if (palette_shade(R, G, B, p)) hits[p]++;
    }
    int best = -1; long bestn = 0;
    for (int p = 0; p < NPAL; p++) if (hits[p] > bestn) { bestn = hits[p]; best = p; }
    long bad = 0; int nb = 0;
    if (bad_rgb && nbad) memset(bad_rgb, 0, 4 * sizeof *bad_rgb);
    for (long i = 0; i < (long)w * h; i++) {
        int A = px[i * 4 + 3];
        if (A < 128) { shade[i] = 0; continue; }
        int R = px[i * 4], G = px[i * 4 + 1], B = px[i * 4 + 2];
        int sh = grey_shade(R, G, B);
        if (!sh && best >= 0) sh = palette_shade(R, G, B, best);
        if (!sh) {
            bad++;
            if (bad_rgb && nbad) {
                unsigned rgb = ((unsigned)R << 16) | ((unsigned)G << 8) | (unsigned)B;
                int seen = 0;
                for (int k = 0; k < nb; k++) if (bad_rgb[k] == rgb) seen = 1;
                if (!seen && nb < 4) bad_rgb[nb++] = rgb;
            }
            sh = nearest_grey(R, G, B);
        }
        shade[i] = (unsigned char)sh;
    }
    if (bad_px) *bad_px = bad;
    if (nbad) *nbad = nb;
    if (matched_pal) *matched_pal = bad ? -1 : (bestn > 0 ? best : -1);
    return bad ? IMP_DIRTY : (bestn > 0 ? IMP_PALETTE : IMP_GREYS);
}

void sheet_report(int i, char *out, int n)
{
    if (i < 0 || i >= NSHEET) { if (n > 0) out[0] = 0; return; }
    sheet_t *s = &SHEET[i];
    if (s->verdict == IMP_GREYS)
        snprintf(out, (size_t)n, "Clean: drawn in the five guide greys.");
    else if (s->verdict == IMP_PALETTE)
        snprintf(out, (size_t)n, "Clean: drawn in palette %d, %s.", s->matched_pal, pal_name(s->matched_pal));
    else {
        char tail[96] = "";
        for (int k = 0; k < s->nbad && k < 3; k++) {
            char one[24];
            snprintf(one, sizeof one, "%s%06X", k ? ", " : " ", s->bad_rgb[k]);
            strncat(tail, one, sizeof tail - strlen(tail) - 1);
        }
        snprintf(out, (size_t)n, "%ld pixels are not console colours (%s%s). They were snapped to the "
                 "nearest grey - redraw in the guide greys or in one palette.",
                 s->bad_px, tail, s->nbad > 3 ? ", ..." : "");
    }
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
    drop_cache(&SHEET[i]);
    free(SHEET[i].shade);
    memmove(&SHEET[i], &SHEET[i + 1], (size_t)(NSHEET - i - 1) * sizeof(sheet_t));
    NSHEET--;
    memset(&SHEET[NSHEET], 0, sizeof SHEET[NSHEET]);
}

int sheet_cells(int i) { return (i < 0 || i >= NSHEET) ? 0 : SHEET[i].cols * SHEET[i].rows; }

/* ------------------------------------------------------------------ drawing through a palette */

static SDL_Texture *sheet_tex(SDL_Renderer *r, sheet_t *s, int pal)
{
    if (!r || !s->shade) return NULL;
    if (pal < 0 || pal >= NPAL) pal = 0;
    for (int i = 0; i < PALCACHE; i++) if (s->cache[i].tex && s->cache[i].pal == pal) return s->cache[i].tex;

    Uint32 *rgba = malloc((size_t)s->w * s->h * 4);
    if (!rgba) return NULL;
    for (long i = 0; i < (long)s->w * s->h; i++) {
        int sh = s->shade[i];
        if (!sh) { rgba[i] = 0; continue; }
        const unsigned char *c = pal_rgb(pal, sh);
        rgba[i] = 0xFF000000u | ((Uint32)c[2] << 16) | ((Uint32)c[1] << 8) | c[0];
    }
    SDL_Texture *t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, s->w, s->h);
    if (t) {
        SDL_UpdateTexture(t, NULL, rgba, s->w * 4);
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);
    }
    free(rgba);
    if (!t) return NULL;

    int slot = s->cache_next % PALCACHE;
    if (s->cache[slot].tex) SDL_DestroyTexture(s->cache[slot].tex);
    s->cache[slot].tex = t; s->cache[slot].pal = pal;
    s->cache_next++;
    return t;
}

int spr_valid(int id)
{
    int sh = spr_sheet(id), ix = spr_index(id);
    return id >= 0 && sh >= 0 && sh < NSHEET && ix >= 0 && ix < sheet_cells(sh);
}

void spr_draw(SDL_Renderer *r, int id, ui_rect dst, int alpha, int pal)
{
    if (!spr_valid(id)) return;
    int sh = spr_sheet(id);
    if (sh < 0 || sh >= NSHEET) return;      /* spr_valid already said so; this is for the compiler,
                                                which cannot see across the call and warned about it */
    sheet_t *s = &SHEET[sh];
    SDL_Texture *t = sheet_tex(r, s, pal < 0 ? s->pal : pal);
    if (!t) return;
    int ix = spr_index(id);
    ui_rect src = ui_r((ix % s->cols) * s->cell, (ix / s->cols) * s->cell, s->cell, s->cell);
    SDL_SetTextureAlphaMod(t, (Uint8)alpha);
    ui_tex(t, src, dst);
    SDL_SetTextureAlphaMod(t, 255);
}

void spr_name(int id, char *out, int n)
{
    if (!spr_valid(id)) { snprintf(out, (size_t)n, "none"); return; }
    snprintf(out, (size_t)n, "%s #%d", SHEET[spr_sheet(id)].name, spr_index(id));
}

/* ------------------------------------------------------------------ the sprite picker */

static int *g_target, g_sheet, g_scroll;

void spr_pick_open(int *target)
{
    g_target = target; g_scroll = 0;
    if (target && spr_valid(*target)) g_sheet = spr_sheet(*target);
}
int spr_pick_active(void) { return g_target != NULL; }

void spr_pick_draw(SDL_Renderer *r, int winw, int winh)
{
    if (!g_target) return;
    ui_rect box = ui_r(winw / 2 - 430, winh / 2 - 300, 860, 600);
    if (box.x < 10) { box.x = 10; box.w = winw - 20; }
    if (box.y < 10) { box.y = 10; box.h = winh - 20; }

    ui_fill(ui_r(0, 0, winw, winh), (ui_col){ 0, 0, 0, 150 });
    ui_modal_set(box);
    ui_panel(box, "CHOOSE A PICTURE");

    if (!NSHEET) {
        ui_row1(26); ui_label("Nothing imported yet.");
        ui_row1(26); ui_label_dim("Drag a PNG from your folder onto this window.");
        ui_row1(30); if (ui_button("Close")) g_target = NULL;
        ui_panel_end(); ui_modal_clear(); return;
    }
    if (g_sheet >= NSHEET) g_sheet = 0;

    ui_rect in = ui_panel_rect();
    int tx = in.x;
    for (int i = 0; i < NSHEET; i++) {
        int tw = ui_text_w(SHEET[i].name) + 20;
        ui_rect t = ui_r(tx, in.y, tw, 26);
        if (i == g_sheet) ui_fill(t, UI_MINT_DIM);
        else if (ui_hover(t)) ui_fill(t, UI_EDGE);
        ui_line_rect(t, i == g_sheet ? UI_MINT : UI_EDGE);
        ui_draw_text_c(t, SHEET[i].name, i == g_sheet || ui_hover(t) ? UI_PALE : UI_MINT);
        if (ui_click(t)) { g_sheet = i; g_scroll = 0; }
        tx += tw + 4;
    }
    sheet_t *s = &SHEET[g_sheet];

    ui_rect grid = ui_r(in.x, in.y + 34, in.w, in.h - 34 - 40);
    ui_fill(grid, UI_SUNK);
    int z = s->cell >= 48 ? s->cell : (s->cell >= 24 ? s->cell * 2 : s->cell * 3);
    int per = grid.w / (z + 4); if (per < 1) per = 1;
    int n = sheet_cells(g_sheet), rows = (n + per - 1) / per;
    int maxs = rows * (z + 4) - grid.h; if (maxs < 0) maxs = 0;
    if (ui_hover(grid)) g_scroll -= ui_scroll_y() * 48;
    if (g_scroll > maxs) g_scroll = maxs;
    if (g_scroll < 0) g_scroll = 0;

    ui_clip(grid);
    int chosen = 0, have = 0;      /* "have" so SPR_NONE is a real answer, not a sentinel */
    for (int i = 0; i < n; i++) {
        int px = grid.x + (i % per) * (z + 4) + 2, py = grid.y + (i / per) * (z + 4) + 2 - g_scroll;
        if (py + z < grid.y || py > grid.y + grid.h) continue;
        ui_rect d = ui_r(px, py, z, z);
        int id = spr_encode(g_sheet, i);
        ui_fill(d, (ui_col){ 18, 22, 26, 255 });
        spr_draw(r, id, d, 255, s->pal);
        int hov = ui_hover(d) && ui_hover(grid);
        if (*g_target == id) ui_line_rect(ui_r(d.x - 2, d.y - 2, d.w + 4, d.h + 4), UI_MINT);
        else if (hov) ui_line_rect(d, UI_PALE);
        /* Closing the picker here would strand the rest of this loop - and the row below reads
           *g_target on its way past - so the choice is only remembered, and applied once the
           whole modal has finished drawing. */
        if (hov && ui_click(d)) { chosen = id; have = 1; }
    }
    ui_clip_off();
    ui_line_rect(grid, UI_EDGE);

    ui_rect foot = ui_r(in.x, in.y + in.h - 32, in.w, 30);
    char lbl[160];
    snprintf(lbl, sizeof lbl, "%d pictures of %dx%d   -   shown in palette %d, %s",
             n, s->cell, s->cell, s->pal, pal_name(s->pal));
    ui_draw_text(foot.x, foot.y + 6, lbl, UI_MINT_DIM);
    ui_rect pb = ui_r(foot.x + foot.w - 300, foot.y, 110, 26);
    ui_line_rect(pb, UI_MINT);
    ui_draw_text_c(pb, "palette...", ui_hover(pb) ? UI_PALE : UI_MINT);
    if (ui_click(pb)) pal_pick_open(&s->pal);

    ui_rect none = ui_r(foot.x + foot.w - 186, foot.y, 88, 26);
    ui_line_rect(none, UI_EDGE);
    ui_draw_text_c(none, "no picture", ui_hover(none) ? UI_PALE : UI_MINT_DIM);
    if (ui_click(none)) { chosen = SPR_NONE; have = 1; }
    ui_rect cancel = ui_r(foot.x + foot.w - 92, foot.y, 88, 26);
    ui_line_rect(cancel, UI_MINT);
    ui_draw_text_c(cancel, "cancel", ui_hover(cancel) ? UI_PALE : UI_MINT);
    if (ui_click(cancel)) g_target = NULL;

    ui_panel_end();
    ui_modal_clear();
    if (have) { *g_target = chosen; g_target = NULL; }
}

/* ------------------------------------------------------------------ the palette chooser */

static int *p_target, p_scroll;

const char *pal_pick_title(void)
{
    static char t[128];
    snprintf(t, sizeof t, "CHOOSE A PALETTE   -   the console has these %d and no others", NPAL);
    return t;
}
void pal_pick_open(int *t) { p_target = t; p_scroll = 0; }
int  pal_pick_active(void) { return p_target != NULL; }

void pal_pick_draw(SDL_Renderer *r, int winw, int winh)
{
    (void)r;
    if (!p_target) return;
    ui_rect box = ui_r(winw / 2 - 380, winh / 2 - 300, 760, 600);
    if (box.x < 10) { box.x = 10; box.w = winw - 20; }
    if (box.y < 10) { box.y = 10; box.h = winh - 20; }

    ui_fill(ui_r(0, 0, winw, winh), (ui_col){ 0, 0, 0, 160 });
    ui_modal_set(box);
    ui_panel(box, pal_pick_title());

    ui_rect in = ui_panel_rect();
    ui_rect list = ui_r(in.x, in.y, in.w, in.h - 36);
    ui_fill(list, UI_SUNK);
    int row = 30;
    int maxs = NPAL * row - list.h; if (maxs < 0) maxs = 0;
    if (ui_hover(list)) p_scroll -= ui_scroll_y() * 60;
    if (p_scroll > maxs) p_scroll = maxs;
    if (p_scroll < 0) p_scroll = 0;

    ui_clip(list);
    int chosen = -1;
    for (int p = 0; p < NPAL; p++) {
        int y = list.y + p * row - p_scroll;
        if (y + row < list.y || y > list.y + list.h) continue;
        ui_rect q = ui_r(list.x + 2, y + 1, list.w - 4, row - 2);
        int hov = ui_hover(q) && ui_hover(list);
        if (p == *p_target) ui_fill(q, UI_MINT_DIM);
        else if (hov) ui_fill(q, UI_EDGE);
        for (int s = 1; s <= 5; s++) {
            const unsigned char *c = pal_rgb(p, s);
            ui_fill(ui_r(q.x + 6 + (s - 1) * 26, q.y + 4, 24, row - 10),
                    (ui_col){ c[0], c[1], c[2], 255 });
        }
        char t[128];
        snprintf(t, sizeof t, "%2d  %s", p, pal_name(p));
        ui_draw_text(q.x + 148, q.y + 4, t, p == *p_target || hov ? UI_PALE : UI_MINT);
        const char *au = pal_author(p);
        if (au && *au) {
            char a[96]; snprintf(a, sizeof a, "by %s", au);
            ui_draw_text(q.x + q.w - ui_text_w(a) - 10, q.y + 4, a, UI_MINT_DIM);
        }
        /* Same as the sprite grid: remember it, apply it once the modal is done. Clearing
           p_target in here left the next row dereferencing a null pointer, which is why
           picking a colour used to take the editor down. */
        if (hov && ui_click(q)) chosen = p;
    }
    ui_clip_off();
    ui_line_rect(list, UI_EDGE);

    ui_rect cancel = ui_r(in.x + in.w - 92, in.y + in.h - 28, 88, 26);
    ui_line_rect(cancel, UI_MINT);
    ui_draw_text_c(cancel, "cancel", ui_hover(cancel) ? UI_PALE : UI_MINT);
    if (ui_click(cancel)) p_target = NULL;

    ui_panel_end();
    ui_modal_clear();
    if (chosen >= 0) { *p_target = chosen; p_target = NULL; }
}

/* ------------------------------------------------------------------ the fields */

int ui_palette_field(const char *label, int *pal)
{
    ui_rect row = ui_next();
    /* Give the label the room it needs and no more. Taking 46% of a narrow panel for the word
       "Show in" left the palette's name with seven characters for long names. */
    int lw = row.w * 46 / 100; if (lw > 300) lw = 300; if (lw < 54) lw = 54;
    { int need = ui_text_w(label) + 14; if (lw > need) lw = need; }
    ui_rect lab = ui_r(row.x, row.y, lw - 6, row.h);
    ui_rect ctl = ui_r(row.x + lw, row.y, row.w - lw, row.h);
    ui_draw_text(lab.x, lab.y + (lab.h - ui_line_h() + 4) / 2, label, UI_PALE);

    if (*pal < 0 || *pal >= NPAL) *pal = 0;
    int hov = ui_hover(ctl);
    ui_fill(ctl, UI_SUNK);
    for (int s = 1; s <= 5; s++) {
        const unsigned char *c = pal_rgb(*pal, s);
        ui_fill(ui_r(ctl.x + 3 + (s - 1) * 20, ctl.y + 3, 18, ctl.h - 6), (ui_col){ c[0], c[1], c[2], 255 });
    }
    char t[96];
    snprintf(t, sizeof t, "%d  %s", *pal, pal_name(*pal));
    ui_clip(ui_r(ctl.x + 108, ctl.y, ctl.w - 112, ctl.h));
    ui_draw_text(ctl.x + 110, ctl.y + (ctl.h - ui_line_h() + 4) / 2, t, hov ? UI_PALE : UI_MINT);
    ui_clip_off();
    ui_line_rect(ctl, hov ? UI_MINT : UI_EDGE);
    if (ui_click(ctl)) { pal_pick_open(pal); return 1; }
    return 0;
}

int ui_sprite_field(const char *label, int *id, SDL_Renderer *r)
{
    ui_rect row = ui_next();
    /* Give the label the room it needs and no more. Taking 46% of a narrow panel for the word
       "Show in" left the palette's name with seven characters for long names. */
    int lw = row.w * 46 / 100; if (lw > 300) lw = 300; if (lw < 54) lw = 54;
    { int need = ui_text_w(label) + 14; if (lw > need) lw = need; }
    ui_rect lab = ui_r(row.x, row.y, lw - 6, row.h);
    ui_rect ctl = ui_r(row.x + lw, row.y, row.w - lw, row.h);
    ui_draw_text(lab.x, lab.y + (lab.h - ui_line_h() + 4) / 2, label, UI_PALE);

    int th = row.h + 18;
    ui_rect thumb = ui_r(ctl.x, ctl.y - 9, th, th);
    ui_fill(thumb, UI_SUNK);
    if (spr_valid(*id)) spr_draw(r, *id, thumb, 255, -1);
    int hov = ui_hover(thumb);
    ui_line_rect(thumb, hov ? UI_MINT : UI_EDGE);

    ui_rect btn = ui_r(thumb.x + th + 6, ctl.y, ctl.w - th - 6, row.h);
    int bhov = ui_hover(btn);
    ui_line_rect(btn, bhov || hov ? UI_MINT : UI_EDGE);
    char nm[96], shown[160];
    spr_name(*id, nm, sizeof nm);
    snprintf(shown, sizeof shown, "%s%s", spr_valid(*id) ? "" : "click to choose  -  ", nm);
    ui_clip(btn);
    ui_draw_text(btn.x + 6, btn.y + (btn.h - ui_line_h() + 4) / 2, shown, bhov || hov ? UI_PALE : UI_MINT);
    ui_clip_off();

    if (ui_click(thumb) || ui_click(btn)) { spr_pick_open(id); return 1; }
    return 0;
}
