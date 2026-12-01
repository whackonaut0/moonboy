#include <string.h>
#include <stdio.h>
#include "launcher.h"
#include "mb_config.h"

extern const uint16_t *mb_font_rows(int ch);   /* Moonboy Round font from the core */
extern int mb_font_width(int ch);
extern int mb_font_rowcount(void);
extern int mb_font_lineheight(void);

static void px(uint8_t *fb, int x, int y, int c) { if (x >= 0 && x < MB_SCREEN_W && y >= 0 && y < MB_SCREEN_H) fb[y * MB_SCREEN_W + x] = (uint8_t)c; }
static void text(uint8_t *fb, int x, int y, const char *s, int c)
{
    for (; *s; s++) {
        const uint16_t *g = mb_font_rows((unsigned char)*s);
        int w = mb_font_width((unsigned char)*s);
        for (int r = 0; r < mb_font_rowcount(); r++) for (int k = 0; k < w; k++) if (g[r] & (0x8000u >> k)) px(fb, x + k, y + r, c);
        x += w + 1;
    }
}
static int text_w(const char *s)
{
    int w = 0;
    for (; *s; s++) w += mb_font_width((unsigned char)*s) + 1;
    return w ? w - 1 : 0;
}
/* how many characters of s fit in maxw pixels */
static int fit_chars(const char *s, int maxw)
{
    int w = 0, n = 0;
    for (; s[n]; n++) { int cw = mb_font_width((unsigned char)s[n]); if (w + cw > maxw) break; w += cw + 1; }
    return n;
}

/* Same look as the desktop emulator's launcher, in the five shades of palette MB_UI_PALETTE:
 * shade 1 background, 2 header, 4 text, 3 highlight and error bar. */
#define UI(shade) (MB_UI_PALETTE * MB_PAL_COLORS + ((shade) == 4 ? 5 : (shade) == 3 ? 4 : (shade)) - 1)   /* the five-shade palette: old shades 1,2,3,4 become 1,2,4,5 */
void launcher_draw(uint8_t *fb, const cart_entry_t *list, int n, int sel, const char *msg, const char *status)
{
    memset(fb, UI(1), MB_SCREEN_W * MB_SCREEN_H);
    for (int y = 0; y < 11; y++) for (int x = 0; x < MB_SCREEN_W; x++) px(fb, x, y, UI(2));
    text(fb, 3, 2, "MOONBOY " MB_VERSION_STR, UI(4));
    if (status && status[0]) text(fb, MB_SCREEN_W - text_w(status) - 3, 2, status, UI(4));
    const int rows = 9;
    int first = sel >= rows ? sel - rows + 1 : 0;
    for (int i = first; i < n && i < first + rows; i++) {
        int y = 14 + (i - first) * mb_font_lineheight();
        char line[40]; snprintf(line, sizeof line, "%s", list[i].name); line[fit_chars(line, MB_SCREEN_W - 9 - 3)] = 0;
        if (i == sel) { text(fb, 3, y, ">", UI(3)); text(fb, 9, y, line, UI(3)); } else text(fb, 9, y, line, UI(4));
    }
    if (msg && msg[0]) {
        for (int y = MB_SCREEN_H - 33; y < MB_SCREEN_H - 11; y++) for (int x = 0; x < MB_SCREEN_W; x++) px(fb, x, y, UI(3));
        char l1[64]; int n1 = fit_chars(msg, MB_SCREEN_W - 6);
        snprintf(l1, sizeof l1, "%.*s", n1, msg); text(fb, 3, MB_SCREEN_H - 31, l1, UI(1));
        if (msg[n1]) { snprintf(l1, sizeof l1, "%.*s", fit_chars(msg + n1, MB_SCREEN_W - 6), msg + n1); text(fb, 3, MB_SCREEN_H - 21, l1, UI(1)); }
    }
    text(fb, 3, MB_SCREEN_H - 10, "UP/DOWN  A: PLAY", UI(3));
}
