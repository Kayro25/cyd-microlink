# CYD Display Diagnostic

## Investigation Summary

Observed hardware: ESP32-D0WD-V3 rev. 3.1, 4 MiB Boya flash, board labeled ESP32-2432S028R. The original Sinon full-flash backup is preserved at `recovery-backups/sinon_esp32_fullflash.bin` (SHA-256: `48d4521f6beb3f5955d9d84060e1cc1baebc7f26c30e009f0f338c58e2ef11a5`).

The physical profile uses ST7789 at 320x240, SPI2 on GPIOs 14/13/12, CS GPIO 15, DC GPIO 2, and backlight GPIO 21. Panel reset follows the board EN line. XPT2046 is wired to SPI3 on GPIOs 25/32/39, CS GPIO 33, IRQ GPIO 36; touch reading remains unreliable and is not used by the UI.

## Root Causes Found

1. The initial driver selected ILI9341 even though the installed panel behaves as ST7789. The active profile uses ST7789, `swap_xy=true`, mirroring for rotation 1, and logical size 320x240.
2. LVGL produces little-endian RGB565 pixels while the SPI LCD stream expects MSB-first byte order. The flush callback now byte-swaps each pixel prior to DMA transfer.
3. The initial implementation marked the LVGL buffer ready immediately upon queueing SPI. The flush callback now calls `lv_display_flush_ready()` inside the DMA completion callback.
4. Diagnostic mode previously tried to update missing status labels and triggered `LoadProhibited`. Diagnostic mode now skips VPN snapshots.

## A/B Verification

An A/B direct-DMA test compared ILI9341 vs ST7789 at 20 MHz SPI with identical pins, logical orientation, and RGB565 test pattern. ILI9341 produced mirrored/clipped bands; ST7789 rendered the grid and color squares correctly.

## Remaining Validation Items

- Confirm red/green/blue/white channel ordering on the LVGL UI (enable BGR ordering if red and blue appear swapped).
- Touch input remains optional and unused for configuration.
- Perform repeated reboot cycles after final visual verification.
