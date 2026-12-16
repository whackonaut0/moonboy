/* The Moonboy instrument bank: the fixed set of sampled instruments that is built into the console, the same way the 45 palettes
 * are. Games pick an instrument by number (sfx.txt "inst=N", or inote() from Lua); they cannot bring their own samples.
 *
 * The bank is generated: tools/make_soundbank.py turns data/soundbank/ (WAV files + bank.txt) into core/mb_soundbank.c, and
 * writes docs/INSTRUMENTS.md. This header only describes the shape of that data. All of it is constant (it lives in flash
 * on the device). */
#ifndef MB_SOUNDBANK_H
#define MB_SOUNDBANK_H
#include <stdint.h>
#include <stddef.h>

#define MB_BANK_MAX_INSTRUMENTS  128        /* instrument numbers 0..127; an sfx stores 128 + number in its type byte */
#define MB_BANK_MAX_SAMPLES      1023
#define MB_BANK_MAX_ZONES        1023
#define MB_BANK_MAX_ZONES_PER_INST 255
#define MB_BANK_MAX_SAMPLE_FRAMES 65535     /* longest single sample, in frames */
#define MB_BANK_MAX_BYTES        (1536 * 1024)   /* budget for all sample data together (the device has about 2.4 MB of room, see docs) */

#define MB_INST_ONESHOT   1                 /* flag: the sample always plays to its end; note-off (a rest or the end of the step) is ignored */

typedef struct {
    const int8_t *data;         /* signed 8-bit mono PCM */
    uint16_t length;            /* frames, 1..65535 */
    uint16_t loop_start;        /* first frame of the sustain loop */
    uint16_t loop_end;          /* one past the last frame of the loop; 0 = no loop (the sample plays once) */
    uint16_t rate;              /* Hz the sample was recorded at: played at its root key it comes out at exactly this rate */
    uint8_t  root;              /* MIDI note (60 = C4, 69 = A4 = 440 Hz) at which the sample sounds as recorded */
} mb_sample_t;

typedef struct {                /* "keys lo..hi play sample n" */
    uint8_t  lo, hi;            /* MIDI notes, inclusive */
    uint16_t sample;
} mb_zone_t;

typedef struct {
    const char *name;           /* at most 23 characters, plain ASCII */
    uint16_t first_zone;        /* index of the instrument's first zone; its zones do not overlap */
    uint8_t  n_zones;           /* 0 = this instrument number is not used */
    uint8_t attack;             /* envelope, in sequencer ticks (1 tick = 184 samples = about 8.3 ms, 120 per second): */
    uint8_t decay;              /*   attack: silence to full; decay: full to the sustain level; release: from where it is to silence */
    uint8_t sustain;            /* sustain level in percent, 0..100 */
    uint8_t release;
    uint8_t flags;              /* MB_INST_* */
} mb_inst_t;

typedef struct {
    int n_instruments, n_zones, n_samples;
    const mb_inst_t   *inst;
    const mb_zone_t   *zone;
    const mb_sample_t *sample;
} mb_soundbank_t;

extern const mb_soundbank_t mb_soundbank;        /* generated: core/mb_soundbank.c */

/* The bank the engine plays from. Normally the built-in one; hosts and tests may point it at another (NULL = built-in again).
 * Change it only while no audio is being rendered. */
void mb_soundbank_use(const mb_soundbank_t *b);
const mb_soundbank_t *mb_soundbank_get(void);

/* A soundfont carried by a cart, read in place out of the cart's own bytes (core/mb_bankblob.c).
 * `data` must stay put and unchanged for as long as the bank is in use: the sound is read from it
 * directly and never copied. Returns a handle for mb_bankblob_free, or NULL with a reason. */
void *mb_bankblob_open(const uint8_t *data, size_t len, const mb_soundbank_t **out,
                       char *err, size_t errcap);
void  mb_bankblob_free(void *handle);

/* Builds a trimmed MBSF v1 soundfont (core/mb_bankblob.c) containing only the requested instrument
 * numbers (0..127) from `src`. Instrument numbers are preserved: an unused slot below the highest
 * kept number is written as an empty instrument, so the same instrument number plays the same
 * sound and a missing one is still missing. Zones and samples keep their order; samples are
 * deduplicated by first use and their PCM is copied whole. Returns a malloc'd buffer owned by the
 * caller and sets *out_len, or returns NULL with a reason in err. */
uint8_t *mb_banktrim(const uint8_t *src, size_t len, const int *instruments, int n,
                     size_t *out_len, char *err, size_t errcap);

#endif
