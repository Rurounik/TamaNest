# Rurounik R45 AMOLED 2.16 · R12

An unofficial firmware port for the **Waveshare ESP32-S3-Touch-AMOLED-2.16**. It combines the Rurounik R45 Classics engine with the colour and ON/Meets modes from [WavieGotchi's TamaNest 1.12.0](https://github.com/WavieGotchi/TamaNest/commit/2558e52c947878a46a6a9476f0db8de8cb0f1865).

[AMOLED source](https://github.com/Rurounik/TamaNest/tree/release-amoled-r12) · [Guia em português](LEIA_ME_AMOLED_R12.md) · [LCD 1.54 source](https://github.com/Rurounik/TamaNest/tree/release-r45) · [Credits](#credits-and-licence)

## Connecting two Nests

Install **1.12.0-r45a12 on both devices**. Open the regular connection menu inside the ON or Meets game and choose the corresponding activity on each device. The two Nests automatically exchange the game's infrared data over Bluetooth LE. No additional pairing menu, phone or ROM modification is required. This feature connects two Nests and does not transmit physical infrared.

R12 gives the receiving game time to process a data frame before the sender retries. The Bluetooth service keeps running during this bounded wait. An animation can pause briefly while the other device is busy.

The maintainer confirmed successful physical connections, including **Meets ↔ ON**. Two captured sessions ended with empty queues and no expired waits. Portable T18 tests also exercised Playdate in both directions, an Item Trade with a scooter, and Travel to Tama Hotel. Marriage and every possible ROM pairing have not been verified.

## Build and update on Windows

This is a source-only branch. No game ROMs, saves, private artwork or compiled firmware are included. Start with Git and Python installed. Keep the AMOLED checkout and build directory separate from LCD 1.54.

```bat
git clone --single-branch --branch release-amoled-r12 https://github.com/Rurounik/TamaNest.git R45-AMOLED
cd R45-AMOLED
MULTIBOOT_BUILD.cmd
```

The first build sets up ESP-IDF 6.1 if needed. For subsequent builds, retain the SDK, managed components, sdkconfig.amoled216 and build-amoled216.

| Command | Purpose |
| --- | --- |
| `MULTIBOOT_BUILD_INCREMENTAL.cmd` | Reuse the existing build cache without flashing. |
| `MULTIBOOT_CHECK.cmd` | Check the connected board and OTA layout without writing. |
| `MULTIBOOT_BUILD_UPDATE_FAST.cmd` | Build incrementally and update one compatible AMOLED board over USB. |
| `MULTIBOOT_UPDATE_FAST.cmd` | Flash the already validated application to the second board. |

Connect one board at a time. The updater requires an existing compatible installation and partition layout. It writes the inactive application slot and OTA selection metadata. If the check fails, stop and inspect the error. Do not erase the flash, install an LCD image, or use the upstream web installer to update this fork.

Use your own compatible files under `roms/` for colour and ON/Meets and `classics/` for R45 Classics on microSD. Keep your existing saves. Original upstream Classic save formats may differ.

## Tests

Run the following from the repository root with Python 3 and GCC on Linux. [R12 test results](TESTES_R12.txt) include the host checks. The optional `tests/playdate_local.py` comparison requires a matching, locally supplied Fantasy English image.

```sh
python3 tests/test_nest_ir.py
python3 tests/test_amoled_port.py
python3 tests/test_build_metadata.py
python3 test_update_fast.py
```

The published tree updates the About screen and QR source link from the hardware-tested package. Its peer transport code is unchanged. Report fork-specific problems [here](https://github.com/Rurounik/TamaNest/issues) without uploading game images or private saves.

## Credits and licence

TamaNest by **WavieGotchi** (https://github.com/WavieGotchi). Copyright (C) 2026 WavieGotchi.
TamaNest is free software under the **GNU GPL-3.0**.

- Modified Rurounik AMOLED source: https://github.com/Rurounik/TamaNest/tree/release-amoled-r12
- Upstream source: https://github.com/WavieGotchi/TamaNest
- Community: https://discord.gg/X9EURyrZmZ
- Emulator core: based on **TamaEmu** by maragotchi (https://github.com/maragotchi/tamaemu, GPL-3.0) and the embedded core of
  **Paramix Studio** by mameise (https://github.com/mameise/Paramix-Studio, GPL-3.0), extended
  with a generated threaded interpreter and native graphics routines.
- Meets/On core: the T18 core of **Paramix Studio** (T18Emu) by mameise (GPL-3.0), with TamaNest's translator to
  ESP32 code and native routines.
- Classic cores: the E0C6200 and GPL191X interpreters by **Rurounik**, written after **BrickEmuPy** by azya52
  (https://github.com/azya52/BrickEmuPy, CC0); the Connection V3 and Tama-Go / Friends cores of **Paramix Studio**
  by mameise (GPL-3.0; the V3 core after BrickEmuPy, the Tama-Go core a port of **tamago** by asterick), and
  mameise's icons for those three toys (and Uratama); the Uratama core (Rurounik's version of the Connection V3 core) and
  the Devilgotchi runtime by **Rurounik**; the D-Power core by **Rurounik** (from VPetGO); the Pokémon mini emulator
  **PokeMini** by JustBurn (GPL-3.0), through Rurounik's port.
- Thanks to **Rurounik** for the classic toys and their extras (Uratama, Santaclautchi and Devilgotchi, the D-Power, the Pokémon mini port, English patch
  support, Digimon battles and their English-patch pictures, Tama-Go figures, Friends Bump and the Friends link, the
  AUDIO modes, the classic palettes, case taps, the Connection V3 restart, the D-Tector's step counter and touch
  inputs, the classic EZTOOLS), the 4U/4U+ BUMP, Touch Spot cards and app link, the MyMeets Bluetooth design, the button queue idea, the Meets/On drawing and speed-up ideas, the MATRIX
  and STRIPE patterns of LCD EFFECT, the safer Meets/On start, the Wi-Fi retries, and findings and faster screen
  updates for the LCD 1.54 (from their own port to that board).
- Fonts: **Press Start 2P** (CodeMan38) and **Silkscreen** (Jason Kottke), SIL Open Font License 1.1.
- Installer: **ESP Web Tools** (Apache-2.0), and Google's **web-serial-polyfill** (Apache-2.0) for Android.
  USB drive: Espressif **esp_tinyusb**.
- Board support: Waveshare / Espressif ESP-IDF (the LCD 1.54 board support is TamaNest's own, with pins and panel
  set-up from Waveshare's examples).

See NOTICE.md for all credits and the additional licence terms (keep the credits and the About screen, mark
modified versions, do not use the TamaNest name for them).

Not affiliated with or endorsed by Bandai. Tamagotchi is a trademark of Bandai. Please only use ROMs of toys you own.
