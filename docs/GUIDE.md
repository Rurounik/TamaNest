# Rurounik R103 guide

[Downloads](../README.md#r103-downloads) · [Online play](#online-play) · [Guia em português](#guia-em-português) · [Changes](RELEASE_NOTES.md)

## Choose an installation method

Use the Waveshare ESP32-S3 board with the **2.16″ AMOLED** or the **1.54″ LCD**. Back up your microSD card before updating, especially `saves/` and your Bank data. Close serial monitors and connect one board at a time with a USB data cable.

### Full USB installation

Download the [BIN that matches the display](../README.md#r103-downloads). In ESPConnect, select the board's USB port and write the full image at `0x0`. Wait for the write to finish before disconnecting. On the LCD, unplug USB and start on battery power if it stays on.

A full image can clear Wi-Fi settings and resets the application slot selection. Keep the BIN out of the card's `update/` folder. The original project's web installer and online updater distribute a different build.

### Update from source

On Windows, extract the [R103 source ZIP](https://github.com/Rurounik/TamaNest/releases/download/wavie-1.18.0-r103/TamaNest_R103_Source.zip). Run `00_PREPARAR.cmd` to prepare ESP-IDF 6.1. Choose the command for your display.

| Display | Build only | Build and update the active app |
| --- | --- | --- |
| AMOLED 2.16″ | `01_BUILD_AMOLED.cmd` | `FAST_UPDATE.cmd` |
| LCD 1.54″ | `01_BUILD_LCD.cmd` | `FAST_UPDATE_LCD.cmd` |

The app-only commands use the existing compatible partition layout and keep Wi-Fi settings. To build for both displays, use `01_BUILD_INCREMENTAL.cmd`. Full USB images go to `build/ESPConnect/`. After restarting, check for **RUROUNIK R103** on the home menu.

## Games and saves

Use dumps from your own toys. Place games in `roms/` and keep their filenames stable so the launcher can find their saves. Digimon Color and Pendulum Color also need the matching internal ROMs in `bios/`.

In **Settings → ROMs → ROM Folders**, choose **AUTO** to organize recognized games or **OFF** to leave them in your own folders under `roms/`. Run **Rescan SD** after copying files. See the [folder table](#pastas-do-cartão) and the [device guide](R70_DEVICES.md) for individual systems.

In the launcher, **A** moves, **B** selects and **C** goes back. Hold **C** for two seconds during a game to open the quick menu.

## Online play

1. Update everyone to R103. Connect each board in **Settings → Update → Wi-Fi**. The players can be on different networks.
2. Choose compatible activities in the games. At the waiting screen, tap the display or hold **A** alone for 0.8 seconds. On **4U and 4U+**, use a fresh tap after the connection screen opens.
3. Where prompted, choose **HOST** on one board and **JOIN** on the other. Share the six digits privately, including leading zeroes. After the sixth digit, tap **OK** or press **B**.
4. Release **B** before confirming the next prompt. Keep the devices on through **SYNC**. Wait for the game to finish the visit before starting another one.

| Game | What to choose |
| --- | --- |
| M!X | Choose **PLAY**, **FORTUNE** or **PROPOSE** on both devices. For **ITEM**, use **GIVE** and **RECEIVE**. For the Anniversary Gift special **GIFT**, the other M!X chooses **ITEM → RECEIVE**. |
| M!X and Meets | On Meets, select **M!X**, then **PLAYDATE** or **GET ITEM**. On M!X, choose **PLAY** or **ITEM → GIVE** to match. |
| ON and Meets | Open **PLAYDATE** or **FUN** on both games. At **WAITING**, open the room. Press **B** on both when prompted. Gift, marriage, travel and pet connections use the corresponding in-game activities. |
| 4U and 4U+ | Tap at the activity prompt. To receive at home with the pet awake, open **4U WI-FI** in the quick menu. Confirm the roles shown. Dress Up can reuse the room for the second contact within four minutes. |
| P’s | For **PLAY**, the host chooses **INVITE** and one to three friends. Guests select **GO PLAY** and enter the same code. The host presses **B** when everyone joins. Other modes use two devices. |
| iD, iD L and P’s | Match the other toy in the connection menu. For P’s with iD L, use **PLAY** or **PROPOSE**. For iD with iD L, choose **iD** on both. |
| Plus Color and Hexagontchi | At **STAND BY**, open the room. On Hexagontchi choose **TMGC+COLOR** for a Plus Color or **HEXAGONTCHI** for another Hexagontchi. |
| Digimon Color and Pendulum Color | Open the matching battle mode. At **BATTLE**, create or join the room. Press **B** on either device once connected. |
| Digimon Color Xros Wars | On both devices, select **CONNECT** and the first option above **DIGIMON**. Finish the power gauge and open **XROS WARS ONLINE** at **BATTLE**. Press **B** on either device at **B START**. For a standard battle, select **DIGIMON** instead. |
| Pendulum Color Jogress | Use **JOGRES → CONNECT** on each device. Open **JOGRESS ONLINE** at the waiting screen. At **B FUSE?**, both players press **B**. **WAIT PEER** means the other player still needs to confirm. |

Jogress can change both characters. Back up your saves if you want to keep the previous state. The games decide whether the partners are compatible and handle the evolution.

For nearby play on games with ESP-NOW, use the game's original connection prompt without opening a Wi-Fi room. Local P’s PLAY pairs two devices. The original game still determines which items, partners and life stages are eligible.

## Guia em português

**Instalação completa.** Faça uma cópia do cartão. Baixe o [BIN da sua tela](../README.md#r103-downloads) e grave no ESPConnect por USB em `0x0`. A imagem completa pode apagar o Wi-Fi salvo. Não use esse BIN na pasta `update/` do cartão.

**Atualização preservando o Wi-Fi.** Em uma instalação compatível, extraia os fontes no Windows, rode `00_PREPARAR.cmd` e conecte uma placa por vez. Use `FAST_UPDATE.cmd` no AMOLED ou `FAST_UPDATE_LCD.cmd` no LCD. Aguarde **[OK]**. Se o LCD ficar ligado pelo USB, retire o cabo e ligue pela bateria.

**Jogar pela internet.** Configure a rede em **Settings → Update → Wi-Fi** nos dois aparelhos. No ON/Meets, entre em **PLAYDATE** ou **FUN**. Em **WAITING**, toque na tela ou segure **A** por 0,8 segundo. Escolha **HOST** em um aparelho e **JOIN** no outro. Digite os seis números e confirme com **B** nos dois. Espere o visitante voltar para casa.

No P’s, escolha **INVITE** e o número de amigos. Cada convidado entra em **GO PLAY** com o mesmo código. Quando a sala estiver cheia, o anfitrião aperta **B**. No 4U e 4U+, solte a tela e toque novamente quando o jogo pedir o contato.

**Xros Wars.** Nos dois aparelhos, abra o ícone de batalha, escolha **CONNECT** e a primeira opção acima de **DIGIMON**. Complete a barra de força. Na tela **BATTLE**, abra a sala. Quando aparecer **B START**, um jogador aperta **B**.

**Pendulum Color.** Escolha **JOGRES → CONNECT** nos dois aparelhos e abra a sala na tela de espera. Em **B FUSE?**, cada jogador confirma com **B**. O jogo decide se a dupla pode evoluir. Faça uma cópia dos saves antes se quiser guardar os personagens atuais.

**M!X.** Escolha a mesma atividade nos dois jogos. Para enviar um item, use **GIVE** em um e **RECEIVE** no outro. Para jogar com o Meets, escolha **M!X** no menu do Meets e use **PLAYDATE** para brincar ou **GET ITEM** para receber um item.

### Pastas do cartão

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

### Digivice e Pendulum Color

Para batalhar com o Pendulum Color, selecione **LINK → VS OTHERS** no Digivice
e **BATTLE → CONNECT → DIGIMON** no Pendulum. Quando os dois mostrarem
**BATTLE**, aperte **B** em um deles. A opção **PENDULUM** usa outro protocolo.
O [guia de conexões](R70_DEVICES.md#esp-now-battles) inclui os outros modos.
O monitor `tests/DIGIVICE_USB.cmd` também aceita os eventos do rádio do Tamagezi.

## More help

- [Original project manual](UPSTREAM.md) for screenshots, controls, skins and a list of supported games in the base project
- [Device guide](R70_DEVICES.md) for Blue Lock, P’s accessories, Bank, Digidex, Digivice, Tamagezi and Pocket Pikachu
- [Classic pet controls](R82_CLASSICS.md) for Super Gyaoppi, Big Cat, the Apollo family, Elfin Twins and Nikko
- [Release history](RELEASE_NOTES.md) for changes and older downloads
