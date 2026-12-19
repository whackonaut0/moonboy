/* Moon Studio's own face: the mark in the corner, the window icon, and the splash.
 *
 * The icon is full colour on purpose. The 50-palette rule governs the art that goes INTO a game; the
 * editor's own chrome is not shipped to the console and is not bound by it. */
#ifndef MOONSTUDIO_BRAND_H
#define MOONSTUDIO_BRAND_H

#include "ui.h"

int  brand_init(SDL_Renderer *r, SDL_Window *w);   /* decodes the baked-in icon, sets the window icon */
void brand_corner(SDL_Renderer *r, int winw);      /* the mark, top left, every frame */
int  brand_corner_w(void);                         /* how much room it takes, for the tab bar */
int  brand_splash(SDL_Renderer *r, int winw, int winh);  /* 1 while it is still showing */
void brand_splash_skip(void);
void brand_shutdown(void);

#endif
