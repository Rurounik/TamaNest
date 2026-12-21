<p align="center">
  <img src="docs/tamanest.png" width="100%" alt="TAMANEST · Pochitchi and Kuchipatchi on Waveshare ESP32-S3 handhelds">
</p>

<p align="center">
  <a href="#choose-your-board"><strong>Downloads</strong></a> &nbsp; · &nbsp;
  <a href="https://github.com/Rurounik/TamaNest/releases/latest">Release notes</a> &nbsp; · &nbsp;
  <a href="https://github.com/Rurounik/TamaNest/blob/release-amoled-r26/docs/LEIA_ME_DigiNOW2.md">Guia em português</a> &nbsp; · &nbsp;
  <a href="#credits">Credits</a>
</p>

## Latest · [R26 DigiNOW2.4](https://github.com/Rurounik/TamaNest/releases/tag/amoled-r26-diginow2.4)

**AMOLED 2.16″** &nbsp; · &nbsp; 21 December 2026 &nbsp; · &nbsp; [**Full source ZIP ↓**](https://github.com/Rurounik/TamaNest/releases/download/amoled-r26-diginow2.4/Rurounik_R45_AMOLED216_R26_DigiNOW2_4_Fontes.zip) &nbsp; · &nbsp; [**Incremental ZIP ↓**](https://github.com/Rurounik/TamaNest/releases/download/amoled-r26-diginow2.4/Rurounik_R45_AMOLED216_R26_DigiNOW2_4_Incremental.zip)

**Tamagotchi Friends** keeps the same friends as your pet grows up. BUMP works in adulthood, Exchange opens the friend picker after you select a gift, and Text recognises special contacts. Keep your microSD and open your usual save to recover verified virtual friends.

**Digimon Color and Pendulum Color** support 17 editions with local battles and Jogres over ESP-NOW. Hold **C** for two seconds for the TamaNest Quick Menu, or tap **B+C** at home with no icon selected for the Digimon settings. Preview LCD colours, saturation and borders while the game is paused.

Updating from DigiNOW2, 2.1, 2.2 or 2.3? Extract the incremental ZIP over the AMOLED project folder and run `MULTIBOOT_BUILD_UPDATE_FAST.cmd` with one compatible board connected.

## Choose your board

| Waveshare display | Edition | Get the source | Set up |
| --- | --- | --- | --- |
| **AMOLED 2.16″** · 480 × 480 | [R26 DigiNOW2.4](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26) | [Download ZIP](https://github.com/Rurounik/TamaNest/releases/download/amoled-r26-diginow2.4/Rurounik_R45_AMOLED216_R26_DigiNOW2_4_Fontes.zip) | [Windows guide](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#build-on-windows) |
| **LCD 1.54″** · 240 × 240 | [R45](https://github.com/Rurounik/TamaNest/tree/release-r45) | [Download ZIP](https://github.com/Rurounik/TamaNest/archive/refs/heads/release-r45.zip) | [Build guide](https://github.com/Rurounik/TamaNest/tree/release-r45#build-from-source) |

> [!IMPORTANT]
> Use the ZIP for your display. GitHub's **Code → Download ZIP** on `main` downloads the upstream base. Both editions above ship as source code and require a build. Bring your own game dumps and any required internal ROMs.

## What runs where?

| Feature | AMOLED · R26 | LCD · R45 |
| --- | --- | --- |
| R45 Classics | Vintage, Connection and classic Digimon | Vintage, Connection and classic Digimon |
| Colour Tamagotchi | Plus Color through 4U+, M!X and ON/Meets | Plus Color through 4U+ and ON/Meets |
| Digimon Color and Pendulum Color | 17 editions | — |
| Wireless highlights | ESP-NOW for game links, BLE for compatible apps | 4U / 4U+ BLE and Touch Spot |

For a first battle, open [the connection guide](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#connect-two-handhelds). The [DigiNOW2.4 test report](https://github.com/Rurounik/TamaNest/blob/release-amoled-r26/docs/TESTES_DigiNOW2.txt) covers 324 Friends connections and two runs of 472 paired Digimon cases on Linux. Physical radio performance still needs testing on two boards.

## Credits

**Rurounik** is an independent modification of [TamaNest by WavieGotchi](https://github.com/WavieGotchi/TamaNest). The emulator builds on [TamaEmu by maragotchi](https://github.com/maragotchi/tamaemu) and [Paramix Studio by mameise](https://github.com/mameise/Paramix-Studio). The AMOLED edition also uses [Fakonov's GPCE4 port and code from MAME](https://github.com/Rurounik/TamaNest/blob/release-amoled-r26/components/dmc/ORIGIN.md).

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
