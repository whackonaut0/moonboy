/* Moonboy audio: every sound is a recorded instrument of the console's built-in bank (mb_soundbank.h), played by up to
 * MB_SVOICES sample voices. All integer-only so every platform produces bit-identical output. Mono, signed 16-bit,
 * MB_AUDIO_RATE Hz. Sound effects and music run on four lanes (MB_AUDIO_CHANNELS). */
#include <string.h>
#include "mb_internal.h"

#define VOL_MAX_Q8   (15 << 8)
#define RAMP_Q8      ((VOL_MAX_Q8 * 1000) / (MB_AUDIO_RATE * 3))    /* full-scale ramp in ~3 ms: no clicks */

static void sv_kill_all(mb_t *mb, int lane);          /* sampled-instrument voices, further down */
static void sv_reset(mb_t *mb);

#define MIX_DIV      4                                              /* every voice is divided by this before the sum, which is then clamped */

static void seq_reset(mb_t *mb)
{
    for (int i = 0; i < MB_AUDIO_CHANNELS; i++) { mb->sfxv[i].id = -1; mb->musv[i].id = -1; }
    mb->mus_pat = -1; mb->mus_ticks_left = 0; mb->mus_fade_dir = 0; mb->mus_mask = 15;
    mb->ctl_left = 1;                                   /* the first rendered sample runs the first sequencer tick */
}

void mb_audio_reset(mb_t *mb)
{
    sv_reset(mb);
    seq_reset(mb);
}

void mb_audio_silence(mb_t *mb, int ch)       /* stops sfx and instrument notes; music keeps playing (use mb_music_stop) */
{
    for (int i = 0; i < MB_AUDIO_CHANNELS; i++)
        if (ch < 0 || ch == i) mb->sfxv[i].id = -1;
    sv_kill_all(mb, ch);                                  /* instrument notes on that lane (ch < 0: on every lane, and inote() notes) */
}

/* ====================================================================================================================
 * Sound effects and music
 *
 * An sfx is up to 32 steps of one instrument. A step is 16 bits: pitch (6 bits, 0 = C1), 2 bits that are not used,
 * volume (4 bits, 0 = rest), effect (3 bits), tie (1 bit). Everything below is integer arithmetic.
 * ==================================================================================================================== */
static const int32_t pitch_q8[64] = {   /* frequency in Hz * 256 of MIDI notes 24 (C1) .. 87 (D#6) */
    8372, 8870, 9397, 9956, 10548, 11175, 11840, 12544,
    13290, 14080, 14917, 15804, 16744, 17740, 18795, 19912,
    21096, 22351, 23680, 25088, 26580, 28160, 29834, 31609,
    33488, 35479, 37589, 39824, 42192, 44701, 47359, 50175,
    53159, 56320, 59669, 63217, 66976, 70959, 75178, 79649,
    84385, 89402, 94719, 100351, 106318, 112640, 119338, 126434,
    133952, 141918, 150356, 159297, 168769, 178805, 189437, 200702,
    212636, 225280, 238676, 252868, 267905, 283835, 300713, 318594,
};

enum { FX_NONE, FX_SLIDE, FX_VIBRATO, FX_DROP, FX_FADEIN, FX_FADEOUT };      /* 6 and 7 are not used */

static const uint8_t *sfx_rec(const mb_t *mb, int n)       /* NULL for a number that is out of range or an empty slot (length 0) */
{
    if (n < 0 || n >= mb->n_sfx) return NULL;
    const uint8_t *r = mb->sfx_bank + (size_t)n * MB_SFX_REC_BYTES;
    return r[1] ? r : NULL;
}
static const uint8_t *pat_rec(const mb_t *mb, int n) { return (n >= 0 && n < mb->n_pat) ? mb->pat_bank + (size_t)n * MB_PATTERN_REC_BYTES : NULL; }
static int rec_speed(const uint8_t *r)  { return r[0] ? r[0] : 1; }
static int rec_length(const uint8_t *r) { return r[1] < 1 ? 1 : (r[1] > MB_SFX_STEPS ? MB_SFX_STEPS : r[1]); }
static int rec_step(const uint8_t *r, int i) { return r[5 + i * 2] | (r[6 + i * 2] << 8); }

void mb_audio_attach_banks(mb_t *mb)
{
    const mb_file_t *f;
    mb->sfx_bank = NULL; mb->n_sfx = 0; mb->pat_bank = NULL; mb->n_pat = 0;
    if ((f = mb_cart_find(mb, "sfx.bin")) && f->len >= MB_SFX_REC_BYTES) {
        mb->sfx_bank = f->data; mb->n_sfx = (int)(f->len / MB_SFX_REC_BYTES); if (mb->n_sfx > MB_NUM_SFX) mb->n_sfx = MB_NUM_SFX;
    }
    if ((f = mb_cart_find(mb, "music.bin")) && f->len >= MB_PATTERN_REC_BYTES) {
        mb->pat_bank = f->data; mb->n_pat = (int)(f->len / MB_PATTERN_REC_BYTES); if (mb->n_pat > MB_NUM_PATTERNS) mb->n_pat = MB_NUM_PATTERNS;
    }
}

typedef struct { int active, freq_q8, vol; int inst, midi, tie; uint32_t key; } voice_out_t;   /* play instrument inst of the bank */

/* Work out what a voice sounds like right now, then advance it by one tick. */
static void voice_tick(mb_t *mb, mb_voice_t *v, voice_out_t *o)
{
    o->active = 0;
    const uint8_t *r = v->id >= 0 ? sfx_rec(mb, v->id) : NULL;
    if (!r) { v->id = -1; return; }
    int speed = rec_speed(r), length = rec_length(r), st = rec_step(r, v->step);
    int pitch = st & 63, vol = (st >> 8) & 15, fx = (st >> 12) & 7, tie = (st >> 15) & 1;
    int inst = r[4] >= 128 ? r[4] - 128 : -1;                  /* type byte: 128 + n = instrument n (a smaller value is not valid: such an sfx is silent) */
    if (inst < 0) vol = 0;
    int32_t f = pitch_q8[pitch];
    int t = v->tick;
    if (fx == FX_SLIDE && v->prev_q8 > 0) f = v->prev_q8 + (int32_t)(((int64_t)(f - v->prev_q8) * (t + 1)) / speed);
    else if (fx == FX_VIBRATO) { int ph = (int)(v->age % 16); int tri = ph < 8 ? ph - 4 : 12 - ph; f += (int32_t)(((int64_t)f * tri) / 128); }
    else if (fx == FX_DROP) { int64_t g = (int64_t)f * (speed - t) / speed; f = g < 5120 ? 5120 : (int32_t)g; }
    else if (fx == FX_FADEIN) vol = vol * (t + 1) / speed;
    else if (fx == FX_FADEOUT) vol = vol * (speed - t) / speed;
    o->active = vol > 0; o->freq_q8 = f; o->vol = vol;
    o->inst = inst; o->midi = pitch + 24; o->tie = tie; o->key = v->note_id;
    /* advance */
    v->age++;
    if (++v->tick >= speed) {
        v->tick = 0;
        v->prev_q8 = pitch_q8[pitch];
        v->step++;
        v->note_id = ++mb->vserial;
        int ls = r[2], le = r[3];
        if (le > ls && v->step >= le) v->step = (uint8_t)ls;
        else if (v->step >= length) v->id = -1;
    }
}

static void voice_start(mb_t *mb, mb_voice_t *v, int id, int start_step)
{
    v->id = (int16_t)id; v->step = (uint8_t)start_step; v->tick = 0; v->age = 0; v->prev_q8 = 0; v->note_id = ++mb->vserial;
}

static uint32_t pattern_ticks(const mb_t *mb, const uint8_t *p)
{
    uint32_t best = 0;
    for (int c = 0; c < MB_AUDIO_CHANNELS; c++) {
        const uint8_t *r = p[c] == 0xFF ? NULL : sfx_rec(mb, p[c]);
        if (r) { uint32_t l = (uint32_t)rec_speed(r) * (uint32_t)rec_length(r); if (l > best) best = l; }
    }
    return best;
}

static int pattern_empty(const mb_t *mb, int n)
{
    const uint8_t *p = pat_rec(mb, n);
    if (!p) return 1;
    for (int c = 0; c < MB_AUDIO_CHANNELS; c++) if (p[c] != 0xFF && sfx_rec(mb, p[c])) return 0;
    return 1;
}

static void pattern_start(mb_t *mb, int n)
{
    const uint8_t *p = pat_rec(mb, n);
    mb->mus_pat = n;
    for (int c = 0; c < MB_AUDIO_CHANNELS; c++) {
        if (p[c] != 0xFF && sfx_rec(mb, p[c])) voice_start(mb, &mb->musv[c], p[c], 0); else mb->musv[c].id = -1;
    }
    mb->mus_ticks_left = pattern_ticks(mb, p);
    if (mb->mus_ticks_left == 0) mb->mus_ticks_left = 1;
}

static void music_halt(mb_t *mb)
{
    mb->mus_pat = -1; mb->mus_fade_dir = 0;
    for (int c = 0; c < MB_AUDIO_CHANNELS; c++) mb->musv[c].id = -1;
}

static void music_next(mb_t *mb)
{
    const uint8_t *p = pat_rec(mb, mb->mus_pat);
    int fl = p ? p[4] : 4, next = mb->mus_pat + 1;
    if (fl & 4) { music_halt(mb); return; }
    if (fl & 2) {                                              /* loop end: back to the last loop start, else where music() started */
        next = mb->mus_start;
        for (int q = mb->mus_pat; q >= 0; q--) { const uint8_t *pq = pat_rec(mb, q); if (pq && (pq[4] & 1)) { next = q; break; } }
    }
    if (next >= mb->n_pat || pattern_empty(mb, next)) { music_halt(mb); return; }
    pattern_start(mb, next);
}

void mb_sfx_play(mb_t *mb, int n, int ch, int start_step)
{
    const uint8_t *r = sfx_rec(mb, n);
    if (!r) return;
    if (start_step < 0) start_step = 0;
    if (start_step >= rec_length(r)) return;
    if (ch < 0 || ch >= MB_AUDIO_CHANNELS) {                  /* pick the lane that is least busy: free, then music only, then another sfx */
        int best = 0, best_score = 99;
        for (int c = 0; c < MB_AUDIO_CHANNELS; c++) {
            int score = (mb->sfxv[c].id >= 0 ? 2 : 0) + (mb->musv[c].id >= 0 ? 1 : 0);
            if (score < best_score) { best_score = score; best = c; }
        }
        ch = best;
    }
    voice_start(mb, &mb->sfxv[ch], n, start_step);
}

void mb_sfx_stop(mb_t *mb, int ch)
{
    for (int c = 0; c < MB_AUDIO_CHANNELS; c++) if (ch < 0 || ch == c) mb->sfxv[c].id = -1;
}

void mb_music_play(mb_t *mb, int pattern, int fade_ms, int mask)
{
    if (pattern_empty(mb, pattern)) return;
    mb->mus_mask = (uint8_t)(mask & 15); mb->mus_start = pattern;
    pattern_start(mb, pattern);
    if (fade_ms > 0) {
        mb->mus_fade_dir = 1; mb->mus_fade_pos = 0;
        mb->mus_fade_len = (uint32_t)(((int64_t)fade_ms * MB_AUDIO_RATE) / (1000 * MB_TICK_SAMPLES)); if (!mb->mus_fade_len) mb->mus_fade_len = 1;
    } else mb->mus_fade_dir = 0;
}

void mb_music_stop(mb_t *mb, int fade_ms)
{
    if (mb->mus_pat < 0) return;
    if (fade_ms <= 0) { music_halt(mb); return; }
    mb->mus_fade_len = (uint32_t)(((int64_t)fade_ms * MB_AUDIO_RATE) / (1000 * MB_TICK_SAMPLES)); if (!mb->mus_fade_len) mb->mus_fade_len = 1;
    mb->mus_fade_dir = -1; mb->mus_fade_pos = 0;
}

/* ====================================================================================================================
 * Sampled instruments
 *
 * The bank (mb_soundbank.h) is part of the console. A sampled voice plays one 8-bit sample, pitched by stepping through it
 * with linear interpolation, shaped by the instrument's attack / decay / sustain / release envelope (advanced once per
 * sequencer tick) and ramped over about 3 ms so nothing clicks. The four sequencer lanes (the lanes that
 * sfx and music use) each own one voice; inote() notes and notes that are ringing out use the rest of the pool.
 * ==================================================================================================================== */
enum { SV_OFF, SV_ATTACK, SV_DECAY, SV_SUSTAIN, SV_RELEASE };
#define ENV_MAX      65535u
#define SV_MAX_INC   (32u << 16)                                  /* never step more than 32 frames per output sample */

static const mb_soundbank_t *s_bank = &mb_soundbank;

void mb_soundbank_use(const mb_soundbank_t *b) { s_bank = b ? b : &mb_soundbank; }
const mb_soundbank_t *mb_soundbank_get(void)   { return s_bank; }

static int32_t midi_freq_q8(int midi)                             /* Hz * 256 of a MIDI note 0..127 */
{
    int sh = 0;
    if (midi < 0) midi = 0;
    if (midi > 127) midi = 127;
    while (midi < 24) { midi += 12; sh--; }
    while (midi > 87) { midi -= 12; sh++; }
    int32_t f = pitch_q8[midi - 24];
    return sh < 0 ? f >> -sh : f << sh;
}

static const mb_inst_t *bank_inst(int n)                          /* NULL for a number that is not an instrument of the bank */
{
    const mb_soundbank_t *b = s_bank;
    return (n >= 0 && n < b->n_instruments && b->inst[n].n_zones) ? &b->inst[n] : NULL;
}

static const mb_sample_t *bank_sample(const mb_inst_t *in, int midi)    /* NULL when no zone covers the key */
{
    const mb_soundbank_t *b = s_bank;
    if ((int)in->first_zone + in->n_zones > b->n_zones) return NULL;
    for (int z = 0; z < in->n_zones; z++) {
        const mb_zone_t *zn = &b->zone[in->first_zone + z];
        if (midi >= zn->lo && midi <= zn->hi) return zn->sample < b->n_samples ? &b->sample[zn->sample] : NULL;
    }
    return NULL;
}

static int sample_loops(const mb_sample_t *sm) { return sm->loop_end > sm->loop_start && sm->loop_end <= sm->length; }

static void sv_pitch(mb_svoice_t *s, int32_t f_q8)                /* f_q8 = wanted frequency, Hz * 256 */
{
    uint64_t inc = ((uint64_t)(f_q8 > 0 ? f_q8 : 0) * s->smp->rate << 16) / ((uint64_t)midi_freq_q8(s->smp->root) * MB_AUDIO_RATE);
    s->inc = inc > SV_MAX_INC ? SV_MAX_INC : (uint32_t)inc;
}

static void sv_target(mb_svoice_t *s)
{
    s->target = s->stage == SV_OFF ? 0 : (int32_t)(((uint32_t)s->amp_q8 * s->env) >> 16);
}

static void sv_enter_decay(mb_svoice_t *s)
{
    uint32_t sus_pct = s->inst->sustain > 100 ? 100u : s->inst->sustain;
    s->sus = sus_pct * ENV_MAX / 100u;
    if (s->inst->decay == 0 || s->env <= s->sus) { s->env = s->sus; s->stage = SV_SUSTAIN; return; }
    s->env_rate = (s->env - s->sus) / s->inst->decay;
    if (!s->env_rate) s->env_rate = 1;
    s->stage = SV_DECAY;
}

static void sv_note_off(mb_svoice_t *s)                           /* start the release (an MB_INST_ONESHOT sample ignores this) */
{
    if (!s->smp || s->stage == SV_OFF || s->stage == SV_RELEASE || (s->inst->flags & MB_INST_ONESHOT)) return;
    if (s->inst->release == 0 || s->env == 0) { s->env = 0; s->stage = SV_OFF; return; }
    s->env_rate = s->env / s->inst->release;
    if (!s->env_rate) s->env_rate = 1;
    s->stage = SV_RELEASE;
}

static void sv_kill(mb_svoice_t *s)                               /* stop within about 3 ms; the slot is freed when it is silent */
{
    if (!s->smp) return;
    s->stage = SV_OFF; s->env = 0; s->target = 0; s->owner = -1; s->hold = -1;
}

static void sv_tick(mb_svoice_t *s)                               /* once per sequencer tick */
{
    if (!s->smp) return;
    switch (s->stage) {
    case SV_ATTACK:  s->env += s->env_rate; if (s->env >= ENV_MAX) { s->env = ENV_MAX; sv_enter_decay(s); } break;
    case SV_DECAY:   if (s->env > s->sus + s->env_rate) s->env -= s->env_rate; else { s->env = s->sus; s->stage = SV_SUSTAIN; } break;
    case SV_RELEASE: if (s->env > s->env_rate) s->env -= s->env_rate; else { s->env = 0; s->stage = SV_OFF; } break;
    default: break;
    }
    if (s->env == 0 && s->stage != SV_ATTACK) s->stage = SV_OFF;
    sv_target(s);
}

static void sv_reset(mb_t *mb)
{
    memset(mb->sv, 0, sizeof mb->sv);
    for (int c = 0; c < MB_AUDIO_CHANNELS; c++) { mb->lane[c].src = 0; mb->lane[c].inst = -1; mb->lane[c].key = 0; mb->lane[c].sv = -1; }
    mb->vserial = 0;
}

static void sv_kill_all(mb_t *mb, int lane)                       /* lane < 0: every lane and every inote() note */
{
    for (int c = 0; c < MB_AUDIO_CHANNELS; c++) {
        if (lane >= 0 && lane != c) continue;
        int i = mb->lane[c].sv;
        if (i >= 0 && mb->sv[i].owner == c) sv_kill(&mb->sv[i]);
        mb->lane[c].sv = -1; mb->lane[c].key = 0;              /* if music still wants a note on this lane it starts again at the next tick */
    }
    if (lane < 0) for (int i = 0; i < MB_SVOICES; i++) sv_kill(&mb->sv[i]);
}

static int sv_alloc(mb_t *mb)                                     /* a free slot, else the least valuable one */
{
    int best = 0; uint64_t best_score = ~(uint64_t)0;
    for (int i = 0; i < MB_SVOICES; i++) {
        const mb_svoice_t *s = &mb->sv[i];
        if (!s->smp) { best = i; best_score = 0; memset(&mb->sv[i], 0, sizeof mb->sv[i]); break; }
        uint64_t score = s->stage == SV_OFF ? (uint64_t)s->cur                              /* already fading out: quietest first */
                       : ((s->owner < 0 ? 1ull : 2ull) << 40) + s->serial;                   /* then the oldest inote(), then the oldest lane voice */
        if (score < best_score) { best_score = score; best = i; }
    }
    mb_svoice_t *v = &mb->sv[best];
    if (v->smp) {
        if (v->owner >= 0 && mb->lane[v->owner].sv == best) mb->lane[v->owner].sv = -1;
        int32_t keep = v->cur;                                                              /* stolen while sounding: keep its level so the ramp has no jump */
        memset(v, 0, sizeof *v); v->cur = keep;
    }
    return best;
}

static void sv_trigger(mb_t *mb, mb_svoice_t *s, const mb_inst_t *in, const mb_sample_t *sm)
{
    s->smp = sm; s->inst = in; s->pos = 0; s->serial = ++mb->vserial; s->hold = -1; s->owner = -1;
    if (in->attack == 0) { s->env = ENV_MAX; sv_enter_decay(s); }
    else { s->env = 0; s->env_rate = ENV_MAX / in->attack; if (!s->env_rate) s->env_rate = 1; s->stage = SV_ATTACK; }
}

static mb_svoice_t *lane_voice(mb_t *mb, int c)
{
    int i = mb->lane[c].sv;
    if (i < 0) return NULL;
    mb_svoice_t *s = &mb->sv[i];
    return (s->smp && s->owner == c) ? s : NULL;
}

static void lane_off(mb_t *mb, int c)                             /* nothing wants an instrument note on this lane right now */
{
    mb_svoice_t *s = lane_voice(mb, c);
    if (s) sv_note_off(s);
}

/* The lane's sfx or music voice currently asks for instrument note o (src: 1 sfx, 2 music; gain: music fade, Q8). */
static void lane_note(mb_t *mb, int c, const voice_out_t *o, int src, int gain)
{
    mb_lane_t *ln = &mb->lane[c];
    const mb_inst_t *in = bank_inst(o->inst);
    if (!in) { lane_off(mb, c); return; }                         /* a cart from a different bank: stay silent rather than guess */
    mb_svoice_t *s = lane_voice(mb, c);
    int same = ln->src == src && ln->inst == o->inst;
    if (!(same && ln->key == o->key)) {                           /* a new step has started: a new note, unless it is tied to the sounding one */
        int tied = o->tie && same && s && s->stage != SV_OFF && s->stage != SV_RELEASE;
        ln->src = (uint8_t)src; ln->inst = (int16_t)o->inst; ln->key = o->key;
        if (!tied) {
            if (s) { sv_kill(s); ln->sv = -1; s = NULL; }         /* the old note ramps out in the background while the new one starts */
            const mb_sample_t *sm = bank_sample(in, o->midi);
            if (sm) {
                int i = sv_alloc(mb);
                s = &mb->sv[i]; sv_trigger(mb, s, in, sm); s->owner = (int8_t)c; ln->sv = (int8_t)i;
            }
        }
    }
    s = lane_voice(mb, c);
    if (s) { sv_pitch(s, o->freq_q8); s->amp_q8 = o->vol * gain; }
}

int mb_audio_inote(mb_t *mb, int inst, int midi, int frames, int vol)
{
    const mb_inst_t *in = bank_inst(inst);
    if (!in || midi < 0 || midi > 127) return -1;
    const mb_sample_t *sm = bank_sample(in, midi);
    if (!sm) return -1;
    if (vol < 0) vol = 0;
    if (vol > 15) vol = 15;
    if (frames < 1) frames = 1;
    mb_svoice_t *s = &mb->sv[sv_alloc(mb)];
    sv_trigger(mb, s, in, sm);
    s->hold = frames; s->amp_q8 = vol << 8;
    sv_pitch(s, midi_freq_q8(midi)); sv_target(s);
    return 0;
}

static int32_t sv_sample(mb_svoice_t *s)                          /* next output sample of one voice, already scaled for mixing */
{
    if (s->cur < s->target) { s->cur += RAMP_Q8; if (s->cur > s->target) s->cur = s->target; }
    else if (s->cur > s->target) { s->cur -= RAMP_Q8; if (s->cur < s->target) s->cur = s->target; }
    if (s->stage == SV_OFF && s->cur == 0) { s->smp = NULL; return 0; }
    const mb_sample_t *sm = s->smp;
    int looped = sample_loops(sm);
    uint32_t i0 = s->pos >> 16, i1 = i0 + 1;
    int32_t fr = (int32_t)(s->pos & 0xFFFFu);
    if (looped) { if (i1 >= sm->loop_end) i1 = sm->loop_start + (i1 - sm->loop_end); }
    else if (i1 >= sm->length) i1 = i0;
    int32_t a = sm->data[i0], b = sm->data[i1];
    int32_t v = (a + (b - a) * fr / 65536) * 256;                 /* -32512..32512 */
    int32_t out = ((v * s->cur) / VOL_MAX_Q8) / MIX_DIV;
    uint64_t np = (uint64_t)s->pos + s->inc;
    if (looped) {
        uint64_t le = (uint64_t)sm->loop_end << 16, span = (uint64_t)(sm->loop_end - sm->loop_start) << 16;
        if (np >= le) { np -= span; if (np >= le) np = le - span + (np - le) % span; }
    } else if (np >= ((uint64_t)sm->length << 16)) {               /* a sample that is not looped has played to its end: free the voice */
        s->smp = NULL; s->cur = 0; s->target = 0; s->stage = SV_OFF;
        return out;
    }
    s->pos = (uint32_t)np;
    return out;
}

/* One sequencer tick (every MB_TICK_SAMPLES samples), called from the render loop with the audio lock held. */
static void seq_tick(mb_t *mb)
{
    int gain = 256;                                           /* music fade, Q8 */
    if (mb->mus_fade_dir) {
        mb->mus_fade_pos++;
        if (mb->mus_fade_pos >= mb->mus_fade_len) { if (mb->mus_fade_dir < 0) { music_halt(mb); gain = 0; } else mb->mus_fade_dir = 0; }
        else gain = (int)((mb->mus_fade_dir > 0 ? mb->mus_fade_pos : mb->mus_fade_len - mb->mus_fade_pos) * 256 / mb->mus_fade_len);
    }
    voice_out_t so[MB_AUDIO_CHANNELS], mo[MB_AUDIO_CHANNELS];
    for (int c = 0; c < MB_AUDIO_CHANNELS; c++) {
        voice_tick(mb, &mb->sfxv[c], &so[c]);
        if (mb->mus_pat >= 0) voice_tick(mb, &mb->musv[c], &mo[c]); else mo[c].active = 0;
    }
    if (mb->mus_pat >= 0 && --mb->mus_ticks_left == 0) music_next(mb);
    for (int c = 0; c < MB_AUDIO_CHANNELS; c++) {
        const voice_out_t *o = NULL; int g = 256, src = 0;
        int sfx_on = mb->sfxv[c].id >= 0 || so[c].active;        /* a playing sfx also mutes music on its lane during rests */
        if (so[c].active) { o = &so[c]; src = 1; }
        else if (!sfx_on && ((mb->mus_mask >> c) & 1) && mo[c].active) { o = &mo[c]; g = gain; src = 2; }
        if (o) lane_note(mb, c, o, src, g); else lane_off(mb, c);
    }
    for (int i = 0; i < MB_SVOICES; i++) sv_tick(&mb->sv[i]);
}

/* Called once per game frame from the game thread (host lock held by caller). */
void mb_audio_frame_tick(mb_t *mb)
{
    for (int i = 0; i < MB_SVOICES; i++) {                      /* inote() notes end after their number of frames */
        mb_svoice_t *s = &mb->sv[i];
        if (s->smp && s->hold >= 0 && --s->hold <= 0) { s->hold = -1; sv_note_off(s); }
    }
}

void mb_audio_render(mb_t *mb, int16_t *out, int n)
{
    if (mb->host.audio_lock) mb->host.audio_lock(mb->host.user);
    for (int s = 0; s < n; s++) {
        if (--mb->ctl_left <= 0) { mb->ctl_left += MB_TICK_SAMPLES; seq_tick(mb); }
        int32_t acc = 0;
        for (int i = 0; i < MB_SVOICES; i++) if (mb->sv[i].smp) acc += sv_sample(&mb->sv[i]);
        if (acc > 32767) { acc = 32767; }
        if (acc < -32768) { acc = -32768; }
        out[s] = (int16_t)acc;
    }
    if (mb->host.audio_unlock) mb->host.audio_unlock(mb->host.user);
}
