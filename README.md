# Rurounik R61 · Nest ON test build

**[R61 source](./)** · [Windows build](#build-on-windows) · [Blue Lock](#nano-blue-lock) · [VS Others](#esp-now-battles) · [Release notes](docs/RELEASE_NOTES.md)

Rurounik R61 is an independent modification of [TamaNest 1.16.2 by WavieGotchi](https://github.com/WavieGotchi/TamaNest/commit/a14c974af86c076c92f7e4895197fee206207556). This source package builds on [R41](https://github.com/Rurounik/TamaNest/tree/wavie-1.16.2-r41). The home screen shows **RUROUNIK R61** and Settings shows **R61 / 1.16.2**. The About QR points to the R41 base. The complete R61 source is on the [test branch](https://github.com/Rurounik/TamaNest/tree/test-r61-nest-on). This package includes the R42 and R43 fixes, FULL and standby from R44, the R45 battle shake fix and the R47 AMOLED transfer fix.

[![Discord](https://img.shields.io/badge/Discord-join%20the%20community-5865F2?logo=discord&logoColor=white)](https://discord.gg/X9EURyrZmZ)

A Tamagotchi emulator for the **Waveshare ESP32-S3-Touch-AMOLED-2.16** and the **Waveshare ESP32-S3-LCD-1.54**,
built on the emulators by **maragotchi**
([TamaEmu](https://github.com/maragotchi/tamaemu)) and **mameise** ([Paramix Studio](https://github.com/mameise/Paramix-Studio)).

TamaNest runs the original firmware dumped from toys you own, so your pet grows, plays and keeps time much like the
real toy. It's not perfect yet. Some things still behave a bit differently, and they're listed on the
[issues page](https://github.com/Rurounik/TamaNest/issues), where you can also report any issues you find.

Questions, help or ideas? Join the [TamaNest Discord](https://discord.gg/X9EURyrZmZ).

## Changes since R15

- **R61 test** speeds up polling, sprite searches and NOR programming in Nest ON. Completed full windows can reach the next LCD scan. The audio queue can absorb short producer delays. See the [test notes](docs/RELEASE_NOTES.md).
- **R60 test** replaces the Meets and ON CPU, timers and graphics with [Nest ON](components/nest_on). The ROM handles menu logic, buttons and transitions at the selected game speed. See the [test notes](docs/RELEASE_NOTES.md).
- [Blue Lock](#nano-blue-lock) joined COLOUR TMGC in R55. R58 restores the missing sidesteps, reduces drawing work on both boards and limits weight training to visible A prompts.
- [Pocket Designer and P's Station](#ps-station-and-pocket-designer-colour-tmgc) support ESP-NOW transfers. The P's checks the active flash pages when deciding how long to display **AWAY** after a Designer visit.
- [Digivice Color Evolution](#digivice-color-evolution-colour-digimon) adds the 25th, D-3 and D-Ark families. Start with Native video. Smooth is experimental.
- [Colour VPets](#colour-vpets) includes Tamagezi EN. Both Pocket Pikachu models appear under CLASSIC OTHER.

The new emulators and accessory features are in beta. Back up your microSD saves and Bank before switching builds. Provide your own ROMs and BIOS files.

## Nano Blue Lock

Copy your own **8 MiB Blue Lock** dump to `roms/COLOUR TMGC/NANO/` on the microSD.
The launcher identifies this revision by content. Any ordinary `.bin` filename
works. Keep that name once you start playing so the launcher finds your save.
Select **COLOUR TMGC → NANO BLUE LOCK**. No separate internal ROM is required.

- A cycles through choices. B confirms and is the only button that wakes the screen. A short C goes back.
- On the character screen, A opens the menu and B shows the clock. On the clock,
  press A+C together to adjust the time.
- Use physical buttons only. In all three training games C goes directly to
  the cartridge on press. Finish or leave training before opening the Quick Menu.
- In weight training, tap A repeatedly while it is visible. Release and press
  again after the next prompt appears. Taps in the blank interval do not count.
- Outside training, hold C alone for two seconds for the Nest Quick Menu.
  A short C is delivered on release. The menu includes Picture,
  brightness, sound, tone, screenshot, save and quit, power off, reset and export.
  The default size shows the entire frame. FULL crops four guest pixels per side.

**Timing** uses one calibrated cycle budget across the game. The cartridge
selects the duration of each scene. The clock and buzzer continue during
a late frame. See the [R58 checks](docs/RELEASE_NOTES.md) for the original
handheld comparison, input latency and the limits of the host tests.

**Audio** defaults to Enhanced. Enhanced and Piezo use the Blue Lock buzzer
profile. Piezo is quieter. The saved mode is kept when updating from R55.

On first launch the cartridge may offer **CONTINUE** and **RESET**. Choose
CONTINUE to keep its player data. To start fresh, choose RESET and confirm YES
inside the game. **Reset ROM** in the Nest menu restarts the virtual device and
keeps its flash. The emulator opens the original BIN read-only. It stores its
own state and writable sectors in `saves/<name>.nano.sav`. The previous valid
checkpoint is kept as `.nano.bak`. Time advances while playing and during
in-session sleep. A closed session resumes at its saved time.

## Screenshots

| | | |
|:-:|:-:|:-:|
| <img src="docs/screenshots/menu-home-2.png" width="240" alt="TamaNest main menu"> | <img src="docs/screenshots/game-list.png" width="240" alt="Game list"> | <img src="docs/screenshots/loading.png" width="240" alt="Loading a game"> |
| Main menu | Game list (editions grouped by toy) | Loading a game |
| <img src="docs/screenshots/quick-menu-2.png" width="240" alt="Quick menu"> | <img src="docs/screenshots/settings-2.png" width="240" alt="Settings"> | <img src="docs/screenshots/date-time.png" width="240" alt="Date and time"> |
| Quick menu (while playing) | Settings | Date and time |

## Supported Firmwares

| Toy | Status |
|---|---|
| Tamagotchi Plus Color | Full speed, custom status bars, EZTOOLS, connects to a second TamaNest |
| Hexagontchi (Plus Color edition) | Full speed, custom status bars, EZTOOLS, connects to a second TamaNest |
| Tamagotchi iD | Full speed, custom status bars, EZTOOLS, connects to a second TamaNest |
| Tamagotchi iD Lovely Melody ver. | Full speed (the rhythm arcade game slows down), custom status bars, EZTOOLS, connects to a second TamaNest |
| Tamagotchi iD L, incl. 15th Anniversary and Princess Spacy ver. | Full speed, custom status bars, EZTOOLS, connects to a second TamaNest |
| Tamagotchi P's | Full speed, custom status bars, EZTOOLS, connects to a second TamaNest |
| Tamagotchi P's Station Kanto (TC and patched) | R39 beta · item downloads to a P's via ESP-NOW |
| Tamagotchi P's Pocket Designer | R41 beta · English menus, touch or buttons, item transfer to a P's via ESP-NOW |
| Tamagotchi 4U | Playable, but needs further optimisation before it is perfect; custom status bars, EZTOOLS, BUMP, Touch Spot cards and app link |
| Tamagotchi 4U+ | Playable, but needs further optimisation before it is perfect; custom status bars, EZTOOLS, BUMP, Touch Spot cards and app link |
| Tamagotchi Meets/On/Some | Experimental Nest ON core. The existing status bars, EZTOOLS, DLC, Bluetooth and ESP-NOW adapters are connected. Verify game speed, audio and radio on your hardware. Some is unverified. |
| Tamagotchi M!X (20th Anniversary, Dream, Gift, Melody, Sanrio, Spacy ver.) | Full speed, custom status bars, EZTOOLS, connects to a second TamaNest (M!X with M!X) |

English and Japanese dumps both work. Special editions are recognised automatically when they are known.
"Connects to a second TamaNest" means the game's own connection menu works between two devices running TamaNest, over
their radios (no Wi-Fi network needed).

### P's Station and Pocket Designer (COLOUR TMGC)

**R41 beta for AMOLED 2.16 and LCD 1.54.** Put the 8 MiB dumps in
`roms/COLOUR TMGC/PS/`. The launcher identifies each by its contents, including
the two Kanto variants. Give each file a different name and keep that name
after the first save. In the list, look for **P'S STATION TC**, **P'S STATION PATCH**
or **POCKET DESIGNER**. The Station takes a few moments to reach its title screen.

| Device | Controls |
|---|---|
| Station | Use A, B and C or tap the left, middle and right thirds of the screen. |
| Pocket Designer | Tap an icon or arrow directly. Tap the band above the picture or press B without a cursor for HOME. From the clock, HOME opens the launcher. |
| Designer with buttons | A moves a yellow outline through the 12 touch positions. Hold A to repeat. B selects. C clears the cursor or taps the bottom-right position when the cursor is hidden. |
| Both | Hold C for the TamaNest quick menu. **CONTROLS & LINK** has a reminder. Use **SAVE & QUIT** to resume at the same screen. |

#### Designer language

English is on by default. Hold **C** and select **LANGUAGE** to switch between
**EN** and **JP**. The setting persists on the board. The labels are drawn on
the display copy, leaving the original ROM, names, artwork and item data intact.
After resuming a saved screen, the first native redraw restores the labels.
The kana keyboard, some automatic item names, character names and story text
remain in Japanese. This setting only affects Pocket Designer.

#### Send an item to a P's

Run the accessory on one TamaNest and the P's on another. Keep both at 1× game
speed. Open the matching connection menu on the P's, then confirm the transfer
on both. TamaNest starts ESP-NOW automatically. A Wi-Fi network is unnecessary.

* **Station** — Select an item on the Station. On the P's choose **Download**
  (ダウンロード).
* **Designer** — Create an item, then open **LINK → TAMAGOTCHI P'S → SEND**.
  Pick the category, select the item and press **OK**.
  On the P's choose **Tamagotchi P's → Item exchange → Receive**
  (たまごっちP's → アイテムこうかん → もらう). Let the visit finish.

R41 checks the code the P's actually runs, including pages saved by patches
installed from the DLC menu. After a verified Designer shop transfer, the P's
spends about 22 seconds on **AWAY** while the Designer finishes the visit.
The usual return and gift animation follows. Other peers and unrecognized
visit routines keep their original timing.

Update the board running the P's. A Designer already running R40 can stay
on R40. Keep your existing ROM, save and patches. The P's USB log shows
`Designer AWAY 46 -> 11` when the shorter wait is applied.

The accessories use 220 × 176 landscape video, their own palette and DMA
routines, and the P's ROM cache, audio modes, clock sync and power management.
The picture settings include size, saturation, LCD colours, pixel effects
and shell options. LCD **SHARP** fits the entire image at 1:1. Screenshots
are 880 × 704. The game list shows a miniature of the last visible screen.
Save states include the accessory's SRAM, flash changes and display.
**EXPORT SAVE** exports committed flash. Use **SAVE & QUIT** to keep work in progress.
Pet stats, EZTOOLS and direct P's DLC installation apply to the pet firmware.
Transfers use the accessory's own menus.

Host checks covered both Kanto dumps, Designer setup and creation, restoring
saves and sending items to a P's through the real link code with a simulated
radio. Physical ESP-NOW range, touch calibration and playback speed still
need testing on the boards. The packages contain source code and no ROMs.

### Digimon Color and Pendulum Color (COLOUR DIGIMON)

| Toy | Notes |
|---|---|
| Digimon Color (Digital Monster Color), Pendulum Color | Status bars with the hearts from your own ROM, the shell, LCD effects and screenshots like the other games. Pendulum Color: shake the device for the pendulum (motion sensor). For wireless battles, see [ESP-NOW battles](#esp-now-battles) below. |

Each game ROM is a `.bin` in `roms/` like the other games. The toy's own internal ROM (BIOS) is needed too, in a `bios/`
folder on the card: `bios/internal_rom_221017A.bin` for the Digimon Color and `bios/internal_rom_231024A.bin` for the
Pendulum Color (TamaNest says CHECK BIOS FOLDER if it is missing). Dumps of played cartridges (with their own saved pet)
and English-patched ROMs work too. A filename containing "patch" or "english" adds the EN label.

The AMOLED 2.16 R07 build recognizes Pendulum Color 8 (Celestial Walker) and 9 (Astral Sentinel)
by cartridge data. Either can use any .bin filename. PenC 6 is Saiyu Warriors.
The numbered Digimon Color releases run from 1 through 5. A legacy Ver.1 mod retains its own save ID.

Digimon Bank moves only the backup partner. Withdrawals and swaps require the originating edition.
Each player has a separate Digidex. The first successful Bank write upgrades an R04–R06 book
to include both new editions. Keep a copy of the old saves directory if you plan to go back to R06.

### Digivice Color Evolution (COLOUR DIGIMON)

**R54 for D-3, Digivice 25th and D-Ark** shares sprite composition between
the two existing tasks in Native and Smooth. Core 1 runs the cartridge
and sound generator. Core 0 draws a prepared scene when all required
textures are resident. A missing texture stays on the cartridge task.
All three models use the R47 display safeguards. Keep your ROM, save
and settings. See the [release notes](docs/RELEASE_NOTES.md).

**R54 beta for AMOLED 2.16 and LCD 1.54** supports the 32 MiB Digivice 25th White,
D-3 Daisuke, Ken and Paildramon, and D-Ark Blue and Red cartridges tested so far.
Place your own `.bin` files in `roms/COLOUR DIGIMON/DIGIVICE/`. No separate BIOS is needed.
Choose any distinct filenames that fit in 63 bytes including the extension.
TamaNest identifies the program and edition from the contents. Keep each name
after you start playing so that the same save is found.
The colour launcher now checks up to 256 names across all folders and
up to 64 subfolders per directory at each of the two supported levels.
A rescan retries incomplete Digivice fingerprints in the SD index.

| Control | Action during play |
| --- | --- |
| A | D-Ark left or back. D-3 and 25th confirm. |
| B | D-Ark right or confirm. D-3 and 25th back. |
| Tap C | Power on the D-3 and D-Ark. On the four-key 25th, TamaNest pauses the game and turns off the panel. Press any button to wake. |
| Hold C for two seconds | Open the TamaNest quick menu without sending Power |
| Touch left or right | D-Ark left sends the same command as A (left/back), right as B (right/confirm). D-3 and 25th keep their usual directions. |
| Touch top or bottom | Previous or Next, respectively |
| Hold C first, then A or B on D-Ark | A sends Next and B sends Previous. Release all buttons before using Power or the quick menu. |
| Vertical swipe on D-Ark | At the Card Slash prompt, swipe up or down at least a quarter of the screen in under 0.85 s. Lift your finger before the next card. |

The touch zones rotate with the screen. During the D-Ark Red four-way battle
challenge, tap the left or right edge or the corresponding button drawn
near the bottom. The horizontal press registers on contact. Lift your finger
between commands. Use the top and bottom edges for up and down as before.
Elsewhere the game waits for release or a stationary hold so that a Card
Slash can start at either edge without also selecting a direction.

**Quick menu** keeps the standard Nest controls. Hold C for two seconds. **Screenshot** captures the paused game in the microSD `screenshots` folder. **Export Save** writes a separate `.dv.sav` to `exports`. **Reset ROM** restarts the emulated device while keeping cartridge flash. Confirm reset or export with B again. A reset discards the current unsaved scene.

**STEP COUNTER** defaults to ON. A previously saved OFF setting is respected.
Hold C to change it in the quick menu. The accelerometer feeds the game during
play and native sleep. The cartridge counts steps from batches of 25 XYZ samples,
so walk for several seconds. Completely still batches are filtered out. Active
wireless battles take priority over motion. On the 25th, tapping C freezes the
entire game. Let it enter sleep on its own to count steps with the screen off.

**D-Ark battle shake** uses the physical accelerometer. Start shaking when
the prompt appears and continue until it ends. The cartridge switches from
walking batches to individual XYZ readings. The sensor can run briefly for
a battle even with **STEP COUNTER** off. The game judges the motion.

**Digivice video** keeps the R43 horizontal update regions. On AMOLED the
UI now checks the SPI queue before reusing a strip, including when only
one buffer is available. The LCD still uses its own transfer semaphore.
The old **Panel Scan** preference stays in storage and is ignored.
Keep your save and microSD files. Start with **Native**, **Square** and
**3×** for comparison. Smooth remains experimental.

**Quick Menu → Picture → Size** adds **FULL** for all Digivice Color
models. The earlier three sizes keep their saved values. The third size
remains the default. FULL centres the picture and crops four of the
cartridge's 128 pixels from each edge. The clock, gameplay and screenshots
still use the original game data. Use **Square** to show the corners on
cartridges with a removable mask.

| Board | Default | FULL option | Visible panel | Crop on each edge |
| --- | --- | --- | --- | --- |
| LCD 1.54 | 192 × 192 | FULL 256 X 256 | 240 × 240 | 8 hardware pixels |
| AMOLED 2.16 | 384 × 384 | FULL 512 X 512 | 480 × 480 | 16 hardware pixels |

**Standby** now turns the brightness down to zero before putting the panel
to sleep. The separate LCD backlight stays off while the motion sensor is
polled. The saved brightness returns after a successful redraw. On D-Ark,
an older save made between the sprite list and its colour update resumes
at the saved instruction and waits for the complete picture. You can keep
your existing saves.

**Quick Menu → Picture → Video** defaults to **Native**. Hold C for two
seconds to open the menu. D-Ark now remembers its own Video and Shape choices.
New D-Ark profiles start with Native and Square. The D-3 evolution footage shows about 20
image changes per second during motion, about 50 ms apart. Different parts
of an animation can hold a pose for longer. The cartridge still controls
the timing of the game, input, sound and battles.

**Quick Menu → Picture → Shape** defaults to **Square** on the tested D-Ark
Blue, D-Ark Red and 25th White. It reveals the original corners of the
128 × 128 image. Choose **Round** for the original circular mask. The option
appears only when the mask matches the cartridge graphics. D-Ark Square
expands the central 96 × 96 menu to 128 × 128 and handles both palette banks
used by the Card and battle overlays. In Square, the verified D-Ark startup
image fills the game area at the selected scale. The verified Crimson Mode rays and
transition curtains are fitted behind the sprites. The D-3 already displays
the entire square.

**R34 video** applies the scale and rotation stored alongside each sprite
centre. The renderer clips after transformation and shares a boundary between
adjacent cells of a matching 2 × 2 effect. This fixes the separated quadrants
during D-Ark evolutions and the small flash in the middle of the 25th screen.
Transformed objects stay at the game's native cadence in both video modes.
The renderer reuses source textures at every scale. If the tile cache is
unavailable, one 8 KiB scratch tile in PSRAM handles transformed sprites.

The renderer uses the blend level from the extended object table. This
keeps the character and background visible through the D-3 evolution flashes.
The renderer ignores cleared objects with stale extension data and waits for
the palette upload before presenting each frame. It reuses decoded images
across changes to opacity and layer order. Palette updates invalidate the
matching groups of colours, including 6-bit textures that wrap past index 255.
**Smooth** can interpolate opaque layers above a translucent effect. The effect
and everything beneath it use native timing.

**R35 menus** speed up label layout, item searches and sprite placement on
the D-Ark, 25th and D-3. The emulator skips empty entries in batches and
checks visibility before fetching a texture. It can reuse parts of a long
calculation across CPU slices after checking the inputs again. The existing
cache size stays the same.

Each shortcut checks the cartridge code and its operands and charges the
same number of guest instructions. Short slices and unrecognized routines
use ordinary decoding. The ROM still controls the game clock and animation
timing. The save format and controller mappings are unchanged.

**Frame ownership** applies to D-3, D-Ark and 25th on both boards.
Core 1 prepares the display list and checks its texture sources. Core 0
can claim one frozen list. The owner completes the native picture and
captures the changed rows. Core 0 merges these rows into transfer windows,
draws any Smooth positions, scales and filters the image, then submits it
to the panel. The sound output task keeps its higher priority.
Before a page can be replaced or an overlay changed, the previous
operation must finish. The UI holds its buffers through transfer completion.
If the panel falls behind, the next update compares the latest native
image against the entire mailbox.

R37 keeps both cache choices from R36. The sprite layout arrays now live
in the cartridge's video workspace to leave more stack space during SD
reads and evolution effects. D-Ark and 25th select the screen shape before
restoring a save. A new game waits for its first native image. Existing
cartridges, save files and picture preferences work without conversion.

**R38 video and timing** keeps Native as the default. Smooth still adds
intermediate positions when the sprites can be tracked. On a moving map
with multiple wrapping layers or a complex zoom or rotation, it presents
the cartridge's complete frames. It also drops late intermediate positions
and gives a slow panel time to catch up. The two optional Smooth buffers
use about 152 KiB less PSRAM in total. Both modes use the same new direct
3× output path when colour and pixel effects are off.

Adjacent parts of large effects share boundaries across flipped, scaled
and rotating grids. Repeated letters keep their positions when a sprite
list changes order. The emulator checks the cartridge routines for sprite
rotation, palette fades and particle movement before batching their
calculations. The 25th also checks the LED routine in RAM. Short slices
and unrecognized code run through the ordinary instruction decoder.

After a long render or SD read, the worker services pending audio blocks
in time order. It keeps the original sample rate, mix and game clock.
Both cores yield during sustained activity. If a pending motion read
prevents the game from pausing for 1.5 seconds, the session exits with
the last valid save intact.

**ROM access** uses the original 32 MiB file on the microSD card. The program
keeps 1,152 KiB resident, plus a separate page cache starting at 512 KiB. Each
additional 256 KiB is requested only when the previous slots are full, up to
3 MiB of pages. SDMMC can use an 8 KiB internal DMA buffer when there is
enough internal memory. The game can still read pages without this buffer.
The optional decoded texture cache uses the same 608 KiB of pixel storage for all models.
Each model reserves 64 small, 32 medium and 64 large slots. Cached palettes
are checked against the live colours before reuse.
No conversion, companion file or cache directory is needed.

**Digivice audio** mixes two 16 kHz streams with the existing sound effects at
32 kHz. The cartridge controls music, speech, looping and playback. A verified
G.722.1 transform uses the codebooks in your own ROM. Unknown routines run
on the emulated CPU. An unplayed stream in an older save can restart from
its cartridge header when the address, length and format match.

For continuous playback the Digivice mixer targets a 112 ms startup
reserve. Short completed cues can drain immediately. An optional 2.5 KiB
scratch buffer keeps the other channels in sync for up to one late 20 ms
DAC packet. When a new cue starts with the last one still queued, the
worker restores the intervening silence, bounded by the available space.

**USB diagnostics** are tagged `[DIGIVICE]`. Start the USB monitor before
selecting a game. R58 reports the board and edition, any restored save and
the first panel update. An unsuccessful launch reports the failing stage.
If the emulator stops on a CPU or ROM error, the log includes the guest
program counter. Keep the original save and its backup when reporting an
error.

Both boards use the [Digivice USB monitor](tests/DIGIVICE_USB.cmd) on
Windows. The existing `tests/DARK_USB.cmd` entry point also works. Close ESPConnect, start the
monitor before launching the game and hold C for two seconds after
playing. The monitor saves a filtered TXT next to the script on the PC.
It only listens over USB. On AMOLED, the SPI counters report the total strips sent
with one buffer or two and any queue drain failures since launch.

Play for at least one second and hold C for two seconds to open the quick
menu. A pause, automatic save or standby ends the current measurement
window. Replay a similar sequence for 10–20 seconds for each comparison.

| USB field | What it measures during the last play interval |
| --- | --- |
| `shake windows`, `XYZ IRQs`, `expired` | D-Ark requests, raw three-axis samples offered to the cartridge and discarded vectors. The game applies its own scoring rules. |
| `CPU0`, `CPU1` | Estimated non-idle share on each core, including other tasks. Each core has its own 0–100% scale. |
| `task samples` | The two running tasks periodically observe the opposite core during ordinary play. Samples are irregular and can miss short activity. No scheduler hook or additional wakeup is used. An unavailable estimate reads `n/a`. |
| `CPU1 compose` | Time on the cartridge task for preparation, any local composition and texture reads. Work completed separately on CPU0 is excluded. |
| `CPU0 compose` | Frames composed by the UI task and mean and peak cost through mailbox capture. CPU1 assists count queued frames reclaimed by CPU1. Waits measure CPU1 blocking on an active composition. |
| `CPU0 queue to ready` | Time from handing the frame to CPU0 through capture, including time in the queue. The subsequent panel transfer is measured separately. |
| `CPU0 panel` | Average and peak time to process a posted update including the panel transfer, in microseconds. |
| `stack free minimum` | Minimum unused stack for each task when supported by the build. The UI task survives between sessions. |
| `ROM` / `max gap` | Native game frame rate and longest time between completed guest frames. |
| `ROM cadence` | Guest cadence from the first through the last game frame boundary, to three decimal places. The last count shows how many intervals took at most 50,000 µs. This can precede the display update. The separate session rate includes startup and the partial interval at pause. |
| `ROM gaps us` | Digivice intervals between completed game frames, counted once each in four bins. Up to 55 ms, over 55 through 75 ms, over 75 through 100 ms, and over 100 ms. The first frame starts the clock. |
| `20-frame spans` | Overlapping windows of 20 consecutive ROM intervals. Counts are for 1 second or less, over 1 through 1.05 seconds, and over 1.05 seconds. Worst span is in microseconds. The first result requires 21 frames. Use `ROM gaps us` alongside this to spot uneven pacing. |
| `spans <=1010ms` | Counts 20-interval windows up to 1.01 seconds (including the strict 1-second group) and over 1.25 seconds. The last field is the longest consecutive run of individual intervals over 55 ms. These counts overlap the previous row. |
| `above 55ms` | How many long intervals included page reads, a motion batch, both, or neither. Overlap alone cannot establish the cause. |
| `longest gap` | Duration and final frame composition in microseconds, page I/O in milliseconds and motion flag for the longest interval. Composition may include page I/O. |
| `panel` / `extra` | Successful panel updates per second and the number of additional interpolated positions. Static images can have fewer updates. |
| `full retries` | Full redraws requested after a transfer problem. A retry can happen even when the scene is still. |
| `panel busy` | Native frames that could not be posted because the previous image was still in use. |
| `worker peak` / `splits` | Largest pending interval in microseconds and the number of times the worker split elapsed time into smaller slices. |
| `model` | Cartridge edition and board, repeated at every measured pause. |
| `PCM joins` | Gaps preserved between queued cues in this interval and the total restored silence in samples. |
| `total DAC samples recovered` | Late samples restored to their original positions since launch. |
| `total DAC gaps` | Missing samples in each emulated voice and music stream since opening the cartridge. |
| `late poses` / `slow poses` | Smooth positions skipped due to lateness or cooldown, and intermediate transfers that used most of a display interval. |
| `PCM underruns` / `dropped samples` | Audio starvation and discarded samples. Both should stay at zero. |

The cache line reports cumulative ROM page reads, sprite cache hits and
decodes, and accelerated voice and music packets. Compare the counters
before and after repeating a scene without closing the game. New scenes and
new audio can require more reads. The DMA line shows the allocated buffer
size, total time reading pages and the slowest individual page read since
opening the cartridge. It excludes the initial program load. These diagnostics
never write to the SD card.

The cartridge is read-only. Each game uses `saves/<name>.dv.sav`, a previous
checkpoint in `.dv.bak` and a thumbnail. After a minute of play, the autosave
can wait up to 15 seconds for a quiet moment. Wireless battles and queued audio defer
it until the link is free and playback has drained. Standby and Save & Quit save immediately.
The PICTURE menu offers size, LCD colours,
saturation and LCD effects. External LEDs are not emulated.

The R38 host test in `tests/digivice_r38.cpp` compares optimized instruction
sequences against the interpreter, tests mirrored and rotated seams, and
compares cached and uncached frames under simulated motion and delays.
Panel timing, audible playback and stability on a physical ESP32-S3 still
need device testing.

The host test in `tests/digivice_r37.cpp` opens the cartridges in both
video modes, saves, closes the core, opens it again and verifies the
restored image. The D-3 sequence includes a restart during evolution.
The tests in `tests/digivice_r36.cpp` and `tests/digivice_meter.c` cover
delayed display updates, cache pressure, PCM output and the revised CPU
meter. Build commands are in the test files.

The R35 host test in `tests/digivice_r35.cpp` compares the menu routines
with individual unSP instructions, including stack writes and condition flags.
It also runs menu navigation with variable CPU budgets and checks frames,
RAM, processor state and PCM samples against a run with the caches and
native display routines disabled. Use your own cartridge files for the tests.

The R34 host test in `tests/digivice_r34.cpp` checks zoom, rotation,
clipping, transparent joins, and menu routines. It also compares input
sequences against full redraws with the texture and CPU result caches
disabled, including CPU state, RAM and PCM samples.
The R33 host regression in `tests/digivice_r33.cpp` compares native spans
with individual unSP instructions. It also checks the D-3 V-Mon to XV-Mon
transition, display composition and PCM output. Audio, sensor sensitivity
and frame pacing still need board tests.

#### ESP-NOW battles

Bring two TamaNest handhelds close together. Open the connection menu on each
cartridge and select matching modes. Pairing starts on the battle screen.
Each Digivice needs R28 or newer. The common mode keeps the R27 DMC and PenC wire format.

| Opponents | Select on the Digivice | Select on the other handheld |
| --- | --- | --- |
| Two D-3 editions | VS D-3 | VS D-3 |
| Two D-Ark editions | VS.D-ARK | VS.D-ARK |
| Two Digivice 25th units | VS DIGIVICE | VS DIGIVICE |
| Different Digivice families | VS OTHERS | VS OTHERS |
| Digital Monster Color, including Godzilla and Monster Hunter | VS OTHERS | CONNECT (ツウシン) in the battle menu |
| Xros Wars | VS OTHERS | CONNECT → DIGIMON |
| Pendulum Color, including Godzilla | VS OTHERS | BATTLE → CONNECT → DIGIMON |

Wait for **BATTLE** on both displays. Start on one side with **B on D-Ark, DMC or PenC**
or **A on D-3 or 25th**. If both players press together, TamaNest
selects a single initiator. Each ROM controls its own eligibility, battle and
result. PENDULUM, JOGRES and XROS use separate protocols.

Keep the quick menu closed until the exchange ends. Opening it disconnects the
radio. If interrupted, return to the battle screen on both handhelds and retry.
Automatic saves wait for the link to finish. R27 saves keep the same format.

The host tests run two cartridges through the production packet transport with
simulated radio delivery. Range and timing on physical boards still need testing.
This feature connects two TamaNest handhelds. Original toys use physical contacts.

### Colour VPets

**Tamagezi EN (experimental, AMOLED 2.16 and LCD 1.54)** runs the English 4 MiB cartridge
(CRC32 `157E208F`). Copy your own `.bin` to `roms/COLOUR VPETS/` or directly to `roms/`.
The file can have any supported name. The entry appears below CLASSIC DIGIMON when the card
contains this edition. No separate BIOS is required.

**R23 item names** restores Watermelon and Pumpkin in the farm's harvest box,
corrects Sandwich and Umbrella, and separates Magic milk and Roadster from the
border. These are display corrections. Keep using the same cartridge and save.
In the gift list, a press of A during a button scan now advances the selection
even when the previous scan was empty.

**Wireless play** uses ESP-NOW between two nearby TamaNest handhelds.
Use R22 or later and open Tamagezi EN on each. From the room, press A to
highlight the heart (fifth icon), then B to open the connection menu.

| Heart menu | What to do on the two handhelds |
| --- | --- |
| **Multiplayer Games** | Pick the same game on both. Choose and confirm each bet, then select Start on both. All five games are supported. |
| **Exchange gifts** | Choose Receive on one. On the other choose Send, then Coin or Goods, and confirm the amount or item. |
| **Marry** | Select Marry on both with compatible adult pets. The cartridge checks eligibility. |

C cancels a game search. Keep the pair together until both screens confirm the
result. Discovery is automatic and unencrypted, so use one pair at a time
away from other players in the same mode. The radio starts when a connection
is requested and shuts down after the exchange, cancellation or timeout.
No router, Bluetooth pairing or Wi-Fi password is needed. The USB log uses
the tag `TgzNOW`. The link has been tested with two simulated handhelds.

During a minigame or active connection, tapping or holding C goes directly to the game. Both Nest
shortcuts stay off throughout the press, even if the round ends while you hold C.
Release it before using either shortcut. Outside a minigame, hold C for two seconds
to open **Quick Menu**, or tap C and then hold C to save and quit directly.

For **Quick Menu → EZ Menu**, start in the room with your pet awake and no icon
selected. Wait for any active event to finish. Changes use the normal save system.

| Quick Menu | Tamagezi EN |
| --- | --- |
| **Sound** | Change the speaker volume. |
| **Game → Tone** | Enhanced is the default. Choose Original, Filtered, Enhanced or Piezo per ROM. All four play the cartridge's sampled audio. |
| **Game** | Set Clock Sync and Tone. Tamagezi always uses optimized rendering and runs at 1×. |
| **EZ Menu → EZGrow** | Confirm to request one evolution. The cartridge chooses the next form and plays its animation. The last stage is protected. |
| **EZ Menu → EZCare** | Fill hunger, health and mood. Clear the associated care calls. |
| **EZ Menu → EZMoney** | Edit the six-digit balance from 0 to 999,999. A moves right, B increases the digit and C confirms. |
| **Picture** | Change size, LCD Colours, LCD effect, intensity, saturation (50–200%) and button orientation. The image keeps its 5:4 aspect ratio. |
| **Shell** | Select a border colour or custom picture, text colour, clock, battery and five-step hunger, health and mood indicators. |
| **Screenshot** | Use the touch shutter on AMOLED or the three-second timer on LCD. Screenshots go to `screenshots/`. |
| **Export Save** | Write a verified copy to `exports/`. Restart ROM keeps the emulated EEPROM. |

AMOLED offers 160×128, 320×256 and 480×384. LCD offers 80×64, 160×128 and 240×192.
The largest size is the default on each board. The panel can present up to 60 updates per
second. Each scene follows the ROM's timing, including walks, the shop and item lists.
Static pages can stay on screen without another transfer. After a delay, active play
can catch up by at most 12 ms at once. The RTC accounts for the remaining time
through the cartridge's normal clock interrupts. Light sleep keeps its minute schedule.

The 32 kHz output buffers 72 ms before starting a continuous stream. Processed profiles interpolate the
cartridge DAC samples. Original keeps the unfiltered values. The periodic SD checkpoint
uses a snapshot when memory permits so playback can continue during the write. With USB
connected, the TAMAGEZI log shows cumulative PCM underruns (`pcm_under`) and discarded
samples (`pcm_drop`) for the current session. Both should stay at zero. The same log
counts capped intervals (`late`) and the longest deferral (`max_deferred_ms`).

R17 through R22 saves remain compatible. R23 preserves progress already recorded by earlier
releases. Each filename has a checkpoint in `saves/<name>.tgz.sav`
and a previous generation in `saves/<name>.tgz.bak`. Keep the name when moving a ROM
between folders. After a successful save, the ROM list and loading screen use the
active pet's walking sprite from the cartridge. No room background or menu is captured.

R21 sends the cartridge a clock interrupt at each minute, hour and midnight boundary.
During ordinary daytime play the cartridge updates hunger, health and mood every ten
minutes. The toilet alert depends on fullness. Starting with full meters and an empty
toilet counter, it takes 36 game minutes to trigger in continuous play. The pet then
has three minutes to reach the toilet.

In the room, the cartridge turns off its display after about 60 seconds without input.
Timer wakes keep it dark. The cartridge processes elapsed minutes on the hour or when
a button wakes it. Clock Sync waits for active play before adjusting the time.

On battery, the board can enter light sleep once the cartridge turns off its display and
waits for an interrupt. A button wakes the pet. The board also wakes just before the next
in-game minute to service the clock in the background. With USB attached, the regular
connection stays available for logging. See `tests/tamagezi.c` for the native 24-hour test.

### Classic toys (CLASSIC TMGC, CLASSIC DIGIMON and CLASSIC OTHER)

| Toy | Notes |
|---|---|
| Tamagotchi P1, P1 (Japan), P2 | |
| Tamagotchi Angel, Morino, Umino | Press A, B and C together for the toy's fourth input, or tap the device (motion sensor; what the games use it for is still being tested). A+B and A+C reach the game as on the toy |
| Tamagotchi Genjintchi | Press A, B and C together for the toy's fourth input |
| Tamagotchi Mothra | |
| Tamagotchi Tamaotch | Shake the device (motion sensor), or press A, B and C together |
| Tamagotchi Santaclautchi | The date and time screens at the start need a long press of C (about a second) |
| Tamagotchi Devilgotchi | Needs Rurounik's Devilgotchi file (`.tnx`, 1 MB), not a plain dump |
| Tamagotchi Yasashii | Six lamp buttons above and below the game: tap them, or move the cursor with A and hold A to press; B and C are select and cancel |
| Digimon V1 (English and Japanese), V2, V3, V4 | Battles: choose connect in the battle menu, then tap the screen to fight one of your other Digimon ROMs. With the English patches the opponent is drawn as it looks in its own version |
| Tamagotchi Mini (2017) | |
| Digimon D-Tector (US v2) (beta) | Walk with the device to count steps (motion sensor). Touch the left half of the screen for the light sensor, the right half for the trigger. The step counter, light sensor and trigger were reworked in 1.6.0 and are still untested |
| Tamagotchi Connection V3 | |
| Ura Jinsei Enjoi! Tamagotchi Plus (Uratama) | |
| Tamagotchi Friends | Friends link: in the game's connection menu (EXCHANGE, BFF, VISIT, SPECIAL) TamaNest shows a list instead of the radio: meet a new friend or one you have met before. No second toy needed. Quick menu > GAME > BUMP LIMIT lifts the daily limit |
| Tamagotchi Tama-Go | Figures: put your figure dumps in `dlc/TAMAGO/`, then quick menu > DLC |
| Digimon D-Power (EU 1.01) (beta) | Walk with the device to count steps (motion sensor). Touch the top, bottom, left or right of the screen for its arrow buttons. When it asks for a card, swipe down from the top of the screen |
| Pokémon Breeder mini (English) (beta) | Left key = A, middle key = B, right key = C; touch near an edge of the screen for the D-pad. Put the Pokémon mini BIOS (`.min`, 4 KB) in `roms/` too; without it PokeMini's free BIOS is used |
| Pocket Pikachu (1998, beta) | 20 KiB, CRC32 `20C481E4`. The original monochrome core keeps its existing saves. |
| Pocket Pikachu 2 (Color, Japanese, beta) | 48 KiB, CRC32 `53BDC5CA`. Four colors, step counter, clock, settings and card game. The infrared link is unavailable. |

**Playing Pocket Pikachu on either board**

Put both `.bin` files in `roms/CLASSIC OTHER/`. Pick distinct names before starting, as the save file uses the ROM name.
Both versions use A and B for the original buttons. Tap C for START or hold C for two seconds for the TamaNest menu.
Touch the top, bottom, left or right edge for that arrow, just like Pokémon mini. Hold a direction for the toy's own repeat.
Tap the center for SELECT. Sliding across the center from an edge skips SELECT. A short tap stays active until the toy reads it.

In **Quick Menu → PICTURE → RETRO PIXELS**, press A to preview each style, B to apply it or C to cancel.
**OFF** draws solid pixels. **LCD PIXEL** keeps the light gaps between dots (the default and the former ON setting).
**VIVID PIXEL** uses the same dot spacing with a grid tinted to match each lit pixel. The step counter and icons
stay intact. TamaNest remembers the choice separately for each Pocket Pikachu model, even if you rename the ROM.

Walk with the device to count steps. On the Color, the first screen adjusts contrast with left and right. Press A, set the
time with up and down, then use A to advance and confirm. Wake the toy with A or START. Its clock and step counter
continue while the game is running with the display asleep. The Color's default LCD shades, sound pitch and peripheral
timings are estimates. You can change all four shades under PALETTE.

Put the ROM files (12 KB to 1 MB `.bin`, `.min` for the Pokémon mini, `.tnx` for the Devilgotchi) in `roms/` like the others; TamaNest recognises
these exact dumps and lists them in the main menu: the Digimon (V1-V4, D-Tector, D-Power) under CLASSIC DIGIMON, the
Pokémon mini games and both Pocket Pikachu models under CLASSIC OTHER, all the others under CLASSIC TMGC. English patches of the classic Tamagotchis and
Digimon work too (beta): a file named like `TamagotchiP1_EN.bin` is listed with EN, other patched copies with MOD. Homebrew made for the P1 / P2 hardware (any other 12 KB `.bin`) is listed by its file name and runs like a P1 (its clock is its own). Their clock follows the device's clock: set it once on the toy's own clock
screen and it jumps to the right time. Saves work as for the colour toys (no status bars or export; EZTOOLS for most of them, see below). Quick menu >
PICTURE > PALETTE gives the LCD other colours (22 sets, or your own).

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

1. Back up your microSD saves, including the Digimon Bank, before switching editions.
2. [Build both USB images from this source package](#build-on-windows) and choose the matching display.
3. Connect the board with a USB data cable. In ESPConnect select the matching file and flash at **`0x0`**.

| Waveshare display | Full USB image | Update a compatible installation |
| --- | --- | --- |
| AMOLED 2.16″ | `TamaNest_AMOLED216.bin` | `FAST_UPDATE.cmd` |
| LCD 1.54″ | `TamaNest_LCD154.bin` | `FAST_UPDATE_LCD.cmd` |

The full images include the bootloader, partition table and initial OTA data. Flashing one resets the active slot and may reset settings. Keep these files out of the microSD update folder. The Wavie online updater and web installer distribute upstream firmware.

## Build on Windows

1. Extract the R61 source ZIP into its own folder. Install Python 3.10 or newer and Git.
2. Run `00_PREPARAR.cmd` once to set up ESP-IDF 6.1.
3. Run `01_BUILD_INCREMENTAL.cmd` to generate both full images under `build/ESPConnect/`. This step leaves the board untouched.
4. For an application-only update on a compatible installation, close the serial monitor, connect just one board and run the matching fast update script above.

## The LCD 1.54

Everything works the same on both boards, with a few differences on the smaller LCD 1.54:

- **Screen:** 240 x 240 pixels, so the game is drawn at 1.5 screen pixels per game pixel with softened edges (the
  AMOLED 2.16 shows each game pixel as a crisp 3 x 3 block). SIZE offers NORMAL, LARGE and FULL, plus SHARP: each
  game pixel as a crisp 2 x 2 block, filling the screen and cutting a little off the edges.
- **Typing:** Wi-Fi passwords are typed with the buttons, or use SET UP BY PHONE.
- **Clock:** the board has no clock chip with its own battery, so the clock stops while it is switched off. TamaNest
  remembers the time it was switched off and asks at the next start: CONTINUE FROM that time, SET FROM INTERNET (a few
  seconds) or set it BY HAND.
- **Colours:** SATURATION goes up to 120 % (default 100 %). LCD COLOURS (softer, LCD-like colours) is off by default.
  LCD EFFECT offers OFF, MATRIX and STRIPE; MATRIX and STRIPE need SIZE SHARP (at the other sizes they show no
  pattern), and choosing SHARP turns MATRIX 1X on. There is no pixel grid in the menus on this board.
- **Power:** hold the middle key (PWR) for 5 seconds: TamaNest saves the game and switches off when you let go.
  Press the middle key to switch on. (On USB power the board stays on.)

## SD card

```
roms/          your ROMs (.bin), loose or in folders (two levels). TamaNest can sort them like the main menu:
               COLOUR TMGC/ (with one folder per toy: COLOR, ID, IDL, PS, 4U, 4UPLUS, MIX, ON, NANO),
               COLOUR DIGIMON/ (DMC, PENC), CLASSIC TMGC/, CLASSIC DIGIMON/, COLOUR VPETS/ and CLASSIC OTHER/
bios/          the Digimon Color / Pendulum Color internal ROMs (see above)
saves/         TamaNest saves (one per game, plus safety copies;
               saves/backups/ keeps each game's save from the start of the last 7 days)
dlc/           DLC files, one folder per game: ID, IDL, PS, 4U, 4UPLUS, ON (also locations), TAMAGO (figures)
exports/       exported saves (quick menu > EXPORT SAVE)
screenshots/   screenshots (quick menu > SCREENSHOT; see them in the main menu's SCREENSHOTS)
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
`skins/TMGC COLOUR SHELLS/`. In a colour game, quick menu > SHELL > CUSTOM SHELLS steps through them with A and B
while the game stays on screen (C when you are done). Each game remembers its own picture. Choosing a colour in
SHELL COLOURS goes back to plain colours.

### Skins

You can give a game your own pictures. Make a folder in `skins/` named like the ROM file (without `.bin`), like the
game in TamaNest's list, or like its `roms/` folder for every ROM of that toy, for example `skins/P1/`,
`skins/DIGIMON V1/` or `skins/PS/`, and put any of these in it (PNG or BMP, any size, they are scaled to fit):

- `shell.png` - the border around the game (480x480 fits exactly; the middle is hidden under the game). Transparent
  parts show the game's normal shell colour. It is used while SHELL COLOURS is set to PICTURE (the first choice).
- `screen.png` - classic toys only (not the Pokémon mini): the picture behind the LCD dots (128x128 fits exactly).
- `icons.png` - classic toys with 8 icons (not the Mini, D-Tector, D-Power, Friends, Tama-Go or Pokémon mini): the 8 icons,
  either one row of 8 (128x16) or two rows of 4 (64x32), in the toy's order. Connection V3 and Uratama have 10 icons:
  one row of 10 or two rows of 5 (160x64 fits well). Dark pixels make the icon; light or transparent pixels are left
  out.
- `buttons.png` - Tamagotchi Yasashii only: its six buttons as a grid of 3 columns and 4 rows (192x256 fits
  exactly): top buttons (food, smile, heart) unlit, then lit, then bottom buttons (bath, light, scale) unlit, then lit.
  Transparent parts show the shell.

TamaNest doesn't come with any skins. Only use pictures you made yourself or have permission to use.

## Controls

The three buttons on the top edge are **A, B, C** (left to right; SETTINGS > BUTTONS turns the screen if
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
| **Clock sync** | Quick menu > GAME > CLOCK SYNC, for each game: ON (the game's clock follows the device's clock) or OFF (the game keeps its own time, for example a time you set in the game). |
| **Automatic saves** | When you leave a game and every 5 minutes (every hour while the game's screen is off), plus a daily backup of each game's save (last 7 days). The game's own saves (purchases, items) are kept. |
| **ROM folders** | Put ROMs loose in `roms/` or in folders of your own (up to two levels). TamaNest offers once to sort known ROMs like the main menu: `roms/COLOUR TMGC/<toy>/`, `roms/COLOUR DIGIMON/<toy>/`, `roms/CLASSIC TMGC/`, `roms/CLASSIC DIGIMON/`, `roms/COLOUR VPETS/` and `roms/CLASSIC OTHER/` (SETTINGS > ROMS > ROM FOLDERS: AUTO / OFF). The main menu only shows the game lists that have games. ROMs sorted by TamaNest 1.14 or older (`roms/PS/`, `roms/CLASSIC/` ...) move to the new folders by themselves. If a ROM file changes, TamaNest notices, reads it again and asks before loading a save made with the old file (SAVE CHECK). |
| **Game list** | Each colour game shows its current pet (taken from the screen when the game saves) with its age and generation, for the Meets/On also its name, for example POMPOTCHI - AGE 1 - GEN 2. For the English P's also its name, for example PETITHANATCHI - AGE 0 - GEN 1 (long lines slide sideways on the highlighted game). Games without a pet yet show an egg and when they were last played. CLASSIC TMGC shows each classic's pet and, for most Tamagotchis and the Digimon, its age; editions of the same toy (for example P1, P1 JAPAN and P1 EN) are grouped into one row. SETTINGS > MENUS > SORT orders the lists by release year (OLDEST or NEWEST first), A-Z or MOST PLAYED. The list opens quickly: TamaNest keeps it on the card (`saves/list_cache.bin`) and only reads a game again when its save has changed. The loading screen shows the pet too, or (SETTINGS > MENUS > LOADING > PET) the pet walks along the loading bar. |
| **Shell colours** | Quick menu > SHELL > SHELL COLOURS, for each game: AUTO (the toy's own colour), OFF, 19 built-in colours or your own (see below). At the normal size the colour changes live around the game. |
| **Custom shells** | Quick menu > SHELL > CUSTOM SHELLS: shell pictures from `skins/TMGC COLOUR SHELLS/` for any colour game, chosen live (see below). |
| **Friends link** | Tamagotchi Friends: EXCHANGE, BFF, VISIT and SPECIAL without a second toy. In the game's connection menu TamaNest lists a new friend to meet, or friends you have met before with their friendship level. |
| **Classic toys** | The original Tamagotchi (P1, P2, Angel, Morino, Umino, Genjintchi, Mothra, Tamaotch, Yasashii, Santaclautchi, Devilgotchi), Tamagotchi Mini (2017), Connection V3, Uratama, Friends and Tama-Go are in CLASSIC TMGC. Digimon V1-V4, the D-Tector (beta) and the D-Power (beta) are in CLASSIC DIGIMON. Pokémon Breeder mini and both Pocket Pikachu models are in CLASSIC OTHER (beta). |
| **Skins** | Your own pictures for a game's shell, and for the classic toys the screen behind the LCD and the icons (see Skins below). |
| **LCD effect** | SETTINGS > PICTURE, or quick menu > PICTURE: LCD COLOURS ON/OFF (softer colours like a real LCD; on by default on the 2.16, off on the 1.54) and LCD EFFECT, the pattern: OFF, GRID (a fine pixel grid), MATRIX (the 2.16's default: dark gaps between the pixels, like the real screens) or STRIPE (a red and a blue edge on each pixel), each explained on screen. INTENSITY (B steps 1X, 2X, 3X) sets how strong the pattern is. ON THE SHELL (off by default) puts the pattern on the shell, status bars, battery and clock too, at the normal size. Classic toys draw their own LCD dots, so it does not apply to them. |
| **Menu colour** | SETTINGS > MENUS > THEME: TamaNest's menus in green, mint, sea glass, blue, lavender, pastel pink, pink, berry, amber or grey. DARK MODE gives any of them dark menus. |
| **Custom status bars** | Hunger and happiness beside the game, in each toy's own style (hidden while the pet is out of its home). |
| **Quick menu** | Hold C for 2 s while playing: brightness, sound, PICTURE (size, LCD colours and effect, saturation, palette), SHELL (shell colours, custom shells, text colour, status bars and their food icons, clock, battery icon or icon and percentage), GAME (game speed, clock sync, tone, fast menus or screen off), then EZTOOLS, DLC, BUMP on the 4U/4U+, screenshot, SAVE & QUIT, RESTART ROM, EXPORT SAVE. |
| **EZTOOLS** | EZGOTCHI: edit Gotchi Points. EZCARE: fill hunger and happiness, cure sickness. EZGROW: grow to the next stage now; the game plays its own evolution (Plus Color, Hexagontchi, iD, iD L, P's, 4U, 4U+ and Meets/On/Some; not while the pet sleeps). VIRTUAL DEKA: donate 1000 Gotchi Points to the Big Heart Tamagotchi for the Magokorotchi item (Plus Color, Hexagontchi, iD, iD Lovely Melody, iD L). Classic toys: EZCARE and EZGROW for P1, P2, Angel, Morino, Umino, Genjintchi, Mothra, Tamaotch, Yasashii, the Devilgotchi, Digimon V1 (English) to V4, Connection V3, Uratama, Tama-Go and Friends (EZGOTCHI too for the last four); EZCARE for the Santaclautchi. |
| **Export save** | Writes the game with your pet as a `.sav` / ROM image to `exports/`, cross compatible with TamaEmu and Paramix. Their exported `.sav` files work too: put them in `roms/` as they are (no renaming). |
| **BUMP, Touch Spot cards and app link (4U/4U+)** | Quick menu > BUMP on the home screen: the toy's NFC BUMP without a second toy. Touch Spot cards and the app link come over Bluetooth from Rurounik's companion app for Android. |
| **MyMeets (Meets/On/Some)** | Connect the MyMeets app (or MixingMeets) over Bluetooth, like the real toy: Gotchi Points, items and more. Bluetooth is only on while the game is in its app mode. |
| **Connect two TamaNests** | Plus Color, Hexagontchi, iD, iD Lovely Melody, iD L and P's: the game's own connection menu works between two TamaNests over the air, like pointing two toys at each other (play, visits, presents). Start it on both, as on the real toys. Both need TamaNest 1.13.0 or newer. |
| **Meets/On/Some** | The Quick Menu shows NEST ON R61 under GAME. Choose X1 for the normal clock. FAST MENUS is only available on M!X. |
| **Screenshots** | Quick menu > SCREENSHOT: on the LCD 2.16 a camera button appears on the screen (tap it; the X closes it), otherwise a 3-second countdown; the game screen is saved to `screenshots/`. The main menu's SCREENSHOTS lists them by game with a small picture: open one large, then MORE > SEND TO PHONE shows a QR code that opens the picture (as a PNG) on a phone on the same Wi-Fi, or DELETE. |
| **DLC** | Put download files (items, food, games, destinations - also community patches, which arrive as destinations; locations for Meets/On/Some, two at a time) in the game's folder in `dlc/` (subfolders are fine), then quick menu > DLC > ADD FROM SD, which shows a picture of each item (B opens a page with a big picture). Works for iD, iD L, P's, 4U, 4U+ and Meets/On/Some. Files whose check number does not match (often fan-made) show a **!** and can be added anyway. |
| **Tone** | Quick menu > GAME > TONE, for each game: ENHANCED (brighter, the default), FILTERED (softer), ORIGINAL (a plain buzzer tone; on Meets/On a match for the real toy's buzzer) or, for colour games, PIEZO (the Meets/On buzzer sound). |
| **Date and time** | Set it by hand, or once from the internet with your time zone. It is never changed automatically. 12 or 24 hour clock (SETTINGS > DATE/TIME > CLOCK). |
| **Wi-Fi transfer** | FILE TRANSFER > WI-FI TRANSFER: upload, download and delete files on the SD card from any web browser on the same Wi-Fi, no app needed. A new access code every time; it only runs while the screen is open. |
| **USB DRIVE** | FILE TRANSFER > USB DRIVE: the SD card appears on your computer (Mac, Windows, Linux, Android with USB-OTG), no card reader needed. It can also show a card TamaNest cannot read (e.g. exFAT) so you can reformat it as FAT32. |
| **Battery friendly** | The device sleeps while the ROM sleeps (about 0.7 % per hour for the colour toys on the AMOLED 2.16; the On and Meets sleep too, in short naps between bursts of game time); the TamaNest menus sleep after 1 minute of inactivity. |
| **Updates** | SETTINGS > UPDATE > **CHECK ONLINE** over Wi-Fi (pick your network and type the password on the touch screen (AMOLED 2.16) or with the buttons, set it up from your phone with SET UP BY PHONE, or put `ssid=` / `password=` lines in `wifi.txt` on the SD card - TamaNest saves them and removes the password from the file so that your network information is never left exposed); or copy `tamanest.bin` to `update/` and choose SETTINGS > UPDATE > SD CARD; or use the installer page. Wi-Fi is only on while checking or downloading. |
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
- **Nest ON** runs ARMv4T instructions from user cartridges and RAM. The earlier Paramix Studio T18 model by mameise informed the device and save format. See [NOTICE.md](NOTICE.md).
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
