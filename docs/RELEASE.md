# R26 DigiNOW2.4 · AMOLED 2.16″

**21 December 2026** · `1.12.0-r45a26-diginow2.4` · [DigiNOW2 base](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26) · [Português](LEIA_ME_DigiNOW2.md)

This Rurounik release targets the **Waveshare ESP32-S3-Touch-AMOLED-2.16**. It brings 17 Digimon Color and Pendulum Color editions to the same handheld as R45 Classics, M!X and ON/Meets.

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

Extract the incremental ZIP over DigiNOW2, DigiNOW2.1, DigiNOW2.2 or DigiNOW2.3, or start with the complete DigiNOW2.4 source. Follow the [Windows instructions](../README.md#build-on-windows). Build once, check each board separately and use the same version on both. DigiNOW1 users can keep their existing microSD setup and saves.

This source distribution excludes compiled firmware, game dumps, internal ROMs and saves. LCD 1.54″ owners should use [R45](https://github.com/Rurounik/TamaNest/tree/release-r45).

## Verification

All 472 paired cases passed in each of two simulated runs, with normal growth and with the debug timer. The [host report](TESTES_DigiNOW2.txt) includes the commands and limitations. The ESP-IDF build and physical two-board radio tests remain outstanding.

[Controls and microSD](../README.md#digimon-controls) · [Connection guide](../README.md#connect-two-handhelds) · [Credits](../README.md#credits)
