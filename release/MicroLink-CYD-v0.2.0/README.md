# MicroLink-CYD

Fork experimental do [MicroLink](https://github.com/CamM2325/microlink) para avaliar o ESP32 clássico sem PSRAM e a placa ESP32-2432S028R (CYD). O núcleo de VPN permanece upstream; esta camada acrescenta configuração ESP-IDF, suporte de display/touch opcional e documentação de validação.

> **Estado:** release de desenvolvimento 0.2.0, parcialmente validada. Build e resultados físicos estão em `RELEASE_READINESS.md`. O touchscreen mostra estado e métricas; toda configuração é feita pelo painel web. A conexão Tailscale ainda falha ao analisar o MapResponse.

## O que já existe no upstream

MicroLink implementa o plano de controle, WireGuard sobre lwIP, STUN, DISCO, DERP, cache de peers e login por auth key ou URL interativa. O firmware MicroLink-CYD chama essas APIs em uma task separada. Recursos exclusivos do cliente oficial Tailscale não devem ser presumidos: consulte `UPSTREAM.md`.

## Build rápido (Linux)

Requer Python 3, Git, CMake, Ninja e toolchain ESP-IDF. O baseline deste fork usa ESP-IDF 6.1.0 e alvo `esp32`; consulte `BUILD.md` para setup reproduzível.

```sh
git clone --branch work/microlink-cyd <URL-do-fork-local>
cd MicroLink-CYD
./scripts/build.sh standard
```

Sem uma rede persistida válida, o firmware abre um SoftAP de configuração com senha aleatória por dispositivo e portal em `http://192.168.4.1/`. O painel atualiza Wi-Fi, estado, peers/allowlist e opções do MicroLink. A autenticação inicial exige a senha administrativa emitida no console serial; troque-a no painel. As credenciais ficam no NVS e não são retornadas pela API. O perfil compilado para release deve manter vazios os campos de credenciais em Kconfig.

## Gravação

Consulte `FLASHING.md`. A CYD ligada em `/dev/ttyUSB1` já recebeu a build de teste; o backup integral do firmware Sinon está em `recovery-backups/` e não deve ser distribuído. O perfil validado por comparação física usa ST7789, SPI 20 MHz e LVGL parcial, 320×240. O touch segue sem validação e não participa da interface.

## Layout

- `components/microlink`: código original upstream.
- `main`: integração de inicialização, Wi-Fi e UI.
- `configs`: overlays Minimal, Standard e Development.
- `boards`: perfis e notas de variantes.
- `release`: artefatos gerados localmente, não versionados.

Licença MIT e avisos de terceiros originais foram preservados. Veja `UPSTREAM.md`, `SECURITY.md` e `CHANGELOG.md`.
