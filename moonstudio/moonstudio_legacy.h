/* Moon Studio - shared state.
 *
 * One project, seven tabs, one struct. Every tab reads and writes the same A, which is how the Map tab can
 * place an actor the Actors tab defined without either knowing about the other.
 */
#ifndef MOONSTUDIO_H
#define MOONSTUDIO_H
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "microui.h"
#include "moonboy.h"

#define APATH        1024            /* every path buffer, so nothing silently truncates */
#define MAX_TILES    64              /* the sheet is at most 64 x 64 tiles of 8x8 */
#define TILE_LIMIT   256             /* what the console's sheet holds */
#define MAP_W        64
#define MAP_H        64
#define MAX_ACTORS   48
#define MAX_ANIMS    8
#define MAX_FRAMES   8
#define MAX_PLACED   128
#define MAX_TRIGGERS 48
#define MAX_ACTIONS  6
#define MAX_UI       32
#define MAX_SFX      32
#define MAX_STEPS    32
#define MAX_PATTERNS 16
#define SCREEN_W     160
#define SCREEN_H     120

/* ---- tile behaviour ---------------------------------------------------------------------------------- */
enum { T_NORMAL, T_BLOCK, T_WATER, T_GRASS, T_HEAL, T_HURT, T_ICE, T_LEDGE, T_COUNT };
extern const char *TYPE_NAME[T_COUNT];
extern const mu_Color TYPE_COL[T_COUNT];
extern const char *TYPE_FIELD[T_COUNT];
extern const int TYPE_DEFAULT[T_COUNT];
typedef struct { unsigned char type; int value; } cellprop_t;

/* ---- the map ----------------------------------------------------------------------------------------- */
/* Four layers, as the brief asks. Ground is opaque and transparent there reads as black. Detail and Canopy
 * are mostly empty, which is what lets four layers fit in a cart. Actors is not a tile layer at all: it is
 * drawn by the engine from the Actors tab, so painting is disabled on it. */
enum { L_GROUND, L_DETAIL, L_ACTORS, L_CANOPY, L_COUNT };
extern const char *LAYER_NAME[L_COUNT];
typedef struct {
    unsigned short tile;             /* 0 is empty; otherwise sheet cell + 1 */
    unsigned char pal;
    unsigned char autoset;           /* 0 none, else which autotile set this cell belongs to, + 1 */
} mapcell_t;

/* Autotiles. A full 47-piece blob set would cost 188 of the console's 256 tiles at 16x16 -- three quarters
 * of the budget for one terrain -- so this is the 16-piece cardinal scheme instead: a cell's variant is
 * decided by which of its four neighbours belong to the same set.
 *
 *   bit 0 = north, 1 = east, 2 = south, 3 = west, set when that neighbour is the same terrain.
 *   variant 0 is alone on all sides, 15 is surrounded. They are laid out as a 4 x 4 block in the sheet,
 *   read left to right then down, so variant = row * 4 + column.  */
#define MAX_AUTO 8
typedef struct {
    int used;
    char name[24];
    int tx, ty;                      /* top-left of the 4 x 4 block, in 8x8 tiles */
} autoset_t;

/* ---- actors ------------------------------------------------------------------------------------------ */
enum { MOVE_STILL, MOVE_PATROL_H, MOVE_PATROL_V, MOVE_RANDOM, MOVE_CHASE, MOVE_FLEE, MOVE_COUNT };
extern const char *MOVE_NAME[MOVE_COUNT];
typedef struct {
    char name[24];
    int frame[MAX_FRAMES];           /* sheet tile index per frame; -1 unused */
    int nframes, speed;              /* ticks a frame */
} anim_t;
typedef struct {
    int used;
    char name[24];
    int w, h;                        /* in 8x8 tiles */
    int pal;
    anim_t anim[MAX_ANIMS];
    int nanims;
    int move, move_range, move_speed;
    int hp, damage, solid;
} actor_t;
typedef struct { int actor, x, y, anim; } placed_t;     /* an instance on the map */

/* ---- triggers ---------------------------------------------------------------------------------------- */
enum { WHEN_PLAYER_TOUCH, WHEN_ENEMY_TOUCH, WHEN_SHOT, WHEN_LOOTED, WHEN_INTERACT, WHEN_ENTER, WHEN_COUNT };
extern const char *WHEN_NAME[WHEN_COUNT];
enum { DO_NOTHING, DO_TEXT, DO_WARP, DO_GIVE, DO_TAKE, DO_SPAWN, DO_SOUND, DO_MUSIC, DO_SETFLAG, DO_HEAL,
       DO_HURT, DO_COUNT };
extern const char *DO_NAME[DO_COUNT];
typedef struct { int kind; int a, b; char text[48]; } action_t;
typedef struct {
    int used;
    char name[24];
    int when;
    int once;
    action_t act[MAX_ACTIONS];
    int nact;
} trigger_t;
typedef struct { int trig, x, y, w, h; } placedtrig_t;

/* ---- UI ---------------------------------------------------------------------------------------------- */
enum { UI_SPRITE, UI_TEXT, UI_BAR, UI_COUNTER, UI_KIND_COUNT };
extern const char *UI_KIND_NAME[UI_KIND_COUNT];
enum { SHOW_ALWAYS, SHOW_HURT, SHOW_MENU, SHOW_DIALOGUE, SHOW_NEVER, SHOW_COUNT };
extern const char *SHOW_NAME[SHOW_COUNT];
typedef struct {
    int used, kind;
    char name[24], text[32];
    int x, y, w, h;                  /* in pixels on the 160x120 screen */
    int tile, pal, show, value;
} uielem_t;

/* ---- sound and music --------------------------------------------------------------------------------- */
enum { FX_NONE, FX_SLIDE, FX_VIBRATO, FX_DROP, FX_FADEIN, FX_FADEOUT, FX_TIE, FX_COUNT };
extern const char *FX_NAME[FX_COUNT];
typedef struct { signed char note; unsigned char vol, fx; } step_t;     /* note -1 = rest */
typedef struct {
    int used;
    char name[24];
    int instrument, speed;
    step_t step[MAX_STEPS];
    int nsteps;
} sfxdef_t;
typedef struct {
    int used;
    char name[24];
    int speed;
    step_t lane[4][MAX_STEPS];
    int instrument[4];
    int nsteps;
} pattern_t;

/* ---- the whole project ------------------------------------------------------------------------------- */
typedef struct {
    /* sheet */
    unsigned char *shade;            /* one shade 0..5 a pixel; 0 is see-through */
    int px_w, px_h, tw, th;
    char sheet_path[APATH];
    int off_palette, total_px, ragged, distinct;
    cellprop_t prop[MAX_TILES * MAX_TILES];

    /* map */
    mapcell_t map[L_COUNT][MAP_H][MAP_W];
    placed_t placed[MAX_PLACED];     int nplaced;
    placedtrig_t ptrig[MAX_PLACED];  int nptrig;

    autoset_t autoset[MAX_AUTO];
    actor_t actor[MAX_ACTORS];
    trigger_t trigger[MAX_TRIGGERS];
    uielem_t ui[MAX_UI];
    sfxdef_t sfx[MAX_SFX];
    pattern_t pat[MAX_PATTERNS];

    char title[24], author[24];
} project_t;

/* ---- editor state ------------------------------------------------------------------------------------ */
enum { TAB_TILESET, TAB_MAP, TAB_ACTORS, TAB_TRIGGERS, TAB_UI, TAB_SOUND, TAB_MUSIC, TAB_COUNT };
extern const char *TAB_NAME[TAB_COUNT];

typedef struct {
    project_t p;
    char proj_path[APATH];
    int tab;
    int scale, zoom, pal;
    int sel_x, sel_y;                /* tileset selection, in brush cells */
    int layer, layer_shown[L_COUNT];
    int brush_tx, brush_ty;          /* which sheet cell the brush paints; -1 is the eraser */
    int map_zoom, map_ox, map_oy, show_grid, paint_pal;
    int cur_actor, cur_anim, cur_trig, cur_ui, cur_sfx, cur_pat, cur_auto;
    int brush_auto;                  /* 0 = plain tile brush, else autotile set + 1 */
    int place_mode;                  /* 0 tiles, 1 actors, 2 triggers */
    int dirty;
    SDL_Texture *tex;                /* the sheet, through the current palette */
    int tex_dirty;
    char msg[APATH + 96];
} app_t;

extern app_t A;
extern const unsigned char GREY[5];

/* ---- shared helpers ---------------------------------------------------------------------------------- */
int  load_png(const char *path);
int  count_distinct(void);
void rebuild_texture(SDL_Renderer *r);
int  save_project(const char *path);
int  load_project(const char *path);
int  export_cart(const char *dir);
void fb_open(const char *what, const char *suffix);
void note(const char *fmt, ...);

/* draw one sheet tile (8x8 cell tx,ty) into a screen rect, through palette pal */
void draw_tile(SDL_Renderer *r, int tx, int ty, int dx, int dy, int z, int pal);
void draw_sheet_block(SDL_Renderer *r, int tx, int ty, int w, int h, int dx, int dy, int z, int pal);

/* the tabs */
void tab_tileset(mu_Context *ctx, int w, int h);
void tab_map(mu_Context *ctx, int w, int h);
/* Moon Studio's own PNG writer, used for the sheet it exports - and for tests that need a picture to
 * read back. Not stb's: that one crashed on Windows and this project does not use it. */
int  png_write_rgba(const char *path, int w, int h, const unsigned char *rgba);

int  mapedit_take_goto(void);   /* a tab the map panel asked to jump to, or -1 */
int  mapedit_take_play(void);   /* the map panel asking for a test run from its marker */
void tab_actors(mu_Context *ctx, int w, int h);
void tab_triggers(mu_Context *ctx, int w, int h);
void tab_ui(mu_Context *ctx, int w, int h);
void tab_sound(mu_Context *ctx, int w, int h);
void tab_music(mu_Context *ctx, int w, int h);

/* each tab draws its own canvas with SDL under the microui panels */
void canvas_tileset(SDL_Renderer *r, int w, int h);
void canvas_map(SDL_Renderer *r, int w, int h);
void canvas_actors(SDL_Renderer *r, int w, int h);
void canvas_ui(SDL_Renderer *r, int w, int h);
void click_canvas(int mx, int my, int w, int h, int down);
void moonstudio_map_changed(void);
void autotile_fix(int layer, int x, int y);
int  autotile_variant(int layer, int x, int y);
void moonstudio_audio_init(void);
void moonstudio_audio_shutdown(void);

#define MINT        mu_color(199, 249, 195, 255)
#define MINT_DIM    mu_color(126, 173, 124, 255)
#define MINT_PALE   mu_color(231, 255, 229, 255)
#define INK         mu_color(12, 16, 14, 255)

#define TOPBAR_H 72
#define SIDE_W   318
SDL_Rect canvas_area(int win_w, int win_h);
#endif
