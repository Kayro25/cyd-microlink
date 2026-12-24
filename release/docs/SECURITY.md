# Segurança

O tráfego VPN permanece no WireGuard e o núcleo valida o plano de controle conforme implementação upstream. Não há chaves ou auth keys versionadas. Não registre segredos. Credenciais Wi-Fi ainda não têm fluxo de provisionamento/armazenamento implementado neste protótipo; NVS encryption e Flash Encryption não estão habilitados automaticamente. Não queime eFuses.

A ameaça física inclui leitura ou alteração da flash e acesso ao USB/UART. Não há Secure Boot, Flash Encryption ou proteção de debug habilitados. A tela não deve expor URL de login a terceiros; auth key é segredo de uso único/limitado conforme política da tailnet. O firmware não oferece execução remota arbitrária.

Limitações: ausência de provisionamento persistente seguro, confirmação UI de reset, atualização autenticada/rollback e teste de fuzzing. Não usar para dados sensíveis até esses pontos serem tratados e revisados.
