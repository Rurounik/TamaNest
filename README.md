<p align="center">
  <img src="docs/rurounik.svg" width="100%" alt="Rurounik · Virtual pet emulator">
</p>

<p align="center">
  <a href="https://github.com/Rurounik/TamaNest/releases/tag/wavie-1.18.0-r100"><strong>Release</strong></a> ·
  <a href="#instalação-em-português">Português</a> ·
  <a href="docs/GUIDE.md">Guide</a> ·
  <a href="docs/RELEASE_NOTES.md">Changes</a>
</p>

**Rurounik** is a modified edition of [TamaNest by WavieGotchi](https://github.com/WavieGotchi/TamaNest) for Waveshare ESP32-S3 handhelds. Use ROMs from your own virtual pets.

## R100 downloads

| USB install (.bin) | Update from source |
| :--- | :--- |
| [**AMOLED 2.16″**](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.18.0-r100/TamaNest_AMOLED216.bin) &nbsp; 480 × 480 | `FAST_UPDATE.cmd` |
| [**LCD 1.54″**](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.18.0-r100/TamaNest_LCD154.bin) &nbsp; 240 × 240 | `FAST_UPDATE_LCD.cmd` |

[Source ZIP](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.18.0-r100/TamaNest_R100_Source.zip) · [Browse source](https://github.com/Rurounik/TamaNest/tree/wavie-1.18.0-r100) · [SHA-256](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.18.0-r100/SHA256SUMS)

> [!IMPORTANT]
> Back up your saves. In ESPConnect, flash the matching BIN at `0x0` over USB. Keep it out of the microSD update folder. A full install can reset Wi-Fi settings. To preserve them, [update the app from source](docs/GUIDE.md#update-from-source).

## What's new

**ON and Meets** keep the emulator's acceleration available during Wi-Fi visits. R100 skips hidden screen copies, gives the AMOLED display priority when memory is tight and fixes a restart that could occur when returning to the menu.

[Play online](docs/GUIDE.md#online-play) with a six-digit room code, including **P’s PLAY for up to four devices**. For nearby play, the original ESP-NOW controls remain available on supported games.

## Instalação em português

1. Faça uma cópia dos saves. Para instalar do zero, escolha o BIN da sua tela e grave pelo ESPConnect via USB em `0x0`. A imagem completa pode apagar o Wi-Fi salvo.
2. Para atualizar uma instalação compatível mantendo as configurações, extraia o [código-fonte](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.18.0-r100/TamaNest_R100_Source.zip). No Windows, execute `00_PREPARAR.cmd` uma vez e use o comando da sua placa na coluna da direita.
3. Confira **RUROUNIK R100** no menu inicial. Veja [como configurar o cartão e jogar online](docs/GUIDE.md#guia-em-português).

## Credits

Based on [TamaNest](https://github.com/WavieGotchi/TamaNest) by **WavieGotchi**, [TamaEmu](https://github.com/maragotchi/tamaemu) by **maragotchi** and [Paramix Studio](https://github.com/mameise/Paramix-Studio) by **mameise**. [GPL-3.0](LICENSE) · [Notices](NOTICE.md)

<details>
<summary>Contributors and licence terms</summary>

TamaNest by **WavieGotchi** (https://github.com/WavieGotchi). Copyright (C) 2026 WavieGotchi.
TamaNest is free software under the **GNU GPL-3.0**.

- [Original project](https://github.com/WavieGotchi/TamaNest) · [Rurounik source for this release](https://github.com/Rurounik/TamaNest/tree/wavie-1.18.0-r100)
- [Community Discord](https://discord.gg/X9EURyrZmZ)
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
- Digimon Color / Pendulum Color core: **Fakonov**'s GPCE4 emulator (GPL-2.0 or later, after **MAME**), ported to
  TamaNest by **Rurounik**.
- Thanks to **Rurounik** for the Tamagotchi M!X, the Digimon Color and Pendulum Color, the links between two TamaNests (M!X,
  Meets/On, Digimon Color), the classic toys and their extras (Uratama, Santaclautchi and Devilgotchi, the D-Power, the Pokémon mini port, English patch
  support, Digimon battles and their English-patch pictures, Tama-Go figures, Friends Bump and the Friends link, the
  TONE modes, the classic palettes, case taps, the Connection V3 restart, the D-Tector's step counter and touch
  inputs, the classic EZTOOLS), the 4U/4U+ BUMP, Touch Spot cards and app link, the MyMeets Bluetooth design, the button queue idea, the Meets/On drawing and speed-up ideas, the MATRIX
  and STRIPE patterns of LCD EFFECT, the safer Meets/On start, the Wi-Fi retries, and findings and faster screen
  updates for the LCD 1.54 (from their own port to that board).
- Classic status bars: the P1 / P2 RAM places from **SuperCodingBear**'s TamaKit notes
  (https://github.com/SuperCodingBear/tamakit, GPL-3.0; facts only, no code).
- Earlier Pix builds adapted the Sonix machine from [TamaCube by maragotchi](https://github.com/maragotchi/tamacube/tree/051a652308737c4a21d20c64f2577df758bd77bb/firmware/pix/pc_core) under GPL-3.0. See also [Digimon core credits](components/dmc/ORIGIN.md).
- Fonts: **Press Start 2P** (CodeMan38) and **Silkscreen** (Jason Kottke), SIL Open Font License 1.1.
- Installer: **ESP Web Tools** (Apache-2.0), and Google's **web-serial-polyfill** (Apache-2.0) for Android.
  USB drive: Espressif **esp_tinyusb**.
- Board support: Waveshare / Espressif ESP-IDF (the LCD 1.54 board support is TamaNest's own, with pins and panel
  set-up from Waveshare's examples).

See [NOTICE.md](NOTICE.md) for all credits and the additional licence terms (keep the credits and the About screen, mark
modified versions, do not use the TamaNest name for them).

Not affiliated with or endorsed by Bandai. Tamagotchi is a trademark of Bandai. Please only use ROMs of toys you own.

</details>
