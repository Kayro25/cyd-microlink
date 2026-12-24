# Build

Environment verified: ESP-IDF 6.1.0, ESP-IDF Python virtualenv, Xtensa ESP32 toolchain 15.2.0. Component dependencies are pinned in `main/idf_component.yml` and `dependencies.lock`.

Install a compatible ESP-IDF version and tools following the official guide, export the environment, regenerate the gzipped web assets if you edited `components/microlink/web/`, and run `./scripts/build.sh standard`:

```sh
python3 scripts/embed_web.py
./scripts/build.sh standard
```

Available overlays: `minimal`, `standard`, and `development`. The first build downloads registry components; subsequent builds use the lock file.

Windows: `scripts/build.ps1 standard` inside the ESP-IDF PowerShell. Linux: `scripts/build.sh standard`. Artifacts are placed in `build/`; `scripts/package.sh` bundles the image, bootloader, partition table, and hashes. Do not include personal `sdkconfig` files or credentials when sharing artifacts.
