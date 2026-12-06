/* Imported artwork.
 *
 * Every picture you bring in - tiles, zombies, guns, cans of beans - lands here as a sheet: one PNG cut
 * into cells of 8, 16, 32 or 64 pixels. Anything in the editor that needs a picture refers to a sprite id,
 * which is just "sheet number, cell number" packed together.
 *
 * Importing is meant to be the easiest thing in the program: drag the PNG from your folder onto the Apollo
 * window and drop it. No dialog, no path to type. */
#ifndef APOLLO_SHEETS_H
#define APOLLO_SHEETS_H

#include "ui.h"

#define MAXSHEETS 12
#define SPR_SHIFT 12                 /* 4096 cells per sheet */
#define SPR_NONE  (-1)

typedef struct {
    char path[512];
    char name[64];
    unsigned char *px;
    int  w, h;
    SDL_Texture *tex;
    int  cell;                       /* 8, 16, 32 or 64 */
    int  cols, rows;
} sheet_t;

extern sheet_t SHEET[MAXSHEETS];
extern int     NSHEET;

int  sheet_import(const char *path, SDL_Renderer *r);   /* sheet index, or -1 */
void sheet_set_cell(int i, int cell);
void sheet_remove(int i);
int  sheet_cells(int i);

static inline int  spr_encode(int sh, int idx) { return (sh << SPR_SHIFT) | idx; }
static inline int  spr_sheet(int id)  { return id < 0 ? -1 : (id >> SPR_SHIFT); }
static inline int  spr_index(int id)  { return id < 0 ? -1 : (id & ((1 << SPR_SHIFT) - 1)); }
int  spr_valid(int id);
void spr_draw(SDL_Renderer *r, int id, ui_rect dst, int alpha);
void spr_name(int id, char *out, int n);

/* The picker: a grid of every imported sprite, opened by clicking a sprite field. */
void spr_pick_open(int *target);
int  spr_pick_active(void);
void spr_pick_draw(SDL_Renderer *r, int winw, int winh);

/* A sprite field: a thumbnail you click to choose a picture. Used by the schema forms. */
int  ui_sprite_field(const char *label, int *id, SDL_Renderer *r);

#endif
