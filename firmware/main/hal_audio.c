/* Audio: I2S (22050 Hz, 16 bit, mono) -> PCM5101 DAC -> speaker.
 *
 * The C6 board had an ES8311 codec on I2C with an amplifier enable line, which brought two open
 * questions with it: which of two pins actually carried the data, and whether the codec came up in
 * the right clock mode. This board has a PCM5101, which is a plain I2S DAC with no register
 * interface at all - you clock data at it and it plays. There is nothing to configure, nothing to
 * get wrong and nothing to go and find out at bring-up.
 *
 * What that costs: no hardware volume control and no amplifier mute, so both are done in software
 * in audio_task. At 16-bit output, scaling in software loses a little at low volumes; it is not
 * audible against a 2 W speaker in a plastic shell.
 *
 * I2S set-up is master, Philips mono 16 bit, 6 DMA descriptors of 240 frames, no MCLK pin. */
#include <string.h>
#include "hal.h"
#include "sdkconfig.h"
#include "driver/i2s_std.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "hal_audio";
#define FRAMES 240

static i2s_chan_handle_t s_tx;
static hal_audio_source_t s_src;
static bool s_amp;
static int s_volume = 100;

/* This board drives a PCM5101 straight off I2S. There is no codec on the I2C bus to configure and
   no amplifier enable line: the part has neither. That removes the C6 board's two open questions -
   which of two pins actually carried audio, and whether the codec came up in the right mode - and
   it moves volume into software, since there is no codec gain to set. */
#define I2S_DATA_OUT PIN_I2S_DOUT

static void audio_task(void *arg)
{
    static int16_t buf[FRAMES];
    for (;;) {
        if (s_src.render && s_amp) s_src.render(buf, FRAMES, s_src.user); else memset(buf, 0, sizeof buf);
        /* volume in software: there is no codec gain to turn down */
        if (s_volume < 100)
            for (int i = 0; i < FRAMES; i++) buf[i] = (int16_t)((int32_t)buf[i] * s_volume / 100);
        size_t w = 0;
        i2s_channel_write(s_tx, buf, sizeof buf, &w, portMAX_DELAY);   /* blocks until the DMA has room: paces the task */
    }
}

esp_err_t hal_audio_set_volume(int percent)
{
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    s_volume = percent;
    return ESP_OK;
}

/* No amplifier enable pin on this board. Muting is what "amplifier off" has to mean here. */
esp_err_t hal_audio_set_amp(bool on)
{
    s_amp = on;
    return ESP_OK;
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
    if ((e = i2s_channel_enable(s_tx)) != ESP_OK) return e;

    s_volume = CONFIG_MB_AUDIO_VOLUME;
    s_amp = true;

    /* Audio runs on the second core. The C6 had one core to share between the game and the mixer;
       this board has two, so a long frame cannot starve the sound. */
    if (xTaskCreatePinnedToCore(audio_task, "audio", 3072, NULL, 10, NULL, 1) != pdPASS) return ESP_ERR_NO_MEM;
    ESP_LOGI(TAG, "I2S -> PCM5101 at %d Hz, data out on GPIO%d, volume %d",
             MB_AUDIO_RATE, (int)I2S_DATA_OUT, s_volume);
    return ESP_OK;
}
