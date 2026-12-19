/* Sliders that write a sound effect.
 *
 * A Moonboy sound effect is one instrument playing up to 32 notes. That is a small enough idea that
 * you could type the notes - and the editor still lets you - but typing C4:12 E4 G4:15 is not how
 * anyone finds a laser they like. These few numbers describe the SHAPE of a sound, and writing them
 * out as notes is arithmetic, so the editor does it: move a slider, hear the result.
 *
 * Nothing here reaches the console. It all collapses into sound_t.steps before export. */
#ifndef MOONSTUDIO_SFXSHAPE_H
#define MOONSTUDIO_SFXSHAPE_H
#include "gamedata.h"

enum { SFAM_CUSTOM = 0, SFAM_BLIP, SFAM_COIN, SFAM_JUMP, SFAM_LASER, SFAM_HURT, SFAM_BOOM,
       SFAM_POWERUP, SFAM_STEP, SFAM_PICKUP, SFAM_ALARM, SFAM_SWEEP, SFAM_THUD, SFAM_N };

extern const char *const SFX_FAMILY[];   /* NULL-terminated, for the enum field and the preset row */
extern const char *const SFX_CURVE[];
extern const char *const SFX_ARP[];
extern const char *const SFX_SCALE[];

/* Write s->steps from the shape numbers. Does nothing if s->shape is off. */
void sfx_shape_write(sound_t *s);

/* Load one of the starting points, then write the steps. Keeps the sound's name. */
void sfx_shape_preset(sound_t *s, int family);

/* Roll a whole new sound: a family at random, then its numbers pushed around. Lands on something
 * usable far more often than rolling every slider freely, which mostly gives you static. */
void sfx_shape_randomize(sound_t *s, unsigned seed);

/* Nudge what is already there, so you can walk towards the sound you are after. */
void sfx_shape_mutate(sound_t *s, unsigned seed);

/* The steps as numbers, for the piano roll to draw and edit: pitch 0..63 or -1 for a rest, and a
 * volume 0..15. The text in the record stays the one true copy - these two just read and write it -
 * so the roll, the sliders and anything typed by hand can never disagree about what the sound is. */
#define SFX_STEPS 32
int  sfx_steps_read(const sound_t *s, int *pitch, int *vol);     /* returns how many steps it found */
void sfx_steps_write(sound_t *s, const int *pitch, const int *vol, int n);

/* A one-line description of the current shape, for the editor to show above the sliders. */
void sfx_shape_describe(const sound_t *s, char *out, size_t outsz);
#endif
