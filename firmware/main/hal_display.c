/* ST7789 240x320 panel on the shared SPI bus, used in landscape (320 x 240). A 320 x 240 cart is drawn
 * pixel for pixel; a 160 x 120 cart is doubled into the same panel.
 *
 * Set-up follows Waveshare's IDF BSP [WS]: 80 MHz SPI clock, mode 0, RGB element order, esp_lcd ST7789 driver,
 * colour inversion on, LCD reset on a real pin (PIN_LCD_RST) with 200 ms low / 200 ms high - the C6 board did this
 * through a CH32V003 helper chip, this one does not have one - backlight off until the
 * first frame has been sent. The landscape orientation is NOT taken from Waveshare (their examples are portrait):
 * it is chosen with CONFIG_MB_LCD_ORIENTATION and has to be confirmed on the real board with the diagnostics cart. */
#include <string.h>
#include "hal.h"
#include "mb_fw_pure.h"
#include "sdkconfig.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_st7789.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "hal_display";

#define LCD_HOST        SPI2_HOST
#define LCD_CLOCK_HZ    (80 * 1000 * 1000)     /* [WS] BSP_LCD_PIXEL_CLOCK_HZ */
#define STRIP_ROWS      20                      /* panel rows per DMA transfer */
#define STRIP_PIXELS    (MBFW_PANEL_W * STRIP_ROWS)

static bool s_spi_ready;
static esp_lcd_panel_io_handle_t s_io;
static esp_lcd_panel_handle_t s_panel;
static uint16_t *s_buf[2];
static SemaphoreHandle_t s_free;       /* counts free DMA buffers (2) */
static int s_src_w = MB_SCREEN_W;
static uint16_t s_pal[MB_NUM_COLORS];            /* flat picture: colour id -> RGB565 */
static uint16_t s_lut_l[MB_NUM_COLORS], s_lut_r[MB_NUM_COLORS];   /* 3D picture: red bits from the left image, green+blue from the right */
static uint8_t  s_lib[MB_NUM_COLORS][3];         /* the library itself, kept so the live palette can be re-patched */
static int s_cur;

esp_err_t hal_spi_init(void)
{
    if (s_spi_ready) return ESP_OK;
    /* Chip select high before the bus starts. On this board the SD card is on its own SD-mode pins
       rather than sharing this bus, so the panel is the only thing on it. */
    const gpio_config_t cs = {
        .pin_bit_mask = (1ULL << PIN_LCD_CS), .mode = GPIO_MODE_OUTPUT,
    };
    esp_err_t e = gpio_config(&cs);
    if (e != ESP_OK) return e;
    gpio_set_level(PIN_LCD_CS, 1);
    const spi_bus_config_t bus = {
        .mosi_io_num = PIN_SPI_MOSI, .miso_io_num = -1, .sclk_io_num = PIN_SPI_SCLK,
        .quadwp_io_num = -1, .quadhd_io_num = -1,
        .max_transfer_sz = STRIP_PIXELS * 2,
    };
    e = spi_bus_initialize(LCD_HOST, &bus, SPI_DMA_CH_AUTO);
    s_spi_ready = (e == ESP_OK);
    return e;
}

static bool on_color_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *ev, void *user)
{
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(s_free, &woken);
    return woken == pdTRUE;
}

esp_err_t hal_display_init(void)
{
    esp_err_t e;
    hal_backlight(0);                                   /* dark until the first frame is on the glass */
    if ((e = hal_spi_init()) != ESP_OK) return e;

    /* LCD reset: a real pin on this board (active low), not a bit in a helper chip. */
    gpio_set_level(PIN_LCD_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(200));
    gpio_set_level(PIN_LCD_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(200));

    {   /* the colour tables come from the console's fixed palette library */
        mb_library_rgb(s_lib);
        mbfw_pal565(s_lib, s_pal, CONFIG_MB_LCD_SWAP_BYTES);
        mbfw_anaglyph_luts(s_lib, s_lut_l, s_lut_r, CONFIG_MB_LCD_SWAP_BYTES);
    }
    for (int i = 0; i < 2; i++) {
        s_buf[i] = heap_caps_malloc(STRIP_PIXELS * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
        if (!s_buf[i]) return ESP_ERR_NO_MEM;
    }
    s_free = xSemaphoreCreateCounting(2, 2);
    if (!s_free) return ESP_ERR_NO_MEM;

    const esp_lcd_panel_io_spi_config_t io_cfg = {
        .dc_gpio_num = PIN_LCD_DC, .cs_gpio_num = PIN_LCD_CS, .pclk_hz = LCD_CLOCK_HZ,
        .lcd_cmd_bits = 8, .lcd_param_bits = 8, .spi_mode = 0, .trans_queue_depth = 3,
        .on_color_trans_done = on_color_done, .user_ctx = NULL,
    };
    if ((e = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_HOST, &io_cfg, &s_io)) != ESP_OK) return e;

    const esp_lcd_panel_dev_config_t pc = {
        .reset_gpio_num = -1, .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB, .bits_per_pixel = 16,
    };
    if ((e = esp_lcd_new_panel_st7789(s_io, &pc, &s_panel)) != ESP_OK) return e;
    if ((e = esp_lcd_panel_init(s_panel)) != ESP_OK) return e;

    /* Landscape. Two rotations exist for a portrait panel (swap + one mirror); which one is "up" depends on how the
     * board sits in the shell, so it is a build option. */
#if CONFIG_MB_LCD_ORIENTATION_A
    e = esp_lcd_panel_swap_xy(s_panel, true);  if (e == ESP_OK) e = esp_lcd_panel_mirror(s_panel, true, false);
#else
    e = esp_lcd_panel_swap_xy(s_panel, true);  if (e == ESP_OK) e = esp_lcd_panel_mirror(s_panel, false, true);
#endif
    if (e != ESP_OK) return e;
    if ((e = esp_lcd_panel_invert_color(s_panel, true)) != ESP_OK) return e;   /* [WS] */
    if ((e = esp_lcd_panel_disp_on_off(s_panel, true)) != ESP_OK) return e;
    ESP_LOGI(TAG, "ST7789 ready, landscape %dx%d, orientation %s", MBFW_PANEL_W, MBFW_PANEL_H,
             CONFIG_MB_LCD_ORIENTATION_A ? "A" : "B");
    return ESP_OK;
}

uint16_t hal_display_color(uint8_t r, uint8_t g, uint8_t b)
{
    uint16_t v = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
#if CONFIG_MB_LCD_SWAP_BYTES
    v = (uint16_t)((v >> 8) | (v << 8));
#endif
    return v;
}

/* The live palette: five shades the system cart drives itself, so the splash logo can fade through hues
 * the way an LED does. Changing the lookup table costs nothing per pixel -- the picture is never redrawn. */
void hal_display_set_live(const uint8_t rgb[MB_PAL_COLORS][3])
{
    for (int i = 0; i < MB_PAL_COLORS; i++)
        for (int k = 0; k < 3; k++) s_lib[MB_LIVE_PALETTE * MB_PAL_COLORS + i][k] = rgb[i][k];
    mbfw_pal565(s_lib, s_pal, CONFIG_MB_LCD_SWAP_BYTES);
    mbfw_anaglyph_luts(s_lib, s_lut_l, s_lut_r, CONFIG_MB_LCD_SWAP_BYTES);
}

void hal_display_present(const uint8_t *left, const uint8_t *right)
{
    if (!s_panel) return;
    for (int strip = 0; strip < MBFW_PANEL_H / STRIP_ROWS; strip++) {
        xSemaphoreTake(s_free, portMAX_DELAY);
        uint16_t *b = s_buf[s_cur];
        /* s_src_w is the width of the cart on screen: the panel's own, or half it for a 160 x 120 cart. */
        int zoom = (s_src_w >= MBFW_PANEL_W) ? 1 : 2;
        int rows = STRIP_ROWS / zoom;
        if (right) mbfw_expand_rows_anaglyph(left, right, s_src_w, strip * rows, rows, s_lut_l, s_lut_r, b);
        else mbfw_expand_rows(left, s_src_w, strip * rows, rows, s_pal, b);
        esp_lcd_panel_draw_bitmap(s_panel, 0, strip * STRIP_ROWS, MBFW_PANEL_W, (strip + 1) * STRIP_ROWS, b);
        s_cur ^= 1;
    }
}

void hal_display_wait_idle(void)
{
    if (!s_free) return;
    xSemaphoreTake(s_free, portMAX_DELAY);
    xSemaphoreTake(s_free, portMAX_DELAY);
    xSemaphoreGive(s_free);
    xSemaphoreGive(s_free);
}

void hal_display_fill(uint16_t c)
{
    if (!s_panel) return;
    for (int strip = 0; strip < MBFW_PANEL_H / STRIP_ROWS; strip++) {
        xSemaphoreTake(s_free, portMAX_DELAY);
        uint16_t *b = s_buf[s_cur];
        for (int i = 0; i < STRIP_PIXELS; i++) b[i] = c;
        esp_lcd_panel_draw_bitmap(s_panel, 0, strip * STRIP_ROWS, MBFW_PANEL_W, (strip + 1) * STRIP_ROWS, b);
        s_cur ^= 1;
    }
}

void hal_display_set_source_width(int w) { s_src_w = w > 0 ? w : MB_SCREEN_W; }
