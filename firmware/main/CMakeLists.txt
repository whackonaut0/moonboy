idf_component_register(
    SRCS "main.c" "mb_fw_pure.c" "hal_i2c.c" "hal_ch32.c" "hal_display.c" "hal_leds.c" "hal_buttons.c" "hal_touch.c"
         "hal_audio.c" "hal_storage.c" "carts.c" "launcher.c" "vendor/es8311/es8311.c"
    INCLUDE_DIRS "." "vendor/es8311"
    EMBED_FILES "carts/system.mbc" "carts/slope.mbc" "carts/storm.mbc" "carts/diag.mbc"
    REQUIRES moonboy_core esp_driver_gpio esp_driver_i2c esp_driver_spi esp_driver_i2s esp_driver_rmt esp_lcd
             nvs_flash fatfs sdmmc esp_driver_sdspi vfs esp_timer
)
