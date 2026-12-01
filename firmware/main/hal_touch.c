/* Touch screen: CST3530 at I2C 0x58 [WS].
 *
 * Everything about the controller (address, register numbers, report layout, reset through CH32V003 EXIO0, native panel
 * size 240 x 320) is taken from Waveshare's own example code [WS]. Not yet run on hardware: how the touch frame lines up
 * with the display rotation is UNVERIFIED, so the two mirror flags below are Kconfig switches. The DIAGNOSTICS cart draws
 * a dot under your finger; if the dot is not under it, flip MB_TOUCH_MIRROR_X / MB_TOUCH_MIRROR_Y.
 *
 * The controller is polled once per frame (about 0.5 ms of I2C time) instead of being driven from its interrupt line, so
 * a missed interrupt can never leave a finger "stuck down". */
#include "hal.h"
#include "mb_fw_pure.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static const char *TAG = "hal_touch";

#define CST_REG_DATA     0xD0070000u   /* [WS] */
#define CST_REG_END_READ 0xD00002ABu   /* [WS] written (no data) after every read */

static bool s_present;
static int  s_last_x, s_last_y;

esp_err_t hal_touch_init(void)
{
    s_present = false;
    hal_ch32_set(EXIO_TOUCH_RST, false);               /* [WS] reset pulse, 10 ms low then 10 ms high */
    vTaskDelay(pdMS_TO_TICKS(10));
    hal_ch32_set(EXIO_TOUCH_RST, true);
    vTaskDelay(pdMS_TO_TICKS(10));
    if (hal_i2c_probe(I2C_ADDR_CST3530) != ESP_OK) {
        ESP_LOGW(TAG, "no touch controller at 0x58: touch input is off");
        return ESP_ERR_NOT_FOUND;
    }
    s_present = true;
    ESP_LOGI(TAG, "CST3530 touch controller found (mirror X %d, mirror Y %d)", CONFIG_MB_TOUCH_MIRROR_X, CONFIG_MB_TOUCH_MIRROR_Y);
    return ESP_OK;
}

bool hal_touch_present(void) { return s_present; }

bool hal_touch_read(int *gx, int *gy)
{
    if (!s_present) return false;
    uint8_t buf[9] = {0};
    esp_err_t e = hal_i2c_read_reg32(I2C_ADDR_CST3530, CST_REG_DATA, buf, sizeof buf);
    hal_i2c_write_reg32(I2C_ADDR_CST3530, CST_REG_END_READ, NULL, 0);     /* [WS] tell the controller the report was read */
    if (e != ESP_OK) return false;                                         /* a failed read counts as "finger up" */
    int rx, ry;
    if (mbfw_cst3530_parse(buf, &rx, &ry) == 0) return false;
    mbfw_touch_to_game(rx, ry, CONFIG_MB_TOUCH_MIRROR_X, CONFIG_MB_TOUCH_MIRROR_Y, &s_last_x, &s_last_y);
    *gx = s_last_x; *gy = s_last_y;
    return true;
}
