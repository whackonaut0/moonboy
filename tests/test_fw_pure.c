/* Host tests for the firmware's hardware-independent helpers (firmware/main/mb_fw_pure.c). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "mb_fw_pure.h"

static int g_fail = 0, g_checks = 0;
#define CHECK(cond) do { g_checks++; if (!(cond)) { g_fail++; printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main(void)
{
    /* RGB565 conversion */
    uint8_t pal[MB_NUM_COLORS][3] = {{0}};
    pal[1][0] = 255; pal[1][1] = 255; pal[1][2] = 255;
    pal[2][0] = 255;                       /* pure red   */
    pal[3][1] = 255;                       /* pure green */
    pal[4][2] = 255;                       /* pure blue  */
    pal[5][0] = 0x48; pal[5][1] = 0x90; pal[5][2] = 0x28;
    uint16_t p565[MB_NUM_COLORS], pswp[MB_NUM_COLORS];
    mbfw_pal565(pal, p565, 0);
    mbfw_pal565(pal, pswp, 1);
    CHECK(p565[0] == 0x0000);
    CHECK(p565[1] == 0xFFFF);
    CHECK(p565[2] == 0xF800);
    CHECK(p565[3] == 0x07E0);
    CHECK(p565[4] == 0x001F);
    CHECK(p565[5] == (uint16_t)(((0x48 >> 3) << 11) | ((0x90 >> 2) << 5) | (0x28 >> 3)));
    CHECK(pswp[2] == 0x00F8);              /* 0xF800 byte-swapped */
    CHECK(pswp[3] == 0xE007);
    CHECK(pswp[4] == 0x1F00);
    for (int i = 0; i < MB_NUM_COLORS; i++) CHECK(pswp[i] == (uint16_t)((p565[i] >> 8) | (p565[i] << 8)));

    /* Expansion, both ways. A cart that draws at the panel's own width goes out one pixel for one; a
     * cart that chose 160 x 120 is doubled. Both paths must land on the same panel. */
    static uint8_t fb[MB_SCREEN_W * MB_SCREEN_H];
    for (int i = 6; i < MB_NUM_COLORS; i++) { pal[i][0] = (uint8_t)(i * 3); pal[i][1] = (uint8_t)(255 - i * 2); pal[i][2] = (uint8_t)(i * 7); }
    mbfw_pal565(pal, p565, 0);
    static uint16_t dst[MBFW_PANEL_W * 20];

    /* small screen: ten source rows become twenty panel rows, every pixel doubled */
    for (int y = 0; y < MB_SCREEN_H_SMALL; y++)
        for (int x = 0; x < MB_SCREEN_W_SMALL; x++)
            fb[y * MB_SCREEN_W_SMALL + x] = (uint8_t)((x + y * 3) % MB_NUM_COLORS);
    memset(dst, 0xAA, sizeof dst);
    mbfw_expand_rows(fb, MB_SCREEN_W_SMALL, 30, 10, p565, dst);
    int bad = 0;
    for (int py = 0; py < 20; py++)
        for (int px = 0; px < MBFW_PANEL_W; px++) {
            int sy = 30 + py / 2, sx = px / 2;
            if (dst[py * MBFW_PANEL_W + px] != p565[fb[sy * MB_SCREEN_W_SMALL + sx]]) bad++;
        }
    CHECK(bad == 0);
    CHECK(dst[0] == p565[fb[30 * MB_SCREEN_W_SMALL]]);
    CHECK(dst[MBFW_PANEL_W * 20 - 1] == p565[fb[39 * MB_SCREEN_W_SMALL + MB_SCREEN_W_SMALL - 1]]);

    /* full screen: twenty source rows become twenty panel rows, one for one */
    for (int y = 0; y < MB_SCREEN_H; y++)
        for (int x = 0; x < MB_SCREEN_W; x++)
            fb[y * MB_SCREEN_W + x] = (uint8_t)((x * 2 + y) % MB_NUM_COLORS);
    memset(dst, 0xAA, sizeof dst);
    mbfw_expand_rows(fb, MB_SCREEN_W, 30, 20, p565, dst);
    int bad1 = 0;
    for (int py = 0; py < 20; py++)
        for (int px = 0; px < MBFW_PANEL_W; px++)
            if (dst[py * MBFW_PANEL_W + px] != p565[fb[(30 + py) * MB_SCREEN_W + px]]) bad1++;
    CHECK(bad1 == 0);

    CHECK(p565[224] != p565[15] && p565[47] != p565[31]);   /* the table really has distinct entries */
    /* Ids 0..229 are real colours: 0..224 the 45 fixed palettes, 225..229 the live palette the system cart
     * re-tints for the splash logo. An id past the table is drawn as colour 0 and never reads past it. */
    CHECK(MB_NUM_COLORS == (MB_NUM_PALETTES + 1) * MB_PAL_COLORS);
    fb[0] = MB_NUM_COLORS - 1; mbfw_expand_rows(fb, MB_SCREEN_W_SMALL, 0, 1, p565, dst); CHECK(dst[0] == p565[MB_NUM_COLORS - 1]);
    fb[0] = MB_NUM_COLORS;     mbfw_expand_rows(fb, MB_SCREEN_W_SMALL, 0, 1, p565, dst); CHECK(dst[0] == p565[0]);
    fb[0] = 0xFF;              mbfw_expand_rows(fb, MB_SCREEN_W_SMALL, 0, 1, p565, dst); CHECK(dst[0] == p565[0]);

    /* 3D: the two lookup tables reproduce the core's mix (red from the left image, green and blue from the right) in RGB565 */
    {
        uint8_t lib[MB_NUM_COLORS][3]; mb_library_rgb(lib);
        uint16_t ll[MB_NUM_COLORS], lr[MB_NUM_COLORS], llsw[MB_NUM_COLORS], lrsw[MB_NUM_COLORS];
        mbfw_anaglyph_luts(lib, ll, lr, 0); mbfw_anaglyph_luts(lib, llsw, lrsw, 1);
        static uint8_t fl[MB_SCREEN_W * MB_SCREEN_H], fr[MB_SCREEN_W * MB_SCREEN_H];
        for (int i = 0; i < MB_SCREEN_W * MB_SCREEN_H; i++) { fl[i] = (uint8_t)(i % MB_NUM_COLORS); fr[i] = (uint8_t)((i * 7 + 3) % MB_NUM_COLORS); }
        static uint16_t a[MBFW_PANEL_W * 8], asw[MBFW_PANEL_W * 8];
        mbfw_expand_rows_anaglyph(fl, fr, MB_SCREEN_W_SMALL, 20, 4, ll, lr, a);
        mbfw_expand_rows_anaglyph(fl, fr, MB_SCREEN_W_SMALL, 20, 4, llsw, lrsw, asw);
        int badm = 0, badsw = 0;
        for (int py = 0; py < 8; py++) for (int pxx = 0; pxx < MBFW_PANEL_W; pxx++) {
            int sidx = (20 + py / 2) * MB_SCREEN_W_SMALL + pxx / 2;
            uint8_t o[3]; mb_anaglyph_rgb(lib[fl[sidx]], lib[fr[sidx]], o);
            uint16_t want = (uint16_t)(((o[0] >> 3) << 11) | ((o[1] >> 2) << 5) | (o[2] >> 3));
            if (a[py * MBFW_PANEL_W + pxx] != want) badm++;
            if (asw[py * MBFW_PANEL_W + pxx] != (uint16_t)((want >> 8) | (want << 8))) badsw++;
        }
        CHECK(badm == 0); CHECK(badsw == 0);
        /* ids outside the table fall back to colour 0 in both eyes and never read past the tables */
        fl[0] = MB_NUM_COLORS; fr[0] = 255;
        mbfw_expand_rows_anaglyph(fl, fr, MB_SCREEN_W_SMALL, 0, 1, ll, lr, a);
        CHECK(a[0] == (uint16_t)(ll[0] | lr[0]));
    }

    /* Cart-size acceptance: SD game carts are checked against the documented 5 MB ceiling
     * (MB_CART_MAX_BYTES), not the old 128 KB firmware setting. One byte under is accepted, one
     * byte over is refused with the documented message. */
    {
        char err[96] = "";
        CHECK(mbfw_sd_cart_check((unsigned long)MB_CART_MAX_BYTES - 1, err, sizeof err) == 0);
        CHECK(mbfw_sd_cart_check((unsigned long)MB_CART_MAX_BYTES, err, sizeof err) == 0);
        CHECK(mbfw_sd_cart_check((unsigned long)MB_CART_MAX_BYTES + 1, err, sizeof err) != 0);
        CHECK(strcmp(err, "cart is 5121 KB, this firmware allows 5120 KB") == 0);
        CHECK(mbfw_sd_cart_check(128ul * 1024 + 1, err, sizeof err) == 0);   /* old 128 KB cap is gone */
        /* The separate embedded system-cart guard stays at its conservative default (128 KB). */
        CHECK(mbfw_system_cart_check((unsigned long)MB_SYSTEM_CART_MAX_KB * 1024, MB_SYSTEM_CART_MAX_KB, err, sizeof err) == 0);
        CHECK(mbfw_system_cart_check((unsigned long)MB_SYSTEM_CART_MAX_KB * 1024 + 1, MB_SYSTEM_CART_MAX_KB, err, sizeof err) != 0);
        CHECK(strcmp(err, "system cart is 129 KB, this firmware allows 128 KB") == 0);
    }

    /* MCP23017 button map */
    CHECK(mbfw_buttons_from_mcp(0xFF, 0xFF) == 0);
    CHECK(mbfw_buttons_from_mcp(0xFE, 0xFF) == (1u << MB_UP));
    CHECK(mbfw_buttons_from_mcp(0xFD, 0xFF) == (1u << MB_DOWN));
    CHECK(mbfw_buttons_from_mcp(0xFB, 0xFF) == (1u << MB_LEFT));
    CHECK(mbfw_buttons_from_mcp(0xF7, 0xFF) == (1u << MB_RIGHT));
    CHECK(mbfw_buttons_from_mcp(0xEF, 0xFF) == (1u << MB_A));
    CHECK(mbfw_buttons_from_mcp(0xDF, 0xFF) == (1u << MB_B));
    CHECK(mbfw_buttons_from_mcp(0xBF, 0xFF) == (1u << MB_X));
    CHECK(mbfw_buttons_from_mcp(0xFF, 0xFE) == (1u << MB_Y));
    CHECK(mbfw_buttons_from_mcp(0xFF, 0xFD) == (1u << MB_START));
    CHECK(mbfw_buttons_from_mcp(0x7F, 0xFF) == 0);          /* GPA7 is not a button */
    CHECK(mbfw_buttons_from_mcp(0xFF, 0x7F) == 0);          /* GPB7 is not a button */
    CHECK(mbfw_buttons_from_mcp(0xFF, 0xFC) == ((1u << MB_Y) | (1u << MB_START)));   /* bits 0 and 1 low */
    CHECK(mbfw_buttons_from_mcp(0xFF, 0xFB) == 0);          /* GPB2 (spare) is ignored */
    CHECK(mbfw_buttons_from_mcp(0x00, 0x00) == ((1u << MB_BTN_COUNT) - 1));
    CHECK(mbfw_buttons_from_mcp(0xFF, 0x80) == ((1u << MB_Y) | (1u << MB_START)));

    /* battery formula: raw * 3.3 / 1023 * 3 */
    CHECK(mbfw_battery_mv(0) == 0);
    CHECK(mbfw_battery_mv(1023) == 9900);
    CHECK(mbfw_battery_mv(1024) == 0);
    for (uint32_t r = 0; r <= 1023; r++) {
        double ref = r * 3.3 / 1023.0 * 3.0 * 1000.0;
        double got = (double)mbfw_battery_mv(r);
        if (got < ref - 0.6 || got > ref + 0.6) { CHECK(0); break; }
    }
    CHECK(mbfw_battery_mv(424) == 4103);                    /* 424 * 3.3 / 1023 * 3 = 4.1032 V */

    /* LED byte order and cap */
    uint8_t rgb[MB_NUM_LEDS][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 255}};
    uint8_t grb[MB_NUM_LEDS * 3];
    mbfw_leds_to_grb(rgb, 255, grb);
    CHECK(grb[0] == 0 && grb[1] == 255 && grb[2] == 0);     /* red   -> G=0 R=255 B=0 */
    CHECK(grb[3] == 255 && grb[4] == 0 && grb[5] == 0);     /* green -> G=255 */
    CHECK(grb[6] == 0 && grb[7] == 0 && grb[8] == 255);     /* blue */
    mbfw_leds_to_grb(rgb, 128, grb);
    CHECK(grb[9] == 128 && grb[10] == 128 && grb[11] == 128);
    mbfw_leds_to_grb(rgb, 0, grb);
    for (int i = 0; i < 12; i++) CHECK(grb[i] == 0);
    mbfw_leds_to_grb(rgb, 999, grb);                        /* cap is clamped */
    CHECK(grb[1] == 255);
    mbfw_leds_to_grb(rgb, -5, grb);
    CHECK(grb[1] == 0);

    /* debounce */
    mbfw_debounce_t d = {0, 0};
    CHECK(mbfw_debounce(&d, 4) == 0);   /* first sighting */
    CHECK(mbfw_debounce(&d, 4) == 4);   /* confirmed */
    CHECK(mbfw_debounce(&d, 0) == 4);   /* single glitch ignored */
    CHECK(mbfw_debounce(&d, 4) == 4);
    CHECK(mbfw_debounce(&d, 0) == 4);
    CHECK(mbfw_debounce(&d, 0) == 0);   /* release confirmed */

    /* chord */
    mbfw_chord_t c = {0, 0};
    uint32_t chord = (1u << MB_X) | (1u << MB_Y) | (1u << MB_START);
    int fired = 0;
    for (int i = 0; i < 100; i++) fired += mbfw_chord_update(&c, chord, chord, 16, 1500);   /* 1600 ms */
    CHECK(fired == 1);                                       /* fires exactly once */
    CHECK(mbfw_chord_update(&c, 0, chord, 16, 1500) == 0);   /* release re-arms */
    fired = 0;
    for (int i = 0; i < 80; i++) fired += mbfw_chord_update(&c, chord | (1u << MB_A), chord, 16, 1500);  /* 1280 ms */
    CHECK(fired == 0);
    for (int i = 0; i < 30; i++) fired += mbfw_chord_update(&c, chord, chord, 16, 1500);
    CHECK(fired == 1);
    mbfw_chord_t c2 = {0, 0};
    for (int i = 0; i < 200; i++) fired += mbfw_chord_update(&c2, (1u << MB_X) | (1u << MB_Y), chord, 16, 1500);  /* partial chord */
    CHECK(fired == 1);
    CHECK(mbfw_chord_update(&c2, chord, 0, 16, 0) == 0);     /* empty chord never fires */

    /* touch: report parsing (layout as in Waveshare's reader) and mapping to game pixels */
    {
        uint8_t r[9] = {0}; int x = -1, y = -1;
        CHECK(mbfw_cst3530_parse(r, &x, &y) == 0);                       /* all zero = no touch */
        r[3] = 0x01; r[4] = 0x34; r[5] = 0x56; r[7] = 0x12; r[8] = 0x80;  /* one point: x = 0x234, y = 0x156 */
        CHECK(mbfw_cst3530_parse(r, &x, &y) == 1 && x == 0x234 && y == 0x156);
        r[8] = 0x0F; CHECK(mbfw_cst3530_parse(r, &x, &y) == 0);           /* high nibble of byte 8 zero = invalid */
        r[8] = 0x80; r[3] = 0x06; CHECK(mbfw_cst3530_parse(r, &x, &y) == 0);   /* more than 5 points = invalid */
        r[3] = 0x02; CHECK(mbfw_cst3530_parse(r, &x, &y) == 2);
        int gx, gy;
        /* The CST328 on the ESP32-S3 board: seven bytes at 0xD000, two-byte register address.
           Byte 0 low nibble 0x06 means finger 1 is down, byte 5 is the count, byte 6 is a fixed
           0xAB, and X and Y are twelve bits split across bytes 1/2 and the nibbles of byte 3. */
        unsigned char c[7] = {0};
        CHECK(mbfw_cst328_parse(c, &x, &y) == 0);                        /* all zero = no touch */
        c[0] = 0x16; c[1] = 0x12; c[2] = 0x0A; c[3] = 0x34; c[5] = 1; c[6] = 0xAB;
        CHECK(mbfw_cst328_parse(c, &x, &y) == 1 && x == 0x123 && y == 0x0A4);
        c[6] = 0x00; CHECK(mbfw_cst328_parse(c, &x, &y) == 0);           /* check byte wrong */
        c[6] = 0xAB; c[0] = 0x10; CHECK(mbfw_cst328_parse(c, &x, &y) == 0);  /* finger not down */
        c[0] = 0x16; c[5] = 6;  CHECK(mbfw_cst328_parse(c, &x, &y) == 0);    /* six fingers */
        c[5] = 5;  CHECK(mbfw_cst328_parse(c, &x, &y) == 5);
        c[5] = 0;  CHECK(mbfw_cst328_parse(c, &x, &y) == 0);             /* no fingers */

        /* A 320 x 240 cart fills the panel, so touch maps one to one. */
        mbfw_touch_to_game(0, 0, 0, 0, 320, 240, &gx, &gy);       CHECK(gx == 0 && gy == 0);
        mbfw_touch_to_game(239, 319, 0, 0, 320, 240, &gx, &gy);   CHECK(gx == 319 && gy == 239);
        mbfw_touch_to_game(0, 319, 0, 0, 320, 240, &gx, &gy);     CHECK(gx == 319 && gy == 0);   /* native y -> landscape x */
        mbfw_touch_to_game(0, 0, 1, 0, 320, 240, &gx, &gy);       CHECK(gx == 319 && gy == 0);   /* mirror X */
        mbfw_touch_to_game(0, 0, 0, 1, 320, 240, &gx, &gy);       CHECK(gx == 0 && gy == 239);   /* mirror Y */
        mbfw_touch_to_game(120, 160, 0, 0, 320, 240, &gx, &gy);   CHECK(gx == 160 && gy == 120);
        mbfw_touch_to_game(-5, 9999, 0, 0, 320, 240, &gx, &gy);   CHECK(gx == 319 && gy == 0);   /* clamped */

        /* A cart that asked for 160 x 120 gets the panel scaled onto its own screen. Without this
           every one of these came back at full panel scale, mb_set_touch clamped it to 159,119, and
           the entire right and bottom of such a cart stopped responding - on the board only, since
           the emulator has always scaled by the cart's screen. */
        mbfw_touch_to_game(0, 0, 0, 0, 160, 120, &gx, &gy);       CHECK(gx == 0 && gy == 0);
        mbfw_touch_to_game(239, 319, 0, 0, 160, 120, &gx, &gy);   CHECK(gx == 159 && gy == 119);  /* far corner, not clamped */
        mbfw_touch_to_game(120, 160, 0, 0, 160, 120, &gx, &gy);   CHECK(gx == 80 && gy == 60);    /* middle stays the middle */
        mbfw_touch_to_game(0, 319, 0, 0, 160, 120, &gx, &gy);     CHECK(gx == 159 && gy == 0);
        mbfw_touch_to_game(0, 0, 1, 0, 160, 120, &gx, &gy);       CHECK(gx == 159 && gy == 0);    /* mirror then scale */
        /* 0 or less means "the whole panel", so a caller that has no cart yet is not silently zeroed. */
        mbfw_touch_to_game(120, 160, 0, 0, 0, 0, &gx, &gy);       CHECK(gx == 160 && gy == 120);
    }

    printf("firmware helpers: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
