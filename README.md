<p align="center">
  <img src="docs/tamanest.png" width="100%" alt="TAMANEST · Pochitchi and Kuchipatchi on Waveshare ESP32-S3 handhelds">
</p>

<p align="center">
  <a href="#choose-your-board"><strong>Downloads</strong></a> &nbsp; · &nbsp;
  <a href="https://github.com/Rurounik/TamaNest/releases/latest">Release notes</a> &nbsp; · &nbsp;
  <a href="#instalação-em-português">Guia em português</a> &nbsp; · &nbsp;
  <a href="#previous-editions">Previous editions</a> &nbsp; · &nbsp;
  <a href="#credits">Credits</a>
</p>

## Latest · [Rurounik R15](https://github.com/Rurounik/TamaNest/releases/tag/wavie-1.16.2-r15)

**Digimon Bank & Digidex** &nbsp; · &nbsp; AMOLED 2.16″ and LCD 1.54″ &nbsp; · &nbsp; 24 December 2026

This edition builds on [TamaNest 1.16.2 by WavieGotchi](https://github.com/WavieGotchi/TamaNest/commit/a14c974af86c076c92f7e4895197fee206207556). Use [R26 PIX13](#previous-editions) for Tamagotchi Pix.

## Choose your board

| Waveshare ESP32-S3 | Full firmware for ESPConnect | App-only update from source |
| --- | --- | --- |
| **AMOLED 2.16″** · 480 × 480 | [**TamaNest_AMOLED216.bin** ↓](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.16.2-r15/TamaNest_AMOLED216.bin) | `FAST_UPDATE.cmd` |
| **LCD 1.54″** · 240 × 240 | [**TamaNest_LCD154.bin** ↓](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.16.2-r15/TamaNest_LCD154.bin) | `FAST_UPDATE_LCD.cmd` |

[Full R15 source ZIP](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.16.2-r15/TamaNest_R15_Source.zip) · [R14 → R15 incremental ZIP](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.16.2-r15/TamaNest_R14_to_R15.zip) · [SHA-256](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.16.2-r15/SHA256SUMS) · [Build on Windows](https://github.com/Rurounik/TamaNest/tree/wavie-1.16.2-r15#build-on-windows)

> [!IMPORTANT]
> Back up your saves. In ESPConnect, flash **one full image** for your display over USB at **`0x0`**. This writes the bootloader and partition table, resets the active OTA slot and may reset settings. Use these images only over USB. Supply your own ROMs and BIOS files.

### What's in R15

- **Digimon Bank** stores the backup partner and keeps the active partner in play. Browse by edition, inspect stats and swap with a stored partner. Withdrawals and swaps check the original edition and update its album.
- **Digidex** records each player's collection, including Pendulum Color 8 and 9.
- **Both displays** redraw smaller areas in the Bank and during clock transitions. On button wake, the screen waits for the game image to reduce flashing.

[Games and setup](https://github.com/Rurounik/TamaNest/tree/wavie-1.16.2-r15#supported-firmwares) · [microSD folders](https://github.com/Rurounik/TamaNest/tree/wavie-1.16.2-r15#sd-card) · [Release notes](https://github.com/Rurounik/TamaNest/blob/wavie-1.16.2-r15/docs/RELEASE_NOTES.md)

### Instalação em português

1. Faça uma cópia dos saves e do Bank. Baixe o BIN da sua tela na tabela acima.
2. Conecte a placa por USB. No ESPConnect, selecione esse único arquivo e grave em **`0x0`**. A gravação completa pode redefinir configurações. Use os BINs somente por USB.
3. Confira **RUROUNIK R15** no menu inicial. Em **Settings → Update**, aparece **R15 / 1.16.2**. O atualizador online segue o firmware da Wavie.

Para compilar no Windows, extraia o ZIP completo da R15. Rode `00_PREPARAR.cmd` uma vez e depois `01_BUILD_INCREMENTAL.cmd`. Os dois BINs ficam em `build/ESPConnect/`. Use o ZIP incremental apenas sobre a R14. Para atualizar só o aplicativo de uma instalação compatível, use o comando da sua tela na tabela.

## Previous editions

[R26 PIX13 · AMOLED 2.16″](https://github.com/Rurounik/TamaNest/releases/tag/amoled-r26-pix13) · [R45 · LCD 1.54″](https://github.com/Rurounik/TamaNest/tree/release-r45)

<details>
<summary>Downloads, guides and features for R26 PIX13 and R45</summary>

### [R26 PIX13](https://github.com/Rurounik/TamaNest/releases/tag/amoled-r26-pix13)

**AMOLED 2.16″** &nbsp; · &nbsp; 22 December 2026 &nbsp; · &nbsp; [**Full source ZIP ↓**](https://github.com/Rurounik/TamaNest/releases/download/amoled-r26-pix13/Rurounik_R45_AMOLED216_R26_PIX13_Fontes.zip) &nbsp; · &nbsp; [**Incremental ZIP ↓**](https://github.com/Rurounik/TamaNest/releases/download/amoled-r26-pix13/Rurounik_R45_AMOLED216_R26_PIX13_Incremental.zip)

**AMOLED highlights**

- **M!X** checks the clock, pet and call timers before sleeping. On battery, leave game speed at **1×** and let the game turn its screen off.
- **Digimon Color and Pendulum Color** wake just before the next minute. Turn on **GAME → CLOCK SYNC** to keep the game aligned with the board after sleep and Quick Menu pauses.
- **Pendulum Color** filters repeated motion and plays a shake sound when the game registers a hit.
- **Pix Wave 2 and Party** support timed sleep, button and touch wake, full-screen gestures and the virtual camera.

[Guia do PIX13 em português](https://github.com/Rurounik/TamaNest/blob/release-amoled-r26/docs/LEIA_ME_DigiNOW2.md)

**Updating from PIX5 through PIX12?** Extract the incremental ZIP over your AMOLED project folder. Keep the SDK, build cache and microSD. Close the serial monitor, connect one board and run `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. For earlier versions, start with the full source ZIP.

[M!X sleep](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#mx-light-sleep) · [Pix controls](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#pix-controls) · [Audio and USB diagnostics](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#pix-audio-and-usb-diagnostics) · [Digimon controls](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#digimon-controls) · [Tamagotchi Friends](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#tamagotchi-friends)

### R26 PIX13 and R45 downloads

| Waveshare display | Edition | Get the source | Set up |
| --- | --- | --- | --- |
| **AMOLED 2.16″** · 480 × 480 | [R26 PIX13](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26) | [Download ZIP](https://github.com/Rurounik/TamaNest/releases/download/amoled-r26-pix13/Rurounik_R45_AMOLED216_R26_PIX13_Fontes.zip) | [Windows guide](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#build-on-windows) |
| **LCD 1.54″** · 240 × 240 | [R45](https://github.com/Rurounik/TamaNest/tree/release-r45) | [Download ZIP](https://github.com/Rurounik/TamaNest/archive/refs/heads/release-r45.zip) | [Build guide](https://github.com/Rurounik/TamaNest/tree/release-r45#build-from-source) |

> [!IMPORTANT]
> Use the ZIP for your display. GitHub's **Code → Download ZIP** on `main` downloads the upstream base. Both editions above ship as source code and require a build. Bring your own game dumps and any required internal ROMs.

### R26 PIX13 and R45 features

| Feature | AMOLED · R26 | LCD · R45 |
| --- | --- | --- |
| R45 Classics | Vintage, Connection and classic Digimon | Vintage, Connection and classic Digimon |
| Colour Tamagotchi | Plus Color through 4U+, M!X and ON/Meets | Plus Color through 4U+ and ON/Meets |
| Tamagotchi Pix | Wave 2 and Pix Party (Sonix) | — |
| Digimon Color and Pendulum Color | 17 editions | — |
| Wireless highlights | ESP-NOW for game links, BLE for compatible apps | 4U / 4U+ BLE and Touch Spot |

See [the connection guide](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#connect-two-handhelds) for local battles and exchanges. The [PIX13 test report](https://github.com/Rurounik/TamaNest/blob/release-amoled-r26/docs/TESTES_DigiNOW2.txt) covers simulated sleep, clock accuracy and game connections. Battery life on the physical board still needs measurement.

</details>

## Credits

**Rurounik** is an independent modification of [TamaNest by WavieGotchi](https://github.com/WavieGotchi/TamaNest). The emulator builds on [TamaEmu by maragotchi](https://github.com/maragotchi/tamaemu) and [Paramix Studio by mameise](https://github.com/mameise/Paramix-Studio). R15 and the R26 AMOLED edition use [Fakonov's GPCE4 port and code from MAME](https://github.com/Rurounik/TamaNest/blob/release-amoled-r26/components/dmc/ORIGIN.md). The Pix core adapts the Sonix machine from [TamaCube by maragotchi](https://github.com/maragotchi/tamacube/tree/051a652308737c4a21d20c64f2577df758bd77bb/firmware/pix/pc_core) under GPL-3.0.

[R15 source](https://github.com/Rurounik/TamaNest/tree/wavie-1.16.2-r15) · [R15 notices](https://github.com/Rurounik/TamaNest/blob/wavie-1.16.2-r15/NOTICE.md) · [R26 AMOLED source](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26) · [R45 LCD source](https://github.com/Rurounik/TamaNest/tree/release-r45) · [Base source](https://github.com/Rurounik/TamaNest/tree/main) · [GPL-3.0](LICENSE) · [Notices](NOTICE.md)

<details>
<summary>Full credits and licence terms</summary>

TamaNest by **WavieGotchi** (https://github.com/WavieGotchi). Copyright (C) 2026 WavieGotchi.
TamaNest is free software under the **GNU GPL-3.0**.

- Source code: https://github.com/WavieGotchi/TamaNest
- Community: https://discord.gg/X9EURyrZmZ
- Emulator core: based on **TamaEmu** by maragotchi (https://github.com/maragotchi/tamaemu, GPL-3.0) and the embedded core of
  **Paramix Studio** by mameise (https://github.com/mameise/Paramix-Studio, GPL-3.0), extended
  with a generated threaded interpreter and native graphics routines.
- Meets/On core: the T18 core of **Paramix Studio** (T18Emu) by mameise (GPL-3.0), with TamaNest's translator to
  ESP32 code and native routines.
- Classic cores: the E0C6200 and GPL191X interpreters by **Rurounik**, written after **BrickEmuPy** by azya52
  (https://github.com/azya52/BrickEmuPy, CC0); the Connection V3 and Tama-Go / Friends cores of **Paramix Studio**
  by mameise (GPL-3.0; the V3 core after BrickEmuPy, the Tama-Go core a port of **tamago** by asterick), and
  mameise's icons for those three toys.
- Thanks to **Rurounik** for the classic toys and their extras (Digimon battles, Tama-Go figures, Friends Bump, the
  AUDIO modes, the classic palettes, case taps, the Connection V3 restart, the D-Tector's step counter and touch
  inputs), the MyMeets Bluetooth design, the button queue idea, the Meets/On drawing and speed-up ideas and findings
  for the LCD 1.54 (from their own port to that board).
- Fonts: **Press Start 2P** (CodeMan38) and **Silkscreen** (Jason Kottke), SIL Open Font License 1.1.
- Installer: **ESP Web Tools** (Apache-2.0), and Google's **web-serial-polyfill** (Apache-2.0) for Android.
  USB drive: Espressif **esp_tinyusb**.
- Board support: Waveshare / Espressif ESP-IDF (the LCD 1.54 board support is TamaNest's own, with pins and panel
  set-up from Waveshare's examples).

See [NOTICE.md](NOTICE.md) for all credits and the additional licence terms (keep the credits and the About screen, mark
modified versions, do not use the TamaNest name for them).

Not affiliated with or endorsed by Bandai. Tamagotchi is a trademark of Bandai. Please only use ROMs of toys you own.

</details>
