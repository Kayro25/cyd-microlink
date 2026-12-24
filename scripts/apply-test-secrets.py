#!/usr/bin/env python3
"""Apply a local-only test credential file to the ignored ESP-IDF sdkconfig."""
from pathlib import Path
import json
import os
import re

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / ".test-secrets.env"
CONFIG = ROOT / "sdkconfig"
FIELDS = {
    "SSID": ("CONFIG_ML_WIFI_SSID", 32),
    "WIFI_PASSWORD": ("CONFIG_ML_WIFI_PASSWORD", 64),
    "TAILSCALE_AUTH_KEY": ("CONFIG_ML_TAILSCALE_AUTH_KEY", 95),
}


def main() -> int:
    if not SOURCE.is_file() or not CONFIG.is_file():
        raise SystemExit("Missing .test-secrets.env or sdkconfig; no values were changed")
    values = {}
    for line_number, raw in enumerate(SOURCE.read_text().splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        name, sep, value = line.partition("=")
        if not sep or name not in FIELDS:
            raise SystemExit(f"Invalid key on line {line_number}")
        if value.startswith(('"', "'")) and value.endswith(value[0]):
            value = value[1:-1]
        if "\n" in value or "\r" in value or len(value) > FIELDS[name][1]:
            raise SystemExit(f"Invalid length or newline on line {line_number}")
        values[name] = value
    if set(values) != set(FIELDS):
        raise SystemExit("Expected SSID, WIFI_PASSWORD, and TAILSCALE_AUTH_KEY")

    text = CONFIG.read_text()
    for name, value in values.items():
        key = FIELDS[name][0]
        line = f"{key}={json.dumps(value, ensure_ascii=True)}"
        pattern = re.compile(rf"(?m)^(?:# )?{re.escape(key)}(?:=.*| is not set)$")
        text, count = pattern.subn(line, text, count=1)
        if count == 0:
            text += "\n" + line + "\n"
    temp = CONFIG.with_suffix(".test-tmp")
    temp.write_text(text)
    os.chmod(temp, 0o600)
    temp.replace(CONFIG)
    os.chmod(CONFIG, 0o600)
    print("Local test credentials applied to ignored sdkconfig; values were not printed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
