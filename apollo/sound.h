/* Sound effects and music, in the console's own terms.
 *
 * Both tabs write the formats the packer already reads - sfx.txt and music.txt - and both pull their
 * instrument list straight out of the console's compiled soundbank, so the editor can never offer an
 * instrument the hardware does not have. Auditioning builds a real one-sound cart in memory and plays it
 * through the console's own mixer, so what you hear here is what the Moonboy will play. */
#ifndef APOLLO_SOUND_H
#define APOLLO_SOUND_H

#include "ui.h"

#define MAXSFX      64
#define MAXSTEPS    32
#define MAXPATTERNS 64
#define NOTE_LO     12            /* C1 */
#define NOTE_HI     75            /* D#6 */

enum { FX_NONE, FX_SLIDE, FX_VIBRATO, FX_DROP, FX_FADEIN, FX_FADEOUT, FX_COUNT };
extern const char *const FX_NAME[FX_COUNT];

typedef struct { short note; unsigned char vol, fx, tie; } step_t;   /* note < 0 = rest */

typedef struct {
    int  used;
    char name[28];
    int  inst, speed;
    int  loop_a, loop_b;          /* loop_b <= loop_a means no loop */
    int  nsteps;
    step_t step[MAXSTEPS];
} sfx_t;

typedef struct {
    int used;
    int lane[4];                  /* sfx number, or -1 */
    int flag;                     /* 0 none, 1 loopstart, 2 loopend, 3 stop */
} pattern_t;

typedef struct {
    sfx_t     sfx[MAXSFX];
    pattern_t pat[MAXPATTERNS];
    int sel_sfx, sel_step, sel_pat, note_scroll;
} sound_t;
extern sound_t SND;

void sound_init(void);
int  inst_count(void);
const char *inst_name(int n);
void note_text(char *buf, int cap, int n);

void sound_audio_init(void);
void sound_audio_quit(void);
void sfx_audition(int n);
void pattern_audition(int n);
void sound_stop(void);

int  sound_write_files(const char *dir_or_prefix);   /* writes sfx.txt and music.txt */
int  sound_read_files(const char *prefix);

void tab_sounds(ui_rect area, SDL_Renderer *r);
void tab_music(ui_rect area, SDL_Renderer *r);

#endif
