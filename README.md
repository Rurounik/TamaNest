<p align="center">
  <img src="docs/tamanest.png" width="100%" alt="TAMANEST · Pochitchi and Kuchipatchi on Waveshare ESP32-S3 handhelds">
</p>

<p align="center">
  <a href="#choose-your-board"><strong>Downloads</strong></a> &nbsp; · &nbsp;
  <a href="https://github.com/Rurounik/TamaNest/releases/latest">Release notes</a> &nbsp; · &nbsp;
  <a href="https://github.com/Rurounik/TamaNest/blob/release-amoled-r26/docs/LEIA_ME_DigiNOW2.md">Guia em português</a> &nbsp; · &nbsp;
  <a href="#credits">Credits</a>
</p>

## Latest · [R26 PIX13](https://github.com/Rurounik/TamaNest/releases/tag/amoled-r26-pix13)

**AMOLED 2.16″** &nbsp; · &nbsp; 22 December 2026 &nbsp; · &nbsp; [**Full source ZIP ↓**](https://github.com/Rurounik/TamaNest/releases/download/amoled-r26-pix13/Rurounik_R45_AMOLED216_R26_PIX13_Fontes.zip) &nbsp; · &nbsp; [**Incremental ZIP ↓**](https://github.com/Rurounik/TamaNest/releases/download/amoled-r26-pix13/Rurounik_R45_AMOLED216_R26_PIX13_Incremental.zip)

### What's new on AMOLED

- **M!X** checks the clock, pet and call timers before sleeping. On battery, leave game speed at **1×** and let the game turn its screen off.
- **Digimon Color and Pendulum Color** wake just before the next minute. Turn on **GAME → CLOCK SYNC** to keep the game aligned with the board after sleep and Quick Menu pauses.
- **Pendulum Color** filters repeated motion and plays a shake sound when the game registers a hit.
- **Pix Wave 2 and Party** support timed sleep, button and touch wake, full-screen gestures and the virtual camera.

**Updating from PIX5 through PIX12?** Extract the incremental ZIP over your AMOLED project folder. Keep the SDK, build cache and microSD. Close the serial monitor, connect one board and run `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. For earlier versions, start with the full source ZIP.

[M!X sleep](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#mx-light-sleep) · [Pix controls](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#pix-controls) · [Audio and USB diagnostics](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#pix-audio-and-usb-diagnostics) · [Digimon controls](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#digimon-controls) · [Tamagotchi Friends](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#tamagotchi-friends)

## Choose your board

| Waveshare display | Edition | Get the source | Set up |
| --- | --- | --- | --- |
| **AMOLED 2.16″** · 480 × 480 | [R26 PIX13](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26) | [Download ZIP](https://github.com/Rurounik/TamaNest/releases/download/amoled-r26-pix13/Rurounik_R45_AMOLED216_R26_PIX13_Fontes.zip) | [Windows guide](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#build-on-windows) |
| **LCD 1.54″** · 240 × 240 | [R45](https://github.com/Rurounik/TamaNest/tree/release-r45) | [Download ZIP](https://github.com/Rurounik/TamaNest/archive/refs/heads/release-r45.zip) | [Build guide](https://github.com/Rurounik/TamaNest/tree/release-r45#build-from-source) |

> [!IMPORTANT]
> Use the ZIP for your display. GitHub's **Code → Download ZIP** on `main` downloads the upstream base. Both editions above ship as source code and require a build. Bring your own game dumps and any required internal ROMs.

## What runs where?

| Feature | AMOLED · R26 | LCD · R45 |
| --- | --- | --- |
| R45 Classics | Vintage, Connection and classic Digimon | Vintage, Connection and classic Digimon |
| Colour Tamagotchi | Plus Color through 4U+, M!X and ON/Meets | Plus Color through 4U+ and ON/Meets |
| Tamagotchi Pix | Wave 2 and Pix Party (Sonix) | — |
| Digimon Color and Pendulum Color | 17 editions | — |
| Wireless highlights | ESP-NOW for game links, BLE for compatible apps | 4U / 4U+ BLE and Touch Spot |

See [the connection guide](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#connect-two-handhelds) for local battles and exchanges. The [PIX13 test report](https://github.com/Rurounik/TamaNest/blob/release-amoled-r26/docs/TESTES_DigiNOW2.txt) covers simulated sleep, clock accuracy and game connections. Battery life on the physical board still needs measurement.

## Credits

**Rurounik** is an independent modification of [TamaNest by WavieGotchi](https://github.com/WavieGotchi/TamaNest). The emulator builds on [TamaEmu by maragotchi](https://github.com/maragotchi/tamaemu) and [Paramix Studio by mameise](https://github.com/mameise/Paramix-Studio). The AMOLED edition also uses [Fakonov's GPCE4 port and code from MAME](https://github.com/Rurounik/TamaNest/blob/release-amoled-r26/components/dmc/ORIGIN.md). The Pix core adapts the Sonix machine from [TamaCube by maragotchi](https://github.com/maragotchi/tamacube/tree/051a652308737c4a21d20c64f2577df758bd77bb/firmware/pix/pc_core) under GPL-3.0.

[AMOLED source](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26) · [LCD source](https://github.com/Rurounik/TamaNest/tree/release-r45) · [Base source](https://github.com/Rurounik/TamaNest/tree/main) · [GPL-3.0](LICENSE) · [Notices](NOTICE.md)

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
