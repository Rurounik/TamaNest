<p align="center">
  <img src="docs/tamanest.png" width="100%" alt="TAMANEST · Pochitchi and Kuchipatchi on Waveshare ESP32-S3 handhelds">
</p>

<p align="center">
  <a href="#build-on-windows"><strong>Build on Windows</strong></a> &nbsp; · &nbsp;
  <a href="docs/RELEASE.md">Release notes</a> &nbsp; · &nbsp;
  <a href="docs/LEIA_ME_DigiNOW2.md">Guia em português</a> &nbsp; · &nbsp;
  <a href="https://github.com/Rurounik/TamaNest/tree/release-r45">LCD 1.54″ edition</a>
</p>

# R26 PIX13 · AMOLED 2.16″

**Waveshare ESP32-S3-Touch-AMOLED-2.16** &nbsp; · &nbsp; 480 × 480 &nbsp; · &nbsp; ESP-IDF 6.1 &nbsp; · &nbsp; 22 December 2026

**Digimon Color and Pendulum Color now keep checking the board clock.** Enable **GAME → CLOCK SYNC** for each game you want to follow TamaNest. PIX13 also checks the time after the Quick Menu closes. Your existing preference is preserved.

**M!X uses timed light sleep on battery.** The firmware wakes ahead of the next clock minute, pet minute or recurring call. Your saves and microSD layout stay the same.

[Build on Windows](#build-on-windows) · [microSD](#set-up-your-microsd) · [Pix](#pix-controls) · [Digimon](#digimon-controls) · [Wireless](#connect-two-handhelds) · [Tests](#verification)

## M!X light sleep

Play at **1×** on battery and let the game turn its screen off. This works with 20th Anniversary, Dream, Gift, Melody, Sanrio and Spacy. No setting is required. The pet’s minute can start between two calendar minutes, so the device may wake twice in a minute. A silent check leaves the panel dark. A button wakes the game early.

The scheduler uses the Digimon wake margin and replays quiet time up to the next native interrupt. Screen activity or audio returns the game to normal speed. The previous short waits remain available during USB use, charging, low battery, connections and uncertain clock states. Reconnect USB in the same session to inspect the `[NEST] MIX` counters with `TN4U_CHECK_R08.cmd`.

## Pendulum Color

**Pendulum Color plays the original PIX9 shake at a higher volume.** Set SOUND to 50% and the game volume to high to match the approved preview. The effect lasts 320 ms in all nine editions. Leave the microSD as it is.

Shake during **COUNT!** or when the egg accepts movement. The first impulse starts a swing. The return prepares the next one. Continuous strokes need at least 136 ms between starts. After a pause you can change direction. A short press of **A+B+C** still gives one manual swing while input is active.

Each contact the game accepts triggers one swing. Both sounds within the swing come from the same wrist movement. The mixer crossfades for 3 ms when another swing arrives before the previous one finishes. Both volume controls and the native buzzer profile still apply.

## Digimon light sleep

With **CLOCK SYNC** on at **1×**, the game compares its time with the board during existing wakes and about every 15 seconds while running at a safe screen. Typical drift changes the amount of quiet time to replay. Opening the Quick Menu still pauses the pet. On return, the clock follows the board again at the next safe opportunity. Keep sync off to retain a deliberately different game time, including after using fast clock in debug mode.

On battery at **1×**, let the game turn off its own screen. After 350 ms of inactivity, TamaNest uses the native half-second clock and the remaining time on the 2 Hz timer to find the next minute. At 12:34:15 with 45 seconds left, the first wake is scheduled for 12:34:59.400. The CPU replays quiet steps in the background and is ready for the 12:35:00 check. The margin adapts to the cost of recovery. Pressing a button wakes the device early and the next sleep uses the remaining time.

The emulator executes every guest step. When an alert begins, the game runs at its normal speed. Automatic saves wait for an unattended call to finish. The Quick Menu still pauses play. USB power, charging, low battery, accelerated game time, an active link or a pendulum reading keep the device awake. If the native clock phase is uncertain or the interval is too short, emulation continues with the panel off.

To inspect the result, reconnect USB in the same game and run `TN4U_CHECK_R08.cmd`. In the `[NEST]` output, `lead_ms` is the last planned margin, `cost_ms_s` is the recovery allowance per second of sleep and `late` counts recoveries that finished after their target. Only the computer writes the log.

**Pix Wave 2 and Party** keep their fixed 60-second timer, physical buttons and touch wake. The Pix component, session and USB monitor are the PIX6 versions.

## Pix controls

Put your extracted Wave 2 and Party images in `roms/PIX/` on the microSD card. You can use custom filenames with a `.bin` extension. Keep existing filenames for saved games. Open **COLOUR TMGC → TMGC PIX**. With only one game installed, select its name directly. The emulator recognises these two Sonix releases. The original first-generation Pix is outside this build.

| Action | Control |
| --- | --- |
| Press A, B or C | Use the physical keys or tap the left, middle or right third of the screen at any height. |
| Scroll letters or icons | Hold physical **A** with the letter strip or icon grid open. **GAME → FAST MENUS** enables repeat. Touch and minigame controls keep their normal behaviour. |
| Swipe | Slide across the screen in either direction. **Quick Menu → PIX FUNCTIONS** also offers **SWIPE LEFT** and **SWIPE RIGHT**. |
| Open the Quick Menu | Hold physical **C** alone for 2 seconds. A short release sends C to the game. |
| Take a picture | Press **A+B** together or choose **PIX FUNCTIONS → SHUTTER**. Press **A+B+C** together to send all three pads. |
| Pick ingredients | With the camera live, tap a swatch above the picture. Each selection fills the virtual camera and takes one photo automatically. |

Choose red, yellow, blue, white or black. For a second ingredient, wait for the camera to return and tap the next colour. Only the swatch strip takes priority over the three touch zones while the camera is active. **PIX FUNCTIONS → PIX CAMERA** also works with the physical keys. It offers the colour chart, individual colours and an optional `pix_camera.jpg` at the root of the card (baseline JPEG, up to 512 KiB, 320 × 240 recommended).

### Pix Quick Menu

Hold physical **C** for two seconds. Choose **PIX FUNCTIONS** for the camera, shutter and both swipe directions. Use **BRIGHTNESS** and **SOUND** to adjust the panel and speaker.

| Menu | What it does |
| --- | --- |
| **DISPLAY** and **BORDER** | Choose 1× to 3× scale, saturation from 50% to 200%, LCD colours and a frame. At 2× and 3× you can also adjust pixel effects and their strength. |
| **GAME → AUDIO** | Each game starts on **ENHANCED**. Choose **ORIGINAL**, **FILTERED**, **ENHANCED** or **PIEZO**. The handheld remembers the choice for each ROM. |
| **GAME** | **FAST MENUS** defaults to on for Pix and honours a saved preference. Switch it off for native holds. Higher game speeds mute the speaker and advance the pet’s age. **CLOCK SYNC** starts off. Sync sets the time of day and keeps the game date. |
| **EZTOOLS** | At 1×, return home with the pet awake and healthy. **EZCARE** refills food and happiness. **EZGOTCHI** edits points. **EZGROW** advances the next growth timer if a stage is available. |
| **SCREENSHOT IN 3S** | Resume the game and capture the screen after three seconds. |
| **RESTART ROM** | Reboot the toy with its flash data intact. Unsaved activity in RAM can be lost. |

**SAVE NOW** and **SAVE AND EXIT** store the current session in `saves/`. After a clear view of the pet at home, saving also updates its transparent portrait in the game list. Menus and camera scenes keep the last good portrait. **EXPORT SAVE** writes a separate copy in `exports/`. Keep each ROM filename distinct and unchanged. Source images stay read-only.

### Pix audio and USB diagnostics

PIX5 shortens the wait for individual buttons and uses spare processing time to speed up quiet steps during menu input. It gives the emulator stack priority in internal RAM and preloads common pages for **Feed → Fridge** and **Go Out → Explore**. A pressure signal from the audio queue can defer a screen update. The speaker can sustain the current note for up to 80 ms during a short stall. Longer stalls can still cause a gap.

**Go Out → Explore** reuses camera rows. If the emulator falls behind while the virtual picture is stationary, the sensor repeats it twice per second instead of four times. Input, a colour selection or a shutter request restores the normal sensor rate. The normal clock is 75 ticks per second with a 60 Hz display target.

Close any other serial monitor. With one handheld connected by USB, run `TN4U_CHECK_R08.cmd` in the project folder. Play with the screen awake for 30–60 seconds, then press **Enter** to stop. The computer saves `PIX6_USB_*.log` next to the command. The microSD receives no diagnostic files. Look for `[PIX]` lines with `speed` near 100%, `gaps=0` and `drop=0`. The `hold_ms` field shows how much audio the timer supplied during a shortage. The `trim_ms` field counts excess silence removed during recovery. At launch, check `stack=internal` or `stack=psram`. During a short menu boost, `speed` may exceed 100% and `nav_ms` records the time gained.

## Tamagotchi Friends

BUMP now keeps the same player name and friends through evolution. **Exchange → Give** opens the friend selector after you choose a gift. **Text** keeps the recipient selected in the game. The original limit of five daily BUMPs and the optional Unlimited setting remain available.

Keep your existing microSD card and load your usual save. On first load, TamaNest can recover older virtual contacts when their IDs and full names still match the native friend list. It leaves the old files in place.

## Digimon menus

Hold **C** alone for **2 seconds** to open the **TamaNest Quick Menu**. To open the **Digimon settings**, tap **B+C** together at home with no icon selected. A short **C** still goes back. The native **A+B+C → B+C** debug sequence keeps priority.

Open **Display** to see the current picture and colour samples. **LCD Colours** updates the preview immediately. In **Saturation**, use **A** to decrease, **B** to increase and **C** to keep the setting. The game stays paused. **Border** previews the shell at 4× when the game uses 5× full screen.

## Digimon editions

| Family | Supported editions |
| --- | --- |
| **Digimon Color** | Ver. 1–5, Godzilla, Monster Hunter and Xros Wars |
| **Pendulum Color** | 0–7 and Godzilla |

The game list shows the current Digimon with a transparent background. The Quick Menu lets you adjust borders, saturation, LCD colours and pixel effects. Each family has its own piezo sound profile, and Xros Wars switches profiles by sound cue.

## Build on Windows

If you already have the **R26 PIX5 through PIX12 source** and a compatible device, extract the incremental ZIP over the project root. Keep the SDK and build cache. Close the serial monitor, connect one device and run `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. For a fresh source folder, follow these steps.

1. Install **Git** and **Python 3**. Extract the complete PIX13 source into a separate AMOLED folder.
2. Open that folder and run `MULTIBOOT_BUILD.cmd`. The first build installs ESP-IDF 6.1 if needed. Keep the generated SDK and build folders for subsequent builds.
3. Close the serial monitor and connect **one board** with a USB data cable. Run `MULTIBOOT_CHECK.cmd` to inspect the installation and partition layout without writing.
4. If the check passes, run `MULTIBOOT_UPDATE_FAST.cmd`. Confirm **R26 PIX13** in **Settings → Update**.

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
| Tamagotchi Pix Wave 2 and Pix Party | `roms/PIX/` | — |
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

Run `python3 tests/mix_day.py /path/to/your/MIX/*.bin` on Linux with personal images. Across six paired 24-hour simulations, all 8,640 pet samples, 798 screen activations and 2,028 sound starts matched continuous play. Timing differences for the recorded transitions were at most 1 µs in guest time. These results cover the simulated playthroughs. Physical wake latency and battery life require the handheld.

[Current test report](docs/TESTES_DigiNOW2.txt) · [Source audit](SOURCE_AUDIT.json) · [Test programs](tests/)

The nine Pendulum Color images passed host checks at the egg and in training with the game volume off, low and high. Run `python3 tests/test_penc_feedback.py` to check the sensor filter and verify the full five-second shake preview sample for sample without ROMs. Physical sensitivity and speaker response still need testing on the board.

In the PIX7 replay of 24 simulated hours per Digimon cartridge, all 424 screen activations, 30,685 sound transitions and 221 state comparisons matched continuous execution. Further runs at different starting hours covered both Godzilla releases. These host tests do not measure physical battery life or GPIO latency.

Both Pix images booted on Linux, generated audio, used the virtual camera and resumed a PIX4 save. See the [host tests](docs/TESTES_DigiNOW2.txt) for the camera and audio checks. The Party cooking replay reached **EAT / FRIDGE** with simulated swipes. Run `PIX_ROMS=/path/to/your/dumps python3 tests/test_pix.py` to exercise both images locally with test files named `spi_v3.BIN` and `spi_party.BIN`. These names are specific to the test script. ESP-IDF linking, hardware speed, touch response and speaker quality remain unverified.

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

- The Pix component adapts the [TamaCube Sonix machine by maragotchi](https://github.com/maragotchi/tamacube/tree/051a652308737c4a21d20c64f2577df758bd77bb/firmware/pix/pc_core) under GPL-3.0.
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
