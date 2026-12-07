/* The tileset and the maps: the two things you cannot make a game without.
 *
 * A tileset is one PNG. The tile size you work at (8, 16, 32 or 64) is a lens over it, not a format: the
 * console always stores 8x8 blocks, so painting at 16 lays down four of them at once. Changing the lens
 * never damages what you already painted - it is re-read at the new size.
 *
 * A map is a stack of layers. The ones below the player are drawn first; the two above it are drawn after,
 * which is how you walk under a tree. Every cell is a tile number, 0 meaning empty. */
#ifndef APOLLO_WORLD_H
#define APOLLO_WORLD_H

#include "ui.h"
#include "sheets.h"

#define MAXMAPS   64
#define MAXMAPW   256
#define MAXMAPH   256
#define NLAYER    5

/* What a tile does to whoever stands on it. */
enum { TT_FLOOR, TT_SOLID, TT_WATER, TT_DEEP, TT_HURT, TT_HEAL, TT_SLOW, TT_COVER, TT_LEDGE, TT_DOOR, TT_COUNT };
extern const char *const TT_NAME[TT_COUNT];
extern const char *const TT_HELP[TT_COUNT];
extern ui_col TT_COL[TT_COUNT];

extern const char *const LAYER_NAME[NLAYER];
extern const char *const LAYER_HELP[NLAYER];
#define FIRST_OVER 3                 /* layers 3 and 4 are drawn over the player */

typedef struct {
    unsigned char type;              /* TT_* */
    short value;                     /* damage per second, heal amount, door target... */
} tileflag_t;

typedef struct {
    char name[48];
    int w, h;
    unsigned short *cell[NLAYER];    /* w*h each; 0 = empty, else tile number + 1 */
    unsigned char  *pal[NLAYER];     /* w*h each; which of the 45 palettes that cell is drawn in */
} map_t;

typedef struct {
    /* The tileset is sheet number `tileset` in the imported artwork. -1 until something is dropped in. */
    int        tileset;
    tileflag_t flag[4096];

    /* maps */
    map_t  map[MAXMAPS];
    int    nmaps, cur;

    /* editing */
    int    layer, sel_tile, sel_pal;
    int    tool;                     /* 0 paint 1 fill 2 rect 3 pick 4 erase */
    int    show_grid, show_flags, dim_others, show_triggers, show_screen;
    int    vis[NLAYER];
} world_t;

extern world_t W;

void world_init(void);
void world_free(void);          /* drops every map's layers; world_init calls it for you */
int  world_tile_count(void);
int  world_ts(void);                 /* the tile size of the current tileset */
int  world_has_sheet(void);
void world_draw_tile(SDL_Renderer *r, int tile, ui_rect dst, int alpha, int pal);

map_t *world_map(void);
int  world_add_map(const char *name, int w, int h);
void world_del_map(int i);
void world_resize_map(map_t *m, int w, int h);
unsigned short *world_cell(map_t *m, int layer, int x, int y);
int  world_cell_pal(map_t *m, int layer, int x, int y);
void world_paint(map_t *m, int layer, int x, int y, int tile, int pal);
void world_fill(map_t *m, int layer, int x, int y, int tile, int pal);

int  world_save(const char *path);
int  world_load(const char *path);

#endif
