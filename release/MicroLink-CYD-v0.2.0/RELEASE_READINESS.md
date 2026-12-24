# Prontidão da release 0.2.0

Esta é uma release de desenvolvimento com validação parcial, não uma versão pronta para uso em produção. A interface web usa o servidor HTTP já integrado ao MicroLink. O touchscreen é somente informativo; não configura Wi-Fi ou VPN.

| Critério | Estado | Evidência/pendência |
|---|---|---|
| Base upstream e licença | PASSOU | Commit-base `ebfd26ac770422f84492756efc298a11363d0f30`; avisos MIT preservados |
| Build ESP-IDF para ESP32 sem PSRAM | PASSOU | ESP-IDF 6.1; compilação local concluída |
| Tamanho no layout de flash | PASSOU | Flash 4 MiB; slots OTA de 0x1d0000; imagem menor que cada slot |
| Backup integral do Sinon | PASSOU | 4.194.304 bytes; SHA-256 `48d4521f6beb3f5955d9d84060e1cc1baebc7f26c30e009f0f338c58e2ef11a5` |
| Gravação no CYD | PASSOU | `/dev/ttyUSB1`; verificação de hash do esptool concluída |
| Boot físico e inicialização LVGL | PASSOU | Log serial: perfil ST7789, 320×240, rotação 1 e buffers parciais RGB565 de 3.840 bytes ×2; sem panic no trecho capturado |
| Identificação do painel | PASSOU | A/B físico anterior: ST7789 produziu grade correta; ILI9341 apresentou corte/faixas |
| Touchscreen | NÃO TESTADO | Driver não responde de forma confiável; não é necessário para configurar o dispositivo e a UI passou a ser somente leitura |
| Servidor HTTP | PASSOU | Log serial confirmou servidor na porta 80 |
| Restrição de acesso LAN padrão | PASSOU | Requisição HTTP a partir da LAN retornou 403, pois `ALLOW_LAN=n` |
| SoftAP e captive portal | NÃO TESTADO | O aparelho iniciou com perfil Wi-Fi persistido; não foi apagado NVS para forçar primeiro boot |
| Painel autenticado pela tailnet | BLOQUEADO | MapResponse não parseia, não há IP Tailscale; entrada TCP ao IP WireGuard ainda não foi demonstrada |
| Wi-Fi/SoftAP | PASSOU (parcial) | Build de teste anterior associou à rede com RSSI aproximado −53 dBm. Build de release iniciou SoftAP por não encontrar perfil NVS; DHCP do AP, senha, captive portal e formulário ainda não foram testados com cliente |
| Registro e peers Tailscale | FALHOU | MapResponse de 28.004 bytes falhou no parser em offsets variáveis, com 96–98 KiB livres e bloco contíguo de 48 KiB |
| Comunicação TCP/UDP com peers | BLOQUEADO | Sem tailnet funcional/peer alcançável |
| DERP e conexão direta | NÃO TESTADO | Sem netmap parseado |
| Heap/stack | PASSOU (parcial) | Build release em setup: heap livre 170.860 B, mínimo desde boot 166.272 B e maior bloco 110.592 B; task LVGL reportou 4.960 B livres de stack na inicialização. Em tentativa de VPN anterior: 96–98 KiB livres e bloco 48 KiB no erro de parse. CPU e carga web/VPN não medidas em soak |
| Testes host | PASSOU | 7/7 testes CTest passaram; o teste `test_filter` não foi gerado pela configuração host atual |
| Persistência e rollback Wi-Fi | NÃO TESTADO | Código compilado; ainda sem teste pelo painel |
| 20 ciclos de conexão/reboot e soak 24 h | NÃO TESTADO | Não realizados |
| HTTPS local/OTA autenticada | NÃO TESTADO | O painel usa HTTP; OTA opcional não está habilitada no perfil desta placa |
| Senhas/chaves ausentes da imagem de release | PASSOU | A imagem final foi recompilada com SSID, senha Wi-Fi e auth key vazios; verificação binária não encontrou os valores de teste |

## Limitações conhecidas

- O firmware recebe a resposta de controle, mas o parser cJSON falha antes de extrair identidade, IP e peers. A causa ainda não foi identificada; o offset de falha muda entre respostas, então não se atribui isso a um único campo sem evidência.
- O servidor HTTP é iniciado e a ACL local rejeita corretamente a LAN quando desabilitada. Como não há IP tailnet, não foi possível comprovar que sockets TCP convencionais do ESP-IDF aceitam tráfego recebido pelo túnel WireGuard do MicroLink.
- O painel existente cobre estado, monitoramento de tarefas, Wi-Fi, peers/allowlist e opções do MicroLink. Cadastro de serviços favoritos, diagnósticos TCP/UDP, QR de login e controle completo de display/OTA não foram entregues nesta versão.
- O SoftAP usa senha aleatória por dispositivo e WPA2. O portal e o login administrativo ainda precisam de validação real em primeiro boot. O painel não deve ser exposto à internet.
- Não foram coletadas métricas de CPU, latência tailnet, vazamento progressivo ou estabilidade prolongada.
