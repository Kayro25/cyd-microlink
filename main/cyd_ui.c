#include "cyd_ui.h"
#include "esp32_2432s028r.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_lcd_ili9341.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "sdkconfig.h"
#include "esp_lcd_st7789.h"

static const char *TAG = "cyd_ui";
extern const lv_font_t lv_font_ptbr_14;
static esp_lcd_panel_io_handle_t lcd_io;
#define kWidth CYD_LCD_WIDTH
#define kHeight CYD_LCD_HEIGHT
#define kLcdHost CYD_LCD_SPI_HOST
#define kLcdSclk CYD_LCD_SCLK_GPIO
#define kLcdMosi CYD_LCD_MOSI_GPIO
#define kLcdMiso CYD_LCD_MISO_GPIO
#define kLcdCs CYD_LCD_CS_GPIO
#define kLcdDc CYD_LCD_DC_GPIO
#define kBacklight CYD_LCD_BACKLIGHT_GPIO

static QueueHandle_t snapshot_queue;
static esp_lcd_panel_handle_t panel;
static lv_display_t *display;
static lv_obj_t *state_dot;
static lv_obj_t *state_value;
static lv_obj_t *state_pill;
static lv_obj_t *ip_value;
static lv_obj_t *peer_value;
static lv_obj_t *wifi_ip_value;
static lv_obj_t *wifi_rssi_value;
static lv_obj_t *memory_value;
static lv_obj_t *uptime_value;
static lv_obj_t *admin_value;
static uint8_t *draw_buf_a;
static uint8_t *draw_buf_b;
#if CONFIG_CYD_PANEL_DIAGNOSTIC
static SemaphoreHandle_t panel_tx_done;
#endif

static lv_color_t vpn_state_color(microlink_state_t state) {
    switch (state) {
        case ML_STATE_CONNECTED:
            return lv_color_hex(0x22C55E);
        case ML_STATE_ERROR:
        case ML_STATE_AUTH_FAILED:
            return lv_color_hex(0xEF4444);
        case ML_STATE_IDLE:
            return lv_color_hex(0x8A9AB0);
        default:
            return lv_color_hex(0xF59E0B);
    }
}

static const char *vpn_state_text(microlink_state_t state) {
    switch (state) {
        case ML_STATE_IDLE: return "Idle";
        case ML_STATE_WIFI_WAIT: return "Wait Wi-Fi";
        case ML_STATE_CONNECTING: return "Connecting";
        case ML_STATE_REGISTERING: return "Registering";
        case ML_STATE_CONNECTED: return "Connected";
        case ML_STATE_RECONNECTING: return "Reconnect";
        case ML_STATE_ERROR: return "Error";
        case ML_STATE_AUTH_FAILED: return "Auth fail";
        case ML_STATE_NEEDS_LOGIN: return "Login req";
        default: return "Unknown";
    }
}

static void display_flush(lv_display_t *disp, const lv_area_t *area, uint8_t *pixels) {
    /* LVGL stores RGB565 as little-endian words while the LCD SPI stream is
     * MSB-first. Swap each flushed pixel before DMA; the flushed area is
     * rendered again by LVGL before this buffer is reused. */
    const size_t pixel_count = (size_t)(area->x2 - area->x1 + 1) *
                               (size_t)(area->y2 - area->y1 + 1);
    for (size_t i = 0; i < pixel_count; ++i) {
        const uint16_t pixel = (uint16_t)pixels[2 * i] |
                               ((uint16_t)pixels[2 * i + 1] << 8);
        pixels[2 * i] = (uint8_t)(pixel >> 8);
        pixels[2 * i + 1] = (uint8_t)pixel;
    }
    const esp_err_t err = esp_lcd_panel_draw_bitmap(panel, area->x1, area->y1,
        area->x2 + 1, area->y2 + 1, pixels);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "LCD flush failed: %s", esp_err_to_name(err));
        lv_display_flush_ready(disp);
    }
}

static bool display_transfer_done(esp_lcd_panel_io_handle_t io,
                                  esp_lcd_panel_io_event_data_t *event,
                                  void *user_ctx) {
    (void)io;
    (void)event;
#if CONFIG_CYD_PANEL_DIAGNOSTIC
    BaseType_t higher_priority_task_woken = pdFALSE;
    xSemaphoreGiveFromISR((SemaphoreHandle_t)user_ctx, &higher_priority_task_woken);
    return higher_priority_task_woken == pdTRUE;
#else
    lv_display_flush_ready((lv_display_t *)user_ctx);
    return false;
#endif
}

#if CONFIG_CYD_PANEL_DIAGNOSTIC
static void draw_direct_panel_pattern(void) {
    enum { ROWS = 8, BYTES_PER_PIXEL = 2 };
    uint8_t *line_buffer = heap_caps_malloc(kWidth * ROWS * BYTES_PER_PIXEL,
                                            MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    if (!line_buffer) {
        ESP_LOGE(TAG, "direct diagnostic DMA buffer allocation failed");
        return;
    }
    for (int y = 0; y < kHeight; y += ROWS) {
        const int rows = (y + ROWS <= kHeight) ? ROWS : kHeight - y;
        for (int row = 0; row < rows; ++row) {
            const int py = y + row;
            for (int x = 0; x < kWidth; ++x) {
                uint16_t rgb565 = 0x0841;
                if (x % 40 == 0 || py % 40 == 0) rgb565 = 0x7BEF;
                if (py >= 88 && py < 128 && x >= 40 && x < 280) {
                    static const uint16_t bars[] = {0xF800, 0x07E0, 0x001F, 0xFFFF};
                    rgb565 = bars[(x - 40) / 60];
                }
                if (x < 24 && py < 24) rgb565 = 0xF800;
                if (x >= kWidth - 24 && py < 24) rgb565 = 0x07E0;
                if (x < 24 && py >= kHeight - 24) rgb565 = 0x001F;
                if (x >= kWidth - 24 && py >= kHeight - 24) rgb565 = 0xFFE0;
                const size_t index = ((size_t)row * kWidth + x) * 2;
                line_buffer[index] = (uint8_t)(rgb565 >> 8);
                line_buffer[index + 1] = (uint8_t)rgb565;
            }
        }
        xSemaphoreTake(panel_tx_done, 0);
        ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel, 0, y, kWidth, y + rows,
                                                   line_buffer));
        if (xSemaphoreTake(panel_tx_done, pdMS_TO_TICKS(1000)) != pdTRUE) {
            ESP_LOGE(TAG, "direct diagnostic DMA timeout at y=%d", y);
            break;
        }
    }
    free(line_buffer);
    ESP_LOGI(TAG, "direct DMA pattern complete: no LVGL, no touch, %d-row buffer",
             ROWS);
}
#endif

#if CONFIG_CYD_PANEL_DIAGNOSTIC
static lv_obj_t *make_label(lv_obj_t *parent, const char *text, int x, int y,
                            const lv_font_t *font, lv_color_t color) {
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, color, 0);
    return label;
}
#endif

static lv_obj_t *make_card(lv_obj_t *parent, int x, int y, int w, int h) {
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_pos(card, x, y);
    lv_obj_set_size(card, w, h);
    lv_obj_set_style_bg_color(card, lv_color_hex(0x0F141C), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(card, lv_color_hex(0x232D3B), 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_radius(card, 6, 0);
    lv_obj_set_style_pad_all(card, 0, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    return card;
}

static lv_obj_t *make_label_w(lv_obj_t *parent, const char *text, int x, int y, int w,
                              const lv_font_t *font, lv_color_t color, lv_text_align_t align) {
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_width(label, w);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, color, 0);
    lv_obj_set_style_text_align(label, align, 0);
    return label;
}

static void create_screen(void) {
    lv_obj_t *root = lv_screen_active();
#if CONFIG_CYD_PANEL_DIAGNOSTIC
    lv_obj_set_style_bg_color(root, lv_color_hex(0x101010), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    static const uint32_t colors[] = {0xF800, 0x07E0, 0x001F, 0xFFFF};
    for (int i = 0; i < 4; ++i) {
        lv_obj_t *swatch = lv_obj_create(root);
        lv_obj_set_size(swatch, 70, 30);
        lv_obj_set_pos(swatch, 20 + i * 72, 90);
        lv_obj_set_style_bg_color(swatch, lv_color_hex(colors[i]), 0);
        lv_obj_set_style_bg_opa(swatch, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(swatch, 0, 0);
    }
    for (int x = 40; x < 320; x += 40) {
        lv_obj_t *line = lv_obj_create(root);
        lv_obj_set_size(line, 1, 240);
        lv_obj_set_pos(line, x, 0);
        lv_obj_set_style_bg_color(line, lv_color_hex(0x606060), 0);
        lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(line, 0, 0);
    }
    for (int y = 40; y < 240; y += 40) {
        lv_obj_t *line = lv_obj_create(root);
        lv_obj_set_size(line, 320, 1);
        lv_obj_set_pos(line, 0, y);
        lv_obj_set_style_bg_color(line, lv_color_hex(0x606060), 0);
        lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(line, 0, 0);
    }
    (void)make_label(root, "TL 0,0", 3, 3, &lv_font_ptbr_14, lv_color_hex(0xFFFFFF));
    (void)make_label(root, "TR 319,0", 235, 3, &lv_font_ptbr_14, lv_color_hex(0xFFFFFF));
    (void)make_label(root, "BL 0,239", 3, 220, &lv_font_ptbr_14, lv_color_hex(0xFFFFFF));
    (void)make_label(root, "BR 319,239", 220, 220, &lv_font_ptbr_14, lv_color_hex(0xFFFFFF));
    (void)make_label(root, "RGB565 / partial DMA", 74, 55, &lv_font_ptbr_14, lv_color_hex(0xFFFFFF));
    return;
#endif
    /* Background matching web console palette (#080B10) */
    lv_obj_set_style_bg_color(root, lv_color_hex(0x080B10), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);

    /* Top header bar (320 x 36) */
    lv_obj_t *hdr = lv_obj_create(root);
    lv_obj_set_pos(hdr, 0, 0);
    lv_obj_set_size(hdr, kWidth, 36);
    lv_obj_set_style_bg_color(hdr, lv_color_hex(0x0F141C), 0);
    lv_obj_set_style_bg_opa(hdr, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(hdr, 0, 0);
    lv_obj_set_style_radius(hdr, 0, 0);
    lv_obj_set_style_pad_all(hdr, 0, 0);
    lv_obj_clear_flag(hdr, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *hdr_line = lv_obj_create(root);
    lv_obj_set_pos(hdr_line, 0, 36);
    lv_obj_set_size(hdr_line, kWidth, 1);
    lv_obj_set_style_bg_color(hdr_line, lv_color_hex(0x232D3B), 0);
    lv_obj_set_style_border_width(hdr_line, 0, 0);
    lv_obj_set_style_radius(hdr_line, 0, 0);

    (void)make_label_w(hdr, "MicroLink", 12, 10, 150, &lv_font_ptbr_14,
                       lv_color_hex(0x3B82F6), LV_TEXT_ALIGN_LEFT);

    /* Status pill on right of header (x=184, w=126) */
    state_pill = lv_obj_create(hdr);
    lv_obj_set_pos(state_pill, 184, 6);
    lv_obj_set_size(state_pill, 126, 24);
    lv_obj_set_style_bg_color(state_pill, lv_color_hex(0x151C27), 0);
    lv_obj_set_style_bg_opa(state_pill, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(state_pill, lv_color_hex(0x232D3B), 0);
    lv_obj_set_style_border_width(state_pill, 1, 0);
    lv_obj_set_style_radius(state_pill, 12, 0);
    lv_obj_set_style_pad_all(state_pill, 0, 0);
    lv_obj_clear_flag(state_pill, LV_OBJ_FLAG_SCROLLABLE);

    state_dot = lv_obj_create(state_pill);
    lv_obj_set_pos(state_dot, 8, 8);
    lv_obj_set_size(state_dot, 7, 7);
    lv_obj_set_style_bg_color(state_dot, lv_color_hex(0xF59E0B), 0);
    lv_obj_set_style_bg_opa(state_dot, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(state_dot, 0, 0);
    lv_obj_set_style_radius(state_dot, 4, 0);

    state_value = make_label_w(state_pill, "Starting", 20, 3, 98, &lv_font_ptbr_14,
                               lv_color_hex(0xE7EDF5), LV_TEXT_ALIGN_LEFT);

    /* Row 1: Tailscale IP (x=10, w=196) | Peers (x=214, w=96) */
    lv_obj_t *c_ip = make_card(root, 10, 46, 196, 52);
    (void)make_label_w(c_ip, "Tailscale IP", 10, 7, 176, &lv_font_ptbr_14,
                       lv_color_hex(0x8696AB), LV_TEXT_ALIGN_LEFT);
    ip_value = make_label_w(c_ip, "--", 10, 27, 176, &lv_font_ptbr_14,
                            lv_color_hex(0x93C5FD), LV_TEXT_ALIGN_LEFT);

    lv_obj_t *c_peers = make_card(root, 214, 46, 96, 52);
    (void)make_label_w(c_peers, "Peers", 10, 7, 76, &lv_font_ptbr_14,
                       lv_color_hex(0x8696AB), LV_TEXT_ALIGN_LEFT);
    peer_value = make_label_w(c_peers, "0", 10, 27, 76, &lv_font_ptbr_14,
                              lv_color_hex(0xE7EDF5), LV_TEXT_ALIGN_LEFT);

    /* Row 2: Wi-Fi full width (x=10, w=300) */
    lv_obj_t *c_wifi = make_card(root, 10, 106, 300, 50);
    (void)make_label_w(c_wifi, "Wi-Fi", 10, 7, 140, &lv_font_ptbr_14,
                       lv_color_hex(0x8696AB), LV_TEXT_ALIGN_LEFT);
    wifi_ip_value = make_label_w(c_wifi, "Disconnected", 10, 26, 190, &lv_font_ptbr_14,
                                 lv_color_hex(0xE7EDF5), LV_TEXT_ALIGN_LEFT);
    wifi_rssi_value = make_label_w(c_wifi, "--", 206, 26, 84, &lv_font_ptbr_14,
                                   lv_color_hex(0x8696AB), LV_TEXT_ALIGN_RIGHT);

    /* Row 3: Heap (x=10, w=186) | Uptime (x=204, w=106) */
    lv_obj_t *c_heap = make_card(root, 10, 164, 186, 48);
    (void)make_label_w(c_heap, "Heap (min)", 10, 6, 166, &lv_font_ptbr_14,
                       lv_color_hex(0x8696AB), LV_TEXT_ALIGN_LEFT);
    memory_value = make_label_w(c_heap, "--", 10, 25, 166, &lv_font_ptbr_14,
                                lv_color_hex(0xE7EDF5), LV_TEXT_ALIGN_LEFT);

    lv_obj_t *c_up = make_card(root, 204, 164, 106, 48);
    (void)make_label_w(c_up, "Uptime", 10, 6, 86, &lv_font_ptbr_14,
                       lv_color_hex(0x8696AB), LV_TEXT_ALIGN_LEFT);
    uptime_value = make_label_w(c_up, "--", 10, 25, 86, &lv_font_ptbr_14,
                                lv_color_hex(0xE7EDF5), LV_TEXT_ALIGN_LEFT);

    /* Footer URL */
    admin_value = make_label_w(root, "Web: starting...", 12, 219, 296, &lv_font_ptbr_14,
                               lv_color_hex(0x5A697E), LV_TEXT_ALIGN_LEFT);
}

static void init_panel(void) {
    spi_bus_config_t lcd_bus = {
        .sclk_io_num = kLcdSclk,
        .mosi_io_num = kLcdMosi,
        .miso_io_num = kLcdMiso,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 320 * 12 * 2,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(kLcdHost, &lcd_bus, SPI_DMA_CH_AUTO));
    esp_lcd_panel_io_spi_config_t io_config = {
        .cs_gpio_num = kLcdCs,
        .dc_gpio_num = kLcdDc,
        .spi_mode = 0,
        .pclk_hz = 20000000,
        .trans_queue_depth = 4,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)kLcdHost,
                                              &io_config, &lcd_io));
    const esp_lcd_panel_io_callbacks_t callbacks = {
        .on_color_trans_done = display_transfer_done,
    };
#if CONFIG_CYD_PANEL_DIAGNOSTIC
    panel_tx_done = xSemaphoreCreateBinary();
    configASSERT(panel_tx_done);
    ESP_ERROR_CHECK(esp_lcd_panel_io_register_event_callbacks(lcd_io, &callbacks,
                                                               panel_tx_done));
#else
    ESP_ERROR_CHECK(esp_lcd_panel_io_register_event_callbacks(lcd_io, &callbacks, display));
#endif
    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = -1,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
#if CONFIG_CYD_LCD_ST7789
    panel_config.vendor_config = NULL;
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(lcd_io, &panel_config, &panel));
#else
    ESP_ERROR_CHECK(esp_lcd_new_panel_ili9341(lcd_io, &panel_config, &panel));
#endif
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    uint8_t panel_id[4] = {0};
    const esp_err_t id_result = esp_lcd_panel_io_rx_param(lcd_io, 0xD3,
                                                           panel_id, sizeof(panel_id));
    if (id_result == ESP_OK) {
        ESP_LOGI(TAG, "panel read ID D3: %02x %02x %02x %02x",
                 panel_id[0], panel_id[1], panel_id[2], panel_id[3]);
    } else {
        ESP_LOGW(TAG, "panel ID D3 read unavailable: %s", esp_err_to_name(id_result));
    }
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel, true));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel,
        CONFIG_CYD_DISPLAY_ROTATION == 3 || CONFIG_CYD_DISPLAY_ROTATION == 2,
        CONFIG_CYD_DISPLAY_ROTATION == 1 || CONFIG_CYD_DISPLAY_ROTATION == 2));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));
    ESP_ERROR_CHECK(gpio_set_direction(kBacklight, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(kBacklight, 1));
    ESP_LOGI(TAG, "panel profile=%s size=%dx%d SPI=%dHz swap_xy=1 rotation=%d",
#if CONFIG_CYD_LCD_ST7789
             "ST7789",
#else
             "ILI9341",
#endif
             kWidth, kHeight, 20000000, CONFIG_CYD_DISPLAY_ROTATION);
}

#if !CONFIG_CYD_PANEL_DIAGNOSTIC
static void publish_snapshot(const cyd_ui_snapshot_t *snapshot) {
    char text[48];
    const lv_color_t scol = vpn_state_color(snapshot->vpn_state);
    lv_label_set_text(state_value, vpn_state_text(snapshot->vpn_state));
    lv_obj_set_style_bg_color(state_dot, scol, 0);
    lv_obj_set_style_text_color(state_value, scol, 0);

    if (snapshot->vpn_ip) {
        char ip[16];
        microlink_ip_to_str(snapshot->vpn_ip, ip);
        lv_label_set_text(ip_value, ip);
    } else {
        lv_label_set_text(ip_value, "Not assigned");
    }

    snprintf(text, sizeof(text), "%u", (unsigned)snapshot->peer_count);
    lv_label_set_text(peer_value, text);

    if (snapshot->wifi_ip) {
        char ip[16];
        snprintf(ip, sizeof(ip), "%u.%u.%u.%u",
                 (unsigned)(snapshot->wifi_ip & 255U),
                 (unsigned)((snapshot->wifi_ip >> 8) & 255U),
                 (unsigned)((snapshot->wifi_ip >> 16) & 255U),
                 (unsigned)((snapshot->wifi_ip >> 24) & 255U));
        if (snapshot->setup_mode) {
            snprintf(text, sizeof(text), "AP %s", ip);
            lv_label_set_text(wifi_ip_value, text);
            lv_label_set_text(wifi_rssi_value, "Setup");
            lv_obj_set_style_text_color(wifi_rssi_value, lv_color_hex(0xF59E0B), 0);
            snprintf(text, sizeof(text), "Web: http://%s/", ip);
            lv_label_set_text(admin_value, text);
        } else {
            lv_label_set_text(wifi_ip_value, ip);
            snprintf(text, sizeof(text), "%d dBm", (int)snapshot->rssi);
            lv_label_set_text(wifi_rssi_value, text);
            lv_color_t rcol = snapshot->rssi >= -65 ? lv_color_hex(0x22C55E) :
                              snapshot->rssi >= -78 ? lv_color_hex(0xF59E0B) :
                                                      lv_color_hex(0xEF4444);
            lv_obj_set_style_text_color(wifi_rssi_value, rcol, 0);
            snprintf(text, sizeof(text), "Web: http://%s/", ip);
            lv_label_set_text(admin_value, text);
        }
    } else {
        lv_label_set_text(wifi_ip_value, "Disconnected");
        lv_label_set_text(wifi_rssi_value, "--");
        lv_obj_set_style_text_color(wifi_rssi_value, lv_color_hex(0x8696AB), 0);
        lv_label_set_text(admin_value, "Web: waiting for Wi-Fi");
    }

    const unsigned long free_kb10 = (unsigned long)((snapshot->heap_free * 10ULL) / 1024ULL);
    const unsigned long min_kb10 = (unsigned long)((snapshot->heap_minimum * 10ULL) / 1024ULL);
    snprintf(text, sizeof(text), "%lu.%lu KB (%lu.%lu)",
             free_kb10 / 10UL, free_kb10 % 10UL,
             min_kb10 / 10UL, min_kb10 % 10UL);
    lv_label_set_text(memory_value, text);

    const uint32_t s = snapshot->uptime_seconds;
    const uint32_t d = s / 86400U;
    const uint32_t h = (s % 86400U) / 3600U;
    const uint32_t m = (s % 3600U) / 60U;
    const uint32_t sec = s % 60U;
    if (d > 0) snprintf(text, sizeof(text), "%lud %luh", (unsigned long)d, (unsigned long)h);
    else if (h > 0) snprintf(text, sizeof(text), "%luh %lum", (unsigned long)h, (unsigned long)m);
    else snprintf(text, sizeof(text), "%lum %02lus", (unsigned long)m, (unsigned long)sec);
    lv_label_set_text(uptime_value, text);
}
#endif

static uint32_t lvgl_tick_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000ULL);
}

static void ui_task(void *arg) {
    (void)arg;
#if CONFIG_CYD_PANEL_DIAGNOSTIC
    init_panel();
    draw_direct_panel_pattern();
    for (;;) vTaskDelay(pdMS_TO_TICKS(1000));
#else
    lv_init();
    lv_tick_set_cb(lvgl_tick_ms);
    display = lv_display_create(kWidth, kHeight);
    init_panel();
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    const size_t draw_bytes = kWidth * 6 * LV_COLOR_FORMAT_GET_SIZE(LV_COLOR_FORMAT_RGB565);
    draw_buf_a = heap_caps_malloc(draw_bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    draw_buf_b = heap_caps_malloc(draw_bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    if (!display || !draw_buf_a || !draw_buf_b) {
        ESP_LOGE(TAG, "Unable to allocate partial LVGL buffers (%u bytes each)",
                 (unsigned)draw_bytes);
        vTaskDelete(NULL);
        return;
    }
    lv_display_set_flush_cb(display, display_flush);
    lv_display_set_buffers(display, draw_buf_a, draw_buf_b, draw_bytes,
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    ESP_LOGI(TAG, "LVGL ready: partial buffer=%u bytes x2, task stack free=%u bytes",
             (unsigned)draw_bytes,
             (unsigned)(uxTaskGetStackHighWaterMark(NULL) * sizeof(StackType_t)));
    create_screen();
    for (;;) {
        cyd_ui_snapshot_t snapshot;
#if !CONFIG_CYD_PANEL_DIAGNOSTIC
        while (xQueueReceive(snapshot_queue, &snapshot, 0) == pdTRUE) {
            publish_snapshot(&snapshot);
        }
#else
        (void)snapshot;
#endif
        (void)lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
#endif
}

void cyd_ui_start(void) {
    snapshot_queue = xQueueCreate(1, sizeof(cyd_ui_snapshot_t));
    configASSERT(snapshot_queue);
    const BaseType_t result = xTaskCreatePinnedToCore(ui_task, "cyd_ui", 6144,
                                                      NULL, 3, NULL, 1);
    configASSERT(result == pdPASS);
}

void cyd_ui_publish(const cyd_ui_snapshot_t *snapshot) {
    if (snapshot_queue && snapshot) {
        (void)xQueueOverwrite(snapshot_queue, snapshot);
    }
}
