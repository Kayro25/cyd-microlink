#!/usr/bin/env bash
set -euo pipefail
profile="${1:-standard}"
case "$profile" in minimal|standard|development) ;; *) echo "Usage: $0 [minimal|standard|development]" >&2; exit 2;; esac
: "${IDF_PATH:?Activate the ESP-IDF environment before building}"
export SDKCONFIG_DEFAULTS="$PWD/sdkconfig.defaults;$PWD/configs/$profile.defaults"
python "$IDF_PATH/tools/idf.py" -DIDF_TARGET=esp32 build
mkdir -p release/build-reports
python "$IDF_PATH/tools/idf.py" size > "release/build-reports/size-${profile}.txt"
python "$IDF_PATH/tools/idf.py" size-components > "release/build-reports/components-${profile}.txt"
echo "ESP32 build complete with overlay $profile. Existing local sdkconfig takes precedence over defaults."
