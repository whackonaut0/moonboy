/* Buttons.
 * - D-pad, A, B, X, Y, START come from an MCP23017 at I2C 0x20 [PROP]: the expander is the working document's proposal
 *   and is not built yet. Register numbers are from the MCP23017 datasheet (IOCON.BANK = 0 power-up map):
 *   IODIRA 0x00, IODIRB 0x01, GPPUA 0x0C, GPPUB 0x0D, GPIOA 0x12, GPIOB 0x13.
 * - If no expander answers, the firmware still runs: the BOOT button (GPIO9 [WS]) then acts as button A so the
 *   bare board can start a cart. */
#include "hal.h"
#include "mb_fw_pure.h"
#include "esp_log.h"

static const char *TAG = "hal_buttons";
#define MCP_IODIRA 0x00
#define MCP_IODIRB 0x01
#define MCP_GPPUA  0x0C
#define MCP_GPPUB  0x0D
#define MCP_GPIOA  0x12
#define MCP_GPIOB  0x13

static bool s_have_exp;
static mbfw_debounce_t s_deb;

bool hal_buttons_have_expander(void) { return s_have_exp; }
bool hal_boot_pressed(void) { return gpio_get_level(PIN_BOOT) == 0; }

esp_err_t hal_buttons_init(void)
{
    const gpio_config_t g = { .pin_bit_mask = 1ULL << PIN_BOOT, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE };
    esp_err_t e = gpio_config(&g);
    if (e != ESP_OK) return e;
    s_have_exp = false;
    if (hal_i2c_probe(I2C_ADDR_MCP23017) == ESP_OK) {
        const uint8_t ff = 0xFF;
        if (hal_i2c_write_reg(I2C_ADDR_MCP23017, MCP_IODIRA, &ff, 1) == ESP_OK &&
            hal_i2c_write_reg(I2C_ADDR_MCP23017, MCP_IODIRB, &ff, 1) == ESP_OK &&
            hal_i2c_write_reg(I2C_ADDR_MCP23017, MCP_GPPUA, &ff, 1) == ESP_OK &&
            hal_i2c_write_reg(I2C_ADDR_MCP23017, MCP_GPPUB, &ff, 1) == ESP_OK) {
            s_have_exp = true;
        }
    }
    if (s_have_exp) ESP_LOGI(TAG, "MCP23017 button expander found at 0x20");
    else ESP_LOGI(TAG, "no button expander at 0x20: BOOT button acts as A");
    return ESP_OK;
}

uint32_t hal_buttons_read(void)
{
    uint32_t raw = 0;
    if (s_have_exp) {
        uint8_t a = 0xFF, b = 0xFF;
        if (hal_i2c_read_reg(I2C_ADDR_MCP23017, MCP_GPIOA, &a, 1) != ESP_OK) a = 0xFF;   /* failed read = nothing pressed */
        if (hal_i2c_read_reg(I2C_ADDR_MCP23017, MCP_GPIOB, &b, 1) != ESP_OK) b = 0xFF;
        raw = mbfw_buttons_from_mcp(a, b);
    } else if (hal_boot_pressed()) {
        raw = 1u << MB_A;
    }
    return mbfw_debounce(&s_deb, raw);
}
