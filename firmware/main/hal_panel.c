/* Backlight, the panel's reset lines, and the battery sense input.
 *
 * On the ESP32-C6 board these hung off a CH32V003 helper chip on I2C, and this file used to be a
 * shim that talked to it. The ESP32-S3-Touch-LCD-2.8 brings all three out as ordinary pins, so the
 * helper chip, its register map and its I2C round trips are gone: the backlight is one LEDC channel
 * and the resets are two GPIOs.
 *
 * Battery voltage is read from GPIO8 (ADC1 channel 7) through the R5 200K / R11 100K divider.
 * Waveshare's schematic page 1 names the net BAT_ADC; the ESP-IDF demo reads ADC_CHANNEL_7 with
 * 12 dB attenuation (BAT_Driver.h line 13). Charging is hardware-only and the ETA6098 STAT pin
 * drives the red charge LED, not an MCU pin: there is no charge-active flag to read. */
#include "hal.h"
#include "mb_fw_pure.h"
#include "driver/ledc.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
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

/* Battery sense: one ADC unit and calibration handle, created once on the first read. Steady state
 * holds no extra heap beyond these handles. */
#define BAT_ADC_CHAN  ADC_CHANNEL_7            /* GPIO8 */
static adc_oneshot_unit_handle_t s_bat_adc;
static adc_cali_handle_t         s_bat_cali;
static bool                      s_bat_adc_tried;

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

/* Battery power hold at boot, the minimum from Waveshare's PWR_Init (PWR_Key.c lines 50-58): the
 * board stays on from battery only if GPIO7 (PWR_Control) is driven high after the power key on
 * GPIO6 is seen held (active low) at boot. No loop, no long-press, no shutdown, no sleep. */
esp_err_t hal_battery_power_hold(void)
{
    gpio_reset_pin(PIN_PWR_KEY);
    gpio_set_direction(PIN_PWR_KEY, GPIO_MODE_INPUT);
    gpio_reset_pin(PIN_PWR_HOLD);
    gpio_set_direction(PIN_PWR_HOLD, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_PWR_HOLD, 0);
    vTaskDelay(pdMS_TO_TICKS(100));            /* time to hold the power key at boot */
    int key = gpio_get_level(PIN_PWR_KEY);
    int hold = mbfw_battery_latch_on(key);
    if (hold) gpio_set_level(PIN_PWR_HOLD, 1);
    ESP_LOGI(TAG, "battery power hold %s (power key level %d)", hold ? "on" : "off", key);
    return ESP_OK;
}

static void battery_adc_init(void)
{
    if (s_bat_adc_tried) return;
    s_bat_adc_tried = true;
    const adc_oneshot_unit_init_cfg_t unit = { .unit_id = ADC_UNIT_1 };
    if (adc_oneshot_new_unit(&unit, &s_bat_adc) != ESP_OK) {
        s_bat_adc = NULL;
        ESP_LOGW(TAG, "battery ADC unit would not start");
        return;
    }
    const adc_oneshot_chan_cfg_t chan = { .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT };
    if (adc_oneshot_config_channel(s_bat_adc, BAT_ADC_CHAN, &chan) != ESP_OK) {
        ESP_LOGW(TAG, "battery ADC channel would not configure");
        adc_oneshot_del_unit(s_bat_adc);
        s_bat_adc = NULL;
        return;
    }
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    adc_cali_curve_fitting_config_t cf = {
        .unit_id = ADC_UNIT_1, .chan = BAT_ADC_CHAN,
        .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    if (adc_cali_create_scheme_curve_fitting(&cf, &s_bat_cali) != ESP_OK) s_bat_cali = NULL;
#endif
#if ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
    if (!s_bat_cali) {
        adc_cali_line_fitting_config_t lf = {
            .unit_id = ADC_UNIT_1, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT,
        };
        if (adc_cali_create_scheme_line_fitting(&lf, &s_bat_cali) != ESP_OK) s_bat_cali = NULL;
    }
#endif
    ESP_LOGI(TAG, "battery sense on GPIO%d (ADC1 channel 7), %s", PIN_BAT_ADC,
             s_bat_cali ? "calibrated" : "uncalibrated");
}

esp_err_t hal_battery_mv(int *mv)
{
    if (!mv) return ESP_ERR_INVALID_ARG;
    battery_adc_init();
    if (!s_bat_adc) return ESP_ERR_NOT_SUPPORTED;
    int raw = 0;
    esp_err_t e = adc_oneshot_read(s_bat_adc, BAT_ADC_CHAN, &raw);
    if (e != ESP_OK) return e;
    int adc_mv = 0;
    if (s_bat_cali) {
        e = adc_cali_raw_to_voltage(s_bat_cali, raw, &adc_mv);
        if (e != ESP_OK) return e;
    } else {
        adc_mv = raw * 3300 / 4095;            /* uncalibrated fallback, still 12-bit */
    }
    if (adc_mv < 0) adc_mv = 0;
    *mv = (int)mbfw_battery_mv((uint32_t)adc_mv);
    return ESP_OK;
}
