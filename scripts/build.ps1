param([ValidateSet("minimal", "standard", "development")][string]$Profile = "standard")
if (-not $env:IDF_PATH) { throw "Ative o ambiente ESP-IDF antes do build" }
$env:SDKCONFIG_DEFAULTS = "sdkconfig.defaults;configs/$Profile.defaults"
python "$env:IDF_PATH/tools/idf.py" -DIDF_TARGET=esp32 build
New-Item -ItemType Directory -Force release/build-reports | Out-Null
python "$env:IDF_PATH/tools/idf.py" size | Out-File "release/build-reports/size-$Profile.txt"
python "$env:IDF_PATH/tools/idf.py" size-components | Out-File "release/build-reports/components-$Profile.txt"
Write-Output "ESP32 build complete with overlay $Profile. Existing local sdkconfig takes precedence over defaults."
