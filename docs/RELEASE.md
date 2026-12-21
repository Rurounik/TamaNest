# Rurounik source releases

| Display | Current source | Build and update |
| --- | --- | --- |
| Waveshare AMOLED 2.16″ | [R26 DigiNOW2.4](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26) | [Windows and USB](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26#build-on-windows) |
| Waveshare LCD 1.54″ | [R45](https://github.com/Rurounik/TamaNest/tree/release-r45) | [ESP-IDF](https://github.com/Rurounik/TamaNest/tree/release-r45#build-from-source) |

The [DigiNOW2.4 notes](https://github.com/Rurounik/TamaNest/blob/release-amoled-r26/docs/RELEASE.md) cover the latest AMOLED changes. For the AMOLED 2.16″, get [full source](https://github.com/Rurounik/TamaNest/releases/download/amoled-r26-diginow2.4/Rurounik_R45_AMOLED216_R26_DigiNOW2_4_Fontes.zip) or the [incremental update](https://github.com/Rurounik/TamaNest/releases/download/amoled-r26-diginow2.4/Rurounik_R45_AMOLED216_R26_DigiNOW2_4_Incremental.zip) for DigiNOW2 through 2.3. See the [board selector](../README.md#choose-your-board) for other editions.

## Working on the base branch

`main` retains the upstream build system and installer files. The images in `web/` belong to that base. Build the device editions from their respective branches.

For an isolated test build of the base, set `TAMANEST_VER` on the command line and use a separate build directory.

```sh
idf.py -B build-dev -DTAMANEST_VER=0.9.9 build
```

The base updater reads `UPDATE_URL_DEFAULT` in `main/main.c`. Its web installer and manifests are separate from the AMOLED USB update procedure.
