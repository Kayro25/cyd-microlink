# Hardware

Primary target: classic ESP32 without PSRAM. Initial ESP32-2432S028R profile: LCD SPI SCLK/MOSI/MISO/CS/DC/BL = 14/13/12/15/2/21; XPT2046 SCLK/MOSI/MISO/CS/IRQ = 25/32/39/33/36. Physical display verified as ST7789-compatible, 320x240.

These pins and controllers are not universal across CYD revisions. Confirm markings, schematic, or electrical continuity before connecting drivers to the same bus. PWM backlight, touch calibration, SD slot, and RGB LED are not used in this version.

On the audited host machine, the CH340 USB-serial adapter enumerates at `/dev/ttyUSB1` with an ESP32-D0WD-V3 (rev. 3.1, 4 MiB Boya flash).
