/* A soundfont carried by a cart, read straight out of the cart's own bytes.
 *
 * The console used to hold a general instrument bank of its own - forty-eight instruments, a
 * megabyte of flash - and every game picked from it. It now holds only what its own menus need, and
 * a game brings its own samples. This is how they arrive.
 *
 * Nothing is copied. A cart is already loaded whole and the engine already points straight into
 * that blob for every other file it holds, so a soundfont inside it costs exactly its own bytes and
 * not one more. That is the whole reason this is a few hundred lines of pointer arithmetic rather
 * than a streaming loader with a ring buffer: there is nothing to stream from, the samples are
 * already in memory.
 *
 * The file is "MBSF" and then four counts and four offsets into the same blob. Offsets rather than
 * pointers, because the thing is written on a PC and read on a console, and a pointer written on
 * one is meaningless on the other. Everything is little-endian, like the rest of the cart.
 *
 * A sample row is 14 bytes: pcm offset u32, length u16, loop start u16, loop end u16, rate u16,
 * root u8, pad u8. Root sat at byte 11 in the first draft of this, which is the high byte of the
 * rate - the generator's own width check is what caught it.
 *
 *   magic   "MBSF"                           4
 *   version u16                              2    1 today
 *   pad     u16                              2
 *   counts  u16 insts, zones, samples, pad   8
 *   offsets u32 inst, zone, sample, pcm     16    from the start of this file
 *   names   u32 off, u32 len                 8    one block of NUL-separated instrument names
 *                                           ---
 *                                            40
 *
 * Then, at those offsets: the instrument table, the zone table, the sample table, and the PCM. The
 * tables are stored flat, each field at a fixed width, and are copied into host structs at load -
 * a few kilobytes - while the PCM, which is all of the size, is pointed at where it lies.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "mb_soundbank.h"

#define BLOB_HDR     40
#define BLOB_MAGIC   "MBSF"
#define BLOB_VERSION 1

/* On the wire: 12 bytes an instrument, 5 a zone, 12 a sample. Fixed, so that a cart built by one
 * version of the tools is readable by another that has not changed this file. */
#define W_INST   12
#define W_ZONE    5
#define W_SAMPLE 14

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int fail(char *err, size_t cap, const char *msg)
{
    if (err && cap) snprintf(err, cap, "%s", msg);
    return 0;
}

/* Everything the loaded bank owns, so that freeing it is one call and cannot miss a piece. */
typedef struct {
    mb_soundbank_t bank;
    mb_inst_t   *inst;
    mb_zone_t   *zone;
    mb_sample_t *sample;
    char        *names;
} bankblob_t;

void mb_bankblob_free(void *handle)
{
    bankblob_t *b = (bankblob_t *)handle;
    if (!b) return;
    free(b->inst); free(b->zone); free(b->sample); free(b->names);
    free(b);
}

/* Reads a soundfont out of `data`, which must stay put and unchanged for as long as the bank is in
 * use - it is the cart's own memory and the PCM is read from it directly. Returns a handle to pass
 * to mb_bankblob_free, or NULL with a reason in `err`. */
void *mb_bankblob_open(const uint8_t *data, size_t len, const mb_soundbank_t **out,
                       char *err, size_t errcap)
{
    if (!data || len < BLOB_HDR) { fail(err, errcap, "the soundfont is too short to be one"); return NULL; }
    if (memcmp(data, BLOB_MAGIC, 4) != 0) { fail(err, errcap, "that file is not a Moonboy soundfont"); return NULL; }
    unsigned ver = rd16(data + 4);
    if (ver != BLOB_VERSION) {
        if (err && errcap) snprintf(err, errcap,
            "this soundfont is version %u and this console reads version %d", ver, BLOB_VERSION);
        return NULL;
    }
    int ni = rd16(data + 8), nz = rd16(data + 10), ns = rd16(data + 12);
    uint32_t off_i = rd32(data + 16), off_z = rd32(data + 20);
    uint32_t off_s = rd32(data + 24), off_p = rd32(data + 28);
    uint32_t off_n = rd32(data + 32), len_n = rd32(data + 36);

    if (ni <= 0 || ni > MB_BANK_MAX_INSTRUMENTS) return fail(err, errcap, "the soundfont has an impossible number of instruments"), NULL;
    if (nz <  0 || nz > MB_BANK_MAX_ZONES)       return fail(err, errcap, "the soundfont has an impossible number of zones"), NULL;
    if (ns <  0 || ns > MB_BANK_MAX_SAMPLES)     return fail(err, errcap, "the soundfont has an impossible number of samples"), NULL;

    /* Every table has to lie inside the file. A cart is somebody else's bytes: it may be truncated,
     * it may be corrupt, and it may be hostile, and none of those may be allowed to read past the
     * end of the blob. */
    if ((uint64_t)off_i + (uint64_t)ni * W_INST   > len) return fail(err, errcap, "the soundfont's instrument table runs past the end of the file"), NULL;
    if ((uint64_t)off_z + (uint64_t)nz * W_ZONE   > len) return fail(err, errcap, "the soundfont's zone table runs past the end of the file"), NULL;
    if ((uint64_t)off_s + (uint64_t)ns * W_SAMPLE > len) return fail(err, errcap, "the soundfont's sample table runs past the end of the file"), NULL;
    if ((uint64_t)off_n + (uint64_t)len_n         > len) return fail(err, errcap, "the soundfont's names run past the end of the file"), NULL;
    if (off_p > len)                                     return fail(err, errcap, "the soundfont's sound data starts past the end of the file"), NULL;

    bankblob_t *b = (bankblob_t *)calloc(1, sizeof *b);
    if (!b) return fail(err, errcap, "not enough memory to read the soundfont"), NULL;
    b->inst   = (mb_inst_t   *)calloc((size_t)(ni ? ni : 1), sizeof *b->inst);
    b->zone   = (mb_zone_t   *)calloc((size_t)(nz ? nz : 1), sizeof *b->zone);
    b->sample = (mb_sample_t *)calloc((size_t)(ns ? ns : 1), sizeof *b->sample);
    b->names  = (char *)calloc((size_t)len_n + 1, 1);
    if (!b->inst || !b->zone || !b->sample || !b->names) {
        mb_bankblob_free(b); return fail(err, errcap, "not enough memory to read the soundfont"), NULL;
    }
    if (len_n) memcpy(b->names, data + off_n, len_n);

    /* Samples first: a zone is only valid if the sample it names is. */
    for (int i = 0; i < ns; i++) {
        const uint8_t *p = data + off_s + (size_t)i * W_SAMPLE;
        uint32_t pcm_off = rd32(p);
        uint16_t length  = rd16(p + 4);
        uint16_t ls      = rd16(p + 6);
        uint16_t le      = rd16(p + 8);
        uint16_t rate    = rd16(p + 10) ? rd16(p + 10) : 22050;
        uint8_t  root    = p[12];
        /* The PCM of this sample has to lie inside the file too, and a loop has to lie inside the
         * sample: a loop end past the end of its own sample reads whatever follows it in the cart,
         * forever, at full volume. */
        if ((uint64_t)off_p + pcm_off + length > len) {
            mb_bankblob_free(b); return fail(err, errcap, "a sound in the soundfont runs past the end of the file"), NULL;
        }
        if (le > length || ls > le) {
            mb_bankblob_free(b); return fail(err, errcap, "a sound in the soundfont loops outside itself"), NULL;
        }
        b->sample[i].data       = (const int8_t *)(data + off_p + pcm_off);
        b->sample[i].length     = length;
        b->sample[i].loop_start = ls;
        b->sample[i].loop_end   = le;
        b->sample[i].rate       = rate;
        b->sample[i].root       = root;
    }
    for (int i = 0; i < nz; i++) {
        const uint8_t *p = data + off_z + (size_t)i * W_ZONE;
        uint16_t smp = rd16(p + 2);
        if (smp >= (uint16_t)ns) {
            mb_bankblob_free(b); return fail(err, errcap, "a zone in the soundfont names a sound that is not in it"), NULL;
        }
        b->zone[i].lo = p[0]; b->zone[i].hi = p[1]; b->zone[i].sample = smp;
    }
    size_t npos = 0;
    for (int i = 0; i < ni; i++) {
        const uint8_t *p = data + off_i + (size_t)i * W_INST;
        uint16_t first = rd16(p);
        uint8_t  n     = p[2];
        if (n && (uint32_t)first + n > (uint32_t)nz) {
            mb_bankblob_free(b); return fail(err, errcap, "an instrument in the soundfont names zones that are not in it"), NULL;
        }
        b->inst[i].first_zone = first;
        b->inst[i].n_zones    = n;
        b->inst[i].attack     = p[3];
        b->inst[i].decay      = p[4];
        b->inst[i].sustain    = p[5] > 100 ? 100 : p[5];
        b->inst[i].release    = p[6];
        b->inst[i].flags      = p[7];
        /* Names are one block of NUL-separated strings, walked in order. An instrument with no name
         * left is given the empty one, which is also what an unused slot has. */
        b->inst[i].name = b->names + (npos <= len_n ? npos : len_n);
        while (npos < len_n && b->names[npos]) npos++;
        if (npos < len_n) npos++;
    }

    b->bank.n_instruments = ni;
    b->bank.n_zones       = nz;
    b->bank.n_samples     = ns;
    b->bank.inst          = b->inst;
    b->bank.zone          = b->zone;
    b->bank.sample        = b->sample;
    if (out) *out = &b->bank;
    return b;
}

/* ---------------------------------------------------------------- trimming on export */

static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

uint8_t *mb_banktrim(const uint8_t *src, size_t len, const int *instruments, int n,
                     size_t *out_len, char *err, size_t errcap)
{
    if (out_len) *out_len = 0;
    if (!src || len < BLOB_HDR) { fail(err, errcap, "the soundfont is too short to be one"); return NULL; }
    if (memcmp(src, BLOB_MAGIC, 4) != 0) { fail(err, errcap, "that file is not a Moonboy soundfont"); return NULL; }
    if (rd16(src + 4) != BLOB_VERSION) { fail(err, errcap, "this soundfont is not version 1"); return NULL; }
    int ni = rd16(src + 8), nz = rd16(src + 10), ns = rd16(src + 12);
    uint32_t off_i = rd32(src + 16), off_z = rd32(src + 20);
    uint32_t off_s = rd32(src + 24), off_p = rd32(src + 28);
    uint32_t off_n = rd32(src + 32), len_n = rd32(src + 36);
    if (ni <= 0 || ni > MB_BANK_MAX_INSTRUMENTS) { fail(err, errcap, "the soundfont has an impossible number of instruments"); return NULL; }
    if (nz < 0 || nz > MB_BANK_MAX_ZONES) { fail(err, errcap, "the soundfont has an impossible number of zones"); return NULL; }
    if (ns < 0 || ns > MB_BANK_MAX_SAMPLES) { fail(err, errcap, "the soundfont has an impossible number of samples"); return NULL; }
    if ((uint64_t)off_i + (uint64_t)ni * W_INST > len ||
        (uint64_t)off_z + (uint64_t)nz * W_ZONE > len ||
        (uint64_t)off_s + (uint64_t)ns * W_SAMPLE > len ||
        (uint64_t)off_n + (uint64_t)len_n > len || off_p > len) {
        fail(err, errcap, "the soundfont's tables run past the end of the file"); return NULL;
    }

    uint8_t keep[MB_BANK_MAX_INSTRUMENTS];
    memset(keep, 0, sizeof keep);
    int max_kept = -1;
    for (int k = 0; k < n; k++) {
        int id = instruments ? instruments[k] : -1;
        if (id < 0 || id >= ni) {
            if (err && errcap) snprintf(err, errcap, "instrument %d is not in the soundfont", id);
            return NULL;
        }
        keep[id] = 1;
        if (id > max_kept) max_kept = id;
    }
    if (max_kept < 0) { fail(err, errcap, "no instruments were selected"); return NULL; }
    int oni = max_kept + 1;

    /* First pass: count zones, discover samples in first-use order, and validate the source the
     * same way mb_bankblob_open does. */
    int smp_map[MB_BANK_MAX_SAMPLES];
    for (int i = 0; i < ns; i++) smp_map[i] = -1;
    int ons = 0, onz = 0;
    for (int slot = 0; slot < oni; slot++) {
        if (!keep[slot]) continue;
        const uint8_t *ip = src + off_i + (size_t)slot * W_INST;
        uint16_t first = rd16(ip);
        uint8_t cnt = ip[2];
        if (cnt && (uint32_t)first + cnt > (uint32_t)nz) {
            fail(err, errcap, "an instrument in the soundfont names zones that are not in it"); return NULL;
        }
        for (int z = 0; z < cnt; z++) {
            const uint8_t *zp = src + off_z + (size_t)(first + z) * W_ZONE;
            uint16_t sm = rd16(zp + 2);
            if (sm >= (uint16_t)ns) {
                fail(err, errcap, "a zone in the soundfont names a sound that is not in it"); return NULL;
            }
            if (smp_map[sm] < 0) smp_map[sm] = ons++;
            onz++;
        }
    }
    /* Validate the used samples and total the PCM. */
    size_t pcm_bytes = 0;
    for (int si = 0; si < ns; si++) {
        if (smp_map[si] < 0) continue;
        const uint8_t *sp = src + off_s + (size_t)si * W_SAMPLE;
        uint32_t pcm_off = rd32(sp);
        uint16_t length = rd16(sp + 4), ls = rd16(sp + 6), le = rd16(sp + 8);
        if ((uint64_t)off_p + pcm_off + length > len) {
            fail(err, errcap, "a sound in the soundfont runs past the end of the file"); return NULL;
        }
        if (le > length || ls > le) {
            fail(err, errcap, "a sound in the soundfont loops outside itself"); return NULL;
        }
        pcm_bytes += length;
    }

    /* Names, kept in slot order; an empty slot gets an empty name (one NUL byte). */
    size_t names_len = 0;
    size_t npos = 0;
    for (int slot = 0; slot < oni; slot++) {
        const uint8_t *nm = src + off_n + (npos <= len_n ? npos : len_n);
        size_t avail = npos <= len_n ? len_n - npos : 0;
        size_t sl = 0; while (sl < avail && nm[sl]) sl++;
        if (keep[slot]) names_len += sl;
        names_len += 1;                                  /* the NUL, for kept and empty slots alike */
        npos += sl + (sl < avail ? 1 : 0);
    }

    size_t off_i2 = BLOB_HDR;
    size_t off_z2 = off_i2 + (size_t)oni * W_INST;
    size_t off_s2 = off_z2 + (size_t)onz * W_ZONE;
    size_t off_n2 = off_s2 + (size_t)ons * W_SAMPLE;
    size_t off_p2 = off_n2 + names_len;
    size_t total = off_p2 + pcm_bytes;
    uint8_t *out = (uint8_t *)calloc(1, total ? total : 1);
    if (!out) { fail(err, errcap, "not enough memory to trim the soundfont"); return NULL; }

    memcpy(out, BLOB_MAGIC, 4);
    wr16(out + 4, (uint16_t)BLOB_VERSION);
    wr16(out + 6, 0);
    wr16(out + 8, (uint16_t)oni);
    wr16(out + 10, (uint16_t)onz);
    wr16(out + 12, (uint16_t)ons);
    wr16(out + 14, 0);
    wr32(out + 16, (uint32_t)off_i2);
    wr32(out + 20, (uint32_t)off_z2);
    wr32(out + 24, (uint32_t)off_s2);
    wr32(out + 28, (uint32_t)off_p2);
    wr32(out + 32, (uint32_t)off_n2);
    wr32(out + 36, (uint32_t)names_len);

    /* Second pass: write the instrument table, zone table, and PCM offsets. */
    int out_zone = 0;
    size_t pcm_at = 0;
    uint32_t new_pcm[MB_BANK_MAX_SAMPLES];
    for (int i = 0; i < ns; i++) new_pcm[i] = 0;
    int sample_order[MB_BANK_MAX_SAMPLES];
    memset(sample_order, 0, sizeof sample_order);
    for (int si = 0; si < ns; si++) if (smp_map[si] >= 0) sample_order[smp_map[si]] = si;

    for (int slot = 0; slot < oni; slot++) {
        uint8_t *op = out + off_i2 + (size_t)slot * W_INST;
        if (!keep[slot]) continue;                       /* empty instrument: 12 zero bytes */
        const uint8_t *ip = src + off_i + (size_t)slot * W_INST;
        uint16_t first = rd16(ip);
        uint8_t cnt = ip[2];
        wr16(op + 0, (uint16_t)out_zone);
        op[2] = cnt;
        op[3] = ip[3]; op[4] = ip[4]; op[5] = ip[5]; op[6] = ip[6]; op[7] = ip[7];
        for (int z = 0; z < cnt; z++) {
            const uint8_t *zp = src + off_z + (size_t)(first + z) * W_ZONE;
            uint8_t *oz = out + off_z2 + (size_t)out_zone * W_ZONE;
            uint16_t sm = rd16(zp + 2);
            oz[0] = zp[0]; oz[1] = zp[1];
            wr16(oz + 2, (uint16_t)smp_map[sm]);
            oz[4] = 0;
            out_zone++;
        }
    }
    for (int oi = 0; oi < ons; oi++) {
        int si = sample_order[oi];
        const uint8_t *sp = src + off_s + (size_t)si * W_SAMPLE;
        uint8_t *osp = out + off_s2 + (size_t)oi * W_SAMPLE;
        new_pcm[oi] = (uint32_t)pcm_at;
        wr32(osp + 0, new_pcm[oi]);
        wr16(osp + 4, rd16(sp + 4));
        wr16(osp + 6, rd16(sp + 6));
        wr16(osp + 8, rd16(sp + 8));
        wr16(osp + 10, rd16(sp + 10));
        osp[12] = sp[12];
        osp[13] = 0;
        memcpy(out + off_p2 + pcm_at, src + off_p + rd32(sp), rd16(sp + 4));
        pcm_at += rd16(sp + 4);
    }
    /* Names again, in slot order. Empty slots contribute their single NUL. */
    size_t no = off_n2, nsrc = 0;
    for (int slot = 0; slot < oni; slot++) {
        const uint8_t *nm = src + off_n + (nsrc <= len_n ? nsrc : len_n);
        size_t avail = nsrc <= len_n ? len_n - nsrc : 0;
        size_t sl = 0; while (sl < avail && nm[sl]) sl++;
        if (keep[slot]) { memcpy(out + no, nm, sl); no += sl; }
        out[no++] = 0;
        nsrc += sl + (sl < avail ? 1 : 0);
    }
    if (out_len) *out_len = total;
    return out;
}
