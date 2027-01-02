# Changes

[Current downloads](../README.md#r120-downloads) · [All releases](https://github.com/Rurounik/TamaNest/releases) · [Earlier editions](#earlier-editions) · [Original project](#original-project)

The Rurounik entries below describe each revision at the time it was built. For current pairing and installation instructions, use the [R120 guide](GUIDE.md).

## R120 · Progressive LightSleep for Digimon Color and Pendulum Color

[Release and downloads](https://github.com/Rurounik/TamaNest/releases/tag/wavie-1.18.0-r120) · [Firmware builds](https://github.com/Rurounik/TamaNest/actions/runs/53293942594) · [LightSleep logs](GUIDE.md#lightsleep)

- On AMOLED 2.16″ and LCD 1.54″, the emulator checks successive minutes on a copy of the game before it sets the wake timer. It stops before screen, sound or link activity, a long routine or a step it cannot verify. At 40% battery or higher, the forecast can cover up to 12 hours.
- Before sleeping, the emulator prepares recovery points in RAM at half-hour intervals. Pressing A, B or C wakes the board early. The emulator uses only a point at or before the elapsed time and discards the rest. Clock synchronization accounts for RTC drift during recovery.
- If a wait would cross the autosave deadline, the firmware saves the current game before sleeping. If power fails, the last completed save is the recovery point.
- The R118 and R119 test builds introduced M!X power diagnostics and improved Digimon recovery. R120 keeps the R117 AMOLED display fix. Session summaries now use the R120 prefix. Look for `R120DLOG.CSV` and `R120PLOG.CSV` for individual waits, and `R120NAP.CSV` for M!X on AMOLED.
- Digimon Color V1, Digimon Color Godzilla, Pendulum Color 9 and Pendulum Color Godzilla each ran for 15 simulated days with regular care. Across 2,419 intervals, all 6,193 state comparisons matched a continuously running reference. The longest verified interval with a live pet was 11 h 29 min 20 s. Battery life still needs to be measured on the device.

## R117 · AMOLED fix for Pendulum Color and Digimon Color

[Release and downloads](https://github.com/Rurounik/TamaNest/releases/tag/wavie-1.18.0-r117) · [Firmware builds](https://github.com/Rurounik/TamaNest/actions/runs/53226683234) · [Display check](GUIDE.md#check-the-amoled-display) · [LightSleep logs](GUIDE.md#lightsleep)

- The 2.16″ AMOLED could retain fragments of a sprite, a clock digit or a training graphic after a transition. The renderer now redraws the rectangle containing the changes, including the space between them. It locks the panel for each strip and waits for the transfer to finish before reusing the pixel buffer.
- The original report covered Pendulum Color 9 and Godzilla. The fix was confirmed on the AMOLED. The host display tests also check delayed transfers, retries and recovery from failed writes. Wider updates can send more pixels when changes are far apart.
- The LCD 1.54″ keeps its existing renderer. Both boards keep the R116 LightSleep behavior, short C wake, Bank data format, saves and partition layout. Session logs now use the `R117` prefix.
- In 15 simulated days on each board profile, all 20 Digimon Color and Pendulum Color editions matched the R116 sleep schedules and daily game states. Across 40 runs the tests recorded 77,704 waits, including 69,108 longer than a minute.
- Long sleep intervals continued through day 15 in the M!X, P’s, 4U, 4U Plus, iD, iD L, Plus Color and Hexagontchi simulations. Both board profiles also passed the ON/Meets wake event replays. Current draw and battery life require measurements on the device.

## R116 · LightSleep on both displays and short C taps

[Release and downloads](https://github.com/Rurounik/TamaNest/releases/tag/wavie-1.18.0-r116) · [Firmware builds](https://github.com/Rurounik/TamaNest/actions/runs/53210610253) · [Online tests](https://github.com/Rurounik/TamaNest/actions/runs/53210610310) · [Session logs](GUIDE.md#lightsleep)

- A short C tap can wake Digimon Color and Pendulum Color even when the clock check outlasts the original 50 ms input window. The UI renews the window after the emulation task returns and polls through release and the 90 ms game pulse.
- The wake regression now runs on both builds. The emulator delivered all 480 short C taps under injected delays, compared with 200 in R115. A, B and timer-only wake passed all 1,440 remaining cases in each revision.
- Nine Digimon Color and eleven Pendulum Color editions completed 15 simulated days on each board profile. All 300 daily reference states matched both profiles. The tests measure simulated game time. Physical button timing, current draw and battery life still need hardware measurements.
- The R116 images retain the existing partition layout and save formats. The diagnostic CSV filenames now start with `R116`.

### LightSleep development included in R116

| Revision | Change |
| --- | --- |
| R115 | Digimon Color and Pendulum Color forecast silent intervals using a temporary copy of the running game. Pending motion, link or sound requests keep the game active. |
| R114 | Plus Color and Hexagontchi use RTC timing while the display is off and keep infrared activity out of long waits. |
| R113 | iD, Lovely Melody, iD L, 15th Anniversary and Princess Spacy use the native clock. iD can resume long waits after a cancelled transfer. |
| R112 | 4U and 4U Plus schedule around native RTC interrupts and active NFC, BLE and BUMP operations. |
| R111 | P’s preserves alerts and coordinates display transitions with sleep. |
| R110 | ON and Meets follow the game’s RTC alarm and retain oscillator phase on early wake. |
| R109 | Both board profiles enable CPU power-down during LightSleep, retain cache state and reduce idle audio power. |
| R108 | M!X can resume long waits after the final scene without manually advancing the pet clock. |
| R107 | The firmware parks idle peripherals and records sleep statistics on exit. |
| R106 | M!X schedules room waits from game RTC events. |

## R105 · Digimon Color and Pendulum Color mods

[Release and downloads](https://github.com/Rurounik/TamaNest/releases/tag/wavie-1.18.0-r105) · [Firmware builds](https://github.com/Rurounik/TamaNest/actions/runs/53094045546) · [ESP32-S3 test kit](https://github.com/Rurounik/TamaNest/actions/runs/53094045585) · [Mod guide](GUIDE.md#digimon-color-and-pendulum-color-mods)

- The launcher and core recognize cartridge layouts from native function addresses. Mods can change the first 64 KiB, game text, artwork and other data without needing a registered checksum. This also removes the Color20TH content check that rejected PenGZ Jump.
- The loader keeps the 8 MiB size requirement, BIOS verification, existing edition IDs and save checks. When the layout is ambiguous, the loader avoids opening a save under the wrong edition.
- Color20TH SINGLE and TAG wait for the game's input countdown to finish before offering a connection. This prevents an early room from freezing the game before it accepts the first B press.

## R104 · Color20TH and Digimon Bank

[Development build](https://github.com/Rurounik/TamaNest/tree/9523b0d48cb56bbf431de37c81f3f0069a6e0019) · Included in the R105 release

- Adds Color20TH v1.30 EN with both JP1 settings, optional egg unlocks, two partners, eight in-game backups, 20TH EXPORT and a 147-entry Digidex.
- Adds 20TH deposit, withdrawal, swap and album import. The first Bank write migrates older files to DBK3 and retains a backup. Copy the whole saves folder before upgrading if you might downgrade.
- Adds Color20TH connection modes, including COLOR, SINGLE, TAG and COPY.

## R103 · Online menus, Xros Wars and Jogress

[Release and downloads](https://github.com/Rurounik/TamaNest/releases/tag/wavie-1.18.0-r103) · [Source](https://github.com/Rurounik/TamaNest/tree/wavie-1.18.0-r103) · [Firmware builds](https://github.com/Rurounik/TamaNest/actions/runs/52987052442) · [Online tests](https://github.com/Rurounik/TamaNest/actions/runs/52987052476)

- Opens the room menu while Wi-Fi connects on Plus Color, Hexagontchi, iD, iD L, P’s, 4U, 4U+, M!X, ON, Meets, Digimon Color and Pendulum Color. The keypad updates the code and the highlighted keys independently. In a six-digit test it sent 82% fewer pixels to the display.
- Tries the last known Wi-Fi channel first and can search all channels if the router has moved. Cancelling a connection lets the network task finish before returning control to the game.
- Adds online battles between two Xros Wars games. The separate **DIGIMON** option still supports standard battles.
- Adds online Jogress for Pendulum Color. Both players confirm before the exchange. The firmware and relay handle two or four records according to the pairing. The original games determine the evolution.
- Tests with emulated ESP32-S3 devices covered 121 pairings across 11 Pendulum Color editions using compatible partners. Separate tests exercised the public relay, including P’s rooms with four players and both display configurations.

## R102 · ON and Meets room controls

- Opens the online menu at the first connection prompt and starts Wi-Fi in the background. The player can choose **HOST** or enter a room code while the network connects.
- Redraws only the changed parts of the keypad and moves focus to **OK** after six digits. A held button must be released before it can confirm the next step.

## R101 · M!X online

- Adds Wi-Fi rooms for **PLAY**, **FORTUNE**, **ITEM**, **PROPOSE** and the special **GIFT** on Anniversary Gift. Availability depends on the game.
- Supports playdates and item transfers between compatible M!X and Meets games. The players choose a matching activity before the transfer starts.

## R100 · ON and Meets

[Release and downloads](https://github.com/Rurounik/TamaNest/releases/tag/wavie-1.18.0-r100) · [Source](https://github.com/Rurounik/TamaNest/tree/wavie-1.18.0-r100) · [Firmware builds](https://github.com/Rurounik/TamaNest/actions/runs/52882200016) · [Connection tests](https://github.com/Rurounik/TamaNest/actions/runs/52882200073)

- Keeps a small translation cache available during Wi-Fi sessions and restores extra memory in separate blocks when necessary. Leaving the game no longer depends on allocating one large block again.
- Gives the AMOLED display buffer priority on return from a room. Reduces background polling and skips copies of frames hidden by the connection panel.
- Handles a new infrared address on repeat visits. A targeted fix lets Sanrio Meets EN R37 RC1 read its diary message after a visit without changing the ROM file.
- Smooth mode presents complete frames. Fast Menus can complete the first home navigation frame earlier while preserving the normal walking pace and the ROM's skip controls.
- Fewer checks of inactive timers and unchanged input flags reduce CPU work, including during the dress minigame. Both boards share the T18 core, fast item writes, Moon Terrace lookup improvements and the M!X-style audio path. ESP-NOW and Bluetooth remain available.
- Tests covered ON Wonder Garden and translated Fantasy Meets, including rapid button presses and save compatibility. Physical board testing was still pending at release.

## R99 · 4U and 4U+ pairing

Pair by six-digit code first, then confirm the activity and the roles on the two devices. Opening the connection screen now waits for a fresh tap. The **4U WI-FI** quick menu entry is available for receiving at home.

## R98 · ON and Meets online

Adds Wi-Fi rooms for playdates, presents, marriage, travel and Tama Pet. Transfers use the original games' messages. The devices wait for both sides to finish before applying changes.

## R97 · Dress Up

The second 4U or 4U+ contact can reuse the first room for up to four minutes. The radio is released while players choose an outfit.

## R96 · 4U and 4U+ online

Adds two-device rooms for supported NFC activities, including greetings, photos, exchanges, Dress Up and proposals. A cancelled session restores the staged changes.

## R95 · Hexagontchi

Adds pairing with iD, Lovely Melody and iD L through the compatible in-game connection menus.

## R94 · Cross-model connections

Adds P’s and iD L **PLAY** and **PROPOSE**, plus the connection between iD L and Plus Color. The P’s iD L menu accepts touch to create or join a room.

## R93 · More P’s activities

Adds two-player **EXCHANGE**, **PROPOSE** and **VISIT**, including the return contact. Group **PLAY** remains available to two, three or four players.

## R92 · Tamagotchi P's online

Play HIDESEEK or COOKING over Wi-Fi with two, three or four devices.
In PLAY the host picks INVITE and one to three friends. Each friend picks
GO PLAY. Hold A for 0.8 seconds or tap at the connection prompt. The host
presses B once the room is full. Local ESP-NOW still pairs two devices.

[Room codes, controls, updates and tests](R92_ONLINE.md)

## R91 · AMOLED TLS 008D

Update AMOLED 2.16 first if creating or joining a room stops at TLS 008D.
LCD 1.54 can stay on R90. R91 uses the same optimized room protocol and
keeps the LCD keyboard touch controls.

[Wi-Fi memory fix, application-only updates and hardware checks](R91_ONLINE.md)

## R90 · repeat iD and iD L connections

Use R90 or R91 on both consoles for online iD and iD L play. This fixes a
SYNC ERROR on repeat connections, including Princess Spacy and 15th
Anniversary. It keeps the optimized transfer and LCD keyboard touch.

At STAND BY, hold A for 0.8 seconds or tap the screen.
Select iD L on both iD L games.
Select iD on both sides when pairing with an original iD or Lovely Melody.

[Menus, transfer behavior and verification](R90_ONLINE.md)

## R89 · Faster iD transfers

The firmware handles acknowledgements locally and exchanges the game data in larger blocks. It also enables touch on the LCD Wi-Fi keyboard. [R89 notes](R89_ONLINE.md)

## R88 · iD and iD L online

The first version of the iD room protocol covered iD, Lovely Melody and iD L. The optimized protocol replaced this version. [Archived R88 test notes](R88_ONLINE.md)

## R87 LCD 1.54 · Plus Color online

R87 is an LCD-only firmware fix for TLS 008D. An AMOLED 2.16 running R86
can host or join an R87 LCD room. The server, room code, local ESP-NOW
controls and native connection modes are unchanged.

The LCD uses its reserved snapshot buffer while gameplay and autosaving
are parked. It makes room in internal RAM for Wi-Fi and TLS by moving
the running Plus Color state into PSRAM for the exchange, then tries to
restore fast memory. A failed allocation leaves the working game intact.
A pre-upgrade TLS allocation error can trigger one fresh connection.
Certificate and hostname checks remain enabled. A started session never
gets replayed. Run FAST_UPDATE_LCD.cmd from R86 with the incremental
files, or select the LCD image for an ESPConnect full flash.

[Plus Color and Hexagontchi pairing](R86_ONLINE.md)

## R86 · Plus Color and Hexagontchi online

Choose the usual connection in each game. At STAND BY, touch the screen
or hold A for 0.8 seconds, then choose HOST or JOIN. Both players need R86.
Use TMGC+COLOR to pair a Hexagontchi with a Plus Color and HEXAGONTCHI
to pair two Hexagontchis. Direct B still starts local ESP-NOW.

[Pairing, supported modes and troubleshooting](R86_ONLINE.md)

## R85 · Digimon Color and Pendulum Color online

Both players need R85. At the native BATTLE waiting screen, touch the
screen or hold A for 0.8 seconds, choose HOST or JOIN and share the
six digits. Either player can press B once both are connected.
Pressing B directly in the original game still selects local ESP-NOW.

[Pairing, troubleshooting and test coverage](R85_ONLINE.md)
for AMOLED 2.16 and LCD 1.54. The new relay uses one secure WebSocket
per device and a Cloudflare Durable Object per active room.

## R84 · Online rooms over HTTPS

[Room setup and troubleshooting](R84_ONLINE.md) for Digimon Color and
Pendulum Color on AMOLED and LCD. Online uses a persistent HTTPS client,
with the previous secure WebSocket as a pre-registration fallback.
Pressing B directly at BATTLE still starts local ESP-NOW.

## R83 · Digimon Color and Pendulum Color

Touch the battle waiting screen or hold A to open HOST / JOIN.
Press B directly on the original screen for local ESP-NOW.
The [R83 guide](R83_ONLINE.md) covers pairing, supported modes,
the relay and reproducible tests for both AMOLED and LCD.

## R82 · Classics

The [R82 controls](R82_CLASSICS.md) keep the native physical order
for Super Gyaoppi and Nikko. The other five pets use A for next, B for
confirm and C for back, with additional AMOLED touch directions and LCD
shortcuts. R81 saves, ROMs and skins are compatible.

## R81 · Classics

The [R81 guide](R81_CLASSICS.md) covers the in-game C command on
AMOLED and the display and button timing fixes for Prince & Princess
and Apollo 8 on both boards. The R79 saves and R80 skins still work.

## R80 · Classics

The [R80 guide](R80_CLASSICS.md) covers the new AMOLED controls,
LCD button shortcuts, screen updates and microSD artwork for the seven pets.
This test branch keeps the R79 save format and the original game clocks.

## R79 · Classics

Test firmware for AMOLED 2.16″ and LCD 1.54″. This branch adds Super Gyaoppi,
Big Cat, three Apollo pets, Elfin Twins and Nikko on top of R78.
See the [R79 guide](R79_CLASSICS.md) for installation, controls, ROM identification,
LightSleep, care tools and the remaining on-device tests. No game ROMs are bundled.

## R78 · ESP-NOW test firmware for AMOLED 2.16″ and LCD 1.54″

Based on [R77](https://github.com/Rurounik/TamaNest/releases/tag/wavie-1.18.0-r77).
R78 frees internal memory for ESP-NOW, retries failed radio startup before
pairing and accommodates a later second player on the battle screen.
The R77 Digivice optimizations, button layout and save formats are retained.

The [R78 source](https://github.com/Rurounik/TamaNest/tree/f399d6a0b52144dc7353b4c29d6cf2a1405fe8f7)
builds both boards with ESP-IDF 6.1. Choose `01_BUILD_AMOLED.cmd`, `01_BUILD_LCD.cmd`
or `01_BUILD_INCREMENTAL.cmd` for both. The first build after R69 can take longer
because the generated configuration now limits routine logs to warnings and errors.
The menu and file tools are built for size. Both original 3 MiB OTA slots remain in place.

### Guia rápido da R78

O [relatório do Digivice](R77_DIGIVICE.md) explica os testes de desempenho
e como medir o 25th e o D-3 no aparelho. O incremental da R78 parte da R77 completa.

Extraia o incremental sobre a pasta do projeto R77, com o projeto fechado. Use o CMD
da sua tela. O resultado completo fica em `build/ESPConnect/`. Para atualizar só o
aplicativo em uma placa já configurada com a R77, use `FAST_UPDATE.cmd` no AMOLED
ou `FAST_UPDATE_LCD.cmd` no LCD. A imagem completa para ESPConnect é gravada em
`0x0` e pode redefinir configurações e a seleção do slot OTA. Faça uma cópia do cartão
antes do primeiro teste, em especial de `saves/` e do Bank.

Para batalhar com o Pendulum Color, selecione **LINK → VS OTHERS** no Digivice
e **BATTLE → CONNECT → DIGIMON** no Pendulum. Quando os dois mostrarem
**BATTLE**, aperte **B** em um deles. A opção **PENDULUM** usa outro protocolo.
O [guia de conexões](R70_DEVICES.md#esp-now-battles) inclui os outros modos.
O monitor `tests/DIGIVICE_USB.cmd` também aceita os eventos do rádio do Tamagezi.

Em **Settings → ROMs → ROM Folders**, o padrão é **AUTO**. Se você já usava
**OFF**, essa escolha continua valendo. AUTO procura as ROMs reconhecidas na raiz do
microSD e em subpastas, inclusive dentro de `roms/`. A busca acontece ao montar o cartão,
ao voltar de File Transfer e pelo comando **Rescan SD**. Ele força uma nova identificação
e informa as contagens de jogos, mudanças, conflitos e erros. OFF só lista jogos
dentro de `roms/` e mantém as ROMs onde estão.

| Aparelhos | Pasta de destino no microSD |
| --- | --- |
| Digivice 25th, D-3 e D-Ark | `roms/COLOUR DIGIMON/DIGIVICE/` |
| Tamagezi EN | `roms/COLOUR VPETS/` |
| Digimon Color e Pendulum Color, com Bank e Digidex | `roms/COLOUR DIGIMON/DMC/` e `roms/COLOUR DIGIMON/PENC/` |
| Nano Blue Lock | `roms/COLOUR TMGC/NANO/` |
| P’s, Station e Pocket Designer | `roms/COLOUR TMGC/PS/` |
| ON, Meets e Some | `roms/COLOUR TMGC/ON/` |
| M!X | `roms/COLOUR TMGC/MIX/` |
| Plus Color e Hexagontchi | `roms/COLOUR TMGC/COLOR/` |
| iD, iD L, 4U e 4U+ | Subpastas `ID/`, `IDL/`, `4U/` e `4UPLUS/` de `roms/COLOUR TMGC/` |
| Tamagotchi clássicos | `roms/CLASSIC TMGC/` |
| Digimon clássicos, D-Power e D-Tector | `roms/CLASSIC DIGIMON/` |
| Pocket Pikachu 1 e 2, Pokémon Breeder mini | `roms/CLASSIC OTHER/` |

A identificação usa o conteúdo do arquivo. A mudança de pasta preserva o nome
e os bytes originais. Os saves continuam associados ao nome base. Evite trocar esse
nome depois de começar a jogar. Para nomes acima de 63 bytes, o firmware cria uma
chave curta estável para os saves e mantém o nome completo no cartão. Dois arquivos
com o mesmo nome base podem compartilhar a mesma chave. Nessa situação o segundo
fica no lugar e o aparelho informa o conflito no Rescan SD. Uma falha de gravação
mantém a origem disponível para leitura.

O scanner aceita imagens descompactadas. Arquivos desconhecidos ficam onde estão.
Pastas de dados como `saves/`, `bios/`, `dlc/`, `skins/`, `backup/`, `backups/`,
`exports/`, `update/` e entradas ocultas que começam com ponto ficam de fora.
Uma pasta com sublinhado inicial entra na busca. O limite do catálogo é de 256 jogos
coloridos e 64 clássicos. Os caminhos completos devem ter menos de 512 bytes.
O nome ainda pode ajudar a mostrar idioma ou edição em variantes sem assinatura
cadastrada. A edição do ON/Meets também pode ser aprendida ao iniciar o jogo.

O Digivice e o Tamagezi usam o arquivo do cartucho. Digimon Color e Pendulum Color
continuam precisando das respectivas BIOS em `bios/`. Para os controles, detalhes de
conexão e gerenciamento do Bank, veja o [guia dos aparelhos](R70_DEVICES.md).
Use apenas ROMs dos seus próprios aparelhos.

## R77 · Digivice and Tamagezi

[Release](https://github.com/Rurounik/TamaNest/releases/tag/wavie-1.18.0-r77) · [Test report](R77_DIGIVICE.md)

The AMOLED 2.16″ and LCD 1.54″ builds include Digivice, Tamagezi and the ON / Meets improvements. Based on [TamaNest 1.18.0 by WavieGotchi](https://github.com/WavieGotchi/TamaNest/tree/cabe62f0bbb580983478c6fb03a214f7b410acb7).

| Waveshare ESP32-S3 | Full USB image for ESPConnect | Incremental build | App-only update |
| --- | --- | --- | --- |
| AMOLED 2.16″ · 480 × 480 | [**TamaNest_AMOLED216.bin**](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.18.0-r77/TamaNest_AMOLED216.bin) | `01_BUILD_AMOLED.cmd` | `FAST_UPDATE.cmd` |
| LCD 1.54″ · 240 × 240 | [**TamaNest_LCD154.bin**](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.18.0-r77/TamaNest_LCD154.bin) | `01_BUILD_LCD.cmd` | `FAST_UPDATE_LCD.cmd` |

[R77 firmware source ZIP](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.18.0-r77/TamaNest_R77_Source.zip) · [SHA-256](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.18.0-r77/SHA256SUMS) · [Source at this release](https://github.com/Rurounik/TamaNest/tree/wavie-1.18.0-r77)

> [!IMPORTANT]
> Back up your microSD saves before flashing. Select **one** image for your panel and flash it over USB at **`0x0`** in ESPConnect. A full image resets OTA selection and may reset settings. Keep full images out of the SD update folder. The historical web installer and upstream online updater do not install R77.

### Digivice development

[Device guide](R70_DEVICES.md) · [R71](R71_DIGIVICE.md) · [R72](R72_DIGIVICE.md) · [R73](R73_DIGIVICE.md) · [R74](R74_DIGIVICE.md) · [R75](R75_DIGIVICE.md) · [R76](R76_DIGIVICE.md)

## R69 · ON and Meets

[Release and downloads](https://github.com/Rurounik/TamaNest/releases/tag/wavie-1.18.0-r69)

- Smooth mode presents complete frames. With Fast Menus enabled, the first home navigation frame can finish earlier. The normal walking pace and the ROM's skip controls remain in place.
- The emulator handles repeated checks of inactive timers and unchanged input flags in fewer steps. This reduces CPU work during gameplay, including the dress minigame.
- The two boards share the T18 core, fast item writes, Moon Terrace lookup improvements and the M!X-style audio path. ESP-NOW and Bluetooth remain available.
- Host tests covered ON Wonder Garden and translated Fantasy Meets, including rapid button presses and R68 save compatibility. Physical board testing is still pending.

### Instalação da época

1. Faça uma cópia dos saves no microSD. Baixe apenas o BIN correspondente à sua tela.
2. Grave por USB no ESPConnect em **`0x0`**. A instalação completa pode redefinir configurações. Os BINs completos não servem para atualização pelo cartão SD.
3. Confira **RUROUNIK R69** no menu inicial. Em **Settings → Update**, a versão da base continua 1.18.0. Para o ON/Meets, use **Smooth** com **Fast Menus** ligado.

Para compilar no Windows com ESP-IDF 6.1, extraia o ZIP de fontes. Execute `00_PREPARAR.cmd` uma vez e escolha o comando da sua placa ou `01_BUILD_INCREMENTAL.cmd` para as duas placas. Os BINs completos ficam em `build/ESPConnect/`. Os comandos FAST_UPDATE gravam apenas o aplicativo em uma instalação compatível.

## Earlier editions

**[R58 · Nano Blue Lock and Digivice Color Evolution](https://github.com/Rurounik/TamaNest/releases/tag/wavie-1.16.2-r58)** · [AMOLED 2.16″](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.16.2-r58/TamaNest_AMOLED216.bin) · [LCD 1.54″](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.16.2-r58/TamaNest_LCD154.bin) · [Source ZIP](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.16.2-r58/TamaNest_R58_Source.zip)

**[R41 · Pocket Designer, Digivice and Colour VPets](https://github.com/Rurounik/TamaNest/releases/tag/wavie-1.16.2-r41)** · [AMOLED 2.16″](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.16.2-r41/TamaNest_AMOLED216.bin) · [LCD 1.54″](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.16.2-r41/TamaNest_LCD154.bin) · [Source ZIP](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.16.2-r41/TamaNest_R41_Source.zip)

**[R15 · Digimon Bank and Digidex](https://github.com/Rurounik/TamaNest/releases/tag/wavie-1.16.2-r15)** · [AMOLED 2.16″](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.16.2-r15/TamaNest_AMOLED216.bin) · [LCD 1.54″](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.16.2-r15/TamaNest_LCD154.bin) · [Source ZIP](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.16.2-r15/TamaNest_R15_Source.zip)

[R26 PIX13 · AMOLED 2.16″](https://github.com/Rurounik/TamaNest/releases/tag/amoled-r26-pix13) · [R45 · LCD 1.54″](https://github.com/Rurounik/TamaNest/tree/e46c6630b7f2314143b66f4b0c330489227dc3c9)

<details>
<summary>Downloads, guides and features for R26 PIX13 and R45</summary>

### [R26 PIX13](https://github.com/Rurounik/TamaNest/releases/tag/amoled-r26-pix13)

**AMOLED 2.16″** &nbsp; · &nbsp; 22 December 2026 &nbsp; · &nbsp; [**Full source ZIP ↓**](https://github.com/Rurounik/TamaNest/releases/download/amoled-r26-pix13/Rurounik_R45_AMOLED216_R26_PIX13_Fontes.zip) &nbsp; · &nbsp; [**Incremental ZIP ↓**](https://github.com/Rurounik/TamaNest/releases/download/amoled-r26-pix13/Rurounik_R45_AMOLED216_R26_PIX13_Incremental.zip)

**AMOLED highlights**

- **M!X** checks the clock, pet and call timers before sleeping. On battery, leave game speed at **1×** and let the game turn its screen off.
- **Digimon Color and Pendulum Color** wake just before the next minute. Turn on **GAME → CLOCK SYNC** to keep the game aligned with the board after sleep and Quick Menu pauses.
- **Pendulum Color** filters repeated motion and plays a shake sound when the game registers a hit.
- **Pix Wave 2 and Party** support timed sleep, button and touch wake, full-screen gestures and the virtual camera.

[Guia do PIX13 em português](https://github.com/Rurounik/TamaNest/blob/amoled-r26-pix13/docs/LEIA_ME_DigiNOW2.md)

**Updating from PIX5 through PIX12?** Extract the incremental ZIP over your AMOLED project folder. Keep the SDK, build cache and microSD. Close the serial monitor, connect one board and run `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. For earlier versions, start with the full source ZIP.

[M!X sleep](https://github.com/Rurounik/TamaNest/tree/amoled-r26-pix13#mx-light-sleep) · [Pix controls](https://github.com/Rurounik/TamaNest/tree/amoled-r26-pix13#pix-controls) · [Audio and USB diagnostics](https://github.com/Rurounik/TamaNest/tree/amoled-r26-pix13#pix-audio-and-usb-diagnostics) · [Digimon controls](https://github.com/Rurounik/TamaNest/tree/amoled-r26-pix13#digimon-controls) · [Tamagotchi Friends](https://github.com/Rurounik/TamaNest/tree/amoled-r26-pix13#tamagotchi-friends)

### R26 PIX13 and R45 downloads

| Waveshare display | Edition | Get the source | Set up |
| --- | --- | --- | --- |
| **AMOLED 2.16″** · 480 × 480 | [R26 PIX13](https://github.com/Rurounik/TamaNest/tree/amoled-r26-pix13) | [Download ZIP](https://github.com/Rurounik/TamaNest/releases/download/amoled-r26-pix13/Rurounik_R45_AMOLED216_R26_PIX13_Fontes.zip) | [Windows guide](https://github.com/Rurounik/TamaNest/tree/amoled-r26-pix13#build-on-windows) |
| **LCD 1.54″** · 240 × 240 | [R45](https://github.com/Rurounik/TamaNest/tree/e46c6630b7f2314143b66f4b0c330489227dc3c9) | [Download ZIP](https://github.com/Rurounik/TamaNest/archive/e46c6630b7f2314143b66f4b0c330489227dc3c9.zip) | [Build guide](https://github.com/Rurounik/TamaNest/tree/e46c6630b7f2314143b66f4b0c330489227dc3c9#build-from-source) |

> [!IMPORTANT]
> Use the ZIP for your display. Both editions above ship as source code and require a build. Bring your own game dumps and any required internal ROMs.

### R26 PIX13 and R45 features

| Feature | AMOLED · R26 | LCD · R45 |
| --- | --- | --- |
| R45 Classics | Vintage, Connection and classic Digimon | Vintage, Connection and classic Digimon |
| Colour Tamagotchi | Plus Color through 4U+, M!X and ON/Meets | Plus Color through 4U+ and ON/Meets |
| Tamagotchi Pix | Wave 2 and Pix Party (Sonix) | — |
| Digimon Color and Pendulum Color | 17 editions | — |
| Wireless highlights | ESP-NOW for game links, BLE for compatible apps | 4U / 4U+ BLE and Touch Spot |

See [the connection guide](https://github.com/Rurounik/TamaNest/tree/amoled-r26-pix13#connect-two-handhelds) for local battles and exchanges. The [PIX13 test report](https://github.com/Rurounik/TamaNest/blob/amoled-r26-pix13/docs/TESTES_DigiNOW2.txt) covers simulated sleep, clock accuracy and game connections. Battery life on the physical board still needs measurement.

</details>

### Earlier sources and credits

**Rurounik** is an independent modification of [TamaNest by WavieGotchi](https://github.com/WavieGotchi/TamaNest). The emulator builds on [TamaEmu by maragotchi](https://github.com/maragotchi/tamaemu) and [Paramix Studio by mameise](https://github.com/mameise/Paramix-Studio). R58, R41, R15 and the R26 AMOLED edition use [Fakonov's GPCE4 port and code from MAME](https://github.com/Rurounik/TamaNest/blob/amoled-r26-pix13/components/dmc/ORIGIN.md). The Pix core adapts the Sonix machine from [TamaCube by maragotchi](https://github.com/maragotchi/tamacube/tree/051a652308737c4a21d20c64f2577df758bd77bb/firmware/pix/pc_core) under GPL-3.0.

[R58 source](https://github.com/Rurounik/TamaNest/tree/wavie-1.16.2-r58) · [R58 notices](https://github.com/Rurounik/TamaNest/blob/wavie-1.16.2-r58/NOTICE.md) · [R41 source](https://github.com/Rurounik/TamaNest/tree/wavie-1.16.2-r41) · [R41 notices](https://github.com/Rurounik/TamaNest/blob/wavie-1.16.2-r41/NOTICE.md) · [R15 source](https://github.com/Rurounik/TamaNest/tree/wavie-1.16.2-r15) · [R15 notices](https://github.com/Rurounik/TamaNest/blob/wavie-1.16.2-r15/NOTICE.md) · [R26 AMOLED source](https://github.com/Rurounik/TamaNest/tree/amoled-r26-pix13) · [R45 LCD source](https://github.com/Rurounik/TamaNest/tree/e46c6630b7f2314143b66f4b0c330489227dc3c9) · [R69 source](https://github.com/Rurounik/TamaNest/tree/wavie-1.18.0-r69) · [GPL-3.0](../LICENSE) · [Notices](../NOTICE.md)

---

# Original project

The following notes are for the original [TamaNest by WavieGotchi](https://github.com/WavieGotchi/TamaNest). [Back to Rurounik](../README.md)

# TamaNest 1.18.0

## New

- **RECORD GIF:** record a short clip of the game (3, 5 or 10 seconds) as an animated GIF in `screenshots/`. On the
  LCD 2.16 the screenshot bar has a GIF button next to the camera; otherwise use quick menu > RECORD GIF. Clips play
  in the main menu's SCREENSHOTS, and SEND TO PHONE sends them as a GIF.
- **Status bars for the classic toys:** hunger and happy hearts beside the game for the P1, P2, Angel, Morino, Umino,
  Genjintchi, Mothra, Digimon V1-V4, Yasashii, Tamaotch, Santaclautchi, Connection V3, Uratama, Tama-Go, Friends
  and Devilgotchi. The places of the P1 values come from SuperCodingBear's TamaKit notes.
- **Care mistakes:** SHELL > STATUS BARS > MISTAKES shows the care mistakes under the status bars, and quick menu >
  GAME INFO shows them too. Colour games count them for the current growth stage; the P1, P2 and Angel count them
  for the whole life; Meets/On/Some show the game's own count.
- **SIZE SMALL (LCD 2.16):** a smaller picture with the status bars next to it, and (SHELL > STATUS BARS > NAME & AGE)
  the pet's name and age underneath.
- **Shell settings for each game:** the clock, battery, text colour, status bars, food icons and mistakes in quick
  menu > SHELL are now kept for each game. Games keep your old setting until you change it there.
- **GAME SPEED > REMEMBER:** turn it off and every game starts at x1 again.

## Faster

- **Meets/On/Some:** busy scenes (menus, switching rooms) need less work, so they fall behind less often. More work
  on this is coming.

## Fixes

- **4U/4U+ app link on the LCD 1.54:** it worked once, then the app could not find TamaNest until the next restart.
- **LCD 1.54:** no more restart after SEND TO PHONE and other Wi-Fi screens.
- **LCD 2.16:** a menu or the loading screen sometimes did not appear after certain games (Pokémon mini, Tama-Go,
  Friends, Digimon, Meets/On).
- **SEND TO PHONE** sometimes restarted TamaNest.
- **Wake after a long sleep:** the shell now lights at once when you press a key.
- **Meets/On/Some:** a little less battery use while the game's screen is off.
- **Classic pet pictures:** the Angel's halo is now part of its picture in the game list and on the loading screen.

# TamaNest 1.17.1

**Thank you, Rurounik,** for the Pendulum Color and wake-up work in this update.

## New

- **SORT > RECENT:** SETTINGS > MENUS > SORT can now order the game lists by when each game was last played,
  newest first. With RECENT or MOST PLAYED, a game you just left moves to its new place at once, and the cursor
  stays on it.
- **Pendulum Color Ver. 8 and 9** are now supported (from Rurounik).
- **M!X Dream, later firmware:** a later version of the Dream firmware is now recognised and listed as
  M!X DREAM PURPLE (before, it said "not supported" and showed a black screen).

## Fixes

- **M!X Sanrio: the Gudetama game ran very slowly** with odd sound. It now runs at full speed, and other M!X games
  with busy loops run more smoothly too.
- **M!X: the status bars came and went** during the game corner's games. They now stay hidden while the pet is out.
- **M!X EZGROW** no longer says the pet is asleep when it is awake.
- **Custom theme:** choosing a colour that would make the menus hard to read now changes the other colours to match
  instead of refusing (for example a black background with black text). RESET COLOURS goes back to the standard
  colours, and the highlight box in the colour grid is always visible.
- **Digimon Color / Pendulum Color:** after the screen goes dark, waking it now waits for the game's own picture, and
  less of the screen is redrawn when little changes (from Rurounik).

# TamaNest 1.17.0

## New

- **BUTTONS for each game:** quick menu > GAME > BUTTONS changes where the buttons are for that game only, and
  TamaNest remembers it. For example the Digimon can have their buttons on the side and the Tamagotchis at the bottom.
  SETTINGS > BUTTONS is still used in the menus and for games without their own.
- **GAME SPEED is remembered for each game** and comes back the next time you start it.
- **Custom shells for every game, classics too.** `skins/CUSTOM SHELLS/` now has a folder for each game list
  (COLOUR TMGC, COLOUR DIGIMON, CLASSIC TMGC, CLASSIC DIGIMON, CLASSIC OTHER), and quick menu > SHELL > CUSTOM
  SHELLS lists them with the game's own list first. NONE takes the picture away. Your existing shells are moved
  over by themselves the first time TamaNest starts: the old `skins/TMGC COLOUR SHELLS/` folder, and shell pictures
  inside skin folders (`skins/DIGIMON V1/shell.png` becomes `CUSTOM SHELLS/CLASSIC DIGIMON/DIGIMON V1.png`). Games
  that used them keep them, so nothing changes on screen.
- **Classic skins in parts:** for a classic toy with a skin, quick menu > SHELL has SKIN SHELL, SKIN SCREEN and SKIN
  ICONS, so each game can use only the parts you want (for example the skin's screen with a custom shell).
- **Your own menu colours:** SETTINGS > MENUS > THEME > CUSTOM lets you pick the four menu colours (CUSTOM COLOURS).
  SAVE TO SD CARD adds them to `themes.txt` on the SD card so you can share them, and themes in that file show up in
  the THEME list. See Menu themes in the README for the format.
- **DARK MODE BLACK:** a pure black menu background (looks great on the AMOLED).
- **WI-FI TRANSFER:** rename, move and copy files. Tick them, press MOVE or COPY, open the folder they should go to,
  then PASTE HERE.
- **DLC:** on an item's big picture, A shows the next one.

# TamaNest 1.16.2

**Thank you, Rurounik,** for the battery and speed work in this update.

## Fixes

- **P's: DLC games and VDPs froze** when started (for example PETALGET or the Royal Change VDP). This was a mistake
  in how TamaNest kept track of the game's flash; they now run.
- **Meets/On: DLC folders several levels deep restarted TamaNest** when opened. Folders can now go up to 12 deep.
- **Screenshots:** on the LCD 1.54 a screenshot could slow the game down, stop the buttons from working and leave a
  file that could not be opened. Screenshots now save in well under a second, and an interrupted one no longer
  leaves a broken file.
- **WI-FI TRANSFER:** if the SD card cannot be read, the page now says so instead of showing an empty folder.

## Improvements

- **Better battery life for the M!X, Digimon Color and Pendulum Color** while the pet sleeps with the screen off
  (Rurounik's timed sleep). The Digimon Color's clock is checked so it keeps time, and the Pendulum Color's shake
  is steadier.
- **Faster drawing** in several colour Tamagotchis (Rurounik's work).
- **GAME SPEED:** in the colour Tamagotchis the screen now stays on for its normal time at x2 to x8, instead of
  switching off after a few seconds.
- **Classic toys:** menus and the pet appear whole again instead of being drawn across the screen.
- **CHECK ONLINE:** if the install question is left waiting, Wi-Fi switches off after 45 seconds to save the battery.
  Press B to reconnect and install.

# TamaNest 1.16.1

## Fixes

- **Digimon Color and Pendulum Color:** dumps of played cartridges no longer say CHECK 8 MB FILE. A cartridge keeps
  its saved pet in the ROM, so its file never matched a clean dump; it now loads with that pet.
- **English-patched Digimon Color ROMs** (Ver.1 to Ver.6) load and are listed with EN. The fan-made Ver.6 is listed
  as DMC VER.6.

# TamaNest 1.16.0

**Thank you, Rurounik!** This update brings a lot of Rurounik's work into TamaNest: the Tamagotchi M!X, the Digimon
Color and Pendulum Color, and links between two TamaNests.

## New

- **Tamagotchi M!X** (20th Anniversary, Dream, Gift, Melody, Sanrio and Spacy ver.) in COLOUR TMGC: full speed,
  custom status bars that hide when the pet goes out, EZTOOLS (EZGOTCHI, EZCARE, EZGROW), the date follows the
  device's clock, and the pet's picture and age in the game list.
- **Digimon Color and Pendulum Color** in the new COLOUR DIGIMON menu: status bars with the hearts from your own
  ROM, the shell, LCD effects, screenshots, the quick menu and saves like the other games. Pendulum Color: shake
  the device for the pendulum. Put each game ROM in `roms/` and the toy's internal ROM (BIOS) in `bios/`
  (`internal_rom_221017A.bin` for the Digimon Color, `internal_rom_231024A.bin` for the Pendulum Color).
- **Connect two TamaNests:** the game's own connection menu works between two devices running TamaNest, over their
  radios, for the M!X and the Meets/On (no Wi-Fi network needed). The Digimon Color connection is in too, but still
  untested.
- **CLASSIC OTHER:** the Pokémon mini games and Pocket Pikachu have their own menu. The main menu only shows the game
  lists you have games for.
- **Pocket Pikachu:** touch near an edge of the screen for its D-pad and the middle for SELECT, with its clock, gift
  and coin icons. The toy itself reads its buttons only about twice a second, so TamaNest holds a quick tap until the
  toy has read it (no more lost taps).
- **SETTINGS > MENUS > SORT:** order the game lists by release year, A-Z or MOST PLAYED.
- **SETTINGS > ROMS:** ROM FOLDERS and FAST LOAD together. ROM FOLDERS also sorts the new toys into
  `roms/COLOUR TMGC/MIX/`, `roms/COLOUR DIGIMON/DMC/` and `PENC/`, and `roms/CLASSIC OTHER/`.
- **Translated classics** (P1, Angel, Digimon and others) are recognised by their contents, whatever the file is
  called, and listed with EN or MOD.
- **Lists:** hold C and press A to move up.

## Improvements

- **Game lists open quickly,** also the first time after switching on: TamaNest keeps them on the SD card
  (`saves/list_cache.bin`) and only reads a game again when its save has changed.
- **TONE:** every game now starts on ENHANCED (a tone you already chose for a game is kept).
- **EZGROW** updates the pet's age in years straight away on every colour toy, now including the M!X.
- **Shell pictures** also load in big games that leave little memory free.
- **Closing the quick menu** wakes a game that switched its screen off while the menu was open.
- **Uratama:** the Japanese dump is the original; the English patch is listed as URATAMA EN.

## Known issues

- The **Digimon Color / Pendulum Color connection** between two TamaNests has not been tested yet.
- **Pocket Pikachu** reacts slowly to its buttons, like the toy itself.
- **GAME SPEED** also speeds up the time before a colour Tamagotchi switches its screen off.

# TamaNest 1.15.0

## New

- **SCREENSHOTS in the main menu:** your screenshots, grouped by game with a small picture. Open one to see it
  large, then MORE > SEND TO PHONE: TamaNest joins your Wi-Fi and shows a QR code, and scanning it with a phone on the
  same Wi-Fi opens the picture (as a PNG) ready to save or share. MORE > DELETE removes it.
- **Screenshot button (LCD 2.16):** quick menu > SCREENSHOT puts a camera button on the screen; tap it to take a
  screenshot, tap the X to close it. Games that use touch themselves, and the LCD 1.54, keep the 3-second countdown.
- **CLASSIC DIGIMON:** the Digimon toys (V1-V4 with their English patches, D-Tector, D-Power) have their own menu;
  CLASSIC TMGC keeps the Tamagotchis and the other classics.
- **Pocket Pikachu (beta)** in CLASSIC TMGC: A, B and C are its A, B and START keys, and walking with the device
  counts steps. Thanks to Rurounik for its core.
- **ROM folders follow the main menu:** with ROM FOLDERS on AUTO, ROMs are sorted into `roms/COLOUR TMGC/<toy>/`,
  `roms/CLASSIC TMGC/` and `roms/CLASSIC DIGIMON/`. ROMs already sorted into the old folders (`roms/PS/`,
  `roms/CLASSIC/` ...) move by themselves, and the empty old folders are removed. Saves are not affected.
- **Character names:** the game list shows the pet's character name for the English Meets, On and Some (when the pet
  has no name of its own) and for the English 4U+, for example MAMETCHI.
- **SAVE & POWER OFF** in the quick menu: saves the game and switches TamaNest off.
- **Wi-Fi transfer:** drop whole folders onto the page, or use UPLOAD FOLDER; the folders are made on the SD card.
- **Unknown files** in `roms/` say UNKNOWN FILE in the list; you can still start them with START ANYWAY.

## Improvements

- **Battery life in the menus:** the speaker kept the device awake while the menus were asleep. They now sleep
  properly.
- **Pet pictures keep their clothes** and accessories in the game list and on the loading screen.
- **ROM files a little short of 8 MB** (some dumps miss the empty end) are recognised as the game they are.
- **No restart after a Wi-Fi transfer** when memory was tight but still enough.
- **Main menu:** SETTINGS, SCREENSHOTS and FILE TRANSFER now sit below the line, under the game lists.

# TamaNest 1.14.1

## Fixes

- **Games wrongly marked NOT SUPPORTED:** 1.14.0 marked some working ROMs, such as some English iD L files, as not
  supported, so they would not start. That check is switched off again, and those games start as before.

# TamaNest 1.14.0

## New

- **New game list:** every game shows its pet bigger, with three lines: the game's name, the pet's name (or when you
  last played), and the pet's age and generation with the date you last played. The classic list has the same look.
- **Food icons from your own game:** the status bars now show the food pictures and empty slots from the game you are
  playing, read from your own ROM (all the colour Tamagotchis TamaNest plays). Quick menu > SHELL > FOOD ICONS
  switches back to TamaNest's own drawings.
- **Tidier menus:** the quick menu now has PICTURE (size, LCD colours and effect, saturation, palette), SHELL (shell
  colours and pictures, text colour, status bars, clock, battery) and GAME (game speed, clock sync, tone, fast menus or
  screen off), with actions such as EZTOOLS, DLC and screenshots below them. SETTINGS has PICTURE, MENUS (theme, dark
  mode, menu bar, loading), BUTTONS, DATE/TIME and GAME LIST (ROM order, ROM folders, fast load). Settings that are
  kept for each game separately say THIS GAME at the top. AUDIO is now called TONE, and the menus have new icons.
- **LCD effect on the shell** is now a choice (PICTURE > ON THE SHELL), off by default: the pattern stays on the game
  picture only.
- **Long DLC names** slide sideways on the highlighted row and on the item page, so you can read all of them.
- **Games TamaNest cannot play** (other Tamagotchi models, or a damaged file) now say so in the list instead of
  failing to start.

## Improvements

- **English-patched Meets (Fantasy, Pastel, Sanrio, Sweets):** fixed the room turning green and the grey copies of a
  pet's ears or face. This came from the English patch itself, and TamaNest now corrects it when the game starts; your
  ROM file is not changed. If a save already shows a green room, change room once (for example go outside and back).
- **EZGROW ages:** after EZGROW the pet's age in years is right straight away, instead of jumping the next day.
- **Big patches and VDPs:** the P's with all the English patches, VDPs and lots of DLC no longer runs out of room for
  its save data. Games that take patches keep extra memory free for them, and if memory does run short, DLC now says
  NOT ENOUGH MEMORY with a tip instead of showing no files.
- **Custom shells** load again in games with very big saves.
- **Closing the quick menu** wakes the game if it switched its screen off while the menu was open.
- **Loading screen pets** have steady sizes and a steadier walking pace.
- **Meets and On** are named correctly in the list whatever the ROM file is called.
- **Classic SCREEN OFF** now waits 50 seconds by default, with more choices (30 seconds to 5 minutes).

# TamaNest 1.13.0

## New

- **Connect two TamaNests:** the games' own connection menus now work between two TamaNests, over the air, just like
  pointing two toys at each other. Play, visits, presents and the rest, for Plus Color, Hexagontchi, iD, iD Lovely
  Melody, iD L and P's. Start the connection on both, as on the real toys. Both TamaNests need version 1.13.0 or
  newer. (4U, 4U+, Meets and On all connect differently; they come later.) P's connections take a while to link for
  now; they will load faster in a future update.
- **BORDER TEXT** (quick menu > BORDER): the border clock and battery are now easy to read on dark shells. AUTO
  switches to light text on a dark shell colour or picture; DARK and LIGHT choose one yourself.
- **12 or 24 hour clock** (SETTINGS > DATE/TIME > CLOCK).

## Improvements

- **Saves with big patches and lots of DLC:** a game with a lot of changed save data (for example the Japanese P's
  with the English patches and many downloads) now goes into the fast-load store by itself, so it no longer runs short
  of memory. If a game ever does run out of room for its save data, TamaNest now stops it straight away, so only the
  last few minutes are lost instead of the whole session.
- **GAME SPEED:** above x1, TamaNest keeps saving every 5 minutes, also while the game's screen is off.
- **Waking from menu sleep:** fixed a rare freeze on the 2.16 when waking up from the menus.
- **Pets in the game list** are drawn with the same pixel grid as the menus.

# TamaNest 1.12.0

## Thank you, Rurounik

The 4U / 4U+ BUMP, Touch Spot cards and app link, and the classic EZTOOLS are **Rurounik**'s work. I brought them
into TamaNest and tested them. Thank you, Rurounik!

## New

- **BUMP for the 4U and 4U+** (quick menu > GAME > BUMP): the toy's own NFC BUMP without a second toy. Choose it on
  the home screen while your pet is awake; if a little animation is playing, TamaNest waits and tries again.
- **Touch Spot cards and app link for the 4U and 4U+:** with Rurounik's companion app on an Android phone or tablet,
  TamaNest receives Touch Spot cards and links with the app over Bluetooth.
- **Classic EZTOOLS** (quick menu > EZTOOLS): EZCARE and EZGROW for P1, P1 (Japan), P2, Angel, Morino, Umino,
  Genjintchi, Mothra, Tamaotch (EZGROW moves it on by an hour), Yasashii, Digimon V1 (English), V2, V3 and V4,
  Connection V3, Uratama, Tama-Go and Friends, plus EZGOTCHI (points) for Connection V3, Uratama, Tama-Go and Friends.
  The Santaclautchi has EZCARE.

## Improvements

- **Saves while the pet sleeps:** while the game's screen is off, TamaNest now saves every hour (every 5 minutes
  while you play). Before, a sleeping pet was sometimes saved only when you left the game.
- **P's catch game:** its occasional slow moments should be much less noticeable now, as the game no longer races
  ahead afterwards to catch up.
- **EZGROW** now also works on the Japanese P's and on more 4U+ dumps.

# TamaNest 1.11.0

## Thank you, Rurounik

EZGROW for Plus Color, iD, iD L, P's, 4U and 4U+, VIRTUAL DEKA and the Devilgotchi's EZTOOLS are **Rurounik**'s
work. I brought them into TamaNest and tested them. Thank you, Rurounik!

## New

- **EZGROW** (quick menu > EZTOOLS): your pet grows to its next stage now. TamaNest only brings the moment forward;
  the game evolves the pet itself, with its own animation. Works for Plus Color, Hexagontchi, iD, iD Lovely
  Melody, iD L (incl. 15th Anniversary and Princess Spacy), P's English, 4U, 4U+ English and Meets/On/Some. On
  Meets/On/Some, TamaNest asks the game itself whether the pet is asleep,
  and if it is, EZGROW waits for another time.
- **VIRTUAL DEKA** (quick menu > EZTOOLS): donate 1000 Gotchi Points to the Big Heart Tamagotchi for the
  Magokorotchi item. For Plus Color, Hexagontchi, iD, iD Lovely Melody and iD L (incl. 15th Anniversary and Princess
  Spacy).
- **Devilgotchi EZTOOLS:** EZCARE and EZGROW for the Devilgotchi.
- **Battery percentage while playing:** quick menu > BORDER > BATTERY: OFF, ICON or ICON+%.
- **5% steps** for SOUND and BRIGHTNESS (SOUND now goes down to 5%).
- **DARK MODE** (SETTINGS > SCREEN): dark menus, in every menu colour.
- **DLC pictures:** ADD FROM SD shows a picture of each item, and B on an item opens a page with a big picture,
  its name and what it is. The lists of installed items show pictures and names too.

## Improvements

- **Wi-Fi and MyMeets after a Meets/On game:** TamaNest now keeps more memory free, so CHECK ONLINE no longer
  restarts TamaNest after a Meets/On game, and MyMeets gifts save at full speed.
- **Meets/On "CANNOT LOAD SAVE":** when the ROM store was full, a Meets/On game could run short of memory and refuse
  its save (the save itself was never harmed). It now goes into the ROM store instead (the first start after that
  takes a little longer).
- **Walking pet:** the P's loading-screen pet no longer mixes in pictures of its earlier stages.

# TamaNest 1.10.0

## New

- **Classic pets in the menu:** CLASSIC TMGC now shows each classic's pet next to its name, like COLOUR TMGC, with
  the pet's age for most Tamagotchis and the Digimon (AGE 3). The pet is found on the toy's own dots while you play,
  so a game shows its pet after its next save. The loading screen shows it too, and SETTINGS > SCREEN > LOADING > PET
  works for the classics as well.
- **Classic families:** editions of the same classic (for example P1, P1 JAPAN and P1 EN) are grouped into one row,
  like the colour games.
- **CLOCK SYNC:** quick menu > GAME > CLOCK SYNC, for each game. ON (as before): the game's clock follows the
  device's clock. OFF: the game keeps its own time, so a time you set in the game stays.
- **English-patched Meets:** the Meets English patch now runs at full speed with fast saves, and a pet's name no longer
  shows up before its speech bubble or on top of menus.
- **FAST MENUS is faster:** the On's menus now open and scroll about as quickly as you can press, and closing a menu
  with C goes straight back to the room (the toy normally waits half a second there). Only the menus are sped up:
  the pet, walks, outings and games keep their normal speed.
- **10-icon skins:** a skin's `icons.png` can now replace the 10 icons of Connection V3 and Uratama (two rows of five,
  or one row of ten).

## Improvements

- **The COLOUR TMGC list opens quickly after a restart:** TamaNest remembers which ROMs it has already checked.
- **Meets/On animations during big saves:** to get through a big save quickly (for example hatching after a marriage
  or a MyMeets gift), TamaNest used to run the whole game faster, so an animation playing at the same time could look
  sped up. Now only the writing of the save is quicker; the pet and its animations keep their normal speed.
- **MyMeets gifts save faster when memory is short:** when Bluetooth has to borrow memory from TamaNest's fast Meets/On
  engine, a gift's save used to slow right down. In that case it is now about 3 times faster. More work on this is on
  the way, so that Bluetooth does not need to borrow at all.
- **Classic toys use a little less battery** while their screen is off. Further battery improvements are being worked
  on.

## Known issue

- **CHECK ONLINE after playing a Meets/On game** can restart TamaNest once (nothing is lost). Check again after the
  restart. A fix is being worked on.

# TamaNest 1.9.2

## Thank you, Rurounik

Much of this release is **Rurounik**'s work again: Uratama, Santaclautchi and Devilgotchi, the faster colour-game
pictures, the idea for the PIEZO sound, and the report that led to the fix for the 30-second hiccups. I brought it
into TamaNest and tested it on both boards. Thank you, Rurounik!

## New

- **Three more classic toys:** **Tamagotchi Santaclautchi**, **Tamagotchi Devilgotchi** and
  **Ura Jinsei Enjoi! Tamagotchi Plus (Uratama)**. Their clocks follow the device's clock
  like the other classics, and each has its own icons. Santaclautchi's date and time screens need a long press of C
  (about a second). The Devilgotchi runs from Rurounik's Devilgotchi file (`.tnx`), not a plain dump.
- **The CLASSIC TMGC list opens much faster:** TamaNest remembers the ROMs it has already checked.
- **No more hiccups every 30 seconds:** checking for the pet's picture now waits until the game is idle.
- **Smoother colour games:** pictures are passed on as soon as the game has finished drawing them (at most 40 a
  second), and loading screens draw faster.
- **PIEZO sound for colour games:** quick menu > GAME > AUDIO > PIEZO gives a colour game the brighter sound of a
  real toy's buzzer, like the Meets/On.
- **LCD COLOURS** is now its own setting (SETTINGS > SCREEN, or quick menu > DISPLAY), and LCD EFFECT only chooses
  the pattern (GRID, MATRIX or STRIPE). On the LCD 1.54 LCD COLOURS is off by default.
- **Shell pictures:** a picture saved as WebP with a `.png` name now gets a clear message ("SAVE IT AGAIN AS PNG"),
  and PNG pictures need less memory to load. If one still cannot load because the game leaves too little memory, the
  screen says so.

# TamaNest 1.9.1

- **Walking pet on the loading screen:** SETTINGS > SCREEN > LOADING has a third choice, PET: the game's pet walks
  along the loading bar. TamaNest collects a few pictures of the pet's own animation while you play at home and keeps
  them when the game saves. A game without a pet picture yet shows the egg. The pet learns which way to face by
  watching where it walks, so give a game a minute or two at home after updating.
- **Pets in the menus face the front or to the right**, never to the left.
- **Loading bar:** when a game loads quickly, the egg or pet now rolls smoothly to the end instead of jumping.
- **Pet names in the game list:** the English P's now shows the pet's character name, like PETITHANATCHI - AGE 0 -
  GEN 1 (read from your own ROM; babies and young forms keep just the age and generation).
- **Long lines in the game list** slide sideways on the highlighted game, so nothing is cut off. Other rows end in
  "..".
- **Games without a pet picture** show an egg in the game list.
- Pet pictures no longer pick up bits of the room around their edges, and pictures shown at their own size get the
  same LCD look as the rest.

# TamaNest 1.9.0

- **Your pets in the game list:** COLOUR TMGC shows each game's current pet next to its name, bigger rows with the
  pet's age and generation underneath (for example AGE 4 - GEN 1; the English On also shows the pet's name, like
  POMPOTCHI - AGE 1 - GEN 2). The picture is taken from the game screen while you play at home and kept when the game
  saves, so a game shows its pet after its next save. Games without a pet yet show when they were last played. The
  loading screen shows the pet under the bar.
- **Custom shells:** put any number of shell pictures (480x480 PNG or BMP) in `skins/TMGC COLOUR SHELLS/`, then in a
  colour game open quick menu > BORDER > CUSTOM SHELLS and step through them with A and B. Each game keeps its own.
  The colour list is now called SHELL COLOURS.
- **Skins for every ROM of a toy:** a skin folder named like the `roms/` folder (for example `skins/PS/`) is used by
  all ROMs of that toy.
- **Fixed (LCD 1.54):** the screen could freeze when waking TamaNest from menu sleep.

# TamaNest 1.8.3

- **Meets/On/Some locations:** two downloaded locations at a time (it was one), like the toys themselves. Also fixed:
  on the Meets and Some, adding a location changed the wrong setting in the pet's data, so the location did not show.
- **DLC folders:** subfolders always show now, also in folders with hundreds of files (before, a folder stopped
  being read after 200 entries). Big folders open faster after the first visit.
- **Homebrew classic ROMs:** any 12 KB `.bin` made for the P1 / P2 hardware is listed under CLASSIC TMGC by its file
  name and runs like a P1. Its clock is its own (it does not follow the device's clock).

# TamaNest 1.8.2

- **Classic toys:** smoother scrolling, for example the Digimon and P1 clock screens. Based on Rurounik's display
  timing, thanks Rurounik!
- **Classic toys with a skin** draw faster.

# TamaNest 1.8.1

- **Pokémon Breeder mini:** the left and middle keys are swapped. The left key is now A and the middle key is B.
  Before, carrying the egg meant holding the middle key, and on the AMOLED 2.16 holding that key switches the device
  off.
- Fixed a crash that could happen when waking TamaNest from menu sleep after playing a game.

# TamaNest 1.8.0

## Thank you, Rurounik

This release brings **Rurounik**'s Vintage Classics work into TamaNest's classic toys: two new toys, English patches
and a Digimon battle update. TamaNest has one classic engine for all of it, so your saves and settings work the same
for every toy. Thank you, Rurounik!

## New (beta)

These are new and have only had a little testing so far. Please report anything odd on GitHub or Discord.

- **Digimon D-Power (EU 1.01):** walk with the device to count steps, touch the top, bottom, left or right of the
  screen for its arrow buttons, and swipe down from the top of the screen when it asks for a card.
- **Pokémon Breeder mini (English)**, through the PokeMini emulator by JustBurn: left key = B, middle key = A, right
  key = C, and touch near an edge of the screen for the D-pad. Put the Pokémon mini BIOS (`.min`, 4 KB) in `roms/`
  as well; without it PokeMini's free BIOS is used.
- **English patches of the classic toys:** English Tamagotchi and Digimon ROMs are listed next to the originals. A file
  named like `TamagotchiP1_EN.bin` shows as EN, other patched copies as MOD. The 32 KB English Digimon patches work
  too.
- **Digimon battles:** with the English Digimon patches, an opponent from another version is drawn as it looks in its
  own version.

## Changes

- **Classic toys' fourth input** (Angel, Morino, Umino, Genjintchi and Tamaotch's shake) is now A, B and C together.
  A+B and A+C now reach the game as two buttons, as on the real toys.
- **Classic toys' quick menu** opens only when C is held on its own, so button chords never open it.
- **CLASSIC TMGC** can list up to 64 games (it stopped at 24).
- **LCD 1.54:** the low brightness settings (10% to 60%) are dimmer, for playing in the dark. Holding B to power off
  only counts when B is held on its own.

## Known issues

- **Pokémon Breeder mini:** its clock keeps its own time from the save; it is only set from TamaNest's clock when the
  game starts fresh.
- **Meets/On/Some after MyMeets (LCD 1.54):** receiving an item can still be slow, and TamaNest restarts when you leave
  the game afterwards. Your game is saved before the restart.

<br>

# TamaNest 1.7.0

## Thank you, Rurounik

A lot of this release is **Rurounik**'s work again: the Friends link, the new LCD EFFECT patterns, the safer Meets/On
start, the Wi-Fi retries and the faster screen on the LCD 1.54. I brought it into TamaNest and tested it on both
boards. Thank you, Rurounik!

## New

- **Friends link (Tamagotchi Friends):** EXCHANGE, BFF, VISIT and SPECIAL now work without a second toy. In the game's
  connection menu TamaNest shows a list instead of the radio: meet a new friend, or one you have met before (with
  their friendship level). Quick menu > GAME > BUMP LIMIT can lift the game's daily limit.
- **LCD EFFECT** replaces LCD SHADER (SETTINGS > SCREEN, or the quick menu's DISPLAY): OFF, GRID, MATRIX or STRIPE,
  each explained on screen. MATRIX (dark gaps between the pixels, like the real screens) is the new default on the
  AMOLED 2.16; if you had changed LCD SHADER before, your choice is kept. INTENSITY (1X, 2X, 3X) sets how strong the
  pattern is, and the effect now covers the shell, the status bars, the battery and the clock too.
- **Quick menu tidied up:** BRIGHTNESS, SOUND, then DISPLAY (size, LCD effect, saturation, palette, buttons),
  BORDER (shell, status bars, border clock, battery) and GAME (audio, game speed, fast menus or screen off). Each
  one only lists what the game you are playing uses. MENU BAR, LOADING and THEME are only in SETTINGS > SCREEN now.

## Improvements

- **ENHANCED sound is the new default** for every game (quick menu > GAME > AUDIO). If you had picked FILTERED
  for a game, it stays; ORIGINAL is still there if you prefer the plain buzzer.
- **Plus Color minigames** now run at the real toy's speed (they ran about twice as fast). This also applies to
  Hexagontchi.
- **Smoother screen on the AMOLED 2.16:** game pictures reach the screen about twice as fast.
- **Meets/On/Some:** a safer start (a save that cannot be loaded is left untouched and you are told), and steadier
  pictures.
- **Wi-Fi:** finding networks and connecting try again by themselves when memory is short.
- **LCD 1.54:** faster screen updates.

## Known issues

- **Meets/On/Some after MyMeets (LCD 1.54):** receiving an item can be slow again (around a minute and a half of PLEASE WAIT),
  and TamaNest restarts when you leave the game afterwards. Your game is saved before the restart. A fix is on the
  way.

## Removed

- **DISPLAY (AUTHENTIC / BALANCED / SMOOTH)** and **TIMING**: every game now uses the smooth setting, which looked
  best in every test.

<br>

# TamaNest 1.6.2

## Fixes

- **Tamagotchi P's English patches:** Mr. Blinky's English patches now install completely. Before, patches 3 and 4
  ran out of room and the game could end up broken. TamaNest now has room for 2 MB of changes
  to a game's flash memory (it was 1 MB), and only uses the memory a game actually needs. If a game ever does run out
  of room, the NOT SAVED screen now says so, and your last good save is kept.
- **Date in iD L and P's:** the date now follows TamaNest's clock for every pet. Before, it was only corrected for
  some pets, so many players saw the time update but not the date. The 4U now follows the date too.

**Patching tip:** the patches take about a minute and a half each on TamaNest. The P's holds only two destinations
at a time, so remove EP001 and EP002 in the DLC menu before adding EP003 and EP004. Patching changes your pet's
game permanently, so it is worth keeping a copy of your save first.

<br>

# TamaNest 1.6.1

## A big thank you to Rurounik

1.6.1 is a small fix on top of 1.6.0, and most of 1.6.0 is **Rurounik**'s work. They built and researched the Digimon
battles, Tama-Go figures, Friends Bump, the AUDIO modes, the classic palettes, case taps, the Connection V3 restart and
the new D-Tector inputs, and shared the ideas behind the faster Meets/On drawing. I brought their work over into
TamaNest and tested it on both boards. Thank you, Rurounik! See the 1.6.0 notes below for everything that is new.

## Fixes

- **Online updates:** CHECK ONLINE could keep downloading the update over and over, mostly on the LCD 1.54 after
  playing a few games. Fixed for future updates.

**Updating to 1.6.1 itself:** if CHECK ONLINE keeps downloading, turn TamaNest off and on again (home menu > POWER
OFF), then go straight to SETTINGS > UPDATE > CHECK ONLINE before starting a game. You can also update from the
installer page or the SD card.

<br>

# TamaNest 1.6.0

**If CHECK ONLINE keeps downloading over and over:** turn TamaNest off and on again (home menu > POWER OFF), then go
straight to SETTINGS > UPDATE > CHECK ONLINE before starting a game. You can also update from the installer page or the
SD card. This is fixed in 1.6.1.

## A big thank you to Rurounik

Most of this update is **Rurounik**'s work. They built and researched the Digimon battles, Tama-Go figures, Friends
Bump, the AUDIO modes, the classic palettes, case taps, the Connection V3 restart and the new D-Tector inputs, and
shared the ideas behind the faster Meets/On drawing. I brought their work over into TamaNest and tested it on both
boards. Thank you, Rurounik!

## New for the classic toys

- **Digimon battles.** Choose connect in your Digimon's battle menu, then tap the screen: your Digimon automatically starts a fight
  from one of your Digimon ROMs (V1-V4), run by a second copy of the emulator. Both toys play the battle out
  themselves, nothing is made up by TamaNest. The opponents are prepared in the background the first time you play
  a Digimon ROM (about a minute) and kept on the SD card.
- **Tama-Go figures.** Put your figure dumps in `dlc/TAMAGO/` (folders are fine), then quick menu > DLC in the
  Tama-Go. The figure stays on when you leave and come back, until you take it off.
- **Friends Bump.** In the Friends' Bump screen (BFF or Special), tap the screen and a pretend friend or kiosk
  answers. Visiting a friend's pet is not supported yet.
- **AUDIO** (quick menu, every game): ORIGINAL, FILTERED (a softer tone) or ENHANCED (a brighter tone), for each
  game.
- **PALETTE** (quick menu, classic toys): 22 colour sets for the LCD, or your own with CUSTOM, for each game. Palettes are most noticeable when you are not already using skins.
- **Angel, Morino, Umino:** tap the device (motion sensor) for the toy's case contact. What each game does with it
  still needs testing, so please tell us what you find.
- **D-Tector (beta):** the step counter, the light sensor and the trigger have been reworked to follow the real toy
  more closely. These changes are still untested, so the D-Tector stays in beta.

## New for Meets/On/Some

- **Locations as DLC.** Put location files in `dlc/ON/`, then quick menu > DLC > ADD FROM SD. A new location replaces
  the one already on the toy, as on the real one.
- **Fan-made items:** DLC files whose check number does not match (often fan translations) are now listed with a
  **!** and can be added anyway. Before, they were hidden.
- Faster drawing in busy scenes.

## Fixes

- **Connection V3:** RESTART ROM no longer loses your pet. The game is saved first, then the toy is reset; on the egg,
  press B and choose DOWNLOAD to bring your pet back, as on the real toy.

<br>

# TamaNest 1.5.0

## Haven't reinstalled over USB since 1.4.0?

1.4.0 changed how the device's memory is divided, and 1.5.0 needs the new layout. If you haven't reinstalled
TamaNest over USB since 1.4.0 (for example, you updated to 1.4.0 over Wi-Fi or the SD card), please reinstall once
from https://waviegotchi.github.io/TamaNest (INSTALL / UPDATE under your board, **without** selecting erase).
Settings, saves and ROMs are kept. Until then, an update to 1.5.0 over Wi-Fi or the SD card is refused and TamaNest
stays as it is.

## New classic toys

- **Tamagotchi Mini (2017)**, **Tamagotchi Connection V3**, **Tamagotchi Friends** and **Tamagotchi Tama-Go** in
  CLASSIC TMGC (no figures or connecting to other toys yet).
- **Digimon D-Tector (beta).** Walk with the device to count steps (motion sensor). Touch the left half of the screen
  for the light sensor and the right half for the trigger. Steps are confirmed working; the light sensor and trigger
  still need more testing, so please report how they behave.
- Connection V3, Tama-Go and Friends use mameise's icons from Paramix Studio.

## New

- **SCREEN OFF** for classic toys (quick menu > EXTRAS): most classic toys never switch their screen off, so TamaNest
  can do it after 1, 2 or 5 minutes without a button press (default 2 minutes, or NEVER). The game keeps running; any
  button wakes the screen without acting in the game, and the screen also wakes when the toy beeps.
- ABOUT & CREDITS has a page for the classic toys' emulators.

## Good to know

- **Battery:** the D-Tector and Tama-Go need more of the processor than the other classic toys, so they use the
  battery noticeably faster while their screen is on (the D-Tector also keeps the motion sensor on to count steps).
  The other classic toys are light on the battery. Battery improvements are planned.

<br>

# TamaNest 1.4.0

## Please reinstall once

TamaNest needs more room for the next updates, so 1.4.0 changes how the device's memory is divided. This needs **one
reinstall over USB** from the installer page, https://waviegotchi.github.io/TamaNest (INSTALL / UPDATE under your
board, **without** selecting erase). Settings, saves and ROMs are kept. Until then, TamaNest shows a reminder once
after each update.

- Until you reinstall, TamaNest keeps working, but later updates may not fit and will be refused.
- After reinstalling, each ROM takes a little longer the first time you load it, while TamaNest copies it again.

## New

- **Tamagotchi Tamaotch.** Shake the device to play with the pet (the motion sensor is only on while the game asks
  for it), or press A and C together.
- **Tamagotchi Yasashii.** Its six lamp buttons sit in the border above and below the game and light up like the
  toy's. Tap them on the touch screen, or press A to move a cursor to a button and hold A to press it. B and C are the
  toy's select and cancel. Skins can give the buttons your own pictures (`buttons.png`, see the README).
- Classic toys without a skin now have the same faint shadow under the LCD dots as with a skin.

## Fixes

- AMOLED 2.16: the gap around the game is now a very dark shade of the shell instead of black. This makes the faint
  lighter lines from its corners to the screen edge much less visible.

<br>

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page. Updates only
install the version for your board.

# TamaNest 1.3.1

## Fixes

- Meets/On/Some: CONNECTION > APP (VISIT / DOWNLOAD with MixingMeets or WebMeets) could make TamaNest switch off.
  1.3.0 left too little memory free for Bluetooth; that is fixed.
- Classic toys: Angel, Morino, Umino, Genjintchi and Mothra showed the wrong icon for some menu items (for example
  Umino's food icon opened the status screen). Each toy now shows its icons in its own order.
- The shell colour picker no longer looks frozen when the game switches its screen off while you choose (P's does
  this after about 30 seconds). The game's picture stays while you pick, for up to 5 minutes.
- MyMeets: TamaNest now shows up to the app more often while it searches, which should help the Windows app find it.

<br>

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page. Updates only
install the version for your board.

# TamaNest 1.3.0

## New

- **Classic toys.** A new CLASSIC TMGC menu for the original toys: Tamagotchi P1, P1 (Japan), P2, Angel, Morino,
  Umino, Genjintchi and Mothra, and Digimon V1 (English and Japanese), V2, V3 and V4. Put the ROM files in `roms/`
  as usual. The LCD is drawn dot by dot with icons of TamaNest's own design, the toy's clock follows the device's
  clock, and saves and daily backups work as for the colour toys. Angel, Morino, Umino and Genjintchi: press A and C
  together for the toy's fourth input.
- **Skins.** Give a game your own pictures in `skins/<game>/`: `shell.png` for the border, and for the classic toys
  `screen.png` (shown behind the LCD) and `icons.png`. TamaNest doesn't come with any skins; see the README.
- **Menu colour.** SETTINGS > SCREEN > THEME: green, mint, sea glass, blue, lavender, pastel pink, pink, berry, amber
  or grey.

## Fixes

- No more flash of the old picture when TamaNest starts.
- If a ROM can't be loaded, the screen now says why (for example file not found or not enough memory).

## Known issues

- The Meets can slow down a little in busy scenes.
- Meets/On/Some: after adding a room through DLC while it is on screen, part of the old room can stay until the
  game draws the screen again.
- Plus Color: the arcade games run a bit too fast.
- 4U and 4U+ can still lag briefly after fast button presses.
- P's: the catch game can sometimes slow down for a few seconds.

## Thanks

- A big thank you to **Rurounik**, who brought the classic toys to TamaNest, and before that designed the MyMeets
  Bluetooth bridge, ported TamaNest to the LCD 1.54 and shared many Meets/On speed-up ideas. ABOUT & CREDITS now has
  a page for them.

<br>

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page. Updates only
install the version for your board.

# TamaNest 1.2.0

## New

- **Tamagotchi Meets and Some.** The Japanese Meets (tested with Magic) and the Korean Some (tested with Fairy) now
  play, with the same features as the On. As they are new, they show a short note the first
  time you open them.
- **Status bars, EZTOOLS and DLC for the Meets/On/Some.** Hunger and happiness beside the game (hidden while
  the pet is out), EZGOTCHI / EZCARE in the quick menu, and DLC from `dlc/ON/` (food, items, accessories and rooms;
  a new room replaces the current one; tested on the On).
- **Status bars and EZTOOLS for iD, iD Lovely Melody and Hexagontchi.** The bars now also hide while the pet is out
  in these, and in iD L 15th Anniversary, Princess Spacy and 4U.
- **DLC for iD L 15th Anniversary and Princess Spacy** (from `dlc/IDL/`).
- **Shell colours** (quick menu > EXTRAS > SHELL), chosen per game: AUTO (the toy's own colour), OFF or one of 17
  colours, changing live around the game. Add your own colours with a `shells.txt` file on the SD card (see the
  README).
- **ROM folders.** ROMs can sit in folders inside `roms/`. TamaNest offers once to sort them into one folder per toy
  (SETTINGS > ROM FOLDERS: AUTO / OFF). Up to 64 ROMs.
- **SAVE CHECK.** If you replace a ROM file with a different one under the same name, TamaNest notices, reads the
  new file and asks before loading a save made with the old one.
- **Buttons on the side** for one-handed play: SETTINGS > SCREEN > BUTTONS now also has LEFT and RIGHT.
- 4U and 4U+: the happiness gauge fills with the toy's own rainbow colours.
- LCD 1.54: new colour defaults (SATURATION 100 %, LCD SHADER on) and a better colour curve on the screen.

## Fixes

- Sounds in the colour toys (iD, iD L, P's, 4U, 4U+ ...) no longer stretch or rush when the game is briefly busy,
  for example after pressing B.

## Known issues

- The Meets can slow down a little in busy scenes.
- Meets/On/Some: after adding a room through DLC while it is on screen, part of the old room can stay until the
  game draws the screen again.
- Plus Color: the arcade games run a bit too fast.
- 4U and 4U+ can still lag briefly after fast button presses.
- P's: the catch game can sometimes slow down for a few seconds.

<br>

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page. Updates only
install the version for your board.

# TamaNest 1.1.2

## New

- **Waveshare ESP32-S3-LCD-1.54 support.** TamaNest now also runs on the smaller 1.54" board. On the installer
  page, press INSTALL / UPDATE under your board. Differences on the LCD 1.54:
  - the game is drawn at 1.5 screen pixels per game pixel with softened edges (SIZE: NORMAL, LARGE, FULL);
  - type Wi-Fi passwords with the buttons, or use SET UP WITH A PHONE;
  - no clock chip of its own, so the clock stops while it is switched off: TamaNest remembers the time and asks at
    the next start whether to continue from it, set it from the internet or by hand;
  - the clock and battery sit in the screen's corners (the LCD 1.54's screen has square corners);
  - SATURATION up to 120 % (default 110 %), LCD SHADER off by default;
  - hold the middle key (PWR) for 5 seconds to save and switch off (it goes off when you let go).
- The installer checks the device before installing and warns you if you picked the other board's version.
- SETTINGS > UPDATE shows which board TamaNest was built for.
- **Tamagotchi On and Meets save much faster.** The first-start PLEASE WAIT, egg hatching and other saves now take
  a few seconds instead of over 20 (faster than the real toy).

## Fixes

- The Tamagotchi On no longer shows the "not tested yet" note when you start it.
- The installer no longer crashes Chrome when an install is stopped.
- The first notes of the Tamagotchi On / Meets start-up melody are no longer skipped.

Thanks to **Rurounik** for findings from their own LCD 1.54 port.

<br>

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page. Updates only
install the version for your board.

# TamaNest 1.1.1

## Fixes

- After playing a Tamagotchi On or Meets game, Plus Color, Hexagontchi, iD and iD Lovely Melody could no longer be
  started ("CANNOT LOAD ROM") until TamaNest was restarted. Those ROMs now load in small pieces, and the On / Meets
  emulator gives back all of its memory when you leave the game.

<br>

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page.

# TamaNest 1.1.0

## New

- **Tamagotchi On and Meets.** TamaNest now plays the On (tested with the Magic, Fairy and Wondergarden
  versions) and should play the Meets (same firmware, not tested yet). Put the ROM in `roms/` as usual. A new
  emulator core makes it run at full speed on the device, with the On's own sounds and screen.
- **MyMeets over Bluetooth** (On / Meets): when the game asks you to connect to the app, TamaNest shows up as the toy
  and MyMeets (or MixingMeets) can send Gotchi Points, items and more, just like the real toy. Bluetooth is only on
  while the game is in its app mode.
- **FAST MENUS** (On / Meets, quick menu > EXTRAS, on by default): lists in the On's menus scroll faster than on the
  real toy. Gameplay, sounds and the clock are not sped up.
- **Power saving for the On and Meets**: while the game's screen is off the device naps between short bursts of game
  time, like it already does for the colour toys.
- TamaEmu and Paramix exports (`.sav` ROM images) work in `roms/` as they are, no renaming needed.
- Tamagotchi 4U: the happiness gauge beside the game now uses the 4U's own colours.

## Fixes

- Wi-Fi could fail to start ("Wi-Fi would not start") when setting the time from the internet.
- CHECK ONLINE no longer restarts TamaNest after finding that it is already up to date.
- Sound now plays at a higher sample rate on every toy (a little crisper).

## Known issues (On / Meets)

- After receiving an item through MyMeets the game pauses on the gift screen for around 15-20 seconds while it
  saves the item.
- No custom status bars, DLC or EZTOOLS for the On and Meets yet.
- Battery life while playing the On is shorter than with the colour toys.

## Thanks

Thanks to **Rurounik** for the MyMeets Bluetooth design, the button queue idea and several Meets/On speed-up ideas,
from their port of TamaNest to the Waveshare ESP32-S3-Touch-LCD-1.54. The On / Meets core is based on the T18 core of
Paramix Studio by mameise.

<br>

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page.

---

# TamaNest 1.0.3

- Fixed: Tamagotchi 4U could get stuck in the evening - a green block where the pet should be, a long tone, and
  the game no longer responding. TamaNest's sped-up drawing for the 4U's evening colour tint had a mistake. If this
  happened to you, quick menu > RESTART ROM brings the game back (your pet comes from the game's own last save).
- New: daily save backups. For each game, TamaNest keeps the save from the start of each day in
  `saves/backups/` (the last 7 days). To go back to one, copy it over the game's file in `saves/` (rename it to
  `<game>.sav`) with WI-FI TRANSFER or USB DRIVE.

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page.

---

# TamaNest 1.0.2

## New

- **Wi-Fi transfer** (main menu > FILE TRANSFER > WI-FI TRANSFER): manage the SD card from any web browser on the same
  Wi-Fi - phone, tablet or computer, no app needed. Scan the QR code on TamaNest's screen (or type the address and
  code it shows), then upload ROMs, saves and DLC, download saves, exports and screenshots, make folders and delete
  files. The access code is new every time, and the page only works while that screen is open.
- **Set up Wi-Fi with your phone** (SETTINGS > UPDATE > WI-FI > SET UP WITH A PHONE): TamaNest opens its own small
  Wi-Fi network. Scan the QR code to join it, and a setup page opens where you choose your network and type the
  password on your phone, with a "show password" option.
- **Better keyboard** for typing on TamaNest's screen: SHIFT for capitals, number and symbol keys on the bottom row,
  and an eye key that shows the password so you can check for typos.
- **FILE TRANSFER** in the main menu groups USB DRIVE and WI-FI TRANSFER.

## Fixes

- Long Wi-Fi network names now wrap onto two lines instead of running off the screen.
- File names with accents or Japanese characters now work on the SD card.
- The connecting and Wi-Fi setup screens show the right title (WI-FI TRANSFER, DATE/TIME or UPDATE).

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page.

---

# TamaNest 1.0.1

- The menus now go to sleep after 1 minute without a button press (was 3 minutes).
- Fixed: after waking from menu sleep, the menus never went to sleep again.

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page.

---

# TamaNest 1.0.0

TamaNest turns the Waveshare ESP32-S3-Touch-AMOLED-2.16 into a colour Tamagotchi that plays the firmware of the toys
you own, aiming to be as close to the real thing as it can get. Built on TamaEmu by maragotchi and Paramix Studio by
mameise.

## Supported Firmwares

| Toy | Editions recognised |
|---|---|
| Tamagotchi Plus Color (2008) | Hexagontchi (2009) |
| Tamagotchi iD (2009) | Lovely Melody ver. (2010) |
| Tamagotchi iD L (2011) | 15th Anniversary ver. (2011), Princess Spacy ver. (2012) |
| Tamagotchi P's (2012) | |
| Tamagotchi 4U (2014) | |
| Tamagotchi 4U+ (2015) | |

**4U and 4U+ are playable, but need further optimisation before they are perfect** (see Known issues).

Japanese originals and English translations are both recognised. A version TamaNest has not been tested and optimised
for still runs if an emulation core supports it, but may be slow; TamaNest says so the first time. Please report it on GitHub.

## Highlights

- Full speed on Plus Color, iD, iD L and P's (4U and 4U+ playable), with real-time clock and date, sleep and wake
  like the real thing.
- Automatic saves, plus the game's own saves (items, purchases) kept; export a save as a ROM image for TamaEmu / Paramix.
- Status bars beside the game (hunger and happiness), a shell colour per toy, battery and clock.
- Quick menu while playing: brightness, sound, screen options (size, saturation, LCD look, display mode, buttons),
  extras, game speed, EZTOOLS (Gotchi Points editor, full care), DLC, save & quit, restart, export.
- DLC: install items, food, games and destinations (including English patches delivered as destinations) from the
  SD card's DLC folder, for iD, iD L, P's, 4U and 4U+.
- Install and update from the web page on a computer (Chrome or Edge) or an Android phone or tablet (Chrome).
- USB DRIVE: the SD card appears on your computer, no card reader needed.
- TamaNest Updates over Wi-Fi (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or from the web installer. A failed update rolls back.
- Battery friendly: about 0.7 % per hour while the pet sleeps; TamaNest menus sleep after 3 minutes.

## Other devices

TamaNest 1.0 runs on the Waveshare ESP32-S3-Touch-AMOLED-2.16. Interested in another ESP32-S3 device? Please open a
request (issue) on GitHub.

## Known issues

- **4U and 4U+ (playable, still being optimised):** pressing buttons quickly through menus can make the game fall briefly behind (up to about a quarter
  of a second), which stretches the button sounds.
- **iD Lovely Melody:** slows down in the rhythm arcade game.
- **English patches** may apply slowly (about 80 seconds for the 4U patch). Leave the game running until it finishes.
- **TamaNest's own status bars** (the hunger and happiness display around the game) are not available yet for iD,
  iD Lovely Melody or Hexagontchi. The games' own status screens work normally. TamaNest status bars for these firmwares is planned.

## If something goes wrong

TamaNest cannot permanently damage your device. To reinstall at any time: hold the **BOOT key** (left key when the buttons are on top) while plugging
the device into a computer or Android phone/tablet, open the installer page in Chrome (or Edge) and press INSTALL. Your SD card (ROMs and saves)
is not touched by reinstalling.

## Credits

TamaNest by WavieGotchi is free software (GPL-3.0): https://github.com/WavieGotchi/TamaNest. Emulator based on tamaemu by maragotchi and
Paramix Studio by mameise. Fonts: Press Start 2P and Silkscreen (SIL OFL). Not affiliated with or endorsed by Bandai.
