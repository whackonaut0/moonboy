/* Cartridge container (.mbc):  "MBC2" | u32 file_count | { u8 name_len | name | u32 len | data }...
 * All integers little-endian. Names are 1..31 bytes, no path separators. */
#include <string.h>
#include <stdio.h>
#include "mb_internal.h"

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

static int fail(char *err, size_t errsz, const char *msg)
{
    if (err && errsz) { snprintf(err, errsz, "%s", msg); }
    return -1;
}

uint32_t mb_hash32(const void *data, size_t len)
{
    const uint8_t *p = data; uint32_t h = 2166136261u;
    for (size_t i = 0; i < len; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}

int mb_cart_parse(mb_t *mb, char *err, size_t errsz)
{
    const uint8_t *b = mb->cart; size_t n = mb->cart_len, pos = 0;
    mb->nfiles = 0;
    if (b && n >= 8 && memcmp(b, "MBC1", 4) == 0) return fail(err, errsz, "this cart was built for the old 16-colour Moonboy (MBC1); rebuild it with the current SDK");
    if (!b || n < 8 || memcmp(b, "MBC2", 4) != 0) return fail(err, errsz, "not a Moonboy cart (bad header)");
    if (n > MB_CART_MAX_BYTES) return fail(err, errsz, "cart is too large");
    uint32_t count = rd32(b + 4); pos = 8;
    if (count == 0 || count > MB_CART_MAX_FILES) return fail(err, errsz, "cart has a bad file count");
    for (uint32_t i = 0; i < count; i++) {
        if (pos + 1 > n) return fail(err, errsz, "cart is truncated");
        unsigned nl = b[pos++];
        if (nl < 1 || nl > 31 || pos + nl + 4 > n) return fail(err, errsz, "cart has a bad file name");
        mb_file_t *f = &mb->files[mb->nfiles];
        for (unsigned k = 0; k < nl; k++) {
            char c = (char)b[pos + k];
            if (c == 0 || c == '/' || c == '\\') return fail(err, errsz, "cart has an invalid file name");
            f->name[k] = c;
        }
        f->name[nl] = 0; pos += nl;
        uint32_t len = rd32(b + pos); pos += 4;
        if (len > n || pos + len > n) return fail(err, errsz, "cart is truncated");
        f->data = b + pos; f->len = len; pos += len;
        mb->nfiles++;
    }
    if (!mb_cart_find(mb, "main.lua")) return fail(err, errsz, "cart has no main.lua");
    return 0;
}

const mb_file_t *mb_cart_find(const mb_t *mb, const char *name)
{
    for (int i = 0; i < mb->nfiles; i++)
        if (strcmp(mb->files[i].name, name) == 0) return &mb->files[i];
    return NULL;
}

/* ------------------------------------------------------------------------------------------------ cart information */
uint32_t mb_save_id_from_text(const char *id)
{
    char buf[64];                                   /* FNV-1a of "moonboy-save-id:" + id (ids are at most 31 characters) */
    snprintf(buf, sizeof buf, "moonboy-save-id:%.31s", id);
    return mb_hash32(buf, strlen(buf));
}

static int id_char_ok(char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-'; }

static void put_field(char *dst, size_t cap, const char *src, size_t n)
{
    while (n && (*src == ' ' || *src == '\t')) { src++; n--; }
    while (n && (src[n - 1] == ' ' || src[n - 1] == '\t' || src[n - 1] == '\r')) n--;
    if (n > cap - 1) n = cap - 1;
    memcpy(dst, src, n); dst[n] = 0;
}

static int key_is(const char *k, size_t kl, const char *name)
{
    size_t l = strlen(name);
    if (kl != l) return 0;
    for (size_t i = 0; i < l; i++) { char c = k[i]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c != name[i]) return 0; }
    return 1;
}

int mb_meta_parse_text(const char *text, size_t len, mb_meta_t *out)
{
    int bad = 0, keyed = 0;
    out->screen_w = MB_SCREEN_W; out->screen_h = MB_SCREEN_H;   /* the default, unless the cart says */
    char plain[2][64]; int nplain = 0;
    memset(plain, 0, sizeof plain);
    size_t pos = 0;
    while (pos < len) {
        size_t e = pos; while (e < len && text[e] != '\n') e++;
        const char *ln = text + pos; size_t ll = e - pos;
        pos = e + 1;
        while (ll && (*ln == ' ' || *ln == '\t' || *ln == '\r')) { ln++; ll--; }
        while (ll && (ln[ll - 1] == ' ' || ln[ll - 1] == '\t' || ln[ll - 1] == '\r')) ll--;
        if (ll == 0 || *ln == ';' || *ln == '#') continue;
        const char *colon = memchr(ln, ':', ll);
        int known = 0;
        if (colon) {
            size_t kl = (size_t)(colon - ln); const char *v = colon + 1; size_t vl = ll - kl - 1;
            if      (key_is(ln, kl, "title"))       { put_field(out->title, sizeof out->title, v, vl); known = 1; }
            else if (key_is(ln, kl, "author"))      { put_field(out->author, sizeof out->author, v, vl); known = 1; }
            else if (key_is(ln, kl, "version"))     { put_field(out->version, sizeof out->version, v, vl); known = 1; }
            else if (key_is(ln, kl, "description")) { put_field(out->description, sizeof out->description, v, vl); known = 1; }
            else if (key_is(ln, kl, "screen")) {
                char sv[16]; put_field(sv, sizeof sv, v, vl);
                if (!strcmp(sv, "320x240"))      { out->screen_w = MB_SCREEN_W;       out->screen_h = MB_SCREEN_H; }
                else if (!strcmp(sv, "160x120")) { out->screen_w = MB_SCREEN_W_SMALL; out->screen_h = MB_SCREEN_H_SMALL; }
                else bad++;
                known = 1;
            }
            else if (key_is(ln, kl, "depth")) {
                char dv[8]; put_field(dv, sizeof dv, v, vl);
                if (!strcmp(dv, "on") || !strcmp(dv, "yes") || !strcmp(dv, "1")) out->want_depth = 1;
                else if (!strcmp(dv, "off") || !strcmp(dv, "no") || !strcmp(dv, "0")) out->want_depth = 0;
                else bad++;
                known = 1;
            }
            else if (key_is(ln, kl, "palette")) {
                char pv[8]; put_field(pv, sizeof pv, v, vl);
                int ok = pv[0] != 0, n = 0;
                for (const char *c = pv; *c; c++) { if (*c < '0' || *c > '9') ok = 0; else n = n * 10 + (*c - '0'); }
                if (ok && strlen(pv) <= 2 && n < MB_NUM_PALETTES) out->icon_pal = n; else bad++;
                known = 1;
            }
            else if (key_is(ln, kl, "id")) {
                char id[32]; put_field(id, sizeof id, v, vl);
                int ok = id[0] != 0; for (const char *c = id; *c; c++) if (!id_char_ok(*c)) ok = 0;
                if (ok && strlen(id) < 31) { memcpy(out->id, id, sizeof out->id); out->has_id = 1; out->save_id = mb_save_id_from_text(id); }
                else bad++;
                known = 1;
            }
        }
        if (known) { keyed = 1; continue; }
        if (!keyed && nplain < 2) { put_field(plain[nplain], sizeof plain[0], ln, ll); nplain++; }
        else bad++;
    }
    if (!keyed) {                                  /* old form: first line = title, second line = description */
        if (nplain >= 1) put_field(out->title, sizeof out->title, plain[0], strlen(plain[0]));
        if (nplain >= 2) put_field(out->description, sizeof out->description, plain[1], strlen(plain[1]));
        bad = 0;
    }
    return bad;
}

int mb_cart_meta(mb_read_fn rd, void *user, size_t total, mb_meta_t *out)
{
    uint8_t hdr[8];
    memset(out, 0, sizeof *out);
    if (total < 8 || total > MB_CART_MAX_BYTES || rd(user, 0, hdr, 8) != 0 || memcmp(hdr, "MBC2", 4) != 0) return -1;
    uint32_t count = rd32(hdr + 4); size_t pos = 8;
    if (count == 0 || count > MB_CART_MAX_FILES) return -1;
    for (uint32_t i = 0; i < count; i++) {
        uint8_t nl; char name[32]; uint8_t lb[4];
        if (pos + 1 > total || rd(user, pos, &nl, 1) != 0) return -1;
        pos++;
        if (nl < 1 || nl > 31 || pos + nl + 4 > total) return -1;
        if (rd(user, pos, name, nl) != 0) return -1;
        name[nl] = 0; pos += nl;
        if (rd(user, pos, lb, 4) != 0) return -1;
        uint32_t len = rd32(lb); pos += 4;
        if (len > total || pos + len > total) return -1;
        if (strcmp(name, "meta.txt") == 0) {
            char buf[MB_META_MAX_BYTES];
            size_t n = len < sizeof buf ? len : sizeof buf;
            if (rd(user, pos, buf, n) != 0) return -1;
            mb_meta_parse_text(buf, n, out);
        } else if (strcmp(name, "icon.bin") == 0 && len == sizeof out->icon) {
            if (rd(user, pos, out->icon, sizeof out->icon) != 0) return -1;
            out->has_icon = 1;
            for (size_t k = 0; k < sizeof out->icon; k++)        /* a pixel above shade 5 means this is not an icon of this console */
                if ((out->icon[k] >> 4) > MB_PAL_COLORS || (out->icon[k] & 15) > MB_PAL_COLORS) out->has_icon = 0;
        }
        pos += len;
    }
    return 0;
}

static int blob_rd(void *user, size_t off, void *buf, size_t n) { memcpy(buf, (const uint8_t *)user + off, n); return 0; }
int mb_cart_meta_blob(const uint8_t *blob, size_t len, mb_meta_t *out) { return mb_cart_meta(blob_rd, (void *)blob, len, out); }
