# Rurounik R45 AMOLED 2.16 · R26 DigiNOW2

An unofficial firmware port for the **Waveshare ESP32-S3-Touch-AMOLED-2.16**. It combines the Rurounik R45 Classics engine with the colour and ON/Meets modes from [WavieGotchi's TamaNest 1.12.0](https://github.com/WavieGotchi/TamaNest/commit/2558e52c947878a46a6a9476f0db8de8cb0f1865).

[AMOLED R26 source](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26) · [AMOLED R12 base](https://github.com/Rurounik/TamaNest/tree/release-amoled-r12) · [Guia em português](LEIA_ME_DigiNOW2.md) · [LCD 1.54 source](https://github.com/Rurounik/TamaNest/tree/release-r45) · [Credits](#credits-and-licence)

## Digimon Color and Pendulum Color controls

On the home screen or the first **Status** page showing age and weight, press **A+B+C**, release, then press **B+C**. The cartridge advances its clock at home and opens its native debug menu on the age/weight page. To test a growth decision, select **TIMER → GROWTM**, press B to edit, A+C to set zero, B to confirm and C to return to the pet. Standard care and battle requirements still apply. No USB cable or jumper is needed.

Hold C alone for two seconds. **DISPLAY** includes independent LCD Colours, Saturation (50%–200%), size, pattern, intensity and button orientation. **BORDER** offers shell colours and pictures, food and strength, time and battery at 1X–4X. **GAME** groups audio, session speed and optional clock sync. The launcher preview uses the last valid pet layer at home. The screenshot command captures all 96 by 96 game pixels at 4X. **EXPORT SAVE** stores a separate TamaNest checkpoint under `exports/`.

## Digimon Color and Pendulum Color over ESP-NOW

Install DigiNOW2 on both AMOLED units. On each device open the native battle connection screen. For cross-play, choose **DIGIMON** on Pendulum Color or Xros Wars. For the dedicated formats choose **PENDULUM** on both Pendulum devices or **XROS** on both Xros games. Complete any preparation requested by the games. With **BATTLE** on both screens, tap **B** once on either unit. For Pendulum evolution, open **JOGRES → CONNECT** on both games and tap B once when both display **JOGRES**. C backs out during discovery.

The shared ESP-NOW driver uses channel 6, separate discovery identifiers and short-lived sessions. Keep only one trusted pair in range while connecting. The local wireless link is unencrypted. The guest builds and verifies its own records and decides the battle. The emulator delivers each completed contact record through the GPCE4 receive buffer. This mode connects two TamaNests. A physical toy needs its own wired contact interface.

See the [setup and test guide](LEIA_ME_DigiNOW2.md) and [paired replay results](TESTES_DigiNOW2.txt). All reported tests ran on Linux with a simulated radio. Flashing and physical RF performance on two boards remain unverified.

## Pendulum Color

PenC1 builds on DMC3. Put the 64 KiB internal ROM in `bios/internal_rom_231024A.bin` and your cartridges in `roms/PENC/`. Keep both BIOS files on the card. The launcher selects the appropriate one by cartridge fingerprint. Choose **COLOUR TMGC → PENDULUM COLOR**. Supported images include Virus Busters, Nature Spirits, Deep Savers, Nightmare Soldiers, Wind Guardians, Metal Empire, Saiyu Warriors, Toho Braves and Godzilla. The three 231107A clean variants are accepted as well.

The QMI8658 is enabled while the native pendulum input is active, including during **COUNT!**. Press A+B+C together and release all three for a manual swing. Hold C alone for two seconds for the Quick Menu. PIEZO defaults to the PenC response from the second audio reference. The native low setting uses half amplitude as an estimate. The Display preferences are shared with DMC. Save names and audio preferences follow each filename.

The native LOAD option on some dumps restores the progress already present in the cartridge. RESET starts a new game. Cartridges remain read-only. The Godzilla service map and egg table are experimental. See [the guide](LEIA_ME_PenC1.md) and [host test results](TESTES_PenC1.txt). ESP-IDF linking, sensor sensitivity and speaker output still need a physical test.

## Digimon Color test port

This modified R26 build uses a separate GPCE4/unSP core for the five numbered editions, Godzilla, Monster Hunter and Xros Wars. Install the 64 KiB internal ROM at `bios/internal_rom_221017A.bin` on the microSD card and place the eight supported, unmodified 8 MiB images in `roms/DMC/`. Choose **COLOUR TMGC → DIGIMON COLOR**. A single image opens from the colour list. Hold C for two seconds to open the Quick Menu. A tap on C is delivered on release.

DMC3 adds separate Digimon Color and PenC piezo responses derived from two hardware recordings. Xros Wars automatically selects a response per cue. Choose **GAME → AUDIO → PIEZO** to hear the new synthesis. The emulator timestamps changes at CPU event boundaries, batches verified instruction blocks and splits sparse display updates into up to four windows. The save layout is unchanged.

The core accelerates the numbered editions' sprite movement and mirrored drawing, updates changed AMOLED regions directly and initializes the Xros Wars egg table from the cartridge. In **DISPLAY**, choose the integer size from 1X to 5X. Set **LCD EFFECT** and **LCD COLOURS** to **OFF** with **SATURATION 100%** for original RGB565 colours, or choose **GRID**, **MATRIX** or **STRIPE** with intensity from 1X to 3X. PIEZO is the DMC audio default. Display choices apply to DMC and PenC, while audio choices are per image.

DMC saves live under `saves/` and use the ROM filename stem. The microSD image stays read-only. The three collaborations use experimental compatibility mappings. Host tests cover opening, clock progression, sleep, input, feeding, training, sound events and state restoration. ESP-IDF linking and physical timing still need verification. See [the test instructions](LEIA_ME_DMC3.md) and [component credits](components/dmc/ORIGIN.md).

## R26 for ON/Meets

Use matching builds on both AMOLED boards. Open the usual activity on each game. For Playdate, wait for both games to be ready, then tap B once on one Nest. For Item Trade and Travel, choose the corresponding roles in the games. There is no extra menu or host button.

| Interface selected by the game | R26 transport |
| --- | --- |
| Infrared UART, including Playdate, Item Trade, Travel, Connection → Download and compatible Tama m!x sessions | The M!X ESP-NOW worker on channel 6 |
| Bluetooth module over SPI, including App and Online | Bluetooth LE peripheral TMGC_meets for compatible clients such as MyMeets and Mixing-Meets |

The firmware routes traffic by interface. App → Gift/Download still uses Bluetooth. The phone service has priority, and the previous radio drains before the next one starts. The game handles content, eligibility and partner compatibility. ESP-NOW automatically selects a nearby peer and is unencrypted. Use two trusted Nests away from other sessions. Physical infrared and external online services are outside this firmware.

R26 adds two-way Item Trade between Meets and ON. The ON interpreter recognizes its edition check and presents a compatible flag for the native GIVE and GET operations during a paired UART exchange. Packets, guest flash, item IDs, ownership, quantities and save rules remain under the games' control. A second, independent read handles an unterminated farewell in a specific English Sanrio translation. Both reads are conditional and leave the ROM files intact.

Scooter and VR Set passed in both directions with Fantasy Meets English and Wonder Garden, Fairy and Magic. The tests also exercised Sanrio, returns after reloading, same-edition controls, and marriage through the second generation. See [R26 results](TESTES_R26.txt) for the precise coverage and remaining hardware checks. Other editions and items may have different game rules.

## M!X behavior retained from R24

Two M!X games on AMOLED Nests exchange native connection data over ESP-NOW. Open the same activity on both devices. For Playdate, reach the hearts on both screens and **tap B on only one device**. Either Nest can initiate. If both players confirm at once, both games can try to initiate and fail. Back out on both and enter the activity again.

R24 addresses a timeout after discovery. The M!X hearts screen draws directly to the LCD. The new path verifies the drawing routine in guest RAM before using the existing accelerated pixel compositor for that screen. Unknown routines keep running in the interpreter. The emulator limits catch-up to 4 ms during the M!X UART session, while the RTC keeps wall time.

A completed data block can take the other game longer to process. After a peer has acknowledged the block and remains active, R24 gives the game's reply timer more time if needed. The first incoming byte restores normal timing. The mechanism has a time limit, and it does not capture button presses or throttle the speaker.

A worker starts on the native UART signal. It discovers a peer on Wi-Fi channel 6 and sends the UART stream directly to that peer, with acknowledgments, retries and duplicate filtering. It shuts down automatically after the activity. There is no access point, phone or pairing menu. The link is unencrypted and automatically selects a nearby peer. Use two trusted devices away from other active M!X sessions.

The M!X confirmation sound and the Wonder Garden display code retain the R22 behavior. The 4U/4U+ Bluetooth features remain unchanged.

## ON/Meets in R17

FAST MENUS gives a new button press time to reach the ROM before a previous picture can end the burst. The 300 ms ceiling still applies. During the return to the room, a shorter picture cost is available for up to three 500 ms ticks after the press. This window closes during radio use, recording, an outing or EZGROW, and backs off when the worker falls behind. Room animation timers and the RTC remain unchanged.

The T18 core recognizes a second form of two common polling helpers. A verified polling pass can now stop at an earlier instruction boundary when the complete pass would cross a device deadline. The optional snapshots use 1,064 bytes of PSRAM. A failed allocation leaves the original whole-pass path available.

The renderer handles simple packed sprites directly and checks the caller before using the native kind-2 label routine. The smooth display mode lets the text and highlight settle together during a fast transition. The host comparison checks final screens against R16 and replays the polling snapshots and label pixels with the original ARM interpreter.

## ON/Meets in R16

The ARM core now checks for a real Timer E PWM edge. A stable pitch keeps its original timestamp. Short beeps can begin with a 32 ms target buffer. Longer opening notes retain up to 96 ms of lookahead. The PIEZO profile uses 1 ms ramps and softer upper harmonics. Games with no stored audio choice default to PIEZO. Selecting Enhanced now persists on both ON/Meets and M!X.

The worker publishes finished pictures directly to the display buffer, skips a redundant comparison for unchanged frames and checks buttons once per tick during play. FAST MENUS only reduces native fill time until a changed frame, an idle interval or 300 ms. The home shortcut is separate. The native link takes priority over acceleration.

Recognized hatch and home screens no longer start a peer session solely because a receiver was rearmed. The native connection menu, actual outgoing bytes, fallback for unknown firmware and phone mode are retained. On low internal memory, peer startup can borrow the optional second DMA strip before releasing translator caches.

For EZGOTCHI, EZCARE or EZGROW, use the room at normal speed while awake, outside connections and evolution. The editor validates pet state on the emulator task. An evolution that is already due remains under ROM control.

## M!X in Colors

Copy your own uncompressed 8 MiB images into `roms/MIX/`. The launcher identifies Melody, Spacy, 20th Anniversary, Sanrio, Dream and Gift by reset vector. Multiple editions appear under TMGC M!X. Each filename has its own save. R15 corrects PWM rests, uses a separate audio clock and adds faster rendering, button buffering, status bars and an independent FAST MENUS option. EZTOOLS supports EZGOTCHI, EZCARE and one native evolution per EZGROW request for the six verified profiles.

When using the Gift invitation, select Item Trade / Receive on the other Nest. Linux replays exercised all six editions and each of the 15 cross-edition Playdate combinations. The ESP-NOW radio and the SDK are simulated in those tests. Physical testing on two boards is still required.

## Build and update on Windows

This is a source-only test package. Overlay the DigiNOW2 incremental archive on R25, R26, DMC1, DMC2, DMC3, PenC1 or DigiNOW1 for AMOLED, or start a separate directory with the full DigiNOW2 archive. No game ROMs, saves, private artwork or compiled firmware are included. Start with Git and Python installed. Keep the AMOLED checkout and build directory separate from LCD 1.54.

```bat
rem Extract the complete R26 DigiNOW2 source archive to the folder below first.
cd /d C:\TamaNest_AMOLED216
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

Run the following from the repository root with Python 3 and GCC on Linux. [R26 test results](TESTES_R26.txt) describe the host checks. Provide your own matching images for the timed replays. The paired ON/Meets tests use GNU binutils and simulated radios. The M!X worker test uses two independent Linux contexts and simulated Wi-Fi callbacks. ESP32-S3 device testing is still required.

```sh
python3 tests/wg_panel.py wonder.bin
python3 tests/wg_compare.py --r19 /path/to/R19 wonder.bin
python3 tests/onmeets_timing.py
python3 tests/onmeets_local.py fantasy.bin wonder.bin
python3 tests/onmeets_day.py --r16 /path/to/R16 fantasy.bin wonder.bin
python3 tests/onmeets_yard.py --r17 /path/to/R17 wonder.bin
python3 tests/onmeets_pair.py fantasy.bin wonder.bin
python3 tests/onmeets_pair.py wonder.bin fantasy.bin phone
python3 tests/onmeets_pair.py wonder.bin fantasy.bin travel
python3 tests/onmeets_pair.py fantasy.bin fantasy.bin item
python3 tests/onmeets_gifts.py fantasy.bin wonder.bin
# Optional editions
python3 tests/onmeets_gifts.py fantasy.bin wonder.bin --fairy fairy.bin --magic magic.bin --sanrio sanrio_en.bin --sanrio-jp sanrio_jp.bin
gcc -O2 -std=gnu11 -DT18_LINK -ffunction-sections -fdata-sections -Wl,--gc-sections -Icomponents/t18_core tests/gift_guards.c -o /tmp/gift-guards
/tmp/gift-guards wonder.bin
NEST_DELAY=1550 NEST_LOSS=19 NEST_DUP=41 NEST_WIRE=4 python3 tests/onmeets_pair.py wonder.bin fantasy.bin early
python3 tests/onmeets_mix.py fantasy.bin /path/to/MIX/fw_Mix_20thAnniversary.bin
python3 tests/playdate_local.py fantasy.bin wonder.bin
python3 tests/mix_local.py
MIX_VERIFY=1 python3 tests/mix_local.py /path/to/MIX/*.bin
python3 tests/mix_pcm.py /path/to/MIX/*.bin
python3 tests/mix_r15.py /path/to/MIX/*.bin
python3 tests/mix_startup.py
# List 20th Anniversary first for the delayed Playdate tests.
MIX_WORKERS=1 python3 tests/mix_r23.py /path/to/MIX/fw_Mix_*.bin
# Omit --r23 and its argument to run without the previous core as a control.
python3 tests/mix_r24.py --r23 /path/to/R23 --all-activities /path/to/MIX/fw_Mix_*.bin
MIX_WORKERS=1 MIX_GAP=120 MIX_DELAY=1400 MIX_LOSS=29 MIX_DUP=33 MIX_WIRE=3 python3 tests/mix_r15.py /path/to/MIX/fw_Mix_*.bin
python3 tests/test_nest_ir.py
python3 tests/test_amoled_port.py
python3 tests/test_build_metadata.py
python3 test_update_fast.py
```

The About screen and its QR code link to the [R26 DigiNOW2 sources](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26). R26 builds on the R25 AMOLED sources. Report fork-specific problems [here](https://github.com/Rurounik/TamaNest/issues) without uploading game images or private saves.

## Credits and licence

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

See NOTICE.md for all credits and the additional licence terms (keep the credits and the About screen, mark
modified versions, do not use the TamaNest name for them).

Not affiliated with or endorsed by Bandai. Tamagotchi is a trademark of Bandai. Please only use ROMs of toys you own.
