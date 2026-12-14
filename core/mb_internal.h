#ifndef MB_INTERNAL_H
#define MB_INTERNAL_H

#include <stdbool.h>
#include "moonboy.h"
#include "mb_soundbank.h"
#include "lua.h"

typedef struct { char name[32]; const uint8_t *data; uint32_t len; } mb_file_t;

typedef struct {         /* one sfx being played on a lane (also used for the 4 music voices) */
    int16_t  id;         /* sfx number, -1 = none */
    uint8_t  step;
    uint16_t tick;       /* ticks into the current step */
    uint32_t age;        /* ticks since the voice started (vibrato phase) */
    int32_t  prev_q8;    /* frequency of the previous step, for slide; 0 = none */
    uint32_t note_id;    /* changes whenever a new step starts: tells a sampled instrument when to play a new note */
} mb_voice_t;

/* A sampled-instrument voice (see mb_soundbank.h). One voice of the mix. */
typedef struct {
    const mb_sample_t *smp;   /* NULL = free */
    const mb_inst_t   *inst;
    uint32_t pos, inc;        /* position in the sample and step per output sample, Q16 frames */
    uint32_t env, env_rate, sus;   /* envelope level Q16 (0..65535), change per tick, sustain level */
    int32_t  cur, target;     /* output amplitude Q8 (0..15<<8), ramped over about 3 ms to avoid clicks */
    int32_t  amp_q8;          /* requested volume Q8 before the envelope */
    int32_t  hold;            /* inote(): game frames until the note is released, -1 = not counting */
    uint32_t serial;          /* start order, for stealing the oldest voice */
    uint8_t  stage;
    int8_t   owner;           /* 0..3 = follows that sequencer lane, -1 = inote() or ringing out */
} mb_svoice_t;

typedef struct {         /* what a sequencer lane last asked its sampled voice to play */
    uint8_t  src;        /* 0 none, 1 sfx, 2 music */
    int16_t  inst;       /* instrument, -1 = none */
    uint32_t key;        /* note_id of the step it started on */
    int8_t   sv;         /* index of the lane's voice in sv[], -1 = none */
} mb_lane_t;

struct mb {
    mb_host_t host;
    mb_sys_host_t sys; bool is_system;
    uint8_t live[MB_PAL_COLORS][3];           /* the live palette's colours, set by the system cart (MB_LIVE_PALETTE) */
    bool live_dirty;                          /* set when they change, cleared by mb_live_changed() */
    lua_State *L;
    size_t mem_used, mem_peak, mem_limit;
    int    lua_stripped;    /* the cart was too big to keep its line numbers, so errors say less */
    long instr_left;

    const uint8_t *cart; size_t cart_len; uint32_t cart_id, save_id;
    mb_file_t files[MB_CART_MAX_FILES]; int nfiles;
    void *bank_handle;              /* the cart's own soundfont, if it brought one (mb_bankblob.c) */
    uint32_t included;            /* bitmask of files already include()d */

    /* The framebuffers are sized for the screen this cart asked for, so a 160 x 120 cart really does
     * cost a quarter of the memory of a 320 x 240 one rather than merely drawing smaller. */
    int sw, sh;                                   /* the active screen, in pixels */
    uint8_t *fb;                                  /* sw*sh colour ids; the left eye when 3D is on */
    uint8_t *fbr;                                 /* right eye, only allocated while the 3D mode is on */
    /* Pointers, not arrays, since the sheet grew to 256 KB and the map to 192 KB: on the device the
     * sheet and the framebuffer want fast internal memory because every pixel drawn reads them,
     * while the map is read about a thousand times a frame and is happy in PSRAM. mb_alloc_fast and
     * mb_alloc_bulk are what decides, and a host that does not care leaves both as calloc. */
    uint8_t  *sheet;                              /* MB_SHEET_W * MB_SHEET_H; 0 = transparent, 1..5 = shade */
    uint8_t  *flags;                              /* MB_NUM_SPRITES */
    uint16_t *map;                                /* MB_MAP_CELLS tile numbers, 0 = empty */
    uint8_t  *mappal;                             /* MB_MAP_CELLS; palette of each map cell */
    int cam_x, cam_y;
    int clip_x0, clip_y0, clip_x1, clip_y1;   /* [x0,x1) [y0,y1) in screen space */
    int cur_pal;                              /* palette every drawing call uses (palette()) */
    int pen;                                  /* default shade 1..5 (color()) */
    int cur_font;                             /* font every text call uses (font()) */
    int depth;                                /* depth(): reset to 0 at the start of every _update and _draw */
    bool stereo;                              /* the 3D setting, set by the host */
    bool depth_used;                          /* the cart has called depth() */

    uint32_t btn, btn_prev, btn_pressed;
    bool t_in_down; int t_in_x, t_in_y;          /* touch as set by the host for the next frame */
    bool t_down, t_pressed, t_released; int t_x, t_y;   /* touch as seen by the cart this frame */
    uint8_t led[MB_NUM_LEDS][3];
    bool led_dirty;
    uint32_t rng;
    uint32_t frame;
    int fps;
    int state;
    char err[320];

    /* sound banks (pointers into the cart image) and the sequencer */
    const uint8_t *sfx_bank; int n_sfx;
    const uint8_t *pat_bank; int n_pat;
    int ctl_left;                         /* samples until the next sequencer tick */
    mb_voice_t sfxv[MB_AUDIO_CHANNELS];
    mb_voice_t musv[MB_AUDIO_CHANNELS];
    uint32_t vserial;                     /* source of note_id and voice serial numbers */
    mb_svoice_t sv[MB_SVOICES];
    mb_lane_t lane[MB_AUDIO_CHANNELS];
    int mus_pat, mus_start;               /* current pattern, -1 = no music; pattern music() started at */
    uint32_t mus_ticks_left;              /* ticks until the current pattern ends */
    uint8_t mus_mask;                     /* lanes music may use */
    int mus_fade_dir; uint32_t mus_fade_pos, mus_fade_len;   /* +1 fade in, -1 fade out, 0 none */
};

/* gfx */
/* In the drawing functions below, c and the result of mb_pget are colour ids (palette * 4 + shade - 1), not shades. */
void mb_gfx_reset(mb_t *mb);
void mb_cls(mb_t *mb, int c);
void mb_pset(mb_t *mb, int x, int y, int c);
int  mb_pget(const mb_t *mb, int x, int y);
void mb_line(mb_t *mb, int x0, int y0, int x1, int y1, int c);
void mb_rect(mb_t *mb, int x0, int y0, int x1, int y1, int c);
void mb_rectfill(mb_t *mb, int x0, int y0, int x1, int y1, int c);
void mb_circ(mb_t *mb, int cx, int cy, int r, int c);
void mb_circfill(mb_t *mb, int cx, int cy, int r, int c);
void mb_spr(mb_t *mb, int n, int x, int y, int w, int h, bool fx, bool fy, int pal);
void mb_spr_row(mb_t *mb, int n, int x, int y, int w, int h, int row, bool fx, bool fy, int pal);
void mb_live_set(mb_t *mb, int shade, int r, int g, int b);
void mb_map(mb_t *mb, int cx, int cy, int sx, int sy, int cw, int ch);   /* each cell uses its own palette */
int  mb_text(mb_t *mb, const char *s, int x, int y, int c);
int  mb_text_width(const mb_t *mb, const char *s);
int  mb_text_height(const mb_t *mb);
void mb_draw_error_screen(mb_t *mb);

/* font */
/* One console font. bits is 95 * rows uint16 values, bit 15 = leftmost pixel of a glyph. */
typedef struct {
    const char *name;
    uint8_t rows;                         /* glyph rows */
    uint8_t line;                         /* line height: how far a newline moves down */
    const uint8_t *w;                     /* 95 glyph widths, ASCII 32..126 (the 1 px gap is added by the drawing code) */
    const uint16_t *bits;
} mb_font_t;
extern const mb_font_t mb_fonts[MB_NUM_FONTS];
const mb_font_t *mb_font_of(const mb_t *mb);   /* the font text is drawn in right now */
int mb_font_width(int ch);                     /* font 0, for the console's own screens */
const uint16_t *mb_font_rows(int ch);
int mb_font_rowcount(void);
int mb_font_lineheight(void);

/* audio */
void mb_audio_reset(mb_t *mb);
void mb_audio_silence(mb_t *mb, int ch);   /* ch<0 = all */
void mb_audio_frame_tick(mb_t *mb);
int  mb_audio_inote(mb_t *mb, int inst, int midi, int frames, int vol);   /* 0 = played, -1 = no such instrument or key; caller holds the audio lock */
void mb_audio_attach_banks(mb_t *mb);                         /* find sfx.bin / music.bin in the loaded cart */
void mb_sfx_play(mb_t *mb, int n, int ch, int start_step);    /* ch -1 = pick a lane; caller holds the audio lock */
void mb_sfx_stop(mb_t *mb, int ch);                           /* ch -1 = all */
void mb_music_play(mb_t *mb, int pattern, int fade_ms, int mask);
void mb_music_stop(mb_t *mb, int fade_ms);

/* cart */
int  mb_cart_parse(mb_t *mb, char *err, size_t errsz);
const mb_file_t *mb_cart_find(const mb_t *mb, const char *name);

/* lua */
int  mb_lua_start(mb_t *mb, char *err, size_t errsz);
void mb_lua_stop(mb_t *mb);
int  mb_lua_call(mb_t *mb, const char *fn);         /* returns 0 ok, 1 = fn missing, -1 = error (mb->err set) */
bool mb_lua_has(mb_t *mb, const char *fn);

#endif
