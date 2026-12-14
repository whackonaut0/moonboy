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
