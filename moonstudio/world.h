/* The tileset and the maps: the two things you cannot make a game without.
 *
 * A tileset is one PNG. The tile size you work at (8, 16, 32 or 64) is a lens over it, not a format: the
 * console always stores 8x8 blocks, so painting at 16 lays down four of them at once. Changing the lens
 * never damages what you already painted - it is re-read at the new size.
 *
 * A map is a stack of layers. The ones below the player are drawn first; the two above it are drawn after,
 * which is how you walk under a tree. Every cell is a tile number, 0 meaning empty. */
#ifndef MOONSTUDIO_WORLD_H
#define MOONSTUDIO_WORLD_H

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

/* Something standing in the world: an enemy, an NPC or a mount.
 *
 * The record in ACTORS says what it IS - its sprites, its health, what it drops. This says where this
 * particular one is and how this one behaves, so the same zombie record can be a sleeper in a doorway
 * and a patroller on a rooftop without being two records. Until this existed you could describe an
 * enemy in complete detail and have nowhere to put it. */
enum { ACT_ENEMY, ACT_NPC, ACT_MOUNT, ACT_KINDS };
extern const char *const ACT_KIND_NAME[ACT_KINDS];

enum { AB_STAND, AB_PATROL_H, AB_PATROL_V, AB_WANDER, AB_CHASE, AB_ASLEEP, AB_COUNT };
extern const char *const AB_NAME[AB_COUNT];
extern const char *const AB_HELP[AB_COUNT];
extern const char *const FACE_NAME[4];

#define MAXACT 128               /* placed on any one map */

typedef struct {
    unsigned char kind;          /* ACT_* */
    short id;                    /* which record of that kind */
    short x, y;                  /* which cell it stands on */
    unsigned char facing;        /* 0 down, 1 left, 2 right, 3 up */
    unsigned char behave;        /* AB_* */
    short range;                 /* cells it patrols or wanders over */
    short pal;                   /* -1 to use the record's own palette */
    char  tag[24];               /* a name, so a trigger can mean THIS one */
} actor_t;

typedef struct {
    char name[48];
    int w, h;
    unsigned short *cell[NLAYER];    /* w*h each; 0 = empty, else tile number + 1 */
    unsigned char  *pal[NLAYER];     /* w*h each; which of the 50 palettes that cell is drawn in */
    actor_t act[MAXACT];
    int     nact;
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
    /* placing actors: the mode, what you are about to drop, and which one is selected */
    int    actmode, act_kind, act_pick, act_sel, act_drag;
    /* drawing triggers straight onto the map: the mode, which one is picked, and the rubber band */
    int    trigmode, trig_sel, trig_move, trig_draw, trig_x0, trig_y0, trig_x1, trig_y1;
    /* where a test run should drop you in, so a scene can be tried without playing up to it */
    int    test_set, test_map, test_x, test_y;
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

/* Placed actors. The world does not know what an enemy is; it only keeps where they stand, so the
 * records and the map stay separate things that refer to each other by number. */
int  world_act_add(map_t *m, int kind, int id, int x, int y);   /* index, or -1 if the map is full */
void world_act_del(map_t *m, int i);
int  world_act_at(map_t *m, int x, int y);                      /* index, or -1 */
void world_act_drop_kind(int kind, int id);                     /* a record was deleted: drop its copies */
char *actors_save_str(const map_t *m);          /* malloc'd; the project file and undo share it */
void  actors_load_str(map_t *m, const char *s);
void world_fill(map_t *m, int layer, int x, int y, int tile, int pal);

int  world_save(const char *path);
int  world_load(const char *path);

#endif
