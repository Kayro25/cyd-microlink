# USB Flashing

Back up the previous firmware before flashing; `esptool` can read the entire flash when hardware and permissions allow. This fork does not flash automatically without explicit command invocation.

Build first and verify the size/flash report. For manual flashing run `idf.py -p PORT flash` (or `python "$IDF_PATH/tools/idf.py" -p PORT flash` if `idf.py` is not executable); for serial output run `idf.py -p PORT monitor`. Ports and offsets depend on the active build. `scripts/package.sh` records offsets derived directly from the generated `flash_args`. A combined image can be written with `esptool.py write_flash 0x0 release/flash-all.bin` only after verifying the board and backup.

**Warning:** Always verify you have a full backup (e.g., `recovery-backups/`) before overwriting an existing board's flash.
