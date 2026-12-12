# Vintage Classics R04 — Controls, Brightness & ESPConnect

Based on `3746506b4a9cf5776865683282a27d70d66b81c4` (FIX08B). This snapshot includes only the changes delivered through the Controls, Brightness & ESPConnect FIX on 2026-12-11. It excludes the later Santa, Devilgotchi and Digimon 20th integrations.

## Changes since FIX08B

- LCD154 BSP dependency and LVGL 9.5.0 build configuration fixes.
- Digimon V1–V4 16/32 KiB ROM support; filename-based `.sav` files, legacy TCS1 save compatibility, native cross-version battle graphics for supported MODs, and display sleep inhibition through battle.
- Genjintch, Angel, Morino, Umino and Tamaotch: native A+C and A+B, manual sensor chord A+B+C, C-only hold for Quick Menu, original physical sensor retained.
- LCD154 PWM duty divided by 3 at 10/20/30%, by 2 at 40/50/60%; higher settings unchanged.
- Existing OTA updater at 2,000,000 baud; explicit partition and full-erase installers.

## Build

Run `MULTIBOOT_BUILD.cmd` on Windows with ESP-IDF 5.5.1 installed in `C:\Espressif`. The existing idempotent controls helper is retained. The build outputs `build-lcd154-r04-vintage/tamanest_lcd154.bin` (app update) and `tamanest_lcd154_full.bin` (ESPConnect at address 0x0). The full image overwrites internal settings and OTA selection; back up first. No microSD erase.

Settings > Vintage Classics > ON selects the independent core. A full flash erase resets the setting to OFF. The upstream Check Online URL is unchanged: installing an official update can replace this fork.

## SD assets

Copy the contents of `sdcard/` into the root of the microSD, replacing the V2/V3/V4 `.bg1` files. V4 uses the aligned revision. Select NEW in the background menu. No firmware change is required for these assets; the optional forced-default BG source patch is excluded per the SD-only decision. No game ROMs, personal saves or built firmware are included. Artwork was supplied by the owner, derived from BrickEmuPy.

## Validation

This is a source consolidation of previously delivered patches, not a new full ESP-IDF or hardware test. Existing upstream credits and licenses remain intact.
