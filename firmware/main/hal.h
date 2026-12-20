/* Moonboy firmware: hardware abstraction for the Waveshare ESP32-S3-Touch-LCD-2.8 (SKU 27690).
 *
 * Status tags used in comments throughout the firmware:
 *   [WS]   taken from Waveshare's own example code or docs for this exact board (github.com/waveshareteam/
 *          ESP32-S3-Touch-LCD-2.8). Not yet run by us on hardware.
 *          A pin marked [WS] is the board's own wiring and is not ours to choose. A pin marked [PROP] is
 *          something we are adding to the board, and is the only kind you solder to.
 *   [SCH]  read from the official schematic.
 *   [PROP] a Moonboy proposal (matches the working document); nothing on the real board confirms it yet.
 */
#ifndef HAL_H
#define HAL_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"
#include "driver/gpio.h"
#include "moonboy.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- pin map: Waveshare ESP32-S3-Touch-LCD-2.8 (SKU 27690) -------------------------------------------------
 *
 * [WS] = from Waveshare's wiki page for this board. Nothing here has been checked against hardware yet;
 * docs/BRINGUP.md is the checklist. The board has two I2C buses on purpose: the touch panel sits alone on
 * its own, and everything else shares the other, which is where our button expander goes.
 *
 * This board replaced the ESP32-C6-Touch-LCD-2.8 because that one has 512 KB of SRAM and no PSRAM, which
 * forced the screen down to 160 x 120 - fewer pixels than a Game Boy Color - and left about 96 KB for a
 * game. This one has 8 MB of PSRAM, so the screen is 320 x 240 and a game is not squeezed at all. */
#define PIN_I2C_SDA     GPIO_NUM_11   /* [WS] IMU, RTC, and our MCP23017 */
#define PIN_I2C_SCL     GPIO_NUM_10
#define PIN_TP_SDA      GPIO_NUM_1    /* [WS] the touch panel has a bus to itself */
#define PIN_TP_SCL      GPIO_NUM_3
#define PIN_TP_INT      GPIO_NUM_4
#define PIN_TP_RST      GPIO_NUM_2
#define PIN_SPI_SCLK    GPIO_NUM_40   /* [WS] LCD */
#define PIN_SPI_MOSI    GPIO_NUM_45
#define PIN_SPI_MISO    GPIO_NUM_NC   /* the panel is write-only; the SD card is on its own SD-mode pins */
#define PIN_LCD_DC      GPIO_NUM_41
#define PIN_LCD_CS      GPIO_NUM_42
#define PIN_LCD_RST     GPIO_NUM_39   /* [WS] a real pin on this board, not a port expander bit */
#define PIN_LCD_BL      GPIO_NUM_5    /* [WS] backlight, driven by LEDC rather than a helper chip */
#define PIN_SD_CLK      GPIO_NUM_14   /* [WS] SDMMC 1-bit: CLK */
#define PIN_SD_CMD      GPIO_NUM_17   /* [WS] SDMMC 1-bit: CMD/MOSI */
#define PIN_SD_D0       GPIO_NUM_16   /* [WS] SDMMC 1-bit: D0/MISO; D1/D2 NC, D3/CS is GPIO21 and is unused in 1-bit mode */
#define PIN_I2S_LRCK    GPIO_NUM_38   /* [WS] PCM5101 DAC: output only, no codec to configure */
#define PIN_I2S_DOUT    GPIO_NUM_47
#define PIN_I2S_BCLK    GPIO_NUM_48
#define PIN_BOOT        GPIO_NUM_0    /* strapping pin, readable as a button after boot */
#define PIN_LED_DATA    GPIO_NUM_18   /* [PROP] 12-pin header J8 pin 11; WS2812B ECO data via SN74AHCT125N, 5 V */
#define PIN_SPARE_IO    GPIO_NUM_15   /* [PROP] 12-pin header J8 pin 12; free (schematic alternate SD_D2 label unused in 1-bit SD) */
#define PIN_BAT_ADC     GPIO_NUM_8    /* [SCH] [WS] BAT_ADC: R5 200K / R11 100K divider, 3:1 */
#define PIN_PWR_KEY     GPIO_NUM_6    /* [WS] [SCH] PWR_KEY_Input, power key (active low): demo PWR_Key.h line 4 */
#define PIN_PWR_HOLD    GPIO_NUM_7    /* [WS] [SCH] PWR_Control, holds battery power through T2: demo PWR_Key.h line 5 */

#define I2C_ADDR_MCP23017   0x20      /* button expander, A2:A0 = 000 (DECIDED Round 30) */
#define I2C_ADDR_QMI8658    0x6B      /* [WS] IMU */
#define I2C_ADDR_PCF85063   0x51      /* [WS] real time clock */
/* Two touch controllers, because this board has two revisions. V1 has a CST328 at 0x1A with
 * two-byte register addresses; V2, which is what has shipped since 5 June 2026, has a CST3530 at
 * 0x58 with four-byte ones. Which one is in your hands is written on a label on the back. The
 * firmware probes both and uses whichever answers, so it does not have to be told. */
#define I2C_ADDR_CST328     0x1A      /* [WS] V1 boards */
#define I2C_ADDR_CST3530    0x58      /* [WS] V2 boards, June 2026 onward */

/* ---- i2c ---------------------------------------------------------------------------------------------------- */
esp_err_t hal_i2c_init(void);
esp_err_t hal_i2c_probe(uint8_t addr);
esp_err_t hal_i2c_write_reg(uint8_t addr, uint8_t reg, const uint8_t *data, size_t n);
esp_err_t hal_i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t *data, size_t n);
esp_err_t hal_i2c_read_reg32(uint8_t addr, uint32_t reg, uint8_t *data, size_t n);   /* 4-byte register address */
esp_err_t hal_i2c_write_reg32(uint8_t addr, uint32_t reg, const uint8_t *data, size_t n);
/* The touch panel is on a second bus of its own on this board, with 2-byte register addresses. */
esp_err_t hal_i2c_tp_probe(uint8_t addr);
esp_err_t hal_i2c_tp_read_reg16(uint8_t addr, uint16_t reg, uint8_t *data, size_t n);
esp_err_t hal_i2c_tp_write_reg16(uint8_t addr, uint16_t reg, const uint8_t *data, size_t n);
esp_err_t hal_i2c_tp_read_reg32(uint8_t addr, uint32_t reg, uint8_t *data, size_t n);
esp_err_t hal_i2c_tp_write_reg32(uint8_t addr, uint32_t reg, const uint8_t *data, size_t n);

/* ---- panel power: backlight and the reset lines ------------------------------------------------------------
 * The C6 board put these behind a CH32V003 helper chip on I2C. This board brings them out as plain pins, so
 * the whole shim is gone: the backlight is an LEDC channel and the resets are GPIOs.
 *
 * Battery voltage is read from GPIO8 (ADC1 channel 7) through the schematic's R5 200K / R11 100K
 * divider. Read-only: the ETA6098 charger is handled in hardware and its STAT pin drives the red
 * charge LED only, so there is no charge-active flag for firmware to read. */
esp_err_t hal_panel_init(void);                               /* backlight off, reset lines released */
esp_err_t hal_backlight(int percent);                         /* 0..100, LEDC on PIN_LCD_BL */
esp_err_t hal_panel_reset(int pin);                           /* 10 ms low, 10 ms high */
esp_err_t hal_battery_mv(int *mv);                            /* battery mV, 0 when absent; ESP_ERR_NOT_SUPPORTED if the ADC will not start */
/* Boot-time battery power hold only, copied from Waveshare's PWR_Init (PWR_Key.c lines 50-58):
 * GPIO6 input, GPIO7 output low, wait 100 ms, drive GPIO7 high only if GPIO6 is still low.
 * This is a power-hold, NOT power management: no long-press menu, no shutdown, no sleep. */
esp_err_t hal_battery_power_hold(void);

/* ---- shared SPI bus --------------------------------------------------------------------------------------------- */
esp_err_t hal_spi_init(void);

/* ---- display: 320 x 240 landscape, game screen shown at 2x ---------------------------------------------------- */
esp_err_t hal_display_init(void);
void      hal_display_set_live(const uint8_t rgb[MB_PAL_COLORS][3]);   /* re-tint the live palette (colour ids 225..229) */
void      hal_display_present(const uint8_t *fb);              /* colour ids */
void      hal_display_wait_idle(void);                        /* wait until every queued strip has been sent */
void      hal_display_fill(uint16_t rgb565_native);           /* diagnostics: whole panel one colour (native byte order) */
uint16_t  hal_display_color(uint8_t r, uint8_t g, uint8_t b); /* RGB888 -> panel byte order */

/* ---- LEDs ------------------------------------------------------------------------------------------------------- */
esp_err_t hal_leds_init(void);
void      hal_leds_write(const uint8_t rgb[MB_NUM_LEDS][3]);  /* applies the brightness cap and the low-battery cut-off */
void      hal_leds_set_enabled(bool on);

/* ---- buttons ---------------------------------------------------------------------------------------------------- */
esp_err_t hal_buttons_init(void);
uint32_t  hal_buttons_read(void);                             /* bit MB_xxx set = pressed */
bool      hal_buttons_have_expander(void);
bool      hal_boot_pressed(void);

/* ---- touch screen ----------------------------------------------------------------------------------------------- */
esp_err_t hal_touch_init(void);                               /* resets the controller and checks that it answers */
bool      hal_touch_present(void);
const char *hal_touch_kind(void);                             /* "CST328", "CST3530", or "" if neither answered */
bool      hal_touch_read(int screen_w, int screen_h, int *gx, int *gy);
                                                              /* true while a finger is down. Pass the running cart's
                                                                 screen (mb_screen_w/h): the result is in ITS pixels,
                                                                 not the panel's 320 x 240. */

/* ---- audio ------------------------------------------------------------------------------------------------------ */
typedef struct { void (*render)(int16_t *out, int n, void *user); void *user; } hal_audio_source_t;
esp_err_t hal_audio_init(const hal_audio_source_t *src);      /* starts I2S, codec and the audio task; amplifier stays off */
esp_err_t hal_audio_set_amp(bool on);
esp_err_t hal_audio_set_volume(int percent);

/* ---- storage ---------------------------------------------------------------------------------------------------- */
esp_err_t hal_storage_init(void);                             /* NVS; always works */
bool      hal_sd_mount(void);                                 /* true if a card with a FAT file system is present */
int       hal_save_read(void *user, uint32_t cart_id, uint8_t *buf, int max);
int       hal_save_write(void *user, uint32_t cart_id, const uint8_t *buf, int len);
bool      hal_settings_load(int *volume, int *brightness, int *leds, int *theme, int *font);   /* console settings (home screen); false = none saved yet */
void      hal_settings_save(int volume, int brightness, int leds, int theme, int font);

#ifdef __cplusplus
}
#endif
#endif
