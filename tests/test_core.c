/* Core test-suite: runs headless, no SDL. Exit code 0 = all passed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define MB_MKDIR(p) _mkdir(p)
#else
#define MB_MKDIR(p) mkdir((p), 0700)
#endif
#include "moonboy.h"
#include "mb_pack.h"
#include "mb_sound.h"
#include "mb_soundbank.h"

static int g_fail = 0, g_checks = 0;
#define CHECK(cond) do { g_checks++; if (!(cond)) { g_fail++; printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_STR_HAS(hay, needle) do { g_checks++; if (!strstr((hay), (needle))) { g_fail++; printf("  FAIL %s:%d: \"%s\" not found in \"%s\"\n", __FILE__, __LINE__, (needle), (hay)); } } while (0)

/* ---- host stubs ---- */
static char g_log[4096];
static uint8_t g_led[MB_NUM_LEDS][3];
static uint8_t g_save[MB_SAVE_MAX_BYTES]; static int g_save_len;
static void h_log(void *u, const char *m) { size_t l = strlen(g_log); if (l) g_log[l++] = '|'; snprintf(g_log + l, sizeof g_log - l, "%s", m); }
static void h_led(void *u, const uint8_t rgb[MB_NUM_LEDS][3]) { memcpy(g_led, rgb, sizeof g_led); }
static int h_sr(void *u, uint32_t id, uint8_t *b, int max) { if (g_save_len < 0) return -1; memcpy(b, g_save, (size_t)g_save_len); return g_save_len; }
static int h_sw(void *u, uint32_t id, const uint8_t *b, int n) { memcpy(g_save, b, (size_t)n); g_save_len = n; return 0; }
static uint32_t h_ms(void *u) { return 12345; }

static mb_t *new_mb(void)
{
    mb_host_t h = {0}; h.log = h_log; h.led_write = h_led; h.save_read = h_sr; h.save_write = h_sw; h.millis = h_ms;
    g_log[0] = 0; g_save_len = -1; memset(g_led, 0, sizeof g_led);
    return mb_new(&h);
}

static mb_t *new_mb_keep_save(void)       /* like new_mb() but the stored save data stays */
{
    mb_host_t h = {0}; h.log = h_log; h.led_write = h_led; h.save_read = h_sr; h.save_write = h_sw; h.millis = h_ms;
    return mb_new(&h);
}

/* Build a cart image from name/source pairs (NULL-terminated list of const char* pairs, strings only). */
static uint8_t *g_img; static size_t g_imglen;
/* The 3D mode costs a second framebuffer, so a cart has to ask for it in meta.txt before the console
 * will allocate one. These tests are carts, so they ask. */
#define DEPTH_META "title: t\nid: depth-test\ndepth: on\n"

static const uint8_t *mk_cart(const char *main_src, ...)
{
    mb_pack_file_t f[16]; int n = 0;
    f[n].name = "main.lua"; f[n].data = (const uint8_t *)main_src; f[n].len = strlen(main_src); n++;
    __builtin_va_list ap; __builtin_va_start(ap, main_src);
    for (;;) {
        const char *name = __builtin_va_arg(ap, const char *); if (!name) break;
        const char *src = __builtin_va_arg(ap, const char *);
        f[n].name = name; f[n].data = (const uint8_t *)src; f[n].len = strlen(src); n++;
    }
    __builtin_va_end(ap);
    char msg[128]; free(g_img); g_img = NULL;
    if (mb_pack_build(f, n, &g_img, &g_imglen, msg, sizeof msg) != 0) { printf("pack failed: %s\n", msg); exit(2); }
    return g_img;
}
/* Today's limits, written into a test's Lua source or its expected message in place of a token.
 * These cases used to carry 44, 45, 255 and 256 as digits, and the day the palette library grew they
 * all failed at once - correctly, but a case that has to be hand-edited whenever a constant moves
 * eventually gets hand-edited wrongly. LAST_PAL is the highest palette a game may ask for, PAST_PAL
 * the first one it may not, and the same for tiles. Every cart loader below runs its source through
 * this, so a test only has to write the token. */
static const char *limits(const char *in)
{
    static char ring[8][2048];
    static int turn;
    char *o = ring[turn = (turn + 1) % 8];
    const struct { const char *tok; int val; } T[] = {
        { "LAST_PAL",  MB_NUM_PALETTES - 1 }, { "PAST_PAL",  MB_NUM_PALETTES },
        { "LAST_TILE", MB_NUM_SPRITES - 1 },  { "PAST_TILE", MB_NUM_SPRITES },
    };
    size_t n = 0;
    for (const char *p = in; *p && n + 16 < sizeof ring[0]; ) {
        int hit = 0;
        for (size_t i = 0; i < sizeof T / sizeof *T; i++) {
            size_t tl = strlen(T[i].tok);
            if (!strncmp(p, T[i].tok, tl)) {
                n += (size_t)snprintf(o + n, sizeof ring[0] - n, "%d", T[i].val);
                p += tl; hit = 1; break;
            }
        }
        if (!hit) o[n++] = *p++;
    }
    o[n] = 0;
    return o;
}

static mb_t *run_cart(const char *src, int frames)
{
    mb_t *mb = new_mb(); char err[128];
    const uint8_t *img = mk_cart(limits(src), (const char *)NULL);
    if (mb_load_cart(mb, img, g_imglen, err, sizeof err) != 0) { printf("load failed: %s\n", err); exit(2); }
    for (int i = 0; i < frames; i++) mb_tick(mb, 0);
    return mb;
}
static mb_t *run_cart_meta(const char *src, const char *meta, int frames)
{
    mb_t *mb = new_mb(); char err[128];
    const uint8_t *img = mk_cart(limits(src), "meta.txt", meta, (const char *)NULL);
    if (mb_load_cart(mb, img, g_imglen, err, sizeof err) != 0) { printf("load failed: %s\n", err); exit(2); }
    for (int i = 0; i < frames; i++) mb_tick(mb, 0);
    return mb;
}
/* reads the ACTIVE screen, which a cart chooses */
static int px(mb_t *mb, int x, int y) { return mb_pixels(mb)[y * mb_screen_w(mb) + x]; }

/* Colour ids in the framebuffer: palette * 5 + shade - 1  (shade 1 = darkest .. 5 = lightest). */
#define CID(pal, shade) ((pal) * MB_PAL_COLORS + (shade) - 1)

/* Build a cart from main.lua plus sheet.bin / map.bin and load it. */
static mb_t *load_art_cart(const char *src, const uint8_t *sheet, const uint8_t *map)
{
    src = limits(src);
    mb_pack_file_t f[3] = {{"main.lua", (const uint8_t *)src, strlen(src)},
                           {"sheet.bin", sheet, MB_SHEET_W * MB_SHEET_H / 2},
                           {"map.bin", map, MB_MAP_CELLS * (MB_TILE_BYTES + 1)}};
    char msg[160]; free(g_img); g_img = NULL;
    if (mb_pack_build(f, 3, &g_img, &g_imglen, msg, sizeof msg) != 0) { printf("pack failed: %s\n", msg); exit(2); }
    mb_t *mb = new_mb();
    if (mb_load_cart(mb, g_img, g_imglen, msg, sizeof msg) != 0) { printf("load failed: %s\n", msg); exit(2); }
    return mb;
}
/* The sheet is 128 KB and the map 192 KB now, which is far past what a stack frame will take, so
 * tests borrow these two instead of declaring their own. A test clears what it uses. */
static uint8_t *art_sheet(void)
{
    static uint8_t *p; if (!p) p = calloc(1, (size_t)MB_SHEET_W * MB_SHEET_H / 2);
    return p;
}
static uint8_t *art_map(void)
{
    static uint8_t *p; if (!p) p = calloc(1, (size_t)MB_MAP_CELLS * (MB_TILE_BYTES + 1));
    return p;
}
/* map.bin is two bytes of tile per cell, low byte first, then one palette byte per cell. */
static void map_put(uint8_t *map, int cell, int tile, int pal)
{
    map[cell * 2] = (uint8_t)tile;
    map[cell * 2 + 1] = (uint8_t)(tile >> 8);
    map[(size_t)MB_MAP_CELLS * MB_TILE_BYTES + cell] = (uint8_t)pal;
}
static uint8_t *map_pal_at(uint8_t *map, int cell) { return map + (size_t)MB_MAP_CELLS * MB_TILE_BYTES + cell; }

static void sheet_put(uint8_t *sheet, int x, int y, int v)
{
    int idx = y * MB_SHEET_W + x;
    if (idx & 1) sheet[idx >> 1] = (uint8_t)((sheet[idx >> 1] & 0xf0) | v); else sheet[idx >> 1] = (uint8_t)((sheet[idx >> 1] & 0x0f) | (v << 4));
}

static void test_gfx(void)
{
    printf("gfx (%d palettes x %d shades)\n", MB_NUM_PALETTES, MB_PAL_COLORS);
    /* sprite sheet: sprite 1 (sheet x 8..15, y 0..7) = shade 3 everywhere except its top-left pixel = 0 (see-through) */
    uint8_t *sheet = art_sheet(); memset(sheet, 0, (size_t)MB_SHEET_W * MB_SHEET_H / 2);
    for (int y = 0; y < 8; y++) for (int x = 8; x < 16; x++) sheet_put(sheet, x, y, (x == 8 && y == 0) ? 0 : 3);
    /* Cells (0,0) and (1,0) are tile 1, in palettes 0 and 7. */
    uint8_t *map = art_map(); memset(map, 0, (size_t)MB_MAP_CELLS * (MB_TILE_BYTES + 1));
    map_put(map, 0, 1, 0); map_put(map, 1, 1, 7);
    const char *src =
        "function _draw()\n cls(2)\n pset(5,5,4)\n rectfill(10,10,19,19,3)\n rect(30,10,39,19,4)\n line(50,10,59,19,1)\n"
        " circfill(80,60,5,4)\n circ(100,60,5,1)\n camera(-20,-20)\n pset(0,0,4)\n camera()\n"
        " clip(100,0,10,10)\n rectfill(0,0,159,119,3)\n clip()\n palette(5)\n pset(6,5,2)\n palette(0)\n"
        " spr(1,60,80)\n spr(1,60,90,1,1,false,false,9)\n spr(1,60,100,1,1,true,false)\n map(0,0,100,80,2,1)\n text('I',120,100,4)\n"
        " pset(-5,-5,4) pset(500,500,4) circfill(-50,-50,3,4)\n"
        " pset(130,5)\n color(1)\n pset(131,5)\n color(4)\n"
        " palette(11)\n spr(1,60,110)\n palette(0)\n palette(LAST_PAL)\n rectfill(140,40,142,42,1)\n pset(141,41,4)\n palette(0)\nend";
    mb_t *mb = load_art_cart(src, sheet, map);
    mb_tick(mb, 0);
    CHECK(mb_state(mb) == MB_STATE_RUNNING);
    CHECK(px(mb, 1, 1) == CID(0, 2));                                    /* cls(2) */
    CHECK(px(mb, 5, 5) == CID(0, 4));
    CHECK(px(mb, 10, 10) == CID(0, 3) && px(mb, 19, 19) == CID(0, 3) && px(mb, 9, 10) == CID(0, 2) && px(mb, 20, 19) == CID(0, 2));
    CHECK(px(mb, 30, 10) == CID(0, 4) && px(mb, 35, 10) == CID(0, 4) && px(mb, 39, 19) == CID(0, 4) && px(mb, 35, 15) == CID(0, 2));
    CHECK(px(mb, 50, 10) == CID(0, 1) && px(mb, 59, 19) == CID(0, 1));
    CHECK(px(mb, 80, 60) == CID(0, 4) && px(mb, 85, 60) == CID(0, 4) && px(mb, 86, 60) == CID(0, 2) && px(mb, 80, 65) == CID(0, 4) && px(mb, 80, 66) == CID(0, 2));
    CHECK(px(mb, 105, 60) == CID(0, 1) && px(mb, 100, 60) == CID(0, 2) && px(mb, 100, 65) == CID(0, 1));
    CHECK(px(mb, 20, 20) == CID(0, 4));                                  /* camera(-20,-20) */
    CHECK(px(mb, 100, 0) == CID(0, 3) && px(mb, 109, 9) == CID(0, 3) && px(mb, 110, 0) == CID(0, 2) && px(mb, 100, 10) == CID(0, 2) && px(mb, 99, 0) == CID(0, 2));   /* clip */
    CHECK(px(mb, 6, 5) == CID(5, 2));                                    /* palette(5) applies to what is drawn next */
    CHECK(px(mb, 60, 80) == CID(0, 2) && px(mb, 61, 80) == CID(0, 3) && px(mb, 67, 87) == CID(0, 3));   /* sprite 0 = see-through, shade 3 in palette 0 */
    CHECK(px(mb, 60, 90) == CID(0, 2) && px(mb, 61, 90) == CID(9, 3));   /* spr(..., palette 9) */
    CHECK(px(mb, 67, 100) == CID(0, 2) && px(mb, 66, 100) == CID(0, 3)); /* flipx: the see-through corner moves to the right */
    CHECK(px(mb, 100, 80) == CID(0, 2) && px(mb, 101, 80) == CID(0, 3));                         /* map cell (0,0): palette 0 */
    CHECK(px(mb, 108, 80) == CID(0, 2) && px(mb, 109, 80) == CID(7, 3) && px(mb, 115, 87) == CID(7, 3));   /* map cell (1,0): palette 7 */
    CHECK(px(mb, 120, 100) == CID(0, 4) && px(mb, 121, 100) == CID(0, 4) && px(mb, 122, 100) == CID(0, 4) && px(mb, 120, 101) == CID(0, 2) && px(mb, 121, 101) == CID(0, 4));   /* text "I" (Moonboy Round: 3 wide, ### on its first row) */
    CHECK(px(mb, 60, 110) == CID(0, 2) && px(mb, 61, 110) == CID(11, 3));   /* spr without a palette argument uses the current palette() */
    CHECK(px(mb, 130, 5) == CID(0, 5));                                  /* the default pen is the lightest shade */
    CHECK(px(mb, 131, 5) == CID(0, 1));                                  /* color(1) */
    {   /* the last palette in the library is reachable, whatever number that is today */
        const int last = MB_NUM_PALETTES - 1;
        CHECK(px(mb, 140, 40) == CID(last, 1) && px(mb, 141, 41) == CID(last, 4) && px(mb, 142, 42) == CID(last, 1));
    }
    for (int i = 0; i < MB_SCREEN_W * MB_SCREEN_H; i++) if (mb_pixels(mb)[i] >= MB_NUM_COLORS) { CHECK(!"colour id out of range"); break; }
    mb_free(mb);
}

static void test_text(void)
{
    printf("text (console fonts)\n");
    /* Every pixel test below selects font 3, Moonboy Round, so it stays pinned to known glyph shapes while
       the default font (0) is free to change. The default's metrics are checked separately. */
    const char *src =
        "function _draw()\n cls(2)\n font(3)\n"
        " print('w1=' .. textw('I') .. ' w2=' .. textw('HI') .. ' w3=' .. textw('') .. ' w4=' .. textw('iii') .. ' w5=' .. textw('m') .. ' w6=' .. textw('A\\nBBB') .. ' w7=' .. textw(' ') .. ' w8=' .. textw('\\195') .. ' w9=' .. textw('?') .. ' w10=' .. textw('a'))\n"
        " local r = text('II', 0, 0, 4)\n print('ret=' .. r)\n"
        " text('I', 10, 20, 4)\n"
        " text('I\\nI', 30, 20, 4)\n"
        " text('g', 50, 20, 4)\n"
        " text('i', 60, 20, 4)\n"
        " text('?', 50, 60, 4)\n text('\\195', 70, 60, 4)\n"
        " text('WIDE TEXT', 155, 115, 4)\n text('x', -20, -5, 4)\n text('x', 500, 500, 4)\n"
        "end";
    mb_t *mb = run_cart(src, 1);
    CHECK(mb_state(mb) == MB_STATE_RUNNING);
    CHECK_STR_HAS(g_log, "w1=3 w2=9 w3=0 w4=5 w5=5 w6=17 w7=3 w8=5 w9=5 w10=5");   /* each letter has its own width; 1 pixel between letters */
    CHECK_STR_HAS(g_log, "ret=8");                                                  /* text() returns the x after the last letter (and its gap) */
    /* capital I at (10,20): rows 0 and 6 are ###, rows 1..5 are .#. and the box is 9 rows tall (rows 7 and 8 stay empty) */
    CHECK(px(mb, 10, 20) == CID(0, 4) && px(mb, 11, 20) == CID(0, 4) && px(mb, 12, 20) == CID(0, 4));
    CHECK(px(mb, 10, 21) == CID(0, 2) && px(mb, 11, 21) == CID(0, 4) && px(mb, 12, 21) == CID(0, 2));
    CHECK(px(mb, 10, 26) == CID(0, 4) && px(mb, 12, 26) == CID(0, 4) && px(mb, 11, 27) == CID(0, 2) && px(mb, 11, 28) == CID(0, 2));
    /* a newline moves down one line (10 pixels) and back to the starting x */
    CHECK(px(mb, 30, 20) == CID(0, 4) && px(mb, 30, 30) == CID(0, 4) && px(mb, 32, 36) == CID(0, 4) && px(mb, 30, 29) == CID(0, 2));
    /* lower case is its own letter: g is 5 wide, has a descender on row 8 (.###.) and an empty first pixel on row 2 */
    CHECK(px(mb, 50, 22) == CID(0, 2) && px(mb, 51, 22) == CID(0, 4) && px(mb, 54, 22) == CID(0, 4));
    CHECK(px(mb, 51, 28) == CID(0, 4) && px(mb, 53, 28) == CID(0, 4) && px(mb, 50, 28) == CID(0, 2) && px(mb, 54, 28) == CID(0, 2));
    /* i is 1 pixel wide: dot on row 0, gap on row 1, stem from row 2 */
    CHECK(px(mb, 60, 20) == CID(0, 4) && px(mb, 60, 21) == CID(0, 2) && px(mb, 60, 22) == CID(0, 4) && px(mb, 61, 20) == CID(0, 2));
    /* a character the font does not have draws as ? */
    int same = 1;
    for (int y = 0; y < 9; y++) for (int x = 0; x < 5; x++) if (px(mb, 50 + x, 60 + y) != px(mb, 70 + x, 60 + y)) same = 0;
    CHECK(same);
    CHECK(px(mb, 51, 60) == CID(0, 4) && px(mb, 50, 60) == CID(0, 2));              /* the ? glyph is really there (.###. on its first row) */
    mb_free(mb);

    /* the ten console fonts: every slot has a name, a sane box, and all 95 glyphs */
    const char *fsrc =
        "function _init()\n"
        " print('n=' .. FONTS .. ' d=' .. font())\n"
        " local names = ''\n"
        " for i = 0, FONTS - 1 do names = names .. font_name(i) .. '|' end\n print(names)\n"
        " font(7) print('line7=' .. fontline() .. ' cur=' .. font())\n"
        " font(0) print('line0=' .. fontline())\n"
        " local widest = 0\n"
        " for i = 0, FONTS - 1 do font(i)\n"
        "   for c = 32, 126 do local w = textw(string.char(c)) if w > widest then widest = w end end\n end\n"
        " print('fits=' .. tostring(widest <= 16) .. ' widest=' .. widest)\n"
        " font(0)\n print('empty=' .. font_name(8) .. font_name(-1))\nend\nfunction _draw() end";
    mb = run_cart(fsrc, 1);
    CHECK(mb_state(mb) == MB_STATE_RUNNING);
    CHECK_STR_HAS(g_log, "n=8 d=0");                                                /* eight fonts; every cart starts on font 0 */
    CHECK_STR_HAS(g_log, "Chunky Sans|");                                           /* font 0 is the default */
    CHECK_STR_HAS(g_log, "Moonboy Round|");                                         /* the console's own font is still in the set */
    CHECK_STR_HAS(g_log, "line7=10 cur=7");
    CHECK_STR_HAS(g_log, "line0=8");
    CHECK_STR_HAS(g_log, "fits=true");                                              /* no glyph is wider than MB_FONT_MAX_W */
    CHECK_STR_HAS(g_log, "empty=");
    mb_free(mb);

    /* a font number outside 0..FONTS-1 is an error, like a palette or a shade */
    const char *fbad[] = { "font(8)", "font(-1)" };
    for (int i = 0; i < 2; i++) {
        char code[128]; snprintf(code, sizeof code, "function _draw() %s end", fbad[i]);
        mb = run_cart(code, 1);
        CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), "font must be 0..7");
        mb_free(mb);
    }

    /* the error screen: header bar, wrapped message, long unbroken words and very long messages must all stay on screen */
    const char *bad[] = {
        "function _draw() error('" "a very long message with many words so that it needs to wrap onto several lines and more lines than the screen holds, "
            "again and again and again and again and again and again and again and again and again and again and again and again') end",
        "function _draw() error('" "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW') end",
        "function _draw() error('line one\\nline two\\n\\n\\nline five') end",
    };
    for (int i = 0; i < 3; i++) {
        mb = run_cart(bad[i], 2);
        CHECK(mb_state(mb) == MB_STATE_ERROR);
        mb_tick(mb, 0);
        int SW = mb_screen_w(mb), SH = mb_screen_h(mb);
        CHECK(px(mb, 0, 0) == CID(0, 4) && px(mb, SW - 1, 10) == CID(0, 4));        /* header bar: rows 0..10 */
        CHECK(px(mb, SW - 1, 11) == CID(0, 1) && px(mb, SW - 1, SH - 1) == CID(0, 1)); /* background below it */
        int lit = 0;
        for (int y = SH - 11; y < SH - 1; y++) for (int x = 3; x < 100; x++) if (px(mb, x, y) == CID(0, 4)) lit++;
        CHECK(lit > 30);                                                           /* the "A: RESTART CART" line */
        for (int j = 0; j < MB_SCREEN_W * MB_SCREEN_H; j++) if (mb_pixels(mb)[j] >= MB_NUM_COLORS) { CHECK(!"colour id out of range"); break; }
        mb_free(mb);
    }
}

static void test_palette_api(void)
{
    printf("palette / map / sheet API\n");
    const char *src =
        "function _init()\n"
        " print(palette())\n palette(LAST_PAL) print(palette())\n cls() print(pget(0,0), ppal(0,0))\n"
        " pset(3,3,4) print(pget(3,3), ppal(3,3))\n print(pget(-1,0), ppal(-1,0), pget(SCREEN_W,0), pget(0,SCREEN_H))\n"
        " mset(2,2,7,5) print(mget(2,2), mpal(2,2))\n mset(2,2,9) print(mget(2,2), mpal(2,2))\n print(mget(99,0), mpal(99,0), mget(-1,-1))\n"
        " sset(0,0,3) print(sget(0,0))\n sset(0,0,0) print(sget(0,0))\n print(sget(500,0), sget(0,500))\n"
        " print(type(PALETTES), PALETTES, depth ~= nil, stereo())\n"
        " print(pcall(pal, 1, 2))\nend\nfunction _draw() end";
    mb_t *mb = run_cart(src, 1);
    CHECK(mb_state(mb) == MB_STATE_RUNNING);
    {
        char want[200];
        const int last = MB_NUM_PALETTES - 1;
        snprintf(want, sizeof want,
                 "0|%d|1\t%d|4\t%d|0\t0\t0\t0|7\t5|9\t5|0\t0\t0|3|0|0\t0|number\t%d\ttrue\tfalse|false\t",
                 last, last, last, MB_NUM_PALETTES);
        CHECK_STR_HAS(g_log, want);
    }
    CHECK_STR_HAS(g_log, "does not exist on Moonboy");
    mb_free(mb);

    /* every misuse is a clear error, not a silent clamp */
    static const struct { const char *code; const char *has; } bad[] = {
        {"pset(1,1,0)", "shade must be 1"}, {"pset(1,1,6)", "shade must be 1"}, {"cls(0)", "shade must be 1"}, {"color(6)", "shade must be 1"},
        {"rectfill(0,0,5,5,9)", "shade must be 1"}, {"text('A',0,0,16)", "shade must be 1"},
        {"palette(PAST_PAL)", "palette must be 0..LAST_PAL"}, {"palette(-1)", "palette must be 0..LAST_PAL"},
        {"spr(1,0,0,1,1,false,false,PAST_PAL)", "palette must be 0..LAST_PAL"},
        {"mset(0,0,PAST_TILE)", "tile must be 0..LAST_TILE"}, {"mset(0,0,1,PAST_PAL)", "palette must be 0..LAST_PAL"},
        {"sset(0,0,6)", "0 (see-through)"}, {"sset(0,0,-1)", "0 (see-through)"},
        {"depth(9)", "depth must be -8..8"}, {"depth(-9)", "depth must be -8..8"},
        {"pal(1,2)", "does not exist on Moonboy"}, {"palt(0,false)", "does not exist on Moonboy"}, {"palset(1,2)", "does not exist on Moonboy"},
    };
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        char code[200]; snprintf(code, sizeof code, "function _draw() %s end", bad[i].code);
        mb = run_cart(code, 1);
        if (mb_state(mb) != MB_STATE_ERROR) printf("  (no error for: %s)\n", bad[i].code);
        CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), limits(bad[i].has));
        mb_free(mb);
    }

    /* the pen and the palette start from the same state in every cart: palette 0, lightest shade, cls() = shade 1 */
    mb = run_cart("function _draw() cls() pset(1,1) end", 1);
    CHECK(px(mb, 0, 0) == CID(0, 1) && px(mb, 1, 1) == CID(0, 5));
    mb_free(mb);
}

/* a cart that loads but ends up in the error state: returns the console so the caller can look at the message */
static mb_t *load_bad(const mb_pack_file_t *f, int n)
{
    char msg[160]; free(g_img); g_img = NULL;
    if (mb_pack_build(f, n, &g_img, &g_imglen, msg, sizeof msg) != 0) { printf("pack failed: %s\n", msg); exit(2); }
    mb_t *mb = new_mb();
    if (mb_load_cart(mb, g_img, g_imglen, msg, sizeof msg) != 0) { printf("load failed: %s\n", msg); exit(2); }
    return mb;
}

static void write_text(const char *dir, const char *name, const char *text)
{
    char path[512]; snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "wb"); if (!f) { printf("cannot write %s\n", path); exit(2); }
    fputs(text, f); fclose(f);
}

static void test_cart_art_rules(void)
{
    printf("cart art rules\n");
    const char *src = "function _draw() end";
    uint8_t *sheet = art_sheet(); memset(sheet, 0, (size_t)MB_SHEET_W * MB_SHEET_H / 2);
    uint8_t *map = art_map(); memset(map, 0, (size_t)MB_MAP_CELLS * (MB_TILE_BYTES + 1));
    char err[160]; mb_t *mb;

    /* Sizes, not sizeof: these are pointers now, and sizeof a pointer is eight. */
    const size_t SHEET_BYTES = (size_t)MB_SHEET_W * MB_SHEET_H / 2;
    const size_t MAP_BYTES   = (size_t)MB_MAP_CELLS * (MB_TILE_BYTES + 1);
    mb_pack_file_t ok[3] = {{"main.lua", (const uint8_t *)src, strlen(src)},
                            {"sheet.bin", sheet, (uint32_t)SHEET_BYTES}, {"map.bin", map, (uint32_t)MAP_BYTES}};
    mb = load_bad(ok, 3); CHECK(mb_state(mb) != MB_STATE_ERROR); mb_free(mb);

    /* a sprite pixel above shade 5 is refused (it was colour 5 of 16 in the old model) */
    sheet[10] = 0x60;
    mb = load_bad(ok, 3); CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), "sheet.bin pixel 20 holds 6"); mb_free(mb);
    sheet[10] = 0x06;
    mb = load_bad(ok, 3); CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), "sheet.bin pixel 21 holds 6"); mb_free(mb);
    sheet[10] = 0x54;                                                    /* shades 5 and 4 are fine */
    mb = load_bad(ok, 3); CHECK(mb_state(mb) != MB_STATE_ERROR); mb_free(mb);
    sheet[10] = 0;

    /* a map cell one past the last palette is refused; so is an old 4096-byte map.bin, and a wrong-sized sheet */
    {
        char want[64];
        snprintf(want, sizeof want, "map.bin cell 7 uses palette %d", MB_NUM_PALETTES);
        *map_pal_at(map, 7) = (uint8_t)MB_NUM_PALETTES;
        mb = load_bad(ok, 3); CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), want); mb_free(mb);
        *map_pal_at(map, 7) = (uint8_t)(MB_NUM_PALETTES - 1);
        mb = load_bad(ok, 3); CHECK(mb_state(mb) != MB_STATE_ERROR); mb_free(mb);   /* the last palette is fine */
    }
    *map_pal_at(map, 7) = 0;
    {   /* a map.bin from before tiles needed two bytes is refused, and says what it expected */
        char want[80];
        snprintf(want, sizeof want, "map.bin is %d bytes, expected %d", 2 * MB_MAP_CELLS, (int)MAP_BYTES);
        mb_pack_file_t oldmap[3] = {{"main.lua", (const uint8_t *)src, strlen(src)},
                                    {"sheet.bin", sheet, (uint32_t)SHEET_BYTES}, {"map.bin", map, 2 * MB_MAP_CELLS}};
        mb = load_bad(oldmap, 3); CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), want); mb_free(mb);
    }
    mb_pack_file_t oldsheet[2] = {{"main.lua", (const uint8_t *)src, strlen(src)}, {"sheet.bin", sheet, (uint32_t)SHEET_BYTES - 1}};
    mb = load_bad(oldsheet, 2); CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), "sheet.bin is"); mb_free(mb);

    /* games cannot carry their own colour table */
    mb_pack_file_t pf[2] = {{"main.lua", (const uint8_t *)src, strlen(src)}, {"palette.bin", (const uint8_t *)"0123456789abcdef0123456789abcdef", 32}};
    mb = load_bad(pf, 2); CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), "palette.bin"); CHECK_STR_HAS(mb_error(mb), "cannot define colours"); mb_free(mb);

    /* a cart built for the old 16-colour console is refused with a friendly message */
    uint8_t old[16] = {'M', 'B', 'C', '1', 0, 0, 0, 0};
    mb = new_mb(); CHECK(mb_load_cart(mb, old, sizeof old, err, sizeof err) != 0); CHECK_STR_HAS(err, "16-colour"); mb_free(mb);

    /* the packer: palette.txt is refused, map.csv takes "tile" or "tile:palette", and rejects palette 45 */
    /* a scratch directory, made the same way on every platform (mkdtemp and /tmp are not portable) */
    char dir[256]; int made = 0;
    { const char *base = getenv("TMPDIR"); if (!base) base = getenv("TEMP"); if (!base) base = getenv("TMP");
      if (!base) base = ".";
      for (int i = 0; i < 200 && !made; i++) {
          snprintf(dir, sizeof dir, "%s/mbtest_%d_%d", base, (int)getpid(), i);
          if (MB_MKDIR(dir) == 0) made = 1;
      } }
    if (!made) { printf("could not make a scratch directory\n"); exit(2); }
    uint8_t *o; size_t ol; char msg[400];
    write_text(dir, "main.lua", "function _draw() end");
    write_text(dir, "palette.txt", "000000\n");
    CHECK(mb_pack_dir(dir, &o, &ol, msg, sizeof msg) != 0); CHECK_STR_HAS(msg, "palette.txt is not supported");
    char path[600]; snprintf(path, sizeof path, "%s/palette.txt", dir); remove(path);
    {
        char row[64];
        snprintf(row, sizeof row, "1,2:7,0\n3,0,%d\n", MB_NUM_PALETTES - 1);
        write_text(dir, "map.csv", row);
    }
    CHECK(mb_pack_dir(dir, &o, &ol, msg, sizeof msg) == 0);
    mb = new_mb(); CHECK(mb_load_cart(mb, o, ol, err, sizeof err) == 0); mb_tick(mb, 0);
    CHECK(mb_state(mb) == MB_STATE_RUNNING);
    mb_free(mb); free(o);
    {
        char row[64], want[64];
        snprintf(row, sizeof row, "1,2:%d\n", MB_NUM_PALETTES);
        snprintf(want, sizeof want, "palette %d is out of range", MB_NUM_PALETTES);
        write_text(dir, "map.csv", row);
        CHECK(mb_pack_dir(dir, &o, &ol, msg, sizeof msg) != 0); CHECK_STR_HAS(msg, want);
    }
    {   /* a tile number past the sheet is refused; 300 used to be past it and is not any more */
        char row[64];
        snprintf(row, sizeof row, "1,%d\n", MB_NUM_SPRITES);
        write_text(dir, "map.csv", row);
        CHECK(mb_pack_dir(dir, &o, &ol, msg, sizeof msg) != 0);
    }
    snprintf(path, sizeof path, "%s/map.csv", dir); remove(path);
    snprintf(path, sizeof path, "%s/main.lua", dir); remove(path);
    rmdir(dir);
}

static void test_stereo(void)
{
    printf("3D anaglyph\n");
    const char *src =
        "function _draw()\n cls(1)\n depth(3)\n rectfill(50,50,59,59,4)\n depth(-2)\n pset(100,20,4)\n local a = pget(100,20)\n depth(0)\n pset(10,10,4)\n"
        " print(pget(53,50), a, stereo())\nend";
    /* 3D off: one image, nothing shifted, the right buffer is not used */
    mb_t *mb = run_cart(src, 1);
    CHECK(!mb_stereo(mb) && !mb_stereo_active(mb));
    CHECK(px(mb, 50, 50) == CID(0, 4) && px(mb, 59, 59) == CID(0, 4) && px(mb, 49, 50) == CID(0, 1) && px(mb, 100, 20) == CID(0, 4));
    CHECK_STR_HAS(g_log, "4\t4\tfalse");
    mb_free(mb);

    /* 3D on: left eye shifted by +depth, right eye by -depth */
    mb = new_mb(); char err[128]; const uint8_t *img = mk_cart(src, "meta.txt", DEPTH_META, (const char *)NULL);
    mb_set_stereo(mb, 1); CHECK(mb_stereo(mb) && !mb_stereo_active(mb));
    CHECK(mb_load_cart(mb, img, g_imglen, err, sizeof err) == 0);
    mb_tick(mb, 0);
    CHECK(mb_state(mb) == MB_STATE_RUNNING && mb_stereo_active(mb));
    const uint8_t *L = mb_pixels(mb), *R = mb_pixels_right(mb);
    #define LP(x, y) L[(y) * MB_SCREEN_W + (x)]
    #define RP(x, y) R[(y) * MB_SCREEN_W + (x)]
    CHECK(LP(53, 50) == CID(0, 4) && LP(62, 59) == CID(0, 4) && LP(52, 50) == CID(0, 1) && LP(63, 50) == CID(0, 1));   /* 50..59 + 3 */
    CHECK(RP(47, 50) == CID(0, 4) && RP(56, 59) == CID(0, 4) && RP(46, 50) == CID(0, 1) && RP(57, 50) == CID(0, 1));   /* 50..59 - 3 */
    CHECK(LP(98, 20) == CID(0, 4) && LP(100, 20) == CID(0, 1) && RP(102, 20) == CID(0, 4) && RP(100, 20) == CID(0, 1));   /* depth(-2) */
    CHECK(LP(10, 10) == CID(0, 4) && RP(10, 10) == CID(0, 4));           /* depth(0): both eyes agree */
    CHECK_STR_HAS(g_log, "4\t4\ttrue");                                   /* pget finds what pset drew, also in 3D */
    mb_tick(mb, 0);                                                      /* depth resets before every _draw: same picture again */
    CHECK(LP(53, 50) == CID(0, 4) && LP(52, 50) == CID(0, 1));
    mb_free(mb);

    /* a cart that never calls depth() looks exactly the same with 3D on */
    const char *flat = "function _draw() cls(2) rectfill(20,20,40,40,4) circfill(80,60,9,3) end";
    mb_t *a = run_cart_meta(flat, DEPTH_META, 1);
    mb_t *b = new_mb(); img = mk_cart(flat, "meta.txt", DEPTH_META, (const char *)NULL);
    mb_set_stereo(b, 1); CHECK(mb_load_cart(b, img, g_imglen, err, sizeof err) == 0); mb_tick(b, 0);
    CHECK(!mb_stereo_active(b));
    CHECK(memcmp(mb_pixels(a), mb_pixels(b), MB_SCREEN_W * MB_SCREEN_H) == 0);
    CHECK(memcmp(mb_pixels(b), mb_pixels_right(b), MB_SCREEN_W * MB_SCREEN_H) == 0);   /* both eyes identical */
    mb_free(a); mb_free(b);

    /* clipping applies per eye */
    mb = new_mb(); img = mk_cart("function _draw() cls(1) depth(4) clip(0,0,10,10) rectfill(0,0,40,40,4) end", "meta.txt", DEPTH_META, (const char *)NULL);
    mb_set_stereo(mb, 1); CHECK(mb_load_cart(mb, img, g_imglen, err, sizeof err) == 0); mb_tick(mb, 0);
    L = mb_pixels(mb); R = mb_pixels_right(mb);
    CHECK(LP(9, 5) == CID(0, 4) && LP(10, 5) == CID(0, 1) && LP(3, 5) == CID(0, 1) && LP(4, 5) == CID(0, 4) && RP(3, 5) == CID(0, 4) && RP(9, 5) == CID(0, 4) && RP(10, 5) == CID(0, 1));
    mb_free(mb);

    /* switching 3D on while a cart runs: the right image starts as a copy of the left one, then follows it */
    mb = run_cart("function _draw() cls(2) rectfill(30,30,50,50,4) end", 1);
    mb_set_stereo(mb, 1);
    CHECK(memcmp(mb_pixels(mb), mb_pixels_right(mb), MB_SCREEN_W * MB_SCREEN_H) == 0);
    mb_set_stereo(mb, 0); CHECK(!mb_stereo(mb));
    mb_free(mb);

    /* the error screen is always flat */
    mb = new_mb(); img = mk_cart("function _draw() depth(5) error('x') end", "meta.txt", DEPTH_META, (const char *)NULL);
    mb_set_stereo(mb, 1); CHECK(mb_load_cart(mb, img, g_imglen, err, sizeof err) == 0); mb_tick(mb, 0);
    CHECK(mb_state(mb) == MB_STATE_ERROR);
    CHECK(memcmp(mb_pixels(mb), mb_pixels_right(mb), MB_SCREEN_W * MB_SCREEN_H) == 0);
    mb_free(mb);

    /* the mix: red from the left image's brightness, green and blue from the right image */
    uint8_t l[3] = {200, 100, 50}, r[3] = {10, 150, 250}, o[3];
    mb_anaglyph_rgb(l, r, o);
    CHECK(o[0] == mb_anaglyph_red(l) && o[1] == 150 && o[2] == 250);
    uint8_t white[3] = {255, 255, 255}, black[3] = {0, 0, 0};
    CHECK(mb_anaglyph_red(white) == 255 && mb_anaglyph_red(black) == 0);
    mb_anaglyph_rgb(white, white, o); CHECK(o[0] == 255 && o[1] == 255 && o[2] == 255);   /* same picture in both eyes stays white */
    mb_anaglyph_rgb(black, black, o); CHECK(o[0] == 0 && o[1] == 0 && o[2] == 0);
    #undef LP
    #undef RP
}

static void test_lifecycle_input_errors(void)
{
    printf("lifecycle / input / errors\n");
    mb_t *mb = run_cart("n=0\nfunction _init() print('init') end\nfunction _update() n=n+1 end\nfunction _draw() cls(2) print(n, time(), frames()) end", 3);
    CHECK(mb_state(mb) == MB_STATE_RUNNING && mb_frame_count(mb) == 3);
    CHECK_STR_HAS(g_log, "init|1\t0.0\t0|2\t0.016666");
    CHECK(px(mb, 0, 0) == CID(0, 2));
    mb_free(mb);

    mb = new_mb(); char err[128];
    const uint8_t *img = mk_cart("function _update() if btnp(A) then print('P') end if btn(LEFT) then print('L') end if btn(START) and not btn(A) then print('S') end end function _draw() end", (const char *)NULL);
    CHECK(mb_load_cart(mb, img, g_imglen, err, sizeof err) == 0);
    uint32_t seq[] = {0, 1u << MB_A, 1u << MB_A, (1u << MB_A) | (1u << MB_LEFT), 0, 1u << MB_A, 1u << MB_START};
    for (unsigned i = 0; i < sizeof seq / sizeof seq[0]; i++) mb_tick(mb, seq[i]);
    CHECK(strcmp(g_log, "P|L|P|S") == 0);
    mb_free(mb);

    mb = run_cart("function _update() error('boom') end function _draw() end", 1);
    CHECK(mb_state(mb) == MB_STATE_ERROR);
    CHECK_STR_HAS(mb_error(mb), "main.lua:1:"); CHECK_STR_HAS(mb_error(mb), "boom");
    int lit = 0; for (int i = 0; i < MB_SCREEN_W * MB_SCREEN_H; i++) lit += mb_pixels(mb)[i] != CID(MB_UI_PALETTE, 1);
    CHECK(lit > 200);                                                    /* error screen is drawn */
    mb_tick(mb, 0); mb_tick(mb, 1u << MB_A);                             /* A restarts */
    CHECK(mb_state(mb) == MB_STATE_RUNNING && mb_frame_count(mb) == 0);
    mb_tick(mb, 0); CHECK(mb_state(mb) == MB_STATE_ERROR);
    mb_free(mb);

    mb = run_cart("function _update() while true do end end", 1);
    CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), "ran too long");
    mb_free(mb);

    mb = run_cart("function _init() t={} for i=1,1e6 do t[i]=i end end function _draw() end", 1);
    CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), "not enough memory");
    CHECK(mb_lua_mem_peak(mb) <= MB_LUA_MEM_LIMIT);
    mb_free(mb);

    mb = run_cart("x = = 1", 1);
    CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), "main.lua:1:");
    mb_free(mb);

    mb = run_cart("print('hi')", 1);
    CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), "_update");
    mb_free(mb);

    mb = run_cart("\x1bLua\x54\x00garbage", 1);                         /* precompiled bytecode must be refused */
    CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), "binary");
    mb_free(mb);

    mb = run_cart("function _draw() local x = nil; x.y = 1 end", 1);
    CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), "main.lua:1:");
    mb_free(mb);
}

static void test_sandbox_include_save_led(void)
{
    printf("sandbox / include / save / led\n");
    mb_t *mb = run_cart("print(load, dofile, loadfile, io, os, require, package, debug, string.dump, math.random, utf8)\nprint(type(coroutine), type(table), type(string), type(math))\nfunction _draw() end", 1);
    CHECK(mb_state(mb) == MB_STATE_RUNNING);
    CHECK_STR_HAS(g_log, "nil\tnil\tnil\tnil\tnil\tnil\tnil\tnil\tnil\tnil\tnil|table\ttable\ttable\ttable");
    mb_free(mb);

    mb = new_mb(); char err[128];
    const uint8_t *img = mk_cart("local m = include('lib')\nprint(m.bg, include('lib') == include('lib.lua'))\nfunction _draw() cls(m.bg) end", "lib.lua", "return {bg=3}", (const char *)NULL);
    CHECK(mb_load_cart(mb, img, g_imglen, err, sizeof err) == 0); mb_tick(mb, 0);
    CHECK(mb_state(mb) == MB_STATE_RUNNING); CHECK_STR_HAS(g_log, "3\ttrue"); CHECK(px(mb, 0, 0) == CID(0, 3));
    mb_free(mb);

    mb = run_cart("include('nope')", 1);
    CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), "no file 'nope.lua'");
    mb_free(mb);
    mb = run_cart("include('../x')", 1);
    CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), "bad file name");
    mb_free(mb);

    mb = run_cart("function _init() print(loaddata()) print(savedata('hello')) print(loaddata()) end function _draw() end", 1);
    CHECK_STR_HAS(g_log, "nil|true|hello");
    mb_free(mb);
    mb = run_cart("function _init() savedata(string.rep('x', 5000)) end function _draw() end", 1);
    CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), "byte limit");
    mb_free(mb);

    mb = run_cart("function _init() led(1, 10, 20, 300) ledall(0,0,0) led(2, 1, 2, 3) end function _draw() end", 1);
    CHECK(g_led[2][0] == 1 && g_led[2][1] == 2 && g_led[2][2] == 3 && g_led[1][2] == 0);
    mb_free(mb);
    mb = run_cart("function _init() led(1, 10, 20, 300) end function _draw() end", 1);
    CHECK(g_led[1][0] == 10 && g_led[1][1] == 20 && g_led[1][2] == 255);   /* clamped */
    mb_free(mb);
    mb = run_cart("function _init() led(4, 0,0,0) end function _draw() end", 1);
    CHECK(mb_state(mb) == MB_STATE_ERROR);
    mb_free(mb);
}

static void test_cart_format(void)
{
    printf("cart format\n");
    mb_t *mb = new_mb(); char err[128];
    uint8_t junk[16] = "NOPE";
    CHECK(mb_load_cart(mb, junk, sizeof junk, err, sizeof err) != 0); CHECK_STR_HAS(err, "bad header");
    const uint8_t *img = mk_cart("function _draw() end", (const char *)NULL);
    CHECK(mb_load_cart(mb, img, g_imglen - 5, err, sizeof err) != 0); CHECK_STR_HAS(err, "truncated");
    CHECK(mb_load_cart(mb, img, g_imglen, err, sizeof err) == 0);
    mb_free(mb);
    mb_pack_file_t f = {"lib.lua", (const uint8_t *)"x=1", 3}; uint8_t *o; size_t ol; char msg[128];
    CHECK(mb_pack_build(&f, 1, &o, &ol, msg, sizeof msg) == 0);
    mb = new_mb(); CHECK(mb_load_cart(mb, o, ol, err, sizeof err) != 0); CHECK_STR_HAS(err, "no main.lua");
    mb_free(mb); free(o);
}

static uint32_t audio_crc(mb_t *mb, int frames, int16_t *keep, int keep_n, int *kept)
{
    uint32_t h = 2166136261u; int16_t buf[MB_AUDIO_RATE / 60 + 1]; *kept = 0;
    for (int i = 0; i < frames; i++) {
        mb_tick(mb, 0);
        int n = MB_AUDIO_RATE / 60;
        mb_audio_render(mb, buf, n);
        for (int k = 0; k < n; k++) {
            h = (h ^ (uint8_t)buf[k]) * 16777619u; h = (h ^ (uint8_t)(buf[k] >> 8)) * 16777619u;
            if (keep && *kept < keep_n) keep[(*kept)++] = buf[k];
        }
    }
    return h;
}

static void tb_select(void);       /* the small test bank, defined with the instrument tests */
static void tb_deselect(void);

static void test_audio(void)
{
    printf("audio\n");
    tb_select();                                                           /* instrument 0 = a looped square, 344.5 Hz at key 60 */
    mb_t *mb = run_cart("function _init() inote(0, 60, 30, 15) end function _draw() end", 0);
    static int16_t s[40000]; int kept;
    uint32_t crc = audio_crc(mb, 40, s, 40000, &kept);
    int peak = 0, flips = 0, lastneg = -1;
    for (int i = 0; i < kept; i++) { int a = s[i] < 0 ? -s[i] : s[i]; if (a > peak) peak = a; }
    CHECK(peak > 5000 && peak < 32768);
    for (int i = 2000; i < 9000; i++) { int neg = s[i] < 0; if (lastneg >= 0 && neg != lastneg) flips++; lastneg = neg; }
    printf("    peak=%d zero-crossings in 7000 samples=%d\n", peak, flips);
    CHECK(flips >= 216 && flips <= 222);                                   /* 344.5 Hz: 2*344.5*7000/22050 = 218.7 */
    int tail = 0; for (int i = kept - 200; i < kept; i++) tail |= s[i];
    CHECK(tail == 0);                                                      /* the note ended and released: silence */
    mb_free(mb);

    mb_t *a = run_cart("function _init() inote(0, 60, 20, 12) inote(1, 64, 20, 8) inote(3, 59, 20, 8) end function _draw() end", 0);
    mb_t *b = run_cart("function _init() inote(0, 60, 20, 12) inote(1, 64, 20, 8) inote(3, 59, 20, 8) end function _draw() end", 0);
    uint32_t ca = audio_crc(a, 30, NULL, 0, &kept), cb = audio_crc(b, 30, NULL, 0, &kept);
    CHECK(ca == cb && crc != 0);
    mb_free(a); mb_free(b);

    /* tone(), note() and duty() belonged to a chip-style synthesizer that Moonboy does not have: they say what to use instead */
    const char *gone[3] = {"tone(0, 440, 30, 15)", "note(0, 69, 10, 15)", "duty(1, 0)"};
    const char *name[3] = {"tone() does not exist", "note() does not exist", "duty() does not exist"};
    for (int k = 0; k < 3; k++) {
        char src[160]; snprintf(src, sizeof src, "function _init() %s end function _draw() end", gone[k]);
        mb = run_cart(src, 0);
        CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), name[k]); CHECK_STR_HAS(mb_error(mb), "inote(instrument");
        mb_free(mb);
    }

    mb = run_cart("function _init() inote(0, 60, 10, 15) silence() end function _draw() end", 0);
    audio_crc(mb, 5, s, 40000, &kept);
    int tail2 = 0; for (int i = kept - 300; i < kept; i++) tail2 |= s[i]; CHECK(tail2 == 0);
    mb_free(mb);
    tb_deselect();
}

static void test_touch(void)
{
    printf("touch\n");
    mb_t *mb = new_mb(); char err[128];
    const uint8_t *img = mk_cart("function _update() local x,y=touch() if x then print('D'..x..','..y) end local px,py=touchp() if px then print('P'..px..','..py) end local rx,ry=touchr() if rx then print('R'..rx..','..ry) end if touch()==nil and not touchp() and not touchr() then print('-') end end function _draw() end", (const char *)NULL);
    CHECK(mb_load_cart(mb, img, g_imglen, err, sizeof err) == 0);
    mb_tick(mb, 0);                                                  /* no touch: three nils */
    mb_set_touch(mb, 1, 10, 20); mb_tick(mb, 0);                     /* press */
    mb_set_touch(mb, 1, 11, 21); mb_tick(mb, 0);                     /* held, moved */
    mb_set_touch(mb, 0, 0, 0);   mb_tick(mb, 0);                     /* release: last position reported */
    mb_tick(mb, 0);                                                  /* idle again */
    mb_set_touch(mb, 1, -50, 9999); mb_tick(mb, 0);                  /* clamped to the screen */
    {
        char want[96];
        snprintf(want, sizeof want, "-|D10,20|P10,20|D11,21|R11,21|-|D0,%d|P0,%d",
                 mb_screen_h(mb) - 1, mb_screen_h(mb) - 1);
        CHECK(strcmp(g_log, want) == 0);
    }
    mb_free(mb);

    mb = run_cart("function _update() print(type(touch()), select('#', touch())) end function _draw() end", 1);
    CHECK_STR_HAS(g_log, "nil\t1");
    mb_free(mb);

    /* a reset (cart restart) drops any touch state */
    mb = new_mb(); img = mk_cart("function _update() if touch() then print('T') end end function _draw() end", (const char *)NULL);
    CHECK(mb_load_cart(mb, img, g_imglen, err, sizeof err) == 0);
    mb_set_touch(mb, 1, 5, 5); mb_tick(mb, 0); mb_reset(mb); mb_set_touch(mb, 0, 0, 0); mb_tick(mb, 0);
    CHECK(strcmp(g_log, "T") == 0);
    mb_free(mb);
}

static int mem_rd(void *user, size_t off, void *buf, size_t n) { memcpy(buf, (const uint8_t *)user + off, n); return 0; }

static void test_meta_and_save_id(void)
{
    printf("cart meta / save id\n");
    mb_meta_t m;
    memset(&m, 0, sizeof m);
    int bad = mb_meta_parse_text("title: MY GAME\nAuthor:  Ann \r\nversion: 1.2\n; a comment\ndescription: Hello there\nid: ann.my-game\n", strlen("title: MY GAME\nAuthor:  Ann \r\nversion: 1.2\n; a comment\ndescription: Hello there\nid: ann.my-game\n"), &m);
    CHECK(bad == 0 && strcmp(m.title, "MY GAME") == 0 && strcmp(m.author, "Ann") == 0 && strcmp(m.version, "1.2") == 0);
    CHECK(strcmp(m.description, "Hello there") == 0 && m.has_id && strcmp(m.id, "ann.my-game") == 0);
    CHECK(m.save_id == mb_save_id_from_text("ann.my-game") && m.save_id != mb_save_id_from_text("ann.my-game2"));

    memset(&m, 0, sizeof m);
    bad = mb_meta_parse_text("OLD STYLE\nthe description\n", strlen("OLD STYLE\nthe description\n"), &m);               /* the first form of meta.txt */
    CHECK(bad == 0 && strcmp(m.title, "OLD STYLE") == 0 && strcmp(m.description, "the description") == 0 && !m.has_id);

    memset(&m, 0, sizeof m);
    bad = mb_meta_parse_text("title: X\nid: Bad Id!\nnonsense line\nauthor: A\n", strlen("title: X\nid: Bad Id!\nnonsense line\nauthor: A\n"), &m);   /* invalid id and a stray line are counted, not fatal */
    CHECK(bad == 2 && !m.has_id && strcmp(m.title, "X") == 0 && strcmp(m.author, "A") == 0);

    memset(&m, 0, sizeof m);
    mb_meta_parse_text("title: 123456789012345678901234567890\n", strlen("title: 123456789012345678901234567890\n"), &m);              /* long values are cut to fit */
    CHECK(strlen(m.title) == sizeof m.title - 1);

    /* a cart with meta.txt and icon.bin */
    uint8_t icon[MB_ICON_W * MB_ICON_H / 2]; memset(icon, 0x12, sizeof icon);
    const char *meta1 = "title: SAVER\nid: test.saver\n";
    mb_pack_file_t f[4]; char msg[128]; uint8_t *img = NULL; size_t il = 0;
    const char *src1 = "function _update() end function _draw() end", *src2 = "function _update() x=1 end function _draw() end";
    f[0].name = "main.lua"; f[0].data = (const uint8_t *)src1; f[0].len = strlen(src1);
    f[1].name = "meta.txt"; f[1].data = (const uint8_t *)meta1; f[1].len = strlen(meta1);
    f[2].name = "icon.bin"; f[2].data = icon; f[2].len = sizeof icon;
    CHECK(mb_pack_build(f, 3, &img, &il, msg, sizeof msg) == 0);
    CHECK(mb_cart_meta_blob(img, il, &m) == 0 && strcmp(m.title, "SAVER") == 0 && m.has_icon && m.icon[0] == 0x12 && m.icon[sizeof icon - 1] == 0x12);
    memset(&m, 0, sizeof m);
    CHECK(mb_cart_meta(mem_rd, img, il, &m) == 0 && strcmp(m.title, "SAVER") == 0 && m.has_icon);   /* same through a stream reader */
    CHECK(mb_cart_meta_blob(img, 5, &m) != 0);                                                        /* truncated image is refused */

    mb_t *a = new_mb(); char err[128];
    CHECK(mb_load_cart(a, img, il, err, sizeof err) == 0);
    uint32_t id_a = mb_save_id(a), cart_a = mb_cart_id(a);
    CHECK(id_a == mb_save_id_from_text("test.saver"));
    /* rebuild with different code: the cart hash changes, the save id does not */
    f[0].data = (const uint8_t *)src2; f[0].len = strlen(src2);
    uint8_t *img2 = NULL; size_t il2 = 0;
    CHECK(mb_pack_build(f, 3, &img2, &il2, msg, sizeof msg) == 0);
    mb_t *b = new_mb();
    CHECK(mb_load_cart(b, img2, il2, err, sizeof err) == 0);
    CHECK(mb_cart_id(b) != cart_a && mb_save_id(b) == id_a);
    mb_free(a); mb_free(b); free(img2);

    /* no id: saves follow the whole cart, as before */
    f[1].data = (const uint8_t *)"title: NOID\n"; f[1].len = 12;
    uint8_t *img3 = NULL; size_t il3 = 0;
    CHECK(mb_pack_build(f, 3, &img3, &il3, msg, sizeof msg) == 0);
    a = new_mb(); CHECK(mb_load_cart(a, img3, il3, err, sizeof err) == 0);
    CHECK(mb_save_id(a) == mb_cart_id(a));
    mb_free(a); free(img3);

    /* the Lua save calls use the save id: two different carts with one id share a slot */
    f[1].data = (const uint8_t *)meta1; f[1].len = strlen(meta1);
    const char *w = "function _init() savedata('hi') end function _draw() end", *r = "function _init() print(loaddata()) end function _draw() end";
    f[0].data = (const uint8_t *)w; f[0].len = strlen(w);
    uint8_t *iw = NULL, *ir = NULL; size_t lw = 0, lr = 0;
    CHECK(mb_pack_build(f, 3, &iw, &lw, msg, sizeof msg) == 0);
    f[0].data = (const uint8_t *)r; f[0].len = strlen(r);
    CHECK(mb_pack_build(f, 3, &ir, &lr, msg, sizeof msg) == 0);
    a = new_mb(); CHECK(mb_load_cart(a, iw, lw, err, sizeof err) == 0); mb_free(a);
    g_log[0] = 0;
    a = new_mb_keep_save(); CHECK(mb_load_cart(a, ir, lr, err, sizeof err) == 0);
    CHECK_STR_HAS(g_log, "hi");
    mb_free(a); free(iw); free(ir); free(img);
}

/* ---- sound: sfx.txt / music.txt compilers and the sequencer ---- */
static mb_t *sound_cart(const char *lua, const char *sfx_txt, const char *music_txt)
{
    mb_pack_file_t f[4]; int n = 0; char msg[256]; uint8_t *sb = NULL, *mbn = NULL; size_t sl = 0, ml = 0;
    f[n].name = "main.lua"; f[n].data = (const uint8_t *)lua; f[n].len = strlen(lua); n++;
    int nsfx = 0;
    if (sfx_txt) {
        if (mb_sfx_compile(sfx_txt, strlen(sfx_txt), &sb, &sl, msg, sizeof msg) != 0) { printf("sfx compile failed: %s\n", msg); exit(2); }
        f[n].name = "sfx.bin"; f[n].data = sb; f[n].len = sl; n++; nsfx = (int)(sl / MB_SFX_REC_BYTES);
    }
    if (music_txt) {
        if (mb_music_compile(music_txt, strlen(music_txt), nsfx, &mbn, &ml, msg, sizeof msg) != 0) { printf("music compile failed: %s\n", msg); exit(2); }
        f[n].name = "music.bin"; f[n].data = mbn; f[n].len = ml; n++;
    }
    free(g_img); g_img = NULL;
    if (mb_pack_build(f, n, &g_img, &g_imglen, msg, sizeof msg) != 0) { printf("pack failed: %s\n", msg); exit(2); }
    free(sb); free(mbn);
    mb_t *mb = new_mb(); char err[128];
    if (mb_load_cart(mb, g_img, g_imglen, err, sizeof err) != 0) { printf("load failed: %s\n", err); exit(2); }
    return mb;
}
static int crossings(const int16_t *b, int n) { int c = 0; for (int i = 1; i < n; i++) if (b[i - 1] <= 0 && b[i] > 0) c++; return c; }
static int all_zero(const int16_t *b, int n) { for (int i = 0; i < n; i++) if (b[i]) return 0; return 1; }
static int16_t g_pcm[22050 * 12];
static int sfx_err(const char *txt, const char *needle)
{
    uint8_t *bin; size_t bl; char msg[256] = "";
    int rc = mb_sfx_compile(txt, strlen(txt), &bin, &bl, msg, sizeof msg);
    if (rc == 0) { free(bin); return 0; }
    return strstr(msg, needle) != NULL;
}

static void test_sound_text(void)
{
    printf("sound text formats\n");
    tb_select();
    uint8_t *bin; size_t bl; char msg[256];
    const char *ok = "; test\nsfx 2 inst=3 speed=5 loop=0-2\n C4 E4:8 G4:15:slide\n - D#6\nsfx 0 inst=0 speed=3\n C3:15:fadeout+tie C4\n";
    CHECK(mb_sfx_compile(ok, strlen(ok), &bin, &bl, msg, sizeof msg) == 0);
    CHECK(bl == 3 * MB_SFX_REC_BYTES);
    const uint8_t *r2 = bin + 2 * MB_SFX_REC_BYTES;
    CHECK(r2[0] == 5 && r2[1] == 5 && r2[2] == 0 && r2[3] == 2 && r2[4] == 128 + 3);
    CHECK((r2[5] | (r2[6] << 8)) == (36 | (12 << 8)));                                  /* C4, default volume 12 */
    CHECK((r2[7] | (r2[8] << 8)) == (40 | (8 << 8)));                                   /* E4:8 */
    CHECK((r2[9] | (r2[10] << 8)) == (43 | (15 << 8) | (1 << 12)));                     /* G4:15:slide */
    CHECK(((r2[11] | (r2[12] << 8)) >> 8 & 15) == 0);                                   /* '-' is a rest */
    CHECK((r2[13] | (r2[14] << 8)) == (63 | (12 << 8)));                                /* D#6 */
    const uint8_t *r0 = bin;
    CHECK(r0[1] == 2 && r0[4] == 128 && (r0[5] | (r0[6] << 8)) == (24 | (15 << 8) | (5 << 12) | (1 << 15)));   /* C3 = pitch 24, fadeout (5) and tie */
    CHECK(bin[MB_SFX_REC_BYTES + 1] == 0);                                              /* sfx 1 was never defined: empty slot */
    /* decompile -> compile gives back the same bytes */
    char *txt = mb_sfx_decompile(bin, bl);
    uint8_t *bin2; size_t bl2;
    CHECK(strstr(txt, "fadeout+tie") != NULL);
    CHECK(mb_sfx_compile(txt, strlen(txt), &bin2, &bl2, msg, sizeof msg) == 0 && bl2 == bl && memcmp(bin, bin2, bl) == 0);
    free(txt); free(bin2); free(bin);

    CHECK(mb_pitch_parse("C1") == 0 && mb_pitch_parse("D#6") == 63 && mb_pitch_parse("E6") == -1 && mb_pitch_parse("Bb3") == mb_pitch_parse("A#3") && mb_pitch_parse("H4") == -1);
    CHECK(strcmp(mb_pitch_name(36), "C4") == 0 && strcmp(mb_pitch_name(63), "D#6") == 0);

    /* errors name the file and line */
    CHECK(sfx_err("sfx 0 inst=0\n C4 H4\n", "sfx.txt line 2: 'H4' is not a note"));
    CHECK(sfx_err("C4 E4\n", "sfx.txt line 1: steps must come after"));
    CHECK(sfx_err("sfx 64 inst=0\n C4\n", "sfx.txt line 1"));
    CHECK(sfx_err("sfx 0 inst=0\n C4\nsfx 0 inst=0\n C4\n", "sfx.txt line 3: sfx 0 is defined twice"));
    CHECK(sfx_err("sfx 0 inst=0 speed=0\n C4\n", "speed must be 1..255"));
    CHECK(sfx_err("sfx 0 inst=0 loop=3-3\n C4\n", "loop must look like"));
    CHECK(sfx_err("sfx 0 inst=0 loop=0-8\n C4 C4\n", "loops to step 8 but has only 2"));
    CHECK(sfx_err("sfx 0 inst=0\n C4:16\n", "volume must be 0..15"));
    CHECK(sfx_err("sfx 0 inst=0\n C4:5:wobble\n", "unknown effect 'wobble'"));
    CHECK(sfx_err("sfx 0 inst=0\n C4:5:major\n", "unknown effect 'major'"));
    CHECK(sfx_err("sfx 0 inst=0\n C4:5:slide+drop\n", "a step has one effect"));
    CHECK(sfx_err("sfx 0 inst=0\n C4:5:slide:tie\n", "too many parts"));
    CHECK(sfx_err("sfx 0 inst=0\n", "has no steps"));
    CHECK(sfx_err("sfx 0\n C4\n", "needs an instrument"));
    CHECK(sfx_err("sfx 0 speed=5\n C4\n", "needs an instrument"));
    CHECK(sfx_err("sfx 0 pulse\n C4\n", "'pulse' does not exist on Moonboy"));
    CHECK(sfx_err("sfx 0 triangle\n C4\n", "'triangle' does not exist on Moonboy"));
    CHECK(sfx_err("sfx 0 noise\n C4\n", "'noise' does not exist on Moonboy"));
    CHECK(sfx_err("sfx 0 inst=0 square\n C4\n", "unknown option 'square'"));
    char many[600]; strcpy(many, "sfx 0 inst=0\n"); for (int i = 0; i < 33; i++) strcat(many, "C4 ");
    CHECK(sfx_err(many, "more than 32 steps"));

    /* music */
    const char *sx = "sfx 0 inst=0\n C4\nsfx 1 inst=0\n C4\n";
    mb_sfx_compile(sx, strlen(sx), &bin, &bl, msg, sizeof msg); free(bin);
    const char *mu = "pattern 0: 0 - - 1 loopstart\npattern 1: 1 0 - - loopend\npattern 2: - - - - stop\n";
    CHECK(mb_music_compile(mu, strlen(mu), 2, &bin, &bl, msg, sizeof msg) == 0 && bl == 3 * MB_PATTERN_REC_BYTES);
    CHECK(bin[0] == 0 && bin[1] == 0xFF && bin[3] == 1 && bin[4] == 1 && bin[5 + 4] == 2 && bin[10 + 4] == 4);
    txt = mb_music_decompile(bin, bl); uint8_t *b2; size_t l2;
    CHECK(mb_music_compile(txt, strlen(txt), 2, &b2, &l2, msg, sizeof msg) == 0 && l2 == bl && memcmp(bin, b2, bl) == 0);
    free(txt); free(b2); free(bin);
    CHECK(mb_music_compile("pattern 0: 5 - - -\n", 19, 2, &bin, &bl, msg, sizeof msg) != 0 && strstr(msg, "music.txt line 1: sfx 5 does not exist"));
    CHECK(mb_music_compile("pattern 0: 0 0 0\n", 17, 2, &bin, &bl, msg, sizeof msg) != 0 && strstr(msg, "needs 4 lane entries"));
    CHECK(mb_music_compile("pattern 0 0 0 0 0\n", 18, 2, &bin, &bl, msg, sizeof msg) != 0 && strstr(msg, "a colon right after"));
    tb_deselect();
}

/* the test bank's instrument 0 is a looped square that sounds at 344.5 Hz on key 60 (C4), so C4 -> 344.5 Hz, C5 -> 689 Hz */
static void test_sound_engine(void)
{
    printf("sound engine\n");
    tb_select();
    /* a steady C4: right pitch, right length */
    mb_t *mb = sound_cart("function _init() sfx(0) end function _update() end function _draw() end",
                          "sfx 0 inst=0 speed=60\n C4:15 C4:15\n", NULL);
    mb_tick(mb, 0);
    mb_audio_render(mb, g_pcm, 22050);
    int c = crossings(g_pcm + 500, 10000);                         /* inside the first step */
    CHECK(c >= 154 && c <= 158);                                    /* one upward crossing per cycle: 344.5 Hz * 10000 / 22050 = 156.2 */
    CHECK(!all_zero(g_pcm + 20000, 1000));                           /* still sounding in the second step (ends at 22080) */
    mb_audio_render(mb, g_pcm, 4000);
    CHECK(all_zero(g_pcm + 2400, 1600));                             /* 2 steps x 60 ticks x 184 = 22080 samples, the release takes 10 ticks, then silence */
    mb_free(mb);

    /* tempo: speed 6, 4 steps = 24 ticks = 4416 samples (plus the release) */
    mb = sound_cart("function _init() sfx(0) end function _update() end function _draw() end", "sfx 0 inst=0 speed=6\n C4:15 E4:15 G4:15 C5:15\n", NULL);
    mb_tick(mb, 0); mb_audio_render(mb, g_pcm, 8000);
    CHECK(!all_zero(g_pcm + 4000, 300) && all_zero(g_pcm + 6600, 1000));
    mb_free(mb);

    /* the render is the same however the samples are chunked */
    static int16_t one[8000], many2[8000];
    const char *sx = "sfx 0 inst=0 speed=5\n C4:12:vibrato E4:10:slide G4:15:fadeout C5:12:drop\nsfx 1 inst=3 speed=4 loop=0-2\n C3:15 C5:9\n";
    mb = sound_cart("function _init() sfx(0) sfx(1) end function _update() end function _draw() end", sx, NULL); mb_tick(mb, 0);
    for (int i = 0; i < 8000; i++) mb_audio_render(mb, one + i, 1);
    mb_free(mb);
    mb = sound_cart("function _init() sfx(0) sfx(1) end function _update() end function _draw() end", sx, NULL); mb_tick(mb, 0);
    for (int i = 0; i < 8000; i += 500) mb_audio_render(mb, many2 + i, 500);
    CHECK(memcmp(one, many2, sizeof one) == 0 && !all_zero(one, 8000));
    mb_free(mb);

    /* music: pattern 0 (8 ticks) -> pattern 1 (8 ticks) -> loops back to pattern 0 (loopstart) */
    const char *msfx = "sfx 0 inst=0 speed=2\n C4:15 C4:15 C4:15 C4:15\nsfx 1 inst=0 speed=2\n C3:15 C3:15 C3:15 C3:15\n";
    const char *mus = "pattern 0: 0 - - - loopstart\npattern 1: - - 1 - loopend\n";
    mb = sound_cart("function _init() music(0) end function _update() local p=music_playing() print(p and p or 'none') end function _draw() end", msfx, mus);
    g_log[0] = 0;
    for (int i = 0; i < 6; i++) { mb_tick(mb, 0); mb_audio_render(mb, g_pcm, MB_TICK_SAMPLES * 8 / 2 + 1); }   /* about 4 ticks per frame */
    CHECK_STR_HAS(g_log, "0|0|1|1|0|0");                            /* 0,0 then 1,1 then back to 0,0 */
    mb_free(mb);

    /* stop flag ends the music */
    mb = sound_cart("function _init() music(0) end function _update() local p=music_playing() print(p and p or 'none') end function _draw() end", msfx,
                    "pattern 0: 0 - - - stop\n");
    g_log[0] = 0;
    mb_tick(mb, 0); mb_audio_render(mb, g_pcm, MB_TICK_SAMPLES * 4); mb_tick(mb, 0); mb_audio_render(mb, g_pcm, MB_TICK_SAMPLES * 8); mb_tick(mb, 0);
    CHECK_STR_HAS(g_log, "0|0|none");
    mb_free(mb);

    /* an sfx takes over its lane from the music; the music comes back afterwards */
    mb = sound_cart("function _init() music(0) end function _update() end function _draw() end",
                    "sfx 0 inst=0 speed=60\n C4:15 C4:15 C4:15 C4:15\nsfx 1 inst=0 speed=3\n C5:15 C5:15\n", "pattern 0: 0 - - -\n");
    mb_tick(mb, 0); mb_audio_render(mb, g_pcm, 4000);
    int base = crossings(g_pcm + 500, 3000);                       /* C4 from the music: 344.5 Hz */
    CHECK(base >= 45 && base <= 48);                                  /* 344.5 Hz * 3000 / 22050 = 46.9 */
    mb_free(mb);
    mb = sound_cart("function _init() music(0) sfx(1, 0) end function _update() end function _draw() end",
                    "sfx 0 inst=0 speed=60\n C4:15 C4:15 C4:15 C4:15\nsfx 1 inst=0 speed=30\n C5:15 C5:15\n", "pattern 0: 0 - - -\n");
    mb_tick(mb, 0); mb_audio_render(mb, g_pcm, 6000);
    int hi = crossings(g_pcm + 500, 3000);                         /* the sfx on lane 0 replaces the music note: C5, 689 Hz */
    CHECK(hi >= 92 && hi <= 96);                                      /* 689 Hz * 3000 / 22050 = 93.8 */
    mb_audio_render(mb, g_pcm, 14000);                              /* sfx lasts 2 x 30 ticks = 11040 samples; then the music note is back */
    int back = crossings(g_pcm + 8000, 3000);
    CHECK(back >= 45 && back <= 48);
    mb_free(mb);

    /* music(-1, fade) fades out and stops */
    mb = sound_cart("function _init() music(0) end function _update() if btnp(A) then music(-1, 200) end local p=music_playing() print(p and p or 'none') end function _draw() end",
                    "sfx 0 inst=0 speed=255 loop=0-1\n C4:15\n", "pattern 0: 0 - - - loopend\n");
    g_log[0] = 0;
    mb_tick(mb, 0); mb_audio_render(mb, g_pcm, 2000);
    int steady = 0; for (int i = 500; i < 2000; i++) { int v = g_pcm[i] < 0 ? -g_pcm[i] : g_pcm[i]; if (v > steady) steady = v; }
    mb_tick(mb, 1u << MB_A); mb_audio_render(mb, g_pcm, 2300);       /* the fade is 23 ticks = 4232 samples long */
    int mid = 0; for (int i = 1800; i < 2300; i++) { int v = g_pcm[i] < 0 ? -g_pcm[i] : g_pcm[i]; if (v > mid) mid = v; }
    mb_audio_render(mb, g_pcm, 6000);
    mb_tick(mb, 0); mb_audio_render(mb, g_pcm, 300);
    CHECK(steady > 5000 && mid > 1500 && mid < 4800);                /* full level 6400, about half way through the fade */
    CHECK(all_zero(g_pcm, 300));
    CHECK_STR_HAS(g_log, "none");
    mb_free(mb);

    /* a cart made for an older console can hold an sfx without an instrument (type byte 0..2): it plays nothing and breaks nothing */
    {
        uint8_t rec[MB_SFX_REC_BYTES]; memset(rec, 0, sizeof rec);
        rec[0] = 6; rec[1] = 2; rec[4] = 0;                                    /* speed 6, two steps, type 0 */
        rec[5] = 36; rec[6] = 15; rec[7] = 40; rec[8] = 15;                     /* C4 and E4 at volume 15 */
        const char *lua = "function _init() sfx(0) print(tostring(sfx_playing(0))) end function _update() end function _draw() end";
        mb_pack_file_t f[2] = {{"main.lua", (const uint8_t *)lua, strlen(lua)}, {"sfx.bin", rec, sizeof rec}};
        uint8_t *img = NULL; size_t il = 0; char msg[128], err[128];
        CHECK(mb_pack_build(f, 2, &img, &il, msg, sizeof msg) == 0);
        mb = new_mb(); g_log[0] = 0; CHECK(mb_load_cart(mb, img, il, err, sizeof err) == 0);
        mb_tick(mb, 0); mb_audio_render(mb, g_pcm, 6000);
        CHECK(mb_state(mb) == MB_STATE_RUNNING && all_zero(g_pcm, 6000));
        mb_free(mb); free(img);
    }

    /* silence() stops sfx and instrument notes on its lane; the music goes on */
    mb = sound_cart("function _init() music(0) sfx(1, 0) silence() end function _update() end function _draw() end",
                    "sfx 0 inst=0 speed=60\n C4:15 C4:15\nsfx 1 inst=0 speed=60\n C5:15 C5:15\n", "pattern 0: 0 - - -\n");
    mb_tick(mb, 0); mb_audio_render(mb, g_pcm, 4000);
    c = crossings(g_pcm + 500, 3000);
    CHECK(c >= 45 && c <= 48);                                       /* the music note (C4, 344.5 Hz), not the stopped C5 sfx */
    mb_free(mb);
    tb_deselect();
}

/* ---- sampled instruments (the instrument bank) ---- */
static int8_t tb_sq100[64], tb_sq50[64], tb_const[2205];
static mb_sample_t tb_sample[4];
static mb_zone_t tb_zone[6];
static mb_inst_t tb_inst[6];
static mb_soundbank_t tb_bank;

static void tb_init(void)          /* a tiny bank with known contents, so the engine can be measured exactly */
{
    for (int i = 0; i < 64; i++) { tb_sq100[i] = i < 32 ? 100 : -100; tb_sq50[i] = i < 32 ? 50 : -50; }
    for (int i = 0; i < 2205; i++) tb_const[i] = 100;
    tb_sample[0] = (mb_sample_t){tb_sq100, 64, 0, 64, 22050, 60};      /* looped square, 64 frames per cycle; plays at 22050/64 = 344.5 Hz at key 60 */
    tb_sample[1] = (mb_sample_t){tb_sq50, 64, 0, 64, 22050, 60};
    tb_sample[2] = (mb_sample_t){tb_const, 2205, 0, 0, 22050, 60};     /* 0.1 s of constant level, not looped */
    tb_sample[3] = (mb_sample_t){tb_sq100, 64, 0, 64, 11025, 60};      /* recorded at half the playback rate */
    tb_zone[0] = (mb_zone_t){0, 127, 0};   tb_zone[1] = (mb_zone_t){0, 127, 0};   tb_zone[2] = (mb_zone_t){0, 127, 2};
    tb_zone[3] = (mb_zone_t){0, 59, 0};    tb_zone[4] = (mb_zone_t){60, 127, 1};  tb_zone[5] = (mb_zone_t){0, 127, 3};
    tb_inst[0] = (mb_inst_t){"t-sq",    0, 1, 0,  0, 100, 10, 0};
    tb_inst[1] = (mb_inst_t){"t-env",   1, 1, 20, 20, 50, 20, 0};
    tb_inst[2] = (mb_inst_t){"t-one",   2, 1, 0,  0, 100, 10, MB_INST_ONESHOT};
    tb_inst[3] = (mb_inst_t){"t-split", 3, 2, 0,  0, 100, 10, 0};
    tb_inst[4] = (mb_inst_t){"",        0, 0, 0,  0, 0,   0,  0};
    tb_inst[5] = (mb_inst_t){"t-half",  5, 1, 0,  0, 100, 10, 0};
    tb_bank = (mb_soundbank_t){6, 6, 4, tb_inst, tb_zone, tb_sample};
}
static void tb_select(void)   { tb_init(); mb_soundbank_use(&tb_bank); }
static void tb_deselect(void) { mb_soundbank_use(NULL); }
static int peak_of(const int16_t *b, int n) { int p = 0; for (int i = 0; i < n; i++) { int a = b[i] < 0 ? -b[i] : b[i]; if (a > p) p = a; } return p; }
/* run n game frames (367 samples each), appending the audio to out; returns the number of samples */
static int run_frames(mb_t *mb, int n, int16_t *out)
{
    int k = 0;
    for (int i = 0; i < n; i++) { mb_tick(mb, 0); mb_audio_render(mb, out + k, MB_AUDIO_RATE / 60); k += MB_AUDIO_RATE / 60; }
    return k;
}
#define MS(x) ((x) * MB_AUDIO_RATE / 1000)

#define PIN_INST_MIX 0xa138e385u
static void test_instruments(void)
{
    printf("sampled instruments\n");
    tb_select();
    mb_t *mb; int n, c;

    /* pitch: key 60 plays the sample as recorded (22050/64 = 344.5 Hz), an octave up doubles it, an octave down halves it */
    const char *lua[3] = {"function _init() inote(0, 60, 40, 15) end function _draw() end", "function _init() inote(0, 72, 40, 15) end function _draw() end", "function _init() inote(0, 48, 40, 15) end function _draw() end"};
    int want[3] = {344, 689, 172};
    for (int k = 0; k < 3; k++) {
        mb = run_cart(lua[k], 0); n = run_frames(mb, 40, g_pcm); (void)n;
        c = crossings(g_pcm + MS(100), MB_AUDIO_RATE / 2);
        CHECK(c >= want[k] / 2 - 2 && c <= want[k] / 2 + 2);                   /* crossings counted over half a second */
        mb_free(mb);
    }
    mb = run_cart("function _init() inote(5, 60, 40, 15) end function _draw() end", 0); run_frames(mb, 40, g_pcm);   /* recorded at 11025 Hz: half the speed */
    c = crossings(g_pcm + MS(100), MB_AUDIO_RATE / 2); CHECK(c >= 170 / 2 - 2 && c <= 174 / 2 + 2);
    mb_free(mb);

    /* level: full volume, sustain 100 % -> +-6400 (100 * 256 / 4); volume 8 is a bit more than half of that */
    mb = run_cart("function _init() inote(0, 60, 40, 15) end function _draw() end", 0); run_frames(mb, 12, g_pcm);
    int pk = peak_of(g_pcm + MS(50), MS(100)); CHECK(pk >= 6380 && pk <= 6400);
    mb_free(mb);
    mb = run_cart("function _init() inote(0, 60, 40, 8) end function _draw() end", 0); run_frames(mb, 12, g_pcm);
    pk = peak_of(g_pcm + MS(50), MS(100)); CHECK(pk >= 3400 && pk <= 3440);
    mb_free(mb);

    /* the note ends after its frames, then the release (10 ticks = 83 ms) fades it: silent after 30 frames + 100 ms, never before 30 frames */
    mb = run_cart("function _init() inote(0, 60, 30, 15) end function _draw() end", 0); n = run_frames(mb, 50, g_pcm);
    CHECK(peak_of(g_pcm + MS(400), MS(50)) > 6000);                                     /* still held at 0.4 s (30 frames = 0.5 s) */
    CHECK(peak_of(g_pcm + MS(570), MS(250)) == 0);                                      /* 0.5 s + 83 ms release is over */
    mb_free(mb);

    /* envelope: attack 20 ticks (167 ms) rises, decay 20 ticks falls to 50 %, release fades */
    mb = run_cart("function _init() inote(1, 60, 40, 15) end function _draw() end", 0); n = run_frames(mb, 60, g_pcm);
    CHECK(peak_of(g_pcm, MS(5)) < 1500);                                                /* starts silent */
    int mid = peak_of(g_pcm + MS(70), MS(8));  CHECK(mid > 1500 && mid < 4200);         /* about half way up */
    CHECK(peak_of(g_pcm + MS(163), MS(10)) > 6000);                                     /* top of the attack */
    int sus = peak_of(g_pcm + MS(380), MS(60)); CHECK(sus >= 3100 && sus <= 3300);      /* sustain level 50 %: 3200 */
    CHECK(peak_of(g_pcm + MS(900), MS(90)) == 0);                                       /* 40 frames = 0.67 s, release 167 ms */
    mb_free(mb);

    /* a note on an instrument that ignores note-off plays to the end of the sample even when its key is held for one frame */
    mb = run_cart("function _init() inote(2, 60, 1, 15) end function _draw() end", 0); n = run_frames(mb, 12, g_pcm);
    CHECK(peak_of(g_pcm + MS(60), MS(20)) > 6000 && peak_of(g_pcm + MS(110), MS(60)) == 0);   /* the sample is 0.1 s long */
    mb_free(mb);
    mb = run_cart("function _init() inote(0, 60, 1, 15) end function _draw() end", 0); n = run_frames(mb, 12, g_pcm);
    CHECK(peak_of(g_pcm + MS(95), MS(100)) == 0);                                        /* the same held for one frame on a normal instrument is cut by its release (83 ms) */
    mb_free(mb);

    /* key zones: key 59 plays the loud sample, key 60 the quiet one */
    mb = run_cart("function _init() inote(3, 59, 20, 15) end function _draw() end", 0); run_frames(mb, 10, g_pcm);
    int loud = peak_of(g_pcm + MS(50), MS(50)); mb_free(mb);
    mb = run_cart("function _init() inote(3, 60, 20, 15) end function _draw() end", 0); run_frames(mb, 10, g_pcm);
    int quiet = peak_of(g_pcm + MS(50), MS(50)); mb_free(mb);
    CHECK(loud >= 6380 && quiet >= 3180 && quiet <= 3200);

    /* silence() ends instrument notes quickly, and an empty or unknown instrument is a clear error */
    mb = run_cart("function _init() inote(0, 60, 600, 15) end function _update() if btnp(A) then silence() end end function _draw() end", 0);
    run_frames(mb, 6, g_pcm); CHECK(peak_of(g_pcm + MS(50), MS(50)) > 6000);
    mb_tick(mb, 1u << MB_A); mb_audio_render(mb, g_pcm, 367); mb_audio_render(mb, g_pcm, 367);
    for (int f = 0; f < 3; f++) { mb_tick(mb, 0); mb_audio_render(mb, g_pcm + f * 367, 367); }
    CHECK(all_zero(g_pcm, 3 * 367)); mb_free(mb);
    mb = run_cart("function _init() inote(4, 60, 5) end function _draw() end", 0);
    CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), "there is no instrument 4"); mb_free(mb);
    mb = run_cart("function _init() inote(0, 128, 5) end function _draw() end", 0);
    CHECK(mb_state(mb) == MB_STATE_ERROR); CHECK_STR_HAS(mb_error(mb), "MIDI number 0..127"); mb_free(mb);
    mb = run_cart("function _init() print(instrument_name(0), instrument_name(3), tostring(instrument_name(4)), tostring(instrument_name(6)), tostring(instrument_name(-1))) end function _draw() end", 0);
    CHECK_STR_HAS(g_log, "t-sq\tt-split\tnil\tnil\tnil"); mb_free(mb);
    mb = run_cart("function _init() print(instrument_keys(0)) print(instrument_keys(2)) print(tostring(instrument_keys(4))) end function _draw() end", 0);
    CHECK_STR_HAS(g_log, "0\t127\tfalse|0\t127\ttrue|nil"); mb_free(mb);

    /* more notes than voices: the oldest is dropped, nothing breaks, and everything still ends */
    mb = run_cart("function _init() for i=0,29 do inote(0, 48+i, 5, 15) end end function _draw() end", 0); run_frames(mb, 70, g_pcm);
    CHECK(mb_state(mb) == MB_STATE_RUNNING && peak_of(g_pcm + MS(800), MS(300)) == 0); mb_free(mb);

    /* sfx.txt: inst=N is stored in the type byte (128 + N); 'tie' goes in the third part of a step; errors say what is wrong */
    uint8_t *bin; size_t bl; char msg[256];
    const char *ok = "sfx 1 inst=3 speed=4 loop=0-2\n C4 E4:8:tie G4:15:slide\nsfx 0 inst=0\n C3\n";
    CHECK(mb_sfx_compile(ok, strlen(ok), &bin, &bl, msg, sizeof msg) == 0);
    CHECK(bin[4] == 128 && bin[MB_SFX_REC_BYTES + 4] == 131);
    const uint8_t *r = bin + MB_SFX_REC_BYTES;
    CHECK((r[7] | (r[8] << 8)) == (40 | (8 << 8) | (1 << 15)));                          /* E4:8:tie: pitch 40, wave bits 0, volume 8, tie bit */
    CHECK((r[9] | (r[10] << 8)) == (43 | (15 << 8) | (1 << 12)));
    char *txt = mb_sfx_decompile(bin, bl); uint8_t *bin2; size_t bl2;
    CHECK(strstr(txt, "inst=3") != NULL && strstr(txt, "t-split") != NULL && strstr(txt, ":tie") != NULL);
    CHECK(mb_sfx_compile(txt, strlen(txt), &bin2, &bl2, msg, sizeof msg) == 0 && bl2 == bl && memcmp(bin, bin2, bl) == 0);   /* decompile -> compile round trip */
    free(txt); free(bin2); free(bin);
    CHECK(sfx_err("sfx 0 inst=4\n C4\n", "instrument 4 does not exist"));
    CHECK(sfx_err("sfx 0 inst=99\n C4\n", "instrument 99 does not exist"));
    CHECK(sfx_err("sfx 0 inst=200\n C4\n", "inst must be an instrument number 0..127"));
    CHECK(sfx_err("sfx 0 pulse inst=0\n C4\n", "'pulse' does not exist on Moonboy"));
    CHECK(sfx_err("sfx 0 inst=0 inst=1\n C4\n", "found inst= twice"));
    CHECK(sfx_err("sfx 0 inst=0\n C4:12:2\n", "unknown effect '2'"));

    /* an instrument sfx plays: right pitch, and it can use any lane */
    mb = sound_cart("function _init() sfx(0) end function _update() end function _draw() end", "sfx 0 inst=0 speed=60\n C4 C5\n", NULL);
    run_frames(mb, 30, g_pcm);
    c = crossings(g_pcm + MS(60), MB_AUDIO_RATE / 4); CHECK(c >= 85 && c <= 88);          /* C4 = key 60 = 344.5 Hz: 86 crossings in a quarter second */
    run_frames(mb, 40, g_pcm);                                                               /* second step is C5 (key 72), 689 Hz */
    mb_free(mb);
    mb = sound_cart("function _init() sfx(0, 3) print(tostring(sfx_playing(3))) end function _update() end function _draw() end", "sfx 0 inst=0 speed=10\n C4\n", NULL);
    CHECK_STR_HAS(g_log, "0"); run_frames(mb, 20, g_pcm); pk = peak_of(g_pcm + MS(20), MS(40)); CHECK(pk >= 5100 && pk <= 5130); mb_free(mb);   /* default step volume 12 of 15 */

    /* an instrument sfx replaces music on its lane (no mix of the two), and the music comes back */
    mb = sound_cart("function _init() music(0) sfx(1, 0) end function _update() end function _draw() end",
                    "sfx 0 inst=0 speed=60\n C5:15 C5:15 C5:15 C5:15\nsfx 1 inst=0 speed=30\n C4 C4\n", "pattern 0: 0 - - -\n");
    n = run_frames(mb, 70, g_pcm);
    c = crossings(g_pcm + MS(60), MB_AUDIO_RATE / 4); CHECK(c >= 85 && c <= 88);          /* only the 344.5 Hz note, no 689 Hz music under it */
    c = crossings(g_pcm + MS(900), MB_AUDIO_RATE / 4); CHECK(c >= 170 && c <= 174);       /* later the 689 Hz music is back (172 crossings per quarter second) */
    mb_free(mb);

    /* music made of instrument notes starts, stops with music(-1), and the notes release */
    mb = sound_cart("function _init() music(0) end function _update() if btnp(A) then music(-1) end end function _draw() end",
                    "sfx 0 inst=0 speed=255 loop=0-1\n C4\n", "pattern 0: 0 - - - loopend\n");
    run_frames(mb, 30, g_pcm); CHECK(peak_of(g_pcm + MS(100), MS(100)) >= 5100);
    mb_tick(mb, 1u << MB_A); for (int f = 0; f < 12; f++) mb_audio_render(mb, g_pcm, 367);
    for (int f = 0; f < 3; f++) { mb_tick(mb, 0); mb_audio_render(mb, g_pcm + f * 367, 367); }
    CHECK(all_zero(g_pcm, 3 * 367)); mb_free(mb);

    /* tie: a tied step carries the sounding note on (the envelope goes on rising); an untied one starts the note again */
    const char *tie_src = "function _init() sfx(0) end function _update() end function _draw() end";
    mb = sound_cart(tie_src, "sfx 0 inst=1 speed=12\n C4 C4:12:tie\n", NULL); run_frames(mb, 12, g_pcm);          /* step 1 lasts 12 ticks = 100 ms */
    int tied = peak_of(g_pcm + MS(103), MS(8)); mb_free(mb);
    mb = sound_cart(tie_src, "sfx 0 inst=1 speed=12\n C4 C4\n", NULL); run_frames(mb, 12, g_pcm);
    int untied = peak_of(g_pcm + MS(103), MS(8)); mb_free(mb);
    CHECK(tied > 3500 && untied < 2000);

    /* a fixed result for a busy mix: the same on every platform (regression pin) */
    mb = sound_cart("function _init() music(0) inote(0, 55, 20, 12) inote(1, 64, 25, 9) end function _update() end function _draw() end",
                    "sfx 0 inst=3 speed=5\n C3 E3:10:tie G3:15:slide C4:12:vibrato\nsfx 1 inst=1 speed=6\n A4:12 C5:12:drop\nsfx 2 inst=5 speed=4\n C3:9 C4:9:fadeout\n",
                    "pattern 0: 0 1 2 - loopend\n");
    uint32_t h = 2166136261u;
    for (int f = 0; f < 60; f++) { mb_tick(mb, 0); mb_audio_render(mb, g_pcm, 367); for (int k = 0; k < 367; k++) { h = (h ^ (uint8_t)g_pcm[k]) * 16777619u; h = (h ^ (uint8_t)(g_pcm[k] >> 8)) * 16777619u; } }
    printf("    instrument mix checksum (regression pin): 0x%08x\n", h);
    CHECK(h == PIN_INST_MIX);
    mb_free(mb);

    tb_deselect();
}

/* the real bank: every instrument is well formed and plays */
static void test_builtin_bank(void)
{
    printf("built-in instrument bank\n");
    const mb_soundbank_t *b = &mb_soundbank;
    mb_soundbank_use(NULL);
    CHECK(mb_soundbank_get() == &mb_soundbank);
    CHECK(b->n_instruments >= 1 && b->n_instruments <= MB_BANK_MAX_INSTRUMENTS && b->n_samples >= 1 && b->n_samples <= MB_BANK_MAX_SAMPLES && b->n_zones >= 1 && b->n_zones <= MB_BANK_MAX_ZONES);
    long bytes = 0; int ok = 1;
    for (int i = 0; i < b->n_samples; i++) {
        const mb_sample_t *s = &b->sample[i];
        if (!(s->length >= 1 && s->rate >= 1000 && s->root <= 127 && s->data)) ok = 0;
        if (s->loop_end && !(s->loop_start < s->loop_end && s->loop_end <= s->length && s->loop_end - s->loop_start >= 2)) ok = 0;
    }
    CHECK(ok);
    int seen[MB_BANK_MAX_SAMPLES + 1] = {0}; ok = 1;
    for (int i = 0; i < b->n_samples; i++) { int dup = 0; for (int j = 0; j < i; j++) if (b->sample[j].data == b->sample[i].data) dup = 1; if (!dup) bytes += b->sample[i].length; }
    CHECK(bytes <= MB_BANK_MAX_BYTES); printf("    sample data: %ld bytes\n", bytes); (void)seen;
    ok = 1; int used = 0;
    for (int i = 0; i < b->n_instruments; i++) {
        const mb_inst_t *in = &b->inst[i];
        if (!in->n_zones) continue;
        used++;
        if (strlen(in->name) == 0 || strlen(in->name) > 23 || in->sustain > 100 || (int)in->first_zone + in->n_zones > b->n_zones) ok = 0;
        for (int z = 0; z < in->n_zones && ok; z++) {
            const mb_zone_t *zn = &b->zone[in->first_zone + z];
            if (zn->lo > zn->hi || zn->hi > 127 || zn->sample >= b->n_samples) ok = 0;
            if (z && zn->lo <= b->zone[in->first_zone + z - 1].hi) ok = 0;                       /* sorted, not overlapping */
            if (ok && (in->flags & MB_INST_ONESHOT) && b->sample[zn->sample].loop_end) ok = 0;   /* a one-shot cannot loop */
        }
    }
    CHECK(ok && used >= 1);
    /* every instrument sounds, at its own notes, without clipping; keys outside the zones are silent */
    for (int i = 0; i < b->n_instruments; i++) {
        const mb_inst_t *in = &b->inst[i];
        if (!in->n_zones) continue;
        int key = (b->zone[in->first_zone].lo + b->zone[in->first_zone].hi) / 2;
        char src[160]; snprintf(src, sizeof src, "function _init() inote(%d, %d, 20, 15) end function _draw() end", i, key);
        mb_t *mb = run_cart(src, 0); run_frames(mb, 30, g_pcm);
        int pk = peak_of(g_pcm, MS(500));
        if (!(pk > 800 && pk < 32767)) { printf("  instrument %d (%s) key %d peak %d\n", i, in->name, key, pk); CHECK(pk > 800 && pk < 32767); }
        CHECK(mb_state(mb) == MB_STATE_RUNNING);
        mb_free(mb);
    }
    g_checks++;
    /* Instrument 0 left the console with the rest of the general bank; 6 is the Concert Harp, which the
       boot sound needs and which is therefore not going anywhere. The point of the check is unchanged:
       an instrument that exists has a name, and asking for it does not come back nil. */
    mb_t *mb = run_cart("function _init() print(instrument_name(6)) end function _draw() end", 0); CHECK(strlen(g_log) > 0 && strcmp(g_log, "nil") != 0); mb_free(mb);
}

/* ---- the home screen's privileged `sys` table ---- */
static int g_sys_vol = 70, g_sys_leds = 1, g_sys_launch = -99, g_sys_sets, g_sys_theme = -1;
static int sy_count(void *u) { return 2; }
static int sy_info(void *u, int i, mb_meta_t *o)
{
    if (i < 0 || i > 1) return -1;
    memset(o, 0, sizeof *o); snprintf(o->title, sizeof o->title, i ? "BETA" : "ALPHA"); snprintf(o->author, sizeof o->author, "ME");
    o->has_icon = 1; memset(o->icon, 0x33, sizeof o->icon); o->icon_pal = 5;      /* every pixel = shade 3 of palette 5 */
    return 0;
}
static int sy_launch(void *u, int i) { if (i < 0 || i > 1) return -1; g_sys_launch = i; return 0; }
static int sy_get(void *u, int k) { return k == MB_SET_VOLUME ? g_sys_vol : k == MB_SET_LEDS ? g_sys_leds : k == MB_SET_SD_PRESENT ? 1 : k == MB_SET_THEME ? g_sys_theme : 55; }
static void sy_set(void *u, int k, int v) { g_sys_sets++; if (k == MB_SET_VOLUME) g_sys_vol = v; if (k == MB_SET_LEDS) g_sys_leds = v; if (k == MB_SET_THEME) g_sys_theme = v; }
static int sy_batt(void *u) { return 3725; }

static void test_system_api(void)
{
    printf("system api (sys table)\n");
    const mb_sys_host_t sys = { sy_count, sy_info, sy_launch, sy_get, sy_set, sy_batt, NULL };
    char err[128];
    const char *src =
        "function _init()\n"
        " local n = sys.count(); local a = sys.info(1); local b = sys.info(2); local c = sys.info(3)\n"
        " local mv, pct = sys.battery()\n"
        " print(n .. a.title .. b.title .. tostring(c) .. a.author .. tostring(a.has_icon))\n"
        " sys.set('volume', 250); sys.set('leds', 7)\n"
        " print(sys.get('volume') .. ',' .. sys.get('leds') .. ',' .. sys.get('sd') .. ',' .. sys.get('brightness'))\n"
        " print(mv .. ',' .. pct .. ',' .. tostring(sys.launch(2)) .. ',' .. tostring(sys.launch(9)) .. ',' .. sys.version())\n"
        " print(tostring(pcall(sys.set, 'sd', 1)) .. tostring(pcall(sys.get, 'nope')))\n"
        " sys.set('theme', 99); local t1 = sys.get('theme'); sys.set('theme', -5); local t2 = sys.get('theme'); sys.set('theme', 7)\n"
        /* 999, not 45: this asks for a palette outside the library, and 45 stopped being outside it */
        " local n1, a1 = sys.palette_name(0); local n2, a2 = sys.palette_name(999)\n"
        " print('theme' .. t1 .. ',' .. t2 .. ',' .. sys.get('theme') .. ':' .. n1 .. ':' .. a1 .. ':' .. #n2 .. #a2)\n"
        " cls(1); sys.icon(1, 10, 10); sys.icon(1, 50, 50, 2); sys.icon(3, 110, 100)\n"
        "end function _update() end function _draw() end";
    mb_t *mb = new_mb(); mb_set_system(mb, &sys);
    const uint8_t *img = mk_cart(src, (const char *)NULL);
    CHECK(mb_load_cart(mb, img, g_imglen, err, sizeof err) == 0);
    mb_tick(mb, 0);
    CHECK(mb_state(mb) == MB_STATE_RUNNING);
    CHECK(strstr(g_log, "2ALPHABETAnilMEtrue") != NULL);
    CHECK(g_sys_vol == 100 && g_sys_leds == 1);                       /* values are clamped by the core: 250 -> 100, 7 -> 1 */
    CHECK(strstr(g_log, "|100,1,1,55") != NULL);
    CHECK(strstr(g_log, "|3725,") != NULL && strstr(g_log, ",true,false," MB_VERSION_STR) != NULL);
    CHECK(g_sys_launch == 1);                                          /* sys.launch(2) is the second cart: index 1 */
    {   /* the theme is clamped to the library; palette_name gives name and author, empty outside */
        char want[80];
        snprintf(want, sizeof want, "theme%d,0,7:Sadness:finn:00", MB_NUM_PALETTES - 1);
        CHECK(strstr(g_log, want) != NULL);
    }
    CHECK(strstr(g_log, "falsefalse") != NULL);                        /* 'sd' is read only, unknown names are errors */
    CHECK(px(mb, 10, 10) == CID(5, 3) && px(mb, 33, 33) == CID(5, 3) && px(mb, 9, 10) == CID(0, 1) && px(mb, 34, 10) == CID(0, 1));   /* 24x24 icon at 1x */
    CHECK(px(mb, 50, 50) == CID(5, 3) && px(mb, 97, 97) == CID(5, 3) && px(mb, 98, 98) == CID(0, 1));                           /* ... and at 2x */
    CHECK(px(mb, 110, 100) == CID(0, 1));                                     /* sys.icon of a missing cart draws nothing */
    mb_free(mb);

    /* a normal cart never sees the table, even when the host offers one */
    mb = new_mb();
    img = mk_cart("function _init() print(type(sys)) end function _update() end function _draw() end", (const char *)NULL);
    CHECK(mb_load_cart(mb, img, g_imglen, err, sizeof err) == 0);
    mb_tick(mb, 0);
    CHECK(strcmp(g_log, "nil") == 0);
    mb_free(mb);

    /* turning the system off again: the same console loads an ordinary cart without `sys` */
    mb = new_mb(); mb_set_system(mb, &sys); mb_set_system(mb, NULL);
    CHECK(mb_load_cart(mb, img, g_imglen, err, sizeof err) == 0);
    g_log[0] = 0; mb_tick(mb, 0); mb_reset(mb); mb_tick(mb, 0);
    CHECK(strstr(g_log, "nil") != NULL);
    mb_free(mb);
}

/* The screen is the cart's choice, and the memory follows it. This is the feature, so it is pinned. */
static void test_screen_choice(void)
{
    printf("the cart chooses its screen\n");

    /* nothing said: the panel's own size */
    mb_t *big = run_cart("function _draw() cls(1) end", 1);
    CHECK(mb_screen_w(big) == 320 && mb_screen_h(big) == 240);
    CHECK(mb_pixels_right(big) == mb_pixels(big));          /* no 3D asked for, no second buffer */
    mb_free(big);

    /* asked for the small screen */
    mb_t *sm = run_cart_meta("function _draw() cls(1) pset(SCREEN_W-1, SCREEN_H-1, 4) end",
                             "title: t\nid: small\nscreen: 160x120\n", 1);
    CHECK(mb_screen_w(sm) == 160 && mb_screen_h(sm) == 120);
    /* SCREEN_W and SCREEN_H in Lua must follow, or a cart cannot find its own edges */
    CHECK(px(sm, 159, 119) == CID(0, 4));
    CHECK(px(sm, 158, 119) == CID(0, 1));
    mb_free(sm);

    /* the 3D mode has to be asked for, and then there really are two eyes */
    mb_t *d = run_cart_meta("function _draw() cls(1) depth(4) pset(80,60,4) end",
                            "title: t\nid: d\nscreen: 160x120\ndepth: on\n", 1);
    mb_set_stereo(d, 1);
    CHECK(mb_pixels_right(d) != mb_pixels(d));
    mb_free(d);

    /* a cart that wants the whole panel AND 3D pays for it out of its Lua heap */
    mb_t *both = run_cart_meta("function _draw() cls(1) end", "title: t\nid: b\ndepth: on\n", 1);
    CHECK(mb_screen_w(both) == 320);
    CHECK(mb_mem_limit(both) == MB_LUA_MEM_LIMIT_3D);
    mb_free(both);

    /* ... and one that does not, gets the full heap */
    mb_t *plain = run_cart("function _draw() cls(1) end", 1);
    CHECK(mb_mem_limit(plain) == MB_LUA_MEM_LIMIT);
    mb_free(plain);

    /* a size the console does not have is refused rather than half-applied */
    mb_t *x = new_mb();
    CHECK(mb_set_screen(x, 200, 150, 0) == 0);
    CHECK(mb_screen_w(x) == 320);
    mb_free(x);
}

static void test_determinism(void)
{
    printf("determinism\n");
    const char *src = "function _update() x=(x or 0)+1 end function _draw() cls(1) for i=1,200 do palette(irnd(45)) pset(irnd(160), irnd(120), 1+irnd(5)) end palette(3) circfill(80+rnd(10),60,10,2) end";
    mb_t *a = run_cart(src, 120); mb_t *b = run_cart(src, 120);
    uint32_t ha = mb_hash32(mb_pixels(a), MB_SCREEN_W * MB_SCREEN_H), hb = mb_hash32(mb_pixels(b), MB_SCREEN_W * MB_SCREEN_H);
    CHECK(ha == hb);
    /* Re-pinned when the default screen became 320 x 240: the cart draws into the same 160 x 120 corner,
     * so the rest of a larger framebuffer is now part of the hash. Determinism (ha == hb) is the real
     * check; this pin catches an accidental change in what the drawing calls produce. */
    CHECK(ha == 0xd618afe6u); printf("    framebuffer checksum after 120 frames (regression pin): 0x%08x\n", ha);
    mb_free(a); mb_free(b);
}

/* ---- hwinfo(): read-only facts about the machine ---- */
/* A host that knows the hardware. The numbers are deliberately odd so that a field read out of the
   wrong slot shows up as the wrong number rather than as a plausible one. */
static int g_hw_calls;
static int hw_stub(void *u, mb_hwinfo_t *out)
{
    (void)u;
    g_hw_calls++;
    out->sram_free   = 123456;
    out->sram_flat   = 77777;
    out->sram_3d     = -4242;              /* negative on purpose: 3D not fitting is the case ruling 2d is for */
    out->psram_total = 8388608;
    out->psram_free  = 5242880;
    snprintf(out->touch, sizeof out->touch, "CST3530");
    snprintf(out->board, sizeof out->board, "esp32s3");
    return 1;
}
static int hw_stub_unknown(void *u, mb_hwinfo_t *out) { (void)u; (void)out; return 0; }

static mb_t *run_cart_hw(const char *src, int (*cb)(void *, mb_hwinfo_t *), int frames)
{
    mb_host_t h = {0};
    h.log = h_log; h.led_write = h_led; h.save_read = h_sr; h.save_write = h_sw; h.millis = h_ms;
    h.hwinfo = cb;
    g_log[0] = 0; g_save_len = -1; memset(g_led, 0, sizeof g_led);
    mb_t *mb = mb_new(&h); char err[128];
    const uint8_t *img = mk_cart(limits(src), (const char *)NULL);
    if (mb_load_cart(mb, img, g_imglen, err, sizeof err) != 0) { printf("load failed: %s\n", err); exit(2); }
    for (int i = 0; i < frames; i++) mb_tick(mb, 0);
    return mb;
}

static const char *HW_SRC =
    "function _update()\n"
    "  local h = hwinfo()\n"
    "  print('hardware=' .. tostring(h.hardware))\n"
    "  print('sw=' .. h.screen_w .. ' sh=' .. h.screen_h .. ' fps=' .. h.fps)\n"
    "  print('cart=' .. h.cart_bytes .. ' limit=' .. h.lua_limit)\n"
    "  print('stereo=' .. tostring(h.stereo))\n"
    "  print('free=' .. tostring(h.sram_free) .. ' flat=' .. tostring(h.sram_flat) .. ' d3=' .. tostring(h.sram_3d))\n"
    "  print('pt=' .. tostring(h.psram_total) .. ' pf=' .. tostring(h.psram_free))\n"
    "  print('touch=' .. tostring(h.touch) .. ' board=' .. tostring(h.board))\n"
    /* Writing to the table must change nothing: the next call builds a fresh one. */
    "  h.sram_free = 999 ; h.board = 'HACKED'\n"
    "  local g = hwinfo()\n"
    "  print('again=' .. tostring(g.sram_free) .. ' ' .. tostring(g.board))\n"
    "end\n";

static void test_hwinfo(void)
{
    printf("hwinfo (read-only hardware facts)\n");
    char want[128];

    /* 1. A real board: every value must arrive exactly as the host gave it. */
    g_hw_calls = 0;
    mb_t *mb = run_cart_hw(HW_SRC, hw_stub, 1);
    CHECK_STR_HAS(g_log, "hardware=true");
    CHECK_STR_HAS(g_log, "free=123456 flat=77777 d3=-4242");
    CHECK_STR_HAS(g_log, "pt=8388608 pf=5242880");
    CHECK_STR_HAS(g_log, "touch=CST3530 board=esp32s3");
    /* The cart's own facts, checked against what the console says rather than against a written-down
       number, so this case does not need editing the day a default moves. */
    snprintf(want, sizeof want, "sw=%d sh=%d fps=%d", mb_screen_w(mb), mb_screen_h(mb), mb_fps(mb));
    CHECK_STR_HAS(g_log, want);
    snprintf(want, sizeof want, "cart=%zu limit=%zu", g_imglen, mb_mem_limit(mb));
    CHECK_STR_HAS(g_log, want);
    CHECK_STR_HAS(g_log, "stereo=false");
    /* A cart cannot write through it: the second call is a fresh table, not the one it just edited. */
    CHECK_STR_HAS(g_log, "again=123456 esp32s3");
    CHECK(g_hw_calls == 2);                        /* asked once per hwinfo() call, never cached */
    mb_free(mb);

    /* 2. A host that has the callback but knows nothing this boot reports hardware=false, and the
          hardware keys are absent rather than zero - zero would read as a real measurement. */
    mb = run_cart_hw(HW_SRC, hw_stub_unknown, 1);
    CHECK_STR_HAS(g_log, "hardware=false");
    CHECK_STR_HAS(g_log, "free=nil flat=nil d3=nil");
    CHECK_STR_HAS(g_log, "touch=nil board=nil");
    mb_free(mb);

    /* 3. A desktop host, which has no callback at all: the same, and the cart's own facts still work. */
    mb = run_cart_hw(HW_SRC, NULL, 1);
    CHECK_STR_HAS(g_log, "hardware=false");
    CHECK_STR_HAS(g_log, "pt=nil pf=nil");
    snprintf(want, sizeof want, "cart=%zu", g_imglen);
    CHECK_STR_HAS(g_log, want);
    mb_free(mb);

    /* 4. A 160 x 120 cart reports its own screen, not the console's maximum. */
    mb = new_mb(); { char err[128];
        const uint8_t *img = mk_cart(limits(HW_SRC), "meta.txt", "title: t\nid: hw-small\nscreen: 160x120\n", (const char *)NULL);
        if (mb_load_cart(mb, img, g_imglen, err, sizeof err) != 0) { printf("load failed: %s\n", err); exit(2); } }
    mb_tick(mb, 0);
    CHECK_STR_HAS(g_log, "sw=160 sh=120");
    mb_free(mb);
}

int main(void)
{
    test_gfx(); test_text(); test_palette_api(); test_cart_art_rules(); test_stereo(); test_lifecycle_input_errors(); test_sandbox_include_save_led(); test_cart_format(); test_audio(); test_touch(); test_meta_and_save_id(); test_sound_text(); test_sound_engine(); test_instruments(); test_builtin_bank(); test_system_api(); test_screen_choice(); test_determinism(); test_hwinfo();
    free(g_img);
    printf("\n%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
