#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
test -f build/microlink_cyd.bin || { echo "Execute scripts/build.sh primeiro" >&2; exit 1; }
mkdir -p release
cp build/microlink_cyd.bin release/
cp build/bootloader/bootloader.bin release/
cp build/partition_table/partition-table.bin release/
cp partitions.csv release/
mkdir -p release/docs
cp README.md BUILD.md FLASHING.md HARDWARE.md SECURITY.md RELEASE_READINESS.md release/docs/
if test -f build/flash_args; then cp build/flash_args release/flash_args.txt; fi
python "$IDF_PATH/tools/idf.py" -B build merge-bin -o ../release/flash-all.bin
(cd release && sha256sum bootloader.bin partition-table.bin microlink_cyd.bin flash-all.bin > SHA256SUMS)
zip -qr -FS MicroLink-CYD-v0.1.0.zip release
echo "USB package and MicroLink-CYD-v0.1.0.zip generated. Combined image offsets come from the build flash_args."
