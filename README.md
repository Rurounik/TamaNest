<p align="center">
  <img src="docs/tamanest.png" width="100%" alt="TAMANEST · Pochitchi and Kuchipatchi on Waveshare ESP32-S3 handhelds">
</p>

<p align="center">
  <a href="#build-on-windows"><strong>Build on Windows</strong></a> &nbsp; · &nbsp;
  <a href="docs/RELEASE.md">Release notes</a> &nbsp; · &nbsp;
  <a href="docs/LEIA_ME_DigiNOW2.md">Guia em português</a> &nbsp; · &nbsp;
  <a href="https://github.com/Rurounik/TamaNest/tree/release-r45">LCD 1.54″ edition</a>
</p>

# R26 DigiNOW2.4 · AMOLED 2.16″

**Waveshare ESP32-S3-Touch-AMOLED-2.16** &nbsp; · &nbsp; 480 × 480 &nbsp; · &nbsp; ESP-IDF 6.1 &nbsp; · &nbsp; 21 December 2026

Raise a virtual pet, save its progress to microSD and connect two handhelds from the games' own menus. This edition pairs **R45 Classics** with colour Tamagotchi, M!X, ON/Meets, **Digimon Color** and **Pendulum Color**.

[Build on Windows](#build-on-windows) · [microSD](#set-up-your-microsd) · [Buttons](#digimon-controls) · [Wireless](#connect-two-handhelds) · [Tests](#verification)

## Tamagotchi Friends

BUMP now keeps the same player name and friends through evolution. **Exchange → Give** opens the friend selector after you choose a gift. **Text** keeps the recipient selected in the game. The original limit of five daily BUMPs and the optional Unlimited setting remain available.

Keep your existing microSD card and load your usual save. On first load, TamaNest can recover older virtual contacts when their IDs and full names still match the native friend list. It leaves the old files in place.

## Digimon menus

Hold **C** alone for **2 seconds** to open the **TamaNest Quick Menu**. To open the **Digimon settings**, tap **B+C** together at home with no icon selected. A short **C** still goes back. The native **A+B+C → B+C** debug sequence keeps priority.

Open **Display** to see the current picture and colour samples. **LCD Colours** updates the preview immediately. In **Saturation**, use **A** to decrease, **B** to increase and **C** to keep the setting. The game stays paused. **Border** previews the shell at 4× when the game uses 5× full screen.

## What's in DigiNOW2.4

| Family | Supported editions |
| --- | --- |
| **Digimon Color** | Ver. 1–5, Godzilla, Monster Hunter and Xros Wars |
| **Pendulum Color** | 0–7 and Godzilla |

The game list shows the current Digimon with a transparent background. The Quick Menu lets you adjust borders, saturation, LCD colours and pixel effects. Each family has its own piezo sound profile, and Xros Wars switches profiles by sound cue.

## Build on Windows

1. Install **Git** and **Python 3**. Extract the complete DigiNOW2.4 source into a separate AMOLED folder. For an existing DigiNOW2, DigiNOW2.1, DigiNOW2.2 or DigiNOW2.3 build, extract the incremental ZIP over the project root and run `MULTIBOOT_BUILD_UPDATE_FAST.cmd` on one compatible device.
2. Open that folder and run `MULTIBOOT_BUILD.cmd`. The first build installs ESP-IDF 6.1 if needed. Keep the generated SDK and build folders for subsequent builds.
3. Close the serial monitor and connect **one board** with a USB data cable. Run `MULTIBOOT_CHECK.cmd` to inspect the installation and partition layout without writing.
4. If the check passes, run `MULTIBOOT_UPDATE_FAST.cmd`. Confirm **R26 DIGINOW2.4** in **Settings → Update**. Repeat the check and update for the other board.

> [!IMPORTANT]
> The USB updater requires an existing compatible AMOLED installation. If the check fails, stop and read the reported error. Blank boards need an initial installation. Keep the LCD and AMOLED builds in separate folders.

<details>
<summary>Incremental builds and command reference</summary>

| Command | What it does |
| --- | --- |
| `MULTIBOOT_BUILD_INCREMENTAL.cmd` | Rebuilds from the existing cache without flashing. |
| `MULTIBOOT_BUILD_UPDATE_FAST.cmd` | Rebuilds and updates one compatible device over USB. |
| `MULTIBOOT_UPDATE_FAST.cmd` | Reuses a validated build for another compatible device. |
| `MULTIBOOT_CHECK.cmd` | Checks the board and its OTA layout without changing flash. |

Keep `.wavie-sdk`, `.wavie-tools`, `managed_components`, `sdkconfig.amoled216` and `build-amoled216`. The USB updater writes the inactive application slot and updates OTA selection metadata.

</details>

## Set up your microSD

Use your own compatible game dumps. Keep both 64 KiB internal ROMs on the card when playing both Digimon families. Each Digimon cartridge image is 8 MiB. Give the two Godzilla files different names so their saves stay separate.

| System | Game folder | Required internal ROM |
| --- | --- | --- |
| Digimon Color | `roms/DMC/` | `bios/internal_rom_221017A.bin` |
| Pendulum Color | `roms/PENC/` | `bios/internal_rom_231024A.bin` |
| Tamagotchi M!X | `roms/MIX/` | — |
| Other colour Tamagotchi and ON/Meets | `roms/` | — |
| R45 Classics | `classics/roms/` | See [model filenames](main/our_classics/classic_runtime.inc) |

Choose **COLOUR TMGC** to open a Digimon game. Saves live in `saves/`. To refresh an old preview, let your Digimon appear at home and select **SAVE NOW**.

## Digimon controls

| Action | Buttons |
| --- | --- |
| Open the TamaNest Quick Menu | Hold **C** alone for **2 seconds**. |
| Open the Digimon settings | Tap **B+C** together at home with no icon selected. |
| Go back in the game | Tap and release **C**. |
| Speed up the game clock | At home with the clock closed, press **A+B+C**, release, then press **B+C**. |
| Open the native debug menu | Repeat the sequence on **Status → Age / Weight** with the weight visible. |
| Register a manual swing | During **COUNT!** on Pendulum Color, press and release **A+B+C**. |

No USB cable or jumper is needed for debug commands. Keep **Game Speed** at **1×**. Advancing the clock also affects hunger and care. For the next growth check, see [TIMER → GROWTM](docs/LEIA_ME_DigiNOW2.md#chegar-rapidamente-à-batalha).

For a clean image, set **LCD Colours** and **LCD Effect** to **Off** and **Saturation** to **100%**. At 2× and above, Grid, Matrix and Stripe each have three intensity levels. Borders fit at 1×–4×. At 5× the game fills the screen.

## Connect two handhelds

Use matching versions on both devices. Open the matching activity, wait for both screens to be ready and **tap B on one device**. For a Digimon battle, make sure both pets are eligible and have enough DP.

| Pair | Select in the game |
| --- | --- |
| Digimon Color ↔ Pendulum Color | DMC fourth icon → **ツウシン**. PenC **Battle → Connect → Digimon**. |
| Two Pendulum Color devices | **Pendulum** on both for a battle, or **Jogres → Connect** on both for Jogres. |
| Xros Wars | **Xros** on both for the dedicated mode. Choose **Digimon** for cross-play. |
| M!X or ON/Meets | Use the game's usual connection screens. Choose complementary roles for trades. ON and Meets can exchange compatible gifts in both directions. |

The handhelds communicate directly over ESP-NOW on channel 6. The local link is unencrypted, so keep only the intended pair nearby. ON/Meets **App** and **Online** use Bluetooth LE. The 4U and 4U+ app and Touch Spot modes also use BLE.

## Verification

[Current test report](docs/TESTES_DigiNOW2.txt) · [Source audit](SOURCE_AUDIT.json) · [Test programs](tests/)

Friends passed 324 simulated connections across 36 character IDs. A separate growth test reconnected the same friend as a child, teen and adult after reloading the save.

Linux replay tests covered **472 paired cases** with normal growth and the same **472** with the debug timer. The radio and panel were simulated. Physical RF performance and a final ESP-IDF build still need verification. Collaboration editions use experimental compatibility mappings.

<details>
<summary>Run the host checks without game files</summary>

With Python 3 and GCC installed, run these commands from the project root on Linux.

```sh
python3 -m unittest discover -s tests -p 'test_*.py'
python3 -m unittest test_update_fast
```

The [test report](docs/TESTES_DigiNOW2.txt) lists additional replay commands for your own dumps.

</details>

## Credits

This **Rurounik** edition is an independent modification of [TamaNest 1.12.0 by WavieGotchi](https://github.com/WavieGotchi/TamaNest). It builds on [TamaEmu by maragotchi](https://github.com/maragotchi/tamaemu), [Paramix Studio by mameise](https://github.com/mameise/Paramix-Studio) and [R45 Classics](https://github.com/Rurounik/TamaNest/tree/release-r45).

[DigiNOW2 base source](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26) · [GPL-3.0](LICENSE) · [Notices](NOTICE.md) · [Digimon core credits](components/dmc/ORIGIN.md)

<details>
<summary>Full credits and licence terms</summary>

- The Digimon Color component adapts Fakonov's GPCE4 emulator and code from MAME. The unSP CPU is credited to Segher Boessenkool, Ryan Holtz and David Haywood. [Source and licensing](components/dmc/ORIGIN.md).

TamaNest by **WavieGotchi** (https://github.com/WavieGotchi). Copyright (C) 2026 WavieGotchi.
TamaNest is free software under the **GNU GPL-3.0**.

- R12 base source: https://github.com/Rurounik/TamaNest/tree/release-amoled-r12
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

See [NOTICE.md](NOTICE.md) for all credits and the additional licence terms (keep the credits and the About screen, mark
modified versions, do not use the TamaNest name for them).

Not affiliated with or endorsed by Bandai. Tamagotchi is a trademark of Bandai. Please only use ROMs of toys you own.

</details>
