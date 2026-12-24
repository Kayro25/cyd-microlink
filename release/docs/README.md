# MicroLink-CYD

Fork experimental do [MicroLink](https://github.com/CamM2325/microlink) para avaliar o ESP32 clássico sem PSRAM e a placa ESP32-2432S028R (CYD). O núcleo de VPN permanece upstream; esta camada acrescenta configuração ESP-IDF, suporte de display/touch opcional e documentação de validação.

> **Estado:** protótipo de integração. Build e testes executados são listados em `RELEASE_READINESS.md`. A tela e o touch ainda precisam de validação na revisão física correta da CYD; o registro na tailnet exige rede e credenciais fornecidas pelo operador.

## O que já existe no upstream

MicroLink implementa o plano de controle, WireGuard sobre lwIP, STUN, DISCO, DERP, cache de peers e login por auth key ou URL interativa. O firmware MicroLink-CYD chama essas APIs em uma task separada. Recursos exclusivos do cliente oficial Tailscale não devem ser presumidos: consulte `UPSTREAM.md`.

## Build rápido (Linux)

Requer Python 3, Git, CMake, Ninja e toolchain ESP-IDF. O baseline deste fork usa ESP-IDF 6.1.0 e alvo `esp32`; consulte `BUILD.md` para setup reproduzível.

```sh
git clone --branch work/microlink-cyd <URL-do-fork-local>
cd MicroLink-CYD
./scripts/build.sh standard
```

O build não configura Wi-Fi automaticamente. Para o protótipo, configure `CONFIG_ML_WIFI_SSID` e `CONFIG_ML_WIFI_PASSWORD` pelo `idf.py menuconfig`; não versione `sdkconfig` com credenciais. A interface de provisionamento persistente ainda não foi implementada.

## Gravação

Não grave em placa que contenha firmware a preservar. Consulte `FLASHING.md`. Nenhuma gravação em hardware foi feita nesta etapa. O perfil padrão de display é ILI9341 e a rotação foi inicialmente ajustada para horizontal; confira o controlador e orientação da revisão antes de usar.

## Layout

- `components/microlink`: código original upstream.
- `main`: integração de inicialização, Wi-Fi e UI.
- `configs`: overlays Minimal, Standard e Development.
- `boards`: perfis e notas de variantes.
- `release`: artefatos gerados localmente, não versionados.

Licença MIT e avisos de terceiros originais foram preservados. Veja `UPSTREAM.md`, `SECURITY.md` e `CHANGELOG.md`.
