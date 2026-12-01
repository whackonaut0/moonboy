/* Moonboy firmware: hardware abstraction for the Waveshare ESP32-C6-Touch-LCD-2.8.
 *
 * Status tags used in comments throughout the firmware:
 *   [WS]   taken from Waveshare's own example code or docs for this exact board (github.com/waveshareteam/
 *          ESP32-C6-Touch-LCD-2.8). Not yet run by us on hardware, because the board has not arrived.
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

/* ---- pin map ---------------------------------------------------------------------------------------------- */
#define PIN_I2C_SDA     GPIO_NUM_6    /* [SCH][WS] shared by CH32V003, ES8311, touch, RTC, IMU, SHTC3 (and the button expander) */
#define PIN_I2C_SCL     GPIO_NUM_7
#define PIN_SPI_SCLK    GPIO_NUM_0    /* [SCH][WS] shared by LCD and microSD */
#define PIN_SPI_MOSI    GPIO_NUM_1
#define PIN_SPI_MISO    GPIO_NUM_8
#define PIN_LCD_DC      GPIO_NUM_10
#define PIN_LCD_CS      GPIO_NUM_11
#define PIN_SD_CS       GPIO_NUM_23
#define PIN_I2S_BCLK    GPIO_NUM_15   /* [SCH][WS] */
#define PIN_I2S_LRCK    GPIO_NUM_3
#define PIN_I2S_GPIO2   GPIO_NUM_2    /* schematic net I2S_ASDOUT; Waveshare's code drives this pin as the MCU data OUTPUT */
#define PIN_I2S_GPIO20  GPIO_NUM_20   /* schematic net I2S_DSDIN;  Waveshare's code uses this pin as the MCU data INPUT   */
#define PIN_BOOT        GPIO_NUM_9    /* [SCH][WS] strapping pin, readable as a button after boot */
#define PIN_LED_DATA    GPIO_NUM_4    /* [PROP] header J4 pin 7, WS2812B-V6 chain */

#define I2C_ADDR_CH32V003   0x24      /* [WS] */
#define I2C_ADDR_ES8311     0x18      /* [SCH] */
#define I2C_ADDR_MCP23017   0x20      /* [PROP] button expander, A2:A0 = 000 */
#define I2C_ADDR_CST3530    0x58      /* [WS] touch controller (INT = GPIO18 [WS], reset = CH32V003 EXIO0 [WS]) */

/* CH32V003 output bit numbers (EXIOn = bit n) [WS] */
#define EXIO_TOUCH_RST  0
#define EXIO_LCD_RST    1
#define EXIO_PA_CTRL    3

/* ---- i2c ---------------------------------------------------------------------------------------------------- */
esp_err_t hal_i2c_init(void);
esp_err_t hal_i2c_probe(uint8_t addr);
esp_err_t hal_i2c_write_reg(uint8_t addr, uint8_t reg, const uint8_t *data, size_t n);
esp_err_t hal_i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t *data, size_t n);
esp_err_t hal_i2c_read_reg32(uint8_t addr, uint32_t reg, uint8_t *data, size_t n);   /* 4-byte register address */
esp_err_t hal_i2c_write_reg32(uint8_t addr, uint32_t reg, const uint8_t *data, size_t n);

/* ---- CH32V003 I/O chip: backlight, reset lines, amplifier enable, battery ADC ------------------------------------ */
esp_err_t hal_ch32_init(void);                                /* releases the reset lines, amplifier off */
esp_err_t hal_ch32_set(int exio, bool level);                 /* drive one EXIO output */
esp_err_t hal_ch32_backlight(int percent);                    /* 0..100 */
esp_err_t hal_ch32_battery_raw(uint32_t *raw);                /* average of 8 samples, 0..1023. Blocks about 40 ms. */
esp_err_t hal_ch32_read_u8(uint8_t reg, uint8_t *v);          /* diagnostics */

/* ---- shared SPI bus --------------------------------------------------------------------------------------------- */
esp_err_t hal_spi_init(void);

/* ---- display: 320 x 240 landscape, game screen shown at 2x ---------------------------------------------------- */
esp_err_t hal_display_init(void);
void      hal_display_set_live(const uint8_t rgb[MB_PAL_COLORS][3]);   /* re-tint the live palette (colour ids 225..229) */
void      hal_display_present(const uint8_t *left160x120, const uint8_t *right160x120);   /* colour ids; right = NULL shows one flat image, else the red/cyan 3D picture */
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
bool      hal_touch_read(int *gx, int *gy);                   /* true while a finger is down; game pixels (160 x 120) */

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
bool      hal_settings_load(int *volume, int *brightness, int *leds, int *stereo, int *theme, int *font);   /* console settings (home screen); false = none saved yet */
void      hal_settings_save(int volume, int brightness, int leds, int stereo, int theme, int font);

#ifdef __cplusplus
}
#endif
#endif
