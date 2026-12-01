#include <string.h>
#include "hal.h"
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "sdkconfig.h"

static const char *TAG = "hal_i2c";
#define MAX_DEVS 8
static i2c_master_bus_handle_t s_bus;
static struct { uint8_t addr; i2c_master_dev_handle_t h; } s_dev[MAX_DEVS];
static int s_ndev;
static SemaphoreHandle_t s_lock;

esp_err_t hal_i2c_init(void)
{
    if (s_bus) return ESP_OK;
    s_lock = xSemaphoreCreateMutex();
    if (!s_lock) return ESP_ERR_NO_MEM;
    /* Same bus settings as Waveshare's BSP [WS]: I2C_NUM_0, GPIO6/7, glitch filter 7, internal pull-ups on (the
     * board also has 2 kOhm external pull-ups [SCH]). */
    const i2c_master_bus_config_t cfg = {
        .i2c_port = I2C_NUM_0, .sda_io_num = PIN_I2C_SDA, .scl_io_num = PIN_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    return i2c_new_master_bus(&cfg, &s_bus);
}

static i2c_master_dev_handle_t get_dev(uint8_t addr)
{
    i2c_master_dev_handle_t h = NULL;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    for (int i = 0; i < s_ndev; i++) if (s_dev[i].addr == addr) { h = s_dev[i].h; break; }
    if (!h && s_ndev < MAX_DEVS) {
        const i2c_device_config_t dc = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = addr, .scl_speed_hz = CONFIG_MB_I2C_FREQ_HZ,
        };
        if (i2c_master_bus_add_device(s_bus, &dc, &h) == ESP_OK) { s_dev[s_ndev].addr = addr; s_dev[s_ndev].h = h; s_ndev++; }
        else { ESP_LOGE(TAG, "cannot add device 0x%02x", addr); h = NULL; }
    }
    xSemaphoreGive(s_lock);
    return h;
}

esp_err_t hal_i2c_probe(uint8_t addr)
{
    if (!s_bus) return ESP_ERR_INVALID_STATE;
    return i2c_master_probe(s_bus, addr, 50);
}

esp_err_t hal_i2c_write_reg(uint8_t addr, uint8_t reg, const uint8_t *data, size_t n)
{
    if (!s_bus || n > 31) return ESP_ERR_INVALID_ARG;
    i2c_master_dev_handle_t h = get_dev(addr);
    if (!h) return ESP_ERR_NOT_FOUND;
    uint8_t buf[32];
    buf[0] = reg;
    if (n) memcpy(buf + 1, data, n);
    return i2c_master_transmit(h, buf, n + 1, 100);
}

esp_err_t hal_i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t *data, size_t n)
{
    if (!s_bus) return ESP_ERR_INVALID_STATE;
    i2c_master_dev_handle_t h = get_dev(addr);
    if (!h) return ESP_ERR_NOT_FOUND;
    return i2c_master_transmit_receive(h, &reg, 1, data, n, 100);
}

/* Chips with a 4-byte register address, most significant byte first (the CST3530 touch controller). */
esp_err_t hal_i2c_read_reg32(uint8_t addr, uint32_t reg, uint8_t *data, size_t n)
{
    if (!s_bus) return ESP_ERR_INVALID_STATE;
    i2c_master_dev_handle_t h = get_dev(addr);
    if (!h) return ESP_ERR_NOT_FOUND;
    const uint8_t r[4] = { (uint8_t)(reg >> 24), (uint8_t)(reg >> 16), (uint8_t)(reg >> 8), (uint8_t)reg };
    return i2c_master_transmit_receive(h, r, 4, data, n, 100);
}

esp_err_t hal_i2c_write_reg32(uint8_t addr, uint32_t reg, const uint8_t *data, size_t n)
{
    if (!s_bus || n > 27) return ESP_ERR_INVALID_ARG;
    i2c_master_dev_handle_t h = get_dev(addr);
    if (!h) return ESP_ERR_NOT_FOUND;
    uint8_t buf[32];
    buf[0] = (uint8_t)(reg >> 24); buf[1] = (uint8_t)(reg >> 16); buf[2] = (uint8_t)(reg >> 8); buf[3] = (uint8_t)reg;
    if (n) memcpy(buf + 4, data, n);
    return i2c_master_transmit(h, buf, n + 4, 100);
}
