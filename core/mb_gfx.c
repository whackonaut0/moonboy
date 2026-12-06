/* Moonboy graphics: 160x120. Every pixel holds a colour id (palette * 5 + shade - 1, 0..224).
 * With the 3D setting on, everything is drawn twice: the left-eye image is shifted by +depth, the right-eye image by -depth
 * (depth > 0 pops out of the screen, depth < 0 sinks into it). With it off, only the one image is drawn, unshifted. */
#include <string.h>
#include "mb_internal.h"

void mb_gfx_reset(mb_t *mb)
{
    mb->cam_x = mb->cam_y = 0;
    mb->clip_x0 = 0; mb->clip_y0 = 0; mb->clip_x1 = mb->sw; mb->clip_y1 = mb->sh;
    mb->cur_pal = 0;
    mb->pen = MB_PAL_COLORS;                 /* the lightest shade */
    mb->cur_font = 0;                        /* every cart starts on font 0 */
    mb->depth = 0;
    mb->depth_used = false;
}

/* ---- 3D helpers ---- */
int mb_anaglyph_red(const uint8_t rgb[3]) { return (54 * rgb[0] + 183 * rgb[1] + 19 * rgb[2]) >> 8; }

void mb_anaglyph_rgb(const uint8_t l[3], const uint8_t r[3], uint8_t out[3])
{
    out[0] = (uint8_t)mb_anaglyph_red(l); out[1] = r[1]; out[2] = r[2];
}

/* The right eye only exists for a cart that asked for the 3D mode in its meta.txt, because the second
 * framebuffer is 75 KB at 320 x 240 and is paid for out of the Lua heap. Turning 3D on for a cart that
 * did not ask is quietly ignored rather than drawing into a buffer that is not there. */
void mb_set_stereo(mb_t *mb, int on)
{
    bool b = on != 0 && mb->fbr != NULL;
    if (b && !mb->stereo) memcpy(mb->fbr, mb->fb, (size_t)mb->sw * mb->sh);   /* a cart that does not redraw everything still shows a sane image */
    mb->stereo = b;
}
int mb_stereo(const mb_t *mb) { return mb->stereo; }
int mb_stereo_active(const mb_t *mb) { return mb->stereo && mb->depth_used; }

/* ---- plotting ---- */
static inline void plot(const mb_t *mb, uint8_t *buf, int x, int y, int c)
{
    if (x < mb->clip_x0 || x >= mb->clip_x1 || y < mb->clip_y0 || y >= mb->clip_y1) return;
    buf[y * mb->sw + x] = (uint8_t)c;
}

static inline void put(mb_t *mb, int x, int y, int c)
{
    x -= mb->cam_x; y -= mb->cam_y;
    if (!mb->stereo) { plot(mb, mb->fb, x, y, c); return; }
    plot(mb, mb->fb, x + mb->depth, y, c);
    if (mb->fbr) plot(mb, mb->fbr, x - mb->depth, y, c);
}

static inline void span(const mb_t *mb, uint8_t *buf, int x0, int x1, int y, int c)
{
    if (y < mb->clip_y0 || y >= mb->clip_y1) return;
    if (x0 < mb->clip_x0) x0 = mb->clip_x0;
    if (x1 >= mb->clip_x1) x1 = mb->clip_x1 - 1;
    if (x0 > x1) return;
    memset(&buf[y * mb->sw + x0], c, (size_t)(x1 - x0 + 1));
}

static inline void hspan(mb_t *mb, int x0, int x1, int y, int c)
{
    y -= mb->cam_y; x0 -= mb->cam_x; x1 -= mb->cam_x;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (!mb->stereo) { span(mb, mb->fb, x0, x1, y, c); return; }
    span(mb, mb->fb, x0 + mb->depth, x1 + mb->depth, y, c);
    if (mb->fbr) span(mb, mb->fbr, x0 - mb->depth, x1 - mb->depth, y, c);
}

void mb_cls(mb_t *mb, int c)
{
    memset(mb->fb, c, (size_t)mb->sw * mb->sh);
    if (mb->stereo && mb->fbr) memset(mb->fbr, c, (size_t)mb->sw * mb->sh);
    mb->clip_x0 = 0; mb->clip_y0 = 0; mb->clip_x1 = mb->sw; mb->clip_y1 = mb->sh;
}

void mb_pset(mb_t *mb, int x, int y, int c) { put(mb, x, y, c); }

int mb_pget(const mb_t *mb, int x, int y)
{
    x -= mb->cam_x; y -= mb->cam_y;
    if (mb->stereo) x += mb->depth;                  /* so that pget finds what pset drew, also with 3D on */
    if (x < 0 || x >= mb->sw || y < 0 || y >= mb->sh) return -1;
    return mb->fb[y * mb->sw + x];
}

void mb_line(mb_t *mb, int x0, int y0, int x1, int y1, int c)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = -(y1 > y0 ? y1 - y0 : y0 - y1), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        put(mb, x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void mb_rectfill(mb_t *mb, int x0, int y0, int x1, int y1, int c)
{
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    for (int y = y0; y <= y1; y++) hspan(mb, x0, x1, y, c);
}

void mb_rect(mb_t *mb, int x0, int y0, int x1, int y1, int c)
{
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    hspan(mb, x0, x1, y0, c);
    if (y1 != y0) hspan(mb, x0, x1, y1, c);
    for (int y = y0 + 1; y < y1; y++) { put(mb, x0, y, c); put(mb, x1, y, c); }
}

void mb_circ(mb_t *mb, int cx, int cy, int r, int c)
{
    if (r < 0) return;
    int x = r, y = 0, err = 1 - r;
    while (x >= y) {
        put(mb, cx + x, cy + y, c); put(mb, cx - x, cy + y, c);
        put(mb, cx + x, cy - y, c); put(mb, cx - x, cy - y, c);
        put(mb, cx + y, cy + x, c); put(mb, cx - y, cy + x, c);
        put(mb, cx + y, cy - x, c); put(mb, cx - y, cy - x, c);
        y++;
        if (err < 0) err += 2 * y + 1; else { x--; err += 2 * (y - x) + 1; }
    }
}

void mb_circfill(mb_t *mb, int cx, int cy, int r, int c)
{
    if (r < 0) return;
    int x = r, y = 0, err = 1 - r;
    while (x >= y) {
        hspan(mb, cx - x, cx + x, cy + y, c);
        if (y) hspan(mb, cx - x, cx + x, cy - y, c);
        if (x != y) {
            hspan(mb, cx - y, cx + y, cy + x, c);
            hspan(mb, cx - y, cx + y, cy - x, c);
        }
        y++;
        if (err < 0) err += 2 * y + 1; else { x--; err += 2 * (y - x) + 1; }
    }
}

static inline void draw_tile(mb_t *mb, int sx, int sy, int dx, int dy, int wpx, int hpx, bool fx, bool fy, int pal)
{
    int base = pal * MB_PAL_COLORS - 1;                 /* colour id = base + shade */
    for (int py = 0; py < hpx; py++) {
        int srow = (fy ? hpx - 1 - py : py) + sy;
        if (srow < 0 || srow >= MB_SHEET_H) continue;
        for (int px = 0; px < wpx; px++) {
            int scol = (fx ? wpx - 1 - px : px) + sx;
            if (scol < 0 || scol >= MB_SHEET_W) continue;
            int s = mb->sheet[srow * MB_SHEET_W + scol];
            if (s == 0) continue;                       /* transparent */
            put(mb, dx + px, dy + py, base + s);
        }
    }
}

void mb_spr(mb_t *mb, int n, int x, int y, int w, int h, bool fx, bool fy, int pal)
{
    if (n < 0 || n >= MB_NUM_SPRITES || w < 1 || h < 1) return;
    int sx = (n % MB_SHEET_COLS) * MB_SPRITE_SIZE, sy = (n / MB_SHEET_COLS) * MB_SPRITE_SIZE;
    draw_tile(mb, sx, sy, x, y, w * MB_SPRITE_SIZE, h * MB_SPRITE_SIZE, fx, fy, pal);
}

/* One pixel row of a sprite block, so a cart can bend a picture row by row (a flag wave, a ripple, a shear)
 * without reading and writing every pixel from Lua. row is 0 at the top of the block. */
void mb_spr_row(mb_t *mb, int n, int x, int y, int w, int h, int row, bool fx, bool fy, int pal)
{
    if (n < 0 || n >= MB_NUM_SPRITES || w < 1 || h < 1) return;
    int wpx = w * MB_SPRITE_SIZE, hpx = h * MB_SPRITE_SIZE;
    if (row < 0 || row >= hpx) return;
    int sx = (n % MB_SHEET_COLS) * MB_SPRITE_SIZE, sy = (n / MB_SHEET_COLS) * MB_SPRITE_SIZE;
    int base = pal * MB_PAL_COLORS - 1;                 /* colour id = base + shade */
    int srow = (fy ? hpx - 1 - row : row) + sy;
    if (srow < 0 || srow >= MB_SHEET_H) return;
    for (int px = 0; px < wpx; px++) {
        int scol = (fx ? wpx - 1 - px : px) + sx;
        if (scol < 0 || scol >= MB_SHEET_W) continue;
        int s = mb->sheet[srow * MB_SHEET_W + scol];
        if (s == 0) continue;                           /* transparent */
        put(mb, x + px, y, base + s);
    }
}

void mb_map(mb_t *mb, int cx, int cy, int sx, int sy, int cw, int ch)
{
    for (int j = 0; j < ch; j++) {
        int my = cy + j;
        if (my < 0 || my >= MB_MAP_H) continue;
        for (int i = 0; i < cw; i++) {
            int mx = cx + i;
            if (mx < 0 || mx >= MB_MAP_W) continue;
            int t = mb->map[my * MB_MAP_W + mx];
            if (t == 0) continue;                      /* tile 0 = empty */
            int ssx = (t % MB_SHEET_COLS) * MB_SPRITE_SIZE, ssy = (t / MB_SHEET_COLS) * MB_SPRITE_SIZE;
            draw_tile(mb, ssx, ssy, sx + i * MB_SPRITE_SIZE, sy + j * MB_SPRITE_SIZE,
                      MB_SPRITE_SIZE, MB_SPRITE_SIZE, false, false, mb->mappal[my * MB_MAP_W + mx]);
        }
    }
}

const mb_font_t *mb_font_of(const mb_t *mb)
{
    int n = mb ? mb->cur_font : 0;
    return &mb_fonts[(n >= 0 && n < MB_NUM_FONTS) ? n : 0];
}

/* Index of a character in a font's tables: ASCII 32..126. Anything else draws as '?', so a byte the console
 * cannot show is visible to whoever wrote the cart instead of silently vanishing. */
static inline int font_idx(unsigned char ch) { return (ch >= 32 && ch <= 126) ? ch - 32 : '?' - 32; }

int mb_text(mb_t *mb, const char *s, int x, int y, int c)
{
    const mb_font_t *f = mb_font_of(mb);
    int cx = x, cy = y;
    for (; *s; s++) {
        unsigned char ch = (unsigned char)*s;
        if (ch == '\n') { cx = x; cy += f->line; continue; }
        int i = font_idx(ch);
        int w = f->w[i];
        const uint16_t *g = f->bits + (size_t)i * f->rows;
        for (int r = 0; r < f->rows; r++)
            for (int k = 0; k < w; k++)
                if (g[r] & (0x8000u >> k)) put(mb, cx + k, cy + r, c);
        cx += w + 1;
    }
    return cx;
}

int mb_text_height(const mb_t *mb) { return mb_font_of(mb)->line; }

/* The console's own screens (cart error screen, the firmware launcher, the emulator menu) always draw in font 0. */
int mb_font_width(int ch)            { return mb_fonts[0].w[font_idx((unsigned char)ch)]; }
const uint16_t *mb_font_rows(int ch) { return mb_fonts[0].bits + (size_t)font_idx((unsigned char)ch) * mb_fonts[0].rows; }
int mb_font_rowcount(void)           { return mb_fonts[0].rows; }
int mb_font_lineheight(void)         { return mb_fonts[0].line; }

/* Width of the widest line in pixels: each character is its own width, with 1 pixel between characters. */
int mb_text_width(const mb_t *mb, const char *s)
{
    const mb_font_t *f = mb_font_of(mb);
    int best = 0, cur = 0;
    for (; *s; s++) {
        if (*s == '\n') { if (cur > best) best = cur; cur = 0; continue; }
        cur += f->w[font_idx((unsigned char)*s)] + 1;
    }
    if (cur > best) best = cur;
    return best ? best - 1 : 0;
}

void mb_draw_error_screen(mb_t *mb)
{
    bool st = mb->stereo;
    mb->stereo = false;                                /* the error screen is always flat */
    mb_gfx_reset(mb);
    const int ui = MB_UI_PALETTE * MB_PAL_COLORS - 1;  /* colour id = ui + shade */
    mb_cls(mb, ui + 1);
    mb_rectfill(mb, 0, 0, mb->sw - 1, 10, ui + 4);
    mb_text(mb, "CART ERROR", 3, 2, ui + 5);
    const int maxw = mb->sw - 6, maxrows = 8, top = 14;
    char line[96];
    const char *p = mb->err;
    int row = 0;
    while (*p && row < maxrows) {
        int n = 0, w = 0, lastsp = -1;
        while (p[n] && p[n] != '\n') {                 /* take characters while they fit in maxw pixels */
            int cw = mb_font_width((unsigned char)p[n]);
            if (w + cw > maxw || n >= (int)sizeof line - 1) break;
            w += cw + 1;
            if (p[n] == ' ') lastsp = n;
            n++;
        }
        if (p[n] && p[n] != '\n' && lastsp > 0 && n - lastsp < 24) n = lastsp;   /* wrap at the last space unless the word is very long */
        if (n == 0) n = 1;                                                        /* always make progress */
        memcpy(line, p, (size_t)n); line[n] = 0;
        mb_text(mb, line, 3, top + row * mb_font_lineheight(), ui + 5);
        row++;
        p += n;
        if (*p == '\n' || *p == ' ') p++;
    }
    if (*p) mb_text(mb, "...", 3, top + row * mb_font_lineheight(), ui + 4);
    mb_text(mb, "A: RESTART CART", 3, mb->sh - 10, ui + 4);
    mb->stereo = st;
    if (st && mb->fbr) memcpy(mb->fbr, mb->fb, (size_t)mb->sw * mb->sh);
}
