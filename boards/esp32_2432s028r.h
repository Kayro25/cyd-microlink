#pragma once

/* Initial ESP32-2432S028R profile. Confirm the board revision before use. */
#define CYD_LCD_WIDTH 320
#define CYD_LCD_HEIGHT 240
#define CYD_LCD_SPI_HOST SPI2_HOST
#define CYD_LCD_SCLK_GPIO 14
#define CYD_LCD_MOSI_GPIO 13
#define CYD_LCD_MISO_GPIO 12
#define CYD_LCD_CS_GPIO 15
#define CYD_LCD_DC_GPIO 2
#define CYD_LCD_BACKLIGHT_GPIO 21

#define CYD_TOUCH_SPI_HOST SPI3_HOST
#define CYD_TOUCH_SCLK_GPIO 25
#define CYD_TOUCH_MOSI_GPIO 32
#define CYD_TOUCH_MISO_GPIO 39
#define CYD_TOUCH_CS_GPIO 33
#define CYD_TOUCH_IRQ_GPIO 36
