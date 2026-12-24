# Arquitetura

O fork mantém o componente `components/microlink` praticamente intacto e o chama por sua API pública. `app_main` inicializa NVS, netif, eventos e estação Wi-Fi. A task VPN aguarda IP e inicia o núcleo; callbacks do núcleo enviam eventos por fila. `cyd_ui` executa LVGL em task própria e recebe snapshots por uma fila de comprimento um. Touch/display usam SPI e buffers parciais RGB565 (12 linhas cada, dois buffers; 15.360 bytes no total, além de objetos LVGL e stacks).

Separação atual: `app_main.c` contém bootstrap e conexão Wi-Fi; `cyd_ui.c` contém drivers e renderização. O protótipo ainda não tem gerenciador persistente de estado, telas de provisão reais, cadastro de serviços ou filas de comandos UI para o VPN manager. O estado mostrado deve ser ampliado através de APIs públicas, sem acessar estrutura interna do MicroLink.

O CYD standard costuma usar ILI9341 e XPT2046, mas existem revisões diferentes. Pinos estão concentrados no perfil da placa; a seleção do controlador e transformações de touch são configuráveis. Confirme o esquema e o flex da placa antes de gravar.
