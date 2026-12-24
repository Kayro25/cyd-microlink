# Desempenho e memória

## Build release

- Alvo ESP32 clássico, sem PSRAM; app binário: 1.262.160 bytes.
- Slot OTA: 0x1d0000 (1.900.544 bytes); espaço livre: 638.384 bytes (~33,6%).
- DRAM estática reportada pelo linker: 64.175 bytes.
- LVGL: formato RGB565 explícito; dois buffers DMA parciais de 320 × 6 × 2 = 3.840 bytes cada (7.680 bytes total). A build anterior usava `sizeof(lv_color_t)` em LVGL 9 e alocava 5.760 bytes por buffer; isso foi corrigido nesta build.
- Sem framebuffer RGB565 integral de 153.600 bytes.

## Medidas no hardware

No boot final da imagem release, em modo SoftAP de setup, a serial reportou heap interno livre de 170.860 bytes, mínimo de 166.272 bytes e maior bloco de 110.592 bytes. A task LVGL reportou 4.960 bytes livres de stack na inicialização. Uma build anterior, durante tentativas de parsing de MapResponse, reportou 96–98 KiB livres e bloco máximo de 48 KiB.

CPU, fragmentação ao longo do tempo, maiores stacks de todas as tasks, custo de requisições HTTP, DERP, ciclos repetidos e soak não foram medidos. Esses números são snapshots, não prova de ausência de vazamento.
