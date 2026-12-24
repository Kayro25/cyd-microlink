# Auditoria upstream

Repositório base: `https://github.com/CamM2325/microlink`; remote local `upstream`; base inicial `ebfd26ac770422f84492756efc298a11363d0f30` (branch main). Este commit inclui correções recentes de roaming WireGuard. A licença MIT e avisos de terceiros foram preservados; WireGuard e bibliotecas criptográficas têm avisos próprios no repositório.

O núcleo inclui registro/auth key/login interativo, plano de controle Noise, mapa e peers, WireGuard/lwIP, NAT traversal STUN/DISCO e DERP. Limitações documentadas upstream incluem recursos ausentes do cliente oficial, como Tailscale SSH, Taildrop e serviços MagicDNS/certificados, além de limites de rotas/endereço definidos pelo código e configuração. Headscale depende de compatibilidade de protocolo/configuração.

O perfil upstream padrão mira ESP32-S3 com PSRAM e buffers substanciais. CYD sem PSRAM demanda buffers limitados e precisa de medição real; este fork não reduz parâmetros criptográficos.
