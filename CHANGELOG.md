# Changelog

## 0.3.0 (verified on hardware)

- Replaced 64 KB contiguous `MapResponse` buffer and growing long-poll `lp.msg` buffer with a chunk-fed streaming HTTP/2 + JSON SAX + `ml_map_stream` parser (~5.4 KB workspace), eliminating OOM reconnect loops and raising minimum free heap from 41 KB to 58 KB (`alloc_failures: 0`).
- Added `test_map_stream.c` host test covering 28 KB, 65 KB, and 130 KB fragmented MapResponses and oversized ignored fields.
- Redesigned the physical 320×240 CYD LVGL display in English with zero-overlap bounded cards (`LV_LABEL_LONG_DOT`), color-coded status pill, live Web URL footer, and fixed frozen rendering by registering `lv_tick_set_cb()`.
- Redesigned the web administration console into a responsive 5-view infrastructure dashboard (**Overview**, **Wi-Fi**, **Tailscale**, **Diagnostics**, **Settings**) with design tokens, dark blue-accented theme, desktop sidebar, collapsible tablet drawer, and mobile bottom tab bar.
- Added gzip-compressed static asset embedding (`scripts/embed_web.py` -> `ml_config_html_gz.h`), serving both login and dashboard with `Content-Encoding: gzip` to minimize flash and transfer size.
- Added lightweight SVG history charts for internal heap and Wi-Fi RSSI, skeleton loading, empty states, toasts, and centered confirmation modals.
- Added bounded, secret-redacted diagnostics log ring buffer (`GET /api/logs`), heap allocation failure tracking, fragmentation reporting, and downloadable redacted diagnostics export (`GET /api/diagnostics/export`).
- Enriched `/api/status`, `/api/monitor`, `/api/peers`, and `/api/wifi` with real verifiable firmware fields (differentiating registered, WireGuard-installed, control-online, and direct-path peers).
- Set a consistent first-boot default admin password (`microlink-admin`) with an in-app warning banner until changed.
- Replaced browser-native HTTP Basic prompt on `/` with a dedicated HTML login screen backed by `POST /api/login` and `POST /api/logout` (while keeping `Authorization: Basic` for CLI tooling).
- Translated project source strings, LVGL display labels, scripts, and documentation to English.

## 0.2.0 (development; partial validation)

- Added HTTP admin panel reusing the MicroLink server, with hashed auth, sessions, and brute-force lockout.
- Added SoftAP provisioning and captive DNS redirect for first boot, with Wi-Fi rollback.
- Converted display to read-only status viewer; configuration moved to the web console.
- Switched physical display profile to ST7789 after A/B comparison; kept SPI 20 MHz, synchronized DMA, and partial LVGL buffers.
- Fixed ESP-IDF 6 builds (PBKDF2 via HMAC and temp-sensor guards on classic ESP32).
- Added web console docs in `docs/WEB_ADMIN.md`.

## 0.1.0 (in development)

- Added ESP-IDF application for classic ESP32 and initial CYD profile.
- Added ILI9341/ST7789, XPT2046, and LVGL partial buffer dependencies.
- Added configuration overlays and 4 MB partition table.
- Added architecture, build, hardware, security, and readiness documentation.
