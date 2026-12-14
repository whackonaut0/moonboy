/* 4 x WS2812B-V6 on PIN_LED_DATA (GPIO18 on this board) through the RMT peripheral. [PROP]: the LEDs are not on the Waveshare board; this is the
 * Moonboy proposal from the working document (data on header J4 pin 7, 3V3 supply, firmware brightness cap).
 *
 * Bit timing is chosen inside the WS2812B-V6 datasheet ranges quoted in the working document:
 *   T0H 0.3 us (220..380 ns), T0L 0.9 us (580 ns..1 us), T1H 0.9 us (580 ns..1 us), T1L 0.6 us (580 ns..1 us),
 *   reset 300 us.
 * The RMT encoder structure follows Espressif's ESP-IDF example examples/peripherals/rmt/led_strip (Apache-2.0). */
#include <string.h>
#include "hal.h"
#include "mb_fw_pure.h"
#include "sdkconfig.h"
#include "driver/rmt_tx.h"
#include "driver/rmt_encoder.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "hal_leds";
#define RMT_RES_HZ 10000000u     /* 0.1 us per tick */

typedef struct {
    rmt_encoder_t base;
    rmt_encoder_t *bytes_enc, *copy_enc;
    int state;
    rmt_symbol_word_t reset_code;
} led_encoder_t;

static size_t led_encode(rmt_encoder_t *enc, rmt_channel_handle_t ch, const void *data, size_t size, rmt_encode_state_t *ret)
{
    led_encoder_t *le = __containerof(enc, led_encoder_t, base);
    rmt_encode_state_t sess = RMT_ENCODING_RESET, state = RMT_ENCODING_RESET;
    size_t n = 0;
    switch (le->state) {
    case 0:
        n += le->bytes_enc->encode(le->bytes_enc, ch, data, size, &sess);
        if (sess & RMT_ENCODING_COMPLETE) le->state = 1;
        if (sess & RMT_ENCODING_MEM_FULL) { state |= RMT_ENCODING_MEM_FULL; goto out; }
    /* fall through */
    case 1:
        n += le->copy_enc->encode(le->copy_enc, ch, &le->reset_code, sizeof(le->reset_code), &sess);
        if (sess & RMT_ENCODING_COMPLETE) { le->state = RMT_ENCODING_RESET; state |= RMT_ENCODING_COMPLETE; }
        if (sess & RMT_ENCODING_MEM_FULL) { state |= RMT_ENCODING_MEM_FULL; goto out; }
    }
out:
    *ret = state;
    return n;
}

static esp_err_t led_enc_del(rmt_encoder_t *enc)
{
    led_encoder_t *le = __containerof(enc, led_encoder_t, base);
    rmt_del_encoder(le->bytes_enc);
    rmt_del_encoder(le->copy_enc);
    free(le);
    return ESP_OK;
}

static esp_err_t led_enc_reset(rmt_encoder_t *enc)
{
    led_encoder_t *le = __containerof(enc, led_encoder_t, base);
    rmt_encoder_reset(le->bytes_enc);
    rmt_encoder_reset(le->copy_enc);
    le->state = RMT_ENCODING_RESET;
    return ESP_OK;
}

static esp_err_t new_led_encoder(rmt_encoder_handle_t *out)
{
    led_encoder_t *le = rmt_alloc_encoder_mem(sizeof(*le));
    if (!le) return ESP_ERR_NO_MEM;
    le->base.encode = led_encode; le->base.del = led_enc_del; le->base.reset = led_enc_reset;
    const rmt_bytes_encoder_config_t bc = {
        .bit0 = { .level0 = 1, .duration0 = 3, .level1 = 0, .duration1 = 9 },   /* 0.3 us high, 0.9 us low */
        .bit1 = { .level0 = 1, .duration0 = 9, .level1 = 0, .duration1 = 6 },   /* 0.9 us high, 0.6 us low */
        .flags.msb_first = 1,                                                    /* G7..G0 R7..R0 B7..B0 */
    };
    esp_err_t e = rmt_new_bytes_encoder(&bc, &le->bytes_enc);
    if (e != ESP_OK) { free(le); return e; }
    const rmt_copy_encoder_config_t cc = {};
    e = rmt_new_copy_encoder(&cc, &le->copy_enc);
    if (e != ESP_OK) { rmt_del_encoder(le->bytes_enc); free(le); return e; }
    le->reset_code = (rmt_symbol_word_t){ .level0 = 0, .duration0 = 1500, .level1 = 0, .duration1 = 1500 };  /* 300 us */
    *out = &le->base;
    return ESP_OK;
}

static rmt_channel_handle_t s_ch;
static rmt_encoder_handle_t s_enc;
static uint8_t s_grb[MB_NUM_LEDS * 3];
static uint8_t s_last[MB_NUM_LEDS * 3];
static bool s_have_last;
static volatile bool s_enabled = true;

esp_err_t hal_leds_init(void)
{
    const rmt_tx_channel_config_t tc = {
        .clk_src = RMT_CLK_SRC_DEFAULT, .gpio_num = PIN_LED_DATA, .mem_block_symbols = 64,
        .resolution_hz = RMT_RES_HZ, .trans_queue_depth = 2,
    };
    ESP_RETURN_ON_ERROR(rmt_new_tx_channel(&tc, &s_ch), TAG, "rmt channel");
    ESP_RETURN_ON_ERROR(new_led_encoder(&s_enc), TAG, "rmt encoder");
    ESP_RETURN_ON_ERROR(rmt_enable(s_ch), TAG, "rmt enable");
    const uint8_t off[MB_NUM_LEDS][3] = {{0}};
    hal_leds_write(off);
    return ESP_OK;
}

void hal_leds_set_enabled(bool on) { s_enabled = on; }

void hal_leds_write(const uint8_t rgb[MB_NUM_LEDS][3])
{
    if (!s_ch) return;
    static const uint8_t zero[MB_NUM_LEDS][3] = {{0}};
    uint8_t grb[MB_NUM_LEDS * 3];
    mbfw_leds_to_grb(s_enabled ? rgb : zero, CONFIG_MB_LED_BRIGHTNESS_CAP, grb);
    if (s_have_last && memcmp(grb, s_last, sizeof grb) == 0) return;     /* nothing changed */
    rmt_tx_wait_all_done(s_ch, 20);                                      /* previous frame must be finished before s_grb is reused */
    memcpy(s_grb, grb, sizeof grb);
    const rmt_transmit_config_t tx = { .loop_count = 0 };
    if (rmt_transmit(s_ch, s_enc, s_grb, sizeof s_grb, &tx) == ESP_OK) { memcpy(s_last, grb, sizeof grb); s_have_last = true; }
}
