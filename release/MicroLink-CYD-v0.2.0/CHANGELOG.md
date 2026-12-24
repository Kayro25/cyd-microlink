# Changelog

## 0.2.0 (desenvolvimento; validação parcial)

- Adicionado painel HTTP administrativo reaproveitando o servidor MicroLink, com autenticação hash, sessões e bloqueio de tentativas.
- Adicionado provisionamento SoftAP e redirecionamento DNS/captive para primeiro boot, com rollback de Wi-Fi planejado.
- Touchscreen alterado para visor de estado; configuração ocorre pelo painel web.
- Perfil de display físico alterado para ST7789 após comparação A/B; mantidos SPI 20 MHz, DMA sincronizado e buffers LVGL parciais.
- Corrigidos builds ESP-IDF 6 (PBKDF2 via HMAC e APIs de sensor indisponíveis no ESP32 clássico).
- Gravado e iniciado no CYD. VPN ainda bloqueada por falha de parsing do MapResponse; veja `RELEASE_READINESS.md`.
- Adicionada documentação do painel em `docs/WEB_ADMIN.md`.

## 0.1.0 (em desenvolvimento)

- Adicionada aplicação ESP-IDF para ESP32 clássico e perfil CYD inicial.
- Adicionados drivers ILI9341/ST7789, XPT2046 e UI LVGL parcial como dependências fixadas.
- Adicionados overlays de configuração e partições 4 MB.
- Documentação de arquitetura, build, hardware, segurança e prontidão.
- VPN permanece baseada no componente MicroLink upstream; validação física e registro real pendentes.
