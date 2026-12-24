#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"
#include "nvs_flash.h"

#include "microlink.h"
#include "ml_config_httpd.h"
#include "cyd_ui.h"

static const char *TAG = "microlink_cyd";
#define WIFI_UP_BIT BIT0

static EventGroupHandle_t network_events;
static QueueHandle_t state_events;
static microlink_t *microlink;
static esp_netif_t *ap_netif;
static bool setup_ap_active;
static bool vpn_started;
static bool has_station_profile;
static unsigned station_failures;

static const char *state_name(microlink_state_t state) {
    static const char *const names[] = {
        "IDLE", "WAIT WIFI", "CONNECTING", "REGISTERING", "CONNECTED",
        "RECONNECTING", "ERROR", "AUTH FAILED", "NEEDS LOGIN"
    };
    return (unsigned)state < sizeof(names) / sizeof(names[0]) ? names[state] : "UNKNOWN";
}

static void on_vpn_state(microlink_t *ml, microlink_state_t state, void *ctx) {
    (void)ml;
    (void)xQueueSend((QueueHandle_t)ctx, &state, 0);
}

static void captive_dns_task(void *arg) {
    (void)arg;
    const int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd < 0) { vTaskDelete(NULL); return; }
    struct sockaddr_in local = { .sin_family = AF_INET, .sin_port = htons(53),
                                 .sin_addr.s_addr = htonl(INADDR_ANY) };
    if (bind(fd, (struct sockaddr *)&local, sizeof(local)) != 0) {
        close(fd); vTaskDelete(NULL); return;
    }
    uint8_t packet[512];
    while (setup_ap_active) {
        struct sockaddr_in peer;
        socklen_t peer_len = sizeof(peer);
        const int n = recvfrom(fd, packet, sizeof(packet), 0,
                               (struct sockaddr *)&peer, &peer_len);
        if (n < 17 || (packet[2] & 0x80)) continue;
        size_t qend = 12;
        bool valid = true;
        while (qend < (size_t)n && packet[qend] != 0) {
            const uint8_t label_len = packet[qend++];
            if (label_len > 63 || qend + label_len >= (size_t)n) { valid = false; break; }
            qend += label_len;
        }
        if (!valid || qend + 5 > (size_t)n) continue;
        ++qend;
        const uint16_t qtype = ((uint16_t)packet[qend] << 8) | packet[qend + 1];
        qend += 4; /* QTYPE + QCLASS */
        packet[2] = 0x81; packet[3] = 0x80;
        packet[6] = qtype == 1 ? 0 : 0; packet[7] = qtype == 1 ? 1 : 0;
        memset(packet + 8, 0, 4);
        size_t out = qend;
        if (qtype == 1 && out + 16 <= sizeof(packet)) {
            packet[out++] = 0xC0; packet[out++] = 0x0C;
            packet[out++] = 0; packet[out++] = 1; /* A */
            packet[out++] = 0; packet[out++] = 1; /* IN */
            packet[out++] = 0; packet[out++] = 0; packet[out++] = 0; packet[out++] = 30;
            packet[out++] = 0; packet[out++] = 4;
            packet[out++] = 192; packet[out++] = 168; packet[out++] = 4; packet[out++] = 1;
        }
        (void)sendto(fd, packet, out, 0, (struct sockaddr *)&peer, peer_len);
    }
    close(fd);
    vTaskDelete(NULL);
}

static void start_setup_ap(void) {
    if (!ap_netif) ap_netif = esp_netif_create_default_wifi_ap();
    wifi_config_t ap = {0};
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    snprintf((char *)ap.ap.ssid, sizeof(ap.ap.ssid), "MicroLink-CYD-%02X%02X",
             mac[4], mac[5]);
    ap.ap.ssid_len = strlen((char *)ap.ap.ssid);
    static const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    for (int i = 0; i < 16; ++i) ap.ap.password[i] = alphabet[esp_random() % (sizeof(alphabet) - 1)];
    ap.ap.password[16] = '\0';
    ap.ap.channel = 1;
    ap.ap.max_connection = 3;
    ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
    setup_ap_active = true;
    microlink_set_provisioning_mode(microlink, true);
    ESP_LOGW(TAG, "Setup AP %s, password %s, admin user admin; open http://192.168.4.1/",
             ap.ap.ssid, ap.ap.password);
    (void)xTaskCreate(captive_dns_task, "captive_dns", 2048, NULL, 2, NULL);
}

static void connect_station_profile(const char *ssid, const char *password) {
    wifi_config_t station = { .sta = { .threshold.authmode = WIFI_AUTH_OPEN } };
    strlcpy((char *)station.sta.ssid, ssid, sizeof(station.sta.ssid));
    strlcpy((char *)station.sta.password, password, sizeof(station.sta.password));
    station.sta.threshold.authmode = password[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &station));
    setup_ap_active = false;
    has_station_profile = true;
    ESP_ERROR_CHECK(esp_wifi_connect());
}

static void on_wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        (void)esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(network_events, WIFI_UP_BIT);
        if (!has_station_profile) return;
        if (++station_failures < 5) {
            (void)esp_wifi_connect();
            return;
        }

        const bool had_previous = ml_config_wifi_finish_trial(false);
        if (had_previous) {
            char old_ssid[33] = {0}, old_pass[65] = {0};
            if (ml_config_get_nvs_wifi(old_ssid, sizeof(old_ssid), old_pass, sizeof(old_pass)) &&
                old_ssid[0]) {
                station_failures = 0;
                ESP_LOGW(TAG, "New Wi-Fi failed; retrying the previous saved network");
                connect_station_profile(old_ssid, old_pass);
                memset(old_pass, 0, sizeof(old_pass));
                return;
            }
        }
        ESP_LOGW(TAG, "Wi-Fi unavailable; starting setup AP without replacing saved credentials");
        has_station_profile = false;
        start_setup_ap();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        station_failures = 0;
        (void)ml_config_wifi_finish_trial(true);
        xEventGroupSetBits(network_events, WIFI_UP_BIT);
        if (setup_ap_active) {
            setup_ap_active = false;
            microlink_set_provisioning_mode(microlink, false);
            (void)esp_wifi_set_mode(WIFI_MODE_STA);
        }
    }
    (void)data;
}

static void wifi_start(void) {
    (void)esp_netif_create_default_wifi_sta();
    ap_netif = esp_netif_create_default_wifi_ap();
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_wifi_event, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_FLASH));
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));

    char ssid[33] = {0}, password[65] = {0};
    bool have_profile = ml_config_get_nvs_wifi(ssid, sizeof(ssid), password, sizeof(password));
    if (!have_profile && CONFIG_ML_WIFI_SSID[0]) {
        strlcpy(ssid, CONFIG_ML_WIFI_SSID, sizeof(ssid));
        strlcpy(password, CONFIG_ML_WIFI_PASSWORD, sizeof(password));
        have_profile = true;
    }
    if (have_profile && ssid[0]) {
        wifi_config_t station = { .sta = { .threshold.authmode = WIFI_AUTH_OPEN } };
        strlcpy((char *)station.sta.ssid, ssid, sizeof(station.sta.ssid));
        strlcpy((char *)station.sta.password, password, sizeof(station.sta.password));
        station.sta.threshold.authmode = password[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &station));
        has_station_profile = true;
        ESP_LOGI(TAG, "Starting station using saved profile");
        ESP_ERROR_CHECK(esp_wifi_start());
    } else {
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
        ESP_ERROR_CHECK(esp_wifi_start());
        ESP_LOGW(TAG, "No saved Wi-Fi profile; entering authenticated setup AP");
        start_setup_ap();
    }
    memset(password, 0, sizeof(password));
}

static void vpn_task(void *arg) {
    (void)arg;
    int64_t last_metrics = 0;
    for (;;) {
        if (microlink && !vpn_started && (xEventGroupGetBits(network_events) & WIFI_UP_BIT)) {
            if (microlink_start(microlink) == ESP_OK) vpn_started = true;
            else ESP_LOGE(TAG, "MicroLink start failed");
        }
        microlink_state_t state;
        if (xQueueReceive(state_events, &state, pdMS_TO_TICKS(100)) == pdTRUE) {
            ESP_LOGI(TAG, "VPN state: %s", state_name(state));
        }
        cyd_ui_snapshot_t snapshot = {0};
        snapshot.vpn_state = microlink ? microlink_get_state(microlink) : ML_STATE_WIFI_WAIT;
        snapshot.vpn_ip = microlink ? microlink_get_vpn_ip(microlink) : 0;
        snapshot.peer_count = microlink ? (uint16_t)microlink_get_peer_count(microlink) : 0;
        snapshot.heap_free = (uint32_t)heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
        snapshot.heap_minimum = (uint32_t)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
        snapshot.uptime_seconds = (uint32_t)(esp_timer_get_time() / 1000000ULL);
        snapshot.setup_mode = setup_ap_active;
        esp_netif_t *netif = setup_ap_active ? ap_netif : esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
        esp_netif_ip_info_t ip_info;
        wifi_ap_record_t ap_info;
        if (netif && esp_netif_get_ip_info(netif, &ip_info) == ESP_OK && ip_info.ip.addr) {
            snapshot.wifi_ip = ip_info.ip.addr;
            if (!setup_ap_active && esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK)
                snapshot.rssi = ap_info.rssi;
        }
        const int64_t now = esp_timer_get_time();
        if (now - last_metrics >= 10000000) {
            last_metrics = now;
            ESP_LOGI(TAG, "mem internal free=%lu min=%lu largest=%lu vpn_stack_free=%u",
                     (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                     (unsigned long)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                     (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                     (unsigned)(uxTaskGetStackHighWaterMark(NULL) * sizeof(StackType_t)));
        }
        cyd_ui_publish(&snapshot);
    }
}

void app_main(void) {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    cyd_ui_start();
#if CONFIG_CYD_DISABLE_NETWORK
    return;
#else
    network_events = xEventGroupCreate();
    state_events = xQueueCreate(8, sizeof(microlink_state_t));
    configASSERT(network_events && state_events);

    const microlink_config_t config = {
        .auth_key = CONFIG_ML_TAILSCALE_AUTH_KEY,
        .device_name = CONFIG_ML_DEVICE_NAME,
        .enable_derp = true,
        .enable_stun = true,
        .enable_disco = true,
        .max_peers = CONFIG_ML_MAX_PEERS,
    };
    microlink = microlink_init(&config);
    if (microlink) microlink_set_state_callback(microlink, on_vpn_state, state_events);
    else ESP_LOGE(TAG, "MicroLink initialization failed; setup AP remains available");

    wifi_start();
    xTaskCreate(vpn_task, "vpn_start", 4096, NULL, 4, NULL);
#endif
}
