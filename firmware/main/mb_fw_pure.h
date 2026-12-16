/* Moonboy firmware: hardware-independent helpers.
 * No ESP-IDF includes here on purpose: these functions are unit-tested on the host (tests/test_fw_pure.c)
 * and then used unchanged by the firmware. */
#ifndef MB_FW_PURE_H
#define MB_FW_PURE_H

#include <stdint.h>
#include "moonboy.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Panel in landscape: 320 x 240. Game screen is 160 x 120, drawn at exactly 2x. */
#define MBFW_PANEL_W 320
#define MBFW_PANEL_H 240

/* Convert the 225-colour (45 palettes x 5) 8-bit-per-channel table to RGB565. If swap_bytes is non-zero the two bytes of each
 * value are swapped, which is what an SPI panel that wants the high byte first needs from a little-endian CPU. */
void mbfw_pal565(const uint8_t rgb[MB_NUM_COLORS][3], uint16_t out[MB_NUM_COLORS], int swap_bytes);

/* Expand src_rows rows of the 160-wide framebuffer of colour ids (starting at src_row0) to 2x size.
 * dst receives (src_rows * 2) rows of 320 pixels. An id outside 0..MB_NUM_COLORS-1 is drawn as colour 0 (never read past the table). */
void mbfw_expand_rows(const uint8_t *idx, int src_w, int src_row0, int src_rows, const uint16_t pal[MB_NUM_COLORS], uint16_t *dst);

/* 3D (anaglyph) output. The red channel of a pixel comes from the LEFT image (as the brightness of its colour, mb_anaglyph_red) and
 * green and blue from the RIGHT image, exactly like mb_anaglyph_rgb() in the core. Two tables make that one OR per pixel:
 * lut_left[id] holds the red bits, lut_right[id] the green and blue bits (already byte-swapped when swap_bytes is non-zero;
 * swapping the bytes of an OR equals the OR of the swapped parts). */
void mbfw_anaglyph_luts(const uint8_t rgb[MB_NUM_COLORS][3], uint16_t lut_left[MB_NUM_COLORS], uint16_t lut_right[MB_NUM_COLORS], int swap_bytes);
void mbfw_expand_rows_anaglyph(const uint8_t *left, const uint8_t *right, int src_w, int src_row0, int src_rows,
                               const uint16_t lut_left[MB_NUM_COLORS], const uint16_t lut_right[MB_NUM_COLORS], uint16_t *dst);

/* Cart-size acceptance. An SD game cart may be up to MB_CART_MAX_BYTES (5 MB, the documented
 * game-cart ceiling); returns 0 when accepted, else 1 and fills err with the message the console
 * shows ("cart is X KB, this firmware allows Y KB"). */
int mbfw_sd_cart_check(unsigned long size, char *err, size_t errsz);
/* Embedded system carts (launcher and diagnostics) are guarded separately by their own limit
 * in KB (CONFIG_MB_SYSTEM_CART_MAX_KB, default 128). Not a game limit. */
#ifndef MB_SYSTEM_CART_MAX_KB
#define MB_SYSTEM_CART_MAX_KB 128
#endif
int mbfw_system_cart_check(unsigned long size, unsigned limit_kb, char *err, size_t errsz);

/* Button expander: two bytes read from MCP23017 GPIOA, GPIOB. A pressed button pulls its pin to GND (bit = 0).
 * Returns a mask with bit MB_xxx set for every pressed button.
 * Pin assignment is the PROPOSED map from the working document (section 5, "Button map"). */
uint32_t mbfw_buttons_from_mcp(uint8_t gpioa, uint8_t gpiob);

/* Battery voltage in millivolts from a 0..1023 ADC raw value.
 * HISTORY: this served the C6 board's CH32V003 helper chip. The S3 board has no such chip and
 * hal_panel_battery_mv reports ESP_ERR_NOT_SUPPORTED, so nothing calls this now but its test. Kept
 * because a battery reading on this board is an open question, not a closed one.
 * Formula as documented by Waveshare: raw * 3.3 / 1023 * 3 volts. Returns 0 for out-of-range input. */
uint32_t mbfw_battery_mv(uint32_t raw);

/* LED data for 4 x WS2812B: RGB (as the core provides) to GRB byte order, each channel scaled by cap/255. */
void mbfw_leds_to_grb(const uint8_t rgb[MB_NUM_LEDS][3], int cap, uint8_t out[MB_NUM_LEDS * 3]);

/* Two-sample debounce: the output only changes when the same raw value is seen on two consecutive calls. */
typedef struct { uint32_t stable, last; } mbfw_debounce_t;
uint32_t mbfw_debounce(mbfw_debounce_t *d, uint32_t raw);

/* "Return to menu" chord: all buttons in `chord` held continuously for need_ms. Returns 1 once when reached. */
typedef struct { uint32_t held_ms; int fired; } mbfw_chord_t;
int mbfw_chord_update(mbfw_chord_t *c, uint32_t buttons, uint32_t chord, uint32_t dt_ms, uint32_t need_ms);

/* Touch panel (CST3530). The panel reports in its native portrait frame: x 0..239, y 0..319.
 * mbfw_cst3530_parse: `buf` holds the first 9 bytes read from register 0xD0070000 (layout as in Waveshare's example code).
 * Returns the number of touch points (0 = finger up, or the report is not valid) and the first point in *x, *y. */
int mbfw_cst3530_parse(const uint8_t *buf, int *x, int *y);
/* mbfw_cst328_parse: `buf` holds the 7 bytes read from register 0xD000 on the CST328 (the controller
 * on the ESP32-S3 board). Returns the number of fingers, 0 if the report is not a real touch. */
int mbfw_cst328_parse(const uint8_t *buf, int *x, int *y);

/* Map a native portrait touch point to the game pixels of a cart whose screen is screen_w x screen_h.
 * The landscape picture is the portrait panel turned by 90 degrees (landscape x = native y, landscape y = native x);
 * mirror_x / mirror_y then flip the 320 x 240 landscape axes so the touch can be made to agree with the display
 * rotation. The result is finally scaled onto the cart's own screen, so pass mb_screen_w/mb_screen_h of the running
 * cart and not the panel size: a cart that asked for 160 x 120 needs half, or its touch dies outside the top-left
 * quarter. Raw input is clamped to the panel. 0 or less for either size is read as the full panel. */
void mbfw_touch_to_game(int raw_x, int raw_y, int mirror_x, int mirror_y, int screen_w, int screen_h,
                        int *gx, int *gy);

#ifdef __cplusplus
}
#endif
#endif
