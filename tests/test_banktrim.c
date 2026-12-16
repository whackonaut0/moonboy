/* Trimming a cart's soundfont on export: canonical bytes, and the wholesale-replacement semantics.
 *
 * The trimmed bank is built in C (mb_banktrim in core/mb_bankblob.c) from the default soundfont for
 * one known instrument subset (instrument 4, the Blip sound in sdk/examples/hello). The bytes must
 * equal tests/trim_inst4.mbsf, which was produced independently from the MBSF format by the same
 * ordering rules as tools/make_soundbank.py emit_blob (do not regenerate the fixture from the C
 * code: the point is that the writer and the reader agree with an outside description of the file).
 * Then the trimmed bank is opened through the console's own reader: the kept instrument must play
 * exactly as it did in the full font, and every instrument the cart did not ship - including the
 * console's Concert Harp 6, Marimba 19 and Vibraphone 20 - must still be unreachable.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mb_soundbank.h"

static int g_fail = 0, g_checks = 0;
#define CHECK(cond, msg) do { g_checks++; if (!(cond)) { g_fail++; printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, msg); } } while (0)

static uint8_t *slurp(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n <= 0) { fclose(f); return NULL; }
    uint8_t *b = malloc((size_t)n);
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); fclose(f); return NULL; }
    fclose(f);
    *len = (size_t)n;
    return b;
}

static int same_sample(const mb_sample_t *a, const mb_sample_t *b)
{
    if (a->length != b->length || a->loop_start != b->loop_start || a->loop_end != b->loop_end ||
        a->rate != b->rate || a->root != b->root) return 0;
    return memcmp(a->data, b->data, a->length) == 0;
}

int main(int argc, char **argv)
{
    if (argc < 3) { puts("usage: test_banktrim default.mbsf trim_inst4.mbsf"); return 2; }
    size_t flen = 0, xlen = 0;
    uint8_t *full = slurp(argv[1], &flen);
    uint8_t *fixture = slurp(argv[2], &xlen);
    CHECK(full != NULL && fixture != NULL, "could not read the soundfont or the fixture");
    if (!full || !fixture) return 1;

    int want[1] = { 4 };
    size_t tlen = 0; char err[160] = "";
    uint8_t *trim = mb_banktrim(full, flen, want, 1, &tlen, err, sizeof err);
    CHECK(trim != NULL, "mb_banktrim refused instrument 4");
    if (!trim) return 1;

    /* (b) canonical bytes: the whole file must match the known-good fixture byte for byte. */
    CHECK(tlen == xlen, "the trimmed soundfont is not the same length as the fixture");
    CHECK(tlen == xlen && memcmp(trim, fixture, tlen) == 0, "the trimmed soundfont differs from the fixture");
    CHECK(tlen < flen, "the trim did not make the soundfont smaller");

    /* (c) wholesale-replacement semantics, through the console's own reader. */
    const mb_soundbank_t *tb = NULL, *fb = NULL;
    char why[160] = "";
    void *th = mb_bankblob_open(trim, tlen, &tb, why, sizeof why);
    CHECK(th != NULL, "the console refused the trimmed soundfont");
    void *fh = mb_bankblob_open(full, flen, &fb, why, sizeof why);
    CHECK(fh != NULL, "the console refused the full soundfont");
    if (th && fh) {
        CHECK(tb->n_instruments == 5, "the trimmed bank should keep slots 0..4 so instrument numbers do not move");
        CHECK(!strcmp(tb->inst[4].name, fb->inst[4].name), "the kept instrument changed its name");
        CHECK(tb->inst[4].n_zones == fb->inst[4].n_zones, "the kept instrument changed its zone count");
        CHECK(tb->inst[4].attack == fb->inst[4].attack && tb->inst[4].decay == fb->inst[4].decay &&
              tb->inst[4].sustain == fb->inst[4].sustain && tb->inst[4].release == fb->inst[4].release &&
              tb->inst[4].flags == fb->inst[4].flags, "the kept instrument changed its envelope or flags");
        int zbad = 0, c = tb->inst[4].n_zones < fb->inst[4].n_zones ? tb->inst[4].n_zones : fb->inst[4].n_zones;
        for (int z = 0; z < c; z++) {
            const mb_zone_t *a = &tb->zone[tb->inst[4].first_zone + z];
            const mb_zone_t *b = &fb->zone[fb->inst[4].first_zone + z];
            if (a->lo != b->lo || a->hi != b->hi) zbad++;
            else if (!same_sample(&tb->sample[a->sample], &fb->sample[b->sample])) zbad++;
        }
        CHECK(zbad == 0, "the kept instrument's zones or samples changed");
        int empty = 0;
        for (int i = 0; i < 4; i++) if (tb->inst[i].n_zones == 0 && tb->inst[i].name[0] == 0) empty++;
        CHECK(empty == 4, "slots 0..3 should be empty so instrument 4 stays instrument 4");
        /* The console's three instruments are not added by trimming: a cart that shipped only
         * instrument 4 cannot reach the console's 6, 19 or 20 through this bank. */
        int console_reachable = 0;
        for (int i = 6; i < tb->n_instruments; i++) if (tb->inst[i].n_zones) console_reachable++;
        CHECK(6 >= tb->n_instruments || tb->inst[6].n_zones == 0, "console instrument 6 leaked into the trimmed bank");
        CHECK(console_reachable == 0, "an instrument the cart did not ship is reachable in the trimmed bank");
        CHECK(tb->n_instruments <= 6, "the trimmed bank carries more instruments than the cart asked for");
    }
    if (th) mb_bankblob_free(th);
    if (fh) mb_bankblob_free(fh);

    /* Error paths: nothing to keep, and a number the soundfont does not have. */
    size_t elen = 0; char e2[160] = "";
    CHECK(mb_banktrim(full, flen, want, 0, &elen, e2, sizeof e2) == NULL, "an empty selection was accepted");
    int bad[1] = { 200 };
    CHECK(mb_banktrim(full, flen, bad, 1, &elen, e2, sizeof e2) == NULL, "an out-of-range instrument was accepted");

    free(trim); free(full); free(fixture);
    printf(g_fail ? "%d of %d checks failed\n" : "ok   trimmed soundfont matches the canonical fixture; instrument numbers and replacement semantics hold (%d checks)\n",
           g_fail ? g_fail : g_checks, g_checks);
    return g_fail ? 1 : 0;
}
