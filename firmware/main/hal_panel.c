/* Backlight and the panel's reset lines.
 *
 * On the ESP32-C6 board these hung off a CH32V003 helper chip on I2C, and this file used to be a
 * shim that talked to it. The ESP32-S3-Touch-LCD-2.8 brings all three out as ordinary pins, so the
 * helper chip, its register map and its I2C round trips are gone: the backlight is one LEDC channel
 * and the resets are two GPIOs.
 *
 * Battery voltage is the one thing lost in the swap. The C6 board's helper chip had an ADC on the
 * battery; Waveshare's page for this board lists a charging manager but names no divider or ADC pin
 * for reading the cell. Rather than guess a pin and report a confident wrong number, hal_battery_mv
 * says it cannot, and the launcher shows no battery figure instead of a false one. Settle it against
 * the schematic at bring-up: docs/BRINGUP.md, section A. */
#include "hal.h"
#include "driver/ledc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "hal_panel";

#define BL_TIMER    LEDC_TIMER_0
#define BL_CHANNEL  LEDC_CHANNEL_0
#define BL_MODE     LEDC_LOW_SPEED_MODE
#define BL_RES      LEDC_TIMER_10_BIT          /* 0..1023 */
#define BL_FREQ_HZ  20000                      /* above hearing, so a dimmed screen does not whine */

static bool s_ready;

esp_err_t hal_panel_init(void)
{
    const gpio_config_t g = {
        .pin_bit_mask = (1ULL << PIN_LCD_RST) | (1ULL << PIN_TP_RST),
        .mode = GPIO_MODE_OUTPUT,
    };
    esp_err_t e = gpio_config(&g);
    if (e != ESP_OK) return e;
    gpio_set_level(PIN_LCD_RST, 1);            /* both parts out of reset; each driver pulses its own */
    gpio_set_level(PIN_TP_RST, 1);

    const ledc_timer_config_t t = {
        .speed_mode = BL_MODE, .timer_num = BL_TIMER, .duty_resolution = BL_RES,
        .freq_hz = BL_FREQ_HZ, .clk_cfg = LEDC_AUTO_CLK,
    };
    if ((e = ledc_timer_config(&t)) != ESP_OK) return e;
    const ledc_channel_config_t c = {
        .gpio_num = PIN_LCD_BL, .speed_mode = BL_MODE, .channel = BL_CHANNEL,
        .timer_sel = BL_TIMER, .duty = 0, .hpoint = 0,
    };
    if ((e = ledc_channel_config(&c)) != ESP_OK) return e;
    s_ready = true;
    ESP_LOGI(TAG, "backlight on GPIO%d, LCD reset GPIO%d, touch reset GPIO%d",
             PIN_LCD_BL, PIN_LCD_RST, PIN_TP_RST);
    return ESP_OK;
}

esp_err_t hal_backlight(int percent)
{
    if (!s_ready) return ESP_ERR_INVALID_STATE;
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    uint32_t duty = (uint32_t)((1023 * percent + 50) / 100);
    esp_err_t e = ledc_set_duty(BL_MODE, BL_CHANNEL, duty);
    if (e != ESP_OK) return e;
    return ledc_update_duty(BL_MODE, BL_CHANNEL);
}

esp_err_t hal_panel_reset(int pin)
{
    gpio_set_level(pin, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(pin, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    return ESP_OK;
}

esp_err_t hal_battery_mv(int *mv)
{
    (void)mv;
    return ESP_ERR_NOT_SUPPORTED;              /* see the note at the top of this file */
}
