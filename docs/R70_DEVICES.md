# R70 · Restored devices

The following R63 reference sections describe the restored devices. Revision numbers identify when a feature was introduced. R70 supports both boards. For the current scanner and build instructions, see the [R70 guide](../README.md).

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
a late frame. See the [R58 checks](https://github.com/Rurounik/TamaNest/blob/wavie-1.16.2-r58/docs/RELEASE_NOTES.md) for the original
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
and settings. See the [release notes](https://github.com/Rurounik/TamaNest/blob/wavie-1.16.2-r58/docs/RELEASE_NOTES.md).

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
| A | Left or back on D-Ark, D-3 and 25th. |
| B | Right or confirm on D-Ark, D-3 and 25th. |
| Tap C | Power on the D-3 and D-Ark. On the four-key 25th, TamaNest pauses the game and turns off the panel. Press any button to wake. |
| Hold C for two seconds | Open the TamaNest quick menu without sending Power |
| Touch left or right | Left sends A (back), right sends B (confirm). D-3 and 25th respond on touch down. D-Ark still supports Card Slash. |
| Touch top or bottom | Previous or Next, respectively |
| Hold C first, then A or B on any Digivice | A sends Next and B sends Previous. Release all buttons before using Power or the quick menu. |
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

Both boards use the [Digivice USB monitor](../tests/DIGIVICE_USB.cmd) on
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

Wait for **BATTLE** on both displays. On R77 and later, press **B** on one
handheld, including the D-3 and 25th. A goes back on all three Digivices.
Use DIGIMON on PenC for VS OTHERS. PENDULUM only pairs with another PenC.
If both players press together, TamaNest
selects a single initiator. Each ROM controls its own eligibility, battle and
result. PENDULUM, JOGRES and XROS use separate protocols.

Keep the quick menu closed until the exchange ends. Opening it disconnects the
radio. If interrupted, return to the battle screen on both handhelds and retry.
Automatic saves wait for the link to finish. R27 saves keep the same format.

R78 keeps one local B press for up to 15 seconds during discovery. Leaving
the battle screen clears it. Use `tests/DIGIVICE_USB.cmd` on either board
to capture ESP-NOW startup, pairing and traffic counters. Service 68 is the
common mode. A different service on each board means the modes do not match.
Stage callbacks with result 0 indicates successful driver startup. Paired 1
indicates a peer. An ordinary completed common battle carries 33 bytes each
way, including the one-byte negotiation. The diagnostic does not log MAC
addresses or game payloads.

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


### Pocket Pikachu

| Model | Details |
| --- | --- |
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
