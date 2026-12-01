/* Apollo Editor - the Moonboy's game editor. Tileset tab.
 *
 * A native Windows/Linux program, built by the same CMake project as the emulator and linked against the
 * console's own core, so the palettes, the PNG loader and the cart packer are the real ones rather than a
 * second implementation that drifts. That also leaves the door open to running a cart inside the editor
 * later, since the core is already here.
 *
 * The tile scale is a brush setting, not a format: the console stores 8x8 tiles in a 64x64 grid and always
 * will. 16x16 is a lens over that -- four tiles to a cell -- so switching is free and costs no conversion.
 */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "microui.h"
#include "mu_sdl.h"
#include "moonboy.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#define MAX_TILES 64                 /* the sheet is at most 64 x 64 tiles of 8x8 = 512 x 512 px */
#define TILE_LIMIT 256               /* what the console's sheet holds */
#define APATH 1024                   /* every path buffer is this size, so nothing silently truncates */

/* Join a directory and a name. Returns 0 if the result would not fit, which the caller reports rather than
 * carrying on with a path that is quietly wrong. */
static int path_join(char *out, size_t cap, const char *dir, const char *name)
{
    size_t dl = strlen(dir), nl = strlen(name);
    if (dl + 1 + nl + 1 > cap) return 0;
    memcpy(out, dir, dl);
    out[dl] = '/';
    memcpy(out + dl + 1, name, nl + 1);
    return 1;
}

/* ---- tile behaviour ---------------------------------------------------------------------------------- */
enum { T_NORMAL, T_BLOCK, T_WATER, T_GRASS, T_HEAL, T_HURT, T_ICE, T_LEDGE, T_COUNT };
static const char *TYPE_NAME[T_COUNT] = {
    "Normal", "Blocking", "Water", "Tall grass", "Healing", "Hurting", "Ice", "Ledge" };
static const mu_Color TYPE_COL[T_COUNT] = {
    {90,96,117,255}, {228,100,122,255}, {90,169,230,255}, {134,212,154,255},
    {201,167,240,255}, {232,148,90,255}, {159,232,224,255}, {232,196,106,255} };
/* one number per type, meaning whatever that type needs: encounter %, heal amount, slide distance, ... */
static const char *TYPE_FIELD[T_COUNT] = {
    NULL, NULL, "Swimmable (0/1)", "Encounter %", "HP per step", "Damage per step", "Slide tiles", "Hop dir (0-3)" };
static const int TYPE_DEFAULT[T_COUNT] = { 0, 0, 0, 10, 1, 1, 4, 1 };

typedef struct { unsigned char type; int value; } cellprop_t;

/* ---- app state --------------------------------------------------------------------------------------- */
static struct {
    unsigned char *shade;            /* one shade 0..5 per pixel; 0 is see-through */
    int px_w, px_h;                  /* in pixels */
    int tw, th;                      /* in 8x8 tiles */
    char path[APATH];
    int off_palette;                 /* pixels that were not on a guide grey */
    int total_px, ragged;
    int scale;                       /* brush: 8 or 16 */
    int zoom;
    int sel_x, sel_y;                /* in brush cells; -1 for nothing */
    int pal;
    int distinct;                    /* tiles the sheet would cost */
    cellprop_t prop[MAX_TILES * MAX_TILES];     /* indexed by 8x8 cell, so it survives a scale change */
    SDL_Texture *tex;
    int tex_dirty;
    char msg[APATH + 96];
} A;

static const unsigned char GREY[5] = { 0x00, 0x40, 0x80, 0xBF, 0xFF };

/* ---- the tile budget --------------------------------------------------------------------------------- */
/* Count distinct 8x8 blocks over the whole sheet. Identical blocks are one tile on the console, which is why
 * a 16x16 tileset that reuses a grass corner forty times does not pay for it forty times. */
static int cmp64(const void *a, const void *b) { return memcmp(a, b, 64); }

static int count_distinct(void)
{
    if (!A.shade) return 0;
    int n = A.tw * A.th;
    unsigned char *keys = (unsigned char *)malloc((size_t)n * 64);
    if (!keys) return 0;
    int k = 0;
    for (int ty = 0; ty < A.th; ty++)
        for (int tx = 0; tx < A.tw; tx++) {
            unsigned char *d = keys + (size_t)k * 64;
            int blank = 1;
            for (int y = 0; y < 8; y++)
                for (int x = 0; x < 8; x++) {
                    unsigned char s = A.shade[(ty * 8 + y) * A.px_w + tx * 8 + x];
                    d[y * 8 + x] = s;
                    if (s) blank = 0;
                }
            if (!blank) k++;                     /* an empty tile is tile 0 and costs nothing */
        }
    qsort(keys, (size_t)k, 64, cmp64);
    int distinct = 0;
    for (int i = 0; i < k; i++)
        if (i == 0 || memcmp(keys + (size_t)i * 64, keys + (size_t)(i - 1) * 64, 64)) distinct++;
    free(keys);
    return distinct;
}

/* ---- loading ----------------------------------------------------------------------------------------- */
static int load_png(const char *path)
{
    int w, h, comp;
    unsigned char *px = stbi_load(path, &w, &h, &comp, 4);
    if (!px) { snprintf(A.msg, sizeof A.msg, "Could not read %.900s", path); return 0; }
    if (w > MAX_TILES * 8 || h > MAX_TILES * 8) {
        snprintf(A.msg, sizeof A.msg, "%d x %d is larger than the %d x %d the sheet allows",
                 w, h, MAX_TILES * 8, MAX_TILES * 8);
        stbi_image_free(px); return 0;
    }
    free(A.shade);
    A.shade = (unsigned char *)calloc((size_t)w * h, 1);
    A.px_w = w; A.px_h = h; A.tw = w / 8; A.th = h / 8;
    A.total_px = w * h; A.off_palette = 0; A.ragged = (w % 8) || (h % 8);

    /* Snap every pixel to the nearest guide grey and count the ones that were not already on one. Art that is
     * close still works; art that is nowhere near gets told so rather than quietly mangled. */
    for (int i = 0; i < w * h; i++) {
        if (px[i * 4 + 3] < 128) { A.shade[i] = 0; continue; }
        int lum = (px[i*4] * 299 + px[i*4+1] * 587 + px[i*4+2] * 114) / 1000;
        int best = 0, bd = 1 << 30;
        for (int s = 0; s < 5; s++) { int d = abs(lum - GREY[s]); if (d < bd) { bd = d; best = s; } }
        if (bd > 10) A.off_palette++;
        A.shade[i] = (unsigned char)(best + 1);
    }
    stbi_image_free(px);
    snprintf(A.path, sizeof A.path, "%s", path);
    memset(A.prop, 0, sizeof A.prop);
    A.sel_x = A.sel_y = -1;
    A.distinct = count_distinct();
    A.tex_dirty = 1;
    A.msg[0] = 0;
    return 1;
}

/* ---- drawing the sheet ------------------------------------------------------------------------------- */
static void rebuild_texture(SDL_Renderer *r)
{
    if (A.tex) { SDL_DestroyTexture(A.tex); A.tex = NULL; }
    if (!A.shade) return;
    uint8_t lib[MB_NUM_COLORS][3];
    mb_library_rgb(lib);
    Uint32 *px = (Uint32 *)malloc((size_t)A.px_w * A.px_h * 4);
    if (!px) return;
    for (int i = 0; i < A.px_w * A.px_h; i++) {
        unsigned char s = A.shade[i];
        if (!s) { px[i] = 0; continue; }
        const uint8_t *c = lib[A.pal * MB_PAL_COLORS + (s - 1)];
        px[i] = 0xFF000000u | ((Uint32)c[0] << 16) | ((Uint32)c[1] << 8) | c[2];
    }
    A.tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, A.px_w, A.px_h);
    if (A.tex) {
        SDL_UpdateTexture(A.tex, NULL, px, A.px_w * 4);
        SDL_SetTextureBlendMode(A.tex, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(A.tex, SDL_ScaleModeNearest);
    }
    free(px);
    A.tex_dirty = 0;
}

/* ---- a file browser ---------------------------------------------------------------------------------- */
/* Built in rather than native: SDL2 has no file dialog, and a dialog that needs GTK on Linux and a COM call
 * on Windows is three ways to fail. This works identically everywhere and has no dependencies. */
#ifdef _WIN32
#  include <windows.h>
#else
#  include <dirent.h>
#  include <unistd.h>
#endif

#define MAX_ENTRIES 512
static struct {
    int open;
    char dir[APATH];
    char name[MAX_ENTRIES][256];
    char full[APATH];
    unsigned char isdir[MAX_ENTRIES];
    int n;
} FB;

static int entry_cmp(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }

static int has_suffix_ci(const char *s, const char *suf)
{
    size_t ls = strlen(s), lf = strlen(suf);
    if (ls < lf) return 0;
    for (size_t i = 0; i < lf; i++) {
        char c = s[ls - lf + i], d = suf[i];
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c != d) return 0;
    }
    return 1;
}

static void fb_scan(void)
{
    A.msg[0] = 0;
    FB.n = 0;
    snprintf(FB.name[FB.n], sizeof FB.name[0], "..");
    FB.isdir[FB.n++] = 1;
#ifdef _WIN32
    char pat[1200];
    snprintf(pat, sizeof pat, "%s\\*", FB.dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
            int isd = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (!isd && !has_suffix_ci(fd.cFileName, ".png")) continue;
            if (FB.n >= MAX_ENTRIES) break;
            snprintf(FB.name[FB.n], sizeof FB.name[0], "%s", fd.cFileName);
            FB.isdir[FB.n++] = (unsigned char)isd;
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
#else
    DIR *d = opendir(FB.dir);
    if (d) {
        struct dirent *e;
        while ((e = readdir(d)) && FB.n < MAX_ENTRIES) {
            if (e->d_name[0] == '.') continue;
            if (!path_join(FB.full, sizeof FB.full, FB.dir, e->d_name)) continue;
            int isd = 0;
            DIR *t = opendir(FB.full);
            if (t) { isd = 1; closedir(t); }
            if (!isd && !has_suffix_ci(e->d_name, ".png")) continue;
            snprintf(FB.name[FB.n], sizeof FB.name[0], "%s", e->d_name);
            FB.isdir[FB.n++] = (unsigned char)isd;
        }
        closedir(d);
    }
#endif
    if (FB.n > 2) qsort(FB.name[1], (size_t)FB.n - 1, sizeof FB.name[0], entry_cmp);
}

static void fb_enter(const char *name)
{
    char next[APATH];
    if (!strcmp(name, "..")) {
        snprintf(next, sizeof next, "%s", FB.dir);
        char *slash = strrchr(next, '/');
#ifdef _WIN32
        char *bs = strrchr(next, '\\');
        if (bs > slash) slash = bs;
#endif
        if (slash && slash != next) *slash = 0; else snprintf(next, sizeof next, "/");
    } else if (!path_join(next, sizeof next, FB.dir, name)) {
        snprintf(A.msg, sizeof A.msg, "That path is too long to open.");
        return;
    }
    snprintf(FB.dir, sizeof FB.dir, "%s", next);
    fb_scan();
}

/* ---- saving ------------------------------------------------------------------------------------------ */
static int save_project(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) { snprintf(A.msg, sizeof A.msg, "Could not write %.900s", path); return 0; }
    fprintf(f, "{\n  \"apollo\": \"tileset/1\",\n");
    fprintf(f, "  \"note\": \"Tile scale is a brush setting; the console stores 8x8.\",\n");
    fprintf(f, "  \"source\": \"%s\",\n", A.path);
    fprintf(f, "  \"scale\": %d,\n  \"palette\": %d,\n", A.scale, A.pal);
    fprintf(f, "  \"sheet\": { \"tilesWide\": %d, \"tilesHigh\": %d, \"tilesUsed\": %d, \"limit\": %d },\n",
            A.tw, A.th, A.distinct, TILE_LIMIT);
    fprintf(f, "  \"behaviours\": [\n");
    int first = 1;
    for (int ty = 0; ty < A.th; ty++)
        for (int tx = 0; tx < A.tw; tx++) {
            cellprop_t *p = &A.prop[ty * MAX_TILES + tx];
            if (!p->type) continue;
            fprintf(f, "%s    { \"x\": %d, \"y\": %d, \"type\": \"%s\", \"value\": %d }",
                    first ? "" : ",\n", tx, ty, TYPE_NAME[p->type], p->value);
            first = 0;
        }
    fprintf(f, "%s  ]\n}\n", first ? "" : "\n");
    fclose(f);
    snprintf(A.msg, sizeof A.msg, "Saved %.900s", path);
    return 1;
}

/* ---- the sheet view ---------------------------------------------------------------------------------- */
#define TOPBAR_H 64
#define SIDE_W   290

static SDL_Rect sheet_area(int win_w, int win_h)
{
    SDL_Rect r = { 12, TOPBAR_H + 12, win_w - SIDE_W - 24, win_h - TOPBAR_H - 24 };
    if (r.w < 80) r.w = 80;
    if (r.h < 80) r.h = 80;
    return r;
}

static void draw_sheet(SDL_Renderer *r, int win_w, int win_h)
{
    SDL_Rect area = sheet_area(win_w, win_h);
    SDL_SetRenderDrawColor(r, 20, 23, 32, 255);
    SDL_RenderFillRect(r, &area);
    SDL_SetRenderDrawColor(r, 43, 48, 64, 255);
    SDL_RenderDrawRect(r, &area);
    if (!A.shade || !A.tex) return;

    int z = A.zoom;
    SDL_Rect dst = { area.x + (area.w - A.px_w * z) / 2, area.y + (area.h - A.px_h * z) / 2,
                     A.px_w * z, A.px_h * z };
    if (dst.x < area.x) dst.x = area.x;
    if (dst.y < area.y) dst.y = area.y;
    SDL_RenderSetClipRect(r, &area);
    SDL_RenderCopy(r, A.tex, NULL, &dst);

    /* the 8x8 grid is always faintly there, because it is what the console actually stores */
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 18);
    for (int x = 0; x <= A.px_w; x += 8)
        SDL_RenderDrawLine(r, dst.x + x * z, dst.y, dst.x + x * z, dst.y + dst.h);
    for (int y = 0; y <= A.px_h; y += 8)
        SDL_RenderDrawLine(r, dst.x, dst.y + y * z, dst.x + dst.w, dst.y + y * z);
    if (A.scale == 16) {
        SDL_SetRenderDrawColor(r, 255, 255, 255, 46);
        for (int x = 0; x <= A.px_w; x += 16)
            SDL_RenderDrawLine(r, dst.x + x * z, dst.y, dst.x + x * z, dst.y + dst.h);
        for (int y = 0; y <= A.px_h; y += 16)
            SDL_RenderDrawLine(r, dst.x, dst.y + y * z, dst.x + dst.w, dst.y + y * z);
    }

    /* a tab of colour on every tile that has been given a behaviour */
    int step = A.scale / 8, tab = z * 2 < 4 ? 4 : z * 2;
    for (int ty = 0; ty < A.th; ty += step)
        for (int tx = 0; tx < A.tw; tx += step) {
            cellprop_t *p = &A.prop[ty * MAX_TILES + tx];
            if (!p->type) continue;
            mu_Color c = TYPE_COL[p->type];
            SDL_SetRenderDrawColor(r, c.r, c.g, c.b, 235);
            SDL_Rect t = { dst.x + tx * 8 * z + 2, dst.y + ty * 8 * z + 2, tab, tab };
            SDL_RenderFillRect(r, &t);
        }

    if (A.sel_x >= 0) {
        SDL_SetRenderDrawColor(r, 125, 149, 222, 255);
        SDL_Rect s = { dst.x + A.sel_x * A.scale * z, dst.y + A.sel_y * A.scale * z,
                       A.scale * z, A.scale * z };
        SDL_RenderDrawRect(r, &s);
        s.x--; s.y--; s.w += 2; s.h += 2;
        SDL_RenderDrawRect(r, &s);
    }
    SDL_RenderSetClipRect(r, NULL);
}

static void sheet_click(int mx, int my, int win_w, int win_h)
{
    if (!A.shade) return;
    SDL_Rect area = sheet_area(win_w, win_h);
    if (mx < area.x || my < area.y || mx >= area.x + area.w || my >= area.y + area.h) return;
    int z = A.zoom;
    int ox = area.x + (area.w - A.px_w * z) / 2, oy = area.y + (area.h - A.px_h * z) / 2;
    if (ox < area.x) ox = area.x;
    if (oy < area.y) oy = area.y;
    int px = (mx - ox) / z, py = (my - oy) / z;
    if (px < 0 || py < 0 || px >= A.px_w || py >= A.px_h) return;
    A.sel_x = px / A.scale; A.sel_y = py / A.scale;
}

/* ---- the panels -------------------------------------------------------------------------------------- */
static void topbar(mu_Context *ctx, int win_w)
{
    if (mu_begin_window_ex(ctx, "topbar", mu_rect(0, 0, win_w, TOPBAR_H),
                           MU_OPT_NOTITLE | MU_OPT_NORESIZE | MU_OPT_NOCLOSE | MU_OPT_NOSCROLL)) {
        mu_layout_row(ctx, 8, (int[]){ 112, 52, 58, 250, 16, 176, 62, -1 }, 26);

        mu_text(ctx, "APOLLO  tileset");

        /* Scale is a brush, not a format: the console stores 8x8 either way, so this costs no conversion. */
        for (int sc = 8; sc <= 16; sc += 8) {
            char lab[12]; snprintf(lab, sizeof lab, "%dx%d", sc, sc);
            mu_Color save = ctx->style->colors[MU_COLOR_BUTTON];
            mu_Color savet = ctx->style->colors[MU_COLOR_TEXT];
            if (A.scale == sc) {
                ctx->style->colors[MU_COLOR_BUTTON] = mu_color(125, 149, 222, 255);
                ctx->style->colors[MU_COLOR_TEXT]   = mu_color(17, 19, 27, 255);
            }
            if (mu_button(ctx, lab)) { A.scale = sc; A.sel_x = A.sel_y = -1; }
            ctx->style->colors[MU_COLOR_BUTTON] = save;
            ctx->style->colors[MU_COLOR_TEXT]   = savet;
        }

        /* The tile meter. This is the number that decides whether a tileset can be exported at all, so it is
         * a bar rather than a line of text: it has to be seen filling up while there is still time to act. */
        {
            mu_Rect r = mu_layout_next(ctx);
            int over = A.distinct > TILE_LIMIT;
            mu_Color fill = over ? mu_color(228, 100, 122, 255)
                          : A.distinct > TILE_LIMIT * 4 / 5 ? mu_color(232, 196, 106, 255)
                          : mu_color(134, 212, 154, 255);
            mu_draw_rect(ctx, r, mu_color(13, 15, 22, 255));
            int frac = A.distinct >= TILE_LIMIT ? r.w : r.w * A.distinct / TILE_LIMIT;
            mu_draw_rect(ctx, mu_rect(r.x, r.y, frac, r.h), fill);
            if (over) {   /* a hatch mark where the limit sits, so you can see how far past it you are */
                mu_draw_rect(ctx, mu_rect(r.x + r.w - 2, r.y, 2, r.h), mu_color(255, 255, 255, 160));
            }
            char lab[72];
            snprintf(lab, sizeof lab, "%d / %d tiles%s", A.distinct, TILE_LIMIT, over ? "  OVER" : "");
            mu_draw_control_text(ctx, lab, r, MU_COLOR_TEXT, MU_OPT_ALIGNCENTER);
        }

        mu_label(ctx, "");

        char pal[80];
        snprintf(pal, sizeof pal, "%02d  %s", A.pal, mb_palette_name(A.pal));
        if (mu_button(ctx, pal)) { A.pal = (A.pal + 1) % MB_NUM_PALETTES; A.tex_dirty = 1; }

        if (mu_button(ctx, "Open")) { FB.open = 1; fb_scan(); }

        if (A.shade) {
            if (mu_button(ctx, "Save project")) {
                int n = snprintf(FB.full, sizeof FB.full, "%s.apollo.json", A.path);
                if (n > 0 && (size_t)n < sizeof FB.full) save_project(FB.full);
                else snprintf(A.msg, sizeof A.msg, "That path is too long to save beside.");
            }
        } else {
            mu_label(ctx, "");
        }
        mu_end_window(ctx);
    }
}

static void inspector(mu_Context *ctx, int win_w, int win_h)
{
    if (mu_begin_window_ex(ctx, "Inspector", mu_rect(win_w - SIDE_W, TOPBAR_H, SIDE_W, win_h - TOPBAR_H),
                           MU_OPT_NORESIZE | MU_OPT_NOCLOSE)) {
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);

        if (A.msg[0]) mu_text(ctx, A.msg);

        if (!A.shade) {
            mu_text(ctx, "No artwork open.\n\nOpen a PNG drawn in the five import greys: "
                         "000000, 404040, 808080, BFBFBF, FFFFFF, plus transparency. "
                         "They are in the palette pack as \"Moonboy import greys\".");
            mu_end_window(ctx);
            return;
        }

        if (A.distinct > TILE_LIMIT) {
            char w[160];
            snprintf(w, sizeof w, "OVER BUDGET by %d tiles. The console's sheet holds %d. "
                                  "Repeat more blocks or cut the tileset down.",
                     A.distinct - TILE_LIMIT, TILE_LIMIT);
            mu_text(ctx, w);
        }
        if (A.off_palette) {
            char w[200];
            snprintf(w, sizeof w, "%.1f%% of pixels were not on the import palette and have been snapped to "
                                  "the nearest grey.", A.off_palette * 100.0 / (A.total_px ? A.total_px : 1));
            mu_text(ctx, w);
        }
        if (A.ragged) mu_text(ctx, "The image is not a whole number of 8 px tiles; the remainder is ignored.");

        if (mu_header_ex(ctx, "Sheet", MU_OPT_EXPANDED)) {
            char s[200];
            snprintf(s, sizeof s, "%d x %d px\n%d x %d tiles of 8\n%d x %d cells at %d",
                     A.px_w, A.px_h, A.tw, A.th, A.px_w / A.scale, A.px_h / A.scale, A.scale);
            mu_text(ctx, s);
        }

        if (mu_header_ex(ctx, "Selected", MU_OPT_EXPANDED)) {
            if (A.sel_x < 0) {
                mu_text(ctx, "Click a cell in the sheet.");
            } else {
                int step = A.scale / 8, tx = A.sel_x * step, ty = A.sel_y * step;
                char s[120];
                snprintf(s, sizeof s, "cell %d, %d", A.sel_x, A.sel_y);
                mu_text(ctx, s);

                cellprop_t *p = &A.prop[ty * MAX_TILES + tx];
                mu_text(ctx, "Behaviour");
                mu_layout_row(ctx, 2, (int[]){ -1, -1 }, 0);
                for (int t = 0; t < T_COUNT; t++) {
                    mu_Color save = ctx->style->colors[MU_COLOR_BUTTON];
                    if (p->type == t) ctx->style->colors[MU_COLOR_BUTTON] = TYPE_COL[t];
                    if (mu_button(ctx, TYPE_NAME[t])) {
                        p->type = (unsigned char)t;
                        p->value = TYPE_DEFAULT[t];
                    }
                    ctx->style->colors[MU_COLOR_BUTTON] = save;
                }
                mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
                if (TYPE_FIELD[p->type]) {
                    mu_text(ctx, TYPE_FIELD[p->type]);
                    mu_Real v = (mu_Real)p->value;
                    if (mu_slider_ex(ctx, &v, 0, 100, 1, "%.0f", 0)) p->value = (int)v;
                }
            }
        }

        if (mu_header_ex(ctx, "Palette", MU_OPT_EXPANDED)) {
            char s[160];
            snprintf(s, sizeof s, "%02d  %s\nby %s", A.pal, mb_palette_name(A.pal), mb_palette_author(A.pal));
            mu_text(ctx, s);
            uint8_t lib[MB_NUM_COLORS][3];
            mb_library_rgb(lib);
            mu_layout_row(ctx, 5, (int[]){ 46, 46, 46, 46, 46 }, 22);
            for (int i = 0; i < MB_PAL_COLORS; i++) {
                const uint8_t *c = lib[A.pal * MB_PAL_COLORS + i];
                mu_draw_rect(ctx, mu_layout_next(ctx), mu_color(c[0], c[1], c[2], 255));
            }
            mu_layout_row(ctx, 2, (int[]){ -70, -1 }, 0);
            if (mu_button(ctx, "Previous")) { A.pal = (A.pal + MB_NUM_PALETTES - 1) % MB_NUM_PALETTES; A.tex_dirty = 1; }
            if (mu_button(ctx, "Next"))     { A.pal = (A.pal + 1) % MB_NUM_PALETTES; A.tex_dirty = 1; }
        }
        mu_end_window(ctx);
    }
}

static void filebrowser(mu_Context *ctx, int win_w, int win_h)
{
    if (!FB.open) return;
    int w = 520, h = 420;
    if (mu_begin_window_ex(ctx, "Open artwork", mu_rect((win_w - w) / 2, (win_h - h) / 2, w, h),
                           MU_OPT_NORESIZE)) {
        if (!ctx->hover_root || 1) { /* the window's own close box is handled by microui */ }
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
        mu_text(ctx, FB.dir);
        mu_layout_row(ctx, 1, (int[]){ -1 }, -1);
        mu_begin_panel(ctx, "files");
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
        for (int i = 0; i < FB.n; i++) {
            char lab[300];
            snprintf(lab, sizeof lab, "%s%s", FB.isdir[i] ? "[ ] " : "    ", FB.name[i]);
            if (mu_button(ctx, lab)) {
                if (FB.isdir[i]) { fb_enter(FB.name[i]); }
                else {
                    if (!path_join(FB.full, sizeof FB.full, FB.dir, FB.name[i]))
                        snprintf(A.msg, sizeof A.msg, "That path is too long to open.");
                    else if (load_png(FB.full)) FB.open = 0;
                }
                break;
            }
        }
        mu_end_panel(ctx);
        mu_end_window(ctx);
    } else {
        FB.open = 0;
    }
}

/* ---- main -------------------------------------------------------------------------------------------- */
static void style_dark(mu_Context *ctx)
{
    mu_Color *c = ctx->style->colors;
    c[MU_COLOR_TEXT]        = mu_color(231, 234, 244, 255);
    c[MU_COLOR_BORDER]      = mu_color(43, 48, 64, 255);
    c[MU_COLOR_WINDOWBG]    = mu_color(24, 27, 38, 255);
    c[MU_COLOR_TITLEBG]     = mu_color(30, 34, 48, 255);
    c[MU_COLOR_TITLETEXT]   = mu_color(141, 148, 171, 255);
    c[MU_COLOR_PANELBG]     = mu_color(17, 19, 27, 255);
    c[MU_COLOR_BUTTON]      = mu_color(30, 34, 48, 255);
    c[MU_COLOR_BUTTONHOVER] = mu_color(42, 48, 68, 255);
    c[MU_COLOR_BUTTONFOCUS] = mu_color(125, 149, 222, 255);
    c[MU_COLOR_BASE]        = mu_color(17, 19, 27, 255);
    c[MU_COLOR_BASEHOVER]   = mu_color(30, 34, 48, 255);
    c[MU_COLOR_BASEFOCUS]   = mu_color(42, 48, 68, 255);
    c[MU_COLOR_SCROLLBASE]  = mu_color(17, 19, 27, 255);
    c[MU_COLOR_SCROLLTHUMB] = mu_color(52, 58, 78, 255);
    ctx->style->padding = 6;
    ctx->style->spacing = 6;
    ctx->style->size.y = 22;
}

int main(int argc, char **argv)
{
    A.scale = 16; A.zoom = 3; A.sel_x = A.sel_y = -1; A.pal = 0;
    snprintf(FB.dir, sizeof FB.dir, "%s", ".");
#ifdef _WIN32
    GetCurrentDirectoryA(sizeof FB.dir, FB.dir);
#else
    if (!getcwd(FB.dir, sizeof FB.dir)) snprintf(FB.dir, sizeof FB.dir, "/");
#endif

    int headless = 0;
    const char *shot = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--headless")) headless = 1;
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else if (!strcmp(argv[i], "--help")) {
            printf("Apollo Editor - Moonboy tileset tab\n"
                   "  apollo [FILE.png] [--headless] [--shot OUT.png]\n"
                   "  --headless   load the file, print the tile budget, exit (for tests)\n"
                   "  --shot FILE  draw one frame to a PNG and exit, so the UI can be looked at\n");
            return 0;
        }
        else load_png(argv[i]);
    }
    if (headless) {
        printf("tiles=%d limit=%d over=%d offpalette=%d size=%dx%d\n",
               A.distinct, TILE_LIMIT, A.distinct > TILE_LIMIT ? A.distinct - TILE_LIMIT : 0,
               A.off_palette, A.px_w, A.px_h);
        return A.distinct > TILE_LIMIT ? 1 : 0;
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_Window *win = SDL_CreateWindow("Apollo Editor", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       1180, 760, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!win || !ren) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    if (!mus_init(ren)) { fprintf(stderr, "could not build the UI atlas\n"); return 1; }

    mu_Context *ctx = (mu_Context *)malloc(sizeof(mu_Context));
    mu_init(ctx);
    ctx->text_width = mus_text_width;
    ctx->text_height = mus_text_height;
    style_dark(ctx);

    /* One frame to a file. The editor is a window, so without this there is no way to see what was built
     * before handing it over, and a UI nobody has looked at is a UI nobody has checked. */
    if (shot) {
        for (int warm = 0; warm < 2; warm++) {          /* microui settles its layout on the second pass */
            int w, h; SDL_GetWindowSize(win, &w, &h);
            mu_begin(ctx); topbar(ctx, w); inspector(ctx, w, h); filebrowser(ctx, w, h); mu_end(ctx);
            if (A.tex_dirty) rebuild_texture(ren);
            SDL_SetRenderDrawColor(ren, 17, 19, 27, 255);
            SDL_RenderClear(ren);
            draw_sheet(ren, w, h);
            mus_render(ren, ctx);
        }
        int w, h; SDL_GetRendererOutputSize(ren, &w, &h);
        unsigned char *px = (unsigned char *)malloc((size_t)w * h * 4);
        if (px && SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ABGR8888, px, w * 4) == 0)
            stbi_write_png(shot, w, h, 4, px, w * 4);
        else
            fprintf(stderr, "could not read the frame back: %s\n", SDL_GetError());
        free(px);
        mus_shutdown();
        SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
        return 0;
    }

    SDL_StartTextInput();
    for (int running = 1; running; ) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = 0;
            if (e.type == SDL_MOUSEWHEEL && !ctx->hover_root) {
                A.zoom += e.wheel.y > 0 ? 1 : -1;
                if (A.zoom < 1) A.zoom = 1;
                if (A.zoom > 16) A.zoom = 16;
            }
            if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT && !ctx->hover_root) {
                int w, h; SDL_GetWindowSize(win, &w, &h);
                sheet_click(e.button.x, e.button.y, w, h);
            }
            if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_TAB && A.shade) {
                A.scale = A.scale == 8 ? 16 : 8; A.sel_x = A.sel_y = -1;
            }
            mus_handle_event(ctx, &e);
        }

        int w, h; SDL_GetWindowSize(win, &w, &h);
        mu_begin(ctx);
        topbar(ctx, w);
        inspector(ctx, w, h);
        filebrowser(ctx, w, h);
        mu_end(ctx);

        if (A.tex_dirty) rebuild_texture(ren);
        SDL_SetRenderDrawColor(ren, 17, 19, 27, 255);
        SDL_RenderClear(ren);
        draw_sheet(ren, w, h);
        mus_render(ren, ctx);
        SDL_RenderPresent(ren);
    }

    mus_shutdown();
    if (A.tex) SDL_DestroyTexture(A.tex);
    free(A.shade); free(ctx);
    SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
    return 0;
}
