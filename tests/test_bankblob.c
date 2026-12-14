/* A soundfont a cart carries has to come back out of the cart's bytes exactly as it went in, and a
 * malformed one has to be refused rather than read past the end of somebody else's memory.
 *
 * The console holds a cart whole and the engine points straight into it, so this file is the only
 * thing standing between a corrupt or hostile cart and a read off the end of the blob. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mb_soundbank.h"

static int g_fail, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { printf("  FAIL " __VA_ARGS__); printf("\n"); g_fail++; } } while (0)

static unsigned char *slurp(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long len = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = malloc((size_t)len);
    if (!b || fread(b, 1, (size_t)len, f) != (size_t)len) { free(b); fclose(f); return NULL; }
    fclose(f); *n = (size_t)len; return b;
}

int main(int argc, char **argv)
{
    if (argc < 2) { puts("usage: test_bankblob FILE.mbsf"); return 2; }
    size_t n = 0;
    unsigned char *blob = slurp(argv[1], &n);
    if (!blob) { printf("could not read %s\n", argv[1]); return 2; }

    char err[256] = "";
    const mb_soundbank_t *bk = NULL;
    void *h = mb_bankblob_open(blob, n, &bk, err, sizeof err);
    CHECK(h != NULL, "a good soundfont was refused: %s", err);
    if (!h) { free(blob); return 1; }

    CHECK(bk->n_instruments > 0, "it came back with no instruments");
    CHECK(bk->n_samples > 0, "it came back with no samples");

    /* Every instrument that claims zones must have them, every zone must name a sample that is
     * there, and every sample must lie inside the file. If any of that is wrong the mixer reads
     * somebody else's memory at full volume. */
    int named = 0, zoned = 0;
    for (int i = 0; i < bk->n_instruments; i++) {
        const mb_inst_t *in = &bk->inst[i];
        if (!in->n_zones) continue;
        zoned++;
        if (in->name && in->name[0]) named++;
        CHECK((int)in->first_zone + in->n_zones <= bk->n_zones,
              "instrument %d points at zones past the end", i);
        for (int z = 0; z < in->n_zones; z++) {
            const mb_zone_t *zo = &bk->zone[in->first_zone + z];
            CHECK(zo->sample < bk->n_samples, "instrument %d zone %d names sample %d of %d",
                  i, z, zo->sample, bk->n_samples);
            const mb_sample_t *s = &bk->sample[zo->sample];
            CHECK(s->data >= (const int8_t *)blob && s->data + s->length <= (const int8_t *)blob + n,
                  "instrument %d zone %d has sound outside the file", i, z);
            CHECK(s->loop_end <= s->length, "instrument %d zone %d loops past its own end", i, z);
            CHECK(s->rate > 0, "instrument %d zone %d has no rate", i, z);
        }
    }
    CHECK(zoned > 0, "no instrument in it has a single zone");
    CHECK(named == zoned, "%d of %d instruments came back without a name", zoned - named, zoned);
    printf("     %d instruments, %d zones, %d samples, all named and all in bounds\n",
           zoned, bk->n_zones, bk->n_samples);
    /* ---- the values, not just the shape ------------------------------------------------------ */
    /* The first version of this file checked bounds, names and loop points, and passed while the
     * root note was being read out of the high byte of the sample rate - which would have played
     * every note of every instrument at the wrong pitch. Structure is not meaning.
     *
     * The packed soundfont and the bank compiled into this binary come from the same bank.txt, so
     * they must describe the same instruments down to the byte. The writer is Python and the reader
     * is C, and a field that moves by one in one of them is silent until a note comes out wrong. */
    if (bk->n_instruments == mb_soundbank.n_instruments) {
        int bad = 0;
        for (int i = 0; i < bk->n_instruments && bad < 4; i++) {
            const mb_inst_t *a = &bk->inst[i], *b = &mb_soundbank.inst[i];
            if (a->n_zones != b->n_zones || a->first_zone != b->first_zone ||
                a->attack != b->attack || a->decay != b->decay ||
                a->sustain != b->sustain || a->release != b->release || a->flags != b->flags) {
                printf("  FAIL instrument %d differs between the packed and the compiled bank\n", i);
                g_fail++; bad++;
            }
            if (b->name && a->name && strcmp(a->name, b->name)) {
                printf("  FAIL instrument %d is \"%s\" packed and \"%s\" compiled\n", i, a->name, b->name);
                g_fail++; bad++;
            }
        }
        g_checks++;
        for (int i = 0; i < bk->n_samples && i < mb_soundbank.n_samples && bad < 8; i++) {
            const mb_sample_t *a = &bk->sample[i], *b = &mb_soundbank.sample[i];
            g_checks++;
            if (a->length != b->length || a->loop_start != b->loop_start ||
                a->loop_end != b->loop_end || a->rate != b->rate || a->root != b->root) {
                printf("  FAIL sample %d differs: packed len=%u loop=%u..%u rate=%u root=%u, "
                       "compiled len=%u loop=%u..%u rate=%u root=%u\n", i,
                       a->length, a->loop_start, a->loop_end, a->rate, a->root,
                       b->length, b->loop_start, b->loop_end, b->rate, b->root);
                g_fail++; bad++;
            } else if (memcmp(a->data, b->data, a->length) != 0) {
                printf("  FAIL sample %d has the same shape but different sound\n", i);
                g_fail++; bad++;
            }
        }
        if (!bad) printf("     every instrument and every sample matches the compiled bank byte for byte\n");
    } else {
        printf("     (not compared against the compiled bank: %d instruments packed, %d compiled)\n",
               bk->n_instruments, mb_soundbank.n_instruments);
    }

    mb_bankblob_free(h);

    /* ---- and now the ways it can be wrong ---------------------------------------------------- */
    {
        void *bad;
        char e[256];
        bad = mb_bankblob_open(blob, 8, NULL, e, sizeof e);
        CHECK(!bad, "a soundfont truncated to 8 bytes was accepted");
        if (bad) mb_bankblob_free(bad);

        unsigned char *c = malloc(n); memcpy(c, blob, n);
        memcpy(c, "XXXX", 4);
        bad = mb_bankblob_open(c, n, NULL, e, sizeof e);
        CHECK(!bad, "a file that is not a soundfont was accepted");
        if (bad) mb_bankblob_free(bad);

        memcpy(c, blob, n); c[4] = 99;                    /* a version from the future */
        bad = mb_bankblob_open(c, n, NULL, e, sizeof e);
        CHECK(!bad, "a soundfont from a later version was accepted");
        if (bad) mb_bankblob_free(bad);

        memcpy(c, blob, n); c[16] = 0xFF; c[17] = 0xFF; c[18] = 0xFF; c[19] = 0x7F;
        bad = mb_bankblob_open(c, n, NULL, e, sizeof e);  /* instrument table miles past the end */
        CHECK(!bad, "a soundfont whose tables point past the end was accepted");
        if (bad) mb_bankblob_free(bad);

        /* Truncate it hard: every offset still says the data is there, and it is not. This is the
           shape a half-written cart on a pulled SD card actually has. */
        bad = mb_bankblob_open(blob, n / 2, NULL, e, sizeof e);
        CHECK(!bad, "a soundfont cut in half was accepted");
        if (bad) mb_bankblob_free(bad);
        free(c);
    }

    free(blob);
    printf(g_fail ? "%d of %d checks failed\n" : "ok   a cart's soundfont reads back whole, and a broken one is refused (%d checks)\n",
           g_fail ? g_fail : g_checks, g_checks);
    return g_fail ? 1 : 0;
}
