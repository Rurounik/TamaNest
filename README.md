# Rurounik R45

**A virtual pet emulator for the Waveshare ESP32-S3-Touch-LCD-1.54.**

Play classic and colour virtual pets on a single handheld device, with original firmware emulation, custom display options, improved audio and an expanded collection of classic systems.

Rurounik R45 is an independently maintained, unofficial modification of **[TamaNest 1.9.1](https://github.com/WavieGotchi/TamaNest)** by WavieGotchi, focused on the 1.54-inch LCD hardware.

[![Platform](https://img.shields.io/badge/Platform-ESP32--S3-1f6feb)](https://github.com/espressif/esp-idf)
[![Display](https://img.shields.io/badge/Display-240%20%C3%97%20240-555555)](#getting-started)
[![License](https://img.shields.io/badge/License-GPL--3.0-2ea44f)](LICENSE)

[Supported systems](#supported-systems) · [Getting started](#getting-started) · [Build from source](#build-from-source) · [Credits](#credits-and-license)

## Latest update — R45

- 4U / 4U+ connectivity: compatible app BLE and Touch Spot; BUMP follows the native guest flow. The 4U normal Japanese and supported English profiles can re-enter the app connection after a completed transfer.
- R45 avoids the fragmented-internal-heap reconnection failure using a temporary contiguous reserve and lazy allocation of inactive V3/Uratama workspaces. Existing memory guards, saves and ROMs are preserved.
- Revision-specific EZTOOLS/EZGROW for supported classic and colour models, including 4U English; Virtual Deka for supported Plus Color, Hexagontchi, iD and iD L revisions.
- Previous R20 Uratama post-school LCD fix is retained. The R45 branch supersedes R19/R20 without modifying either the old branch or upstream.
- Source-only release: the About screen, corresponding-source QR and update menu identify the unofficial R45 fork. Neither online nor SD-card firmware updates are offered until a fork-signed update service exists. USB app-only flashing is the supported update method for an existing compatible installation.

**Validation:** the maintainer confirmed repeated 4U English BLE transfers without reboot. Host regression checks passed on 14 Vintage models and three 4U profiles; 226/226 private-payload hashes matched. The public source is based on that revision with release-only branding and update isolation. A clean ESP-IDF build of this exact public tree and extended hardware verification are still pending. No ready-to-flash binary is distributed here.

## Features

| Feature | Description |
| --- | --- |
| **Colour emulation** | Synchronized screen updates, improved rendering and selectable 40 Hz or Legacy timing. |
| **Display customization** | RGB Stripe, Matrix and Pixel Perfect filters with adjustable intensity, palettes and optional artwork. |
| **Audio** | Original, Enhanced and Piezo modes for colour models, plus dedicated sound options for classic systems. |
| **Vintage Classics** | Independent classic emulator runtime with native game controls, LCD rendering and save management. |
| **Digimon battles** | Battles against compatible Digimon V1–V4 ROMs on your microSD card, including cross-version opponent graphics on compatible patches. Opponents are prepared once and cached for subsequent sessions. |
| **Friends V8** | Meet virtual friends, reconnect with known friends and use supported native social activities without a second device. Original fonts, portraits and names are read from the local ROM. The daily BUMP limit is configurable. |
| **Customization & DLC** | Per-game display settings, compatible downloadable content, Tama-Go figures and supported EZTOOLS features. |
| **Connectivity** | MyMeets-compatible Bluetooth on Meets/On/Some; compatible 4U/4U+ app BLE and Touch Spot; Wi-Fi file transfer and USB access to the microSD card. |
| **Portable gameplay** | Persistent saves, configurable controls and power management tailored to the handheld. |

## Supported systems

### Colour Tamagotchi

| Family | Models and editions |
| --- | --- |
| Plus Color | Tamagotchi Plus Color, Hexagontchi |
| iD | Tamagotchi iD, Lovely Melody |
| iD L | Tamagotchi iD L, 15th Anniversary, Princess Spacy |
| P's | Tamagotchi P's |
| 4U | Tamagotchi 4U, 4U+ |
| Meets / On / Some | Supported regional and special editions |

English, Japanese and compatible translated firmware can be used. Available features and performance vary by model and ROM revision.

### Vintage Classics

| Family | Models |
| --- | --- |
| Original Tamagotchi | P1 (US and Japan), P2, Angel, Morino, Umino, Genjintchi, Mothra, Tamaotch, Yasashii |
| Connection & related | Connection V3, Uratama, Tama-Go, Tamagotchi Friends, Mini (2017) |
| Digimon | Digital Monster V1–V4, D-Tector US v2, D-Power EU 1.01 |
| Special projects | Devilgotchi R55 (TNX), Santaclautchi |
| Pokémon mini | Pokémon Breeder Mini |

Some classic systems remain experimental and are marked as **TEST** in the device menu. Support is revision-specific; the inclusion of a system does not imply that every ROM variant or hardware feature has been validated.

## Getting started

### Hardware

- Waveshare **ESP32-S3-Touch-LCD-1.54**, with its 240 × 240 LCD.
- FAT32-formatted microSD card (8–32 GB recommended).
- USB-C data cable.
- Compatible firmware dumps or separately obtained, authorized game files.

This revision targets the LCD 1.54 board only. The original project's AMOLED 2.16 hardware is not supported by this fork release.

### Set up your microSD card

Keep colour firmware and classic firmware in their respective directories:

```text
microSD/
├── roms/                  Colour firmware
├── saves/                 Colour saves
├── dlc/                   Colour DLC, organized by model
├── skins/                 Compatible colour artwork
├── classics/
│   ├── roms/              Classic firmware and supported TNX files
│   ├── saves/             Classic saves
│   ├── cache/             Generated Digimon opponents
│   ├── art/               Optional compatible classic artwork
│   └── dlc/
│       ├── tamago/        Tama-Go figures
│       └── friends/       Compatible Friends DLC
└── screenshots/
```

The firmware creates its save and cache directories as needed. Classic models use specific filenames; consult the [classic game list](main/our_classics/classic_runtime.inc), [additional classic models](main/our_classics/classic_6502.inc) and [Devilgotchi configuration](main/our_classics/devil/devil_runtime.inc) for the accepted filenames.

Insert the microSD card, start the device and choose the desired model. Colour games are available from the main game list; classic systems are accessed through **CLASSIC TMGC**.

### Controls and customization

| Input | General function |
| --- | --- |
| A | Move through menu options |
| B | Select / confirm |
| C | Go back |
| A / B / C during gameplay | Native game controls |
| Hold C for approximately 2 seconds | Open the Quick Menu on supported models |

Touch and motion inputs are available where implemented. Individual games may have their own shortcuts and controls.

Use the Quick Menu to adjust supported audio, display, brightness, game options and DLC settings. For Digimon battles, the first preparation may take longer; subsequent sessions reuse the generated cache.

## Build from source

R45 is currently distributed as **source code**, not as a ready-to-flash firmware release.

Use ESP-IDF 6.1 with the ESP32-S3 toolchain. The private build's recorded SDK reference is `fff9895c82d744c7237be8847347bdd1b07c6643`.

```bash
git clone --branch release-r45 https://github.com/Rurounik/TamaNest.git
cd TamaNest

idf.py -B build-lcd154 -D IDF_TARGET=esp32s3 -D TAMANEST_BOARD=lcd154 -D SDKCONFIG=sdkconfig.lcd154 -D CMAKE_SUPPRESS_REGENERATION=ON reconfigure
ninja -C build-lcd154 all
```

The resulting application binary is `build-lcd154/tamanest_lcd154.bin`.

For an existing compatible LCD154 installation, use the app-only update method (do not erase the whole flash or overwrite the partition layout). Use the build's matching bootloader and partition layout only for a new installation where those are needed. Preserve your existing saves before changing firmware. The upstream web installer, SD-update binaries and online update service distribute official TamaNest builds, **not Rurounik R45**; do not use them to update this fork. R45's firmware-update menu and inherited web installer are intentionally disabled for this source-only branch.

## Support

Report fork-specific issues through the [GitHub issue tracker](https://github.com/Rurounik/TamaNest/issues). Include the affected model, ROM revision, steps to reproduce and relevant logs when available. Do not attach copyrighted ROMs, private saves or credentials.

For the original TamaNest project and its community, visit [WavieGotchi/TamaNest](https://github.com/WavieGotchi/TamaNest) or the [TamaNest Discord](https://discord.gg/X9EURyrZmZ).

## Credits and license

Rurounik R45 is based on **TamaNest by WavieGotchi**, copyright © 2026 WavieGotchi, with modifications maintained by **Rurounik**.

- **[TamaEmu](https://github.com/maragotchi/tamaemu)** — maragotchi; colour emulation foundations.
- **[Paramix Studio](https://github.com/mameise/Paramix-Studio)** — mameise; emulator cores, T18 emulation and classic system support.
- **[BrickEmuPy](https://github.com/azya52/BrickEmuPy)** — azya52; hardware emulation references.
- **[tamago](https://github.com/asterick/tamago)** — asterick; Tama-Go emulation foundations.
- **PokeMini** — JustBurn and contributors; Pokémon mini emulator.
- **Rurounik** — Vintage runtime, classic system integrations, Digimon battles, Friends V8, D-Power, Devilgotchi and Santaclautchi integration, display and audio enhancements.

Additional contributors, component licenses and attribution requirements are documented in [NOTICE.md](NOTICE.md). This project is distributed under the [GNU General Public License v3.0](LICENSE), subject to the applicable additional terms and component licenses.

**Corresponding source:** [Rurounik/TamaNest — release-r45](https://github.com/Rurounik/TamaNest/tree/release-r45). Based on upstream TamaNest 1.9.1, commit `d95034c`.

Game ROMs, proprietary BIOS files, personal saves and external artwork packs are not included. Tamagotchi, Digimon and Pokémon are trademarks of their respective owners. This is an independent community project and is not affiliated with or endorsed by Bandai or the other rights holders.
