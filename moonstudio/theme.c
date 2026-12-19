#include "theme.h"
#include "sheets.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

extern const unsigned char moonstudio_icon_shade[][256];
extern const int moonstudio_icon_count;

static int s_pal = THEME_OWN;
static SDL_Texture *s_icons;
static SDL_Renderer *s_ren;
static char s_label[80];

/* Moon Studio's own colours, kept so there is always something known-good to come back to. */
static const ui_col OWN[10] = {
    {  14,  18,  22, 255 },   /* bg      */
    {  24,  31,  36, 255 },   /* panel   */
    {  11,  15,  18, 255 },   /* sunk    */
    {  46,  60,  66, 255 },   /* edge    */
    { 126, 232, 186, 255 },   /* accent  */
    {  58, 124, 102, 255 },   /* dim     */
    { 206, 240, 226, 255 },   /* text    */
    {  10,  14,  16, 255 },   /* ink     */
    { 236, 118, 110, 255 },   /* warn    */
    { 240, 206, 118, 255 },   /* gold    */
};

static ui_col shade(int pal, int n)
{
    const unsigned char *c = pal_rgb(pal, n);
    ui_col q = { c[0], c[1], c[2], 255 };
    return q;
}

/* No palette is guaranteed a red, so "danger" is whichever of its five leans reddest. */
static ui_col warn_of(int pal)
{
    int best = 4, score = -10000;
    for (int n = 1; n <= 5; n++) {
        const unsigned char *c = pal_rgb(pal, n);
        int s = c[0] - (c[1] + c[2]) / 2;
        if (s > score) { score = s; best = n; }
    }
    return shade(pal, best);
}

/* The icons are shades, so they are rebuilt whenever the palette changes - one texture, nine across. */
static void rebuild_icons(void)
{
    if (!s_ren) return;
    if (s_icons) { SDL_DestroyTexture(s_icons); s_icons = NULL; }
    int n = moonstudio_icon_count;
    if (n <= 0) return;
    int W = 16 * n, H = 16;
    Uint32 *px = malloc((size_t)W * H * 4);
    if (!px) return;
    for (int i = 0; i < n; i++)
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++) {
                int sh = moonstudio_icon_shade[i][y * 16 + x];
                Uint32 v = 0;
                if (sh) {
                    ui_col c;
                    if (s_pal == THEME_OWN) {
                        /* in Moon Studio's own skin the five shades run from ink to text */
                        static const int map[6] = { 0, 7, 3, 5, 4, 6 };
                        c = OWN[map[sh]];
                    } else c = shade(s_pal, sh);
                    v = 0xFF000000u | ((Uint32)c.b << 16) | ((Uint32)c.g << 8) | c.r;
                }
                px[(size_t)y * W + i * 16 + x] = v;
            }
    s_icons = SDL_CreateTexture(s_ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, W, H);
    if (s_icons) {
        SDL_UpdateTexture(s_icons, NULL, px, W * 4);
        SDL_SetTextureBlendMode(s_icons, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(s_icons, SDL_ScaleModeNearest);   /* pixel art stays pixel art */
    }
    free(px);
}

void theme_set(int pal, SDL_Renderer *r)
{
    if (r) s_ren = r;
    if (pal < THEME_OWN || pal >= NPAL) pal = THEME_OWN;
    s_pal = pal;

    if (pal == THEME_OWN) {
        UI_BG = OWN[0]; UI_PANEL = OWN[1]; UI_SUNK = OWN[2]; UI_EDGE = OWN[3];
        UI_MINT = OWN[4]; UI_MINT_DIM = OWN[5]; UI_PALE = OWN[6]; UI_INK = OWN[7];
        UI_WARN = OWN[8]; UI_GOLD = OWN[9];
        snprintf(s_label, sizeof s_label, "Moon Studio mint");
    } else {
        UI_BG       = shade(pal, 1);
        UI_PANEL    = shade(pal, 2);
        UI_SUNK     = shade(pal, 1);
        UI_EDGE     = shade(pal, 3);
        UI_MINT_DIM = shade(pal, 3);
        UI_MINT     = shade(pal, 4);
        UI_PALE     = shade(pal, 5);
        UI_INK      = shade(pal, 1);
        UI_GOLD     = shade(pal, 4);
        UI_WARN     = warn_of(pal);
        snprintf(s_label, sizeof s_label, "%d  %s", pal, pal_name(pal));
    }
    rebuild_icons();
}

int theme_get(void) { return s_pal; }
const char *theme_label(void) { return s_label; }
int theme_icons_ready(void) { return s_icons != NULL; }

void theme_icon(int which, ui_rect dst, int alpha)
{
    if (!s_icons || which < 0 || which >= moonstudio_icon_count) return;
    SDL_SetTextureAlphaMod(s_icons, (Uint8)alpha);
    ui_tex(s_icons, ui_r(which * 16, 0, 16, 16), dst);
    SDL_SetTextureAlphaMod(s_icons, 255);
}
