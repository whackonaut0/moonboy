/* microui drawn through SDL2's renderer. Small on purpose: the editor's own look is in main.c. */
#ifndef MOONSTUDIO_MU_SDL_H
#define MOONSTUDIO_MU_SDL_H
#include <SDL.h>
#include "microui.h"

int  mus_init(SDL_Renderer *r);                 /* builds the font/icon atlas texture */
void mus_shutdown(void);
int  mus_text_width(mu_Font font, const char *text, int len);
int  mus_text_height(mu_Font font);
void mus_handle_event(mu_Context *ctx, SDL_Event *e);
void mus_render(SDL_Renderer *r, mu_Context *ctx);   /* walks the command list */
#endif
