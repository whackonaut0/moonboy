/* Hearing what you are making.
 *
 * A sound on the SOUNDS tab is an instrument from the console's own bank playing a line of notes, kept in
 * the console's own sfx.txt notation. To audition it the editor builds a real one-sound cart in memory,
 * loads it into a real console and renders its audio - so the play button is not an approximation, it is
 * the hardware's mixer and the hardware's bank. */
#include "sound.h"
#include "gamedata.h"
#include "mb_pack.h"
#include "mb_sound.h"
#include "mb_soundbank.h"
#include "moonboy.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const FX_NAME[FX_COUNT] = { "none", "slide", "vibrato", "drop", "fadein", "fadeout" };
static const char *const NOTEN[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };

const char *MOONSTUDIO_INST[129];
int MOONSTUDIO_NINST;

int inst_count(void)
{
    const mb_soundbank_t *b = mb_soundbank_get();
    return b ? b->n_instruments : 0;
}

const char *inst_name(int n)
{
    const mb_soundbank_t *b = mb_soundbank_get();
    if (!b || n < 0 || n >= b->n_instruments || !b->inst[n].n_zones) return "(empty slot)";
    return b->inst[n].name;
}

/* The soundfont a new project starts with, and where it came from, for anything that needs to say
 * so. The console itself carries three instruments - enough for its own menus - and a game brings
 * the rest, so the editor has to bring them too or there would be nothing to compose with. */
static void *s_font;
static char  s_font_path[700];
static char  s_font_why[300];

const char *soundfont_path(void)    { return s_font ? s_font_path : NULL; }
const char *soundfont_problem(void) { return s_font ? NULL : (s_font_why[0] ? s_font_why : "no soundfont loaded"); }

/* The bytes of the soundfont in use, so the exporter can put them in the cart. */
const unsigned char *soundfont_bytes(size_t *len);
static unsigned char *s_font_bytes; static size_t s_font_len;
const unsigned char *soundfont_bytes(size_t *len) { if (len) *len = s_font_len; return s_font_bytes; }

/* Looks for default.mbsf beside the editor. It is a plain file on purpose rather than something
 * compiled in: the whole point of the change is that instruments travel with the work, so the one
 * the editor starts you with should be a file you can replace. */
static void soundfont_load(void)
{
    /* Idempotent: loading a soundfont when one is already loaded releases the old one first.
       sound_init() is called more than once in the same process - the --check-art-saved run does it
       twice - and without this each call leaked a handle and the whole 1.1 MB of soundfont bytes.
       LeakSanitizer in CI had been reporting 2.3 MB in moonstudio_art_saved since before 0.20.0. */
    if (s_font) { mb_bankblob_free(s_font); s_font = NULL; }
    free(s_font_bytes); s_font_bytes = NULL; s_font_len = 0;
    s_font_why[0] = 0; s_font_path[0] = 0;

    char *base = SDL_GetBasePath();
    const char *tries[4]; int nt = 0;
    char a[700], b[700];
    if (base) {
        snprintf(a, sizeof a, "%sdefault.mbsf", base);               tries[nt++] = a;
        snprintf(b, sizeof b, "%ssoundfonts/default.mbsf", base);    tries[nt++] = b;
        SDL_free(base);
    }
    tries[nt++] = "default.mbsf";
    tries[nt++] = "soundfonts/default.mbsf";

    for (int i = 0; i < nt; i++) {
        FILE *f = fopen(tries[i], "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
        if (n <= 0) { fclose(f); continue; }
        unsigned char *buf = malloc((size_t)n);
        if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) { free(buf); fclose(f); continue; }
        fclose(f);
        const mb_soundbank_t *bank = NULL;
        char why[200] = "";
        void *h = mb_bankblob_open(buf, (size_t)n, &bank, why, sizeof why);
        if (!h) { snprintf(s_font_why, sizeof s_font_why, "%s: %s", tries[i], why); free(buf); continue; }
        s_font = h; s_font_bytes = buf; s_font_len = (size_t)n;
        snprintf(s_font_path, sizeof s_font_path, "%s", tries[i]);
        mb_soundbank_use(bank);
        return;
    }
    if (!s_font_why[0])
        snprintf(s_font_why, sizeof s_font_why,
                 "no default.mbsf next to the editor, so only the console's own three instruments are here");
}

/* The dropdown on the SOUNDS tab is filled from the bank at startup, never written by hand. */
void sound_init(void)
{
    soundfont_load();
    MOONSTUDIO_NINST = inst_count();
    if (MOONSTUDIO_NINST > 128) MOONSTUDIO_NINST = 128;
    for (int i = 0; i < MOONSTUDIO_NINST; i++) MOONSTUDIO_INST[i] = inst_name(i);
    if (!MOONSTUDIO_NINST) { MOONSTUDIO_INST[0] = "(no bank)"; MOONSTUDIO_NINST = 1; }
}

void note_text(char *buf, int cap, int n)
{
    if (n < 0) snprintf(buf, (size_t)cap, "--");
    else snprintf(buf, (size_t)cap, "%s%d", NOTEN[n % 12], n / 12 - 1);
}

int note_parse(const char *s)
{
    if (!s || !*s || *s == '-') return -1;
    int base = -1;
    switch (*s) {
    case 'C': base = 0; break; case 'D': base = 2; break; case 'E': base = 4; break;
    case 'F': base = 5; break; case 'G': base = 7; break; case 'A': base = 9; break;
    case 'B': base = 11; break;
    default: return -1;
    }
    s++;
    if (*s == '#') { base++; s++; }
    else if (*s == 'b') { base--; s++; }
    if (*s < '0' || *s > '9') return -1;
    return (*s - '0' + 1) * 12 + base;
}

/* ---------------------------------------------------------------- steps as text */

int steps_parse(const char *text, step_t *out, int max)
{
    int n = 0;
    const char *p = text;
    while (*p && n < max) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        char tok[32]; int k = 0;
        while (*p && *p != ' ' && *p != '\t' && k < (int)sizeof tok - 1) tok[k++] = *p++;
        tok[k] = 0;
        step_t st; memset(&st, 0, sizeof st);
        st.vol = 12;
        char *c1 = strchr(tok, ':');
        if (c1) *c1 = 0;
        st.note = (short)note_parse(tok);
        if (c1) {
            char *c2 = strchr(c1 + 1, ':');
            if (c2) *c2 = 0;
            st.vol = (unsigned char)atoi(c1 + 1);
            if (c2) {
                char *fx = c2 + 1;
                if (strstr(fx, "tie")) st.tie = 1;
                for (int f = 1; f < FX_COUNT; f++) if (strstr(fx, FX_NAME[f])) { st.fx = (unsigned char)f; break; }
            }
        }
        out[n++] = st;
    }
    return n;
}

void steps_write(char *out, int cap, const step_t *s, int n)
{
    int k = 0;
    out[0] = 0;
    for (int i = 0; i < n && k < cap - 16; i++) {
        if (s[i].note < 0) { k += snprintf(out + k, (size_t)(cap - k), "- "); continue; }
        char nb[8]; note_text(nb, sizeof nb, s[i].note);
        k += snprintf(out + k, (size_t)(cap - k), "%s:%d", nb, s[i].vol ? s[i].vol : 12);
        if (s[i].fx || s[i].tie) {
            k += snprintf(out + k, (size_t)(cap - k), ":");
            if (s[i].fx) k += snprintf(out + k, (size_t)(cap - k), "%s", FX_NAME[s[i].fx]);
            if (s[i].fx && s[i].tie) k += snprintf(out + k, (size_t)(cap - k), "+");
            if (s[i].tie) k += snprintf(out + k, (size_t)(cap - k), "tie");
        }
        k += snprintf(out + k, (size_t)(cap - k), " ");
    }
    while (k > 0 && out[k - 1] == ' ') out[--k] = 0;
}

/* ---------------------------------------------------------------- the console, in a box */

static mb_t *au_cart;
/* mb_load_cart does NOT copy the cart: the console reads its sound records straight out of this buffer,
 * which is what keeps a real Moonboy's RAM free. So the blob has to outlive the mb_t that reads it.
 * Freeing it early was a use-after-free on the audio thread, and the sanitiser build caught it. */
static uint8_t *au_blob;
static SDL_AudioDeviceID au_dev;
static SDL_mutex *au_lock;
static int au_loop;
static char au_text[8192];
static Uint32 au_started, au_len_ms;

static void lk(void *u)  { (void)u; if (au_lock) SDL_LockMutex(au_lock); }
static void ulk(void *u) { (void)u; if (au_lock) SDL_UnlockMutex(au_lock); }

static void au_cb(void *user, Uint8 *stream, int len)
{
    (void)user;
    SDL_LockMutex(au_lock);
    if (au_cart) mb_audio_render(au_cart, (int16_t *)stream, len / 2);
    else memset(stream, 0, (size_t)len);
    SDL_UnlockMutex(au_lock);
}

static char au_why[200];

void sound_audio_init(void)
{
    au_lock = SDL_CreateMutex();
    SDL_AudioSpec want, have;
    memset(&want, 0, sizeof want);
    want.freq = MB_AUDIO_RATE; want.format = AUDIO_S16SYS; want.channels = 1;
    want.samples = 512; want.callback = au_cb;
    /* The result of this was thrown away, so when it failed - and it always failed, because the
       audio subsystem was never started - the editor had no idea it was mute. */
    au_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!au_dev) snprintf(au_why, sizeof au_why, "%s", SDL_GetError());
}

/* Why there is no sound, or NULL when there is. */
const char *sound_audio_problem(void) { return au_dev ? NULL : (au_why[0] ? au_why : "no audio device"); }

void sound_stop(void)
{
    au_loop = 0;
    SDL_LockMutex(au_lock);
    mb_t *o = au_cart; au_cart = NULL;
    uint8_t *ob = au_blob; au_blob = NULL;
    SDL_UnlockMutex(au_lock);
    if (o) mb_free(o);
    free(ob);                       /* only once the cart that was reading it is gone */
}

void sound_audio_quit(void) { sound_stop(); if (au_dev) SDL_CloseAudioDevice(au_dev); }

/* A cart carries COMPILED sound: the packer turns sfx.txt into sfx.bin and music.txt into music.bin, and
 * a cart holding the raw text plays nothing at all. Missing that is why the play button was silent even
 * after the cart began building correctly. */
static void play_text(const char *sfxtxt, const char *musictxt, const char *main)
{
    uint8_t *sbin = NULL, *mbin = NULL; size_t sl = 0, ml = 0; char tmp[256];
    if (mb_sfx_compile(sfxtxt, strlen(sfxtxt), &sbin, &sl, tmp, sizeof tmp) != 0) return;
    int nsfx = (int)(sl / MB_SFX_REC_BYTES);
    if (musictxt && mb_music_compile(musictxt, strlen(musictxt), nsfx, &mbin, &ml, tmp, sizeof tmp) != 0) {
        free(sbin); return;
    }

    mb_pack_file_t f[4];
    int n = 0;
    f[n].name = "main.lua"; f[n].data = (const uint8_t *)main; f[n].len = strlen(main); n++;
    if (sl) { f[n].name = "sfx.bin"; f[n].data = sbin; f[n].len = sl; n++; }
    if (ml) { f[n].name = "music.bin"; f[n].data = mbin; f[n].len = ml; n++; }
    static const char *META = "title: audition\nid: moonstudio-audition\n";
    f[n].name = "meta.txt"; f[n].data = (const uint8_t *)META; f[n].len = strlen(META); n++;

    uint8_t *blob = NULL; size_t blen = 0; char msg[256] = { 0 };
    int built = (mb_pack_build(f, n, &blob, &blen, msg, sizeof msg) == 0);
    free(sbin); free(mbin);
    if (!built) return;

    mb_host_t host; memset(&host, 0, sizeof host);
    host.audio_lock = lk; host.audio_unlock = ulk;
    mb_t *m = mb_new(&host);
    char err[256] = { 0 };
    if (!m || mb_load_cart(m, blob, blen, err, sizeof err) != 0) { if (m) mb_free(m); free(blob); return; }
    mb_tick(m, 0);
    SDL_LockMutex(au_lock);
    mb_t *old = au_cart; au_cart = m;
    uint8_t *oldb = au_blob; au_blob = blob;
    SDL_UnlockMutex(au_lock);
    if (old) mb_free(old);
    free(oldb);
    if (au_dev) SDL_PauseAudioDevice(au_dev, 0);
}

static void build_sfx_text(char *out, int cap, const sound_t *s)
{
    int k = snprintf(out, (size_t)cap, "sfx 0 inst=%d speed=%d", s->inst, s->speed > 0 ? s->speed : 6);
    if (s->loop_b > s->loop_a) k += snprintf(out + k, (size_t)(cap - k), " loop=%d-%d", s->loop_a, s->loop_b);
    snprintf(out + k, (size_t)(cap - k), "\n  %s\n", s->steps[0] ? s->steps : "-");
}

void sound_play(const sound_t *s, int loop)
{
    if (!s) return;
    build_sfx_text(au_text, sizeof au_text, s);
    step_t st[64];
    int n = steps_parse(s->steps, st, 64);
    au_len_ms = (Uint32)(n * (s->speed > 0 ? s->speed : 6) * 25 / 3) + 350;   /* a tick is about 8.3ms */
    au_started = SDL_GetTicks();
    au_loop = loop;
    play_text(au_text, NULL,
        "function _init() sfx(0) end\nfunction _update() end\nfunction _draw() cls(1) end\n");
}

/* Looping is done here rather than with the console's own loop, so the whole phrase repeats. */
void sound_tick(void)
{
    if (!au_loop || !au_cart) return;
    if (SDL_GetTicks() - au_started < au_len_ms) return;
    au_started = SDL_GetTicks();
    play_text(au_text, NULL,
        "function _init() sfx(0) end\nfunction _update() end\nfunction _draw() cls(1) end\n");
    au_loop = 1;
}

/* A song: every sound the project has, plus the pattern list, played by the console's own sequencer. */
void sound_play_song(const char *sfxtxt, const char *musictxt, int loop)
{
    au_loop = 0;                      /* the console loops music itself when the patterns say so */
    (void)loop;
    play_text(sfxtxt, musictxt,
        "function _init() music(0) end\nfunction _update() end\nfunction _draw() cls(1) end\n");
}

/* The same cart the play button builds, rendered to numbers instead of to a speaker. */
int sound_render_test(const sound_t *s, int *peak, int *loud, int *total)
{
    char txt[8192];
    build_sfx_text(txt, sizeof txt, s);
    uint8_t *sbin = NULL; size_t sl = 0; char tmp[256];
    if (mb_sfx_compile(txt, strlen(txt), &sbin, &sl, tmp, sizeof tmp) != 0) return 0;

    mb_pack_file_t f[3];
    static const char *MAIN = "function _init() sfx(0) end\nfunction _update() end\nfunction _draw() cls(1) end\n";
    static const char *META = "title: audition\nid: moonstudio-audition\n";
    f[0].name = "main.lua"; f[0].data = (const uint8_t *)MAIN; f[0].len = strlen(MAIN);
    f[1].name = "sfx.bin";  f[1].data = sbin; f[1].len = sl;
    f[2].name = "meta.txt"; f[2].data = (const uint8_t *)META; f[2].len = strlen(META);
    uint8_t *blob = NULL; size_t blen = 0; char msg[256] = { 0 };
    int built = (mb_pack_build(f, 3, &blob, &blen, msg, sizeof msg) == 0);
    free(sbin);
    if (!built) return 0;

    mb_t *m = mb_new(NULL);
    char err[256] = { 0 };
    if (!m || mb_load_cart(m, blob, blen, err, sizeof err) != 0) { if (m) mb_free(m); free(blob); return 0; }
    enum { N = 22050 };
    static int16_t buf[N];
    int p = 0, l = 0, per = MB_AUDIO_RATE / 60, at = 0;
    for (int fr = 0; fr < 60 && at + per <= N; fr++) {
        mb_tick(m, 0);
        mb_audio_render(m, buf + at, per);
        at += per;
    }
    for (int i = 0; i < at; i++) { int v = buf[i] < 0 ? -buf[i] : buf[i]; if (v > p) p = v; if (v > 64) l++; }
    *peak = p; *loud = l; *total = at;
    mb_free(m);
    free(blob);                     /* after the cart, never before: it was reading out of it */
    return 1;
}

int sound_playing(void) { return au_cart != NULL; }
int sound_looping(void) { return au_loop; }
