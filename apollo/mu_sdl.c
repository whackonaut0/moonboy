#include "mu_sdl.h"
#include <string.h>
#include "atlas.inl"
#include "mb_internal.h"

/* The editor writes in the console's own font. Moonboy Round is the rounded one the hardware ships with, so
 * the editor reads in the same hand as the thing it makes, and at 2x it is chunky and pixel-art rather than
 * tool-grey. The icons stay from microui's atlas; only the letters are replaced. */
#define UI_FONT  3            /* Moonboy Round */
#define UI_ZOOM  2
#define FONT_X0  2            /* where the replacement glyphs are laid out in the atlas */
#define FONT_Y0  86

static mu_Rect s_glyph[128];
static int s_line;

static SDL_Texture *s_atlas;

int mus_init(SDL_Renderer *r)
{
    /* The atlas ships as one byte of coverage per pixel. SDL wants RGBA, so white with that as alpha. */
    static unsigned char page[ATLAS_WIDTH * 4 * ATLAS_HEIGHT * 2];      /* roomier than microui's own */
    const int AW = ATLAS_WIDTH * 4, AH = ATLAS_HEIGHT * 2;
    memset(page, 0, sizeof page);
    for (int y = 0; y < ATLAS_HEIGHT; y++)
        for (int x = 0; x < ATLAS_WIDTH; x++)
            page[y * AW + x] = atlas_texture[y * ATLAS_WIDTH + x];

    /* lay the console font's 95 printable glyphs into the free part of the page */
    const mb_font_t *f = &mb_fonts[UI_FONT];
    s_line = f->rows * UI_ZOOM + 5;
    int px = FONT_X0, py = FONT_Y0;
    for (int ch = 32; ch < 127; ch++) {
        int gi = ch - 32;
        int gw = f->w[gi] * UI_ZOOM, gh = f->rows * UI_ZOOM;
        if (px + gw + 2 >= AW) { px = FONT_X0; py += gh + 2; }
        if (py + gh >= AH) break;
        const uint16_t *rows = f->bits + (size_t)gi * f->rows;
        for (int ry = 0; ry < f->rows; ry++)
            for (int rx = 0; rx < f->w[gi]; rx++)
                if (rows[ry] & (0x8000u >> rx))
                    for (int zy = 0; zy < UI_ZOOM; zy++)
                        for (int zx = 0; zx < UI_ZOOM; zx++)
                            page[(py + ry * UI_ZOOM + zy) * AW + px + rx * UI_ZOOM + zx] = 255;
        s_glyph[ch] = mu_rect(px, py, gw + UI_ZOOM, gh);     /* one zoomed pixel of gap built in */
        px += gw + UI_ZOOM + 2;
    }
    s_glyph[' '] = mu_rect(0, 0, 3 * UI_ZOOM, f->rows * UI_ZOOM);

    Uint32 *rgba = (Uint32 *)SDL_malloc((size_t)AW * AH * 4);
    if (!rgba) return 0;
    for (int i = 0; i < AW * AH; i++) rgba[i] = ((Uint32)page[i] << 24) | 0x00FFFFFFu;
    s_atlas = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, AW, AH);
    if (s_atlas) {
        SDL_UpdateTexture(s_atlas, NULL, rgba, AW * 4);
        SDL_SetTextureBlendMode(s_atlas, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(s_atlas, SDL_ScaleModeNearest);
    }
    SDL_free(rgba);
    return s_atlas != NULL;
}

void mus_shutdown(void) { if (s_atlas) { SDL_DestroyTexture(s_atlas); s_atlas = NULL; } }

int mus_text_width(mu_Font font, const char *text, int len)
{
    (void)font;
    if (len < 0) len = (int)strlen(text);
    int w = 0;
    for (const char *p = text; *p && len--; p++) {
        if ((*p & 0xc0) == 0x80) continue;                  /* skip UTF-8 continuation bytes */
        int chr = (unsigned char)*p < 127 ? (unsigned char)*p : '?';
        if (chr < 32) chr = ' ';
        w += s_glyph[chr].w;
    }
    return w;
}

int mus_text_height(mu_Font font) { (void)font; return s_line; }

static void blit(SDL_Renderer *r, mu_Rect src, mu_Rect dst, mu_Color c)
{
    SDL_SetTextureColorMod(s_atlas, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(s_atlas, c.a);
    SDL_Rect s = { src.x, src.y, src.w, src.h }, d = { dst.x, dst.y, dst.w, dst.h };
    SDL_RenderCopy(r, s_atlas, &s, &d);
}

void mus_render(SDL_Renderer *r, mu_Context *ctx)
{
    mu_Command *cmd = NULL;
    SDL_RenderSetClipRect(r, NULL);
    while (mu_next_command(ctx, &cmd)) {
        switch (cmd->type) {
        case MU_COMMAND_TEXT: {
            int x = cmd->text.pos.x, y = cmd->text.pos.y;
            for (const char *p = cmd->text.str; *p; p++) {
                if ((*p & 0xc0) == 0x80) continue;
                int chr = (unsigned char)*p < 127 ? (unsigned char)*p : '?';
                if (chr < 32) chr = ' ';
                mu_Rect src = s_glyph[chr];
                if (src.w > 0 && chr != ' ')
                    blit(r, src, mu_rect(x, y + 2, src.w, src.h), cmd->text.color);
                x += src.w;
            }
            break;
        }
        case MU_COMMAND_RECT: {
            mu_Color c = cmd->rect.color;
            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
            SDL_Rect d = { cmd->rect.rect.x, cmd->rect.rect.y, cmd->rect.rect.w, cmd->rect.rect.h };
            SDL_RenderFillRect(r, &d);
            break;
        }
        case MU_COMMAND_ICON: {
            mu_Rect src = atlas[cmd->icon.id];
            int x = cmd->icon.rect.x + (cmd->icon.rect.w - src.w) / 2;
            int y = cmd->icon.rect.y + (cmd->icon.rect.h - src.h) / 2;
            blit(r, src, mu_rect(x, y, src.w, src.h), cmd->icon.color);
            break;
        }
        case MU_COMMAND_CLIP: {
            SDL_Rect d = { cmd->clip.rect.x, cmd->clip.rect.y, cmd->clip.rect.w, cmd->clip.rect.h };
            SDL_RenderSetClipRect(r, &d);
            break;
        }
        }
    }
    SDL_RenderSetClipRect(r, NULL);
}

static const char BTN_MAP[256] = {
    [SDL_BUTTON_LEFT & 0xff] = MU_MOUSE_LEFT,
    [SDL_BUTTON_RIGHT & 0xff] = MU_MOUSE_RIGHT,
    [SDL_BUTTON_MIDDLE & 0xff] = MU_MOUSE_MIDDLE,
};

void mus_handle_event(mu_Context *ctx, SDL_Event *e)
{
    switch (e->type) {
    case SDL_MOUSEMOTION: mu_input_mousemove(ctx, e->motion.x, e->motion.y); break;
    case SDL_MOUSEWHEEL:  mu_input_scroll(ctx, 0, e->wheel.y * -30); break;
    case SDL_TEXTINPUT:   mu_input_text(ctx, e->text.text); break;
    case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: {
        int b = BTN_MAP[e->button.button & 0xff];
        if (!b) break;
        if (e->type == SDL_MOUSEBUTTONDOWN) mu_input_mousedown(ctx, e->button.x, e->button.y, b);
        else                                mu_input_mouseup(ctx, e->button.x, e->button.y, b);
        break;
    }
    case SDL_KEYDOWN: case SDL_KEYUP: {
        int k = 0;
        switch (e->key.keysym.sym) {
        case SDLK_LSHIFT: case SDLK_RSHIFT: k = MU_KEY_SHIFT; break;
        case SDLK_LCTRL:  case SDLK_RCTRL:  k = MU_KEY_CTRL; break;
        case SDLK_LALT:   case SDLK_RALT:   k = MU_KEY_ALT; break;
        case SDLK_RETURN: k = MU_KEY_RETURN; break;
        case SDLK_BACKSPACE: k = MU_KEY_BACKSPACE; break;
        }
        if (!k) break;
        if (e->type == SDL_KEYDOWN) mu_input_keydown(ctx, k); else mu_input_keyup(ctx, k);
        break;
    }
    }
}
