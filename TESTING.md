# Testing

Upstream host unit tests: `cmake -S test/host -B build-host ...`, followed by `cmake --build` and `ctest --output-on-failure`. See `RELEASE_READINESS.md` for details and recorded results.

Extended hardware soak tests (20 reconnect/reboot cycles, 24h soak, touch calibration) remain open. Do not treat host compilation alone as full WireGuard integration validation. Integration tests must use an isolated tailnet/headscale instance and authorized temporary credentials.
