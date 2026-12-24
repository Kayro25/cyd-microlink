# MicroLink-CYD minimal VPN diagnostic profile

This standalone ESP-IDF project builds Wi-Fi and the MicroLink client without the CYD application, LVGL, touch, or HTTP administration task. It exists to measure the VPN's RAM budget independently of optional services.

Build with ESP-IDF 6.1:

```sh
idf.py -C minimal_project -B build-minimal -D SDKCONFIG=/path/to/sdkconfig.minimal reconfigure
idf.py -C minimal_project -B build-minimal build
idf.py -C minimal_project -B build-minimal size
idf.py -C minimal_project -B build-minimal -p PORT flash monitor
```

Set `CONFIG_ML_WIFI_SSID`, `CONFIG_ML_WIFI_PASSWORD`, and (for first registration) `CONFIG_ML_TAILSCALE_AUTH_KEY` only in a local, ignored SDK config. The source does not contain credentials. This profile currently exercises the existing MapResponse/long-poll path; it does not yet provide an incremental JSON parser.
