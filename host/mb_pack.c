#include "mb_pack.h"
#include "mb_soundbank.h"
#include "moonboy.h"
#include "mb_sound.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb_image.h"

typedef struct { uint8_t *d; size_t n, cap; } buf_t;
static int buf_add(buf_t *b, const void *p, size_t n)
{
    if (b->n + n > b->cap) {
        size_t nc = b->cap ? b->cap * 2 : 4096; while (nc < b->n + n) nc *= 2;
        uint8_t *nd = realloc(b->d, nc); if (!nd) return -1;
        b->d = nd; b->cap = nc;
    }
    memcpy(b->d + b->n, p, n); b->n += n; return 0;
}
static void put32(buf_t *b, uint32_t v) { uint8_t t[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)}; buf_add(b, t, 4); }

static void addmsg(char *msg, size_t sz, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
#include <stdarg.h>
static void addmsg(char *msg, size_t sz, const char *fmt, ...)
{
    size_t l = strlen(msg);
    if (l + 2 >= sz) return;
    if (l) msg[l++] = '\n';
    va_list ap; va_start(ap, fmt); vsnprintf(msg + l, sz - l, fmt, ap); va_end(ap);
}

int mb_is_dir(const char *path) { struct stat st; return stat(path, &st) == 0 && S_ISDIR(st.st_mode); }

uint8_t *mb_read_file(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n < 0 || n > 16 * 1024 * 1024) { fclose(f); return NULL; }
    uint8_t *b = malloc((size_t)n + 1); if (!b) { fclose(f); return NULL; }
    size_t r = fread(b, 1, (size_t)n, f); fclose(f);
    if (r != (size_t)n) { free(b); return NULL; }
    b[n] = 0; *len = (size_t)n; return b;
}

int mb_pack_build(const mb_pack_file_t *files, int n, uint8_t **out, size_t *outlen, char *msg, size_t msgsz)
{
    buf_t b = {0};
    buf_add(&b, "MBC2", 4); put32(&b, (uint32_t)n);
    for (int i = 0; i < n; i++) {
        size_t nl = strlen(files[i].name);
        if (nl < 1 || nl > 31) { snprintf(msg, msgsz, "bad file name '%s'", files[i].name); free(b.d); return -1; }
        uint8_t l8 = (uint8_t)nl; buf_add(&b, &l8, 1); buf_add(&b, files[i].name, nl);
        put32(&b, (uint32_t)files[i].len); buf_add(&b, files[i].data, files[i].len);
    }
    if (b.n > MB_CART_MAX_BYTES) { snprintf(msg, msgsz, "cart is %d bytes; the limit is %d", (int)b.n, MB_CART_MAX_BYTES); free(b.d); return -1; }
    *out = b.d; *outlen = b.n; return 0;
}

static int cmpstr(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

static int parse_ints(const char *txt, int *vals, int maxn, int *rows, int rowlen, int maxval, char *msg, size_t msgsz, const char *fname)
{
    /* Reads integers separated by commas/spaces. If rows!=NULL, a newline starts a new row of length rowlen. */
    int n = 0, row = 0, col = 0;
    const char *p = txt;
    while (*p) {
        if (*p == '\n') { if (rows && col > 0) { row++; col = 0; } p++; continue; }
        if (*p == ',' || *p == ' ' || *p == '\t' || *p == '\r') { p++; continue; }
        if (!(isdigit((unsigned char)*p))) { snprintf(msg, msgsz, "%s: unexpected character '%c'", fname, *p); return -1; }
        long v = strtol(p, (char **)&p, 10);
        if (v < 0 || v > maxval) { snprintf(msg, msgsz, "%s: value %ld is out of range 0..%d", fname, v, maxval); return -1; }
        if (rows) {
            if (col >= rowlen) { snprintf(msg, msgsz, "%s: row %d has more than %d columns", fname, row + 1, rowlen); return -1; }
            if (row >= maxn / rowlen) { snprintf(msg, msgsz, "%s: more than %d rows", fname, maxn / rowlen); return -1; }
            vals[row * rowlen + col] = (int)v; col++;
        } else {
            if (n >= maxn) { snprintf(msg, msgsz, "%s: more than %d values", fname, maxn); return -1; }
            vals[n++] = (int)v;
        }
    }
    if (rows) *rows = (col > 0) ? row + 1 : row;
    return rows ? 0 : n;
}

/* Reads map.csv. A cell is a tile number, or "tile:palette". A cell without a palette uses palette 0.
 * Cells are separated by commas or spaces; a new line starts a new row. The ranges come from the
 * console's own constants rather than being written out, because they move. */
static int parse_map(const char *txt, uint16_t *tiles, uint8_t *pals, int *nrows, char *msg, size_t msgsz)
{
    int row = 0, col = 0;
    const char *p = txt;
    while (*p) {
        if (*p == '\n') { if (col > 0) { row++; col = 0; } p++; continue; }
        if (*p == ',' || *p == ' ' || *p == '\t' || *p == '\r') { p++; continue; }
        if (!isdigit((unsigned char)*p)) { snprintf(msg, msgsz, "map.csv: unexpected character '%c' (a cell is a tile number, or tile:palette)", *p); return -1; }
        long t = strtol(p, (char **)&p, 10), pal = 0;
        if (t < 0 || t >= MB_NUM_SPRITES) { snprintf(msg, msgsz, "map.csv: tile %ld is out of range 0..%d (row %d)", t, MB_NUM_SPRITES - 1, row + 1); return -1; }
        if (*p == ':') {
            p++;
            if (!isdigit((unsigned char)*p)) { snprintf(msg, msgsz, "map.csv: row %d: a palette number must follow ':'", row + 1); return -1; }
            pal = strtol(p, (char **)&p, 10);
            if (pal < 0 || pal >= MB_NUM_PALETTES) { snprintf(msg, msgsz, "map.csv: palette %ld is out of range 0..%d (row %d)", pal, MB_NUM_PALETTES - 1, row + 1); return -1; }
        }
        if (col >= MB_MAP_W) { snprintf(msg, msgsz, "map.csv: row %d has more than %d columns", row + 1, MB_MAP_W); return -1; }
        if (row >= MB_MAP_H) { snprintf(msg, msgsz, "map.csv: more than %d rows", MB_MAP_H); return -1; }
        tiles[row * MB_MAP_W + col] = (uint16_t)t; pals[row * MB_MAP_W + col] = (uint8_t)pal; col++;
    }
    *nrows = (col > 0) ? row + 1 : row;
    return 0;
}

/* ---- turning art (sheet.png, icon.png) into shades 0..4 ----
 * Art may be drawn in the four guide greys (000000 555555 aaaaaa ffffff = shade 1..4) or in the four colours of any ONE of
 * the console's palettes. Fully transparent (alpha < 128) = shade 0. Anything else is matched by brightness, with a warning. */
typedef struct { int source; int ambiguous; int other; int inexact; int fx, fy; } art_info_t;   /* source: -1 guide greys, a palette number, or -2 neither */

static int exact_shade(const uint8_t *p, const uint8_t set[5][3])
{
    for (int k = 0; k < MB_PAL_COLORS; k++) if (p[0] == set[k][0] && p[1] == set[k][1] && p[2] == set[k][2]) return k + 1;
    return 0;
}

static void classify_art(const uint8_t *px, int w, int h, uint8_t *shade, art_info_t *info)
{
    static const uint8_t guide[5][3] = {{0, 0, 0}, {64, 64, 64}, {128, 128, 128}, {191, 191, 191}, {255, 255, 255}};
    uint8_t lib[MB_NUM_COLORS][3];
    mb_library_rgb(lib);
    int np = w * h;
    memset(info, 0, sizeof *info); info->source = -2; info->other = -1; info->fx = info->fy = -1;
    uint8_t *alt = malloc((size_t)np);
    int found = 0;
    for (int cand = -1; cand < MB_NUM_PALETTES; cand++) {
        const uint8_t (*set)[3] = cand < 0 ? guide : (const uint8_t (*)[3])lib[cand * MB_PAL_COLORS];
        int ok = 1;
        uint8_t *dst = found ? alt : shade;
        for (int i = 0; i < np && ok; i++) {
            const uint8_t *p = px + i * 4;
            if (p[3] < 128) { dst[i] = 0; continue; }
            int sh = exact_shade(p, set);
            if (!sh) ok = 0; else dst[i] = (uint8_t)sh;
        }
        if (!ok) continue;
        if (!found) { found = 1; info->source = cand; }
        else if (memcmp(alt, shade, (size_t)np) != 0) { info->ambiguous = 1; info->other = cand; break; }
    }
    free(alt);
    if (found) return;
    for (int i = 0; i < np; i++) {                       /* neither: nearest guide grey by brightness */
        const uint8_t *p = px + i * 4;
        if (p[3] < 128) { shade[i] = 0; continue; }
        int b = (54 * p[0] + 183 * p[1] + 19 * p[2]) >> 8;   /* brightness 0..255 */
        shade[i] = (uint8_t)(1 + (b * 4 + 127) / 255);
        if (!exact_shade(p, guide)) { if (!info->inexact) { info->fx = i % w; info->fy = i / w; } info->inexact++; }
    }
}

static void art_warnings(const char *file, const art_info_t *a, char *msg, size_t msgsz)
{
    if (a->source == -2)
        addmsg(msg, msgsz, "warning: %s has %d pixels whose colours are not the five guide greys and do not all belong to one console palette (first at x=%d,y=%d); they were turned into shades by brightness", file, a->inexact, a->fx, a->fy);
    else if (a->ambiguous)
        addmsg(msg, msgsz, "warning: the colours in %s fit more than one palette (%s and palette %d, among others) with different shades; it was read as %s. Use the five guide greys to be certain", file,
               a->source < 0 ? "the guide greys" : "palette", a->other, a->source < 0 ? "the guide greys" : "that first palette");
}

int mb_pack_dir(const char *dir, uint8_t **out, size_t *outlen, char *msg, size_t msgsz)
{
    msg[0] = 0;
    DIR *d = opendir(dir);
    if (!d) { snprintf(msg, msgsz, "cannot open folder '%s'", dir); return -1; }
    char *lua[MB_CART_MAX_FILES]; int nlua = 0;
    int has_pal = 0, has_png = 0, has_map = 0, has_flags = 0, has_meta = 0, has_icon = 0, has_cover = 0, has_sfx = 0, has_music = 0, has_bank = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        const char *nm = e->d_name; size_t l = strlen(nm);
        if (l > 4 && strcmp(nm + l - 4, ".lua") == 0) {
            if (l > 31) { snprintf(msg, msgsz, "file name too long (max 31): %s", nm); closedir(d); return -1; }
            if (nlua >= MB_CART_MAX_FILES - 12) { snprintf(msg, msgsz, "too many .lua files (the limit is %d)", MB_CART_MAX_FILES - 12); closedir(d); for (int i = 0; i < nlua; i++) free(lua[i]); return -1; }
            lua[nlua++] = strdup(nm);
        }
        else if (!strcmp(nm, "palette.txt")) has_pal = 1;     /* refused below */
        else if (!strcmp(nm, "sheet.png")) has_png = 1;
        else if (!strcmp(nm, "map.csv")) has_map = 1;
        else if (!strcmp(nm, "flags.txt")) has_flags = 1;
        else if (!strcmp(nm, "meta.txt")) has_meta = 1;
        else if (!strcmp(nm, "icon.png")) has_icon = 1;
        else if (!strcmp(nm, "cover.png")) has_cover = 1;
        else if (!strcmp(nm, "sfx.txt")) has_sfx = 1;
        else if (!strcmp(nm, "music.txt")) has_music = 1;
        else if (!strcmp(nm, "bank.mbsf")) has_bank = 1;
    }
    closedir(d);
    int rc = -1;
    mb_pack_file_t files[MB_CART_MAX_FILES]; uint8_t *own[MB_CART_MAX_FILES]; int nf = 0, nown = 0;
    qsort(lua, (size_t)nlua, sizeof lua[0], cmpstr);
    int have_main = 0;
    for (int i = 0; i < nlua; i++) if (!strcmp(lua[i], "main.lua")) have_main = 1;
    if (!have_main) { snprintf(msg, msgsz, "folder '%s' has no main.lua", dir); goto done; }

    char path[1024];
    /* main.lua first so it is easy to find in a hex dump */
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < nlua; i++) {
            int is_main = !strcmp(lua[i], "main.lua");
            if ((pass == 0) != is_main) continue;
            snprintf(path, sizeof path, "%s/%s", dir, lua[i]);
            size_t n; uint8_t *data = mb_read_file(path, &n);
            if (!data) { snprintf(msg, msgsz, "cannot read %s", path); goto done; }
            own[nown++] = data;
            files[nf].name = lua[i]; files[nf].data = data; files[nf].len = n; nf++;
        }

    if (has_pal) {
        snprintf(msg, msgsz, "palette.txt is not supported any more: Moonboy carts cannot define colours. Every cart uses the console's 45 palettes (see docs/PALETTES.md). Delete palette.txt and choose a palette in main.lua with palette(n)");
        goto done;
    }
    int icon_pal = 0;
    static char sheetname[] = "sheet.bin", mapname[] = "map.bin", flagsname[] = "flags.bin", metaname[] = "meta.txt";
    if (has_png) {
        snprintf(path, sizeof path, "%s/sheet.png", dir);
        size_t n; uint8_t *png = mb_read_file(path, &n);
        if (!png) { snprintf(msg, msgsz, "cannot read %s", path); goto done; }
        int w, h, ch;
        uint8_t *px = stbi_load_from_memory(png, (int)n, &w, &h, &ch, 4);
        free(png);
        if (!px) { snprintf(msg, msgsz, "sheet.png: cannot decode (%s)", stbi_failure_reason()); goto done; }
        if (w > MB_SHEET_W || h > MB_SHEET_H) {
            snprintf(msg, msgsz, "sheet.png is %dx%d; the maximum is %dx%d", w, h, MB_SHEET_W, MB_SHEET_H); stbi_image_free(px); goto done;
        }
        uint8_t *sb = calloc(1, (MB_SHEET_W * MB_SHEET_H) / 2); own[nown++] = sb;
        uint8_t *shades = malloc((size_t)w * (size_t)h);
        art_info_t ai;
        classify_art(px, w, h, shades, &ai);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            int idx = y * MB_SHEET_W + x, v = shades[y * w + x];
            if (idx & 1) sb[idx >> 1] |= (uint8_t)v; else sb[idx >> 1] |= (uint8_t)(v << 4);
        }
        free(shades);
        stbi_image_free(px);
        art_warnings("sheet.png", &ai, msg, msgsz);
        files[nf].name = sheetname; files[nf].data = sb; files[nf].len = (MB_SHEET_W * MB_SHEET_H) / 2; nf++;
    }
    if (has_map) {
        snprintf(path, sizeof path, "%s/map.csv", dir);
        size_t n; uint8_t *t = mb_read_file(path, &n);
        if (!t) { snprintf(msg, msgsz, "cannot read %s", path); goto done; }
        int rows = 0;
        char tmp[256]; tmp[0] = 0;
        /* Two bytes of tile per cell, low byte first, then one palette byte per cell. */
        uint8_t *mbuf = calloc(1, (size_t)MB_MAP_CELLS * (MB_TILE_BYTES + 1)); own[nown++] = mbuf;
        uint16_t *mtiles = calloc(MB_MAP_CELLS, sizeof *mtiles);
        if (!mbuf || !mtiles) { free(mtiles); snprintf(msg, msgsz, "out of memory building map.bin"); free(t); goto done; }
        if (parse_map((char *)t, mtiles, mbuf + (size_t)MB_MAP_CELLS * MB_TILE_BYTES, &rows, tmp, sizeof tmp) != 0) {
            free(mtiles); snprintf(msg, msgsz, "%s", tmp); free(t); goto done;
        }
        for (int i = 0; i < MB_MAP_CELLS; i++) { mbuf[i * 2] = (uint8_t)mtiles[i]; mbuf[i * 2 + 1] = (uint8_t)(mtiles[i] >> 8); }
        free(mtiles);
        free(t);
        files[nf].name = mapname; files[nf].data = mbuf; files[nf].len = MB_MAP_CELLS * (MB_TILE_BYTES + 1); nf++;
    }
    if (has_flags) {
        snprintf(path, sizeof path, "%s/flags.txt", dir);
        size_t n; uint8_t *t = mb_read_file(path, &n);
        if (!t) { snprintf(msg, msgsz, "cannot read %s", path); goto done; }
        int vals[MB_NUM_SPRITES]; memset(vals, 0, sizeof vals);
        char tmp[256]; tmp[0] = 0;
        int cnt = parse_ints((char *)t, vals, MB_NUM_SPRITES, NULL, 0, 255, tmp, sizeof tmp, "flags.txt"); free(t);
        if (cnt < 0) { snprintf(msg, msgsz, "%s", tmp); goto done; }
        uint8_t *fb = malloc(MB_NUM_SPRITES); own[nown++] = fb;
        for (int i = 0; i < MB_NUM_SPRITES; i++) fb[i] = (uint8_t)vals[i];
        files[nf].name = flagsname; files[nf].data = fb; files[nf].len = MB_NUM_SPRITES; nf++;
    }
    if (has_meta) {
        snprintf(path, sizeof path, "%s/meta.txt", dir);
        size_t n; uint8_t *t = mb_read_file(path, &n);
        if (!t) { snprintf(msg, msgsz, "cannot read %s", path); goto done; }
        own[nown++] = t;
        if (n > MB_META_MAX_BYTES) { snprintf(msg, msgsz, "meta.txt is %zu bytes; the maximum is %d", n, MB_META_MAX_BYTES); goto done; }
        mb_meta_t *mm = calloc(1, sizeof *mm);
        int bad = mb_meta_parse_text((const char *)t, n, mm);
        const char *what = NULL;
        for (const char *c = (const char *)t; c < (const char *)t + n; c++) if ((unsigned char)*c >= 0x80) { what = "meta.txt contains characters outside plain ASCII; the console font shows them as '?'"; break; }
        if (bad) addmsg(msg, msgsz, "warning: meta.txt has %d line(s) that are not 'title:', 'author:', 'version:', 'description:', 'palette:' (0..49), 'screen:' (320x240 or 160x120) or a valid 'id:' (ids use a-z 0-9 . _ - and at most 30 characters)", bad);
        icon_pal = mm->icon_pal;
        if (what) addmsg(msg, msgsz, "warning: %s", what);
        if (!mm->title[0]) addmsg(msg, msgsz, "warning: meta.txt has no title");
        if (!mm->has_id) addmsg(msg, msgsz, "note: no 'id:' in meta.txt, so save data is tied to this exact cart file and is lost when the cart is rebuilt");
        free(mm);
        files[nf].name = metaname; files[nf].data = t; files[nf].len = n; nf++;
    } else {
        addmsg(msg, msgsz, "warning: no meta.txt (the cart will show its file name; saves are tied to this exact cart file)");
    }
    /* The cart's own instruments, before anything is checked against them. The console carries
     * three, for its own menus, and a game brings the rest - so a sound asking for instrument 15 is
     * right or wrong according to what is in THIS cart, not according to what is in the console.
     * Checking it against the console's three would refuse every game ever written. */
    void *bankh = NULL;
    if (has_bank) {
        static char bankname[] = "bank.mbsf";
        snprintf(path, sizeof path, "%s/bank.mbsf", dir);
        size_t n; uint8_t *bb = mb_read_file(path, &n);
        if (!bb) { snprintf(msg, msgsz, "cannot read %s", path); goto done; }
        own[nown++] = bb;
        const mb_soundbank_t *bank = NULL;
        char tmp[256]; tmp[0] = 0;
        bankh = mb_bankblob_open(bb, n, &bank, tmp, sizeof tmp);
        if (!bankh) { snprintf(msg, msgsz, "bank.mbsf: %s", tmp); goto done; }
        mb_soundbank_use(bank);
        files[nf].name = bankname; files[nf].data = bb; files[nf].len = n; nf++;
    }
    int n_sfx = 0;
    if (has_sfx) {
        static char sfxname[] = "sfx.bin";
        snprintf(path, sizeof path, "%s/sfx.txt", dir);
        size_t n; uint8_t *t = mb_read_file(path, &n);
        if (!t) { snprintf(msg, msgsz, "cannot read %s", path); goto done; }
        own[nown++] = t;
        uint8_t *bin; size_t bl; char tmp[256]; tmp[0] = 0;
        if (mb_sfx_compile((const char *)t, n, &bin, &bl, tmp, sizeof tmp) != 0) { snprintf(msg, msgsz, "%s", tmp); goto done; }
        own[nown++] = bin; n_sfx = (int)(bl / MB_SFX_REC_BYTES);
        if (bl) { files[nf].name = sfxname; files[nf].data = bin; files[nf].len = bl; nf++; }
    }
    if (has_music) {
        static char musname[] = "music.bin";
        snprintf(path, sizeof path, "%s/music.txt", dir);
        size_t n; uint8_t *t = mb_read_file(path, &n);
        if (!t) { snprintf(msg, msgsz, "cannot read %s", path); goto done; }
        own[nown++] = t;
        uint8_t *bin; size_t bl; char tmp[256]; tmp[0] = 0;
        if (mb_music_compile((const char *)t, n, n_sfx, &bin, &bl, tmp, sizeof tmp) != 0) { snprintf(msg, msgsz, "%s", tmp); goto done; }
        own[nown++] = bin;
        if (bl) { files[nf].name = musname; files[nf].data = bin; files[nf].len = bl; nf++; }
    }
    if (bankh) { mb_soundbank_use(NULL); mb_bankblob_free(bankh); bankh = NULL; }
    if (has_icon) {
        static char iconname[] = "icon.bin";
        snprintf(path, sizeof path, "%s/icon.png", dir);
        size_t n; uint8_t *png = mb_read_file(path, &n);
        if (!png) { snprintf(msg, msgsz, "cannot read %s", path); goto done; }
        int w, h, ch;
        uint8_t *px = stbi_load_from_memory(png, (int)n, &w, &h, &ch, 4);
        free(png);
        if (!px) { snprintf(msg, msgsz, "icon.png: cannot decode (%s)", stbi_failure_reason()); goto done; }
        if (w > MB_ICON_W || h > MB_ICON_H) { snprintf(msg, msgsz, "icon.png is %dx%d; the maximum is %dx%d", w, h, MB_ICON_W, MB_ICON_H); stbi_image_free(px); goto done; }
        uint8_t *ib = calloc(1, MB_ICON_W * MB_ICON_H / 2); own[nown++] = ib;
        uint8_t *shades = malloc((size_t)w * (size_t)h);
        art_info_t ai;
        classify_art(px, w, h, shades, &ai);
        int ox = (MB_ICON_W - w) / 2, oy = (MB_ICON_H - h) / 2;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            int idx = (y + oy) * MB_ICON_W + (x + ox), v = shades[y * w + x];
            if (idx & 1) ib[idx >> 1] |= (uint8_t)v; else ib[idx >> 1] |= (uint8_t)(v << 4);
        }
        free(shades);
        stbi_image_free(px);
        art_warnings("icon.png", &ai, msg, msgsz);
        if (ai.source >= 0 && ai.source != icon_pal)
            addmsg(msg, msgsz, "warning: icon.png is drawn in the colours of palette %d (%s) but meta.txt selects palette %d, so the icon will show in palette %d. Add 'palette: %d' to meta.txt to match", ai.source, mb_palette_name(ai.source), icon_pal, icon_pal, ai.source);
        files[nf].name = iconname; files[nf].data = ib; files[nf].len = MB_ICON_W * MB_ICON_H / 2; nf++;
    }
    if (has_cover) {
        static char covername[] = "cover.bin";
        snprintf(path, sizeof path, "%s/cover.png", dir);
        size_t n; uint8_t *png = mb_read_file(path, &n);
        if (!png) { snprintf(msg, msgsz, "cannot read %s", path); goto done; }
        int w, h, ch;
        uint8_t *px = stbi_load_from_memory(png, (int)n, &w, &h, &ch, 4);
        free(png);
        if (!px) { snprintf(msg, msgsz, "cover.png: cannot decode (%s)", stbi_failure_reason()); goto done; }
        if (w > MB_COVER_W || h > MB_COVER_H) { snprintf(msg, msgsz, "cover.png is %dx%d; the maximum is %dx%d", w, h, MB_COVER_W, MB_COVER_H); stbi_image_free(px); goto done; }
        uint8_t *cb = calloc(1, MB_COVER_BYTES); own[nown++] = cb;
        uint8_t *shades = malloc((size_t)w * (size_t)h);
        art_info_t ai;
        classify_art(px, w, h, shades, &ai);
        int ox = (MB_COVER_W - w) / 2, oy = (MB_COVER_H - h) / 2;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            int idx = (y + oy) * MB_COVER_W + (x + ox), v = shades[y * w + x];
            if (idx & 1) cb[idx >> 1] |= (uint8_t)v; else cb[idx >> 1] |= (uint8_t)(v << 4);
        }
        free(shades);
        stbi_image_free(px);
        art_warnings("cover.png", &ai, msg, msgsz);
        if (ai.source >= 0 && ai.source != icon_pal)
            addmsg(msg, msgsz, "warning: cover.png is drawn in the colours of palette %d (%s) but meta.txt selects palette %d, so the cover will show in palette %d. Add 'palette: %d' to meta.txt to match", ai.source, mb_palette_name(ai.source), icon_pal, icon_pal, ai.source);
        files[nf].name = covername; files[nf].data = cb; files[nf].len = MB_COVER_BYTES; nf++;
    }
    {
        char tmp[256]; tmp[0] = 0;
        if (mb_pack_build(files, nf, out, outlen, tmp, sizeof tmp) != 0) { snprintf(msg, msgsz, "%s", tmp); goto done; }
        rc = 0;
    }
done:
    for (int i = 0; i < nown; i++) free(own[i]);
    for (int i = 0; i < nlua; i++) free(lua[i]);
    return rc;
}

int mb_unpack_to_dir(const uint8_t *blob, size_t len, const char *dir, char *msg, size_t msgsz)
{
    mb_pack_file_t files[MB_CART_MAX_FILES];
    (void)files;
    /* parse by hand (the core's parser needs an mb_t) */
    if (len < 8 || memcmp(blob, "MBC2", 4)) { snprintf(msg, msgsz, "not a Moonboy cart (or a cart from the old 16-colour SDK)"); return -1; }
    uint32_t count = blob[4] | (blob[5] << 8) | (blob[6] << 16) | ((uint32_t)blob[7] << 24);
    size_t pos = 8;
    for (uint32_t i = 0; i < count; i++) {
        if (pos >= len) { snprintf(msg, msgsz, "truncated"); return -1; }
        unsigned nl = blob[pos++]; if (pos + nl + 4 > len) { snprintf(msg, msgsz, "truncated"); return -1; }
        char name[40]; memcpy(name, blob + pos, nl); name[nl] = 0; pos += nl;
        uint32_t l = blob[pos] | (blob[pos + 1] << 8) | (blob[pos + 2] << 16) | ((uint32_t)blob[pos + 3] << 24); pos += 4;
        if (pos + l > len) { snprintf(msg, msgsz, "truncated"); return -1; }
        char path[1024]; snprintf(path, sizeof path, "%s/%s", dir, name);
        FILE *f = fopen(path, "wb"); if (!f) { snprintf(msg, msgsz, "cannot write %s", path); return -1; }
        fwrite(blob + pos, 1, l, f); fclose(f); pos += l;
    }
    return 0;
}

long mb_dir_stamp(const char *dir)
{
    DIR *d = opendir(dir); if (!d) return 0;
    long newest = 0; struct dirent *e; char path[1024];
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        struct stat st; if (stat(path, &st) == 0 && (long)st.st_mtime > newest) newest = (long)st.st_mtime;
    }
    closedir(d); return newest;
}
