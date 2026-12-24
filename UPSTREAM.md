# Upstream Audit

Base repository: `https://github.com/CamM2325/microlink`; local remote `upstream`; initial base commit `ebfd26ac770422f84492756efc298a11363d0f30` (branch `main`). The MIT license and third-party notices are preserved; WireGuard and cryptographic libraries retain their own notices in the repository.

The core implements registration/auth key/interactive login, Noise control plane, netmap and peers, WireGuard/lwIP, STUN/DISCO NAT traversal, and DERP relay. Documented upstream limitations include features absent from the official Tailscale client, such as Tailscale SSH, Taildrop, MagicDNS/TLS certificate services, and configurable address/route limits. Headscale support depends on protocol/configuration compatibility.

The default upstream profile targets ESP32-S3 with PSRAM and generous buffers. Classic ESP32 CYD boards without PSRAM require bounded buffers and real hardware measurement; this fork does not weaken cryptographic parameters.
