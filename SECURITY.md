# Security

VPN traffic remains encrypted by MicroLink's WireGuard tunnel. The web console requires username **`admin`** and stores the password as a PBKDF2-HMAC-SHA256 hash with an individual 16-byte salt (10,000 iterations) in NVS. Failed login attempts are rate-limited (5 failures trigger a 60-second lockout). Sessions use `HttpOnly; SameSite=Strict` cookies expiring after 10 minutes of inactivity.

On first boot with blank NVS, the firmware initializes the default password **`microlink-admin`** (overridable via `CONFIG_ML_CONFIG_HTTPD_PASSWORD`) and flags it in NVS so the dashboard warns the operator until changed. Wi-Fi, PPP, and Tailscale auth keys are never returned in plaintext by API endpoints.

Mutating endpoints require `Content-Type: application/json`, the `Host` header must match the local IP literal, and no CORS headers are sent. Log ring buffer entries and diagnostics exports redact common secret markers (`password`, `tskey-`, `auth_key`, `Bearer`, `Basic`, `ml_session=`).

Physical threats include flash extraction/modification and USB/UART access. Secure Boot, Flash Encryption, and NVS encryption are not enabled. The web console serves HTTP without TLS: during setup it relies on the SoftAP's WPA2 key; on the tailnet it relies on WireGuard. Avoid enabling `CONFIG_ML_CONFIG_HTTPD_ALLOW_LAN` on untrusted networks and never forward port 80 from the internet. Do not burn eFuses.
