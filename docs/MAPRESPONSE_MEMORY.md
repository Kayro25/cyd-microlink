# MapResponse and Long-Poll Memory Diagnostics

## Hardware Test Result

Hardware: ESP32-D0WD-V3, 4 MiB flash, CYD 320x240 without PSRAM, `/dev/ttyUSB1`. Tests used an isolated tailnet with the LVGL + web admin profile. Credentials and peer hostnames are omitted from this document.

The initial MapResponse arrived intact and was validated: 28,024 bytes, four fields consumed, 9 peers, and 27 DERP regions. The per-field parser uses a zero-allocation structural scanner and a temporary arena inside the receive buffer. Peak arena usage was 37,504 bytes with 13,350 bytes of fallback; receive + parse took roughly 2.45 s.

## Root Causes Identified

1. **cJSON on initial MapResponse:** Upstream hooks allocated many small nodes on the default heap. With LVGL and HTTP active, the largest byte-addressable block dropped below the smallest observed cJSON node allocation (40 bytes). Per-field parsing eliminated this failure without expanding the receive buffer.
2. **Stream reassembly after DERP:** During long poll, growing the message buffer from 16 KiB to 32 KiB failed under heap fragmentation when TLS was active (largest default block dropped below the required contiguous size). Pre-reserving 64 KiB before DERP caused `mbedtls_ssl_setup` to fail with OOM.

The HTTP/2 reader now stops after each complete stream-5 message and leaves trailing frames pending, avoiding unnecessary accumulation within a single pass.

## Recorded Instrumentation

- `heap_caps_get_free_size()` and largest free block for internal and default heaps on failure paths.
- Pending H2 bytes, message capacity, and buffer size on reassembly errors.
- Per-field arena and fallback byte counts.
- Coordination task stack high-water mark.
- MapResponse size, peer count, DERP region count, and parse duration.
- Periodic internal free heap, minimum free heap since boot, and largest free block.

## Host Tests

With `managed_components/espressif__cjson/cJSON` passed as `CJSON_DIR`, the host suite compiled with ASan/UBSan and passed **8/8**: `wg_filter`, `wg_roaming`, `noise_aead`, `at_validate`, `crypto_kat_O2`, `crypto_kat_Os`, `nat66`, and `packet_filter`.

## Minimal Profile Comparison (28 s CYD run)

A standalone `minimal_project/` without LVGL dependencies compiled to 1,005,469 bytes (app `0x0f5810`, 47% free in slot). After DERP handshake it reported 94,652 bytes free byte-addressable heap, 90,112 bytes largest block, and 5,772 bytes free stack watermark on the state callback.

A later full-profile run on 2026-12-24 with the redesigned firmware achieved full Tailscale registration, DERP region 9 TLS connection, and a direct WireGuard handshake (`wg_idx=0`).
