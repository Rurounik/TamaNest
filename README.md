# Rurounik R19 — modified firmware based on TamaNest

**Unofficial modified source release for Waveshare ESP32-S3-Touch-LCD-1.54 only.** Based on TamaNest 1.9.1 by WavieGotchi, commit `d95034c2f940b1b6222c42885e855fa122255664`. This is not an official WavieGotchi build. Original credits and license terms remain in [NOTICE.md](NOTICE.md) and [LICENSE](LICENSE).

Source: https://github.com/Rurounik/TamaNest/tree/release-r19

## R19 changes

- Owner Classics provider, including Friends V8, Digimon battles with locally generated opponent cache, Devilgotchi R55, Santaclautchi, and Pokémon Mini.
- Color frame synchronization, 40 Hz / Legacy timing, independent LCD look and filters, Original / Enhanced / Piezo audio.
- Friends native fonts, portraits and names read from the player's ROM; unused Santa icon header removed.
- No old Devil save migration or backup slots. No Tamagezi support in this revision.
- No game ROMs, personal saves or generated caches are supplied. The PokeMini FreeBIOS source asset is retained under its original attribution.

## Build (ESP-IDF 6.1)

Use ESP-IDF v6.1, commit `fff9895c82d744c7237be8847347bdd1b07c6643`, with its ESP32-S3 toolchain. In an activated ESP-IDF shell:

```sh
idf.py -B build-lcd154 -D IDF_TARGET=esp32s3 -D TAMANEST_BOARD=lcd154 -D SDKCONFIG=sdkconfig.lcd154 -D CMAKE_SUPPRESS_REGENERATION=ON reconfigure
ninja -C build-lcd154 all
```

The compiled application is `build-lcd154/tamanest_lcd154.bin`. This branch contains source only; the original precompiled web installer firmware is intentionally excluded. No public installer or OTA signing key is supplied. The existing upstream default Wi-Fi URL is unchanged and can offer an official build, not this fork. Do not use it to obtain R19 updates. The application version remains 1.9.1 for compatibility; R19 is the fork revision.

## Upstream documentation (original project)

The following documentation describes the original project and may contain upstream download links and features not applicable to this LCD154-only fork.

# <img src="docs/logo.png" width="44" height="44" align="absmiddle" alt="TamaNest logo"> TamaNest

[![Discord](https://img.shields.io/badge/Discord-join%20the%20community-5865F2?logo=discord&logoColor=white)](https://discord.gg/X9EURyrZmZ)

A Tamagotchi emulator for the **Waveshare ESP32-S3-Touch-AMOLED-2.16** and the **Waveshare ESP32-S3-LCD-1.54**,
built on the emulators by **maragotchi**
([TamaEmu](https://github.com/maragotchi/tamaemu)) and **mameise** ([Paramix Studio](https://github.com/mameise/Paramix-Studio)).

TamaNest runs the original firmware dumped from toys you own, so your pet grows, plays and keeps time much like the
real toy. It's not perfect yet. Some things still behave a bit differently, and they're listed on the
[issues page](https://github.com/WavieGotchi/TamaNest/issues), where you can also report any issues you find.

Questions, help or ideas? Join the [TamaNest Discord](https://discord.gg/X9EURyrZmZ).

## Screenshots

| | | |
|:-:|:-:|:-:|
| <img src="docs/screenshots/menu-home.png" width="240" alt="TamaNest main menu"> | <img src="docs/screenshots/menu-roms.png" width="240" alt="Game list"> | <img src="docs/screenshots/loading.png" width="240" alt="Loading a game"> |
| Main menu | Game list (editions grouped by toy) | Loading a game |
| <img src="docs/screenshots/quick-menu.png" width="240" alt="Quick menu"> | <img src="docs/screenshots/settings.png" width="240" alt="Settings"> | <img src="docs/screenshots/date-time.png" width="240" alt="Date and time"> |
| Quick menu (while playing) | Settings | Date and time |

## Supported Firmwares

| Toy | Status |
|---|---|
| Tamagotchi Plus Color | Full speed, custom status bars, EZTOOLS |
| Hexagontchi (Plus Color edition) | Full speed, custom status bars, EZTOOLS |
| Tamagotchi iD | Full speed, custom status bars, EZTOOLS |
| Tamagotchi iD Lovely Melody ver. | Full speed (the rhythm arcade game slows down), custom status bars, EZTOOLS |
| Tamagotchi iD L, incl. 15th Anniversary and Princess Spacy ver. | Full speed, custom status bars, EZTOOLS |
| Tamagotchi P's | Full speed, custom status bars, EZTOOLS |
| Tamagotchi 4U | Playable, but needs further optimisation before it is perfect; custom status bars, EZTOOLS |
| Tamagotchi 4U+ | Playable, but needs further optimisation before it is perfect; custom status bars, EZTOOLS |
| Tamagotchi Meets/On/Some | Full speed, MyMeets over Bluetooth, FAST MENUS, custom status bars, EZTOOLS, DLC. Tested: On Magic, Fairy and Wondergarden, Meets Magic (can slow down a little in busy scenes) and Some Fairy |

English and Japanese dumps both work. Special editions are recognised automatically when they are known.

### Classic toys (CLASSIC TMGC)

| Toy | Notes |
|---|---|
| Tamagotchi P1, P1 (Japan), P2 | |
| Tamagotchi Angel, Morino, Umino | Press A, B and C together for the toy's fourth input, or tap the device (motion sensor; what the games use it for is still being tested). A+B and A+C reach the game as on the toy |
| Tamagotchi Genjintchi | Press A, B and C together for the toy's fourth input |
| Tamagotchi Mothra | |
| Tamagotchi Tamaotch | Shake the device (motion sensor), or press A, B and C together |
| Tamagotchi Yasashii | Six lamp buttons above and below the game: tap them, or move the cursor with A and hold A to press; B and C are select and cancel |
| Digimon V1 (English and Japanese), V2, V3, V4 | Battles: choose connect in the battle menu, then tap the screen to fight one of your other Digimon ROMs. With the English patches the opponent is drawn as it looks in its own version |
| Tamagotchi Mini (2017) | |
| Digimon D-Tector (US v2) (beta) | Walk with the device to count steps (motion sensor). Touch the left half of the screen for the light sensor, the right half for the trigger. The step counter, light sensor and trigger were reworked in 1.6.0 and are still untested |
| Tamagotchi Connection V3 | |
| Tamagotchi Friends | Friends link: in the game's connection menu (EXCHANGE, BFF, VISIT, SPECIAL) TamaNest shows a list instead of the radio: meet a new friend or one you have met before. No second toy needed. Quick menu > GAME > BUMP LIMIT lifts the daily limit |
| Tamagotchi Tama-Go | Figures: put your figure dumps in `dlc/TAMAGO/`, then quick menu > DLC |
| Digimon D-Power (EU 1.01) (beta) | Walk with the device to count steps (motion sensor). Touch the top, bottom, left or right of the screen for its arrow buttons. When it asks for a card, swipe down from the top of the screen |
| Pokémon Breeder mini (English) (beta) | Left key = A, middle key = B, right key = C; touch near an edge of the screen for the D-pad. Put the Pokémon mini BIOS (`.min`, 4 KB) in `roms/` too; without it PokeMini's free BIOS is used |

Put the ROM files (12 KB to 768 KB `.bin`, `.min` for the Pokémon mini) in `roms/` like the others; TamaNest recognises
these exact dumps and lists them under CLASSIC TMGC in the main menu. English patches of the classic Tamagotchis and
Digimon work too (beta): a file named like `TamagotchiP1_EN.bin` is listed with EN, other patched copies with MOD. Homebrew made for the P1 / P2 hardware (any other 12 KB `.bin`) is listed by its file name and runs like a P1 (its clock is its own). Their clock follows the device's clock: set it once on the toy's own clock
screen and it jumps to the right time. Saves work as for the colour toys (no status bars, EZTOOLS or export). Quick menu >
DISPLAY > PALETTE gives the LCD other colours (22 sets, or your own).

> **Untested versions:** a firmware version that has not been tested and optimised yet will run, but it is likely to
> be slow in busy scenes (TamaNest shows a note the first time). Please open an issue or a request on
> https://github.com/WavieGotchi/TamaNest so it can be added.

> **Other devices:** TamaNest runs on the Waveshare ESP32-S3-Touch-AMOLED-2.16 and the Waveshare ESP32-S3-LCD-1.54.
> If you would like support for another ESP32-S3 device, please open a request (issue) on
> https://github.com/WavieGotchi/TamaNest.

## What you need

- A Waveshare ESP32-S3-Touch-AMOLED-2.16 or a Waveshare ESP32-S3-LCD-1.54 (with its battery).
- A microSD card, **8–32 GB, formatted FAT32** ("MS-DOS (FAT)" on a Mac). Bigger cards come as exFAT and are not read.
- The ROM files of your own toys (`.bin`). TamaNest does not include any ROMs.

## Installing

1. Open the TamaNest installer page, https://waviegotchi.github.io/TamaNest, in **Chrome or Edge** on a computer, or in
   **Chrome on an Android phone or tablet** (connected with a USB-C cable or adapter).
2. Connect your device with a USB-C data cable and press **INSTALL / UPDATE** under your board. The installer
   checks the device first and warns you if you picked the other board's version.
3. First install: select the erase.

Later updates: do NOT select erase — settings, saves, and your ROMs will not be erased.

Coming from a version before 1.4.0? Reinstall once from the installer page (without erase). 1.4.0 divides the
device's memory differently to make room for future updates; TamaNest reminds you after each update until
it is done.

## The LCD 1.54

Everything works the same on both boards, with a few differences on the smaller LCD 1.54:

- **Screen:** 240 x 240 pixels, so the game is drawn at 1.5 screen pixels per game pixel with softened edges (the
  AMOLED 2.16 shows each game pixel as a crisp 3 x 3 block). SIZE offers NORMAL, LARGE and FULL, plus SHARP: each
  game pixel as a crisp 2 x 2 block, filling the screen and cutting a little off the edges.
- **Typing:** Wi-Fi passwords are typed with the buttons, or use SET UP WITH A PHONE.
- **Clock:** the board has no clock chip with its own battery, so the clock stops while it is switched off. TamaNest
  remembers the time it was switched off and asks at the next start: CONTINUE FROM that time, SET FROM INTERNET (a few
  seconds) or set it BY HAND.
- **Colours:** SATURATION goes up to 120 % (default 100 %). LCD EFFECT offers OFF, COLOUR (LCD colours, the default),
  MATRIX and STRIPE. MATRIX and STRIPE need SIZE SHARP (at the other sizes they look like COLOUR); choosing SHARP
  switches COLOUR to MATRIX 1X. There is no pixel grid in the menus on this board.
- **Power:** hold the middle key (PWR) for 5 seconds: TamaNest saves the game and switches off when you let go.
  Press the middle key to switch on. (On USB power the board stays on.)

## SD card

```
roms/          your ROMs (.bin), loose or in folders (TamaNest can sort them into one folder per toy:
               COLOR, ID, IDL, PS, 4U, 4UPLUS, ON, CLASSIC)
saves/         TamaNest saves (one per game, plus safety copies;
               saves/backups/ keeps each game's save from the start of the last 7 days)
dlc/           DLC files, one folder per game: ID, IDL, PS, 4U, 4UPLUS, ON (also locations), TAMAGO (figures)
exports/       exported saves (quick menu > EXPORT SAVE)
screenshots/   screenshots (quick menu > SCREENSHOT IN 3S)
skins/         your own pictures for a game's shell and classic screens (see Skins below);
               skins/TMGC COLOUR SHELLS/ holds shell pictures for any colour game (see Custom shells below)
update/        put tamanest.bin here to update without a computer
```

TamaNest creates these folders the first time it starts with the card. An optional `wifi.txt` can sit next to them
(see Updates below), and an optional `shells.txt` with your own shell colours (see Shell colours below). You can copy files without a card reader from **FILE TRANSFER** in the main menu:

- **WI-FI TRANSFER**: open the card in any web browser on the same Wi-Fi (phone, tablet or computer). Scan the QR
  code on TamaNest's screen, or type the address and code it shows.
- **USB DRIVE**: the card shows up as a drive on your computer (Mac, Windows, Linux, Android with USB-OTG). Eject the
  drive, then press C.

### Shell colours

To add your own colours to the SHELL COLOURS list, put a text file called `shells.txt` in the top folder of the SD card, one
colour per line with a name (up to 10 letters) and a hex colour:

```
# my shells
GOLD=#E8C878
MINT GREEN=#A8D8B8
SUNSET=#FF8040
```

Light and middle shades work best: the battery and clock are drawn in a darker shade of the shell. A game keeps its
colour even if you later change or delete the file.

### Custom shells

Put as many shell pictures as you like (PNG or BMP, 480x480 fits exactly; the middle is hidden under the game) in
`skins/TMGC COLOUR SHELLS/`. In a colour game, quick menu > BORDER > CUSTOM SHELLS steps through them with A and B
while the game stays on screen (C when you are done). Each game remembers its own picture. Choosing a colour in
SHELL COLOURS goes back to plain colours.

### Skins

You can give a game your own pictures. Make a folder in `skins/` named like the ROM file (without `.bin`), like the
game in TamaNest's list, or like its `roms/` folder for every ROM of that toy, for example `skins/P1/`,
`skins/DIGIMON V1/` or `skins/PS/`, and put any of these in it (PNG or BMP, any size, they are scaled to fit):

- `shell.png` - the border around the game (480x480 fits exactly; the middle is hidden under the game). Transparent
  parts show the game's normal shell colour. It is used while SHELL COLOURS is set to PICTURE (the first choice).
- `screen.png` - classic toys only (not the Pokémon mini): the picture behind the LCD dots (128x128 fits exactly).
- `icons.png` - classic toys with 8 icons only (not the Mini, D-Tector, D-Power, Connection V3, Friends, Tama-Go or Pokémon mini): the 8 icons,
  either one row of 8 (128x16) or two rows of 4 (64x32), in the toy's
  order. Dark pixels make the icon; light or transparent pixels are left out.
- `buttons.png` - Tamagotchi Yasashii only: its six buttons as a grid of 3 columns and 4 rows (192x256 fits
  exactly): top buttons (food, smile, heart) unlit, then lit, then bottom buttons (bath, light, scale) unlit, then lit.
  Transparent parts show the shell.

TamaNest doesn't come with any skins. Only use pictures you made yourself or have permission to use.

## Controls

The three buttons on the top edge are **A, B, C** (left to right; SETTINGS > SCREEN > BUTTONS turns the screen if
you prefer the buttons at the bottom, or on the left or right side for one-handed play, where they read A, B, C from
top to bottom).

| | |
|---|---|
| Menus | A next, B choose, C back |
| In a game | A, B, C are the toy's buttons |
| Hold C for 2 s | Quick menu (the game keeps running) |
| Tap C, then hold C for 2 s | Save and back to the game list |
| A and C together | The fourth input of Angel, Morino, Umino and Genjintchi |

## Features

| Feature | What it does |
|---|---|
| **Feels like the real toy** | Runs the toy's own firmware with its own sounds and evolutions; the date and time follow the device's clock; the pet sleeps and wakes like the toy. |
| **Automatic saves** | When you leave a game and every 5 minutes, plus a daily backup of each game's save (last 7 days). The game's own saves (purchases, items) are kept. |
| **ROM folders** | Put ROMs loose in `roms/` or in folders of your own (one level). TamaNest offers once to sort known ROMs into one folder per toy (SETTINGS > ROM FOLDERS: AUTO / OFF). If a ROM file changes, TamaNest notices, reads it again and asks before loading a save made with the old file (SAVE CHECK). |
| **Game list** | Each colour game shows its current pet (taken from the screen when the game saves) with its age and generation, for the Meets/On also its name, for example POMPOTCHI - AGE 1 - GEN 2. For the English P's also its name, for example PETITHANATCHI - AGE 0 - GEN 1 (long lines slide sideways on the highlighted game). Games without a pet yet show an egg and when they were last played. The loading screen shows the pet too, or (SETTINGS > SCREEN > LOADING > PET) the pet walks along the loading bar. |
| **Shell colours** | Quick menu > BORDER > SHELL COLOURS, for each game: AUTO (the toy's own colour), OFF, 19 built-in colours or your own (see below). At the normal size the colour changes live around the game. |
| **Custom shells** | Quick menu > BORDER > CUSTOM SHELLS: shell pictures from `skins/TMGC COLOUR SHELLS/` for any colour game, chosen live (see below). |
| **Friends link** | Tamagotchi Friends: EXCHANGE, BFF, VISIT and SPECIAL without a second toy. In the game's connection menu TamaNest lists a new friend to meet, or friends you have met before with their friendship level. |
| **Classic toys** | The original Tamagotchi (P1, P2, Angel, Morino, Umino, Genjintchi, Mothra, Tamaotch, Yasashii), Tamagotchi Mini (2017), Connection V3, Friends and Tama-Go, Digimon V1-V4, the D-Tector (beta) and the D-Power (beta), and the Pokémon Breeder mini (beta) in their own CLASSIC TMGC menu, with the LCD drawn dot by dot. |
| **Skins** | Your own pictures for a game's shell, and for the classic toys the screen behind the LCD and the icons (see Skins below). |
| **LCD effect** | SETTINGS > SCREEN > LCD EFFECT, or quick menu > DISPLAY: OFF (true colours), GRID (soft LCD colours and a fine pixel grid), MATRIX (the default: LCD colours with dark gaps between the pixels, like the real screens) or STRIPE (a red and a blue edge on each pixel), each explained on screen. INTENSITY (B steps 1X, 2X, 3X) sets how strong the pattern is. The pattern also covers the shell, status bars, battery and clock at the normal size. Classic toys draw their own LCD dots, so it does not apply to them. |
| **Menu colour** | SETTINGS > SCREEN > THEME: TamaNest's menus in green, mint, sea glass, blue, lavender, pastel pink, pink, berry, amber or grey. |
| **Custom status bars** | Hunger and happiness beside the game, in each toy's own style (hidden while the pet is out of its home). |
| **Quick menu** | Hold C for 2 s while playing: brightness, sound, DISPLAY (size, LCD effect, saturation, palette, buttons), BORDER (shell colours, custom shells, status bars, border clock, battery), GAME (audio, game speed, fast menus or screen off), EZTOOLS, DLC, screenshot, SAVE & QUIT, RESTART ROM, EXPORT SAVE. |
| **EZTOOLS** | EZGOTCHI: edit Gotchi Points. EZCARE: fill hunger and happiness, cure sickness. |
| **Export save** | Writes the game with your pet as a `.sav` / ROM image to `exports/`, cross compatible with TamaEmu and Paramix. Their exported `.sav` files work too: put them in `roms/` as they are (no renaming). |
| **MyMeets (Meets/On/Some)** | Connect the MyMeets app (or MixingMeets) over Bluetooth, like the real toy: Gotchi Points, items and more. Bluetooth is only on while the game is in its app mode. |
| **FAST MENUS (Meets/On/Some)** | Quick menu > GAME: lists in the On's menus scroll faster than on the real toy (gameplay is not sped up). |
| **Screenshots** | Quick menu > SCREENSHOT IN 3S: a 3-second countdown, then the game screen is saved to `screenshots/`. |
| **DLC** | Put download files (items, food, games, destinations - also community patches, which arrive as destinations; locations for Meets/On/Some, two at a time) in the game's folder in `dlc/` (subfolders are fine), then quick menu > DLC > ADD FROM SD. Works for iD, iD L, P's, 4U, 4U+ and Meets/On/Some. Files whose check number does not match (often fan-made) show a **!** and can be added anyway. |
| **AUDIO** | Quick menu > GAME > AUDIO, for each game: ENHANCED (brighter, the default), FILTERED (softer) or ORIGINAL (a plain buzzer tone; on Meets/On a match for the real toy's buzzer). |
| **Date and time** | Set it by hand, or once from the internet with your time zone. It is never changed automatically. |
| **Wi-Fi transfer** | FILE TRANSFER > WI-FI TRANSFER: upload, download and delete files on the SD card from any web browser on the same Wi-Fi, no app needed. A new access code every time; it only runs while the screen is open. |
| **USB DRIVE** | FILE TRANSFER > USB DRIVE: the SD card appears on your computer (Mac, Windows, Linux, Android with USB-OTG), no card reader needed. It can also show a card TamaNest cannot read (e.g. exFAT) so you can reformat it as FAT32. |
| **Battery friendly** | The device sleeps while the ROM sleeps (about 0.7 % per hour for the colour toys on the AMOLED 2.16; the On and Meets sleep too, in short naps between bursts of game time); the TamaNest menus sleep after 1 minute of inactivity. |
| **Updates** | SETTINGS > UPDATE > **CHECK ONLINE** over Wi-Fi (pick your network and type the password on the touch screen (AMOLED 2.16) or with the buttons, set it up from your phone with SET UP WITH A PHONE, or put `ssid=` / `password=` lines in `wifi.txt` on the SD card - TamaNest saves them and removes the password from the file so that your network information is never left exposed); or copy `tamanest.bin` to `update/` and choose SETTINGS > UPDATE > SD CARD; or use the installer page. Wi-Fi is only on while checking or downloading. |
| **Safe updates** | Updates must be signed by TamaNest, so a changed or unofficial file is refused. A new version that fails to start falls back to the previous one automatically. |

## If something goes wrong

TamaNest cannot permanently damage your device: the ESP32-S3's built-in installer mode is always available.

- **Frozen?** AMOLED 2.16: hold the middle key (PWR) for a few seconds to switch off, then press/hold it to switch on.
  LCD 1.54: hold the middle key for 5 seconds and let go; if nothing happens, unplug the USB cable and the battery for
  a moment, then switch on with the middle key.
- **Will not start / reinstall:** hold the **BOOT key** (left key when the buttons are on top) while plugging the device into a computer (or Android
  phone/tablet), open the installer page in Chrome (or Edge) and press INSTALL. Reinstalling does not touch the SD card (settings, saves, ROMs).
- **A game crashed:** TamaNest does not save a ROM that stopped working; your last good save is kept (and the copy
  from before each session is in `saves/` as `.sav.prev`). Older copies, one per day for the last 7 days, are in
  `saves/backups/`: copy one into `saves/` and rename it to `<game>.sav` to go back to it. If a game misbehaves,
  quick menu > RESTART ROM restarts it from the game's own last save, like the toy's reset button.
- **Still stuck?** Ask in the [TamaNest Discord](https://discord.gg/X9EURyrZmZ).

## Credits and licence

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
  mameise's icons for those three toys; the D-Power core by **Rurounik** (from VPetGO); the Pokémon mini emulator
  **PokeMini** by JustBurn (GPL-3.0), through Rurounik's port.
- Thanks to **Rurounik** for the classic toys and their extras (the D-Power, the Pokémon mini port, English patch
  support, Digimon battles and their English-patch pictures, Tama-Go figures, Friends Bump and the Friends link, the
  AUDIO modes, the classic palettes, case taps, the Connection V3 restart, the D-Tector's step counter and touch
  inputs), the MyMeets Bluetooth design, the button queue idea, the Meets/On drawing and speed-up ideas, the MATRIX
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

## How TamaNest was made

TamaNest was built by WavieGotchi with the help of an AI coding assistant (Claude Code). I directed the
work, made the design decisions and tested every change on the real device; the assistant helped write and
check the code.

It was not "prompt it and ship it". Every feature was tried on the hardware, often many times, and compared with
the real toys: start-up melodies and button sounds were measured against recordings of real devices, and the
emulator's speed-ups were checked against the original code until they produced identical results over hundreds
of millions of instructions. Battery life was measured in overnight runs, updates are signed and checked, and
the code was reviewed for safety (it never touches the parts of the chip that could break a device).

If you find something that isn't right, please open an issue on GitHub or tell us on [Discord](https://discord.gg/X9EURyrZmZ).
