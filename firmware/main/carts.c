#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>
#include "carts.h"
#include "moonboy.h"
#include "mb_fw_pure.h"
#include "sdkconfig.h"
#include "esp_heap_caps.h"

#define EMBED(sym) extern const uint8_t _binary_##sym##_mbc_start[], _binary_##sym##_mbc_end[]
/* Embedded carts are system software only: the launcher (system.mbc, loaded by carts_system)
 * and the diagnostics cart. Games are never built into the firmware; they load from the SD
 * card only (Director ruling, 2026-12-16). */
EMBED(system); EMBED(diag);

static const struct { const char *name; const uint8_t *s, *e; } k_embedded[] = {
    { "DIAGNOSTICS", _binary_diag_mbc_start,  _binary_diag_mbc_end },
};

static int file_rd(void *user, size_t off, void *buf, size_t n)
{
    FILE *f = user;
    if (fseek(f, (long)off, SEEK_SET) != 0) return -1;
    return fread(buf, 1, n, f) == n ? 0 : -1;
}

void carts_system(const uint8_t **blob, size_t *len) { *blob = _binary_system_mbc_start; *len = (size_t)(_binary_system_mbc_end - _binary_system_mbc_start); }

int carts_meta(const cart_entry_t *e, mb_meta_t *out)
{
    memset(out, 0, sizeof *out);
    if (e->embedded) return mb_cart_meta_blob(e->data, e->len, out);
    FILE *f = fopen(e->path, "rb");
    if (!f) return -1;
    struct stat st; int r = -1;
    if (fstat(fileno(f), &st) == 0) r = mb_cart_meta(file_rd, f, (size_t)st.st_size, out);
    fclose(f);
    return r;
}

int carts_scan(cart_entry_t *out, int max, bool sd_present)
{
    static mb_meta_t m;                                     /* large: mb_meta_t carries the optional 64x96 cover */
    int n = 0;
    for (size_t i = 0; i < sizeof k_embedded / sizeof k_embedded[0] && n < max; i++) {
        cart_entry_t *e = &out[n++];
        memset(e, 0, sizeof *e);
        snprintf(e->name, sizeof e->name, "%s", k_embedded[i].name);
        e->data = k_embedded[i].s; e->len = (size_t)(k_embedded[i].e - k_embedded[i].s); e->embedded = true;
        /* the cart's own title (meta.txt) wins over the built-in name */
        if (mb_cart_meta_blob(e->data, e->len, &m) == 0 && m.title[0]) snprintf(e->name, sizeof e->name, "%s", m.title);
    }
    if (!sd_present) return n;
    DIR *d = opendir("/sdcard/carts");
    if (!d) return n;
    struct dirent *de;
    while ((de = readdir(d)) != NULL && n < max) {
        size_t l = strlen(de->d_name);
        if (l < 5 || l >= 60 || strcasecmp(de->d_name + l - 4, ".mbc") != 0) continue;
        cart_entry_t *e = &out[n++];
        memset(e, 0, sizeof *e);
        size_t stem = l - 4 < sizeof e->name - 1 ? l - 4 : sizeof e->name - 1;
        for (size_t k = 0; k < stem; k++) e->name[k] = (char)toupper((unsigned char)de->d_name[k]);
        snprintf(e->path, sizeof e->path, "/sdcard/carts/%s", de->d_name);
        FILE *f = fopen(e->path, "rb");                     /* read only the title: no need to load the whole cart */
        if (f) {
            struct stat st;
            if (fstat(fileno(f), &st) == 0 && mb_cart_meta(file_rd, f, (size_t)st.st_size, &m) == 0 && m.title[0])
                snprintf(e->name, sizeof e->name, "%s", m.title);
            fclose(f);
        }
    }
    closedir(d);
    return n;
}

/* Above this, a cart must come from PSRAM rather than wherever the allocator feels like. 64 KB is
 * well under anything that would embarrass the internal heap and well over the system cart. */
#define CART_PSRAM_THRESHOLD  (64 * 1024)

int carts_load(const cart_entry_t *e, const uint8_t **blob, size_t *len, bool *must_free, char *err, size_t errsz)
{
    *must_free = false;
    if (e->embedded) {
        if (mbfw_system_cart_check((unsigned long)e->len, (unsigned)CONFIG_MB_SYSTEM_CART_MAX_KB, err, errsz) != 0) return 1;
        *blob = e->data; *len = e->len; return 0;
    }
    struct stat st;
    if (stat(e->path, &st) != 0) { snprintf(err, errsz, "cannot read %s", e->path); return 1; }
    if (mbfw_sd_cart_check((unsigned long)st.st_size, err, errsz) != 0) return 1;
    /* A cart is held whole and the engine points straight into it, so a big one has to come from
     * PSRAM: the internal heap is 512 KB and most of it is spoken for by the tile sheet and the
     * framebuffer. MALLOC_CAP_8BIT alone lets the allocator decide, and what it decides depends on
     * the SPIRAM config - which is a silent, configuration-dependent crash waiting for whoever
     * loads a large cart. Ask for PSRAM explicitly, and only fall back to anywhere for a cart small
     * enough that internal memory is a reasonable home for it. */
    uint8_t *buf = NULL;
    if ((size_t)st.st_size > CART_PSRAM_THRESHOLD) {
        buf = heap_caps_malloc((size_t)st.st_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!buf) {
            snprintf(err, errsz, "a %u KB cart needs PSRAM and there is not %u KB of it free",
                     (unsigned)((st.st_size + 1023) / 1024), (unsigned)((st.st_size + 1023) / 1024));
            return 1;
        }
    } else {
        buf = heap_caps_malloc((size_t)st.st_size, MALLOC_CAP_8BIT);
    }
    if (!buf) { snprintf(err, errsz, "not enough free memory for a %u KB cart", (unsigned)((st.st_size + 1023) / 1024)); return 1; }
    FILE *f = fopen(e->path, "rb");
    if (!f) { free(buf); snprintf(err, errsz, "cannot open %s", e->path); return 1; }
    size_t got = fread(buf, 1, (size_t)st.st_size, f);
    fclose(f);
    if (got != (size_t)st.st_size) { free(buf); snprintf(err, errsz, "short read on %s", e->path); return 1; }
    *blob = buf; *len = got; *must_free = true;
    return 0;
}
