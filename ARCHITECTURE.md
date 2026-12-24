# Architecture

This fork keeps the `components/microlink` component largely intact and drives it through its public API. `app_main` initializes NVS, netif, event loops, and Wi-Fi. The VPN task waits for an IP address and starts the core; core callbacks send state events through a queue. `cyd_ui` runs LVGL in its own task and receives snapshots through a length-1 queue. Display/touch use SPI with partial RGB565 buffers (two 6-line DMA buffers; 3,840 bytes each, 7,680 bytes total, plus LVGL objects and task stacks).

Current separation: `app_main.c` handles bootstrap, Wi-Fi provisioning, and SoftAP DNS redirect; `cyd_ui.c` handles display drivers and rendering; `components/microlink/src/ml_config_httpd.c` serves the gzip-compressed web admin console and REST API.

Standard CYD boards typically use ILI9341 and XPT2046, though hardware revisions vary. Pin assignments are centralized in the board profile; controller selection and rotation are configurable. Confirm your board markings and flex cable before flashing.
