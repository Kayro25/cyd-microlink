# Performance and Memory

## Release Build Notes

- Target: classic ESP32 without PSRAM; 4 MiB flash.
- OTA slot size: `0x1d0000` (1,900,544 bytes).
- LVGL: explicit RGB565 format; two partial DMA buffers of 320 x 6 x 2 = 3,840 bytes each (7,680 bytes total).
- No full 153,600-byte RGB565 framebuffer.
- Web admin console assets are gzip-compressed at build time (`scripts/embed_web.py`): `login.html` compresses from 7,185 B to 2,886 B (40.2%), and `app.html` compresses from 80,419 B to 18,999 B (23.6%) — 21,885 B total in flash with zero runtime heap allocation.
- Diagnostics log ring buffer is bounded at 32 entries (~3.8 KB static BSS), zero dynamic allocation, with in-place secret redaction.

## Hardware Measurements (2026-12-24, CYD ESP32-D0WD-V3)

### Before Redesign (single-page HTML, uncompressed)
- App binary: 1,272,304 bytes
- Live Tailscale connected + LVGL + Web Admin:
  - Internal free heap: 87,068 bytes
  - Minimum free heap watermark: 45,188 bytes
  - Largest free block: 38,912 bytes
  - `vpn_stack_free`: 2,472 bytes

### After Redesign + Streaming MapResponse Parser + Live CYD UI (2026-12-24)
- App binary: 1,281,728 bytes (33% free in `0x1d0000` OTA slot)
- Web asset flash footprint: 21,920 bytes gzipped (`-3,683 B` vs old uncompressed HTML)
- Streaming MapResponse workspace: 5,448 bytes (eliminates 64 KB `h2_recv` and growing `lp.msg` buffers)
- Live Tailscale `CONNECTED` + DERP region 9 + 2 direct WireGuard peers (`desktop-u62h3v7`, `poco-x6-5g`) + LVGL + Web Admin:
  - Internal free heap: 81,336–82,332 B steady-state (0 B drift between 20 s and 30 s)
  - Minimum free heap watermark: **58,108 B** (`+41%` vs 41,152 B before streaming parser)
  - Largest free block: 38,912 B
  - Non-PSRAM allocation failures: **0**
  - Fragmentation ratio: ~53%
  - `vpn_stack_free`: 2,468 bytes
