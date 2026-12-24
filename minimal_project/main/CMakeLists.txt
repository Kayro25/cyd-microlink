idf_component_register(
    SRCS "app_main.c"
    INCLUDE_DIRS "../../boards"
    REQUIRES microlink nvs_flash esp_wifi esp_netif esp_event
)
