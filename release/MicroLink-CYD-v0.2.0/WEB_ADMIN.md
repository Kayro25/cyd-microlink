# Painel web administrativo

## Comportamento atual

O painel reutiliza o servidor `esp_http_server` integrado ao componente MicroLink. A UI LVGL recebe snapshots assíncronos por fila e é apenas um visor: não configura Wi-Fi, Tailscale nem opções do dispositivo. Há uma camada de estado e persistência NVS compartilhada com a API HTTP.

Quando não há rede Wi-Fi persistida, o firmware configura um SoftAP WPA2 com nome `MicroLink-CYD-<sufixo MAC>`, senha aleatória de 16 caracteres e DNS de redirecionamento para `192.168.4.1`. O servidor atende o AP somente enquanto o modo de provisionamento está ativo. Ao receber IP na estação, ele desativa o AP. Uma rede inválida deve ser revertida para o perfil NVS anterior depois de cinco falhas de associação.

O painel atual reaproveitado apresenta monitoramento, lista de Wi-Fi (incluindo busca), peers/allowlist, opções de dispositivo e reinício. A página usa HTML/CSS/JS embutido e polling HTTP; não usa CDN. As APIs limitam corpos mutáveis a 4 KiB. Senhas Wi-Fi/PPP são mascaradas e o auth key é devolvido como marcador mascarado para permitir “manter valor existente”.

## Acesso e segurança

- O modo de setup permite HTTP somente no endereço local do SoftAP `192.168.4.1`.
- `CONFIG_ML_CONFIG_HTTPD_ALLOW_LAN=n` por padrão. A requisição de teste pela LAN retornou 403.
- O modo tailnet só permite pedidos destinados ao IPv4 local que o MicroLink atribui ao nó. A integração ainda não foi provada: o MapResponse não é parseado e o firmware não tem um lwIP netif de entrada validado para WireGuard.
- Login administrativo usa usuário `admin`, PBKDF2-HMAC-SHA256 com salt individual e 10.000 iterações; cinco falhas geram bloqueio de 60 s. Sessões HttpOnly/SameSite Strict expiram após dez minutos sem atividade.
- Mutação exige JSON e valida o Host como IP literal local; não há CORS. Isso reduz CSRF e DNS rebinding. O firmware precisa validar corpo/tamanho e entradas antes de persistir.
- O transporte atual é HTTP sem TLS. Durante setup, a proteção do link depende do WPA2 individual do AP; na tailnet, depende do túnel. Não habilite acesso LAN em redes não confiáveis e não encaminhe a porta 80 da internet.

## Falta concluir

O painel não oferece QR/login interativo, favoritos de serviços, sondas TCP/UDP, páginas de configuração de display, teste real de acesso pela tailnet nem validação de OTA segura. O portal, autenticação inicial, troca e rollback Wi-Fi não foram exercitados no primeiro boot. Veja o estado detalhado em `RELEASE_READINESS.md`.
