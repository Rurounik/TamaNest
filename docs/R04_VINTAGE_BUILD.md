# Vintage Classics R04 FIX08B — LCD154 build

> This document describes FIX08B. For the later R04 cutoff, use [Controls & ESPConnect](R04_CONTROLS_ESPConnect.md), which supersedes the build and Digimon save/CRC instructions below.

This source integrates the owner-validated R04 incremental fixes through FIX08B on top of the R03 fork commit `37698bbcd62452429cc5a5b7363051df1d5cf230` (Wavie 1.6.2 lineage). The upstream `main` is intentionally unchanged.

## Building

Use ESP-IDF 5.5.1 and its ESP32-S3 toolchain. Activate your installed ESP-IDF environment, then run these commands from the repository root:

```cmd
idf.py -B build-lcd154-r04-vintage -DIDF_TARGET=esp32s3 -DTAMANEST_BOARD=lcd154 -DTAMANEST_OUR_CLASSICS=ON -DSDKCONFIG=sdkconfig.lcd154.r04 build
idf.py -B build-lcd154-r04-vintage -DIDF_TARGET=esp32s3 -DTAMANEST_BOARD=lcd154 -DTAMANEST_OUR_CLASSICS=ON -DSDKCONFIG=sdkconfig.lcd154.r04 merge-bin -o build-lcd154-r04-vintage/TamaNest_R04_Vintage_FULL.bin -f raw
```

The `TAMANEST_OUR_CLASSICS` flag is required to compile Vintage Classics. The settings toggle defaults to OFF and is saved in NVS. A full build must fit the existing 3 MiB app slot. Check the generated partition table before using any firmware flashing tool. For a device already using the matching official R02/R03 layout, prefer an app-only update. A merged full image written from 0x0 can overwrite existing flash data, so back up before any full installation. This branch does not change the partition layout.

## SD card and selection

Settings > Vintage Classics > ON activates the independent runtime when selecting Classic TMGC. OFF retains the upstream Classic engine. The Vintage runtime uses the existing `/sdcard/classics/roms`, `/sdcard/classics/art` and `/sdcard/classics/saves` directories. Use your own compatible ROMs and assets; no game ROM files or personal save files are supplied. ROM size and CRC checks remain enabled.

## Troubleshooting

`tools/r04/capture_friends.py` is the FIX08B reconnecting serial diagnostic utility; it uses pyserial. The tool was included in the device-tested patch set. Its usage is documented by the script itself. Preserve existing SD saves if troubleshooting.

## Source provenance and validation

The independent runtime is the R04 source overlay from the owner's firmware, with the compiler, FatFs LFN, reset, and Friends fixes replayed through FIX08B. No new gameplay changes were introduced during consolidation. The owner reported successful ROM loading, switching between the two Classic modes and working Friends after FIX08B. A fresh GitHub checkout has not been independently compiled on hardware as part of this source-only publication. Wi-Fi retry changes from R03 are included, but no separate post-fix Wi-Fi hardware result was reported.

Original upstream credits and license notices are retained with the core sources, including the Paramix and PokeMini/FreeBIOS source distributions. See CHANGELOG.md for the change history.
