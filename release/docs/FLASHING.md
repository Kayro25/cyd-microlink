# Gravação USB

Faça backup do firmware anterior antes de qualquer gravação; `esptool` permite ler a flash inteira se a placa e permissões permitirem. Este fork ainda não grava automaticamente e nenhuma placa foi sobrescrita.

Compile primeiro e confira o relatório de tamanho/flash. Para gravação manual use `idf.py -p PORT flash`; para monitor use `idf.py -p PORT monitor`. A porta e os offsets dependem do build efetivo. `scripts/package.sh` registra offsets derivados do `flash_args` gerado, sem assumir valores. A imagem completa pode ser usada com `esptool.py write_flash 0x0 release/flash-all.bin` somente após verificar a placa e backup.

**Atenção:** o firmware existente na placa conectada é Sinon e deve ser preservado. Esta documentação não constitui autorização para sobrescrevê-lo.
