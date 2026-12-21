# R26 DigiNOW2 · AMOLED 2.16″

**21 December 2026** · `1.12.0-r45a26-diginow2` · [Source](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26) · [Português](LEIA_ME_DigiNOW2.md)

This Rurounik release targets the **Waveshare ESP32-S3-Touch-AMOLED-2.16**. It brings 17 Digimon Color and Pendulum Color editions to the same handheld as R45 Classics, M!X and ON/Meets.

## Highlights

- **Connect two devices.** Use native game menus for Digimon battles, PenC Jogres, M!X playdates and ON/Meets gift exchanges. ESP-NOW handles local sessions. Bluetooth LE remains available for compatible apps.
- **Use debug mode anywhere.** Press **A+B+C**, release, then **B+C** at home to advance the clock. Use the same sequence on the age and weight screen for the native debug menu. No jumper or cable is required.
- **Choose how each game looks and sounds.** Switch between a clean image and Grid, Matrix or Stripe patterns. Adjust saturation and borders. Digimon Color and Pendulum Color have separate piezo sound profiles.
- **Find your pet in the launcher.** Save at home to refresh the transparent character preview. The screenshot command still captures the whole game screen.

## Update an existing AMOLED installation

Download the [source ZIP](https://github.com/Rurounik/TamaNest/archive/refs/heads/release-amoled-r26.zip) and follow the [Windows instructions](../README.md#build-on-windows). Build once, check each board separately and use the same version on both. DigiNOW1 users can keep their existing microSD setup and saves.

This source distribution excludes compiled firmware, game dumps, internal ROMs and saves. LCD 1.54″ owners should use [R45](https://github.com/Rurounik/TamaNest/tree/release-r45).

## Verification

All 472 paired cases passed in each of two simulated runs, with normal growth and with the debug timer. The [host report](TESTES_DigiNOW2.txt) includes the commands and limitations. The ESP-IDF build and physical two-board radio tests remain outstanding.

[Controls and microSD](../README.md#digimon-controls) · [Connection guide](../README.md#connect-two-handhelds) · [Credits](../README.md#credits)
