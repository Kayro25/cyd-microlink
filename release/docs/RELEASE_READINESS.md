# Prontidão da release 0.1.0

| Critério | Estado | Evidência/pendência |
|---|---|---|
| Auditoria e base upstream | PASSOU | Base `ebfd26ac770422f84492756efc298a11363d0f30`, remote `upstream` |
| Testes host upstream | PASSOU | 7 testes passaram; packet-filter foi ignorado pelo ambiente |
| Build upstream ESP32, sem PSRAM | PASSOU | App 999.136 bytes; baseline de compilação, sem runtime |
| Build fork ESP32 | PASSOU | ESP-IDF 6.1.0; `microlink_cyd.bin` 0x123f30 (1.195.824 bytes) |
| Binário cabe em partições 4 MB | PASSOU | Slot menor 0x1d0000; 0xac0d0 bytes (37%) livres |
| Boot e display no CYD | NÃO TESTADO | Sem gravação; variante física não confirmada |
| Touch e calibração | NÃO TESTADO | Sem gravação/hardware |
| Wi-Fi e tailnet real | BLOQUEADO | Nenhuma credencial de teste fornecida; não usar credenciais pessoais |
| DERP/DISCO/STUN e peers | NÃO TESTADO | Requer rede/tailnet de integração e execução física |
| Heap/stack/fragmentação sob carga | NÃO TESTADO | Baseline runtime não obtido |
| 20 ciclos e soak 24 h | NÃO TESTADO | Execução física pendente |
| Artefatos USB e hashes | PASSOU | `release/flash-all.bin`, bootloader, tabela, app e SHA-256 gerados |
| OTA seguro/rollback | NÃO TESTADO | Layout dual OTA reservado; rollback e update autenticado precisam validação |

Build upstream clássico sem PSRAM mediu 999.136 bytes. O fork compilou com 1.195.824 bytes no app e 704.720 bytes livres no menor slot. O mapa/linker reporta 71.851 bytes de DRAM estática utilizada (39,75% da região reportada), antes de heap dinâmico e stacks; isso não é benchmark de runtime. A placa serial previamente identificada contém Sinon; não foi gravada.
