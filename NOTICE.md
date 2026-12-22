# TamaNest: authors and licences

TamaNest (https://github.com/WavieGotchi/TamaNest) is free software under the GNU General Public License, version 3 (see [LICENSE](LICENSE)).

Copyright (C) 2026 WavieGotchi (https://github.com/WavieGotchi)

This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
License as published by the Free Software Foundation, version 3, with the additional terms below. This program is
distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

TamaNest contains no game ROMs. Tamagotchi is a trademark of Bandai; TamaNest is not affiliated with or endorsed by Bandai.

Parts of TamaNest are based on the work of other people. Their copyright and licences stay in force.

## Emulator core (`components/tama_core`)

- **TamaEmu** by maragotchi, https://github.com/maragotchi/tamaemu, GNU GPL version 3
  (`components/tama_core/LICENSE-tamaemu`). The S1C33 core, the LCD (`tc_lcd.c`) and the 4U PN512 stub follow TamaEmu.
- **Paramix Studio** by mameise, https://github.com/mameise/Paramix-Studio, GNU GPL version 3 or later: the embedded C core TamaNest started from (itself derived
  from tamaemu), and the pet-data table used by EZTOOLS and the custom status bars.
- **DLC** (`main/dlc.c`): the store tables, record format and routing follow TamaEmu's `tools/dlc.c`.
- Changes for TamaNest: the generated threaded interpreter (`gen_turbo.py` -> `tc_turbo.c`), native graphics and
  drawing routines (`tc_hle.c`), timing, audio, save and flash-page handling, and the ESP32-S3 host (`main/`).

## Meets/On core (`components/t18_core`)

- **T18 core of Paramix Studio** (from the T18Emu app) by mameise, https://github.com/mameise/Paramix-Studio, GNU GPL
  version 3 or later: the ARM7TDMI and GPEL3101A system emulation for the Tamagotchi Meets / On firmware.
- Changes for TamaNest: the translator to ESP32 code (`t18xjit.c`), faster interpreter paths, native routines for
  the firmware's polling, flash and delay loops (`t18cpu.c`), reading the ROM from TamaNest's ROM store, and the
  ESP32-S3 host (`main/t18_game.c`, `main/t18_ble.c`).

## Classic core (`main/classic`)

- **E0C6200 interpreter** (`main/classic/epson6200.h`) by **Rurounik** (TamaNest contribution of 2026-12-06, GNU GPL
  version 3), used unchanged (their R04 version of 2026-12-12, with the link pin for battles, a buzzer fix and a bank
  extension for the 32 KB English Digimon patches): the
  CPU and peripherals of the Epson E0C6200 family for the classic Tamagotchi and Digimon toys, based on
  **BrickEmuPy** by azya52 (https://github.com/azya52/BrickEmuPy, `E0C6200.py`, CC0 1.0).
- **Digimon battles** (`main/classic/classic_dm_link.h`, `dm_battle_policy.h`, `dm_cross_sprite.h`) by **Rurounik**,
  used unchanged (R04): two E0C6200 cores wired together on the toys' link pin; in patched ROMs that have the game's
  role-swap routine, the opponent is drawn with its own version's picture. The opponents (`classic_dm_opponents.h`) are not shipped: TamaNest makes them at
  run time from the player's own Digimon ROMs, following Rurounik's set-up.
- **Classic sound profiles** (`main/classic/classic_audio.h`, the AUDIO setting's FILTERED and ENHANCED) by **Rurounik**,
  used with the changes noted at the top of the file.
- **Friends link** (`main/classic/t7/friends_bump22.h`, `friends_v8_*.h`) by **Rurounik** (from their Friends V8 work,
  GNU GPL version 3): Bump, and the visits, exchanges, BFF and Special connections with a friend made from the game's
  own data. Used with these changes, marked in the files: no font or character pictures are shipped (TamaNest draws
  the friend list in its own menus and reads the game's sample names and character pictures from the player's ROM),
  and the hooks in the core (`t7_run.inc`, `t7.c`, `tn_t7_port.c`) and the board glue (`main/classic/friends_link.c`)
  are TamaNest's adaptation of Rurounik's.
- **GPL191X interpreter** (`main/classic/mini191x.c`, `.h`) by **Rurounik** (TamaNest contribution, GNU GPL version 3),
  used unchanged (their newer version of 2026-12-08, with the D-Tector's step timer and Wave inputs): the General
  Plus GPL191X of the Tamagotchi Mini (2017) and the Digimon D-Tector, based on
  BrickEmuPy's GPL191X model by azya52 (CC0 1.0).
- **Connection V3 core** (`main/classic/v3`) from **Paramix Studio** (V3Emu) by mameise, GNU GPL version 3 or later,
  used unchanged: the Sunplus SPLB32 and its EEPROM, ported by mameise from BrickEmuPy's `SPLB32.py` and
  `HT24LC08.py` by azya52 (CC0 1.0).
- **Tama-Go / Friends core** (`main/classic/t7`) from **Paramix Studio** (T7Emu) by mameise, GNU GPL version 3 or later,
  with one fix by TamaNest (a save now keeps the CPU's flags, `t7.c` / `t7_cpu.c`, marked "TamaNest 2026-12-07") and
  Rurounik's hooks for Tama-Go figures and Friends Bump (`t7_memory.c`, `t7_run.inc`, marked): a C port of the JavaScript emulator **tamago** by asterick (https://github.com/asterick/tamago,
  declared under the BSD licence; the notes in the source files stay). Built with Paramix's own ESP32 options. The
  adapter that runs it without the Paradise's file system (`tn_t7_port.c`, `.h`, `tn_6502_api.h`) is by **Rurounik**.
- **D-Power core** (`main/classic/dpower/DPowerCore.h`) by **Rurounik**, from their VPetGO, GNU GPL version 3 (included
  with their permission), used unchanged; its glue and inputs (`dpower_port.cpp`, `.h`, `dpower_input.h`) are
  Rurounik's R04 files with only their names changed.
- **Pokémon mini** (`main/classic/pokemini`): **PokeMini** by JustBurn, GNU GPL version 3 or later (its `LICENSE` and
  notes are in the folder), the copy Rurounik's port uses, with Rurounik's two changed files (`generated/`: memory in
  PSRAM, and their AUDIO modes) and their wrapper (`pmmini_core.c`, `.h`, `pmmini_resample.h`; TamaNest changed two
  lines: PokeMini's own free BIOS when no BIOS file is found, and an include path). The Pokémon mini BIOS is not
  shipped.
- **Uratama core** (`main/classic/ura/`: `vintage_uracpu.c`, `uracpu.h`, `uralcd.inc`, `v3ops.inc`) by **Rurounik**
  (from their R19 work, GNU GPL version 3), used unchanged: a version of mameise's Connection V3 core (Paramix
  Studio, GNU GPL version 3 or later, after BrickEmuPy's SPLB32 by azya52, CC0) for Ura Jinsei Enjoi! Tamagotchi Plus.
- **Devilgotchi runtime** (`main/classic/devil/`) by **Rurounik** (from their R19 work, GNU GPL version 3): runs their
  TNX file of the Devilgotchi; used unchanged except three small additions at the end of `devil_bridge.cpp` / `.h`
  (marked: the save checkpoint in memory and the game's RAM for its clock).
- **Santaclautchi:** the E0C6200 interpreter's TNX128 bank extension (in Rurounik's R19 `epson6200.h`, used unchanged)
  runs Rurounik's 128 KB Santaclautchi.
- **Icons of the Connection V3, Tama-Go and Friends** (`main/classic/paramix_icons.h`): the 20x20 icons drawn by
  mameise for Paramix Studio, GNU GPL version 3 or later, used unchanged (Uratama uses the Connection V3 ones, with
  TamaNest's own drawings in two places).
- TamaNest's own: the glue and picture (`main/classic_game.c`), the icon art of the other classic toys
  (`main/classic/classic_icons.h`) and skins.

## Contributions

- **Rurounik**: the classic toys (CLASSIC TMGC: the E0C6200 and GPL191X cores and the T7 adapter above, ROM list and
  key mapping from their 2026-12-06 handoff, and the D-Tector's inputs: the step detector, followed in TamaNest's own
  `main/main.c`, and the light sensor / trigger on the two halves of the touch screen), their 2026-12-08 handover
  (Digimon battles, Tama-Go figures, Friends Bump, the classic sound profiles and palette sets, case taps, the
  Connection V3 restart that keeps the pet, and the Meets/On drawing improvements that TamaNest followed in
  `components/t18_core/t18hle.c`), and (TamaNest contribution of 2026-12-03, GNU GPL version 3): the design of the MyMeets Bluetooth bridge
  (a NimBLE peripheral "TMGC_meets", followed in TamaNest's own `main/t18_ble.c`), the button queue for Meets/On, the
  radio-module delay loops and the location of the flash byte loop that TamaNest runs natively (`t18cpu.c`), and for
  the Waveshare ESP32-S3-LCD-1.54: the pin map (checked against Waveshare's examples) and keeping the LCD's pins
  set up during light sleep (`bsp/esp32_s3_touch_lcd_1_54`).
  Their December 2026 display and Wi-Fi work (TamaNest 1.7.0): the MATRIX and STRIPE patterns of LCD EFFECT, the
  safer Meets/On start (memory checks before the translator runs, a save that cannot be loaded is left untouched),
  the Wi-Fi scan / connect retries, the Meets/On stable-picture and room-buffer improvements (`main/t18_game.c`) and
  the LCD 1.54's batched screen sending; and the Friends link (see Classic core).
  Their R04 work (TamaNest 1.8.0): the D-Power and the Pokémon mini port, English patches of the classic toys (the
  E0C6200 bank extension for the 32 KB Digimon patches), the Digimon battle update, the toys' native button
  chords (A+B+C for the fourth input) and the dimmer low brightness settings on the LCD 1.54.
  Their R19 work (TamaNest 1.9.2): Uratama, Santaclautchi and Devilgotchi (see Classic core), the faster colour-game
  picture updates (a finished picture is passed on as soon as the game has drawn it, at most 40 a second), the idea
  of the PIEZO sound for colour games, and the report that led to TamaNest's quieter pet-picture checks.
  Their R45 work (TamaNest 1.11.0 and 1.12.0): EZGROW for the colour toys, VIRTUAL DEKA and the Devilgotchi's
  EZTOOLS (`main/ezgrow_color_r18.h`, `main/virtual_deka_r41.h`, `main/classic/devil/devil_eztools.h`), the classic
  EZTOOLS (`main/classic/classic_eztools.h`, `classic_ez_splb.h`, `santa_policy.h`), and the 4U / 4U+ NFC over
  Bluetooth (`components/tama_core/tn4u/`, `main/tn4u_ble.c`, `.h`: the PN512 model, BUMP, Touch Spot cards and the
  app link with their companion app; TamaNest added the BUMP menu item and retries, the faster "TOUCH!" wait and the
  profiles of more dumps, marked in the files).

## Fonts

- **Press Start 2P** by codeman38 (Cody "CodeMan38" Boisclair), SIL Open Font License 1.1 (`main/font_menu.h`, and a
  cut-down copy for TamaNest's own web pages in `main/font_p2_woff2.c`).
- **Silkscreen** by Jason Kottke, SIL Open Font License 1.1 (`main/font_small.h`).

## Other components

- **Board support** for the Waveshare ESP32-S3-Touch-AMOLED-2.16, Waveshare, Apache License 2.0 (`bsp/`, with changes listed in `bsp/README.md`).
- **Board support** for the Waveshare ESP32-S3-LCD-1.54 (`bsp/esp32_s3_touch_lcd_1_54`): written for TamaNest, Apache
  License 2.0, with pins and panel set-up from Waveshare's examples (github.com/waveshareteam/ESP32-S3-Touch-LCD-1.54).
- **ESP-IDF**, **esp_tinyusb**, **esp_lvgl_adapter** and other Espressif components, Apache License 2.0.
- **LVGL**, MIT License, including Project Nayuki's **QR Code generator** library (MIT License), used for the QR
  codes on the Wi-Fi screens.
- **DNS server** for phone setup (`components/dns_server`), from Espressif's ESP-IDF captive portal example,
  Unlicense OR CC0-1.0 (changed: task stack in PSRAM, clean shutdown).
- **ESP Web Tools** (installer page, loaded from a CDN), Apache License 2.0.
- **web-serial-polyfill** by Google LLC (installer page on Android, `web/web-serial-polyfill.js`), Apache License 2.0.

The pixel art drawn for TamaNest (menu icons, loading eggs, battery, low-battery character) is part of TamaNest and
under the same licence.

## Additional terms (GNU GPL version 3, section 7)

These terms apply to the parts of TamaNest written for TamaNest (not to the code of TamaEmu or Paramix Studio,
which keep their own licences). Anyone who conveys TamaNest, modified or not, must:

1. **Keep the attributions** (section 7(b)): the "About & Credits" screen, from the TamaNest main menu, and the credits in this file and in the README must
   stay, naming the TamaNest authors (**WavieGotchi**), **TamaEmu by maragotchi** and **Paramix Studio by mameise**, with the link to the
   source code of the version being conveyed.
2. **Mark modified versions** (section 7(c)): a modified version must say clearly, on its About screen and in its
   documentation, that it has been changed from the original TamaNest, and must not present itself as the original.
3. **Not use the name** (section 7(e)): no rights to the name "TamaNest" or its logo are granted. A modified version
   must use a different name; it may say that it is based on TamaNest.

These terms add to the GPL; they do not limit anyone's right under the GPL to copy, change and share the software,
including commercially, as long as the source code is provided.


## AMOLED 2.16 R45 Classics modification
This modified build retains WavieGotchi TamaNest 1.12.0 for non-Classics modes and replaces its Classics provider with Rurounik release-r45. See upstream and fork sources and GPL notices. Game ROMs and SD assets are not included.

The R45 public runtime is based on the independent Rurounik Vintage provider, incorporating the author's Friends V8, Digimon link and sprite work, D-Power, Devilgotchi TNX and Santaclautchi integration. The original notices for BrickEmuPy (azya52), TamaEmu (maragotchi), Paramix Studio (mameise), tamago (asterick), PokeMini (JustBurn), and other listed contributions remain applicable. FreeBIOS from Team Pokeme is an alternative implementation from PokeMini, not Nintendo's original BIOS. See the [published source](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26), [TamaNest upstream](https://github.com/WavieGotchi/TamaNest) and [R45 provider](https://github.com/Rurounik/TamaNest/tree/release-r45).

Rurounik R45 AMOLED R12 adds an automatic ON/Meets UART bridge over Bluetooth LE and a bounded peer reply wait. Corresponding source for this modified version: https://github.com/Rurounik/TamaNest/tree/release-amoled-r12

Rurounik R45 AMOLED R13 test build adds an M!X profile and peripherals to the S1C33 colour core. The complete R13 source package includes these changes. The R12 link above identifies the base revision.

Rurounik R45 AMOLED R14 adds M!X drawing acceleration, RGB handling, audio timing changes and local comparison tests. The full R14 source archive includes these changes under the project licence.

Rurounik R45 AMOLED R15 extends M!X PWM audio, native rendering and input handling. It adds M!X status bars, EZTOOLS, a UART bridge to the R12 peer service, and host regressions. The R15 source archive contains the corresponding modified sources under the project licence.

Rurounik R45 AMOLED R16 updates the T18 PWM and audio queue, display handoff, input timing, FAST MENUS, automatic BLE session handling and EZTOOLS validation. The full R16 source archive contains the corresponding modified sources and host tests under the project licence.

Rurounik R45 AMOLED R17 changes T18 polling, native label and sprite drawing, frame settling and the transition back to the room. The full source archive includes the updated emulator files, the corresponding test programs and the existing license notices.

Rurounik R45 AMOLED R19 uses the R17 base. This revision shares the M!X indexed pixel decoder, window handling, input and audio timing with a Wonder Garden adapter. It adds verification for the ARM polling cache, cartridge-specific sequencer handling and host regressions. The complete archive includes the modified sources under the project licence.

Rurounik R45 AMOLED R20 builds on R19. Changes for Wonder Garden cover the ARM polling cache, page presentation, audio scheduling, display buffering and host tests. The M!X renderer remains shared under the project's existing licensing terms. No game data is included.

Rurounik R45 AMOLED R21 restores internal display transfers for Wonder Garden and adds host regression tests for startup, wake and error handling. Game data is required separately.

Rurounik R45 AMOLED R26 DMC1 is a modified build based on R26. It adds a Digimon Color emulator component derived from the GPCE4 port by Fakonov and MAME. The unSP instruction sources credit Segher Boessenkool, Ryan Holtz and David Haywood. The original core licence is GPL version 2 or later. Component notices, provenance and the full source are in [components/dmc](components/dmc/ORIGIN.md). The R26 DMC1 source package also includes the C adapter, launcher integration, SD save support and host regressions. No DMC cartridge images or internal ROMs are part of the source archive. No affiliation with Bandai is implied.

Rurounik R45 AMOLED R26 DMC2 modifies the DMC1 emulator, display and audio integration. The release retains the source credits and licence terms above. Changes are dated 2026-12-21.

Rurounik R45 AMOLED R26 DMC3 (2026-12-21) modifies GPCE4 output pitch, the host audio queue, the display adapter and the unSP execution loop. It adds separate DMC and PenC output responses, changed-region planning and host regression tests.

Rurounik R45 AMOLED R26 DMC3 PenC1 (2026-12-21) adds 231024A mask ROM support, Pendulum Color cartridge mappings, launcher grouping, pendulum contact input, PenC audio levels and host tests. The credits and licence terms above apply. Game and internal ROM files are excluded from both source packages.

Rurounik R45 AMOLED R26 DigiNOW1 (2026-12-21) adds a virtual Digimon data contact, four ESP-NOW discovery groups and paired host replays. It adapts the shared M!X and ON/Meets radio driver. The existing credits and licence terms apply.

Rurounik R45 AMOLED R26 DigiNOW2 (2026-12-21) adds native Digimon debug input, independent colour controls, shell and screenshot support, per-pet previews and host tests. The GPCE4/unSP and display code retain their respective licensing and credits.

The R26 DigiNOW2 About page and QR code point to the corresponding source at https://github.com/Rurounik/TamaNest/tree/release-amoled-r26

Rurounik AMOLED R26 DigiNOW2.3 (2026-12-21) updates Digimon colour processing in the Quick Menu, game previews, shell selection and host tests. Long C opens the TamaNest Quick Menu. BC at idle opens the cartridge settings. The About QR identifies the published DigiNOW2 base. The full source for this revision is included in the DigiNOW2.3 source package. Original credits and licence terms remain in effect.

Rurounik AMOLED R26 DigiNOW2.4 (2026-12-21) fixes Friends V8 profile identification, virtual contact recovery, gift selection, letter handling and cancellation. The included host fixtures contain synthetic data. Existing attributions and license terms apply.

## Rurounik AMOLED R26 PIX1 (2026-12-21)

The ARMv7-M interpreter and Sonix SNC7320 machine in `components/pix/core` come from [TamaCube by maragotchi](https://github.com/maragotchi/tamacube/tree/051a652308737c4a21d20c64f2577df758bd77bb/firmware/pix/pc_core), revision `051a652308737c4a21d20c64f2577df758bd77bb`, licensed under the GNU GPL v3. See [LICENSE](LICENSE). The colour chart uses the five reference colours from its `firmware/pix/src/app/camera.cpp`. The initial setup replay in `tests/pix_host.c` follows the timing in its `tools/pix/ccheck.py`.

PIX1 modifies memory alignment, page handling, ESP32 memory placement and machine shutdown. It adds the read-only microSD adapter, save transactions, launcher, touch and physical controls, camera picker, audio queue, display integration and host tests. This source package contains no game dumps, download catalogue, user saves or prebuilt Pix firmware. The About screen identifies this modification and credits the original authors.

## Rurounik AMOLED R26 PIX2 (2026-12-21)

PIX2 updates the Sonix interpreter, memory handling, camera fills, bitmap transfers and PWM synthesis. The piezo response and placement of frequently used RAM pages draw on the TamaCube revision credited above, in particular its sound.cpp, core_board.h and toyram.cpp. This port uses its own filter coefficients, playback queue, presentation scheduling and USB counters. The Windows monitor adapts the TN4U_CHECK_R08 command for the AMOLED build and writes the serial log on the PC.

## Rurounik AMOLED R26 PIX3 (2026-12-21)

PIX3 reuses the Sonix PWM integrator credited above to render a detached snapshot of timer 6 during a short audio shortage. The adaptive queue, USB statistics and tests are part of the TamaNest port. No recordings, diagnostic logs, game images or personal saves are included.

## Rurounik AMOLED R26 PIX4 (2026-12-21)

PIX4 extends the TamaCube-derived Sonix machine credited above with camera row reuse, adaptive sensor timing, pet state access and sprite capture. The TamaNest port adds menu controls, audio profiles, page preloading, save export and host tests. This distribution contains source code and documentation. It excludes game images, extracted pet sprites, recordings and user saves.

## Rurounik AMOLED R26 PIX5 (2026-12-21)

PIX5 adds physical key repeat for the letter picker and icon grid, menu pacing, audio scheduling and USB counters to the TamaNest port. It updates the TamaCube-derived renderer and paged memory interface to use local banks while preserving the snapshot layout. This package contains no ROMs, user saves, screenshots of the games or device logs.

## Rurounik AMOLED R26 PIX6 (2026-12-22)

PIX6 adds timed light sleep, elapsed-time accounting, USB diagnostics and regression tests to the TamaNest host for Digimon Color, Pendulum Color, Pix Wave 2 and Pix Party. The emulated programs retain control of alerts, growth and the order of events. The game cores and the save layouts are unchanged from PIX5.

## Rurounik AMOLED R26 PIX7 (2026-12-22)

PIX7 adds a read-only query for the next native minute in the Digimon Color and Pendulum Color core. The TamaNest host schedules an early wake, measures the time needed to catch up and defers background saves during an unattended call. The optional 24-hour host tests require user-supplied game and mask ROM images. The Pix core and Pix session remain unchanged from PIX6.

## Rurounik AMOLED R26 PIX8 (2026-12-22)

The changes add a Pendulum Color motion filter, a read-only contact and volume query, audio mixing and host tests.

## Rurounik AMOLED R26 PIX9 (2026-12-22)

PIX9 updates Pendulum Color shake feedback. Audio assets remain separate from the software licence.

## Rurounik AMOLED R26 PIX12 (2026-12-22)

PIX12 adds timed light sleep for the six identified M!X images, interrupt-bounded HALT processing and host regression tests. The M!X sleep scheduler reads timer phases without writing game parameters. The existing save format and PIX11 Pendulum Color audio are preserved.

## Rurounik AMOLED R26 PIX13 (2026-12-22)

PIX13 adds recurring board-clock checks, wake-time compensation, USB diagnostics and host regression tests to the Digimon Color and Pendulum Color session. The test tools require the user's own game and internal ROM files. No game or BIOS images are included.
