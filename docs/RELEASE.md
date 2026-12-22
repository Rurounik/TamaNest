# R26 PIX5 · AMOLED 2.16″

**21 December 2026** · `1.12.0-r45a26-pix5` · [DigiNOW2.4 base](https://github.com/Rurounik/TamaNest/tree/3c18ec6e628aa0cd4731c5e5c4ff8fc7a6863b88) · [Português](LEIA_ME_DigiNOW2.md)

This Rurounik test release updates **Pix Wave 2** and **Pix Party** to the **Waveshare ESP32-S3-Touch-AMOLED-2.16**. Both use the Sonix machine adapted from TamaCube by maragotchi. The first-generation Pix is outside this release.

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

Extract the incremental ZIP over PIX4, PIX3, PIX2, PIX1 or DigiNOW2.4 or start with the complete PIX5 source. Follow the [Windows instructions](../README.md#build-on-windows). Keep your existing microSD and saves.

This source distribution excludes compiled firmware, game dumps, internal ROMs and saves. LCD 1.54″ owners should use [R45](https://github.com/Rurounik/TamaNest/tree/release-r45).

## Verification

Both games resumed saves in both directions between PIX4 and PIX5. Their clocks, pictures and raw samples matched for 600 steps per game and direction. Tests covered button holds, fast menus, audio timing, saves, camera controls and touchscreen gestures. See [test conditions](TESTES_DigiNOW2.txt). ESP-IDF linking, performance and sound on the physical device still need verification.

The [host report](TESTES_DigiNOW2.txt) also includes the previous DigiNOW2.4 results. The two simulated Digimon runs each covered 472 paired cases. Physical two-board radio tests remain outstanding.

[Controls and microSD](../README.md#digimon-controls) · [Connection guide](../README.md#connect-two-handhelds) · [Credits](../README.md#credits)
