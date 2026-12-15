/* Touch screen, on the panel's own I2C bus. Two controllers are supported because this board has
 * two revisions and the shop sells whichever is in the bin:
 *
 *   V1  CST328   0x1A  two-byte register addresses   report at 0xD000,     7 bytes
 *   V2  CST3530  0x58  four-byte register addresses  report at 0xD0070000, 9 bytes
 *
 * Waveshare discontinued V1 and has shipped V2 since 5 June 2026, so a board ordered now is almost
 * certainly V2 - the same controller the ESP32-C6 board had, which is why its reader was kept. The
 * revision is printed on a label on the back, but the firmware does not need to be told: it probes
 * 0x1A and then 0x58 and uses whichever answers. The wrong address simply does not reply, so this
 * cannot pick wrong, and a board of either revision works with one firmware image.
 *
 * Both register maps are the Hynitron CST3xx family's. The CST328 layout is as used by Waveshare's
 * esp_lcd_touch_cst328 component, ESPHome's cst328 and mainline Linux's hynitron_cstxxx; the
 * CST3530 layout is from Waveshare's own example code for the C6 board. Neither has been run on
 * hardware. How the touch frame lines up with the display rotation is UNVERIFIED, so the two mirror
 * flags are Kconfig switches: the DIAGNOSTICS cart draws a dot under your finger, and if the dot is
 * not under it, flip MB_TOUCH_MIRROR_X / MB_TOUCH_MIRROR_Y.
 *
 * The controller is polled once per frame rather than driven from its interrupt line, so a missed
 * interrupt can never leave a finger "stuck down".
 *
 * Touch is optional. Nine buttons run the console; if neither controller answers, the firmware says
 * so once and carries on. */
#include "hal.h"
#include "mb_fw_pure.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static const char *TAG = "hal_touch";

#define CST328_REPORT    0xD000u      /* finger, x, y, low nibbles, pressure, count, 0xAB */
#define CST328_NORMAL    0xD109u      /* put the controller in normal reporting mode */
#define CST3530_REPORT   0xD0070000u
#define CST3530_END_READ 0xD00002ABu  /* written with no data after every read */

typedef enum { TP_NONE, TP_CST328, TP_CST3530 } tp_t;
static tp_t s_tp;
static int  s_last_x, s_last_y;

esp_err_t hal_touch_init(void)
{
    s_tp = TP_NONE;
    hal_panel_reset(PIN_TP_RST);
    if (hal_i2c_tp_probe(I2C_ADDR_CST328) == ESP_OK) {
        s_tp = TP_CST328;
        hal_i2c_tp_write_reg16(I2C_ADDR_CST328, CST328_NORMAL, NULL, 0);
        ESP_LOGI(TAG, "CST328 touch at 0x1A: this is a V1 board");
    } else if (hal_i2c_tp_probe(I2C_ADDR_CST3530) == ESP_OK) {
        s_tp = TP_CST3530;
        ESP_LOGI(TAG, "CST3530 touch at 0x58: this is a V2 board");
    } else {
        ESP_LOGW(TAG, "no touch controller at 0x1A or 0x58: touch is off, the buttons still work");
        return ESP_ERR_NOT_FOUND;
    }
    ESP_LOGI(TAG, "mirror X %d, mirror Y %d", CONFIG_MB_TOUCH_MIRROR_X, CONFIG_MB_TOUCH_MIRROR_Y);
    return ESP_OK;
}

bool hal_touch_present(void) { return s_tp != TP_NONE; }

/* Which controller answered, for the boot log and for hwinfo() in a diagnostic cart. "" = neither,
   which is the same thing hal_touch_present() reports as false. */
const char *hal_touch_kind(void)
{
    switch (s_tp) {
    case TP_CST328:  return "CST328";
    case TP_CST3530: return "CST3530";
    default:         return "";
    }
}

bool hal_touch_read(int screen_w, int screen_h, int *gx, int *gy)
{
    uint8_t buf[9] = {0};
    int rx, ry, n = 0;

    if (s_tp == TP_CST328) {
        if (hal_i2c_tp_read_reg16(I2C_ADDR_CST328, CST328_REPORT, buf, 7) != ESP_OK) return false;
        n = mbfw_cst328_parse(buf, &rx, &ry);
        /* The controller wants 0xAB written back to the report register once a report has been
           read. Do it whether or not the report was a real touch, or it sends no more. */
        const uint8_t ack = 0xAB;
        hal_i2c_tp_write_reg16(I2C_ADDR_CST328, CST328_REPORT, &ack, 1);
    } else if (s_tp == TP_CST3530) {
        esp_err_t e = hal_i2c_tp_read_reg32(I2C_ADDR_CST3530, CST3530_REPORT, buf, 9);
        hal_i2c_tp_write_reg32(I2C_ADDR_CST3530, CST3530_END_READ, NULL, 0);
        if (e != ESP_OK) return false;                   /* a failed read counts as "finger up" */
        n = mbfw_cst3530_parse(buf, &rx, &ry);
    } else {
        return false;
    }

    if (n == 0) return false;
    mbfw_touch_to_game(rx, ry, CONFIG_MB_TOUCH_MIRROR_X, CONFIG_MB_TOUCH_MIRROR_Y,
                       screen_w, screen_h, &s_last_x, &s_last_y);
    *gx = s_last_x; *gy = s_last_y;
    return true;
}
