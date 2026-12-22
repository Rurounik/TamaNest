# R26 PIX13 · AMOLED 2.16″

**22 December 2026** · `1.12.0-r45a26-pix13` · [DigiNOW2.4 base](https://github.com/Rurounik/TamaNest/tree/3c18ec6e628aa0cd4731c5e5c4ff8fc7a6863b88) · [Português](LEIA_ME_DigiNOW2.md)

## Digimon Color and Pendulum Color clock sync

PIX12 stopped checking once a clock update succeeded. In a four-hour host run with Pendulum Color Godzilla, a 30-second Quick Menu pause left the game 30 seconds behind. PIX13 checks again after resuming, during normal play and at existing timed wakes. In the same test the final difference was below 1 ms. The board RTC reports whole seconds, so this test result describes the simulated case only.

**GAME → CLOCK SYNC** remains opt-in per ROM. At 1× the worker checks for a valid board time and a stable native clock. It accounts for the half-second timer and the unexecuted portion of a wake before adjusting quiet replay. Debug acceleration, active links, shake detection and unsafe screens defer adjustments. No new sleep timer or SD log is needed. Screen, audio, movement and save formats are unchanged.

## M!X light sleep from PIX12

The six recognised M!X editions use timed light sleep on battery at 1×. The scheduler reads the native clock, pet seconds and recurring call counter. It selects the earliest deadline and adjusts the lead time using measured recovery cost. An early key wake uses only the elapsed interval. Every second interrupt runs through the native handler, and visible or audible events play at normal speed.

The emulator keeps the display asleep across silent checks and waits for the existing audio task to park the codec. An active link, a pending save, charging, USB, low battery or an invalid clock prevents long sleep. The save format and radio protocol are unchanged.

## Pendulum Color audio from PIX11

All nine **Pendulum Color** editions use the PIX11 shake volume. At 50% SOUND, the shake amplitude doubles compared with PIX9. The buzzer, motion filter and manual **A+B+C** input are unchanged.

Above 50%, the isolated effect can use up to 112% of the original sample amplitude. While the buzzer is playing, the effect stays within the original full-scale setting to leave room for the game audio. Both mute controls remain effective. The 320 ms sample and 3 ms crossfade are unchanged.

## Digimon light sleep

The scheduler targets the next minute on the game clock, including the partial minute after a button wake or an alert. The initial lead is 150 ms plus 1% of the time left. After each silent recovery the scheduler updates the variable part of that lead. It accounts for sleep preparation and replays only elapsed time. The display stays dark until the game turns it on.

The original ROM decides which events to show and in what order. A timed wake schedules a background save once the game is quiet again. A player taking control restores normal periodic saves. Game images and save layouts are unchanged.

Disconnect USB to test sleep. Reconnect in the same game and read the `[NEST]` summary with the USB monitor. See [the guide](../README.md#digimon-light-sleep).

## Tamagotchi Pix

Hold **C** for two seconds and choose **PIX FUNCTIONS** for the shutter, camera and both swipe directions. See [Pix controls](../README.md#pix-controls) for the full-screen touch zones and the colour picker. Place your images in `roms/PIX/` and keep the existing filenames.

The Quick Menu includes display filters, borders, status indicators, speed, optional clock sync, fast menus, EZTOOLS, timed screenshots, restart and save export. **GAME → AUDIO** defaults to **ENHANCED** per game. A save can update the game list with a transparent portrait of the current pet.

**GAME → FAST MENUS** now defaults to on unless a preference is already saved. At 1×, hold physical **A** on the character strip or icon grid for repeat. The adapter uses short native taps on these screens. It leaves the full-screen touch gestures and camera shutter available. Turning the setting off restores native hold behaviour.

The worker now gets priority for internal RAM. Pix reuses the idle colour emulator buffer for hot memory pages and display transfers, with separate allocations as a fallback. The renderer expands pairs of opaque background pixels together. Additional pages for Explore and meals load before play. The audio task rebuilds its reserve during longer silences after slow ticks. [USB diagnostics](../README.md#pix-audio-and-usb-diagnostics) report the stack placement and time spent in the input queue. Only the PC writes the log.

The core reads the SPI file through a page cache. Saves include RAM, clock and modified flash sectors with integrity checks. A complete save replaces the previous one only after the write succeeds. Automatic checkpoints run when the toy goes to sleep or after five minutes if its flash has changed. Use **SAVE AND EXIT** to preserve the current frame before changing games.

## Tamagotchi Friends

The Friends bridge now copies the full player name from the same eight bytes as the ROM. Character changes no longer change the profile key. On load, the bridge can recover verified virtual contacts from older indexes, along with their stock and message history. It checks the native roster before importing any contact and keeps the original files.

Exchange Give now reaches the selector for meals, snacks and jewelry. A virtual snack uses the same category as a native snack. Text accepts the two special representations of registered contacts. Canceling an invalid selection closes it without starting a save transaction. The save format, daily limit and game rules are unchanged.

## Display fixes

The Digimon Quick Menu and game use the same colour settings. The Display menu shows a crop of the game and colour samples. The saturation control previews every step on the paused frame, from 50% to 200%. Closing the menu redraws the entire screen, even on a static clock.

Both shell pickers show a paused preview. At 5× the preview uses 4× so the border fits. The game resumes at 5×. Screenshots still use the original pixels. The changes leave the Tamagotchi colour preferences and save format intact.

## Digimon controls

Hold **C** alone for **2 seconds** to open the **TamaNest Quick Menu**. A short **C** goes back in the game. At home with no icon selected, tap **B+C** together to open the **Digimon settings**. The cartridge handles the transition without waiting for a long press. The native **A+B+C → B+C** debug sequence still takes priority.

## Highlights

- **Connect two devices.** Use native game menus for Digimon battles, PenC Jogres, M!X playdates and ON/Meets gift exchanges. ESP-NOW handles local sessions. Bluetooth LE remains available for compatible apps.
- **Use debug mode anywhere.** Press **A+B+C**, release, then **B+C** at home to advance the clock. Use the same sequence on the age and weight screen for the native debug menu. No jumper or cable is required.
- **Choose how each game looks and sounds.** Switch between a clean image and Grid, Matrix or Stripe patterns. Adjust saturation and borders. Digimon Color and Pendulum Color have separate piezo sound profiles.
- **Find your pet in the launcher.** Save at home to refresh the transparent character preview. The screenshot command still captures the whole game screen.

## Update an existing AMOLED installation

Extract the incremental ZIP over the root of your PIX5–PIX12 project or start with the complete PIX13 source. Follow the [Windows instructions](../README.md#build-on-windows). Keep your existing microSD and saves.

This source distribution excludes compiled firmware, game dumps, internal ROMs and saves. LCD 1.54″ owners should use [R45](https://github.com/Rurounik/TamaNest/tree/release-r45).

## Verification

The M!X host comparison ran each of the six images for 24 hours with and without the scheduler. All 1,440 samples per image matched, including growth, hunger, happiness and care flags. Each image recorded the same 133 screen activations, 338 sound starts and first evolution in both runs. The largest observed difference was 1 µs of emulated time. Board power use and wake latency remain unmeasured.

With SOUND at 50% and the game volume on high, the isolated mixer output from all nine games matched the approved five-second preview across all 160,000 samples. Host replays covered the egg and training on all nine Pendulum Color images. Both manual and sensor contacts use the native input. The tests check three native volume levels, muted playback, extra contacts during the game’s own debounce and rapid retriggering. See [test conditions](TESTES_DigiNOW2.txt) for error rates on simulated inputs.

The PIX7 24-hour replay covered eight Digimon Color and nine Pendulum Color games. All 424 screen activations matched continuous execution. Across 108 day-long runs including that series, all 2,951 starts and 1,404 state checks matched. The 31 unattended Godzilla calls each repeated five times. A separate worker test simulated the board clock and SD pauses. Hardware power use and wake latency still need measurement.

Both Pix games resumed saves in both directions between PIX4 and PIX5. Their clocks, pictures and raw samples matched for 600 steps per game and direction. Tests covered button holds, fast menus, audio timing, saves, camera controls and touchscreen gestures. See [test conditions](TESTES_DigiNOW2.txt). ESP-IDF linking, performance and sound on the physical device still need verification.

The [host report](TESTES_DigiNOW2.txt) also includes the previous DigiNOW2.4 results. The two simulated Digimon runs each covered 472 paired cases. Physical two-board radio tests remain outstanding.

[Controls and microSD](../README.md#digimon-controls) · [Connection guide](../README.md#connect-two-handhelds) · [Credits](../README.md#credits)
