#include "mu_sdl.h"
#include <string.h>
#include "atlas.inl"

static SDL_Texture *s_atlas;

int mus_init(SDL_Renderer *r)
{
    /* The atlas ships as one byte of coverage per pixel. SDL wants RGBA, so white with that as alpha. */
    Uint32 *px = (Uint32 *)SDL_malloc(ATLAS_WIDTH * ATLAS_HEIGHT * 4);
    if (!px) return 0;
    for (int i = 0; i < ATLAS_WIDTH * ATLAS_HEIGHT; i++)
        px[i] = ((Uint32)atlas_texture[i] << 24) | 0x00FFFFFFu;
    s_atlas = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, ATLAS_WIDTH, ATLAS_HEIGHT);
    if (s_atlas) {
        SDL_UpdateTexture(s_atlas, NULL, px, ATLAS_WIDTH * 4);
        SDL_SetTextureBlendMode(s_atlas, SDL_BLENDMODE_BLEND);
    }
    SDL_free(px);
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
        w += atlas[ATLAS_FONT + chr].w;
    }
    return w;
}

int mus_text_height(mu_Font font) { (void)font; return 18; }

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
                mu_Rect src = atlas[ATLAS_FONT + chr];
                blit(r, src, mu_rect(x, y, src.w, src.h), cmd->text.color);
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
