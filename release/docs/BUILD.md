# Build

Ambiente usado na auditoria: ESP-IDF 6.1.0, Python virtualenv do ESP-IDF, Xtensa ESP32 toolchain 15.2.0. Dependências de componentes estão fixadas em `main/idf_component.yml` e `dependencies.lock`.

Instale a versão compatível do ESP-IDF e ferramentas conforme o guia oficial, exporte o ambiente e execute `./scripts/build.sh standard`. Overlays disponíveis: `minimal`, `standard` e `development`. O primeiro build baixa componentes do registry; builds posteriores usam o lock.

Windows: `scripts/build.ps1 standard` dentro do ESP-IDF PowerShell. Linux: `scripts/build.sh standard`. O script gera arquivos em `build/`; `scripts/package.sh` reúne imagem, bootloader, partições e hashes. Não inclua `sdkconfig` pessoal ou credenciais ao compartilhar artefatos.
