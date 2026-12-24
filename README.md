# MicroLink-CYD

**MicroLink-CYD** turns an affordable **ESP32-2432S028R ("Cheap Yellow Display" / CYD)** board — classic ESP32 with **no PSRAM** and 4 MiB flash — into a dedicated, always-on **Tailscale mesh status display and web-managed gateway node**.

It is a fork of **[MicroLink](https://github.com/CamM2325/microlink)** by `CamM2325` (`upstream` commit `ebfd26ac770422f84492756efc298a11363d0f30`), preserving the upstream MIT license, WireGuard cryptography, and core networking engine while engineering around the tight RAM constraints of a classic ESP32.

---

## Why This Project Exists & How It Was Conceived

The original MicroLink targets ESP32-S3 boards equipped with PSRAM, giving plenty of contiguous memory for large Tailscale `MapResponse` payloads (tens of kilobytes) and TLS buffers.

MicroLink-CYD started as an experiment to answer a practical question: **can a classic ESP32 without PSRAM simultaneously drive an LVGL 320×240 LCD, serve a modern web administration console, hold a Tailscale DERP TLS session, and maintain direct WireGuard tunnels?**

Along the way, several real hardware and memory hurdles were diagnosed and solved on physical CYD hardware:

1. **Display controller identification (A/B DMA test):** Although most CYD boards ship with ILI9341, this revision behaves as **ST7789** (`swap_xy=true`, SPI 20 MHz, 320×240).
2. **RGB565 byte-order & DMA synchronization:** Added explicit pixel byte-swapping before DMA transfer, moved `lv_display_flush_ready()` to the SPI DMA completion callback, and switched to two 6-line partial RGB565 buffers (7,680 B total instead of a 153 KB framebuffer).
3. **LVGL 9 live rendering fix:** Registered `lv_tick_set_cb()` against `esp_timer_get_time()` so the physical screen refreshes continuously instead of freezing on frame #1.
4. **Solving the 64 KB `MapResponse` & long-poll OOM:** On a classic ESP32 with DERP TLS + LVGL + HTTP active, the largest contiguous byte-addressable block dropped to ~10.7 KB, causing `cJSON` DOM parsing and `lp_reserve()` buffer doubling to fail in an infinite reconnect loop. We replaced both paths with a **chunk-fed streaming HTTP/2 + JSON SAX + `ml_map_stream` parser** requiring only **~5.4 KB** of workspace — working cleanly with 28 KB, 65 KB, and 130 KB+ tailnet maps and driving `alloc_failures` down to **0** while raising the minimum free heap watermark by **+41%** (41 KB → 58 KB).
5. **Redesigned, gzip-compressed web console:** Replaced the original single-page HTTP Basic prompt with a responsive 5-view dark infrastructure dashboard (**Overview**, **Wi-Fi**, **Tailscale**, **Diagnostics**, **Settings**) compressed with gzip level 9 (**21.9 KB** total in flash, zero CDN, zero external frameworks) and backed by a bounded secret-redacted log ring buffer.

---

## What It Is For

- **At-a-glance tailnet monitor:** Shows Tailscale state, VPN IP, peer count, Wi-Fi IP/RSSI, internal heap/min watermark, uptime, and the web admin URL right on your desk.
- **Headless / mobile-friendly management:** Provision Wi-Fi via SoftAP captive portal on first boot, inspect verifiable peer state (registered vs WG installed vs control online vs direct path + RTT), tune Tailscale options, view redacted live logs, and export diagnostics from any desktop or phone browser.
- **Embedded Tailscale reference:** Demonstrates running WireGuard + Tailscale control plane + DERP TLS + LVGL + HTTP server concurrently on a 4 MiB classic ESP32 with no external RAM.

---

## Credit to Original MicroLink

This fork builds directly on **[CamM2325/microlink](https://github.com/CamM2325/microlink)** (MIT License).

Original MicroLink implements:
- Tailscale Noise IK control-plane protocol (auth key and interactive login)
- Netmap parsing, peer table management, and WireGuard over lwIP
- NAT traversal via STUN and DISCO probes
- DERP TLS relay fallback and direct-path roaming
- NVS-backed peer/key caching, packet filtering, and embedded HTTP config server

Features present in the official Tailscale Go client (such as Tailscale SSH, Taildrop, MagicDNS HTTPS certs, and arbitrary route features) should **not** be assumed. See `UPSTREAM.md` for details.

---

## Installation & Quick Start

### 1. Prerequisites
- **Hardware:** ESP32-2432S028R (CYD, ST7789-compatible revision, 4 MiB flash) + USB cable.
- **Software:** Python 3, Git, CMake, Ninja, and **ESP-IDF 6.1.0** (target `esp32`).

> **Tip:** Always back up your board's existing flash before overwriting it (e.g., `esptool --chip esp32 -p /dev/ttyUSB1 read-flash 0 0x400000 backup.bin`).

### 2. Clone & activate ESP-IDF
```sh
git clone -b work/microlink-cyd https://github.com/Kayro25/MicroLink-CYD.git
cd MicroLink-CYD
. /path/to/esp-idf/export.sh
```

### 3. Build web assets & firmware
If you modify files in `components/microlink/web/`, regenerate the gzipped C header first:
```sh
python3 scripts/embed_web.py
./scripts/build.sh standard
```
*(On Windows PowerShell, run `scripts/build.ps1 standard`. If `idf.py` lacks execute permissions on Linux, call `python "$IDF_PATH/tools/idf.py" -DIDF_TARGET=esp32 build`.)*

### 4. Flash to the CYD
Replace `/dev/ttyUSB1` with your serial port:
```sh
python "$IDF_PATH/tools/idf.py" -p /dev/ttyUSB1 flash monitor
```
*(Or flash `build/microlink_cyd.bin` directly to offset `0x20000` with `esptool` if bootloader/partition table are already in place.)*

### 5. First-boot provisioning
1. With no saved Wi-Fi profile in NVS, the CYD starts a WPA2 setup SoftAP named **`MicroLink-CYD-<MAC suffix>`**.
2. Read the random 16-character Wi-Fi password printed on the serial console:
   ```text
   Setup AP MicroLink-CYD-XXXX, password XXXXXXXXXXXXXXXX, admin user admin; open http://192.168.4.1/
   ```
3. Connect to the SoftAP and open **`http://192.168.4.1/`**.
4. Sign in to the web console with the default first-boot credentials:
   - **Username:** `admin`
   - **Password:** `microlink-admin` *(change immediately in **Settings → Admin password**)*
5. Go to **Wi-Fi**, scan/select your network, enter its password, click **Add**, then **Save & restart**.
6. Go to **Settings**, paste your Tailscale auth key (`tskey-auth-...`), optionally set a hostname, save, and restart.
7. Once connected, the CYD physical screen updates live with your **Tailscale IP**, **Wi-Fi IP & RSSI**, **peer count**, **heap**, **uptime**, and the **Web UI URL**.

> **Security note:** `CONFIG_ML_CONFIG_HTTPD_ALLOW_LAN` is enabled in this local CYD configuration so you can open `http://<lan-ip>/` directly on your home Wi-Fi. The console uses HTTP without TLS — keep LAN access restricted to trusted networks and **never** forward port 80 from the internet.

---

## Web Console Overview

- **Overview:** Device KPIs, contextual alerts (default password warning, full peer table, low heap, allocation failures), lightweight SVG heap & RSSI history charts, and subsystem status.
- **Wi-Fi:** Active interface status, signal bars, 2.4 GHz scanner, priority reordering, and confirmation dialogs before dropping connections.
- **Tailscale:** Honest breakdown of registered vs WireGuard-installed vs control-online vs direct-path peers, live RTT & DERP region, DISCO allowlist management, and subsystem diagnostics.
- **Diagnostics:** Internal heap, fragmentation ratio, PSRAM check, non-PSRAM allocation failure counter, task stack watermarks, live secret-redacted log viewer (bounded 32-entry ring buffer), and JSON diagnostics export.
- **Settings:** Node/Tailscale parameters, optional Cellular/PPP section, debug log flags, admin password change, and device restart confirmation.

---

## Repository Layout

- `components/microlink`: Core MicroLink networking, WireGuard, streaming parser (`ml_json_stream`, `ml_map_stream`), and embedded HTTP config server.
- `components/microlink/web`: Readable source HTML/CSS/JS for `login.html` and `app.html` (compressed to `src/ml_config_html_gz.h` via `scripts/embed_web.py`).
- `main`: ESP32 boot, SoftAP provisioning, captive DNS redirect, and 320×240 LVGL display UI (`cyd_ui.c`).
- `configs`: `minimal`, `standard`, and `development` sdkconfig overlays.
- `boards`: CYD hardware pin profiles.
- `docs`: Technical documentation (`WEB_ADMIN.md`, `DISPLAY_DIAGNOSTIC.md`, `MAPRESPONSE_MEMORY.md`, `ARCHITECTURE.md`, `LARGE_TAILNET.md`, `TAILSCALE_REFERENCE.md`).
- `test/host`: Host unit tests including `test_json_stream.c` and `test_map_stream.c`.
- `minimal_project`: Standalone non-LVGL minimal build used for memory benchmarking.

## License

MIT License — original upstream copyright and third-party notices (including WireGuard and cryptographic libraries) are preserved.
