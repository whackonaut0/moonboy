#include "sound.h"
#include "mb_pack.h"
#include "mb_sound.h"
#include "mb_soundbank.h"
#include "moonboy.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

sound_t SND;
const char *const FX_NAME[FX_COUNT] = { "none", "slide", "vibrato", "drop", "fadein", "fadeout" };
static const char *const FLAGN[4] = { "play on", "loop starts here", "loop back", "stop here" };
static const char *const NOTEN[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };

int inst_count(void)
{
    const mb_soundbank_t *b = mb_soundbank_get();
    return b ? b->n_instruments : 0;
}

/* straight from the console's compiled bank: the editor cannot invent an instrument */
const char *inst_name(int n)
{
    const mb_soundbank_t *b = mb_soundbank_get();
    if (!b || n < 0 || n >= b->n_instruments || !b->inst[n].n_zones) return "(empty slot)";
    return b->inst[n].name;
}

void note_text(char *buf, int cap, int n)
{
    if (n < 0) snprintf(buf, (size_t)cap, "--");
    else snprintf(buf, (size_t)cap, "%s%d", NOTEN[n % 12], n / 12 - 1);
}

void sound_init(void)
{
    memset(&SND, 0, sizeof SND);
    for (int i = 0; i < MAXSFX; i++) { SND.sfx[i].speed = 6; SND.sfx[i].inst = 0; }
    for (int i = 0; i < MAXPATTERNS; i++) for (int l = 0; l < 4; l++) SND.pat[i].lane[l] = -1;
    SND.note_scroll = 36;                       /* open around C3 */
}

/* ---------------------------------------------------------------- audition */

static mb_t *au_cart;
static SDL_AudioDeviceID au_dev;
static SDL_mutex *au_lock;

static void lk(void *u)  { (void)u; if (au_lock) SDL_LockMutex(au_lock); }
static void ulk(void *u) { (void)u; if (au_lock) SDL_UnlockMutex(au_lock); }

static void au_cb(void *user, Uint8 *stream, int len)
{
    (void)user;
    int16_t *out = (int16_t *)stream;
    SDL_LockMutex(au_lock);
    if (au_cart) mb_audio_render(au_cart, out, len / 2);
    else memset(out, 0, (size_t)len);
    SDL_UnlockMutex(au_lock);
}

void sound_audio_init(void)
{
    au_lock = SDL_CreateMutex();
    SDL_AudioSpec want, have;
    memset(&want, 0, sizeof want);
    want.freq = MB_AUDIO_RATE; want.format = AUDIO_S16SYS; want.channels = 1;
    want.samples = 512; want.callback = au_cb;
    au_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
}

void sound_audio_quit(void)
{
    if (au_dev) SDL_CloseAudioDevice(au_dev);
    SDL_LockMutex(au_lock);
    if (au_cart) { mb_free(au_cart); au_cart = NULL; }
    SDL_UnlockMutex(au_lock);
    if (au_lock) SDL_DestroyMutex(au_lock);
}

void sound_stop(void)
{
    SDL_LockMutex(au_lock);
    mb_t *o = au_cart; au_cart = NULL;
    SDL_UnlockMutex(au_lock);
    if (o) mb_free(o);
}

/* one sfx, in the console's own sfx.txt syntax */
static int sfx_text(char *out, int cap, const sfx_t *s, int number)
{
    int k = snprintf(out, (size_t)cap, "sfx %d inst=%d speed=%d", number, s->inst, s->speed > 0 ? s->speed : 6);
    if (s->loop_b > s->loop_a) k += snprintf(out + k, (size_t)(cap - k), " loop=%d-%d", s->loop_a, s->loop_b);
    k += snprintf(out + k, (size_t)(cap - k), "\n  ");
    for (int i = 0; i < s->nsteps && k < cap - 32; i++) {
        const step_t *p = &s->step[i];
        if (p->note < 0) { k += snprintf(out + k, (size_t)(cap - k), "- "); continue; }
        char nb[8]; note_text(nb, sizeof nb, p->note);
        k += snprintf(out + k, (size_t)(cap - k), "%s:%d", nb, p->vol ? p->vol : 12);
        if (p->fx || p->tie) {
            k += snprintf(out + k, (size_t)(cap - k), ":");
            if (p->fx) k += snprintf(out + k, (size_t)(cap - k), "%s", FX_NAME[p->fx]);
            if (p->fx && p->tie) k += snprintf(out + k, (size_t)(cap - k), "+");
            if (p->tie) k += snprintf(out + k, (size_t)(cap - k), "tie");
        }
        k += snprintf(out + k, (size_t)(cap - k), " ");
    }
    k += snprintf(out + k, (size_t)(cap - k), "\n");
    return k;
}

static void play_cart(const char *sfxtxt, const char *musictxt, const char *main)
{
    mb_pack_file_t f[4];
    int n = 0;
    f[n].name = "main.lua"; f[n].data = (const uint8_t *)main; f[n].len = strlen(main); n++;
    f[n].name = "sfx.txt";  f[n].data = (const uint8_t *)sfxtxt; f[n].len = strlen(sfxtxt); n++;
    if (musictxt) { f[n].name = "music.txt"; f[n].data = (const uint8_t *)musictxt; f[n].len = strlen(musictxt); n++; }
    static const char *META = "title: audition\nid: apollo-audition\n";
    f[n].name = "meta.txt"; f[n].data = (const uint8_t *)META; f[n].len = strlen(META); n++;

    uint8_t *blob = NULL; size_t blen = 0; char msg[256] = { 0 };
    if (!mb_pack_build(f, n, &blob, &blen, msg, sizeof msg)) return;

    mb_host_t host; memset(&host, 0, sizeof host);
    host.audio_lock = lk; host.audio_unlock = ulk;
    mb_t *m = mb_new(&host);
    char err[256] = { 0 };
    if (!m || !mb_load_cart(m, blob, blen, err, sizeof err)) { if (m) mb_free(m); free(blob); return; }
    free(blob);
    mb_tick(m, 0);

    SDL_LockMutex(au_lock);
    mb_t *old = au_cart; au_cart = m;
    SDL_UnlockMutex(au_lock);
    if (old) mb_free(old);
    SDL_PauseAudioDevice(au_dev, 0);
}

void sfx_audition(int n)
{
    if (n < 0 || n >= MAXSFX) return;
    char txt[8192];
    sfx_text(txt, sizeof txt, &SND.sfx[n], 0);
    play_cart(txt, NULL,
        "function _init() sfx(0) end\nfunction _update() end\nfunction _draw() cls(1) end\n");
}

void pattern_audition(int n)
{
    if (n < 0 || n >= MAXPATTERNS) return;
    char sfxtxt[32768]; int k = 0;
    for (int i = 0; i < MAXSFX; i++)
        if (SND.sfx[i].used && k < (int)sizeof sfxtxt - 1024)
            k += sfx_text(sfxtxt + k, (int)sizeof sfxtxt - k, &SND.sfx[i], i);
    if (!k) return;
    char mus[256];
    const pattern_t *p = &SND.pat[n];
    int w = snprintf(mus, sizeof mus, "pattern 0:");
    for (int l = 0; l < 4; l++) {
        if (p->lane[l] >= 0) w += snprintf(mus + w, sizeof mus - w, " %d", p->lane[l]);
        else w += snprintf(mus + w, sizeof mus - w, " -");
    }
    snprintf(mus + w, sizeof mus - w, " stop\n");
    play_cart(sfxtxt, mus,
        "function _init() music(0) end\nfunction _update() end\nfunction _draw() cls(1) end\n");
}

/* ---------------------------------------------------------------- files */

int sound_write_files(const char *prefix)
{
    char path[640];
    snprintf(path, sizeof path, "%s.sfx.txt", prefix);
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    fputs("; Moonboy sound effects, written by Apollo. This is the console's own format.\n", f);
    for (int i = 0; i < MAXSFX; i++) {
        if (!SND.sfx[i].used) continue;
        if (SND.sfx[i].name[0]) fprintf(f, "; %s\n", SND.sfx[i].name);
        char txt[8192];
        sfx_text(txt, sizeof txt, &SND.sfx[i], i);
        fputs(txt, f);
    }
    fclose(f);

    snprintf(path, sizeof path, "%s.music.txt", prefix);
    f = fopen(path, "wb");
    if (!f) return 0;
    fputs("; Moonboy music, written by Apollo.\n", f);
    for (int i = 0; i < MAXPATTERNS; i++) {
        if (!SND.pat[i].used) continue;
        fprintf(f, "pattern %d:", i);
        for (int l = 0; l < 4; l++)
            if (SND.pat[i].lane[l] >= 0) fprintf(f, " %d", SND.pat[i].lane[l]);
            else fputs(" -", f);
        if (SND.pat[i].flag == 1) fputs(" loopstart", f);
        if (SND.pat[i].flag == 2) fputs(" loopend", f);
        if (SND.pat[i].flag == 3) fputs(" stop", f);
        fputc('\n', f);
    }
    fclose(f);
    return 1;
}

/* Apollo keeps its own copy in the project so names and step detail survive; the .txt files above are
 * what the packer eats. */
int sound_read_files(const char *prefix)
{
    char path[640];
    snprintf(path, sizeof path, "%s.snd", prefix);
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    char line[2048];
    int cur = -1;
    while (fgets(line, sizeof line, f)) {
        char *nl = strpbrk(line, "\r\n"); if (nl) *nl = 0;
        int n;
        if (sscanf(line, "sfx %d", &n) == 1 && n >= 0 && n < MAXSFX) {
            cur = n;
            sfx_t *s = &SND.sfx[n];
            memset(s, 0, sizeof *s);
            s->used = 1;
            char nm[28] = "";
            sscanf(line, "sfx %d inst %d speed %d loop %d %d name %27[^\n]",
                   &n, &s->inst, &s->speed, &s->loop_a, &s->loop_b, nm);
            snprintf(s->name, sizeof s->name, "%s", nm);
            continue;
        }
        if (!strncmp(line, "step ", 5) && cur >= 0) {
            sfx_t *s = &SND.sfx[cur];
            int note, vol, fx, tie;
            if (sscanf(line, "step %d %d %d %d", &note, &vol, &fx, &tie) == 4 && s->nsteps < MAXSTEPS) {
                step_t *p = &s->step[s->nsteps++];
                p->note = (short)note; p->vol = (unsigned char)vol;
                p->fx = (unsigned char)fx; p->tie = (unsigned char)tie;
            }
            continue;
        }
        int pn, a, b, c, d, fl;
        if (sscanf(line, "pattern %d %d %d %d %d %d", &pn, &a, &b, &c, &d, &fl) == 6 &&
            pn >= 0 && pn < MAXPATTERNS) {
            pattern_t *p = &SND.pat[pn];
            p->used = 1; p->lane[0] = a; p->lane[1] = b; p->lane[2] = c; p->lane[3] = d; p->flag = fl;
        }
    }
    fclose(f);
    return 1;
}

int sound_write_project(const char *prefix)
{
    char path[640];
    snprintf(path, sizeof path, "%s.snd", prefix);
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    for (int i = 0; i < MAXSFX; i++) {
        sfx_t *s = &SND.sfx[i];
        if (!s->used) continue;
        fprintf(f, "sfx %d inst %d speed %d loop %d %d name %s\n",
                i, s->inst, s->speed, s->loop_a, s->loop_b, s->name);
        for (int k = 0; k < s->nsteps; k++)
            fprintf(f, "step %d %d %d %d\n", s->step[k].note, s->step[k].vol, s->step[k].fx, s->step[k].tie);
    }
    for (int i = 0; i < MAXPATTERNS; i++) {
        pattern_t *p = &SND.pat[i];
        if (!p->used) continue;
        fprintf(f, "pattern %d %d %d %d %d %d\n", i, p->lane[0], p->lane[1], p->lane[2], p->lane[3], p->flag);
    }
    fclose(f);
    return 1;
}
