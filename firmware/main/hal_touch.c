/* Touch screen: CST328 at I2C 0x1A, on the panel's own bus [WS].
 *
 * The ESP32-C6 board had a CST3530 at 0x58 with four-byte register addresses, reset through a
 * helper chip, sharing one I2C bus with everything else. This board has a CST328: a different
 * address, two-byte register addresses, a different report layout, a reset pin of its own, and a
 * bus of its own. The reader for the old part is still in mb_fw_pure.c with its tests, because it
 * costs nothing to keep and the family comes back.
 *
 * The register map is the Hynitron CST3xx one used by Waveshare's esp_lcd_touch_cst328 component,
 * ESPHome's cst328 and the mainline Linux hynitron_cstxxx driver. Not yet run on hardware: how the
 * touch frame lines up with the display rotation is UNVERIFIED, so the two mirror flags are Kconfig
 * switches. The DIAGNOSTICS cart draws a dot under your finger; if the dot is not under it, flip
 * MB_TOUCH_MIRROR_X / MB_TOUCH_MIRROR_Y.
 *
 * The controller is polled once per frame rather than driven from its interrupt line, so a missed
 * interrupt can never leave a finger "stuck down".
 *
 * Touch is optional. Nine buttons run the console; if no controller answers, the firmware says so
 * once and carries on. */
#include "hal.h"
#include "mb_fw_pure.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static const char *TAG = "hal_touch";

#define CST_REG_REPORT  0xD000u   /* seven bytes: finger, x, y, low nibbles, pressure, count, 0xAB */
#define CST_REG_NORMAL  0xD109u   /* put the controller in normal reporting mode */

static bool s_present;
static int  s_last_x, s_last_y;

esp_err_t hal_touch_init(void)
{
    s_present = false;
    hal_panel_reset(PIN_TP_RST);
    if (hal_i2c_tp_probe(I2C_ADDR_CST328) != ESP_OK) {
        ESP_LOGW(TAG, "no touch controller at 0x1A: touch input is off, buttons still work");
        return ESP_ERR_NOT_FOUND;
    }
    hal_i2c_tp_write_reg16(I2C_ADDR_CST328, CST_REG_NORMAL, NULL, 0);
    s_present = true;
    ESP_LOGI(TAG, "CST328 touch controller found (mirror X %d, mirror Y %d)",
             CONFIG_MB_TOUCH_MIRROR_X, CONFIG_MB_TOUCH_MIRROR_Y);
    return ESP_OK;
}

bool hal_touch_present(void) { return s_present; }

bool hal_touch_read(int *gx, int *gy)
{
    if (!s_present) return false;
    uint8_t buf[7] = {0};
    esp_err_t e = hal_i2c_tp_read_reg16(I2C_ADDR_CST328, CST_REG_REPORT, buf, sizeof buf);
    if (e != ESP_OK) return false;                       /* a failed read counts as "finger up" */
    int rx, ry;
    int n = mbfw_cst328_parse(buf, &rx, &ry);
    /* The controller wants 0xAB written back to the report register once the report has been read.
       Do it whether or not the report was a real touch, or it stops sending new ones. */
    const uint8_t ack = 0xAB;
    hal_i2c_tp_write_reg16(I2C_ADDR_CST328, CST_REG_REPORT, &ack, 1);
    if (n == 0) return false;
    mbfw_touch_to_game(rx, ry, CONFIG_MB_TOUCH_MIRROR_X, CONFIG_MB_TOUCH_MIRROR_Y, &s_last_x, &s_last_y);
    *gx = s_last_x; *gy = s_last_y;
    return true;
}
