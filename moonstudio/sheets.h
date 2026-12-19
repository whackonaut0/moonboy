/* Imported artwork, held the way the console holds it.
 *
 * The Moonboy has no free colour. Art is drawn in five GUIDE GREYS - 000000, 404040, 808080, BFBFBF,
 * FFFFFF - plus transparency, and the console colours it at runtime by choosing one of 50 palettes. So a
 * sheet is NOT stored here as a picture; it is stored as shade numbers, 0 (see-through) to 5 (lightest),
 * exactly like the packer stores it.
 *
 * That means importing has to check. A PNG full of colours the console cannot show is refused with the
 * offending colours named, the way GB Studio refuses art that breaks its palette rules - it is far kinder
 * to say so at import than to let someone paint a whole map and discover it on the hardware.
 *
 * You may also draw in the exact five colours of one of the 50 palettes, which is how most people want to
 * work; the importer recognises that and reads them back as shades 1..5.
 *
 * Because art is only shades, the same sheet can be shown in any palette, and that is what the editor
 * does: you pick a palette while you build and see what the console will actually show. */
#ifndef MOONSTUDIO_SHEETS_H
#define MOONSTUDIO_SHEETS_H

#include "moonboy.h"
#include "ui.h"

#define MAXSHEETS 12
#define SPR_SHIFT 12
#define SPR_NONE  (-1)
/* The console's palette count, taken from the console's own header rather than written here. It
   said 45 while the console said 50, and the buffer sized from it was overrun on the first draw -
   caught by the address sanitizer, invisible otherwise. */
#define NPAL      MB_NUM_PALETTES
#define PALCACHE  6

/* How an imported PNG measured up. */
enum { IMP_GREYS, IMP_PALETTE, IMP_DIRTY };

/* How art that is not already in the console's colours gets reduced to five shades. */
enum { RED_NEAREST, RED_SPREAD, RED_FLAT };
/* What counts as nothing, for art that has no transparency of its own. */
enum { BG_ALPHA, BG_CORNER, BG_DARKEST, BG_LIGHTEST };

typedef struct {
    char path[512];
    char name[64];
    unsigned char *shade;            /* w*h, each 0..5. This IS the art. */
    int  w, h;
    int  cell, cols, rows;
    int  pal;                        /* the palette this sheet is previewed in */

    /* How to read art that is not already in five greys or in a palette. Kept on the sheet so
     * changing one re-reads the same file rather than asking for it again. */
    int  reduce;                     /* RED_* */
    int  levels;                     /* -4..+4, shifts the banding lighter or darker */
    int  bg;                         /* BG_* */
    int  lum_lo, lum_hi;             /* the light and dark ends actually found in the art */

    int  verdict;                    /* IMP_* */
    int  matched_pal;                /* when drawn in a palette's own colours, which one */
    long bad_px;                     /* pixels that were not a legal colour */
    unsigned bad_rgb[4]; int nbad;   /* the first few offenders, to name them */

    struct { int pal; SDL_Texture *tex; } cache[PALCACHE];
    int cache_next;
} sheet_t;

extern sheet_t SHEET[MAXSHEETS];
extern int     NSHEET;

void sheets_init(void);              /* loads the console's 50 palettes */
void sheets_clear(void);             /* forgets every imported sheet, for opening another project */
int  sheet_import(const char *path, SDL_Renderer *r);
void sheet_set_cell(int i, int cell);
void sheet_remove(int i);
int  sheet_cells(int i);
void sheet_report(int i, char *out, int n);    /* one line a person can act on */
/* Classify raw RGBA pixels against the guide greys / one palette, filling shades 0..5.
   Returns IMP_*; used by the ART import and by the project cover check. */
int  art_classify_rgba(const unsigned char *px, int w, int h, unsigned char *shade,
                       long *bad_px, unsigned bad_rgb[4], int *nbad, int *matched_pal);

const unsigned char *pal_rgb(int pal, int shade);   /* shade 1..5 */
const char *pal_name(int pal);
const char *pal_author(int pal);

static inline int spr_encode(int sh, int idx) { return (sh << SPR_SHIFT) | idx; }
static inline int spr_sheet(int id) { return id < 0 ? -1 : (id >> SPR_SHIFT); }
static inline int spr_index(int id) { return id < 0 ? -1 : (id & ((1 << SPR_SHIFT) - 1)); }
int  spr_valid(int id);
void spr_draw(SDL_Renderer *r, int id, ui_rect dst, int alpha, int pal);
void spr_name(int id, char *out, int n);

void spr_pick_open(int *target);
int  spr_pick_active(void);
void spr_pick_draw(SDL_Renderer *r, int winw, int winh);

/* The palette chooser: all 50, each shown in its own colours. */
const char *pal_pick_title(void);     /* the line the chooser shows above the list */
void pal_pick_open(int *target);
int  pal_pick_active(void);
void pal_pick_draw(SDL_Renderer *r, int winw, int winh);
int  ui_palette_field(const char *label, int *pal);

int  ui_sprite_field(const char *label, int *id, SDL_Renderer *r);

#endif
