/* The editor wears the console's colours.
 *
 * The Moonboy has 50 palettes of five shades and nothing else. The editor used to ignore that and use its
 * own mint, which was a small lie: the one tool for making Moonboy games did not live under Moonboy rules.
 * Now the whole interface is drawn from a chosen palette, the way a cart is, and cycling the palette
 * recolours the editor live - so you can see what a palette actually feels like to sit inside before you
 * build a game out of it.
 *
 * Five shades have to carry seven jobs, and they do it the way the console's own home screen does:
 *   shade 1  the page behind everything, and the inside of anything sunken
 *   shade 2  panels, which is what makes them read against the page
 *   shade 3  edges and quiet text
 *   shade 4  the accent: selections, the live frame, anything you are meant to look at
 *   shade 5  text
 * Some palettes are poor to sit in. That is true information about that palette, not a bug. */
#ifndef MOONSTUDIO_THEME_H
#define MOONSTUDIO_THEME_H

#include "ui.h"

#define THEME_OWN (-1)                 /* Moon Studio's own mint, outside the console's palettes */

void theme_set(int palette, SDL_Renderer *r);
int  theme_get(void);
const char *theme_label(void);

/* The icons, drawn through the same palette because they are stored as shades, like all console art. */
enum { IC_WORLD, IC_RULES, IC_ACTORS, IC_THINGS, IC_LOGIC, IC_PLAY, IC_SOUND, IC_TRIGGERS, IC_ACTIONS, IC_N };
void theme_icon(int which, ui_rect dst, int alpha);
int  theme_icons_ready(void);

#endif
