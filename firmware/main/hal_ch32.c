/* CH32V003 I/O chip at I2C 0x24.
 *
 * Register map and start-up values: Waveshare's own Arduino board code for this board
 * (examples/arduino/libraries/board_config/src/Board_IO.cpp) [WS]:
 *   0x02 direction (1 = output), 0x03 output levels, 0x05 backlight PWM 0..255, 0x06 battery ADC (2 bytes, low first).
 * Their init writes the output register first (touch reset and LCD reset released, amplifier off) and then the
 * direction register (EXIO0, EXIO1, EXIO3 as outputs). Other EXIO pins are left as inputs.
 * Battery maths (raw * 3.3 / 1023 * 3) is from docs/ch32v003.md in the same repository [WS]. */
#include "hal.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "hal_ch32";
#define REG_MODE 0x02
#define REG_OUT  0x03
#define REG_PWM  0x05
#define REG_ADC  0x06

static uint8_t s_out, s_dir;
static bool s_ok;

esp_err_t hal_ch32_init(void)
{
    s_out = (1u << EXIO_TOUCH_RST) | (1u << EXIO_LCD_RST);   /* resets released, amplifier off */
    s_dir = (1u << EXIO_TOUCH_RST) | (1u << EXIO_LCD_RST) | (1u << EXIO_PA_CTRL);
    esp_err_t e = hal_i2c_write_reg(I2C_ADDR_CH32V003, REG_OUT, &s_out, 1);
    if (e == ESP_OK) e = hal_i2c_write_reg(I2C_ADDR_CH32V003, REG_MODE, &s_dir, 1);
    s_ok = (e == ESP_OK);
    if (!s_ok) ESP_LOGE(TAG, "CH32V003 (0x24) did not answer: %s", esp_err_to_name(e));
    return e;
}

esp_err_t hal_ch32_set(int exio, bool level)
{
    if (exio < 0 || exio > 7) return ESP_ERR_INVALID_ARG;
    if (!(s_dir & (1u << exio))) {
        uint8_t d = s_dir | (1u << exio);
        esp_err_t e = hal_i2c_write_reg(I2C_ADDR_CH32V003, REG_MODE, &d, 1);
        if (e != ESP_OK) return e;
        s_dir = d;
    }
    if (level) s_out |= (1u << exio); else s_out &= (uint8_t)~(1u << exio);
    return hal_i2c_write_reg(I2C_ADDR_CH32V003, REG_OUT, &s_out, 1);
}

esp_err_t hal_ch32_backlight(int percent)
{
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    uint8_t v = (uint8_t)(percent * 255 / 100);
    return hal_i2c_write_reg(I2C_ADDR_CH32V003, REG_PWM, &v, 1);
}

esp_err_t hal_ch32_read_u8(uint8_t reg, uint8_t *v)
{
    return hal_i2c_read_reg(I2C_ADDR_CH32V003, reg, v, 1);
}

esp_err_t hal_ch32_battery_raw(uint32_t *raw)
{
    uint32_t sum = 0;
    for (int i = 0; i < 8; i++) {
        uint8_t d[2];
        esp_err_t e = hal_i2c_read_reg(I2C_ADDR_CH32V003, REG_ADC, d, 2);
        if (e != ESP_OK) return e;
        uint32_t s = d[0] | ((uint32_t)d[1] << 8);
        if (s > 1023) return ESP_ERR_INVALID_RESPONSE;
        sum += s;
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    *raw = (sum + 4) / 8;
    return ESP_OK;
}
