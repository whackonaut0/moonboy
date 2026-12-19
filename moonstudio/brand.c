#include "brand.h"
#include <string.h>
#include <stdlib.h>

extern const unsigned char moonstudio_icon_png[];
extern const size_t moonstudio_icon_png_len;

unsigned char *stbi_load_from_memory(const unsigned char *, int, int *, int *, int *, int);
void           stbi_image_free(void *);

#define CORNER 34
#define BYLINE "made by gremlincode"

static SDL_Texture *s_tex;
static int s_w, s_h;
static Uint32 s_start;
static int s_done;

/* How long the splash lasts, in milliseconds. */
#define FADE_IN  500
#define HOLD    1100
#define FADE_OUT 500
#define TOTAL   (FADE_IN + HOLD + FADE_OUT)

int brand_init(SDL_Renderer *r, SDL_Window *win)
{
    int w, h, comp;
    unsigned char *px = stbi_load_from_memory(moonstudio_icon_png, (int)moonstudio_icon_png_len, &w, &h, &comp, 4);
    if (!px) return 0;
    s_w = w; s_h = h;

    s_tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w, h);
    if (s_tex) {
        SDL_UpdateTexture(s_tex, NULL, px, w * 4);
        SDL_SetTextureBlendMode(s_tex, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(s_tex, SDL_ScaleModeLinear);   /* it is artwork, not pixel art */
    }

    /* the same picture becomes the window's icon, for the taskbar and the title bar */
    if (win) {
        SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormatFrom(px, w, h, 32, w * 4, SDL_PIXELFORMAT_ABGR8888);
        if (surf) { SDL_SetWindowIcon(win, surf); SDL_FreeSurface(surf); }
    }
    stbi_image_free(px);
    s_start = SDL_GetTicks();
    return s_tex != NULL;
}

void brand_shutdown(void) { if (s_tex) SDL_DestroyTexture(s_tex); s_tex = NULL; }

int brand_corner_w(void) { return s_tex ? CORNER + 12 : 0; }

void brand_corner(SDL_Renderer *r, int winw)
{
    (void)r; (void)winw;
    if (!s_tex) return;
    ui_rect d = ui_r(6, 2, CORNER, CORNER);
    SDL_SetTextureAlphaMod(s_tex, 255);
    ui_tex(s_tex, ui_r(0, 0, s_w, s_h), d);
    if (ui_hover(d)) ui_tip_at(d.x, d.y + CORNER + 16, "Moon Studio  -  made by gremlincode");
}

void brand_splash_skip(void) { s_done = 1; }

int brand_splash(SDL_Renderer *r, int winw, int winh)
{
    (void)r;
    if (s_done || !s_tex) return 0;
    Uint32 t = SDL_GetTicks() - s_start;
    if (t >= TOTAL) { s_done = 1; return 0; }

    int a = 255;
    if (t < FADE_IN) a = (int)(255 * t / FADE_IN);
    else if (t > FADE_IN + HOLD) a = (int)(255 - 255 * (t - FADE_IN - HOLD) / FADE_OUT);
    if (a < 0) a = 0;
    if (a > 255) a = 255;

    /* over everything, on the editor's own background */
    ui_fill(ui_r(0, 0, winw, winh), (ui_col){ UI_BG.r, UI_BG.g, UI_BG.b, (Uint8)a });

    int side = winh / 2;
    if (side > 260) side = 260;
    if (side > winw / 2) side = winw / 2;
    int lift = 22;                                   /* room for the byline underneath */
    ui_rect d = ui_r((winw - side) / 2, (winh - side) / 2 - lift, side, side);
    SDL_SetTextureAlphaMod(s_tex, (Uint8)a);
    ui_tex(s_tex, ui_r(0, 0, s_w, s_h), d);
    SDL_SetTextureAlphaMod(s_tex, 255);

    ui_col ink = { UI_PALE.r, UI_PALE.g, UI_PALE.b, (Uint8)a };
    ui_col dim = { UI_MINT.r, UI_MINT.g, UI_MINT.b, (Uint8)(a * 3 / 4) };
    const char *name = "MOON STUDIO";
    ui_draw_text((winw - ui_text_w(name)) / 2, d.y + side + 10, name, ink);
    ui_draw_text((winw - ui_text_w(BYLINE)) / 2, d.y + side + 10 + ui_line_h() + 4, BYLINE, dim);
    return 1;
}
