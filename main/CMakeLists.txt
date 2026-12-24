idf_component_register(
    SRCS "app_main.c" "cyd_ui.c" "fonts/lv_font_ptbr_14.c"
    INCLUDE_DIRS "." "../boards"
    REQUIRES microlink nvs_flash esp_wifi esp_netif esp_event esp_lcd esp_driver_spi
             esp_driver_gpio esp_driver_ledc esp_timer esp_lcd_ili9341 esp_lcd_st7789
             esp_lcd_touch esp_lcd_touch_xpt2046 lvgl
)
