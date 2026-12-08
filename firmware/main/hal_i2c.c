#include <string.h>
#include "hal.h"
#include "driver/i2c_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "sdkconfig.h"

static const char *TAG = "hal_i2c";
#define MAX_DEVS 8

/* Two buses, because this board has two. The touch panel sits alone on GPIO1/3 and everything else
 * - the clock, the motion sensor and our button expander - shares GPIO10/11. Keeping them apart is
 * the board's design, not ours: a touch controller that locks up cannot then take the buttons with
 * it. Bus 0 is the shared one and is what the plain hal_i2c_* calls use. */
typedef struct {
    i2c_master_bus_handle_t h;
    struct { uint8_t addr; i2c_master_dev_handle_t h; } dev[MAX_DEVS];
    int ndev;
} bus_t;

static bus_t s_main, s_tp;
static SemaphoreHandle_t s_lock;
#define s_bus (s_main.h)

static esp_err_t bus_start(bus_t *b, i2c_port_num_t port, int sda, int scl)
{
    if (b->h) return ESP_OK;
    const i2c_master_bus_config_t cfg = {
        .i2c_port = port, .sda_io_num = sda, .scl_io_num = scl,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    return i2c_new_master_bus(&cfg, &b->h);
}

esp_err_t hal_i2c_init(void)
{
    if (s_main.h) return ESP_OK;
    s_lock = xSemaphoreCreateMutex();
    if (!s_lock) return ESP_ERR_NO_MEM;
    esp_err_t e = bus_start(&s_main, I2C_NUM_0, PIN_I2C_SDA, PIN_I2C_SCL);
    if (e != ESP_OK) return e;
    e = bus_start(&s_tp, I2C_NUM_1, PIN_TP_SDA, PIN_TP_SCL);
    if (e != ESP_OK) ESP_LOGW(TAG, "touch bus would not start (%s); touch will be off", esp_err_to_name(e));
    return ESP_OK;                                  /* the console runs on its buttons without touch */
}

static i2c_master_dev_handle_t dev_on(bus_t *b, uint8_t addr)
{
    i2c_master_dev_handle_t h = NULL;
    if (!b->h) return NULL;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    for (int i = 0; i < b->ndev; i++) if (b->dev[i].addr == addr) { h = b->dev[i].h; break; }
    if (!h && b->ndev < MAX_DEVS) {
        const i2c_device_config_t dc = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = addr, .scl_speed_hz = CONFIG_MB_I2C_FREQ_HZ,
        };
        if (i2c_master_bus_add_device(b->h, &dc, &h) == ESP_OK) { b->dev[b->ndev].addr = addr; b->dev[b->ndev].h = h; b->ndev++; }
        else { ESP_LOGE(TAG, "cannot add device 0x%02x", addr); h = NULL; }
    }
    xSemaphoreGive(s_lock);
    return h;
}

static i2c_master_dev_handle_t get_dev(uint8_t addr) { return dev_on(&s_main, addr); }

/* ---- the touch panel's own bus ---------------------------------------------------------------- */
esp_err_t hal_i2c_tp_probe(uint8_t addr)
{
    if (!s_tp.h) return ESP_ERR_INVALID_STATE;
    return i2c_master_probe(s_tp.h, addr, 50);
}

esp_err_t hal_i2c_tp_read_reg16(uint8_t addr, uint16_t reg, uint8_t *data, size_t n)
{
    i2c_master_dev_handle_t h = dev_on(&s_tp, addr);
    if (!h) return ESP_ERR_NOT_FOUND;
    const uint8_t r[2] = { (uint8_t)(reg >> 8), (uint8_t)reg };
    return i2c_master_transmit_receive(h, r, 2, data, n, 100);
}

/* The CST3530 on a V2 board uses four-byte register addresses, not two. */
esp_err_t hal_i2c_tp_read_reg32(uint8_t addr, uint32_t reg, uint8_t *data, size_t n)
{
    i2c_master_dev_handle_t h = dev_on(&s_tp, addr);
    if (!h) return ESP_ERR_NOT_FOUND;
    const uint8_t r[4] = { (uint8_t)(reg >> 24), (uint8_t)(reg >> 16), (uint8_t)(reg >> 8), (uint8_t)reg };
    return i2c_master_transmit_receive(h, r, 4, data, n, 100);
}

esp_err_t hal_i2c_tp_write_reg32(uint8_t addr, uint32_t reg, const uint8_t *data, size_t n)
{
    if (n > 27) return ESP_ERR_INVALID_ARG;
    i2c_master_dev_handle_t h = dev_on(&s_tp, addr);
    if (!h) return ESP_ERR_NOT_FOUND;
    uint8_t buf[32];
    buf[0] = (uint8_t)(reg >> 24); buf[1] = (uint8_t)(reg >> 16);
    buf[2] = (uint8_t)(reg >> 8);  buf[3] = (uint8_t)reg;
    if (n) memcpy(buf + 4, data, n);
    return i2c_master_transmit(h, buf, n + 4, 100);
}

esp_err_t hal_i2c_tp_write_reg16(uint8_t addr, uint16_t reg, const uint8_t *data, size_t n)
{
    if (n > 29) return ESP_ERR_INVALID_ARG;
    i2c_master_dev_handle_t h = dev_on(&s_tp, addr);
    if (!h) return ESP_ERR_NOT_FOUND;
    uint8_t buf[32];
    buf[0] = (uint8_t)(reg >> 8); buf[1] = (uint8_t)reg;
    if (n) memcpy(buf + 2, data, n);
    return i2c_master_transmit(h, buf, n + 2, 100);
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

/* Chips with a 4-byte register address, most significant byte first. */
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
