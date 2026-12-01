#include "mb_sound.h"
#include "moonboy.h"
#include "mb_soundbank.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static const char *k_note_names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *k_fx_names[6] = {"none", "slide", "vibrato", "drop", "fadein", "fadeout"};

const char *mb_pitch_name(int pitch)
{
    static char b[8][6]; static int i;
    char *o = b[i++ & 7];
    if (pitch < 0 || pitch > 63) { snprintf(o, 6, "?"); return o; }
    snprintf(o, 6, "%s%d", k_note_names[pitch % 12], pitch / 12 + 1);
    return o;
}

int mb_pitch_parse(const char *s)
{
    static const int semi[7] = {9, 11, 0, 2, 4, 5, 7};            /* A B C D E F G */
    char c = (char)toupper((unsigned char)s[0]);
    if (c < 'A' || c > 'G') return -1;
    int v = semi[c - 'A'], i = 1;
    if (s[i] == '#') { v++; i++; } else if (s[i] == 'b') { v--; i++; }
    if (s[i] < '1' || s[i] > '6' || s[i + 1]) return -1;
    v += (s[i] - '1') * 12;
    return (v < 0 || v > 63) ? -1 : v;
}

/* ---------------------------------------------------------------------------------------------- tiny text helpers */
typedef struct { const char *p, *end; int line; } cur_t;

static int next_line(cur_t *c, char *out, size_t cap)          /* copies the next line without comments; returns 0 at the end */
{
    if (c->p >= c->end) return 0;
    size_t n = 0;
    while (c->p < c->end && *c->p != '\n') { if (n + 1 < cap) out[n++] = *c->p; c->p++; }
    if (c->p < c->end) c->p++;
    out[n] = 0; c->line++;
    for (char *q = out; *q; q++) if (*q == ';' || *q == '#') { if (*q == '#' && q != out && q[-1] != ' ' && q[-1] != '\t') continue; *q = 0; break; }
    for (char *q = out; *q; q++) if (*q == '\r' || *q == '\t') *q = ' ';
    return 1;
}

static char *next_tok(char **s)                                 /* whitespace separated token, NULL at the end of the line */
{
    while (**s == ' ') (*s)++;
    if (!**s) return NULL;
    char *t = *s;
    while (**s && **s != ' ') (*s)++;
    if (**s) *(*s)++ = 0;
    return t;
}

static void err(char *msg, size_t sz, const char *file, int line, const char *fmt, ...)
{
    int n = snprintf(msg, sz, "%s line %d: ", file, line);
    if (n < 0 || (size_t)n >= sz) return;
    va_list ap; va_start(ap, fmt); vsnprintf(msg + n, sz - (size_t)n, fmt, ap); va_end(ap);
}

static int parse_uint(const char *s, int max, int *out)
{
    if (!*s) return -1;
    long v = 0;
    for (; *s; s++) { if (!isdigit((unsigned char)*s)) return -1; v = v * 10 + (*s - '0'); if (v > 100000) return -1; }
    if (v > max) return -1;
    *out = (int)v; return 0;
}

/* ---------------------------------------------------------------------------------------------- sfx.txt */
int mb_sfx_compile(const char *text, size_t len, uint8_t **bin, size_t *binlen, char *msg, size_t msgsz)
{
    static const char *F = "sfx.txt";
    uint8_t *rec = calloc(MB_NUM_SFX, MB_SFX_REC_BYTES);
    int defined[MB_NUM_SFX] = {0}, maxn = -1, cur = -1, nsteps = 0, cur_line = 0, cur_has_inst = 0;
    if (!rec) { snprintf(msg, msgsz, "out of memory"); return -1; }
    cur_t c = {text, text + len, 0};
    char line[512];
    while (next_line(&c, line, sizeof line)) {
        char *s = line, *t = next_tok(&s);
        if (!t) continue;
        if (!strcasecmp(t, "sfx")) {
            if (cur >= 0 && nsteps == 0) { err(msg, msgsz, F, cur_line, "sfx %d has no steps", cur); goto bad; }
            if (cur >= 0 && !cur_has_inst) { err(msg, msgsz, F, cur_line, "sfx %d needs an instrument: write 'sfx %d inst=N' (the instruments are listed in docs/INSTRUMENTS.md)", cur, cur); goto bad; }
            char *num = next_tok(&s); int n;
            if (!num || parse_uint(num, MB_NUM_SFX - 1, &n) != 0) { err(msg, msgsz, F, c.line, "after 'sfx' write a number 0..%d", MB_NUM_SFX - 1); goto bad; }
            if (defined[n]) { err(msg, msgsz, F, c.line, "sfx %d is defined twice", n); goto bad; }
            defined[n] = 1; if (n > maxn) maxn = n; cur = n; nsteps = 0; cur_has_inst = 0; cur_line = c.line;
            uint8_t *r = rec + (size_t)n * MB_SFX_REC_BYTES;
            r[0] = 6; r[1] = 0; r[2] = 0; r[3] = 0; r[4] = 0;
            int loop_a = 0, loop_b = 0;
            for (char *opt; (opt = next_tok(&s)); ) {
                if (!strcasecmp(opt, "pulse") || !strcasecmp(opt, "triangle") || !strcasecmp(opt, "noise")) {
                    err(msg, msgsz, F, c.line, "'%s' does not exist on Moonboy: every sfx plays an instrument of the console's bank, so write inst=N (the list is in docs/INSTRUMENTS.md)", opt); goto bad;
                }
                if (!strncasecmp(opt, "inst=", 5)) {
                    int v; const mb_soundbank_t *bk = mb_soundbank_get();
                    if (parse_uint(opt + 5, MB_BANK_MAX_INSTRUMENTS - 1, &v) != 0) { err(msg, msgsz, F, c.line, "inst must be an instrument number 0..%d, found '%s'", MB_BANK_MAX_INSTRUMENTS - 1, opt + 5); goto bad; }
                    if (v >= bk->n_instruments || !bk->inst[v].n_zones) { err(msg, msgsz, F, c.line, "instrument %d does not exist (the console's bank has %d, see docs/INSTRUMENTS.md)", v, bk->n_instruments); goto bad; }
                    if (cur_has_inst) { err(msg, msgsz, F, c.line, "an sfx has one instrument: found inst= twice"); goto bad; }
                    cur_has_inst = 1; r[4] = (uint8_t)(128 + v); continue;
                }
                if (!strncasecmp(opt, "speed=", 6)) {
                    int v; if (parse_uint(opt + 6, 255, &v) != 0 || v < 1) { err(msg, msgsz, F, c.line, "speed must be 1..255, found '%s'", opt + 6); goto bad; }
                    r[0] = (uint8_t)v; continue;
                }
                if (!strncasecmp(opt, "loop=", 5)) {
                    char *dash = strchr(opt + 5, '-');
                    if (!dash) { err(msg, msgsz, F, c.line, "loop must look like loop=0-8 (first step, then the step after the last one)"); goto bad; }
                    *dash = 0;
                    if (parse_uint(opt + 5, MB_SFX_STEPS - 1, &loop_a) != 0 || parse_uint(dash + 1, MB_SFX_STEPS, &loop_b) != 0 || loop_b <= loop_a) {
                        err(msg, msgsz, F, c.line, "loop must look like loop=0-8 with the second number larger than the first (at most %d)", MB_SFX_STEPS); goto bad;
                    }
                    r[2] = (uint8_t)loop_a; r[3] = (uint8_t)loop_b; continue;
                }
                err(msg, msgsz, F, c.line, "unknown option '%s' (use inst=N, speed=N, loop=A-B)", opt); goto bad;
            }
            continue;
        }
        if (cur < 0) { err(msg, msgsz, F, c.line, "steps must come after a line like 'sfx 0 inst=3 speed=6'"); goto bad; }
        uint8_t *r = rec + (size_t)cur * MB_SFX_REC_BYTES;
        for (; t; t = next_tok(&s)) {
            if (nsteps >= MB_SFX_STEPS) { err(msg, msgsz, F, c.line, "sfx %d has more than %d steps", cur, MB_SFX_STEPS); goto bad; }
            int pitch = 0, vol = 12, fx = 0, tie = 0;
            if (!strcmp(t, "-") || !strcmp(t, ".") || !strcasecmp(t, "r")) vol = 0;
            else {
                char *parts[3] = {t, NULL, NULL}; int np = 1;
                for (char *q = t; *q && np < 3; q++) if (*q == ':') { *q = 0; parts[np++] = q + 1; }
                if (strchr(parts[np - 1], ':')) { err(msg, msgsz, F, c.line, "step '%s' has too many parts (NOTE:VOLUME:EFFECT)", t); goto bad; }
                pitch = mb_pitch_parse(parts[0]);
                if (pitch < 0) { err(msg, msgsz, F, c.line, "'%s' is not a note (C1 to D#6, for example C4 or F#3; '-' is a rest)", parts[0]); goto bad; }
                if (np > 1 && *parts[1] && (parse_uint(parts[1], 15, &vol) != 0)) { err(msg, msgsz, F, c.line, "volume must be 0..15, found '%s'", parts[1]); goto bad; }
                if (np > 2 && *parts[2]) {                                  /* effects, joined with '+': slide, vibrato, drop, fadein, fadeout, tie */
                    for (char *w = parts[2]; w; ) {
                        char *plus = strchr(w, '+'); if (plus) *plus = 0;
                        int k, found = -1;
                        if (!strcasecmp(w, "tie")) { tie = 1; found = 0; }
                        else for (k = 0; k < 6; k++) if (!strcasecmp(w, k_fx_names[k])) found = k;
                        if (found < 0) { err(msg, msgsz, F, c.line, "unknown effect '%s' (none slide vibrato drop fadein fadeout tie; join two with +, for example slide+tie)", w); goto bad; }
                        if (strcasecmp(w, "tie") && found) { if (fx) { err(msg, msgsz, F, c.line, "a step has one effect (and optionally tie), found a second one: '%s'", w); goto bad; } fx = found; }
                        w = plus ? plus + 1 : NULL;
                    }
                }
            }
            int st = pitch | (vol << 8) | (fx << 12) | (tie << 15);
            r[5 + nsteps * 2] = (uint8_t)st; r[6 + nsteps * 2] = (uint8_t)(st >> 8);
            nsteps++; r[1] = (uint8_t)nsteps;
        }
    }
    if (cur >= 0 && nsteps == 0) { err(msg, msgsz, F, cur_line, "sfx %d has no steps", cur); goto bad; }
    if (cur >= 0 && !cur_has_inst) { err(msg, msgsz, F, cur_line, "sfx %d needs an instrument: write 'sfx %d inst=N' (the instruments are listed in docs/INSTRUMENTS.md)", cur, cur); goto bad; }
    for (int n = 0; n <= maxn; n++) {                                   /* loops must fit inside the sfx */
        uint8_t *r = rec + (size_t)n * MB_SFX_REC_BYTES;
        if (r[3] > r[1]) { snprintf(msg, msgsz, "%s: sfx %d loops to step %d but has only %d steps", F, n, r[3], r[1]); goto bad; }
    }
    *binlen = (size_t)(maxn + 1) * MB_SFX_REC_BYTES;
    uint8_t *nb = realloc(rec, *binlen ? *binlen : 1);
    if (!nb) { free(rec); snprintf(msg, msgsz, "out of memory"); return -1; }
    *bin = nb;
    return 0;
bad:
    free(rec); return -1;
}

/* ---------------------------------------------------------------------------------------------- music.txt */
int mb_music_compile(const char *text, size_t len, int n_sfx, uint8_t **bin, size_t *binlen, char *msg, size_t msgsz)
{
    static const char *F = "music.txt";
    uint8_t *rec = malloc((size_t)MB_NUM_PATTERNS * MB_PATTERN_REC_BYTES);
    int defined[MB_NUM_PATTERNS] = {0}, maxn = -1;
    if (!rec) { snprintf(msg, msgsz, "out of memory"); return -1; }
    memset(rec, 0xFF, (size_t)MB_NUM_PATTERNS * MB_PATTERN_REC_BYTES);
    for (int i = 0; i < MB_NUM_PATTERNS; i++) rec[i * MB_PATTERN_REC_BYTES + 4] = 0;
    cur_t c = {text, text + len, 0};
    char line[512];
    while (next_line(&c, line, sizeof line)) {
        char *s = line, *t = next_tok(&s);
        if (!t) continue;
        if (strcasecmp(t, "pattern")) { err(msg, msgsz, F, c.line, "lines must look like 'pattern 0: 1 2 - 3 loopstart' (found '%s')", t); goto bad; }
        char *num = next_tok(&s); int n;
        size_t nl = num ? strlen(num) : 0;
        if (!num || nl < 2 || num[nl - 1] != ':') { err(msg, msgsz, F, c.line, "write the pattern like 'pattern 0: 1 2 - 3' (a number, then a colon right after it)"); goto bad; }
        num[nl - 1] = 0;
        if (parse_uint(num, MB_NUM_PATTERNS - 1, &n) != 0) { err(msg, msgsz, F, c.line, "pattern number must be 0..%d, found '%s'", MB_NUM_PATTERNS - 1, num); goto bad; }
        if (defined[n]) { err(msg, msgsz, F, c.line, "pattern %d is defined twice", n); goto bad; }
        defined[n] = 1; if (n > maxn) maxn = n;
        uint8_t *r = rec + (size_t)n * MB_PATTERN_REC_BYTES;
        int ch = 0;
        for (char *w; (w = next_tok(&s)); ) {
            if (!strcasecmp(w, "loopstart")) { r[4] |= 1; continue; }
            if (!strcasecmp(w, "loopend"))   { r[4] |= 2; continue; }
            if (!strcasecmp(w, "stop"))      { r[4] |= 4; continue; }
            if (ch >= MB_AUDIO_CHANNELS) { err(msg, msgsz, F, c.line, "a pattern has 4 lanes; found extra '%s'", w); goto bad; }
            if (!strcmp(w, "-")) { r[ch++] = 0xFF; continue; }
            int sn; if (parse_uint(w, MB_NUM_SFX - 1, &sn) != 0) { err(msg, msgsz, F, c.line, "'%s' is not an sfx number 0..%d, '-' or a flag (loopstart loopend stop)", w, MB_NUM_SFX - 1); goto bad; }
            if (sn >= n_sfx) { err(msg, msgsz, F, c.line, "sfx %d does not exist (sfx.txt defines %d)", sn, n_sfx); goto bad; }
            r[ch++] = (uint8_t)sn;
        }
        if (ch != MB_AUDIO_CHANNELS) { err(msg, msgsz, F, c.line, "pattern %d needs 4 lane entries (sfx numbers or '-'), found %d", n, ch); goto bad; }
    }
    *binlen = (size_t)(maxn + 1) * MB_PATTERN_REC_BYTES;
    uint8_t *nb = realloc(rec, *binlen ? *binlen : 1);
    if (!nb) { free(rec); snprintf(msg, msgsz, "out of memory"); return -1; }
    *bin = nb;
    return 0;
bad:
    free(rec); return -1;
}

/* ---------------------------------------------------------------------------------------------- decompile */
typedef struct { char *d; size_t n, cap; } sb_t;
static void sb_add(sb_t *b, const char *fmt, ...)
{
    char tmp[256]; va_list ap; va_start(ap, fmt); int n = vsnprintf(tmp, sizeof tmp, fmt, ap); va_end(ap);
    if (n < 0) return;
    if (b->n + (size_t)n + 1 > b->cap) { b->cap = (b->n + (size_t)n + 1) * 2; b->d = realloc(b->d, b->cap); }
    memcpy(b->d + b->n, tmp, (size_t)n + 1); b->n += (size_t)n;
}

char *mb_sfx_decompile(const uint8_t *bin, size_t len)
{
    sb_t b = {0}; sb_add(&b, "; Moonboy sound effects. Steps are NOTE:VOLUME:EFFECT, '-' is a rest; effects: slide vibrato drop fadein fadeout tie (join with +).\n");
    const mb_soundbank_t *bk = mb_soundbank_get();
    for (size_t n = 0; n < len / MB_SFX_REC_BYTES; n++) {
        const uint8_t *r = bin + n * MB_SFX_REC_BYTES;
        if (r[1] == 0) continue;                                       /* empty slot */
        if (r[4] < 128) { sb_add(&b, "\n; sfx %zu has no instrument (it is not valid and plays nothing)\n", n); continue; }
        int inst = r[4] - 128;
        sb_add(&b, "\nsfx %zu inst=%d speed=%d", n, inst, r[0] ? r[0] : 1);
        if (r[3] > r[2]) sb_add(&b, " loop=%d-%d", r[2], r[3]);
        if (inst < bk->n_instruments && bk->inst[inst].n_zones) sb_add(&b, " ; %s", bk->inst[inst].name);
        sb_add(&b, "\n ");
        int length = r[1] > MB_SFX_STEPS ? MB_SFX_STEPS : r[1];
        for (int i = 0; i < length; i++) {
            int st = r[5 + i * 2] | (r[6 + i * 2] << 8), pitch = st & 63, vol = (st >> 8) & 15, fx = (st >> 12) & 7, tie = (st >> 15) & 1;
            if (fx > 5) fx = 0;
            if (vol == 0) { sb_add(&b, " -"); }
            else {
                sb_add(&b, " %s", mb_pitch_name(pitch));
                if (vol != 12 || fx || tie) sb_add(&b, ":%d", vol);
                if (fx || tie) { sb_add(&b, ":%s", fx ? k_fx_names[fx] : "tie"); if (fx && tie) sb_add(&b, "+tie"); }
            }
            if (i % 8 == 7 && i + 1 < length) sb_add(&b, "\n ");
        }
        sb_add(&b, "\n");
    }
    if (!b.d) b.d = strdup("");
    return b.d;
}

char *mb_music_decompile(const uint8_t *bin, size_t len)
{
    sb_t b = {0}; sb_add(&b, "; Moonboy music. One line per pattern: four lanes (sfx number or '-'), then optional flags.\n\n");
    for (size_t n = 0; n < len / MB_PATTERN_REC_BYTES; n++) {
        const uint8_t *r = bin + n * MB_PATTERN_REC_BYTES;
        sb_add(&b, "pattern %zu:", n);
        for (int c = 0; c < 4; c++) { if (r[c] == 0xFF) sb_add(&b, " -"); else sb_add(&b, " %d", r[c]); }
        if (r[4] & 1) sb_add(&b, " loopstart");
        if (r[4] & 2) sb_add(&b, " loopend");
        if (r[4] & 4) sb_add(&b, " stop");
        sb_add(&b, "\n");
    }
    if (!b.d) b.d = strdup("");
    return b.d;
}
