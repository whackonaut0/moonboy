/* Moon Studio - the Moonboy's game editor.
 *
 * A native Windows and Linux program, built by the same CMake project as the emulator and linked against the
 * console's own core, so the palettes, the PNG loader and the cart packer are the real ones rather than a
 * second implementation free to drift.
 *
 * Tile scale is a brush setting, not a format: the console stores 8x8 tiles in a 64x64 grid and always will.
 * 16x16 is a lens over that -- four tiles to a cell -- so switching costs no conversion, and a map can be
 * painted at both scales.
 */
#include "moonstudio_legacy.h"
#include "mu_sdl.h"
#include <stdarg.h>

/* stb_image is already compiled into mb_host (mb_pack.c), with STBI_NO_STDIO, so files are read here and
 * decoded from memory. */
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb_image.h"
#include "mb_pack.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#ifdef _WIN32
#  include <windows.h>
#else
#  include <dirent.h>
#  include <unistd.h>
#endif

app_t A;
const unsigned char GREY[5] = { 0x00, 0x40, 0x80, 0xBF, 0xFF };

const char *TAB_NAME[TAB_COUNT]   = { "Tileset", "Map", "Actors", "Triggers", "UI", "Sound", "Music" };
const char *TYPE_NAME[T_COUNT]    = { "Normal", "Blocking", "Water", "Tall grass", "Healing", "Hurting",
                                      "Ice", "Ledge" };
const mu_Color TYPE_COL[T_COUNT]  = { {90,96,117,255}, {228,100,122,255}, {90,169,230,255}, {134,212,154,255},
                                      {201,167,240,255}, {232,148,90,255}, {159,232,224,255}, {232,196,106,255} };
const char *TYPE_FIELD[T_COUNT]   = { NULL, NULL, "Swimmable (0/1)", "Encounter %", "HP per step",
                                      "Damage per step", "Slide tiles", "Hop direction (0-3)" };
const int TYPE_DEFAULT[T_COUNT]   = { 0, 0, 0, 10, 1, 1, 4, 1 };
const char *LAYER_NAME[L_COUNT]   = { "1 Ground", "2 Detail", "3 Actors", "4 Canopy" };
const char *MOVE_NAME[MOVE_COUNT] = { "Still", "Patrol across", "Patrol up and down", "Wander", "Chase player",
                                      "Flee player" };
const char *WHEN_NAME[WHEN_COUNT] = { "Player touches", "Enemy touches", "Shot", "Looted", "Interacted with",
                                      "Area entered" };
const char *DO_NAME[DO_COUNT]     = { "Nothing", "Show text", "Warp", "Give item", "Take item", "Spawn actor",
                                      "Play sound", "Play music", "Set flag", "Heal", "Hurt" };
const char *UI_KIND_NAME[UI_KIND_COUNT] = { "Sprite", "Text", "Bar", "Counter" };
const char *SHOW_NAME[SHOW_COUNT] = { "Always", "When hurt", "In menus", "In dialogue", "Never" };
const char *FX_NAME[FX_COUNT]     = { "none", "slide", "vibrato", "drop", "fade in", "fade out", "tie" };

void note(const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    vsnprintf(A.msg, sizeof A.msg, fmt, ap);
    va_end(ap);
}

/* ---- the tile budget --------------------------------------------------------------------------------- */
/* Count distinct 8x8 blocks over the whole sheet. Identical blocks are one tile on the console, which is why
 * a 16x16 tileset that reuses a grass corner forty times does not pay for it forty times. */
static int cmp64(const void *a, const void *b) { return memcmp(a, b, 64); }

int count_distinct(void)
{
    if (!A.p.shade) return 0;
    int n = A.p.tw * A.p.th;
    if (n <= 0) return 0;
    unsigned char *keys = (unsigned char *)malloc((size_t)n * 64);
    if (!keys) return 0;
    int k = 0;
    for (int ty = 0; ty < A.p.th; ty++)
        for (int tx = 0; tx < A.p.tw; tx++) {
            unsigned char *d = keys + (size_t)k * 64;
            int blank = 1;
            for (int y = 0; y < 8; y++)
                for (int x = 0; x < 8; x++) {
                    unsigned char s = A.p.shade[(ty * 8 + y) * A.p.px_w + tx * 8 + x];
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

/* ---- loading artwork --------------------------------------------------------------------------------- */
int load_png(const char *path)
{
    size_t flen = 0;
    uint8_t *file = mb_read_file(path, &flen);
    if (!file) { note("Could not read %.900s", path); return 0; }
    int w, h, comp;
    unsigned char *px = stbi_load_from_memory(file, (int)flen, &w, &h, &comp, 4);
    free(file);
    if (!px) { note("%.880s is not a PNG this can read", path); return 0; }
    if (w > MAX_TILES * 8 || h > MAX_TILES * 8) {
        note("%d x %d is larger than the %d x %d the sheet allows", w, h, MAX_TILES * 8, MAX_TILES * 8);
        stbi_image_free(px); return 0;
    }
    free(A.p.shade);
    A.p.shade = (unsigned char *)calloc((size_t)w * h, 1);
    A.p.px_w = w; A.p.px_h = h; A.p.tw = w / 8; A.p.th = h / 8;
    A.p.total_px = w * h; A.p.off_palette = 0; A.p.ragged = (w % 8) || (h % 8);

    /* Snap every pixel to the nearest guide grey and count the ones that were not already on one. Art that is
     * close still works; art that is nowhere near gets told so rather than quietly mangled. */
    for (int i = 0; i < w * h; i++) {
        if (px[i * 4 + 3] < 128) { A.p.shade[i] = 0; continue; }
        int lum = (px[i*4] * 299 + px[i*4+1] * 587 + px[i*4+2] * 114) / 1000;
        int best = 0, bd = 1 << 30;
        for (int s = 0; s < 5; s++) { int d = abs(lum - GREY[s]); if (d < bd) { bd = d; best = s; } }
        if (bd > 10) A.p.off_palette++;
        A.p.shade[i] = (unsigned char)(best + 1);
    }
    stbi_image_free(px);
    snprintf(A.p.sheet_path, sizeof A.p.sheet_path, "%s", path);
    A.sel_x = A.sel_y = -1;
    A.brush_tx = A.brush_ty = 0;
    A.p.distinct = count_distinct();
    A.tex_dirty = 1; A.dirty = 1;
    note("Loaded %d x %d, %d tiles used", w, h, A.p.distinct);
    return 1;
}

/* ---- drawing the sheet ------------------------------------------------------------------------------- */
void rebuild_texture(SDL_Renderer *r)
{
    if (A.tex) { SDL_DestroyTexture(A.tex); A.tex = NULL; }
    A.tex_dirty = 0;
    if (!A.p.shade) return;
    uint8_t lib[MB_NUM_COLORS][3];
    mb_library_rgb(lib);
    Uint32 *px = (Uint32 *)malloc((size_t)A.p.px_w * A.p.px_h * 4);
    if (!px) return;
    for (int i = 0; i < A.p.px_w * A.p.px_h; i++) {
        unsigned char s = A.p.shade[i];
        if (!s) { px[i] = 0; continue; }
        const uint8_t *c = lib[A.pal * MB_PAL_COLORS + (s - 1)];
        px[i] = 0xFF000000u | ((Uint32)c[0] << 16) | ((Uint32)c[1] << 8) | c[2];
    }
    A.tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, A.p.px_w, A.p.px_h);
    if (A.tex) {
        SDL_UpdateTexture(A.tex, NULL, px, A.p.px_w * 4);
        SDL_SetTextureBlendMode(A.tex, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(A.tex, SDL_ScaleModeNearest);
    }
    free(px);
}

/* One sheet tile through a given palette. The sheet texture is built in the editor's current palette, so a
 * tile wanted in another one is drawn from the shades directly. */
void draw_tile(SDL_Renderer *r, int tx, int ty, int dx, int dy, int z, int pal)
{
    if (!A.p.shade || tx < 0 || ty < 0 || tx >= A.p.tw || ty >= A.p.th) return;
    uint8_t lib[MB_NUM_COLORS][3];
    mb_library_rgb(lib);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            unsigned char s = A.p.shade[(ty * 8 + y) * A.p.px_w + tx * 8 + x];
            if (!s) continue;
            const uint8_t *c = lib[pal * MB_PAL_COLORS + (s - 1)];
            SDL_SetRenderDrawColor(r, c[0], c[1], c[2], 255);
            SDL_Rect q = { dx + x * z, dy + y * z, z, z };
            SDL_RenderFillRect(r, &q);
        }
}

void draw_sheet_block(SDL_Renderer *r, int tx, int ty, int w, int h, int dx, int dy, int z, int pal)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            draw_tile(r, tx + i, ty + j, dx + i * 8 * z, dy + j * 8 * z, z, pal);
}

SDL_Rect canvas_area(int win_w, int win_h)
{
    SDL_Rect r = { 12, TOPBAR_H + 12, win_w - SIDE_W - 24, win_h - TOPBAR_H - 24 };
    if (r.w < 80) r.w = 80;
    if (r.h < 80) r.h = 80;
    return r;
}

/* ---- a file browser ---------------------------------------------------------------------------------- */
/* Built in rather than native: SDL2 has no file dialog, and one needing GTK on Linux and COM on Windows is
 * two more ways to fail on a stranger's machine. This behaves identically everywhere. */
#define MAX_ENTRIES 512
static struct {
    int open;
    char what[32], suffix[12];
    char dir[APATH], full[APATH];
    char name[MAX_ENTRIES][256];
    unsigned char isdir[MAX_ENTRIES];
    int n;
} FB;

static int path_join(char *out, size_t cap, const char *dir, const char *name)
{
    size_t dl = strlen(dir), nl = strlen(name);
    if (dl + 1 + nl + 1 > cap) return 0;
    memcpy(out, dir, dl); out[dl] = '/'; memcpy(out + dl + 1, name, nl + 1);
    return 1;
}
static int entry_cmp(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }

static int has_suffix_ci(const char *s, const char *suf)
{
    size_t ls = strlen(s), lf = strlen(suf);
    if (!lf) return 1;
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
    FB.n = 0;
    snprintf(FB.name[FB.n], sizeof FB.name[0], "..");
    FB.isdir[FB.n++] = 1;
#ifdef _WIN32
    char pat[APATH + 8];
    snprintf(pat, sizeof pat, "%s\\*", FB.dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
            int isd = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (!isd && !has_suffix_ci(fd.cFileName, FB.suffix)) continue;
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
            if (!isd && !has_suffix_ci(e->d_name, FB.suffix)) continue;
            snprintf(FB.name[FB.n], sizeof FB.name[0], "%s", e->d_name);
            FB.isdir[FB.n++] = (unsigned char)isd;
        }
        closedir(d);
    }
#endif
    if (FB.n > 2) qsort(FB.name[1], (size_t)FB.n - 1, sizeof FB.name[0], entry_cmp);
}

void fb_open(const char *what, const char *suffix)
{
    snprintf(FB.what, sizeof FB.what, "%s", what);
    snprintf(FB.suffix, sizeof FB.suffix, "%s", suffix);
    FB.open = 1;
    fb_scan();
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
        note("That path is too long to open."); return;
    }
    snprintf(FB.dir, sizeof FB.dir, "%s", next);
    fb_scan();
}

static void fb_chosen(const char *full)
{
    if (!strcmp(FB.what, "artwork")) { if (load_png(full)) FB.open = 0; }
    else if (!strcmp(FB.what, "project")) { if (load_project(full)) FB.open = 0; }
    else FB.open = 0;
}

static void filebrowser(mu_Context *ctx, int win_w, int win_h)
{
    if (!FB.open) return;
    int w = 560, h = 440;
    char title[64];
    snprintf(title, sizeof title, "Open %s", FB.what);
    if (mu_begin_window_ex(ctx, title, mu_rect((win_w - w) / 2, (win_h - h) / 2, w, h), MU_OPT_NORESIZE)) {
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
        mu_text(ctx, FB.dir);
        mu_layout_row(ctx, 1, (int[]){ -1 }, -1);
        mu_begin_panel(ctx, "files");
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
        for (int i = 0; i < FB.n; i++) {
            char lab[300];
            snprintf(lab, sizeof lab, "%s%s", FB.isdir[i] ? "[dir]  " : "       ", FB.name[i]);
            if (mu_button(ctx, lab)) {
                if (FB.isdir[i]) fb_enter(FB.name[i]);
                else if (!path_join(FB.full, sizeof FB.full, FB.dir, FB.name[i])) note("That path is too long.");
                else fb_chosen(FB.full);
                break;
            }
        }
        mu_end_panel(ctx);
        mu_end_window(ctx);
    } else {
        FB.open = 0;
    }
}

/* ---- the project file -------------------------------------------------------------------------------- */
/* One line a record, fields separated by '|'. Plain text on purpose: it diffs, it is readable, a person can
 * fix it in a text editor, and it needs no parser library. Names may contain spaces, just not '|'. */

static void put_steps(FILE *f, const char *key, int a, int b, const step_t *s, int n)
{
    for (int i = 0; i < n; i++)
        if (s[i].note >= 0 || s[i].vol || s[i].fx)
            fprintf(f, "%s|%d|%d|%d|%d|%d|%d\n", key, a, b, i, s[i].note, s[i].vol, s[i].fx);
}

int save_project(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) { note("Could not write %.900s", path); return 0; }
    project_t *p = &A.p;
    fprintf(f, "moonstudio|1\n");
    fprintf(f, "title|%s\nauthor|%s\n", p->title, p->author);
    fprintf(f, "sheet|%s\n", p->sheet_path);
    fprintf(f, "view|%d|%d\n", A.scale, A.pal);

    for (int ty = 0; ty < MAX_TILES; ty++)
        for (int tx = 0; tx < MAX_TILES; tx++) {
            cellprop_t *c = &p->prop[ty * MAX_TILES + tx];
            if (c->type) fprintf(f, "prop|%d|%d|%d|%d\n", tx, ty, c->type, c->value);
        }

    for (int l = 0; l < L_COUNT; l++)
        for (int y = 0; y < MAP_H; y++) {
            int any = 0;
            for (int x = 0; x < MAP_W; x++) if (p->map[l][y][x].tile) { any = 1; break; }
            if (!any) continue;
            fprintf(f, "row|%d|%d", l, y);
            for (int x = 0; x < MAP_W; x++)
                fprintf(f, "|%d:%d:%d", p->map[l][y][x].tile, p->map[l][y][x].pal, p->map[l][y][x].autoset);
            fputc('\n', f);
        }

    for (int i = 0; i < MAX_AUTO; i++)
        if (p->autoset[i].used)
            fprintf(f, "auto|%d|%d|%d|%s\n", i, p->autoset[i].tx, p->autoset[i].ty, p->autoset[i].name);

    for (int i = 0; i < MAX_ACTORS; i++) {
        actor_t *a = &p->actor[i];
        if (!a->used) continue;
        fprintf(f, "actor|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%s\n", i, a->w, a->h, a->pal, a->move,
                a->move_range, a->move_speed, a->hp, a->damage, a->solid, a->name);
        for (int k = 0; k < a->nanims; k++) {
            anim_t *an = &a->anim[k];
            fprintf(f, "anim|%d|%d|%d|%d", i, k, an->speed, an->nframes);
            for (int fr = 0; fr < an->nframes; fr++) fprintf(f, "|%d", an->frame[fr]);
            fprintf(f, "|%s\n", an->name);
        }
    }
    for (int i = 0; i < p->nplaced; i++)
        fprintf(f, "place|%d|%d|%d|%d\n", p->placed[i].actor, p->placed[i].x, p->placed[i].y, p->placed[i].anim);

    for (int i = 0; i < MAX_TRIGGERS; i++) {
        trigger_t *t = &p->trigger[i];
        if (!t->used) continue;
        fprintf(f, "trig|%d|%d|%d|%d|%s\n", i, t->when, t->once, t->nact, t->name);
        for (int k = 0; k < t->nact; k++)
            fprintf(f, "act|%d|%d|%d|%d|%d|%s\n", i, k, t->act[k].kind, t->act[k].a, t->act[k].b,
                    t->act[k].text);
    }
    for (int i = 0; i < p->nptrig; i++)
        fprintf(f, "ptrig|%d|%d|%d|%d|%d\n", p->ptrig[i].trig, p->ptrig[i].x, p->ptrig[i].y,
                p->ptrig[i].w, p->ptrig[i].h);

    for (int i = 0; i < MAX_UI; i++) {
        uielem_t *u = &p->ui[i];
        if (!u->used) continue;
        fprintf(f, "ui|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%s|%s\n", i, u->kind, u->x, u->y, u->w, u->h,
                u->tile, u->pal, u->show, u->value, u->name, u->text);
    }

    for (int i = 0; i < MAX_SFX; i++) {
        sfxdef_t *s = &p->sfx[i];
        if (!s->used) continue;
        fprintf(f, "sfx|%d|%d|%d|%d|%s\n", i, s->instrument, s->speed, s->nsteps, s->name);
        put_steps(f, "sstep", i, 0, s->step, s->nsteps);
    }
    for (int i = 0; i < MAX_PATTERNS; i++) {
        pattern_t *q = &p->pat[i];
        if (!q->used) continue;
        fprintf(f, "pat|%d|%d|%d|%d|%d|%d|%d|%s\n", i, q->speed, q->nsteps,
                q->instrument[0], q->instrument[1], q->instrument[2], q->instrument[3], q->name);
        for (int l = 0; l < 4; l++) put_steps(f, "pstep", i, l, q->lane[l], q->nsteps);
    }
    fclose(f);
    snprintf(A.proj_path, sizeof A.proj_path, "%s", path);
    A.dirty = 0;
    note("Saved %.900s", path);
    return 1;
}

/* split a line on '|' into at most n fields; returns how many were found */
static int split(char *line, char **out, int n)
{
    int k = 0;
    out[k++] = line;
    for (char *c = line; *c && k < n; c++)
        if (*c == '|') { *c = 0; out[k++] = c + 1; }
    for (char *c = out[k-1]; *c; c++) if (*c == '\n' || *c == '\r') { *c = 0; break; }
    return k;
}

/* legacy compat: pre-rename ".apollo" projects (Round 27) */
static int legacy_project_path(const char *p)
{
    size_t l = strlen(p);
    return l > 7 && !strcmp(p + l - 7, ".apollo");
}

int load_project(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) { note("Could not read %.900s", path); return 0; }
    /* legacy compat: pre-rename ".apollo" projects (Round 27): accept both header lines */
    char hdr[64];
    if (!fgets(hdr, sizeof hdr, f)) { fclose(f); return 0; }
    if (strncmp(hdr, "moonstudio|1", 12) && strncmp(hdr, "apollo|1", 8)) rewind(f);
    project_t *p = &A.p;
    unsigned char *keep = p->shade;
    int kw = p->px_w, kh = p->px_h, ktw = p->tw, kth = p->th;
    char ksheet[APATH]; snprintf(ksheet, sizeof ksheet, "%s", p->sheet_path);
    memset(p, 0, sizeof *p);
    p->shade = keep; p->px_w = kw; p->px_h = kh; p->tw = ktw; p->th = kth;
    snprintf(p->sheet_path, sizeof p->sheet_path, "%s", ksheet);

    char line[4096], *F[80];
    while (fgets(line, sizeof line, f)) {
        int n = split(line, F, 80);
        if (n < 2) continue;
        if      (!strcmp(F[0], "title"))  snprintf(p->title, sizeof p->title, "%s", F[1]);
        else if (!strcmp(F[0], "author")) snprintf(p->author, sizeof p->author, "%s", F[1]);
        else if (!strcmp(F[0], "sheet"))  snprintf(p->sheet_path, sizeof p->sheet_path, "%s", F[1]);
        else if (!strcmp(F[0], "view") && n >= 3) { A.scale = atoi(F[1]); A.pal = atoi(F[2]); }
        else if (!strcmp(F[0], "prop") && n >= 5) {
            int tx = atoi(F[1]), ty = atoi(F[2]);
            if (tx >= 0 && tx < MAX_TILES && ty >= 0 && ty < MAX_TILES) {
                p->prop[ty * MAX_TILES + tx].type = (unsigned char)atoi(F[3]);
                p->prop[ty * MAX_TILES + tx].value = atoi(F[4]);
            }
        }
        else if (!strcmp(F[0], "row") && n >= 3) {
            int l = atoi(F[1]), y = atoi(F[2]);
            if (l >= 0 && l < L_COUNT && y >= 0 && y < MAP_H)
                for (int x = 0; x < MAP_W && 3 + x < n; x++) {
                    int t = 0, pa = 0, au = 0;
                    sscanf(F[3 + x], "%d:%d:%d", &t, &pa, &au);
                    p->map[l][y][x].tile = (unsigned short)t;
                    p->map[l][y][x].pal = (unsigned char)pa;
                    p->map[l][y][x].autoset = (unsigned char)au;
                }
        }
        else if (!strcmp(F[0], "auto") && n >= 5) {
            int i = atoi(F[1]);
            if (i >= 0 && i < MAX_AUTO) {
                p->autoset[i].used = 1;
                p->autoset[i].tx = atoi(F[2]); p->autoset[i].ty = atoi(F[3]);
                snprintf(p->autoset[i].name, sizeof p->autoset[i].name, "%s", F[4]);
            }
        }
        else if (!strcmp(F[0], "actor") && n >= 12) {
            int i = atoi(F[1]);
            if (i >= 0 && i < MAX_ACTORS) {
                actor_t *a = &p->actor[i];
                a->used = 1; a->w = atoi(F[2]); a->h = atoi(F[3]); a->pal = atoi(F[4]);
                a->move = atoi(F[5]); a->move_range = atoi(F[6]); a->move_speed = atoi(F[7]);
                a->hp = atoi(F[8]); a->damage = atoi(F[9]); a->solid = atoi(F[10]);
                snprintf(a->name, sizeof a->name, "%s", F[11]);
            }
        }
        else if (!strcmp(F[0], "anim") && n >= 5) {
            int i = atoi(F[1]), k = atoi(F[2]);
            if (i >= 0 && i < MAX_ACTORS && k >= 0 && k < MAX_ANIMS) {
                anim_t *an = &p->actor[i].anim[k];
                an->speed = atoi(F[3]); an->nframes = atoi(F[4]);
                if (an->nframes > MAX_FRAMES) an->nframes = MAX_FRAMES;
                for (int fr = 0; fr < an->nframes && 5 + fr < n; fr++) an->frame[fr] = atoi(F[5 + fr]);
                if (5 + an->nframes < n) snprintf(an->name, sizeof an->name, "%s", F[5 + an->nframes]);
                if (k + 1 > p->actor[i].nanims) p->actor[i].nanims = k + 1;
            }
        }
        else if (!strcmp(F[0], "place") && n >= 5 && p->nplaced < MAX_PLACED) {
            placed_t *q = &p->placed[p->nplaced++];
            q->actor = atoi(F[1]); q->x = atoi(F[2]); q->y = atoi(F[3]); q->anim = atoi(F[4]);
        }
        else if (!strcmp(F[0], "trig") && n >= 6) {
            int i = atoi(F[1]);
            if (i >= 0 && i < MAX_TRIGGERS) {
                trigger_t *t = &p->trigger[i];
                t->used = 1; t->when = atoi(F[2]); t->once = atoi(F[3]); t->nact = atoi(F[4]);
                if (t->nact > MAX_ACTIONS) t->nact = MAX_ACTIONS;
                snprintf(t->name, sizeof t->name, "%s", F[5]);
            }
        }
        else if (!strcmp(F[0], "act") && n >= 7) {
            int i = atoi(F[1]), k = atoi(F[2]);
            if (i >= 0 && i < MAX_TRIGGERS && k >= 0 && k < MAX_ACTIONS) {
                action_t *a = &p->trigger[i].act[k];
                a->kind = atoi(F[3]); a->a = atoi(F[4]); a->b = atoi(F[5]);
                snprintf(a->text, sizeof a->text, "%s", F[6]);
            }
        }
        else if (!strcmp(F[0], "ptrig") && n >= 6 && p->nptrig < MAX_PLACED) {
            placedtrig_t *q = &p->ptrig[p->nptrig++];
            q->trig = atoi(F[1]); q->x = atoi(F[2]); q->y = atoi(F[3]); q->w = atoi(F[4]); q->h = atoi(F[5]);
        }
        else if (!strcmp(F[0], "ui") && n >= 12) {
            int i = atoi(F[1]);
            if (i >= 0 && i < MAX_UI) {
                uielem_t *u = &p->ui[i];
                u->used = 1; u->kind = atoi(F[2]); u->x = atoi(F[3]); u->y = atoi(F[4]);
                u->w = atoi(F[5]); u->h = atoi(F[6]); u->tile = atoi(F[7]); u->pal = atoi(F[8]);
                u->show = atoi(F[9]); u->value = atoi(F[10]);
                snprintf(u->name, sizeof u->name, "%s", F[11]);
                if (n >= 13) snprintf(u->text, sizeof u->text, "%s", F[12]);
            }
        }
        else if (!strcmp(F[0], "sfx") && n >= 6) {
            int i = atoi(F[1]);
            if (i >= 0 && i < MAX_SFX) {
                sfxdef_t *s = &p->sfx[i];
                s->used = 1; s->instrument = atoi(F[2]); s->speed = atoi(F[3]); s->nsteps = atoi(F[4]);
                if (s->nsteps > MAX_STEPS) s->nsteps = MAX_STEPS;
                snprintf(s->name, sizeof s->name, "%s", F[5]);
                for (int k = 0; k < MAX_STEPS; k++) s->step[k].note = -1;
            }
        }
        else if (!strcmp(F[0], "sstep") && n >= 7) {
            int i = atoi(F[1]), k = atoi(F[3]);
            if (i >= 0 && i < MAX_SFX && k >= 0 && k < MAX_STEPS) {
                p->sfx[i].step[k].note = (signed char)atoi(F[4]);
                p->sfx[i].step[k].vol = (unsigned char)atoi(F[5]);
                p->sfx[i].step[k].fx = (unsigned char)atoi(F[6]);
            }
        }
        else if (!strcmp(F[0], "pat") && n >= 9) {
            int i = atoi(F[1]);
            if (i >= 0 && i < MAX_PATTERNS) {
                pattern_t *q = &p->pat[i];
                q->used = 1; q->speed = atoi(F[2]); q->nsteps = atoi(F[3]);
                if (q->nsteps > MAX_STEPS) q->nsteps = MAX_STEPS;
                for (int l = 0; l < 4; l++) q->instrument[l] = atoi(F[4 + l]);
                snprintf(q->name, sizeof q->name, "%s", F[8]);
                for (int l = 0; l < 4; l++) for (int k = 0; k < MAX_STEPS; k++) q->lane[l][k].note = -1;
            }
        }
        else if (!strcmp(F[0], "pstep") && n >= 7) {
            int i = atoi(F[1]), l = atoi(F[2]), k = atoi(F[3]);
            if (i >= 0 && i < MAX_PATTERNS && l >= 0 && l < 4 && k >= 0 && k < MAX_STEPS) {
                p->pat[i].lane[l][k].note = (signed char)atoi(F[4]);
                p->pat[i].lane[l][k].vol = (unsigned char)atoi(F[5]);
                p->pat[i].lane[l][k].fx = (unsigned char)atoi(F[6]);
            }
        }
    }
    fclose(f);
    if (p->sheet_path[0] && !p->shade) load_png(p->sheet_path);
    p->distinct = count_distinct();
    snprintf(A.proj_path, sizeof A.proj_path, "%s", path);
    A.tex_dirty = 1; A.dirty = 0;
    note("Opened %.900s", path);
    return 1;
}

/* ---- exporting a cart -------------------------------------------------------------------------------- */
/* The point of the whole editor. Writes a folder the emulator and the console can both run.
 *
 * The sheet is deduplicated on the way out: every distinct 8x8 block is written once into a 128x128 sheet,
 * and the map is rewritten to point at those. That is why a 16x16 tileset which reuses a grass corner forty
 * times costs one tile rather than forty, and why the meter in the Tileset tab is the real number.
 *
 * The four map layers go out as Lua data rather than map.csv, which holds only one layer. No change to the
 * cart format is needed for that, which is worth more right now than a tidier format would be. */
#ifdef _WIN32
#  define MKDIR(p) CreateDirectoryA((p), NULL)
#else
#  include <sys/stat.h>
#  define MKDIR(p) mkdir((p), 0777)
#endif

extern const char *MOONSTUDIO_ENGINE_LUA;        /* engine.c */

typedef struct { unsigned char px[64]; int index; } utile_t;

static int utile_cmp(const void *a, const void *b)
{ return memcmp(((const utile_t *)a)->px, ((const utile_t *)b)->px, 64); }

int export_cart(const char *dir)
{
    project_t *p = &A.p;
    if (!p->shade) { note("Open some artwork first."); return 0; }
    MKDIR(dir);

    /* 1. find the distinct tiles and give each a number, 1 upward; 0 stays empty */
    int n = p->tw * p->th;
    utile_t *u = (utile_t *)calloc((size_t)n, sizeof *u);
    int *cell = (int *)calloc((size_t)n, sizeof *cell);
    if (!u || !cell) { free(u); free(cell); note("Out of memory."); return 0; }
    int k = 0;
    for (int ty = 0; ty < p->th; ty++)
        for (int tx = 0; tx < p->tw; tx++) {
            utile_t t; memset(&t, 0, sizeof t);
            int blank = 1;
            for (int y = 0; y < 8; y++)
                for (int x = 0; x < 8; x++) {
                    unsigned char s = p->shade[(ty * 8 + y) * p->px_w + tx * 8 + x];
                    t.px[y * 8 + x] = s;
                    if (s) blank = 0;
                }
            if (blank) { cell[ty * p->tw + tx] = 0; continue; }
            t.index = ty * p->tw + tx;
            u[k++] = t;
        }
    qsort(u, (size_t)k, sizeof *u, utile_cmp);
    int uniq = 0;
    for (int i = 0; i < k; i++) {
        if (i == 0 || memcmp(u[i].px, u[i-1].px, 64)) uniq++;
        cell[u[i].index] = uniq;                 /* 1-based: tile 0 is empty */
    }
    if (uniq > TILE_LIMIT) {
        note("%d tiles, %d over the %d the console holds. Not exported.", uniq, uniq - TILE_LIMIT, TILE_LIMIT);
        free(u); free(cell); return 0;
    }

    /* 2. write those tiles into a 128x128 sheet in the guide greys */
    unsigned char *sheet = (unsigned char *)calloc(128 * 128 * 4, 1);
    if (sheet) {
        int written = 0;
        for (int i = 0; i < k; i++) {
            if (i && !memcmp(u[i].px, u[i-1].px, 64)) continue;
            int slot = written++;                /* 0-based slot; cell numbers are slot+1 */
            int sx = (slot % 16) * 8, sy = (slot / 16) * 8;
            for (int y = 0; y < 8; y++)
                for (int x = 0; x < 8; x++) {
                    unsigned char s = u[i].px[y * 8 + x];
                    unsigned char *q = sheet + (((sy + y) * 128) + sx + x) * 4;
                    if (!s) { q[3] = 0; continue; }
                    q[0] = q[1] = q[2] = GREY[s - 1];
                    q[3] = 255;
                }
        }
        char path[APATH];
        snprintf(path, sizeof path, "%s/sheet.png", dir);
        stbi_write_png(path, 128, 128, 4, sheet, 128 * 4);
        free(sheet);
    }

    /* 3. the map, the actors, the triggers and the UI as Lua data */
    char path[APATH];
    snprintf(path, sizeof path, "%s/data.lua", dir);
    FILE *f = fopen(path, "wb");
    if (!f) { note("Could not write into %.880s", dir); free(u); free(cell); return 0; }
    fprintf(f, "-- Written by the Moon Studio. Everything the engine needs that is not code.\n");
    fprintf(f, "local D = {}\nD.W, D.H = %d, %d\n", MAP_W, MAP_H);
    /* The ground goes out as two byte strings rather than a table of cells. A table per cell is 16,384
     * Lua tables for one map, which overruns the console's 192 KB before a game even starts -- found by
     * running an exported cart rather than by reasoning about it. Strings cost one byte a cell, and the
     * engine throws them away once the ground is in the console's own map. */
    for (int pass = 0; pass < 2; pass++) {
        fprintf(f, "D.ground_%c = \"", pass ? 'p' : 't');
        for (int y = 0; y < MAP_H; y++)
            for (int x = 0; x < MAP_W; x++) {
                mapcell_t *c = &A.p.map[L_GROUND][y][x];
                int v;
                if (pass) v = c->pal;
                else {
                    v = 0;
                    if (c->tile) { int src = c->tile - 1; if (src >= 0 && src < n) v = cell[src]; }
                }
                fprintf(f, "\\%d", v & 255);
            }
        fprintf(f, "\"\n");
    }

    /* Detail and canopy are sparse by design, so only the cells that hold something are written, flat:
     * x, y, tile, palette, repeating. Four numbers a cell rather than a table a cell. */
    static const int SPARSE[2] = { L_DETAIL, L_CANOPY };
    for (int si = 0; si < 2; si++) {
        int l = SPARSE[si];
        fprintf(f, "D.sparse%d = {", si + 1);
        int cnt = 0;
        for (int y = 0; y < MAP_H; y++)
            for (int x = 0; x < MAP_W; x++) {
                mapcell_t *c = &A.p.map[l][y][x];
                if (!c->tile) continue;
                int src = c->tile - 1, t = 0;
                if (src >= 0 && src < n) t = cell[src];
                if (!t) continue;
                fprintf(f, "%s%d,%d,%d,%d", cnt ? "," : "", x, y, t, c->pal);
                cnt++;
            }
        fprintf(f, "}  -- %d cells\n", cnt);
    }
    fprintf(f, "D.tileinfo = {\n");
    for (int ty = 0; ty < p->th; ty++)
        for (int tx = 0; tx < p->tw; tx++) {
            cellprop_t *c = &p->prop[ty * MAX_TILES + tx];
            if (!c->type) continue;
            int t = cell[ty * p->tw + tx];
            if (t) fprintf(f, "  [%d] = { kind=%d, value=%d },  -- %s\n", t, c->type, c->value,
                           TYPE_NAME[c->type]);
        }
    fprintf(f, "}\n");

    fprintf(f, "D.actors = {\n");
    for (int i = 0; i < MAX_ACTORS; i++) {
        actor_t *a = &p->actor[i];
        if (!a->used) continue;
        fprintf(f, "  [%d] = { name=%c%s%c, w=%d, h=%d, pal=%d, move=%d, range=%d, speed=%d, hp=%d, dmg=%d, solid=%d, anims={",
                i, '"', a->name, '"', a->w, a->h, a->pal, a->move, a->move_range,
                a->move_speed ? a->move_speed : 1, a->hp, a->damage, a->solid);
        for (int q = 0; q < a->nanims; q++) {
            anim_t *an = &a->anim[q];
            fprintf(f, "{name=%c%s%c, speed=%d, f={", '"', an->name, '"', an->speed ? an->speed : 8);
            for (int fr = 0; fr < an->nframes; fr++) {
                int src = an->frame[fr];
                fprintf(f, "%d,", (src >= 0 && src < n) ? cell[src] : 0);
            }
            fprintf(f, "}}, ");
        }
        fprintf(f, "} },\n");
    }
    fprintf(f, "}\n");

    fprintf(f, "D.placed = {\n");
    for (int i = 0; i < p->nplaced; i++)
        fprintf(f, "  { a=%d, x=%d, y=%d, anim=%d },\n",
                p->placed[i].actor, p->placed[i].x, p->placed[i].y, p->placed[i].anim);
    fprintf(f, "}\n");

    fprintf(f, "D.triggers = {\n");
    for (int i = 0; i < MAX_TRIGGERS; i++) {
        trigger_t *t = &p->trigger[i];
        if (!t->used) continue;
        fprintf(f, "  [%d] = { name=%c%s%c, when=%d, once=%d, acts={", i, '"', t->name, '"', t->when, t->once);
        for (int q = 0; q < t->nact; q++)
            fprintf(f, "{kind=%d, a=%d, b=%d, text=%c%s%c}, ",
                    t->act[q].kind, t->act[q].a, t->act[q].b, '"', t->act[q].text, '"');
        fprintf(f, "} },\n");
    }
    fprintf(f, "}\nD.areas = {\n");
    for (int i = 0; i < p->nptrig; i++)
        fprintf(f, "  { t=%d, x=%d, y=%d, w=%d, h=%d },\n",
                p->ptrig[i].trig, p->ptrig[i].x, p->ptrig[i].y, p->ptrig[i].w, p->ptrig[i].h);
    fprintf(f, "}\nD.ui = {\n");
    for (int i = 0; i < MAX_UI; i++) {
        uielem_t *e = &p->ui[i];
        if (!e->used) continue;
        int t = 0;
        if (e->tile >= 0 && e->tile < n) t = cell[e->tile];
        fprintf(f, "  { kind=%d, x=%d, y=%d, w=%d, h=%d, tile=%d, pal=%d, show=%d, value=%d, text=%c%s%c },\n",
                e->kind, e->x, e->y, e->w, e->h, t, e->pal, e->show, e->value, '"', e->text, '"');
    }
    fprintf(f, "}\nreturn D\n");
    fclose(f);

    /* 4. the engine, the sounds and the cart's card */
    snprintf(path, sizeof path, "%s/main.lua", dir);
    f = fopen(path, "wb");
    if (f) { fputs(MOONSTUDIO_ENGINE_LUA, f); fclose(f); }

    snprintf(path, sizeof path, "%s/sfx.txt", dir);
    f = fopen(path, "wb");
    if (f) {
        fprintf(f, "; Written by the Moon Studio.\n");
        for (int i = 0; i < MAX_SFX; i++) {
            sfxdef_t *s = &p->sfx[i];
            if (!s->used) continue;
            fprintf(f, "sfx %d inst=%d speed=%d\n; %s\n  ", i, s->instrument, s->speed ? s->speed : 4, s->name);
            for (int q = 0; q < s->nsteps; q++) {
                if (s->step[q].note < 0) { fprintf(f, "- "); continue; }
                static const char *N[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
                int nn = s->step[q].note, oct = nn / 12 + 1, sem = nn % 12;
                fprintf(f, "%s%d:%d", N[sem], oct, s->step[q].vol);
                if (s->step[q].fx) fprintf(f, ":%s", FX_NAME[s->step[q].fx]);
                fputc(' ', f);
            }
            fputc('\n', f);
        }
        fclose(f);
    }

    /* music.txt: one pattern a line per lane, in the console's own syntax. Four lanes play at once. */
    snprintf(path, sizeof path, "%s/music.txt", dir);
    f = fopen(path, "wb");
    if (f) {
        static const char *N[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
        fprintf(f, "; Written by the Moon Studio.\n");
        int any = 0;
        for (int i = 0; i < MAX_PATTERNS; i++) {
            pattern_t *q = &p->pat[i];
            if (!q->used) continue;
            any = 1;
            fprintf(f, "pattern %d speed=%d\n; %s\n", i, q->speed ? q->speed : 8, q->name);
            for (int l = 0; l < 4; l++) {
                fprintf(f, "  lane %d inst=%d  ", l, q->instrument[l]);
                for (int k = 0; k < q->nsteps; k++) {
                    step_t *st = &q->lane[l][k];
                    if (st->note < 0) { fprintf(f, "- "); continue; }
                    fprintf(f, "%s%d:%d", N[st->note % 12], st->note / 12 + 1, st->vol ? st->vol : 10);
                    if (st->fx) fprintf(f, ":%s", FX_NAME[st->fx]);
                    fputc(' ', f);
                }
                fputc('\n', f);
            }
        }
        if (!any) fprintf(f, "; no patterns yet\n");
        fclose(f);
    }

    snprintf(path, sizeof path, "%s/meta.txt", dir);
    f = fopen(path, "wb");
    if (f) {
        fprintf(f, "title: %s\nauthor: %s\nversion: 0.1\nid: moonstudio-%08x\npalette: %d\n",
                p->title[0] ? p->title : "Untitled", p->author[0] ? p->author : "Moon Studio",
                (unsigned)(uniq * 2654435761u), A.pal);
        fclose(f);
    }

    free(u); free(cell);
    note("Exported to %.700s  (%d tiles of %d)", dir, uniq, TILE_LIMIT);
    return 1;
}

/* ---- the shell --------------------------------------------------------------------------------------- */
/* The editor wears the console's own colours: the logo's mint on near-black, with the outline-heavy,
 * slightly toy-like feel of the Moonboy mark rather than a grey tool chrome. */
static void style_dark(mu_Context *ctx)
{
    mu_Color *c = ctx->style->colors;
    c[MU_COLOR_TEXT]        = mu_color(205, 243, 200, 255);
    c[MU_COLOR_BORDER]      = mu_color(72, 118, 74, 255);
    c[MU_COLOR_WINDOWBG]    = mu_color(18, 24, 20, 255);
    c[MU_COLOR_TITLEBG]     = mu_color(26, 36, 29, 255);
    c[MU_COLOR_TITLETEXT]   = MINT;
    c[MU_COLOR_PANELBG]     = mu_color(11, 15, 12, 255);
    c[MU_COLOR_BUTTON]      = mu_color(24, 40, 28, 255);
    c[MU_COLOR_BUTTONHOVER] = mu_color(44, 78, 50, 255);
    c[MU_COLOR_BUTTONFOCUS] = MINT;
    c[MU_COLOR_BASE]        = mu_color(11, 15, 12, 255);
    c[MU_COLOR_BASEHOVER]   = mu_color(27, 37, 30, 255);
    c[MU_COLOR_BASEFOCUS]   = mu_color(40, 56, 44, 255);
    c[MU_COLOR_SCROLLBASE]  = mu_color(11, 15, 12, 255);
    c[MU_COLOR_SCROLLTHUMB] = mu_color(54, 76, 58, 255);
    ctx->style->padding = 5;
    ctx->style->spacing = 5;
    ctx->style->size.y = 24;
}

static void topbar(mu_Context *ctx, int win_w)
{
    if (mu_begin_window_ex(ctx, "topbar", mu_rect(0, 0, win_w, TOPBAR_H),
                           MU_OPT_NOTITLE | MU_OPT_NORESIZE | MU_OPT_NOCLOSE | MU_OPT_NOSCROLL)) {

        /* row 1: the tabs */
        int widths[TAB_COUNT + 1];
        for (int i = 0; i < TAB_COUNT; i++) widths[i] = 104;
        widths[TAB_COUNT] = -1;
        mu_layout_row(ctx, TAB_COUNT + 1, widths, 24);
        for (int i = 0; i < TAB_COUNT; i++) {
            mu_Color sb = ctx->style->colors[MU_COLOR_BUTTON], st = ctx->style->colors[MU_COLOR_TEXT];
            if (A.tab == i) {
                ctx->style->colors[MU_COLOR_BUTTON] = MINT;
                ctx->style->colors[MU_COLOR_TEXT]   = INK;
            }
            if (mu_button(ctx, TAB_NAME[i])) A.tab = i;
            ctx->style->colors[MU_COLOR_BUTTON] = sb;
            ctx->style->colors[MU_COLOR_TEXT]   = st;
        }
        char hdr[160];
        snprintf(hdr, sizeof hdr, "%s%s", A.p.title[0] ? A.p.title : "untitled", A.dirty ? "  *" : "");
        mu_label(ctx, hdr);

        /* row 2: things that apply everywhere */
        mu_layout_row(ctx, 8, (int[]){ 62, 72, 236, 196, 80, 92, 76, -1 }, 26);
        for (int sc = 8; sc <= 16; sc += 8) {
            char lab[12]; snprintf(lab, sizeof lab, "%dx%d", sc, sc);
            mu_Color sb = ctx->style->colors[MU_COLOR_BUTTON], st = ctx->style->colors[MU_COLOR_TEXT];
            if (A.scale == sc) {
                ctx->style->colors[MU_COLOR_BUTTON] = MINT;
                ctx->style->colors[MU_COLOR_TEXT]   = INK;
            }
            if (mu_button(ctx, lab)) { A.scale = sc; A.sel_x = A.sel_y = -1; }
            ctx->style->colors[MU_COLOR_BUTTON] = sb;
            ctx->style->colors[MU_COLOR_TEXT]   = st;
        }

        /* The tile meter. This number decides whether a tileset can be exported at all, so it is a bar: it
         * has to be seen filling up while there is still time to do something about it. */
        {
            mu_Rect r = mu_layout_next(ctx);
            int over = A.p.distinct > TILE_LIMIT;
            mu_Color fill = over ? mu_color(228, 100, 122, 255)
                          : A.p.distinct > TILE_LIMIT * 4 / 5 ? mu_color(232, 196, 106, 255)
                          : MINT;
            mu_draw_rect(ctx, r, mu_color(8, 11, 9, 255));
            int frac = A.p.distinct >= TILE_LIMIT ? r.w : r.w * A.p.distinct / TILE_LIMIT;
            mu_draw_rect(ctx, mu_rect(r.x, r.y, frac, r.h), fill);
            char lab[72];
            snprintf(lab, sizeof lab, "%d / %d tiles%s", A.p.distinct, TILE_LIMIT, over ? "   OVER" : "");
            mu_draw_control_text(ctx, lab, r, MU_COLOR_TEXT, MU_OPT_ALIGNCENTER);
        }

        char pal[80];
        snprintf(pal, sizeof pal, "%02d %.14s", A.pal, mb_palette_name(A.pal));
        if (mu_button(ctx, pal)) { A.pal = (A.pal + 1) % MB_NUM_PALETTES; A.tex_dirty = 1; }

        if (mu_button(ctx, "Art...")) fb_open("artwork", ".png");
        if (mu_button(ctx, "Open...")) fb_open("project", ".moonstudio");
        if (mu_button(ctx, "Save")) {
            if (!A.proj_path[0]) {
                if (A.p.sheet_path[0])
                    snprintf(A.proj_path, sizeof A.proj_path, "%.*s.moonstudio",
                             (int)(sizeof A.proj_path - 12), A.p.sheet_path);
                else snprintf(A.proj_path, sizeof A.proj_path, "untitled.moonstudio");
            }
            save_project(A.proj_path);
        }
        if (mu_button(ctx, "Export cart")) {
            char dir[APATH];
            snprintf(dir, sizeof dir, "%s", A.p.title[0] ? A.p.title : "cart");
            for (char *c = dir; *c; c++) if (*c == ' ' || *c == '/' || *c == '\\') *c = '-';
            export_cart(dir);
        }
        mu_end_window(ctx);
    }
}

static void statusline(mu_Context *ctx, int win_w, int win_h)
{
    if (!A.msg[0]) return;
    if (mu_begin_window_ex(ctx, "status", mu_rect(12, win_h - 34, win_w - SIDE_W - 24, 26),
                           MU_OPT_NOTITLE | MU_OPT_NORESIZE | MU_OPT_NOCLOSE | MU_OPT_NOSCROLL)) {
        mu_layout_row(ctx, 1, (int[]){ -1 }, 0);
        mu_label(ctx, A.msg);
        mu_end_window(ctx);
    }
}

static void new_project(void)
{
    memset(&A.p, 0, sizeof A.p);
    snprintf(A.p.title, sizeof A.p.title, "Untitled");
    A.p.author[0] = 0;
    for (int i = 0; i < MAX_SFX; i++) for (int k = 0; k < MAX_STEPS; k++) A.p.sfx[i].step[k].note = -1;
    for (int i = 0; i < MAX_PATTERNS; i++)
        for (int l = 0; l < 4; l++) for (int k = 0; k < MAX_STEPS; k++) A.p.pat[i].lane[l][k].note = -1;
    A.scale = 16; A.zoom = 3; A.pal = 0;
    A.sel_x = A.sel_y = -1;
    A.brush_tx = A.brush_ty = 0;
    A.map_zoom = 2; A.map_ox = A.map_oy = 0; A.show_grid = 1;
    for (int i = 0; i < L_COUNT; i++) A.layer_shown[i] = 1;
    A.layer = L_GROUND;
    A.cur_actor = A.cur_trig = A.cur_ui = A.cur_sfx = A.cur_pat = A.cur_auto = 0;
    A.brush_auto = 0;
    A.proj_path[0] = 0;
}

int main(int argc, char **argv)
{
    new_project();
#ifdef _WIN32
    GetCurrentDirectoryA(sizeof FB.dir, FB.dir);
#else
    if (!getcwd(FB.dir, sizeof FB.dir)) snprintf(FB.dir, sizeof FB.dir, "/");
#endif

    int headless = 0; const char *shot = NULL; const char *expdir = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--headless")) headless = 1;
        else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else if (!strcmp(argv[i], "--tab") && i + 1 < argc) {
            for (int t = 0; t < TAB_COUNT; t++)
                if (!strcmp(argv[i+1], TAB_NAME[t])) A.tab = t;
            i++;
        }
        else if (!strcmp(argv[i], "--export") && i + 1 < argc) expdir = argv[++i];
        else if (!strcmp(argv[i], "--autotile-test")) {
            /* Paint a solid block of terrain and print the variant each cell chose. Corners, edges and the
             * middle must all differ, and must differ in the right direction, or the scheme is wrong. */
            A.scale = 8;
            A.p.autoset[0].used = 1; A.p.autoset[0].tx = 0; A.p.autoset[0].ty = 0;
            for (int y = 10; y < 16; y++) for (int x = 10; x < 16; x++) A.p.map[0][y][x].autoset = 1;
            for (int y = 9; y < 17; y++) for (int x = 9; x < 17; x++) autotile_fix(0, x, y);
            for (int y = 10; y < 16; y++) {
                for (int x = 10; x < 16; x++) printf("%3d", autotile_variant(0, x, y));
                putchar('\n');
            }
            return 0;
        }
        else if (!strcmp(argv[i], "--help")) {
            printf("Moon Studio (legacy editor)\n"
                   "  moonstudio_legacy [FILE.png | FILE.moonstudio] [options]\n"
                   "  --headless        print the tile budget and exit\n"
                   "  --export DIR      write a playable cart into DIR and exit\n"
                   "  --shot OUT.png    draw one frame to a PNG and exit\n"
                   "  --tab NAME        start on a tab (Tileset, Map, Actors, Triggers, UI, Sound, Music)\n");
            return 0;
        }
        else {
            size_t l = strlen(argv[i]);
            if ((l > 11 && !strcmp(argv[i] + l - 11, ".moonstudio")) || legacy_project_path(argv[i])) load_project(argv[i]);
            else load_png(argv[i]);
        }
    }

    if (expdir) { int ok = export_cart(expdir); printf("%s\n", A.msg); return ok ? 0 : 1; }
    if (headless) {
        printf("tiles=%d limit=%d over=%d offpalette=%d size=%dx%d\n",
               A.p.distinct, TILE_LIMIT, A.p.distinct > TILE_LIMIT ? A.p.distinct - TILE_LIMIT : 0,
               A.p.off_palette, A.p.px_w, A.p.px_h);
        return A.p.distinct > TILE_LIMIT ? 1 : 0;
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_Window *win = SDL_CreateWindow("Moon Studio", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       1280, 800, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!win || !ren) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    if (!mus_init(ren)) { fprintf(stderr, "could not build the UI atlas\n"); return 1; }

    mu_Context *ctx = (mu_Context *)malloc(sizeof(mu_Context));
    mu_init(ctx);
    ctx->text_width = mus_text_width;
    ctx->text_height = mus_text_height;
    style_dark(ctx);

    int running = 1, frames_left = shot ? 2 : -1;
    SDL_StartTextInput();
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = 0;
            if (e.type == SDL_MOUSEWHEEL && !ctx->hover_root) {
                int *z = (A.tab == TAB_MAP) ? &A.map_zoom : &A.zoom;
                *z += e.wheel.y > 0 ? 1 : -1;
                if (*z < 1) *z = 1;
                if (*z > 12) *z = 12;
            }
            if ((e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEMOTION) && !ctx->hover_root) {
                int w, h; SDL_GetWindowSize(win, &w, &h);
                int down = (e.type == SDL_MOUSEBUTTONDOWN) ? 1 : (e.motion.state & SDL_BUTTON_LMASK) ? 2 : 0;
                if (down) click_canvas(e.type == SDL_MOUSEBUTTONDOWN ? e.button.x : e.motion.x,
                                       e.type == SDL_MOUSEBUTTONDOWN ? e.button.y : e.motion.y, w, h, down);
            }
            if (e.type == SDL_KEYDOWN) {
                if (e.key.keysym.sym == SDLK_TAB) { A.scale = A.scale == 8 ? 16 : 8; A.sel_x = A.sel_y = -1; }
                if (e.key.keysym.sym >= SDLK_1 && e.key.keysym.sym <= SDLK_7)
                    A.tab = e.key.keysym.sym - SDLK_1;
            }
            mus_handle_event(ctx, &e);
        }

        int w, h; SDL_GetWindowSize(win, &w, &h);
        mu_begin(ctx);
        topbar(ctx, w);
        switch (A.tab) {
        case TAB_TILESET:  tab_tileset(ctx, w, h); break;
        case TAB_MAP:      tab_map(ctx, w, h); break;
        case TAB_ACTORS:   tab_actors(ctx, w, h); break;
        case TAB_TRIGGERS: tab_triggers(ctx, w, h); break;
        case TAB_UI:       tab_ui(ctx, w, h); break;
        case TAB_SOUND:    tab_sound(ctx, w, h); break;
        case TAB_MUSIC:    tab_music(ctx, w, h); break;
        }
        statusline(ctx, w, h);
        filebrowser(ctx, w, h);
        mu_end(ctx);

        if (A.tex_dirty) rebuild_texture(ren);
        SDL_SetRenderDrawColor(ren, 11, 15, 12, 255);
        SDL_RenderClear(ren);
        switch (A.tab) {
        case TAB_TILESET: canvas_tileset(ren, w, h); break;
        case TAB_MAP:     canvas_map(ren, w, h); break;
        case TAB_ACTORS:  canvas_actors(ren, w, h); break;
        case TAB_UI:      canvas_ui(ren, w, h); break;
        default: break;
        }
        mus_render(ren, ctx);

        /* The logo is all heavy outline, so the window gets one too: a mint frame, and the four-point stars
         * from the mark tucked into the corner. Costs nothing and stops it looking like a grey tool. */
        {
            SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren, 199, 249, 195, 190);
            SDL_Rect f = { 0, 0, w, h };
            SDL_RenderDrawRect(ren, &f);
            f.x = 1; f.y = 1; f.w = w - 2; f.h = h - 2;
            SDL_RenderDrawRect(ren, &f);
            static const int SX[3] = { 14, 30, 22 }, SY[3] = { 0, 0, 10 }, SR[3] = { 4, 3, 2 };
            for (int i = 0; i < 3; i++) {
                int cx = w - SX[i], cy = h - 16 - SY[i], rr = SR[i];
                SDL_SetRenderDrawColor(ren, 231, 255, 229, i == 0 ? 220 : 150);
                for (int d = -rr; d <= rr; d++) {
                    int t = rr - (d < 0 ? -d : d);
                    SDL_Rect hbar = { cx - t, cy + d, t * 2 + 1, 1 };
                    if (t > 0) SDL_RenderFillRect(ren, &hbar);
                }
            }
        }

        if (frames_left > 0 && --frames_left == 0) {
            /* One frame to a file. The editor is a window; without this there is no way to look at what was
             * built before handing it over, and a UI nobody has looked at is a UI nobody has checked. */
            int rw, rh; SDL_GetRendererOutputSize(ren, &rw, &rh);
            unsigned char *px = (unsigned char *)malloc((size_t)rw * rh * 4);
            if (px && SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ABGR8888, px, rw * 4) == 0)
                stbi_write_png(shot, rw, rh, 4, px, rw * 4);
            free(px);
            running = 0;
        }
        SDL_RenderPresent(ren);
    }

    moonstudio_audio_shutdown();
    mus_shutdown();
    if (A.tex) SDL_DestroyTexture(A.tex);
    free(A.p.shade); free(ctx);
    SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
    return 0;
}
