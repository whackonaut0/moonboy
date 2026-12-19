#include "sfxshape.h"
#include "mb_sound.h"
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>

const char *const SFX_FAMILY[] = { "Custom", "Blip", "Coin", "Jump", "Laser", "Hurt", "Explosion",
                                   "Powerup", "Footstep", "Pickup", "Alarm", "Sweep", "Thud", NULL };
const char *const SFX_CURVE[]  = { "Even", "Fast then slow", "Slow then fast", "Snaps at the end", NULL };
const char *const SFX_ARP[]    = { "Off", "Octave up", "Fifth up", "Minor third", "Major triad",
                                   "Minor triad", "Fourth down", "Octave down", "Big climb", NULL };
const char *const SFX_SCALE[]  = { "Anything", "Major", "Minor", "Minor pentatonic", "Major pentatonic",
                                   "Whole tone", "Fifths and octaves", NULL };

/* Semitones added on top, cycled every arp_every steps. */
static const signed char ARP[][4] = {
    {0},{0,12},{0,7},{0,3},{0,4,7},{0,3,7},{0,-5},{0,-12},{0,12,7,19}
};
static const unsigned char ARPN[] = { 1,2,2,2,3,3,2,2,4 };

/* Which semitones of the octave a scale allows, counted from the sound's own starting note. */
static const unsigned short SCALEMASK[] = {
    0x0FFF,                                     /* anything */
    (1<<0)|(1<<2)|(1<<4)|(1<<5)|(1<<7)|(1<<9)|(1<<11),
    (1<<0)|(1<<2)|(1<<3)|(1<<5)|(1<<7)|(1<<8)|(1<<10),
    (1<<0)|(1<<3)|(1<<5)|(1<<7)|(1<<10),
    (1<<0)|(1<<2)|(1<<4)|(1<<7)|(1<<9),
    (1<<0)|(1<<2)|(1<<4)|(1<<6)|(1<<8)|(1<<10),
    (1<<0)|(1<<7),
};
#define NSCALE ((int)(sizeof SCALEMASK / sizeof SCALEMASK[0]))

#define PITCH_MAX 63                            /* the console's range is C1..D#6 */

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* A small deterministic generator, so the same seed gives the same sound every time the editor
 * redraws. Using rand() here would make a sound flicker while you looked at it. */
static unsigned rs_next(unsigned *st) { unsigned x = *st ? *st : 0x9E3779B9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *st = x; }
static int rs_range(unsigned *st, int lo, int hi) { return hi <= lo ? lo : lo + (int)(rs_next(st) % (unsigned)(hi - lo + 1)); }

/* Move a pitch to the nearest note the scale allows, measured from the root. */
static int snap(int p, int root, int scale)
{
    if (scale <= 0 || scale >= NSCALE) return p;
    unsigned short m = SCALEMASK[scale];
    for (int d = 0; d <= 6; d++) {
        for (int sgn = 0; sgn < 2; sgn++) {
            int q = p + (sgn ? -d : d);
            if (q < 0 || q > PITCH_MAX) continue;
            int cls = ((q - root) % 12 + 12) % 12;
            if (m & (1u << cls)) return q;
        }
    }
    return p;
}

static float curve_at(int curve, float t)
{
    switch (curve) {
        case 1:  return 1 - (1 - t) * (1 - t);          /* fast then slow */
        case 2:  return t * t;                          /* slow then fast */
        case 3:  return t * t * t * t;                  /* holds, then snaps */
        default: return t;
    }
}

/* The volume over the sound: up over `attack` steps, down over `release`, flat in between. */
static int level_at(const sound_t *s, int i, int len)
{
    int a = clampi(s->attack, 0, len), r = clampi(s->release, 0, len);
    if (a + r > len) { float k = len / (float)(a + r); a = (int)(a * k); r = (int)(r * k); }
    int peak = clampi(s->level, 1, 15);
    if (a > 0 && i < a) return clampi(1 + (peak - 1) * (i + 1) / a, 1, 15);
    int tail = len - r;
    if (r > 0 && i >= tail) {
        int left = len - i;                             /* r .. 1 */
        return clampi(peak * left / (r + 1), 0, 15);
    }
    return peak;
}

void sfx_shape_write(sound_t *s)
{
    if (!s || !s->shape) return;
    int len  = clampi(s->len, 1, 32);
    int root = clampi(s->note, 0, PITCH_MAX);
    int arp  = clampi(s->arp, 0, (int)(sizeof ARPN / sizeof ARPN[0]) - 1);
    int ae   = clampi(s->arp_every, 1, 8);
    int vr   = clampi(s->vib_rate, 1, 16);
    unsigned st = (unsigned)s->seed * 2654435761u + 1u;

    char out[320]; size_t n = 0;
    for (int i = 0; i < len; i++) {
        float t  = len > 1 ? i / (float)(len - 1) : 0.0f;
        float p  = root + s->slide * curve_at(s->curve, t);
        if (arp) p += ARP[arp][(i / ae) % ARPN[arp]];
        if (s->vib) p += s->vib * sinf(i * 6.2831853f / vr);
        if (s->scatter) p += (float)rs_range(&st, -s->scatter, s->scatter);

        int pi = snap(clampi((int)lrintf(p), 0, PITCH_MAX), root, s->scale);
        int v  = level_at(s, i, len);

        const char *tok = v > 0 ? mb_pitch_name(pi) : NULL;
        char step[16];
        if (tok) snprintf(step, sizeof step, "%s:%d", tok, v);
        else     snprintf(step, sizeof step, "-");

        size_t need = strlen(step) + 1;
        if (n + need + 1 >= sizeof out) break;          /* never write past the field */
        if (n) out[n++] = (i % 8 == 0) ? '\n' : ' ';
        memcpy(out + n, step, strlen(step)); n += strlen(step);
    }
    out[n] = 0;
    snprintf(s->steps, sizeof s->steps, "%s", out);

    /* The loop has to end inside the sound. This is the one place that knows how long it actually came
     * out, so it is the only place that can keep them in step - randomising the length of a looping
     * family used to leave the loop pointing past the last note, and the console refused the whole sfx. */
    if (s->loop_b > len) s->loop_b = len;
    if (s->loop_a >= s->loop_b) { s->loop_a = 0; if (s->loop_b <= 0) s->loop_b = 0; }
    if (s->loop_b && s->loop_b <= s->loop_a) s->loop_b = 0;
}

/* Each starting point is a whole sound, not a hint: load one and you hear something immediately. */
void sfx_shape_preset(sound_t *s, int family)
{
    if (!s) return;
    family = clampi(family, 0, SFAM_N - 1);
    s->shape = 1; s->family = family;
    /* sensible middle ground; each case below changes only what it cares about */
    s->note = 36; s->len = 8; s->slide = 0; s->curve = 0; s->arp = 0; s->arp_every = 2;
    s->vib = 0; s->vib_rate = 4; s->attack = 0; s->release = 3; s->level = 12;
    s->scatter = 0; s->scale = 3; s->speed = 8; s->loop_a = s->loop_b = 0;
    if (!s->seed) s->seed = 1;

    switch (family) {
        case SFAM_BLIP:    s->inst = 38; s->note = 48; s->len = 2;  s->release = 1; s->level = 11; break;
        case SFAM_COIN:    s->inst = 22; s->note = 40; s->len = 6;  s->arp = 2; s->arp_every = 3; s->slide = 2; s->release = 3; break;
        case SFAM_JUMP:    s->inst = 3;  s->note = 28; s->len = 8;  s->slide = 14; s->curve = 1; s->release = 2; break;
        case SFAM_LASER:   s->inst = 4;  s->note = 52; s->len = 10; s->slide = -26; s->curve = 2; s->release = 4; s->scale = 0; break;
        case SFAM_HURT:    s->inst = 27; s->note = 24; s->len = 5;  s->slide = -7; s->scatter = 2; s->release = 3; s->scale = 0; break;
        case SFAM_BOOM:    s->inst = 26; s->note = 14; s->len = 18; s->slide = -10; s->scatter = 7; s->release = 12; s->level = 15; s->scale = 0; break;
        case SFAM_POWERUP: s->inst = 11; s->note = 26; s->len = 14; s->arp = 4; s->arp_every = 2; s->slide = 14; s->curve = 1; s->release = 4; break;
        case SFAM_STEP:    s->inst = 46; s->note = 22; s->len = 2;  s->release = 1; s->level = 8; s->scale = 0; break;
        case SFAM_PICKUP:  s->inst = 21; s->note = 44; s->len = 4;  s->arp = 1; s->arp_every = 2; s->slide = 4; s->release = 2; break;
        case SFAM_ALARM:   s->inst = 37; s->note = 42; s->len = 16; s->vib = 5; s->vib_rate = 4; s->release = 2; s->loop_a = 0; s->loop_b = 16; break;
        case SFAM_SWEEP:   s->inst = 5;  s->note = 20; s->len = 22; s->slide = 26; s->vib = 1; s->vib_rate = 6; s->attack = 6; s->release = 8; break;
        case SFAM_THUD:    s->inst = 33; s->note = 12; s->len = 6;  s->slide = -5; s->release = 5; s->level = 14; s->scale = 0; break;
        default: /* Custom: leave the steps alone and stop writing them */ s->shape = 0; return;
    }
    sfx_shape_write(s);
}

void sfx_shape_randomize(sound_t *s, unsigned seed)
{
    if (!s) return;
    unsigned st = seed * 2246822519u + 3266489917u;
    /* A family first, then push its numbers about. Rolling every slider on its own almost always
     * gives static; starting from a shape that works and disturbing it almost always gives a sound. */
    sfx_shape_preset(s, rs_range(&st, SFAM_BLIP, SFAM_N - 1));
    s->seed    = (int)(rs_next(&st) & 0x7FFF);
    s->note    = clampi(s->note + rs_range(&st, -7, 7), 0, PITCH_MAX);
    s->len     = clampi(s->len + rs_range(&st, -3, 6), 1, 32);
    s->slide   = clampi(s->slide + rs_range(&st, -8, 8), -36, 36);
    s->curve   = rs_range(&st, 0, 3);
    if (rs_range(&st, 0, 2) == 0) s->arp = rs_range(&st, 0, 8);
    s->arp_every = clampi(s->arp_every + rs_range(&st, -1, 2), 1, 8);
    if (rs_range(&st, 0, 2) == 0) { s->vib = rs_range(&st, 0, 7); s->vib_rate = rs_range(&st, 2, 10); }
    s->attack  = clampi(s->attack + rs_range(&st, 0, 4), 0, 16);
    s->release = clampi(s->release + rs_range(&st, -2, 6), 0, 32);
    s->level   = clampi(s->level + rs_range(&st, -2, 3), 4, 15);
    if (rs_range(&st, 0, 3) == 0) s->scatter = rs_range(&st, 0, 6);
    s->speed   = clampi(s->speed + rs_range(&st, -3, 6), 2, 40);
    sfx_shape_write(s);
}

void sfx_shape_mutate(sound_t *s, unsigned seed)
{
    if (!s) return;
    if (!s->shape) { sfx_shape_preset(s, s->family ? s->family : SFAM_BLIP); return; }
    unsigned st = seed * 40503u + 12345u;
    s->seed    = (int)(rs_next(&st) & 0x7FFF);
    s->note    = clampi(s->note    + rs_range(&st, -3, 3),  0, PITCH_MAX);
    s->len     = clampi(s->len     + rs_range(&st, -2, 2),  1, 32);
    s->slide   = clampi(s->slide   + rs_range(&st, -4, 4), -36, 36);
    s->arp_every = clampi(s->arp_every + rs_range(&st, -1, 1), 1, 8);
    s->vib     = clampi(s->vib     + rs_range(&st, -2, 2),  0, 12);
    s->vib_rate= clampi(s->vib_rate+ rs_range(&st, -2, 2),  1, 16);
    s->attack  = clampi(s->attack  + rs_range(&st, -2, 2),  0, 16);
    s->release = clampi(s->release + rs_range(&st, -3, 3),  0, 32);
    s->level   = clampi(s->level   + rs_range(&st, -1, 1),  4, 15);
    s->scatter = clampi(s->scatter + rs_range(&st, -2, 2),  0, 12);
    s->speed   = clampi(s->speed   + rs_range(&st, -2, 2),  2, 40);
    if (rs_range(&st, 0, 5) == 0) s->curve = rs_range(&st, 0, 3);
    if (rs_range(&st, 0, 5) == 0) s->arp   = rs_range(&st, 0, 8);
    sfx_shape_write(s);
}

/* ---- the steps as numbers, for the piano roll ---------------------------------------------------
 * The record keeps its steps as the console's own text, which is what the exporter writes and what
 * anyone can type by hand. The roll works in numbers. Rather than keep a second copy that can drift,
 * it reads the text each time it draws and writes it back when you change something. */
int sfx_steps_read(const sound_t *s, int *pitch, int *vol)
{
    for (int i = 0; i < SFX_STEPS; i++) { pitch[i] = -1; vol[i] = 0; }
    if (!s) return 0;
    int n = 0;
    const char *p = s->steps;
    while (*p && n < SFX_STEPS) {
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
        if (!*p) break;
        if (*p == ';') { while (*p && *p != '\n') p++; continue; }   /* a comment line */
        char tok[32]; int t = 0;
        while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r' && t < (int)sizeof tok - 1)
            tok[t++] = *p++;
        tok[t] = 0;
        if (!t) continue;
        if (!strcmp(tok, "-") || !strcmp(tok, ".") || !strcasecmp(tok, "r")) { pitch[n] = -1; vol[n] = 0; n++; continue; }
        char *colon = strchr(tok, ':');
        int v = 10;
        if (colon) { *colon = 0; v = atoi(colon + 1); }
        int pi = mb_pitch_parse(tok);
        if (pi < 0) continue;                        /* not a note: leave it out rather than guess */
        pitch[n] = pi; vol[n] = v < 0 ? 0 : v > 15 ? 15 : v;
        n++;
    }
    return n;
}

void sfx_steps_write(sound_t *s, const int *pitch, const int *vol, int n)
{
    if (!s) return;
    if (n > SFX_STEPS) n = SFX_STEPS;
    while (n > 0 && pitch[n - 1] < 0) n--;           /* trailing rests are not worth storing */
    char out[320]; size_t w = 0;
    for (int i = 0; i < n; i++) {
        char step[16];
        if (pitch[i] < 0 || vol[i] <= 0) snprintf(step, sizeof step, "-");
        else snprintf(step, sizeof step, "%s:%d", mb_pitch_name(pitch[i]), vol[i]);
        size_t need = strlen(step) + 1;
        if (w + need + 1 >= sizeof out) break;
        if (w) out[w++] = (i % 8 == 0) ? '\n' : ' ';
        memcpy(out + w, step, strlen(step)); w += strlen(step);
    }
    out[w] = 0;
    snprintf(s->steps, sizeof s->steps, "%s", out);
    s->len = n > 0 ? n : 1;
}

void sfx_shape_describe(const sound_t *s, char *out, size_t outsz)
{
    if (!s || !out || !outsz) return;
    if (!s->shape) { snprintf(out, outsz, "Hand-placed notes. Turn the shape on to drive them with sliders."); return; }
    int len = clampi(s->len, 1, 32);
    int ms  = len * clampi(s->speed, 1, 255) * 100 / 12;          /* a tick is about 8.3 ms */
    const char *dir = s->slide > 2 ? "rising" : s->slide < -2 ? "falling" : "level";
    snprintf(out, outsz, "%s, %s, %d step%s, about %d ms%s%s",
             SFX_FAMILY[clampi(s->family, 0, SFAM_N - 1)], dir, len, len == 1 ? "" : "s", ms,
             s->arp ? ", arpeggio" : "", s->scatter ? ", scattered" : "");
}
