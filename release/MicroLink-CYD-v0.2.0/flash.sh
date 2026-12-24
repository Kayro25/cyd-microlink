#!/usr/bin/env sh
set -eu
PORT="${1:-/dev/ttyUSB0}"
python -m esptool --chip esp32 -p "$PORT" -b 460800 \
  --before default-reset --after hard-reset write-flash \
  --flash-mode dio --flash-size 4MB --flash-freq 40m \
  0x1000 bootloader.bin \
  0x8000 partition-table.bin \
  0xf000 ota_data_initial.bin \
  0x20000 microlink_cyd.bin
