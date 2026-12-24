# Hardware

Alvo principal configurado: ESP32 clássico, sem PSRAM. Perfil inicial ESP32-2432S028R: LCD SPI SCLK/MOSI/MISO/CS/DC/BL = 14/13/12/15/2/21; XPT2046 SCLK/MOSI/MISO/CS/IRQ = 25/32/39/33/36. Controlador LCD default ILI9341, 320×240, touch resistivo.

Esses pinos/controladores não são universais para todas as revisões CYD. Confirme marcações, esquema ou continuidade elétrica; não conecte drivers concorrentes ao mesmo barramento. Backlight PWM, calibração e teste físico ainda não foram verificados. Slot SD e LED RGB não são usados nesta versão.

Na máquina auditada, o USB serial foi identificado anteriormente como CH340 em `/dev/ttyUSB1`, ESP32-D0WD-V3. Não foi possível confirmar a capacidade/revisão da flash por leitura física nesta etapa.
