#include "mb_fw_pure.h"
#include <stdio.h>

void mbfw_pal565(const uint8_t rgb[MB_NUM_COLORS][3], uint16_t out[MB_NUM_COLORS], int swap_bytes)
{
    for (int i = 0; i < MB_NUM_COLORS; i++) {
        uint16_t v = (uint16_t)(((rgb[i][0] >> 3) << 11) | ((rgb[i][1] >> 2) << 5) | (rgb[i][2] >> 3));
        out[i] = swap_bytes ? (uint16_t)((v >> 8) | (v << 8)) : v;
    }
}

/* A cart that draws at the panel's own size goes out one pixel for one. A cart that chose 160 x 120 is
 * doubled here, which is where the old unconditional 2x used to live. */
void mbfw_expand_rows(const uint8_t *idx, int src_w, int src_row0, int src_rows,
                      const uint16_t pal[MB_NUM_COLORS], uint16_t *dst)
{
    int zoom = (src_w >= MBFW_PANEL_W) ? 1 : 2;
    for (int r = 0; r < src_rows; r++) {
        const uint8_t *src = idx + (size_t)(src_row0 + r) * src_w;
        uint16_t *d0 = dst + (size_t)(r * zoom) * MBFW_PANEL_W;
        for (int x = 0; x < src_w; x++) {
            uint16_t c = pal[src[x] < MB_NUM_COLORS ? src[x] : 0];
            if (zoom == 1) d0[x] = c;
            else { uint16_t *d1 = d0 + MBFW_PANEL_W;
                   d0[x * 2] = c; d0[x * 2 + 1] = c;
                   d1[x * 2] = c; d1[x * 2 + 1] = c; }
        }
    }
}

void mbfw_anaglyph_luts(const uint8_t rgb[MB_NUM_COLORS][3], uint16_t lut_left[MB_NUM_COLORS], uint16_t lut_right[MB_NUM_COLORS], int swap_bytes)
{
    for (int i = 0; i < MB_NUM_COLORS; i++) {
        uint16_t l = (uint16_t)((mb_anaglyph_red(rgb[i]) >> 3) << 11);
        uint16_t r = (uint16_t)(((rgb[i][1] >> 2) << 5) | (rgb[i][2] >> 3));
        lut_left[i]  = swap_bytes ? (uint16_t)((l >> 8) | (l << 8)) : l;
        lut_right[i] = swap_bytes ? (uint16_t)((r >> 8) | (r << 8)) : r;
    }
}

void mbfw_expand_rows_anaglyph(const uint8_t *left, const uint8_t *right, int src_w, int src_row0, int src_rows,
                               const uint16_t lut_left[MB_NUM_COLORS], const uint16_t lut_right[MB_NUM_COLORS], uint16_t *dst)
{
    int zoom = (src_w >= MBFW_PANEL_W) ? 1 : 2;
    for (int r = 0; r < src_rows; r++) {
        const uint8_t *sl = left  + (size_t)(src_row0 + r) * src_w;
        const uint8_t *sr = right + (size_t)(src_row0 + r) * src_w;
        uint16_t *d0 = dst + (size_t)(r * zoom) * MBFW_PANEL_W;
        for (int x = 0; x < src_w; x++) {
            uint16_t c = (uint16_t)(lut_left[sl[x] < MB_NUM_COLORS ? sl[x] : 0] |
                                    lut_right[sr[x] < MB_NUM_COLORS ? sr[x] : 0]);
            if (zoom == 1) d0[x] = c;
            else { uint16_t *d1 = d0 + MBFW_PANEL_W;
                   d0[x * 2] = c; d0[x * 2 + 1] = c;
                   d1[x * 2] = c; d1[x * 2 + 1] = c; }
        }
    }
}

int mbfw_sd_cart_check(unsigned long size, char *err, size_t errsz)
{
    if (size > (unsigned long)MB_CART_MAX_BYTES) {
        snprintf(err, errsz, "cart is %u KB, this firmware allows %u KB",
                 (unsigned)((size + 1023) / 1024), (unsigned)(MB_CART_MAX_BYTES / 1024));
        return 1;
    }
    return 0;
}

int mbfw_system_cart_check(unsigned long size, unsigned limit_kb, char *err, size_t errsz)
{
    unsigned long limit = (unsigned long)limit_kb * 1024;
    if (size > limit) {
        snprintf(err, errsz, "system cart is %u KB, this firmware allows %u KB",
                 (unsigned)((size + 1023) / 1024), (unsigned)(limit / 1024));
        return 1;
    }
    return 0;
}

uint32_t mbfw_buttons_from_mcp(uint8_t gpioa, uint8_t gpiob)
{
    uint32_t m = 0;
    /* GPA0 Up, GPA1 Down, GPA2 Left, GPA3 Right, GPA4 A, GPA5 B, GPA6 X, GPB0 Y, GPB1 START (active low) */
    if (!(gpioa & 0x01)) m |= 1u << MB_UP;
    if (!(gpioa & 0x02)) m |= 1u << MB_DOWN;
    if (!(gpioa & 0x04)) m |= 1u << MB_LEFT;
    if (!(gpioa & 0x08)) m |= 1u << MB_RIGHT;
    if (!(gpioa & 0x10)) m |= 1u << MB_A;
    if (!(gpioa & 0x20)) m |= 1u << MB_B;
    if (!(gpioa & 0x40)) m |= 1u << MB_X;
    if (!(gpiob & 0x01)) m |= 1u << MB_Y;
    if (!(gpiob & 0x02)) m |= 1u << MB_START;
    return m;
}

uint32_t mbfw_battery_mv(uint32_t raw)
{
    if (raw > 1023) return 0;
    return (raw * 9900u + 511u) / 1023u;   /* raw * 3.3 / 1023 * 3 V, in mV, rounded */
}

void mbfw_leds_to_grb(const uint8_t rgb[MB_NUM_LEDS][3], int cap, uint8_t out[MB_NUM_LEDS * 3])
{
    if (cap < 0) cap = 0;
    if (cap > 255) cap = 255;
    for (int i = 0; i < MB_NUM_LEDS; i++) {
        out[i * 3 + 0] = (uint8_t)((rgb[i][1] * cap + 127) / 255);   /* G */
        out[i * 3 + 1] = (uint8_t)((rgb[i][0] * cap + 127) / 255);   /* R */
        out[i * 3 + 2] = (uint8_t)((rgb[i][2] * cap + 127) / 255);   /* B */
    }
}

uint32_t mbfw_debounce(mbfw_debounce_t *d, uint32_t raw)
{
    if (raw == d->last) d->stable = raw;
    d->last = raw;
    return d->stable;
}

int mbfw_chord_update(mbfw_chord_t *c, uint32_t buttons, uint32_t chord, uint32_t dt_ms, uint32_t need_ms)
{
    if ((buttons & chord) == chord && chord != 0) {
        c->held_ms += dt_ms;
        if (!c->fired && c->held_ms >= need_ms) { c->fired = 1; return 1; }
    } else {
        c->held_ms = 0; c->fired = 0;
    }
    return 0;
}

/* The CST328 on the ESP32-S3 board. Seven bytes read from register 0xD000, two-byte register
 * address, high byte first. The layout is the Hynitron CST3xx one, as used by Waveshare's own
 * esp_lcd_touch_cst328 component, ESPHome's cst328 and the mainline Linux hynitron_cstxxx driver:
 *
 *   0  high nibble: finger id      low nibble: status, 0x06 means pressed
 *   1  X >> 4
 *   2  Y >> 4
 *   3  high nibble: X & 0x0F       low nibble: Y & 0x0F
 *   4  pressure
 *   5  number of fingers
 *   6  a fixed 0xAB, which is the cheap check that the report is real
 *
 * UNVERIFIED on hardware: no Moonboy has been built. If the dot in the DIAGNOSTICS cart is not
 * under your finger, that is what the two mirror flags are for; if there is no dot at all, this
 * parse is the first thing to doubt. */
int mbfw_cst328_parse(const uint8_t *buf, int *x, int *y)
{
    int cnt = buf[5] & 0x0F;
    if (cnt == 0 || cnt > 5) return 0;
    if (buf[6] != 0xAB) return 0;                 /* the controller's own check byte */
    if ((buf[0] & 0x0F) != 0x06) return 0;        /* finger 1 is not down */
    *x = ((int)buf[1] << 4) | ((buf[3] & 0xF0) >> 4);
    *y = ((int)buf[2] << 4) | (buf[3] & 0x0F);
    return cnt;
}

int mbfw_cst3530_parse(const uint8_t *buf, int *x, int *y)
{
    /* Same validity tests as Waveshare's reader: the low nibble of byte 3 is the point count; the high nibble of
     * byte 8 must not be zero. */
    int cnt = buf[3] & 0x0F;
    if (cnt == 0 || (buf[8] & 0xF0) == 0 || cnt > 5) return 0;
    *x = ((buf[7] & 0x0F) << 8) + buf[4];
    *y = ((buf[7] & 0xF0) << 4) + buf[5];
    return cnt;
}

void mbfw_touch_to_game(int raw_x, int raw_y, int mirror_x, int mirror_y, int screen_w, int screen_h,
                        int *gx, int *gy)
{
    if (raw_x < 0) raw_x = 0;
    if (raw_x > MBFW_PANEL_H - 1) raw_x = MBFW_PANEL_H - 1;       /* native width 240 = landscape height */
    if (raw_y < 0) raw_y = 0;
    if (raw_y > MBFW_PANEL_W - 1) raw_y = MBFW_PANEL_W - 1;       /* native height 320 = landscape width */
    int lx = raw_y, ly = raw_x;
    if (mirror_x) lx = MBFW_PANEL_W - 1 - lx;
    if (mirror_y) ly = MBFW_PANEL_H - 1 - ly;
    /* Scale the panel onto the screen the running cart actually asked for. A 320 x 240 cart is one
     * to one; a cart that asked for 160 x 120 gets half, and must, or every touch outside the
     * top-left quarter is clamped onto the screen edge by mb_set_touch and the whole right and
     * bottom of such a cart stops responding. The emulator has always scaled by the cart's screen,
     * so without this a 160 x 120 cart works on a laptop and is broken on the board - which is the
     * worst way round for a bug to be. The screen size is a parameter rather than a constant so
     * that it cannot be left out again. */
    if (screen_w <= 0) screen_w = MBFW_PANEL_W;
    if (screen_h <= 0) screen_h = MBFW_PANEL_H;
    *gx = lx * screen_w / MBFW_PANEL_W;
    *gy = ly * screen_h / MBFW_PANEL_H;
}
