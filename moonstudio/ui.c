/* Moon Studio's widget layer. See ui.h for why this exists. */
#include "ui.h"
#include "mb_internal.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

#define UI_FONT  3        /* Moonboy Round, the console's own hand */
#define UI_ZOOM  2
#define PAD      6
#define MAXPANEL 16
#define MAXCOL   12
#define MAXSTATE 512

ui_col UI_BG       = {  14,  18,  22, 255 };
ui_col UI_PANEL    = {  24,  31,  36, 255 };
ui_col UI_SUNK     = {  11,  15,  18, 255 };
ui_col UI_EDGE     = {  46,  60,  66, 255 };
ui_col UI_MINT     = { 126, 232, 186, 255 };
ui_col UI_MINT_DIM = {  58, 124, 102, 255 };
ui_col UI_PALE     = { 206, 240, 226, 255 };
ui_col UI_INK      = {  10,  14,  16, 255 };
ui_col UI_WARN     = { 236, 118, 110, 255 };
ui_col UI_GOLD     = { 240, 206, 118, 255 };

typedef struct {
    ui_rect r;                 /* content area */
    int cy;                    /* cursor y */
    int row_h, ncols, col;
    int col_x[MAXCOL], col_w[MAXCOL];
    int scroll;                /* y offset applied (scroll regions) */
    uint32_t scroll_id;        /* non-zero inside a scroll region */
    int content_h;             /* measured for the scrollbar */
} panel_t;

/* Per-widget state that must live between frames, kept in a tiny open-addressed table. */
typedef struct { uint32_t id; int i; float f; } slot_t;

static struct {
    SDL_Renderer *ren;
    SDL_Texture  *font;
    ui_rect glyph[128];
    int     line_h, space_w;

    unsigned frame_no;
    int win_w, win_h;
    int mx, my, pmx, pmy;
    int down, pdown, rdown, prdown;
    int press_x, press_y;
    int scroll;
    int ctrl, shift;
    char typed[64];
    int  keys[SDL_NUM_SCANCODES];

    uint32_t hot, active, focus;
    uint32_t seen[64]; int nseen;      /* id disambiguation within a frame */

    panel_t panel[MAXPANEL]; int np;

    slot_t slot[MAXSTATE];

    ui_rect modal; int modal_on;
    /* one open dropdown at a time */
    struct { uint32_t id; ui_rect r; int n; const char *const *opts; int open, open_val; unsigned opened, ate, seen; } pop;
    /* one tooltip at a time */
    struct { int on, x, y; char txt[256]; } tip;
    /* drag payload */
    struct { int on, released, value; char kind[24], label[64]; } drag;

    /* text editing */
    struct { uint32_t id; int caret, len; char *buf; int bufsz; } edit;

    /* one-line feedback posted by a widget, taken by the status line */
    char notice[256]; int notice_on;
    /* where the focused text field drew its caret this frame */
    ui_rect caret; int caret_on;
} S;

/* ---------------------------------------------------------------- ids */

static uint32_t hash_str(const char *s, uint32_t h)
{
    while (*s) { h ^= (unsigned char)*s++; h *= 16777619u; }
    return h ? h : 1u;
}

/* Same label twice in a frame still gets distinct ids, by counting occurrences. */
static uint32_t wid(const char *label)
{
    uint32_t h = hash_str(label, 2166136261u);
    if (S.np) h = hash_str("p", h) ^ (uint32_t)(S.np * 2654435761u);
    int n = 0;
    for (int i = 0; i < S.nseen; i++) if (S.seen[i] == h) n++;
    if (S.nseen < 64) S.seen[S.nseen++] = h;
    return n ? (h ^ (uint32_t)(n * 40503u)) : h;
}

static slot_t *slot_of(uint32_t id)
{
    uint32_t i = id % MAXSTATE;
    for (int n = 0; n < MAXSTATE; n++) {
        slot_t *s = &S.slot[(i + n) % MAXSTATE];
        if (s->id == id) return s;
        if (!s->id) { s->id = id; s->i = 0; s->f = 0; return s; }
    }
    return &S.slot[0];
}

/* ---------------------------------------------------------------- font */

int ui_init(SDL_Renderer *r)
{
    memset(&S, 0, sizeof S);
    S.ren = r;

    const mb_font_t *f = &mb_fonts[UI_FONT];
    const int AW = 512, AH = 256;
    unsigned char *page = calloc((size_t)AW * AH, 1);
    if (!page) return 0;

    S.line_h = f->rows * UI_ZOOM + 4;
    int px = 1, py = 1;
    for (int ch = 32; ch < 127; ch++) {
        int gi = ch - 32, gw = f->w[gi] * UI_ZOOM, gh = f->rows * UI_ZOOM;
        if (px + gw + 2 >= AW) { px = 1; py += gh + 2; }
        if (py + gh >= AH) break;
        const uint16_t *rows = f->bits + (size_t)gi * f->rows;
        for (int ry = 0; ry < f->rows; ry++)
            for (int rx = 0; rx < f->w[gi]; rx++)
                if (rows[ry] & (0x8000u >> rx))
                    for (int zy = 0; zy < UI_ZOOM; zy++)
                        for (int zx = 0; zx < UI_ZOOM; zx++)
                            page[(size_t)(py + ry * UI_ZOOM + zy) * AW + px + rx * UI_ZOOM + zx] = 255;
        S.glyph[ch] = ui_r(px, py, gw, gh);
        px += gw + 2;
    }
    S.space_w = 3 * UI_ZOOM;
    S.glyph[' '] = ui_r(0, 0, S.space_w, f->rows * UI_ZOOM);

    Uint32 *rgba = malloc((size_t)AW * AH * 4);
    if (!rgba) { free(page); return 0; }
    for (int i = 0; i < AW * AH; i++) rgba[i] = ((Uint32)page[i] << 24) | 0x00FFFFFFu;
    S.font = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, AW, AH);
    if (S.font) {
        SDL_UpdateTexture(S.font, NULL, rgba, AW * 4);
        SDL_SetTextureBlendMode(S.font, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(S.font, SDL_ScaleModeNearest);
    }
    free(rgba); free(page);
    return S.font != NULL;
}

void ui_shutdown(void) { if (S.font) SDL_DestroyTexture(S.font); S.font = NULL; }

int ui_line_h(void) { return S.line_h; }

int ui_text_w(const char *s)
{
    int w = 0;
    for (; s && *s; s++) {
        unsigned char c = (unsigned char)*s;
        w += (c < 128 && S.glyph[c].w ? S.glyph[c].w : S.space_w) + UI_ZOOM;
    }
    return w;
}

void ui_draw_text(int x, int y, const char *s, ui_col c)
{
    if (!S.font || !s) return;
    SDL_SetTextureColorMod(S.font, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(S.font, c.a);
    for (; *s; s++) {
        unsigned char ch = (unsigned char)*s;
        if (ch >= 128) ch = '?';
        ui_rect g = S.glyph[ch];
        if (g.w && ch != ' ') {
            SDL_Rect sr = { g.x, g.y, g.w, g.h }, dr = { x, y, g.w, g.h };
            SDL_RenderCopy(S.ren, S.font, &sr, &dr);
        }
        x += (g.w ? g.w : S.space_w) + UI_ZOOM;
    }
}

void ui_draw_text_c(ui_rect r, const char *s, ui_col c)
{
    ui_draw_text(r.x + (r.w - ui_text_w(s)) / 2, r.y + (r.h - (S.line_h - 4)) / 2, s, c);
}

/* ---------------------------------------------------------------- draw */

static void setcol(ui_col c) { SDL_SetRenderDrawColor(S.ren, c.r, c.g, c.b, c.a); }

void ui_fill(ui_rect r, ui_col c)
{
    if (r.w <= 0 || r.h <= 0) return;
    setcol(c);
    SDL_Rect q = { r.x, r.y, r.w, r.h };
    SDL_RenderFillRect(S.ren, &q);
}

void ui_line_rect(ui_rect r, ui_col c)
{
    if (r.w <= 0 || r.h <= 0) return;
    setcol(c);
    SDL_Rect q = { r.x, r.y, r.w, r.h };
    SDL_RenderDrawRect(S.ren, &q);
}

void ui_hline(int x, int y, int w, ui_col c) { ui_fill(ui_r(x, y, w, 1), c); }

void ui_clip(ui_rect r) { SDL_Rect q = { r.x, r.y, r.w, r.h }; SDL_RenderSetClipRect(S.ren, &q); }
void ui_clip_off(void) { SDL_RenderSetClipRect(S.ren, NULL); }

void ui_tex(SDL_Texture *t, ui_rect src, ui_rect dst)
{
    if (!t) return;
    SDL_Rect s = { src.x, src.y, src.w, src.h }, d = { dst.x, dst.y, dst.w, dst.h };
    SDL_RenderCopy(S.ren, t, src.w ? &s : NULL, &d);
}

/* A chunky two-tone frame: pixel-art rather than tool-grey. */
static void frame(ui_rect r, ui_col face, ui_col edge)
{
    ui_fill(r, face);
    ui_line_rect(r, edge);
}

/* ---------------------------------------------------------------- input */

void ui_event(const SDL_Event *e)
{
    switch (e->type) {
    case SDL_MOUSEMOTION: S.mx = e->motion.x; S.my = e->motion.y; break;
    case SDL_MOUSEBUTTONDOWN:
        if (e->button.button == SDL_BUTTON_LEFT)  { S.down = 1; S.press_x = e->button.x; S.press_y = e->button.y; }
        if (e->button.button == SDL_BUTTON_RIGHT) S.rdown = 1;
        S.mx = e->button.x; S.my = e->button.y;
        break;
    case SDL_MOUSEBUTTONUP:
        if (e->button.button == SDL_BUTTON_LEFT)  S.down = 0;
        if (e->button.button == SDL_BUTTON_RIGHT) S.rdown = 0;
        S.mx = e->button.x; S.my = e->button.y;
        break;
    case SDL_MOUSEWHEEL: S.scroll += e->wheel.y; break;
    case SDL_TEXTINPUT:
        if (strlen(S.typed) + strlen(e->text.text) < sizeof S.typed - 1) strcat(S.typed, e->text.text);
        break;
    case SDL_KEYDOWN:
        if (e->key.keysym.scancode < SDL_NUM_SCANCODES) S.keys[e->key.keysym.scancode] = 1;
        S.ctrl  = (e->key.keysym.mod & KMOD_CTRL)  != 0;
        S.shift = (e->key.keysym.mod & KMOD_SHIFT) != 0;
        break;
    case SDL_KEYUP:
        S.ctrl  = (e->key.keysym.mod & KMOD_CTRL)  != 0;
        S.shift = (e->key.keysym.mod & KMOD_SHIFT) != 0;
        break;
    }
}

/* Clicks that land in an open dropdown must not reach the widgets underneath. */
static int inside(ui_rect r, int x, int y)
{
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

/* Input that lands on a dropdown list belongs to it, not to whatever sits underneath. A modal panel is
 * the same idea the other way round: everything OUTSIDE it is out of bounds while it is up. */
static int blocked(int x, int y)
{
    if (S.modal_on && !inside(S.modal, x, y)) return 1;
    if (!S.pop.open) return 0;
    return inside(S.pop.r, x, y);
}

int ui_hover(ui_rect r)
{
    if (blocked(S.mx, S.my)) return 0;
    return S.mx >= r.x && S.mx < r.x + r.w && S.my >= r.y && S.my < r.y + r.h;
}

int ui_press(ui_rect r)  { return ui_hover(r) && S.down && !S.pdown; }
int ui_rclick(ui_rect r) { return ui_hover(r) && !S.rdown && S.prdown; }
int ui_down(void)        { return S.down; }
int ui_scroll_y(void)    { return S.scroll; }
void ui_mouse(int *x, int *y) { if (x) *x = S.mx; if (y) *y = S.my; }
int ui_ctrl(void)  { return S.ctrl; }
int ui_shift(void) { return S.shift; }
int ui_key(SDL_Scancode sc) { return sc < SDL_NUM_SCANCODES && S.keys[sc]; }
int ui_want_text(void) { return S.edit.id != 0; }

const char *ui_notice_take(void)
{
    if (!S.notice_on) return NULL;
    S.notice_on = 0;
    return S.notice;
}

int ui_caret_rect(ui_rect *out)
{
    if (S.caret_on && out) *out = S.caret;
    return S.caret_on;
}

static void ui_notice(const char *fmt, ...)
{
    va_list a; va_start(a, fmt);
    vsnprintf(S.notice, sizeof S.notice, fmt, a);
    va_end(a);
    S.notice_on = 1;
}

int ui_click(ui_rect r)
{
    if (S.down || !S.pdown) return 0;                 /* only on release */
    if (S.pop.ate == S.frame_no) return 0;            /* a dropdown already took this release */
    if (blocked(S.press_x, S.press_y)) return 0;
    int in_now = S.mx >= r.x && S.mx < r.x + r.w && S.my >= r.y && S.my < r.y + r.h;
    int in_press = S.press_x >= r.x && S.press_x < r.x + r.w && S.press_y >= r.y && S.press_y < r.y + r.h;
    return in_now && in_press;
}

void ui_begin(int win_w, int win_h)
{
    S.frame_no++;
    S.win_w = win_w; S.win_h = win_h;
    S.np = 0; S.nseen = 0;
    S.tip.on = 0;
    S.modal_on = 0;
    S.drag.released = 0;
    S.hot = 0;
    S.caret_on = 0;

    /* the root panel is the whole window */
    panel_t *p = &S.panel[S.np++];
    memset(p, 0, sizeof *p);
    p->r = ui_r(0, 0, win_w, win_h);
    p->cy = 0;
    p->ncols = 1; p->col = 0; p->col_x[0] = 0; p->col_w[0] = win_w; p->row_h = S.line_h;

    ui_fill(ui_r(0, 0, win_w, win_h), UI_BG);
}

void ui_end(void)
{
    /* dropdown list, over everything */
    if (S.pop.open) {
        ui_rect r = S.pop.r;
        ui_clip_off();
        ui_fill(ui_r(r.x + 2, r.y + 3, r.w, r.h), (ui_col){ 0, 0, 0, 120 });
        frame(r, UI_PANEL, UI_MINT);
        int row = S.line_h + 4;
        for (int i = 0; i < S.pop.n; i++) {
            ui_rect q = ui_r(r.x + 2, r.y + 2 + i * row, r.w - 4, row);
            int hov = S.mx >= q.x && S.mx < q.x + q.w && S.my >= q.y && S.my < q.y + q.h;
            if (hov) ui_fill(q, UI_MINT_DIM);
            int sel = (S.pop.open_val == i);
            ui_draw_text(q.x + 6, q.y + 2, S.pop.opts[i], hov ? UI_PALE : (sel ? UI_MINT : UI_PALE));
            if (sel) ui_draw_text(q.x + q.w - 14, q.y + 2, "<", UI_MINT);
        }
        /* A choice is taken in ui_dropdown on the release frame, while the caller is still on the
         * stack. This only draws the list and closes it if its owner was not drawn that frame. */
        if (S.pop.seen != S.frame_no) S.pop.open = 0;      /* owner gone (tab switch, scrolled away) */
        else if (S.pop.opened == S.frame_no) { /* just opened; let it be seen before it can be dismissed */ }
        else if (!S.down && S.pdown && !blocked(S.press_x, S.press_y)) S.pop.open = 0;   /* click away */
        else if (S.keys[SDL_SCANCODE_ESCAPE]) S.pop.open = 0;
    }

    /* the thing being dragged rides under the cursor */
    if (S.drag.on && S.down) {
        int w = ui_text_w(S.drag.label) + 14;
        ui_rect g = ui_r(S.mx + 10, S.my + 8, w, S.line_h + 4);
        ui_clip_off();
        ui_fill(ui_r(g.x + 2, g.y + 2, g.w, g.h), (ui_col){ 0, 0, 0, 110 });
        frame(g, UI_MINT_DIM, UI_MINT);
        ui_draw_text(g.x + 7, g.y + 3, S.drag.label, UI_PALE);
    }
    if (S.drag.on && !S.down) { S.drag.released = 1; S.drag.on = 0; }

    /* tooltip last, so it is never covered */
    if (S.tip.on) {
        const char *t = S.tip.txt;
        int w = ui_text_w(t) + 14, h = S.line_h + 6;
        int x = S.tip.x + 14, y = S.tip.y + S.line_h + 10;
        if (x + w > S.win_w - 4) x = S.win_w - 4 - w;
        if (y + h > S.win_h - 4) y = S.tip.y - h - 4;
        if (y < 2) y = 2;
        ui_clip_off();
        ui_fill(ui_r(x + 2, y + 2, w, h), (ui_col){ 0, 0, 0, 130 });
        frame(ui_r(x, y, w, h), UI_SUNK, UI_MINT);
        ui_draw_text(x + 7, y + 4, t, UI_PALE);
    }

    ui_clip_off();
    S.pmx = S.mx; S.pmy = S.my;
    S.pdown = S.down; S.prdown = S.rdown;
    S.scroll = 0;
    S.typed[0] = 0;
    memset(S.keys, 0, sizeof S.keys);
}

/* ---------------------------------------------------------------- layout */

static panel_t *P(void) { return &S.panel[S.np - 1]; }

void ui_panel(ui_rect r, const char *title)
{
    frame(r, UI_PANEL, UI_EDGE);
    int top = 0;
    if (title && *title) {
        ui_fill(ui_r(r.x + 1, r.y + 1, r.w - 2, S.line_h + 4), UI_SUNK);
        ui_draw_text(r.x + PAD, r.y + 3, title, UI_MINT);
        top = S.line_h + 5;
    }
    if (S.np >= MAXPANEL) return;
    panel_t *p = &S.panel[S.np++];
    memset(p, 0, sizeof *p);
    p->r = ui_r(r.x + PAD, r.y + top + PAD, r.w - PAD * 2, r.h - top - PAD * 2);
    p->cy = p->r.y;
    p->row_h = S.line_h;
    p->ncols = 1; p->col = 0; p->col_x[0] = p->r.x; p->col_w[0] = p->r.w;
}

void ui_panel_end(void) { if (S.np > 1) S.np--; }

ui_rect ui_panel_rect(void) { return P()->r; }

/* Narrow the current panel from the left, so a block of rows reads as belonging to the row above
 * it. Always paired with ui_outdent and the same number. */
void ui_indent(int px)
{
    panel_t *p = P();
    p->r.x += px; p->r.w -= px;
    p->col_x[0] = p->r.x; p->col_w[0] = p->r.w;
}
void ui_outdent(int px)
{
    panel_t *p = P();
    p->r.x -= px; p->r.w += px;
    p->col_x[0] = p->r.x; p->col_w[0] = p->r.w;
}

void ui_row(int n, const int *widths, int h)
{
    panel_t *p = P();
    if (n > MAXCOL) n = MAXCOL;
    if (p->col != 0) p->cy += p->row_h + 4;          /* finish a partly used row */
    p->row_h = h > 0 ? h : S.line_h;
    p->ncols = n; p->col = 0;

    int fixed = 0, flex = 0;
    for (int i = 0; i < n; i++) {
        int w = widths ? widths[i] : 0;
        if (w > 0) fixed += w; else flex++;
    }
    int gap = 5, left = p->r.w - fixed - gap * (n - 1);
    int each = flex ? (left > 0 ? left / flex : 1) : 0;
    int x = p->r.x;
    for (int i = 0; i < n; i++) {
        int w = widths ? widths[i] : 0;
        p->col_w[i] = w > 0 ? w : each;
        p->col_x[i] = x;
        x += p->col_w[i] + gap;
    }
}

void ui_row1(int h) { ui_row(1, NULL, h); }

static ui_rect s_last;

ui_rect ui_last_rect(void) { return s_last; }

ui_rect ui_next(void)
{
    panel_t *p = P();
    if (p->col >= p->ncols) { p->cy += p->row_h + 4; p->col = 0; }
    ui_rect r = ui_r(p->col_x[p->col], p->cy - p->scroll, p->col_w[p->col], p->row_h);
    p->col++;
    if (p->col >= p->ncols) { p->cy += p->row_h + 4; p->col = 0; }
    p->content_h = p->cy - p->r.y;
    s_last = r;
    return r;
}

void ui_space(int px) { panel_t *p = P(); if (p->col) { p->cy += p->row_h + 4; p->col = 0; } p->cy += px; }

void ui_sep(void)
{
    panel_t *p = P();
    if (p->col) { p->cy += p->row_h + 4; p->col = 0; }
    p->cy += 4;
    ui_hline(p->r.x, p->cy - p->scroll, p->r.w, UI_EDGE);
    p->cy += 5;
}

/* ---------------------------------------------------------------- scrolling regions */

void ui_scroll_begin(const char *id, int h)
{
    panel_t *p = P();
    if (p->col) { p->cy += p->row_h + 4; p->col = 0; }
    ui_rect box = ui_r(p->r.x, p->cy - p->scroll, p->r.w, h > 0 ? h : p->r.y + p->r.h - p->cy);
    uint32_t sid = wid(id);
    slot_t *st = slot_of(sid);

    ui_fill(box, UI_SUNK);
    ui_line_rect(box, UI_EDGE);
    if (ui_hover(box) && S.scroll) st->i -= S.scroll * 36;

    ui_clip(ui_r(box.x + 1, box.y + 1, box.w - 2, box.h - 2));

    if (S.np >= MAXPANEL) return;
    panel_t *q = &S.panel[S.np++];
    memset(q, 0, sizeof *q);
    q->r = ui_r(box.x + PAD, box.y + PAD, box.w - PAD * 2 - 8, box.h - PAD * 2);
    q->cy = q->r.y;
    q->row_h = S.line_h;
    q->ncols = 1; q->col = 0; q->col_x[0] = q->r.x; q->col_w[0] = q->r.w;
    q->scroll = st->i < 0 ? 0 : st->i;
    q->scroll_id = sid;
}

void ui_scroll_end(void)
{
    if (S.np <= 1) return;
    panel_t *q = P();
    uint32_t sid = q->scroll_id;
    int content = q->content_h, view = q->r.h, scroll = q->scroll;
    ui_rect box = ui_r(q->r.x - PAD, q->r.y - PAD, q->r.w + PAD * 2 + 8, q->r.h + PAD * 2);
    S.np--;
    ui_clip_off();

    slot_t *st = slot_of(sid);
    int maxs = content - view; if (maxs < 0) maxs = 0;
    if (st->i > maxs) st->i = maxs;
    if (st->i < 0) st->i = 0;

    if (maxs > 0) {                                  /* a bar you can actually grab */
        ui_rect track = ui_r(box.x + box.w - 9, box.y + 2, 7, box.h - 4);
        ui_fill(track, UI_BG);
        int kh = view * track.h / (content ? content : 1); if (kh < 18) kh = 18;
        int ky = track.y + (track.h - kh) * scroll / maxs;
        ui_rect knob = ui_r(track.x, ky, track.w, kh);
        int hot = ui_hover(knob) || ui_hover(track);
        ui_fill(knob, hot ? UI_MINT : UI_MINT_DIM);
        if (S.down && ui_hover(track)) {
            int want = (S.my - track.y - kh / 2) * maxs / (track.h - kh > 0 ? track.h - kh : 1);
            st->i = want < 0 ? 0 : (want > maxs ? maxs : want);
        }
    }
    /* advance the parent past the box */
    panel_t *p = P();
    p->cy = box.y + box.h + p->scroll + 5;
    p->col = 0;
    p->content_h = p->cy - p->r.y;
}

/* ---------------------------------------------------------------- label helpers */

/* Like split, but for a control that only needs so much room. A checkbox's control is a 17 pixel
 * box and the word yes or no - about 70 pixels - yet the shared split handed it 46% of the row
 * whatever its size. In a narrow panel that left the label less than half the row and perfectly
 * readable text came out as "Dim the othe" with a dot after it. Widen the label when it needs the
 * room and the control does not, and leave every row whose label already fits exactly as it was,
 * so forms stay lined up. */
static void split_for(ui_rect r, ui_rect *lab, ui_rect *ctl, int need, const char *label)
{
    int lw = r.w * 46 / 100;
    if (lw > 300) lw = 300;
    int want = ui_text_w(label) + 12;
    int room = r.w - need;
    if (want > lw && room > lw) lw = want < room ? want : room;
    if (lw < 54) lw = 54;
    if (lw > r.w - 40) lw = r.w - 40;
    *lab = ui_r(r.x, r.y, lw - 6, r.h);
    *ctl = ui_r(r.x + lw, r.y, r.w - lw, r.h);
}

static void split(ui_rect r, ui_rect *lab, ui_rect *ctl)
{
    int lw = r.w * 46 / 100;
    if (lw > 300) lw = 300;
    if (lw < 54)  lw = 54;
    if (lw > r.w - 40) lw = r.w - 40;
    *lab = ui_r(r.x, r.y, lw - 6, r.h);
    *ctl = ui_r(r.x + lw, r.y, r.w - lw, r.h);
}

/* Clipped, so a long label is cut rather than drawn over the field beside it. A cut label still reads,
 * a label lying under a value does not. */
static void vlabel(ui_rect r, const char *s)
{
    int y = r.y + (r.h - (S.line_h - 4)) / 2;
    if (ui_text_w(s) <= r.w) { ui_draw_text(r.x, y, s, UI_PALE); return; }
    ui_clip(r);
    ui_draw_text(r.x, y, s, UI_PALE);
    ui_clip_off();
    ui_fill(ui_r(r.x + r.w - 7, y, 7, S.line_h - 5), UI_PANEL);
    ui_draw_text(r.x + r.w - 7, y, ".", UI_MINT_DIM);
    if (ui_hover(r)) { S.tip.on = 1; S.tip.x = S.mx; S.tip.y = r.y;
        snprintf(S.tip.txt, sizeof S.tip.txt, "%.200s", s); }
}

void ui_tip(const char *txt)
{
    /* attach to the cell most recently claimed: recompute it from the cursor */
    if (!txt || !*txt) return;
    panel_t *p = P();
    int col = p->col ? p->col - 1 : p->ncols - 1;
    int cy = p->col ? p->cy : p->cy - p->row_h - 4;
    ui_rect r = ui_r(p->col_x[col], cy - p->scroll, p->col_w[col], p->row_h);
    if (ui_hover(r)) {
        S.tip.on = 1; S.tip.x = S.mx; S.tip.y = r.y;
        snprintf(S.tip.txt, sizeof S.tip.txt, "%s", txt);
    }
}

void ui_tip_at(int x, int y, const char *txt)
{
    if (!txt || !*txt) return;
    S.tip.on = 1; S.tip.x = x; S.tip.y = y - S.line_h - 10;
    snprintf(S.tip.txt, sizeof S.tip.txt, "%.200s", txt);
}

void ui_help(const char *txt)
{
    ui_rect r = ui_next();
    ui_rect q = ui_r(r.x, r.y + (r.h - 16) / 2, 16, 16);
    int hov = ui_hover(q);
    frame(q, hov ? UI_MINT_DIM : UI_SUNK, hov ? UI_MINT : UI_EDGE);
    ui_draw_text_c(q, "?", hov ? UI_PALE : UI_MINT_DIM);
    if (hov && txt) { S.tip.on = 1; S.tip.x = S.mx; S.tip.y = q.y; snprintf(S.tip.txt, sizeof S.tip.txt, "%s", txt); }
}

void ui_label(const char *fmt, ...)
{
    char b[512]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    vlabel(ui_next(), b);
}

void ui_label_dim(const char *fmt, ...)
{
    char b[512]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    ui_rect r = ui_next();
    ui_draw_text(r.x, r.y + (r.h - (S.line_h - 4)) / 2, b, UI_MINT_DIM);
}

/* A line of dim help text, wrapped to the panel it is in. The single-line version simply ran off
 * the edge of a narrow panel, so a map layer's help read "The floor. Paint this one sol" and the
 * screen-size line lost the word it ended with. Takes as many rows as it needs. */
void ui_label_wrap(const char *fmt, ...)
{
    char b[512]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    panel_t *pn = P();
    int w = pn->col_w[0], lh = S.line_h;
    const char *p = b;
    while (*p) {
        while (*p == ' ') p++;
        if (!*p) break;
        const char *last_fit = NULL, *q = p;
        char tmp[512];
        for (;;) {
            while (*q && *q != ' ') q++;                 /* end of this word */
            size_t n = (size_t)(q - p);
            if (n >= sizeof tmp) n = sizeof tmp - 1;
            memcpy(tmp, p, n); tmp[n] = 0;
            if (ui_text_w(tmp) <= w) last_fit = q;
            else break;
            if (!*q) break;
            q++;                                         /* step over the space and try one more */
        }
        if (!last_fit) {                                 /* one word longer than the panel */
            last_fit = p;
            while (*last_fit && *last_fit != ' ') last_fit++;
        }
        size_t n = (size_t)(last_fit - p);
        if (n >= sizeof tmp) n = sizeof tmp - 1;
        memcpy(tmp, p, n); tmp[n] = 0;
        ui_row1(lh);
        ui_rect r = ui_next();
        ui_draw_text(r.x, r.y, tmp, UI_MINT_DIM);
        p = last_fit;
    }
}

void ui_title(const char *txt)
{
    ui_rect r = ui_next();
    ui_draw_text(r.x, r.y + (r.h - (S.line_h - 4)) / 2, txt, UI_MINT);
    ui_hline(r.x, r.y + r.h - 1, r.w, UI_MINT_DIM);
}

/* ---------------------------------------------------------------- buttons */

int ui_button_col(const char *txt, ui_col c)
{
    ui_rect r = ui_next();
    uint32_t id = wid(txt);
    int hov = ui_hover(r), hit = ui_click(r);
    if (hov && S.down) S.active = id;
    int push = hov && S.down;
    ui_fill(ui_r(r.x + 1, r.y + 2, r.w, r.h), (ui_col){ 0, 0, 0, 70 });
    frame(r, push ? UI_MINT_DIM : (hov ? UI_EDGE : UI_PANEL), c);
    ui_draw_text_c(ui_r(r.x, r.y + (push ? 1 : 0), r.w, r.h), txt, hov ? UI_PALE : c);
    return hit;
}

int ui_button(const char *txt) { return ui_button_col(txt, UI_MINT); }

int ui_icon_button(const char *glyph, const char *tip)
{
    ui_rect r = ui_next();
    int hov = ui_hover(r), hit = ui_click(r);
    frame(r, hov ? UI_EDGE : UI_PANEL, hov ? UI_MINT : UI_MINT_DIM);
    ui_draw_text_c(r, glyph, hov ? UI_PALE : UI_MINT);
    if (hov && tip) { S.tip.on = 1; S.tip.x = S.mx; S.tip.y = r.y; snprintf(S.tip.txt, sizeof S.tip.txt, "%s", tip); }
    return hit;
}

int ui_toggle(const char *txt, int *on)
{
    ui_rect r = ui_next();
    int hov = ui_hover(r), hit = ui_click(r);
    if (hit) *on = !*on;
    frame(r, *on ? UI_MINT_DIM : (hov ? UI_EDGE : UI_PANEL), *on ? UI_MINT : UI_MINT_DIM);
    ui_draw_text_c(r, txt, *on || hov ? UI_PALE : UI_MINT);
    return hit;
}

int ui_checkbox(const char *label, int *v)
{
    ui_rect r = ui_next(), lab, ctl;
    split_for(r, &lab, &ctl, 70, label);          /* the box plus "yes" is about 70 wide */
    vlabel(lab, label);
    ui_rect box = ui_r(ctl.x, ctl.y + (ctl.h - 17) / 2, 17, 17);
    int hov = ui_hover(r), hit = ui_click(r);
    if (hit) *v = !*v;
    frame(box, *v ? UI_MINT : UI_SUNK, hov ? UI_MINT : UI_EDGE);
    if (*v) {
        ui_fill(ui_r(box.x + 4, box.y + 8,  3, 3), UI_INK);
        ui_fill(ui_r(box.x + 6, box.y + 10, 3, 3), UI_INK);
        ui_fill(ui_r(box.x + 8, box.y + 8,  3, 3), UI_INK);
        ui_fill(ui_r(box.x + 10, box.y + 5, 3, 3), UI_INK);
    }
    ui_draw_text(box.x + 25, ctl.y + (ctl.h - (S.line_h - 4)) / 2, *v ? "yes" : "no",
                 *v ? UI_MINT : UI_MINT_DIM);
    return hit;
}

/* ---------------------------------------------------------------- text entry */

static int edit_run(uint32_t id, ui_rect box, char *buf, int bufsz, int multiline)
{
    int changed = 0;
    int focus = (S.edit.id == id);

    if (ui_press(box) && !focus) {
        S.edit.id = id; S.edit.buf = buf; S.edit.bufsz = bufsz;
        S.edit.caret = (int)strlen(buf);
        SDL_StartTextInput();
        focus = 1;
    } else if (S.down && !S.pdown && !ui_hover(box) && focus) {
        S.edit.id = 0; SDL_StopTextInput(); focus = 0;
    }

    if (focus) {
        int len = (int)strlen(buf);
        if (S.edit.caret > len) S.edit.caret = len;
        if (S.typed[0] && !S.ctrl) {
            int add = (int)strlen(S.typed);
            if (len + add < bufsz - 1) {
                memmove(buf + S.edit.caret + add, buf + S.edit.caret, (size_t)(len - S.edit.caret + 1));
                memcpy(buf + S.edit.caret, S.typed, (size_t)add);
                S.edit.caret += add; changed = 1;
            } else ui_notice("field is full");
        }
        if (S.keys[SDL_SCANCODE_BACKSPACE] && S.edit.caret > 0) {
            memmove(buf + S.edit.caret - 1, buf + S.edit.caret, (size_t)(len - S.edit.caret + 1));
            S.edit.caret--; changed = 1;
        }
        if (S.keys[SDL_SCANCODE_DELETE] && S.edit.caret < len) {
            memmove(buf + S.edit.caret, buf + S.edit.caret + 1, (size_t)(len - S.edit.caret));
            changed = 1;
        }
        if (S.keys[SDL_SCANCODE_LEFT]  && S.edit.caret > 0)   S.edit.caret--;
        if (S.keys[SDL_SCANCODE_RIGHT] && S.edit.caret < len) S.edit.caret++;
        if (S.keys[SDL_SCANCODE_HOME]) S.edit.caret = 0;
        if (S.keys[SDL_SCANCODE_END])  S.edit.caret = len;
        if (multiline && S.keys[SDL_SCANCODE_RETURN]) {
            if (len + 1 < bufsz - 1) {
                memmove(buf + S.edit.caret + 1, buf + S.edit.caret, (size_t)(len - S.edit.caret + 1));
                buf[S.edit.caret++] = '\n'; changed = 1;
            } else ui_notice("field is full");
        }
        if (!multiline && (S.keys[SDL_SCANCODE_RETURN] || S.keys[SDL_SCANCODE_TAB] ||
                           S.keys[SDL_SCANCODE_ESCAPE])) { S.edit.id = 0; SDL_StopTextInput(); }
    }

    frame(box, UI_SUNK, focus ? UI_MINT : UI_EDGE);
    ui_clip(ui_r(box.x + 1, box.y + 1, box.w - 2, box.h - 2));

    if (multiline) {
        int y = box.y + 4;
        const char *s = buf;
        char line[256];
        while (*s && y < box.y + box.h - 2) {
            const char *nl = strchr(s, '\n');
            size_t n = nl ? (size_t)(nl - s) : strlen(s);
            if (n > sizeof line - 1) n = sizeof line - 1;
            memcpy(line, s, n); line[n] = 0;
            ui_draw_text(box.x + 5, y, line, UI_PALE);
            y += S.line_h;
            if (!nl) break;
            s = nl + 1;
        }
        if (focus) {
            int line = 0, col = 0;
            for (int k = 0; k < S.edit.caret && buf[k]; k++) {
                if (buf[k] == '\n') { line++; col = 0; }
                else col++;
            }
            int start = S.edit.caret - col;
            char head[512];
            int n = col < (int)sizeof head - 1 ? col : (int)sizeof head - 1;
            memcpy(head, buf + start, (size_t)n); head[n] = 0;
            S.caret = ui_r(box.x + 5 + ui_text_w(head), box.y + 4 + line * S.line_h, 2, S.line_h - 4);
            S.caret_on = 1;
            if ((SDL_GetTicks() / 450) % 2 == 0) ui_fill(S.caret, UI_MINT);
        }
    } else {
        int tw = ui_text_w(buf);
        int off = tw > box.w - 12 ? (box.w - 12) - tw : 0;
        ui_draw_text(box.x + 5 + off, box.y + (box.h - (S.line_h - 4)) / 2, buf, UI_PALE);
        if (focus) {
            char head[512];
            int n = S.edit.caret < (int)sizeof head - 1 ? S.edit.caret : (int)sizeof head - 1;
            memcpy(head, buf, (size_t)n); head[n] = 0;
            S.caret = ui_r(box.x + 5 + off + ui_text_w(head), box.y + 3, 2, box.h - 6);
            S.caret_on = 1;
            if ((SDL_GetTicks() / 450) % 2 == 0) ui_fill(S.caret, UI_MINT);
        }
    }
    ui_clip_off();
    return changed;
}

int ui_text(const char *label, char *buf, int bufsz)
{
    ui_rect r = ui_next(), lab, ctl;
    split(r, &lab, &ctl);
    vlabel(lab, label);
    return edit_run(wid(label), ctl, buf, bufsz, 0);
}

int ui_textarea(const char *label, char *buf, int bufsz, int lines)
{
    panel_t *p = P();
    if (p->col) { p->cy += p->row_h + 4; p->col = 0; }
    ui_rect lr = ui_r(p->r.x, p->cy - p->scroll, p->r.w, S.line_h);
    vlabel(lr, label);
    p->cy += S.line_h + 2;
    int h = lines * S.line_h + 8;
    ui_rect box = ui_r(p->r.x, p->cy - p->scroll, p->r.w, h);
    p->cy += h + 5;
    p->content_h = p->cy - p->r.y;
    return edit_run(wid(label), box, buf, bufsz, 1);
}

/* ---------------------------------------------------------------- numbers */

static int number_box(uint32_t id, ui_rect box, float *v, float lo, float hi, float step, int isint)
{
    int changed = 0;
    slot_t *st = slot_of(id);
    ui_rect dec = ui_r(box.x, box.y, 16, box.h);
    ui_rect inc = ui_r(box.x + box.w - 16, box.y, 16, box.h);
    ui_rect mid = ui_r(box.x + 16, box.y, box.w - 32, box.h);

    if (ui_click(dec)) { *v -= step; changed = 1; }
    if (ui_click(inc)) { *v += step; changed = 1; }

    /* drag across the middle to scrub */
    if (ui_press(mid)) { S.active = id; st->f = 0; }
    if (S.active == id) {
        if (!S.down) {
            if (fabsf(st->f) < 3.0f) {            /* a click, not a drag: type it */
                S.edit.id = id;
                S.active = 0;
            } else S.active = 0;
        } else {
            st->f += (float)(S.mx - S.pmx);
            if (S.mx != S.pmx) { *v += (float)(S.mx - S.pmx) * step; changed = 1; }
        }
    }

    if (*v < lo) *v = lo;
    if (*v > hi) *v = hi;

    char txt[64];
    if (isint) snprintf(txt, sizeof txt, "%d", (int)lroundf(*v));
    else       snprintf(txt, sizeof txt, "%.2f", *v);

    if (S.edit.id == id) {                        /* typing a number */
        static char tb[64];
        if (S.edit.buf != tb) { snprintf(tb, sizeof tb, "%s", txt); S.edit.buf = tb; S.edit.caret = (int)strlen(tb); SDL_StartTextInput(); }
        int ch = edit_run(id, box, tb, sizeof tb, 0);
        if (ch || S.edit.id != id) {
            float raw = (float)atof(tb);
            float nv = raw;
            if (nv < lo) nv = lo;
            if (nv > hi) nv = hi;
            if (nv != *v) { *v = nv; changed = 1; }
            if (S.edit.id != id && raw != nv) {
                if (isint) ui_notice("clamped to %d", (int)lroundf(nv));
                else ui_notice("clamped to %.2f", nv);
            }
        }
        if (S.edit.id != id) S.edit.buf = NULL;
        return changed;
    }

    int hov = ui_hover(box);
    frame(box, UI_SUNK, hov ? UI_MINT : UI_EDGE);
    ui_fill(ui_r(dec.x + 1, dec.y + 1, dec.w - 1, dec.h - 2), ui_hover(dec) ? UI_MINT_DIM : UI_PANEL);
    ui_fill(ui_r(inc.x, inc.y + 1, inc.w - 1, inc.h - 2), ui_hover(inc) ? UI_MINT_DIM : UI_PANEL);
    ui_draw_text_c(dec, "-", UI_MINT);
    ui_draw_text_c(inc, "+", UI_MINT);
    ui_draw_text_c(mid, txt, UI_PALE);
    if (hov && ui_hover(mid)) { S.tip.on = 1; S.tip.x = S.mx; S.tip.y = box.y;
        snprintf(S.tip.txt, sizeof S.tip.txt, "drag to change, click to type"); }
    return changed;
}

int ui_int(const char *label, int *v, int lo, int hi)
{
    ui_rect r = ui_next(), lab, ctl;
    split(r, &lab, &ctl);
    vlabel(lab, label);
    float f = (float)*v;
    int ch = number_box(wid(label), ctl, &f, (float)lo, (float)hi, 1.0f, 1);
    if (ch) *v = (int)lroundf(f);
    return ch;
}

int ui_float(const char *label, float *v, float lo, float hi, float step)
{
    ui_rect r = ui_next(), lab, ctl;
    split(r, &lab, &ctl);
    vlabel(lab, label);
    return number_box(wid(label), ctl, v, lo, hi, step, 0);
}

int ui_slider(const char *label, float *v, float lo, float hi)
{
    ui_rect r = ui_next(), lab, ctl;
    split(r, &lab, &ctl);
    vlabel(lab, label);
    uint32_t id = wid(label);
    int changed = 0;
    ui_rect track = ui_r(ctl.x, ctl.y + ctl.h / 2 - 4, ctl.w - 46, 8);
    if (ui_press(track)) S.active = id;
    if (S.active == id) {
        if (!S.down) S.active = 0;
        else {
            float t = (float)(S.mx - track.x) / (float)(track.w ? track.w : 1);
            t = t < 0 ? 0 : (t > 1 ? 1 : t);
            float nv = lo + t * (hi - lo);
            if (nv != *v) { *v = nv; changed = 1; }
        }
    }
    float t = (hi > lo) ? (*v - lo) / (hi - lo) : 0;
    frame(track, UI_SUNK, UI_EDGE);
    ui_fill(ui_r(track.x + 1, track.y + 1, (int)(t * (track.w - 2)), track.h - 2), UI_MINT_DIM);
    int kx = track.x + (int)(t * (track.w - 10));
    ui_rect knob = ui_r(kx, track.y - 4, 10, track.h + 8);
    frame(knob, ui_hover(track) || S.active == id ? UI_MINT : UI_PALE, UI_INK);
    char txt[32]; snprintf(txt, sizeof txt, "%.2f", *v);
    ui_draw_text(ctl.x + ctl.w - 42, ctl.y + (ctl.h - (S.line_h - 4)) / 2, txt, UI_MINT);
    return changed;
}

/* ---------------------------------------------------------------- dropdown */

int ui_dropdown(const char *label, int *v, const char *const *opts, int n)
{
    ui_rect r = ui_next(), lab, ctl;
    split(r, &lab, &ctl);
    vlabel(lab, label);
    uint32_t id = wid(label);
    int before = *v;

    if (*v < 0) *v = 0;
    if (*v >= n) *v = n ? n - 1 : 0;

    int open_here = (S.pop.open && S.pop.id == id);
    if (open_here) S.pop.seen = S.frame_no;          /* the owner is on screen this frame */
    int hit_ctl = ui_click(ctl);
    /* Take the choice here rather than in ui_end: callers that pass a local and copy it back only
     * on a true return (and the record pointer must not be left dangling after a tab returns) need
     * the new value and the true return in the same frame. */
    int chosen = -1;
    if (open_here && S.pop.opened != S.frame_no && !S.down && S.pdown) {
        int row = S.line_h + 4;
        ui_rect pr = S.pop.r;
        for (int i = 0; i < n; i++) {
            ui_rect q = ui_r(pr.x + 2, pr.y + 2 + i * row, pr.w - 4, row);
            if (S.mx >= q.x && S.mx < q.x + q.w && S.my >= q.y && S.my < q.y + q.h) { chosen = i; break; }
        }
        if (chosen >= 0) { *v = chosen; S.pop.open = 0; open_here = 0; S.pop.ate = S.frame_no; }
        else if (!hit_ctl) { S.pop.open = 0; open_here = 0; S.pop.ate = S.frame_no; }   /* clicked away */
    }

    int hov = ui_hover(ctl);
    frame(ctl, UI_SUNK, open_here || hov ? UI_MINT : UI_EDGE);
    ui_clip(ui_r(ctl.x + 1, ctl.y + 1, ctl.w - 22, ctl.h - 2));
    ui_draw_text(ctl.x + 6, ctl.y + (ctl.h - (S.line_h - 4)) / 2, n ? opts[*v] : "-", UI_PALE);
    ui_clip_off();
    ui_rect arrow = ui_r(ctl.x + ctl.w - 18, ctl.y + 1, 17, ctl.h - 2);
    ui_fill(arrow, open_here || hov ? UI_MINT_DIM : UI_PANEL);
    ui_draw_text_c(arrow, "v", UI_MINT);

    if (hit_ctl) {
        if (open_here) S.pop.open = 0;
        else {
            int row = S.line_h + 4, h = n * row + 4;
            int y = ctl.y + ctl.h;
            if (y + h > S.win_h - 4) y = ctl.y - h;            /* flip up near the bottom */
            if (y < 2) { y = 2; if (h > S.win_h - 4) h = S.win_h - 4; }
            S.pop.open = 1; S.pop.id = id; S.pop.n = n; S.pop.opts = opts; S.pop.open_val = *v;
            S.pop.opened = S.frame_no; S.pop.ate = S.frame_no; S.pop.seen = S.frame_no;
            S.pop.r = ui_r(ctl.x, y, ctl.w, h);
        }
    }
    /* the wheel steps the value without opening anything */
    if (hov && S.scroll && !S.pop.open) {
        *v -= S.scroll;
        if (*v < 0) *v = 0;
        if (*v >= n) *v = n ? n - 1 : 0;
    }
    return chosen >= 0 || *v != before;
}

/* ---------------------------------------------------------------- list */

int ui_list(const char *id, const char *const *items, int n, int *sel, int h)
{
    panel_t *p = P();
    if (p->col) { p->cy += p->row_h + 4; p->col = 0; }
    ui_rect box = ui_r(p->r.x, p->cy - p->scroll, p->r.w, h);
    p->cy += h + 5;
    p->content_h = p->cy - p->r.y;

    uint32_t lid = wid(id);
    slot_t *st = slot_of(lid);
    int row = S.line_h + 5;
    int view = box.h - 4, content = n * row;
    int maxs = content - view; if (maxs < 0) maxs = 0;
    if (ui_hover(box) && S.scroll) st->i -= S.scroll * row;
    if (st->i > maxs) st->i = maxs;
    if (st->i < 0) st->i = 0;

    frame(box, UI_SUNK, UI_EDGE);
    ui_clip(ui_r(box.x + 1, box.y + 1, box.w - 2, box.h - 2));
    int before = *sel;
    for (int i = 0; i < n; i++) {
        ui_rect q = ui_r(box.x + 2, box.y + 2 - st->i + i * row, box.w - (maxs > 0 ? 12 : 4), row);
        if (q.y + q.h < box.y || q.y > box.y + box.h) continue;
        int hov = ui_hover(q) && ui_hover(box);
        if (i == *sel)      ui_fill(q, UI_MINT_DIM);
        else if (hov)       ui_fill(q, UI_EDGE);
        ui_draw_text(q.x + 6, q.y + 2, items[i], i == *sel || hov ? UI_PALE : UI_MINT);
        if (i == *sel) ui_fill(ui_r(q.x, q.y, 3, q.h), UI_MINT);
        if (hov && S.down && !S.pdown) *sel = i;
    }
    ui_clip_off();
    if (maxs > 0) {
        ui_rect track = ui_r(box.x + box.w - 9, box.y + 2, 7, box.h - 4);
        ui_fill(track, UI_BG);
        int kh = view * track.h / (content ? content : 1); if (kh < 18) kh = 18;
        int ky = track.y + (track.h - kh) * st->i / maxs;
        ui_fill(ui_r(track.x, ky, track.w, kh), ui_hover(track) ? UI_MINT : UI_MINT_DIM);
        if (S.down && ui_hover(track)) {
            int want = (S.my - track.y - kh / 2) * maxs / (track.h - kh > 0 ? track.h - kh : 1);
            st->i = want < 0 ? 0 : (want > maxs ? maxs : want);
        }
    }
    return *sel != before;
}

/* ---------------------------------------------------------------- canvas */

ui_rect ui_canvas(const char *id, ui_rect r, float *zoom, int *panx, int *pany)
{
    uint32_t cid = wid(id);
    slot_t *st = slot_of(cid);
    frame(r, UI_SUNK, UI_EDGE);
    if (ui_hover(r)) {
        if (S.scroll && S.ctrl) {
            float z = *zoom * (S.scroll > 0 ? 1.25f : 0.8f);
            if (z < 0.25f) z = 0.25f;
            if (z > 16.0f) z = 16.0f;
            *zoom = z;
        } else if (S.scroll) *pany -= S.scroll * 48;
        if (S.rdown) {                                  /* right-drag pans */
            if (st->i) { *panx -= S.mx - S.pmx; *pany -= S.my - S.pmy; }
            st->i = 1;
        } else st->i = 0;
    }
    ui_clip(ui_r(r.x + 1, r.y + 1, r.w - 2, r.h - 2));
    return r;
}

int ui_canvas_cell(ui_rect r, float zoom, int panx, int pany, int cell, int *cx, int *cy)
{
    if (!ui_hover(r)) return 0;
    float px = (float)(S.mx - r.x + panx) / zoom;
    float py = (float)(S.my - r.y + pany) / zoom;
    if (px < 0 || py < 0) return 0;
    if (cx) *cx = (int)(px / cell);
    if (cy) *cy = (int)(py / cell);
    return 1;
}

/* ---------------------------------------------------------------- drag and drop */

void ui_drag_set(const char *kind, int value, const char *label)
{
    S.drag.on = 1; S.drag.value = value;
    snprintf(S.drag.kind,  sizeof S.drag.kind,  "%s", kind);
    snprintf(S.drag.label, sizeof S.drag.label, "%s", label ? label : kind);
}

int ui_drag_active(const char *kind, int *value)
{
    if (!S.drag.on || strcmp(S.drag.kind, kind)) return 0;
    if (value) *value = S.drag.value;
    return 1;
}

int ui_drop(ui_rect r, const char *kind, int *value)
{
    if (!S.drag.released || strcmp(S.drag.kind, kind)) return 0;
    if (S.mx < r.x || S.mx >= r.x + r.w || S.my < r.y || S.my >= r.y + r.h) return 0;
    if (value) *value = S.drag.value;
    return 1;
}

int ui_popup_open(void) { return S.pop.open; }
const char *ui_popup_label(int i)
{
    if (!S.pop.open || i < 0 || i >= S.pop.n || !S.pop.opts || !S.pop.opts[i]) return NULL;
    return S.pop.opts[i];
}

void ui_modal_set(ui_rect r) { S.modal = r; S.modal_on = 1; }
void ui_modal_clear(void)    { S.modal_on = 0; }
SDL_Renderer *ui_renderer(void) { return S.ren; }
