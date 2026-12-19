/* The project cover: <project folder>/cover.png, shown in the launcher carousel.
 * Moon Studio keeps the author's file as cover.png beside the project, validates it with the
 * same rules as the packer (64 x 96 maximum, guide greys or one palette), and previews it on the
 * ART tab. The exporter's existing moonstudio_export_cover() copies that file into the cart. */
#ifndef MOONSTUDIO_COVER_H
#define MOONSTUDIO_COVER_H

#include <SDL2/SDL.h>
#include <stddef.h>
#include "ui.h"

typedef struct {
    int loaded;                      /* a cover.png is loaded and previewed */
    int w, h;
    unsigned char *shade;            /* w*h shades 0..5, as the packer stores them */
    SDL_Texture *tex;                /* preview texture, original RGBA, optional */
    char msg[256];                   /* clean / warning / error message */
    int warn;                        /* 0 clean, 1 warning (allowed), 2 error (rejected) */
} cover_t;

void cover_init(cover_t *c);
void cover_free(cover_t *c);
void cover_path_for(const char *proj, char *out, size_t n);
/* Import a PNG as the project's cover. Rejects wrong dimensions without touching the old cover;
 * warns on non-console colours but allows them. Returns 1 when the cover was set. */
int  cover_import(cover_t *c, const char *src, const char *proj, SDL_Renderer *r);
/* Show the cover.png already beside a project, if there is one. Returns 1 when loaded. */
int  cover_load_project(cover_t *c, const char *proj, SDL_Renderer *r);
void cover_draw(cover_t *c, ui_rect box);

#endif
