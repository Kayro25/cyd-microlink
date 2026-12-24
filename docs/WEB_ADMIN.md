# Web Administration Console

## Current Architecture

The web admin console reuses the `esp_http_server` instance embedded inside the MicroLink component. The LVGL UI receives asynchronous snapshots over a queue and is strictly read-only — it does not configure Wi-Fi, Tailscale, or device options.

The frontend consists of lightweight, zero-dependency HTML, CSS, and vanilla JavaScript stored in `components/microlink/web/login.html` and `components/microlink/web/app.html`. Running `python3 scripts/embed_web.py` compresses both assets with gzip level 9 into `components/microlink/src/ml_config_html_gz.h` and the server delivers them with `Content-Encoding: gzip`, minimizing flash footprint and transfer size with zero runtime heap overhead.

## Views

- **Overview:** Device status, Tailscale IP, Wi-Fi connection, uptime, internal heap/min watermark/largest block, differentiated peer counts (registered, online, direct), lightweight SVG history charts for heap and RSSI, contextual alerts, and subsystem status.
- **Wi-Fi:** Active interface status and signal strength, nearby network scanner (sorted by RSSI), saved network priority ordering, add/remove controls, and confirmation modals before persisting changes or restarting.
- **Tailscale:** Verifiable peer table (hostname, IP, state badge, direct path/RTT, DERP region, last DISCO pong age, allowlist state), honest summary counters (registered vs WG installed vs control online vs direct path), DISCO allowlist management, and WireGuard/Coordinator/DERP/DISCO diagnostics. Active ping/probe tests are truthfully marked unsupported (`probe_supported: false`).
- **Diagnostics:** Internal heap, fragmentation ratio, PSRAM availability, allocation failure counter (`heap_caps_register_failed_alloc_callback`), task stack high-water marks, bounded redacted log ring buffer viewer (severity/category/search filters, pause/resume), and downloadable redacted JSON diagnostics export (`/api/diagnostics/export`).
- **Settings:** Tailscale node configuration, optional Cellular/PPP section, diagnostic log flags, admin password update (12–64 printable ASCII characters), and device restart confirmation.

## Provisioning & Networking

When no Wi-Fi profile is stored in NVS, the firmware brings up a WPA2 SoftAP named `MicroLink-CYD-<MAC suffix>` with a random 16-character password logged to serial and a DNS redirect to `192.168.4.1`. The HTTP server serves the SoftAP only while provisioning mode is active. Once the station receives an IP, the SoftAP is disabled. An invalid network profile rolls back to the previous NVS profile after five failed association attempts.

## Endpoints

| Method | Path | Auth | Purpose |
| --- | --- | --- | --- |
| `GET` | `/` | Optional | Serves login screen when unauthenticated; dashboard when authenticated. |
| `POST` | `/api/login` | Public | Verifies credentials, applies 5-failure/60s lockout, issues `ml_session` cookie. |
| `POST` | `/api/logout` | Required | Clears active session cookie. |
| `GET` | `/api/status` | Required | Summary status, peer breakdown, Wi-Fi state, heap, default-password flag. |
| `GET` | `/api/monitor` | Required | Heap/fragmentation, alloc failures, RSSI, task watermarks, subsystem states. |
| `GET`/`POST` | `/api/wifi` | Required | Read active Wi-Fi + saved list; replace saved priority list. |
| `GET` | `/api/wifi/scan` | Required | Active scan for nearby 2.4 GHz access points. |
| `GET` | `/api/peers` | Required | Peer table with verifiable WireGuard/DISCO/control-plane fields. |
| `GET`/`POST`/`DELETE` | `/api/peers/allowed` | Required | Manage DISCO probe allowlist. |
| `GET`/`POST` | `/api/settings` | Required | Read (masked) and update node settings. |
| `GET` | `/api/logs` | Required | Incremental redacted ring buffer (`?since=<seq>`). |
| `GET` | `/api/diagnostics/export` | Required | Redacted JSON diagnostics download. |
| `POST` | `/api/admin-password` | Required | Update admin password (12–64 printable ASCII) and invalidate session. |
| `POST` | `/api/restart` | Required | Restart the device. |

## Access & Security

- Setup mode permits HTTP on the SoftAP local address `192.168.4.1`.
- Tailnet mode permits HTTP on the device's own assigned Tailscale IPv4 address.
- `CONFIG_ML_CONFIG_HTTPD_ALLOW_LAN` enables access on the Wi-Fi station / Ethernet local IPv4 address (disabled in upstream defaults; enabled in this local CYD configuration by request).
- Authentication uses username **`admin`**, default first-boot password **`microlink-admin`** (overridable via `CONFIG_ML_CONFIG_HTTPD_PASSWORD`), PBKDF2-HMAC-SHA256 with individual 16-byte salt and 10,000 iterations, and 60-second lockout after 5 failed attempts.
- Sessions use `HttpOnly; SameSite=Strict` cookies with a 10-minute sliding idle timeout. `Authorization: Basic` remains supported for CLI automation (e.g. `tools/ml_ota.py`).
- Mutating requests require `Content-Type: application/json`; the `Host` header must match the local IP literal; no CORS headers are sent.
- Transport is HTTP without TLS. Do not enable LAN access on untrusted networks and never forward port 80 from the internet.
