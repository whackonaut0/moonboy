/* Storage: NVS for save data (always available) and the microSD card for cartridges.
 * The SD card shares the SPI bus with the LCD (CS on GPIO23, no card-detect line) [SCH][WS]; mount parameters are
 * the ones Waveshare's BSP uses (20 MHz, no formatting on failure) [WS]. */
#include <stdio.h>
#include "hal.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "driver/sdmmc_host.h"
#include "esp_log.h"

static const char *TAG = "hal_storage";
static bool s_sd;

esp_err_t hal_storage_init(void)
{
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS needs erasing (new or incompatible layout)");
        nvs_flash_erase();
        e = nvs_flash_init();
    }
    return e;
}

bool hal_sd_mount(void)
{
    if (s_sd) return true;
    /* This board wires the card to the SD peripheral's own pins rather than sharing the display's
       SPI bus, so it is mounted in 1-bit SD mode. That is both faster than SPI and keeps card reads
       off the bus the screen is using, which matters when a map is loaded mid-game. */
    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    host.max_freq_khz = SDMMC_FREQ_DEFAULT;
    host.flags = SDMMC_HOST_FLAG_1BIT;
    host.slot = SDMMC_HOST_SLOT_1;
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.clk = PIN_SD_CLK;
    slot.cmd = PIN_SD_CMD;
    slot.d0  = PIN_SD_D0;
    slot.width = 1;
    slot.flags = SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
    const esp_vfs_fat_sdmmc_mount_config_t mc = { .format_if_mount_failed = false, .max_files = 4, .allocation_unit_size = 16 * 1024 };
    sdmmc_card_t *card = NULL;
    esp_err_t e = esp_vfs_fat_sdmmc_mount("/sdcard", &host, &slot, &mc, &card);
    if (e != ESP_OK) { ESP_LOGW(TAG, "no usable SD card (%s)", esp_err_to_name(e)); return false; }
    s_sd = true;
    ESP_LOGI(TAG, "SD card mounted: %s", card->cid.name);
    return true;
}

static void key_for(uint32_t cart_id, char key[12]) { snprintf(key, 12, "s%08lx", (unsigned long)cart_id); }

int hal_save_read(void *user, uint32_t cart_id, uint8_t *buf, int max)
{
    nvs_handle_t h;
    if (nvs_open("moonboy", NVS_READONLY, &h) != ESP_OK) return -1;
    char key[12]; key_for(cart_id, key);
    size_t len = 0;
    esp_err_t e = nvs_get_blob(h, key, NULL, &len);
    if (e != ESP_OK || len == 0 || (int)len > max) { nvs_close(h); return -1; }
    e = nvs_get_blob(h, key, buf, &len);
    nvs_close(h);
    return e == ESP_OK ? (int)len : -1;
}

int hal_save_write(void *user, uint32_t cart_id, const uint8_t *buf, int len)
{
    nvs_handle_t h;
    if (nvs_open("moonboy", NVS_READWRITE, &h) != ESP_OK) return -1;
    char key[12]; key_for(cart_id, key);
    esp_err_t e = nvs_set_blob(h, key, buf, (size_t)len);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    return e == ESP_OK ? 0 : -1;
}

/* Console settings are six bytes (volume, brightness, LEDs, 3D, system palette, system font) under one key, separate from every
 * cart's save slot. Shorter values written by earlier firmware are still read; the missing settings take their defaults
 * (3D off, palette 0, font 0). */
bool hal_settings_load(int *volume, int *brightness, int *leds, int *stereo, int *theme, int *font)
{
    nvs_handle_t h;
    if (nvs_open("moonboy", NVS_READONLY, &h) != ESP_OK) return false;
    uint8_t b[6] = {0}; size_t len = sizeof b;
    esp_err_t e = nvs_get_blob(h, "settings", b, &len);
    nvs_close(h);
    if (e != ESP_OK || len < 3 || len > 6) return false;
    *volume = b[0] > 100 ? 100 : b[0]; *brightness = b[1] > 100 ? 100 : b[1]; *leds = b[2] ? 1 : 0; *stereo = (len >= 4 && b[3]) ? 1 : 0;
    *theme = (len >= 5 && b[4] < MB_NUM_PALETTES) ? b[4] : 0;
    *font  = (len >= 6 && b[5] < MB_NUM_FONTS) ? b[5] : 0;
    return true;
}

void hal_settings_save(int volume, int brightness, int leds, int stereo, int theme, int font)
{
    nvs_handle_t h;
    if (nvs_open("moonboy", NVS_READWRITE, &h) != ESP_OK) return;
    uint8_t b[6] = { (uint8_t)volume, (uint8_t)brightness, (uint8_t)(leds ? 1 : 0), (uint8_t)(stereo ? 1 : 0), (uint8_t)theme, (uint8_t)font };
    if (nvs_set_blob(h, "settings", b, sizeof b) == ESP_OK) nvs_commit(h);
    nvs_close(h);
}
