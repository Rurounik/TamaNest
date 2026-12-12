# Changelog — Rurounik / TamaNest

## R04 — Controls, Brightness & ESPConnect (2026-12-11)

- Consolidated the Digimon MOD, SAV compatibility, battle display and cross-version battle fixes.
- Restored native button chords for the five sensor-equipped Epson Classics.
- Reduced LCD154 PWM at 10–60%; preserved 70–100%.
- Added ESPConnect full image generation and the existing 2,000,000-baud Windows scripts.
- Included the approved V2–V4 SD backgrounds (V4 aligned).
- Cutoff: no Santa, Devilgotchi or Digimon 20th integrations.

See [R04 Controls & ESPConnect](docs/R04_CONTROLS_ESPConnect.md).

## R04 FIX08B — Vintage Classics (2026-12-10)

Based on Wavie's TamaNest 1.6.2 and the Rurounik R02/R03 work. This release records the owner-tested LCD154 build. This branch contains the consolidated Vintage runtime source through FIX08B. The tested incremental patch set was replayed without introducing additional gameplay changes.

### Added
- Persistent **Settings > Vintage Classics** toggle (default OFF): OFF uses the existing Wavie Classic TMGC runtime; ON opens the independent R3k Vintage runtime on the Waveshare ESP32-S3 Touch LCD 1.54.
- 22 selectable Vintage models: Epson-based Tamagotchi and Digital Monster variants, Connection V3, Tama-GO, Friends, Mini, D-Tector, D-Power and Pokémon Breeder Mini.
- Independent CPU/runtime, video, audio, motion input, touch controls, backgrounds, icons, palettes, sleep and save handling carried over from the owner-supplied firmware. Existing ROMs and artwork remain on the SD card; no ROM images or personal saves are distributed.
- Vintage display timing menu including Legacy, 30, 40, 50, 60, 75, 90, 100 and 120 Hz where supported; these are presentation settings, not changes to the guest CPU clock.
- Friends V8 virtual friends: discover new friends, select existing friends and perform local interactions. Text/letter send uses the ROM's selected recipient; receiving chooses an eligible registered friend automatically. Neither action opens the additional virtual friend selector.
- Reconnecting serial diagnostic capture for Friends sessions.

### Improved
- R02 Colour/Meets/On display scheduling and rendering retained, including pixel-perfect filtering and DMA/presentation optimizations; the owner confirmed fluid Colour gameplay and working Bluetooth before R04 integration.
- Independent Vintage symbols and buffers to coexist with the upstream Classic engine; transaction scratch buffers moved to PSRAM and Friends task stack increased to reduce pressure during connection/save operations.
- Vintage data stays under /sdcard/classics/{roms,art,saves}; the upstream engine continues using its own directories. No migration or save format change.

### Fixed
- FIX01: compiler compatibility in Vintage V3/T7/Friends source.
- FIX02: FatFs long filename support using heap buffers, 255-character names and UTF-8. Restores correct ROM, save and artwork lookup rather than FAT 8.3 aliases.
- FIX03–05: Vintage Reset ROM no longer creates reset backups. Epson and other non-EEPROM reset paths start a new game; Connection V3, Tama-GO, Friends and Pokémon Mini retain native reset semantics and EEPROM (Pokémon Mini also retains its RTC). Existing unrelated saves and previously created backups are not removed. Build warning in the reset helper corrected.
- FIX06–08B: restore UI stack capacity and add connection diagnostics; native Friends recipient resolution and automatic letters; reduce stack pressure during persistence; preserve the prior compiler fix and accept the correct source revision in the incremental installer.
- R03: Wi-Fi initialization, error checking and retry with idle emulator RAM lending. Hardware verification of Wi-Fi after R03 was not separately reported.

### Validation and compatibility
- Owner reported that all ROMs loaded after FIX02 and both Classic modes switched smoothly.
- Owner confirmed the Friends correction worked after FIX08B. The exact hardware cause of the earlier resets has not been independently established.
- Host tests covered Friends native send/receive, new friend registration/reconnection, visit and A/B save recovery. These do not replace device tests of every model.
- LCD154 / ESP-IDF 5.5.1; retain the official 3 MiB OTA application slots and existing SD layout. No partition migration or erase-flash is required for an already compatible installation.
- Upstream `main` remains unchanged. Earlier R02 and R03 branches are retained.

### Credits
TamaNest by Wavie and its contributors; Rurounik's LCD154 and Vintage Classics integration. Preserve the original core attributions and license notices, including Paramix Studio, BrickEmuPy-derived work and PokeMini/FreeBIOS contributors.
