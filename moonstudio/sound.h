/* Sound effects and music, in the console's own terms.
 *
 * Both tabs write the formats the packer already reads - sfx.txt and music.txt - and both pull their
 * instrument list straight out of the console's compiled soundbank, so the editor can never offer an
 * instrument the hardware does not have. Auditioning builds a real one-sound cart in memory and plays it
 * through the console's own mixer, so what you hear here is what the Moonboy will play. */
#ifndef MOONSTUDIO_SOUND_H
#define MOONSTUDIO_SOUND_H

#include "ui.h"

#define MAXSFX      64
#define MAXSTEPS    32
#define MAXPATTERNS 64
#define NOTE_LO     12            /* C1 */
#define NOTE_HI     75            /* D#6 */

enum { FX_NONE, FX_SLIDE, FX_VIBRATO, FX_DROP, FX_FADEIN, FX_FADEOUT, FX_COUNT };
extern const char *const FX_NAME[FX_COUNT];

typedef struct { short note; unsigned char vol, fx, tie; } step_t;   /* note < 0 = rest */

struct sound_t_fwd;
void sound_init(void);                 /* fills the instrument list from the console's bank */
int  inst_count(void);
const char *inst_name(int n);
extern const char *MOONSTUDIO_INST[129];
extern int MOONSTUDIO_NINST;

void note_text(char *buf, int cap, int n);
int  note_parse(const char *s);
int  steps_parse(const char *text, step_t *out, int max);
void steps_write(char *out, int cap, const step_t *s, int n);

/* The soundfont new projects start with, loaded from default.mbsf beside the editor. The console
 * itself carries only what its menus need, so the editor brings the instruments a game composes with
 * and the exporter puts them in the cart. */
const char *soundfont_path(void);        /* where it was found, or NULL */
const char *soundfont_problem(void);     /* why there is none, or NULL */
const unsigned char *soundfont_bytes(size_t *len);

void sound_audio_init(void);
/* Why there is no sound, or NULL when there is. The editor must say so rather than be quietly mute. */
const char *sound_audio_problem(void);
void sound_audio_quit(void);
void sound_tick(void);                 /* call once a frame; keeps a looping preview going */
void sound_stop(void);
void sound_play_song(const char *sfxtxt, const char *musictxt, int loop);
int  sound_playing(void);
int  sound_looping(void);

#endif
