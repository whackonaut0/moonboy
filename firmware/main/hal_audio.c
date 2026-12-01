/* Audio: I2S (22050 Hz, 16 bit, mono) -> ES8311 codec -> NS4150B amplifier -> speaker.
 *
 * - I2S set-up matches Waveshare's BSP [WS]: master, Philips mono 16 bit, 6 DMA descriptors of 240 frames, no MCLK pin.
 * - The ES8311 takes its clock from BCLK (MCLK is not connected on the board [SCH]), as Waveshare's BSP also does
 *   (use_mclk = false) [WS]. Espressif's ES8311 driver supports that mode and has a coefficient entry for 22050 Hz
 *   with MCLK = 22050 * 16 * 2 = 705600 Hz. Note: Waveshare's BSP uses the esp_codec_dev driver; this firmware uses
 *   Espressif's standalone es8311 driver, which has not been run on this board.
 * - Amplifier enable is CH32V003 EXIO3 [WS].
 * - OPEN: which of GPIO2 / GPIO20 is the MCU's data output. Waveshare's code drives GPIO2 and reads GPIO20; the schematic
 *   net names say the opposite. CONFIG_MB_I2S_DATA_PINS selects one; the default follows Waveshare's working code. */
#include <string.h>
#include "hal.h"
#include "sdkconfig.h"
#include "driver/i2s_std.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "es8311.h"

static const char *TAG = "hal_audio";
#define FRAMES 240

static i2s_chan_handle_t s_tx;
static es8311_handle_t s_codec;
static hal_audio_source_t s_src;
static bool s_amp;

#if CONFIG_MB_I2S_PINS_WAVESHARE_CODE
#define I2S_DATA_OUT PIN_I2S_GPIO2
#else
#define I2S_DATA_OUT PIN_I2S_GPIO20
#endif

static void audio_task(void *arg)
{
    static int16_t buf[FRAMES];
    for (;;) {
        if (s_src.render) s_src.render(buf, FRAMES, s_src.user); else memset(buf, 0, sizeof buf);
        size_t w = 0;
        i2s_channel_write(s_tx, buf, sizeof buf, &w, portMAX_DELAY);   /* blocks until the DMA has room: paces the task */
    }
}

esp_err_t hal_audio_set_volume(int percent)
{
    if (!s_codec) return ESP_ERR_INVALID_STATE;
    return es8311_voice_volume_set(s_codec, percent, NULL);
}

esp_err_t hal_audio_set_amp(bool on)
{
    s_amp = on;
    return hal_ch32_set(EXIO_PA_CTRL, on);
}

esp_err_t hal_audio_init(const hal_audio_source_t *src)
{
    s_src = *src;
    i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    cc.auto_clear = true;
    cc.dma_desc_num = 6;
    cc.dma_frame_num = FRAMES;
    esp_err_t e = i2s_new_channel(&cc, &s_tx, NULL);
    if (e != ESP_OK) return e;

    i2s_std_config_t sc = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(MB_AUDIO_RATE),
        .slot_cfg = I2S_STD_PHILIP_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED, .bclk = PIN_I2S_BCLK, .ws = PIN_I2S_LRCK,
            .dout = I2S_DATA_OUT, .din = I2S_GPIO_UNUSED,
            .invert_flags = { .mclk_inv = false, .bclk_inv = false, .ws_inv = false },
        },
    };
    if ((e = i2s_channel_init_std_mode(s_tx, &sc)) != ESP_OK) return e;
    /* Clocks must be running before the codec is configured (it derives its internal clock from BCLK). */
    if ((e = i2s_channel_enable(s_tx)) != ESP_OK) return e;

    s_codec = es8311_create(0, I2C_ADDR_ES8311);
    if (!s_codec) return ESP_ERR_NO_MEM;
    const es8311_clock_config_t clk = {
        .mclk_inverted = false, .sclk_inverted = false, .mclk_from_mclk_pin = false,
        .mclk_frequency = 0, .sample_frequency = MB_AUDIO_RATE,
    };
    if ((e = es8311_init(s_codec, &clk, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16)) != ESP_OK) { ESP_LOGE(TAG, "ES8311 init failed"); return e; }
    if ((e = es8311_voice_volume_set(s_codec, CONFIG_MB_AUDIO_VOLUME, NULL)) != ESP_OK) return e;
    if ((e = es8311_microphone_config(s_codec, false)) != ESP_OK) return e;

    if (xTaskCreate(audio_task, "audio", 3072, NULL, 10, NULL) != pdPASS) return ESP_ERR_NO_MEM;
    ESP_LOGI(TAG, "I2S + ES8311 running at %d Hz, data out on GPIO%d, volume %d", MB_AUDIO_RATE, (int)I2S_DATA_OUT, CONFIG_MB_AUDIO_VOLUME);
    return ESP_OK;
}
