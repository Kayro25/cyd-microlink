# Release Readiness

This document tracks validation status for MicroLink-CYD development builds. The web admin console reuses MicroLink's embedded HTTP server; the LVGL display is read-only.

| Criterion | Status | Evidence / Notes |
| --- | --- | --- |
| Upstream base & license | PASS | Base commit `ebfd26ac770422f84492756efc298a11363d0f30`; MIT notices preserved. |
| ESP-IDF build (classic ESP32, no PSRAM) | PASS | ESP-IDF 6.1.0; local `build-release` completes cleanly. |
| Flash partition layout | PASS | 4 MiB flash; OTA slots `0x1d0000` each; binary fits with >30% free. |
| Original Sinon full-flash backup | PASS | 4,194,304 bytes; SHA-256 `48d4521f6beb3f5955d9d84060e1cc1baebc7f26c30e009f0f338c58e2ef11a5`. |
| USB flashing & hash verification | PASS | `/dev/ttyUSB1`; `esptool` hash verified. |
| Physical boot & LVGL init | PASS | ST7789, 320x240, rotation 1, partial RGB565 buffers (3,840 B x2). |
| Display identification | PASS | Physical A/B confirmed ST7789 profile; ILI9341 clipped/banded. |
| Touchscreen input | UNTESTED | Unreliable on current panel; UI is read-only by design. |
| HTTP admin server & login flow | PASS | Dedicated login screen on `/`, session cookies, PBKDF2-HMAC-SHA256, 5-failure lockout, verified over SoftAP and LAN. |
| Tailscale registration, DERP & long-poll | PASS | Live CYD stays `CONNECTED` continuously using streaming `ml_map_stream` (~5.4 KB workspace), 27 DERP regions parsed, DERP region 9 TLS connected, 2 direct WireGuard peers verified (`alloc_failures: 0`, min heap `58,108 B`). |
| Peer table capacity warning | OBSERVED | 8 WireGuard slots configured; 10 peers reported in MapResponse (surfaced as alert in redesigned web console). |
| Host unit tests | PASS | 8/8 CTest targets passed with ASan/UBSan when built with `CJSON_DIR`. |
| Extended reboot/soak (20 cycles / 24h) | PENDING | Not yet executed. |
| HTTPS / TLS on web console | NOT IMPLEMENTED | Uses HTTP; rely on SoftAP WPA2 or WireGuard tunnel. |

## Security Notes

- First-boot default admin password is `microlink-admin` (hashed with PBKDF2-HMAC-SHA256 + 16-byte salt in NVS); the dashboard displays a warning banner until changed.
- `CONFIG_ML_CONFIG_HTTPD_ALLOW_LAN` defaults to `n` upstream and is enabled in this local CYD build on request.
- Diagnostics ring buffer and `/api/diagnostics/export` redact secret patterns (`password`, `tskey-`, `auth_key`, `Bearer`, `Basic`, `ml_session=`).

## Web Admin Redesign Validation (2026-12-24)

See `PERFORMANCE.md` for before/after binary size and live heap measurements. Screenshots and flow tests are captured after flashing the redesigned build.
