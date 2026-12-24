# Segurança

O tráfego VPN permanece no WireGuard do MicroLink. O painel exige usuário `admin` e senha individual; guarda PBKDF2-HMAC-SHA256 com salt em NVS, limita tentativas e cria sessão curta. Campos Wi-Fi, PPP e auth key não são devolvidos em claro. O painel usa JSON, valida o Host e não habilita CORS. A compilação final de release foi verificada sem os valores de teste no binário.

A ameaça física inclui leitura ou alteração da flash e acesso ao USB/UART. Não há Secure Boot, Flash Encryption ou proteção de debug habilitados; NVS não está criptografado. O painel usa HTTP sem TLS. O SoftAP tem WPA2 e senha individual, enquanto o acesso LAN está desabilitado por padrão. Não exponha a porta web à internet. O firmware não oferece execução remota arbitrária.

Limitações: portal/captive, login inicial e rollback Wi-Fi ainda não foram testados fisicamente. O acesso pela tailnet não foi comprovado porque o cliente ainda falha ao analisar MapResponse e a entrada TCP pela interface WireGuard não foi validada. Não há QR de login, serviço de favoritos, sondas TCP/UDP nem OTA segura nesta build. Não queime eFuses.
