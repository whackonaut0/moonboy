/* Moonboy firmware for the Waveshare ESP32-S3-Touch-LCD-2.8 (SKU 27690).
 *
 * Flow: bring up the hardware, print a hardware report on the serial console (USB), run the Moonboy home screen (a cart
 * of its own, see system/), and run whichever cart the player picks there. All carts, the home screen included, run on the
 * portable Moonboy core (the same core the desktop emulator uses). A plain built-in list is kept as a fallback in case the
 * home screen ever fails to start.
 *
 * STATUS: compiles against ESP-IDF; NOT YET RUN ON HARDWARE (the board has not arrived). See docs/STATUS_AND_OPEN_ITEMS.md. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "hal.h"
#include "carts.h"
#include "launcher.h"
#include "mb_fw_pure.h"
#include "moonboy.h"
#include "sdkconfig.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

static const char *TAG = "moonboy";

/* START held for 3 s closes whatever is running and goes back to the home screen, which starts over from its
 * splash. Ruled 2026-12-01, replacing the X+Y+START chord. START alone is long enough to be deliberate and
 * short enough to find in a panic; no game can take it away. */
#define MENU_CHORD (1u << MB_START)
#define MENU_HOLD_MS 3000

/* ---------------------------------------------------------------------------------------------- shared state */
static SemaphoreHandle_t g_lock;           /* recursive: guards g_mb against the audio task */
static mb_t *g_mb;
static volatile uint32_t g_batt_mv;

/* ---- console settings (changed on the home screen, kept in NVS) ---- */
static volatile int g_set_volume = 100, g_set_brightness = 100, g_set_leds = 1, g_set_3d = 0, g_set_theme = 0, g_set_font = 0;
static volatile bool g_batt_leds_ok = true;           /* false while the battery is too low for the LED strip */
static volatile bool g_backlight_ready = false;       /* the first frame has been shown */
static volatile int64_t g_settings_dirty_us = 0;      /* time of the last change not yet written to NVS; 0 = nothing pending */
static volatile int g_launch_req = -1;                /* sys.launch(): index into g_carts, handled after the frame */
static int g_ncarts;
static bool g_sd_present;
static cart_entry_t g_carts[CARTS_MAX];

static void h_lock(void *u)   { xSemaphoreTakeRecursive(g_lock, portMAX_DELAY); }
static void h_unlock(void *u) { xSemaphoreGiveRecursive(g_lock); }
static uint32_t h_millis(void *u) { return (uint32_t)(esp_timer_get_time() / 1000); }
static void h_log(void *u, const char *msg) { ESP_LOGI("lua", "%s", msg); }
static void h_led(void *u, const uint8_t rgb[MB_NUM_LEDS][3]) { hal_leds_write(rgb); }

static void audio_render(int16_t *out, int n, void *user)
{
    xSemaphoreTakeRecursive(g_lock, portMAX_DELAY);
    if (g_mb) mb_audio_render(g_mb, out, n); else memset(out, 0, (size_t)n * sizeof(int16_t));
    xSemaphoreGiveRecursive(g_lock);
    int vol = g_set_volume;
    if (vol < 100) for (int i = 0; i < n; i++) out[i] = (int16_t)(out[i] * vol / 100);
}

/* The Kconfig backlight value is the brightest setting; the player's brightness setting dims it, never below 30 %. */
static int backlight_percent(void) { return CONFIG_MB_BACKLIGHT_PERCENT * (30 + g_set_brightness * 70 / 100) / 100; }
static void leds_apply(void) { hal_leds_set_enabled(g_set_leds && g_batt_leds_ok); }

/* ---------------------------------------------------------------------------------------------- hardware report */
/* Facts for hwinfo(): the two SRAM budget figures are filled in once by hardware_report() below and
   the rest is read fresh in fw_hwinfo(). */
static mb_hwinfo_t g_hw_boot;
static bool        g_hw_boot_ok;

static void hardware_report(void)
{
    ESP_LOGI(TAG, "---- hardware report ----");
    int found = 0;
    for (int a = 0x08; a < 0x78; a++) {
        if (hal_i2c_probe((uint8_t)a) == ESP_OK) {
            const char *what = "";
            switch (a) {
            case 0x20: what = "  (MCP23017 button expander, ours)"; break;
            case 0x51: what = "  (PCF85063 RTC, expected)"; break;
            case 0x6A: case 0x6B: what = "  (QMI8658 IMU, expected)"; break;
            default: what = "  (not in the address table for this board)"; break;
            }
            ESP_LOGI(TAG, "I2C device at 0x%02x%s", a, what);
            found++;
        }
    }
    ESP_LOGI(TAG, "I2C scan (shared bus): %d device(s)", found);
    /* The touch panel is on a bus of its own on this board, so it is not in the scan above. Report
       which revision answered, since the two revisions carry different controllers. */
    if (hal_i2c_tp_probe(I2C_ADDR_CST328) == ESP_OK)       ESP_LOGI(TAG, "touch bus: CST328 at 0x1A (V1 board)");
    else if (hal_i2c_tp_probe(I2C_ADDR_CST3530) == ESP_OK) ESP_LOGI(TAG, "touch bus: CST3530 at 0x58 (V2 board)");
    else                                                   ESP_LOGW(TAG, "touch bus: nothing answered");

    int mv;
    if (hal_battery_mv(&mv) == ESP_OK) {
        g_batt_mv = (uint32_t)mv;
        ESP_LOGI(TAG, "battery %u mV", (unsigned)g_batt_mv);
    } else {
        ESP_LOGI(TAG, "no battery reading on this board (see hal_panel.c)");
    }
    ESP_LOGI(TAG, "free heap %u bytes, largest block %u bytes", (unsigned)esp_get_free_heap_size(),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    ESP_LOGI(TAG, "PSRAM %u bytes free of %u, internal %u free",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
             (unsigned)heap_caps_get_total_size(MALLOC_CAP_SPIRAM),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));

    /* What internal SRAM a game would actually have, in both modes, before one runs.
     *
     * On paper the tile sheet, the framebuffers, the sprite flags and the display's DMA strips come
     * to about 435 KB of 512 KB in 3D - leaving roughly 60 KB for task stacks and ESP-IDF, which is
     * an estimate nobody has measured. This turns that estimate into a number on the first board
     * that boots. The second line is the one that matters: if it goes negative or near zero, 3D
     * does not fit and the tile sheet moves to PSRAM (CONSTITUTION.md ruling 2d).
     *
     * The framebuffer figures are computed rather than allocated, because allocating them here to
     * find out would be the very thing that fails. */
    {
        size_t have  = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
        size_t sheet = (size_t)MB_SHEET_W * MB_SHEET_H + MB_NUM_SPRITES;
        size_t fb    = (size_t)MB_SCREEN_W * MB_SCREEN_H;
        ESP_LOGI(TAG, "internal SRAM budget: %u free now; a game needs %u flat, %u in 3D",
                 (unsigned)have, (unsigned)(sheet + fb), (unsigned)(sheet + fb * 2));
        long flat = (long)have - (long)(sheet + fb);
        long d3   = (long)have - (long)(sheet + fb * 2);
        ESP_LOGI(TAG, "internal SRAM left after the sheet and screen: %ld flat, %ld in 3D", flat, d3);
        if (d3 < 16 * 1024)
            ESP_LOGW(TAG, "3D leaves %ld bytes of internal SRAM: this is the case ruling 2d is for - "
                          "the tile sheet should move to PSRAM", d3);
        /* Keep the same two numbers for hwinfo() so a diagnostic cart shows exactly what the line
           above printed. Recomputing them later would subtract the running cart's own sheet and
           framebuffer a second time and quietly report a smaller machine than this is. */
        g_hw_boot.sram_flat = (int32_t)flat;
        g_hw_boot.sram_3d   = (int32_t)d3;
        g_hw_boot_ok        = true;
    }
    ESP_LOGI(TAG, "-------------------------");
}

/* ------------------------------------------------------------------------------- hardware facts for a cart */
/* hwinfo() in a cart reports what the board is and what it has left. The two SRAM budget figures are
 * taken once, at boot, by hardware_report() above - see the comment there for why they are not
 * recomputed. Everything else is read fresh, because free memory moves. */
static int fw_hwinfo(void *user, mb_hwinfo_t *out)
{
    (void)user;
    *out = g_hw_boot;                                     /* carries sram_flat / sram_3d from boot */
    out->sram_free   = (uint32_t)heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    out->psram_total = (uint32_t)heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
    out->psram_free  = (uint32_t)heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    snprintf(out->touch, sizeof out->touch, "%s", hal_touch_kind());
    snprintf(out->board, sizeof out->board, "%s", CONFIG_IDF_TARGET);
    return g_hw_boot_ok ? 1 : 0;      /* 0 before hardware_report() has run: say nothing rather than zeros */
}

/* ---------------------------------------------------------------------------------------------- battery task */
static void battery_task(void *arg)
{
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(5000));
        int raw_mv;
        if (hal_battery_mv(&raw_mv) != ESP_OK) continue;   /* no divider on this board yet */
        uint32_t mv = (uint32_t)raw_mv;
        g_batt_mv = mv;
        /* [PROP] LED cut-off with 100 mV hysteresis, so the strip never flickers around the threshold. */
        if (g_batt_leds_ok && mv < (uint32_t)CONFIG_MB_LED_MIN_BATT_MV) { g_batt_leds_ok = false; leds_apply(); ESP_LOGW(TAG, "battery %u mV: LEDs off", (unsigned)mv); }
        else if (!g_batt_leds_ok && mv >= (uint32_t)CONFIG_MB_LED_MIN_BATT_MV + 100) { g_batt_leds_ok = true; leds_apply(); }
    }
}

/* ---------------------------------------------------------------------------------------------- cart control */
static void stop_cart(const uint8_t *blob, bool must_free)
{
    xSemaphoreTakeRecursive(g_lock, portMAX_DELAY);
    mb_t *old = g_mb;
    g_mb = NULL;
    xSemaphoreGiveRecursive(g_lock);
    if (old) mb_free(old);
    if (blob && must_free) free((void *)blob);
    static const uint8_t off[MB_NUM_LEDS][3] = {{0}};
    hal_leds_write(off);
}

/* ---- what the home screen may ask of the console (its `sys` table) ---- */
static int sys_cart_count(void *u) { return g_ncarts; }
static int sys_cart_info(void *u, int i, mb_meta_t *out)
{
    if (i < 0 || i >= g_ncarts) return -1;
    carts_meta(&g_carts[i], out);                                  /* a cart without meta.txt still gets its file name as title */
    if (!out->title[0]) snprintf(out->title, sizeof out->title, "%s", g_carts[i].name);
    return 0;
}
static int sys_launch(void *u, int i) { if (i < 0 || i >= g_ncarts) return -1; g_launch_req = i; return 0; }
static int sys_get(void *u, int k)
{
    switch (k) { case MB_SET_VOLUME: return g_set_volume; case MB_SET_BRIGHTNESS: return g_set_brightness;
                 case MB_SET_LEDS: return g_set_leds; case MB_SET_SD_PRESENT: return g_sd_present ? 1 : 0; case MB_SET_3D: return g_set_3d;
                 case MB_SET_THEME: return g_set_theme; case MB_SET_FONT: return g_set_font; }
    return 0;
}
static void sys_set(void *u, int k, int v)
{
    if (k == MB_SET_VOLUME) g_set_volume = v;
    else if (k == MB_SET_BRIGHTNESS) { g_set_brightness = v; if (g_backlight_ready) hal_backlight(backlight_percent()); }
    else if (k == MB_SET_LEDS) { g_set_leds = v ? 1 : 0; leds_apply(); static const uint8_t off[MB_NUM_LEDS][3] = {{0}}; if (!g_set_leds) hal_leds_write(off); }
    else if (k == MB_SET_3D) g_set_3d = v ? 1 : 0;
    else if (k == MB_SET_THEME) g_set_theme = v;
    else if (k == MB_SET_FONT) g_set_font = v;
    else return;
    g_settings_dirty_us = esp_timer_get_time() | 1;                /* written to NVS a moment after the last change, not on every slider step */
}
static int sys_battery(void *u) { return (int)g_batt_mv; }
static const mb_sys_host_t g_syshost = { sys_cart_count, sys_cart_info, sys_launch, sys_get, sys_set, sys_battery, NULL };

/* Create the console around a cart image (the blob is not copied: it must stay valid until stop_cart). */
static int start_blob(const uint8_t *blob, size_t len, bool is_system, char *err, size_t errsz)
{
    mb_host_t host = {0};
    host.millis = h_millis; host.log = h_log; host.led_write = h_led;
    host.save_read = hal_save_read; host.save_write = hal_save_write;
    host.audio_lock = h_lock; host.audio_unlock = h_unlock;
    host.hwinfo = fw_hwinfo;
    mb_t *mb = mb_new(&host);
    if (!mb) { snprintf(err, errsz, "out of memory creating the console"); return 1; }
    if (is_system) mb_set_system(mb, &g_syshost);
    if (mb_load_cart(mb, blob, len, err, errsz) != 0) { mb_free(mb); return 1; }
    xSemaphoreTakeRecursive(g_lock, portMAX_DELAY);
    g_mb = mb;
    xSemaphoreGiveRecursive(g_lock);
    return 0;
}

static int start_cart(const cart_entry_t *e, const uint8_t **blob, bool *must_free, char *err, size_t errsz)
{
    size_t len = 0;
    *blob = NULL;
    if (carts_load(e, blob, &len, must_free, err, errsz) != 0) return 1;
    if (start_blob(*blob, len, false, err, errsz) != 0) { if (*must_free) free((void *)*blob); *blob = NULL; return 1; }
    return 0;
}

static int start_home(char *err, size_t errsz)
{
    const uint8_t *b; size_t n;
    carts_system(&b, &n);
    return start_blob(b, n, true, err, errsz);
}

/* ---------------------------------------------------------------------------------------------- main loop */
static uint8_t g_menu_fb[MB_SCREEN_W * MB_SCREEN_H];

static void pace(int64_t *next, int fps)
{
    int64_t period = 1000000 / fps;
    *next += period;
    int64_t now = esp_timer_get_time();
    if (*next > now) {
        int64_t ms = (*next - now) / 1000;
        if (ms > 0) vTaskDelay(pdMS_TO_TICKS(ms));
    } else if (now - *next > 2 * period) {
        *next = now;                      /* far behind: do not try to catch up */
    }
}

/* Run the home screen. On failure the plain built-in list below takes over so the console is never a dead screen. */
static bool enter_home(char *msg, size_t msgsz)
{
    g_launch_req = -1;
    g_ncarts = carts_scan(g_carts, CARTS_MAX, g_sd_present);
    if (start_home(msg, msgsz) == 0) return true;
    ESP_LOGE(TAG, "home screen could not start: %s", msg);
    return false;
}

static void game_task(void *arg)
{
    g_sd_present = hal_sd_mount();
    int sel = 0;                          /* fallback list only */
    char msg[96] = "";
    bool backlight_on = false;

    const uint8_t *blob = NULL; bool must_free = false;
    bool running = false;                 /* a cart (or the home screen) is running */
    bool home = false;                    /* ... and it is the home screen */
    uint32_t prev = 0;
    mbfw_chord_t chord = {0, 0};
    uint32_t boot_hold_ms = 0;
    bool boot_ignore = false;             /* BOOT is still held from the "back to home" gesture: ignore it until released */
    int64_t next = esp_timer_get_time();
    int64_t last = next;

    home = running = enter_home(msg, sizeof msg);

    /* statistics */
    int64_t t_tick = 0, t_present = 0; int frames = 0; int64_t stat_start = esp_timer_get_time();

    for (;;) {
        int64_t now = esp_timer_get_time();
        uint32_t dt_ms = (uint32_t)((now - last) / 1000);
        last = now;
        uint32_t btn = hal_buttons_read();
        uint32_t pressed = btn & ~prev;
        prev = btn;
        int fps = 30;

        if (!running) {
            /* --- fallback list (only when the home screen could not start) --- */
            int n = g_ncarts;
            bool launch = false;
            if (hal_buttons_have_expander()) {
                if ((pressed & (1u << MB_UP)) && sel > 0) sel--;
                if ((pressed & (1u << MB_DOWN)) && sel < n - 1) sel++;
                if (pressed & (1u << MB_A)) launch = true;
            } else {
                /* bench fallback with only the BOOT button: tap = next entry, hold 0.7 s = start */
                if (hal_boot_pressed()) {
                    if (!boot_ignore) {
                        boot_hold_ms += dt_ms;
                        if (boot_hold_ms >= 700 && boot_hold_ms - dt_ms < 700) launch = true;
                    }
                } else {
                    if (!boot_ignore && boot_hold_ms > 0 && boot_hold_ms < 700 && n > 0) sel = (sel + 1) % n;
                    boot_hold_ms = 0; boot_ignore = false;
                }
            }
            if (launch && n > 0) {
                msg[0] = 0;
                if (start_cart(&g_carts[sel], &blob, &must_free, msg, sizeof msg) == 0) {
                    running = true; home = false; prev = 0; memset(&chord, 0, sizeof chord);
                    boot_ignore = hal_boot_pressed(); boot_hold_ms = 0;     /* the BOOT press that started the cart does not count towards leaving it */
                    ESP_LOGI(TAG, "started %s (free heap %u)", g_carts[sel].name, (unsigned)esp_get_free_heap_size());
                    t_tick = t_present = 0; frames = 0; stat_start = esp_timer_get_time();
                } else {
                    ESP_LOGW(TAG, "cannot start %s: %s", g_carts[sel].name, msg);
                }
            }
            if (!running) {
                char status[20];
                if (g_batt_mv) snprintf(status, sizeof status, "%s%u.%02uV", g_sd_present ? "SD " : "", (unsigned)(g_batt_mv / 1000), (unsigned)((g_batt_mv % 1000) / 10));
                else snprintf(status, sizeof status, "%s", g_sd_present ? "SD" : "");
                launcher_draw(g_menu_fb, g_carts, n, sel, msg, status);
                hal_display_present(g_menu_fb, NULL);
            }
        }
        if (running) {
            /* --- cart or home screen --- */
            int64_t a = esp_timer_get_time();
            int tx = 0, ty = 0;
            /* In the cart's own pixels, which is not always the panel's 320 x 240. */
            bool tdown = hal_touch_read(mb_screen_w(g_mb), mb_screen_h(g_mb), &tx, &ty);
            mb_set_touch(g_mb, tdown, tx, ty);
            mb_set_stereo(g_mb, g_set_3d);
            mb_tick(g_mb, btn);
            int64_t b = esp_timer_get_time();
            if (mb_live_changed(g_mb)) {                       /* the cart moved the live palette this frame */
                uint8_t live[MB_PAL_COLORS][3]; mb_live_rgb(g_mb, live); hal_display_set_live(live);
            }
            hal_display_present(mb_pixels(g_mb), mb_stereo_active(g_mb) ? mb_pixels_right(g_mb) : NULL);
            int64_t c = esp_timer_get_time();
            t_tick += b - a; t_present += c - b; frames++;
            fps = mb_fps(g_mb);

            if (home && g_launch_req >= 0) {
                /* the player picked a cart on the home screen */
                int i = g_launch_req; g_launch_req = -1;
                stop_cart(blob, must_free); blob = NULL; must_free = false;
                msg[0] = 0;
                if (start_cart(&g_carts[i], &blob, &must_free, msg, sizeof msg) == 0) {
                    home = false; prev = 0; memset(&chord, 0, sizeof chord);
                    boot_ignore = hal_boot_pressed(); boot_hold_ms = 0;
                    ESP_LOGI(TAG, "started %s (free heap %u)", g_carts[i].name, (unsigned)esp_get_free_heap_size());
                    t_tick = t_present = 0; frames = 0; stat_start = esp_timer_get_time();
                } else {
                    ESP_LOGW(TAG, "cannot start %s: %s", g_carts[i].name, msg);
                    home = running = enter_home(msg, sizeof msg);       /* back to the home screen */
                    prev = 0;
                }
            } else if (!home) {
                /* back to the home screen: START held for 3 s, or the BOOT button held */
                bool leave = mbfw_chord_update(&chord, btn, MENU_CHORD, dt_ms, MENU_HOLD_MS) != 0;
                if (hal_boot_pressed()) {
                    if (!boot_ignore) { boot_hold_ms += dt_ms; if (boot_hold_ms >= MENU_HOLD_MS && boot_hold_ms - dt_ms < MENU_HOLD_MS) leave = true; }
                } else { boot_hold_ms = 0; boot_ignore = false; }
                if (leave) {
                    stop_cart(blob, must_free); blob = NULL; must_free = false;
                    prev = 0; boot_hold_ms = 0; boot_ignore = hal_boot_pressed();
                    home = running = enter_home(msg, sizeof msg);
                    if (!running) { if (sel >= g_ncarts) sel = 0; }
                }
            }
            if (frames >= 240 && g_mb) {
                int64_t el = esp_timer_get_time() - stat_start;
                ESP_LOGI(TAG, "%d frames in %lld ms (%.1f fps); core %.2f ms, present %.2f ms per frame; lua %u/%u B (peak); free heap %u (min %u)",
                         frames, (long long)(el / 1000), frames * 1e6 / (double)el, t_tick / 1000.0 / frames, t_present / 1000.0 / frames,
                         (unsigned)mb_lua_mem_used(g_mb), (unsigned)mb_lua_mem_peak(g_mb),
                         (unsigned)esp_get_free_heap_size(), (unsigned)esp_get_minimum_free_heap_size());
                t_tick = t_present = 0; frames = 0; stat_start = esp_timer_get_time();
            }
        }
        if (!backlight_on) {            /* first frame has been queued: wait for it to finish, then light the panel */
            hal_display_wait_idle();
            hal_backlight(backlight_percent());
            backlight_on = true; g_backlight_ready = true;
        }
        if (g_settings_dirty_us && esp_timer_get_time() - g_settings_dirty_us > 1000000) {   /* settings settle for 1 s, then are saved */
            g_settings_dirty_us = 0;
            hal_settings_save(g_set_volume, g_set_brightness, g_set_leds, g_set_3d, g_set_theme, g_set_font);
        }
        pace(&next, fps);
    }
}

/* Where the core's two kinds of memory actually come from on this board.
 *
 * "fast" is written for every pixel of every frame - the framebuffer and the tile sheet - and must
 * be internal SRAM, which is about four times quicker per access than PSRAM and has no cache to
 * miss. "bulk" is the map and its palettes: large, read a cell at a time, and perfectly happy in
 * PSRAM.
 *
 * Until now nothing called mb_set_allocators, so both fell through to plain calloc and the split
 * did not happen at all. With SPIRAM malloc enabled that can put the framebuffer in PSRAM, where
 * every pixel of every frame is written across a slow bus - which would have been measured on
 * hardware as "the screen is too slow" and blamed on almost anything else. */
static void *fw_fast(size_t n) { return heap_caps_calloc(1, n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); }
static void  fw_fast_free(void *p) { heap_caps_free(p); }
static void *fw_bulk(size_t n)
{
    void *p = heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return p ? p : heap_caps_calloc(1, n, MALLOC_CAP_8BIT);   /* a board without PSRAM still runs */
}
static void  fw_bulk_free(void *p) { heap_caps_free(p); }

void app_main(void)
{
    ESP_LOGI(TAG, "Moonboy firmware %s", MB_VERSION_STR);
    {
        static const mb_allocators_t A = { fw_fast, fw_fast_free, fw_bulk, fw_bulk_free };
        mb_set_allocators(&A);
    }
    g_lock = xSemaphoreCreateRecursiveMutex();
    ESP_ERROR_CHECK(hal_storage_init());
    { int v, b, l, s3, th, fo; if (hal_settings_load(&v, &b, &l, &s3, &th, &fo)) { g_set_volume = v; g_set_brightness = b; g_set_leds = l; g_set_3d = s3; g_set_theme = th; g_set_font = fo; } }
    ESP_ERROR_CHECK(hal_i2c_init());
    if (hal_panel_init() != ESP_OK) ESP_LOGE(TAG, "backlight and reset pins would not configure");
    hardware_report();
    ESP_ERROR_CHECK(hal_buttons_init());
    hal_touch_init();
    if (hal_display_init() != ESP_OK) { ESP_LOGE(TAG, "display failed to start; continuing without it"); }
    if (hal_leds_init() != ESP_OK) ESP_LOGW(TAG, "LED output not available");
    leds_apply();
    const hal_audio_source_t src = { .render = audio_render, .user = NULL };
    if (hal_audio_init(&src) == ESP_OK) hal_audio_set_amp(true);
    else ESP_LOGW(TAG, "audio not available");
    xTaskCreate(battery_task, "battery", 3072, NULL, 2, NULL);
    xTaskCreate(game_task, "game", 20480, NULL, 5, NULL);
}
