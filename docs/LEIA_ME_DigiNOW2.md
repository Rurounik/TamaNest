# Rurounik · R26 PIX5

**Waveshare ESP32-S3-Touch-AMOLED-2.16** · 21 de dezembro de 2026 · [Base DigiNOW2](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26)

**Menu do TamaNest** · Segure **C sozinho por 2 segundos**.

**Menu do Digimon** · Na tela normal (IDLE), com a tela acesa e sem ícone marcado, toque em **B+C** juntos. Um toque curto em **C** volta.

A DigiNOW2.4 reúne oito edições do Digimon Color e nove do Pendulum Color. Dá para batalhar entre aparelhos pelo ESP-NOW e acessar o Debug Mode com os três botões, sem jumper nem cabo USB.

[Instalação](#instalação) · [Cartão](#cartão-microsd) · [PIX](#tamagotchi-pix) · [Debug](#como-abrir-o-debug) · [Batalhas](#conectar-dois-aparelhos) · [Menu rápido](#quick-menu)

## Tamagotchi PIX

Extraia os arquivos de 8 MiB para o microSD. Use `roms/PIX/spi_v3.BIN` para o **Wave 2** e `roms/PIX/spi_party.BIN` para o **Party**. Esses nomes são exemplos. Você pode usar nomes próprios com extensão `.bin`. Para continuar uma partida, mantenha o nome que já usa. Não precisa de BIOS. Em **COLOUR TMGC**, abra **TMGC PIX** e escolha a versão. Se tiver apenas uma, ela aparece direto na lista. Esta versão aceita os dois modelos Sonix. O primeiro PIX ficou de fora.

| O que fazer | Como usar |
| --- | --- |
| Jogar | Use os botões físicos ou toque no terço esquerdo (A), central (B) ou direito (C) da tela, em qualquer altura. |
| Percorrer letras e ícones | Com a faixa de letras ou a grade de ícones aberta, segure o **A físico**. Solte para parar. A repetição exige **FAST MENUS** ligado e velocidade 1×. |
| Misturar ou deslizar | Arraste o dedo de um lado ao outro sem soltar. **Quick Menu → PIX FUNCTIONS** também oferece **SWIPE LEFT** e **SWIPE RIGHT**. |
| Abrir o Quick Menu | Segure o **C físico** sozinho por 2 segundos. Um toque curto envia C ao jogo quando você solta. |
| Fotografar | Aperte **A+B** juntos ou escolha **PIX FUNCTIONS → SHUTTER** no Quick Menu. **A+B+C** envia o toque nos três botões. |
| Escolher um ingrediente | Com a câmera aberta, toque em uma cor acima da imagem e espere a foto automática. Quando a câmera voltar, escolha a segunda cor. |

A câmera virtual já inclui vermelho, amarelo, azul, branco e preto. A cor escolhida preenche a imagem para o próprio jogo reconhecer o ingrediente. Só a faixa da paleta fica reservada durante a câmera. No restante do jogo, a tela inteira aceita os gestos.

Para jogar só com os botões, entre em **PIX FUNCTIONS → PIX CAMERA** e escolha uma cor ou **COLOUR CHART** para voltar à imagem com as cinco cores. Se quiser usar uma foto, coloque `pix_camera.jpg` na raiz do cartão e escolha **PIX_CAMERA.JPG**. Use um JPEG comum, sem modo progressivo, de até 512 KiB. Recomendamos 320 × 240. Fotografe com **A+B**.

### Quick Menu do PIX

Segure o **C físico por 2 segundos**. Os comandos de câmera, disparo e deslize ficam em **PIX FUNCTIONS**.

| Opção | Como usar |
| --- | --- |
| **BRIGHTNESS** e **SOUND** | Ajuste o brilho e o volume. |
| **DISPLAY** e **BORDER** | Escolha a escala de 1× a 3×, a saturação de 50% a 200%, as cores de LCD e a moldura. Em 2× e 3× também dá para escolher o efeito de pixels e a intensidade. |
| **GAME → AUDIO** | **ENHANCED** é o padrão. Você pode escolher **ORIGINAL**, **FILTERED**, **ENHANCED** ou **PIEZO**. A escolha fica salva por ROM. |
| **GAME → GAME SPEED** | Acima de 1× o áudio fica mudo e o pet envelhece mais rápido. |
| **GAME → FAST MENUS** e **CLOCK SYNC** | **FAST MENUS** começa ligado no PIX e respeita a preferência salva. Desligue para voltar ao comportamento original do A segurado. **CLOCK SYNC** começa desligado e acerta a hora sem trocar a data do jogo. |
| **EZTOOLS** | Volte para casa em 1× com o pet acordado e saudável. Use **EZCARE** para encher as barras de comida e felicidade, **EZGOTCHI** para ajustar os pontos e **EZGROW** para adiantar a próxima evolução, quando disponível. |
| **SCREENSHOT IN 3S** | Retoma o jogo e captura a tela após três segundos. |
| **RESTART ROM** | Reinicia o brinquedo e conserva a memória flash. O que estiver só na RAM pode se perder. |

**SAVE NOW** grava em `saves/` sem sair. **SAVE AND EXIT** salva e volta à lista. **EXPORT SAVE** grava uma cópia em `exports/`. Para atualizar a miniatura da ROM, deixe o pet aparecer em casa e salve. O menu e a câmera preservam a última imagem válida do pet sem o cenário. Mantenha nomes diferentes para cada ROM.

### Som e desempenho

No **Sair → Explorar**, a câmera virtual reaproveita linhas da imagem. Se o emulador atrasar com a imagem parada, o sensor repete a imagem duas vezes por segundo em vez de quatro. Ao tocar, apertar um botão, escolher uma cor ou fotografar, o sensor volta ao ritmo normal. O jogo continua com 75 passos por segundo e a tela tem alvo de 60 Hz.

A PIX5 prioriza a RAM interna para a tarefa do jogo. Também antecipa algumas leituras do menu de comida, da geladeira e de Explorar durante a abertura da ROM. Se a reserva de áudio baixar, a tela pode esperar um pouco para atualizar. O som pode sustentar uma nota por até 80 ms. Atrasos maiores ainda podem causar cortes.

### Capturar o log por USB

1. Feche outros monitores seriais e conecte uma placa ao PC com cabo de dados. Deixe a placa no modo normal de jogo.
2. Abra `TN4U_CHECK_R08.cmd` na pasta do projeto AMOLED. Mantenha o arquivo `tn4u_r08_check.py` da PIX5 ao lado dele. A detecção da COM é automática. Com várias placas, use por exemplo `TN4U_CHECK_R08.cmd --port COM5`.
3. Jogue com a tela acesa por 30 a 60 segundos, de preferência no trecho em que o som arranha ou a animação engasga. Deve aparecer uma linha `[PIX]` aproximadamente a cada três segundos.
4. Aperte **Enter** para parar. O arquivo `PIX5_USB_*.log` fica ao lado do CMD no computador. O diagnóstico não grava no microSD. Feche o monitor antes de atualizar o firmware.

No início da partida, `stack=internal` indica que a tarefa do jogo ficou na RAM interna. Se a memória estiver fragmentada, a linha pode mostrar `stack=psram`. O campo `speed` mede o ritmo da emulação, com alvo de 100%. Pode passar desse valor durante um comando com **FAST MENUS** ligado. O campo `updates` conta as imagens enviadas ao painel por segundo e pode cair a zero em uma tela parada.

| Campo | Como interpretar cada intervalo do log |
| --- | --- |
| `key_us` | Maior espera entre o envio da tecla pela interface e a leitura pelo emulador, em microssegundos. Exclui o tempo que o jogo leva para reagir. |
| `nav_ms` | Tempo acumulado de aceleração na navegação. |
| `cam` | Passos com a câmera detectada recentemente. |
| `empty` | Vezes em que faltaram amostras originais, inclusive no silêncio e durante falhas compensadas. |
| `hold_ms` | Tempo total de áudio gerado a partir da nota em andamento. Pode somar várias intervenções. |
| `trim_ms` | Tempo de silêncio retirado ao reduzir a fila depois de um atraso. |
| `gaps` | Possíveis cortes que a saída não conseguiu compensar perto de uma nota. O ideal é zero. |
| `drop` | Amostras descartadas por fila cheia. O ideal é zero. |

Se ainda ouvir um corte, anote em que menu ou animação ele aconteceu. Para relacionar o trecho com o log, comece a gravar o som durante a captura USB.

## Tamagotchi Friends

O BUMP mantém o nome e os amigos ao evoluir. Em **Exchange → Give**, escolha o presente e depois o amigo. As cartas seguem o destinatário escolhido no jogo. O limite Original continua em cinco BUMPs por dia e a opção Unlimited continua disponível.

Use o mesmo microSD e abra o save de sempre. O TamaNest recupera os vínculos virtuais que consegue confirmar pelo ID e pelo nome completo na agenda e nos arquivos auxiliares antigos. A recuperação mantém os arquivos anteriores. Amigos apagados da agenda ficam de fora.

## Instalação

**Atualização sobre a PIX4, a PIX3, a PIX2, a PIX1 ou a DigiNOW2.4** · Extraia o ZIP incremental na raiz do projeto AMOLED, na mesma pasta dos scripts CMD. Preserve o SDK e o cache de compilação. Feche o monitor serial e conecte uma placa compatível por vez. Execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. Confira **R26 PIX5** em **SETTINGS → UPDATE**. Se a base for anterior, use o pacote de fontes completo em uma pasta nova.

**Pasta nova**

1. No Windows, instale o Git e o Python 3. Extraia o ZIP das fontes do AMOLED em uma pasta separada da versão LCD.
2. Execute `MULTIBOOT_BUILD.cmd`. Na primeira compilação, o script prepara o ESP-IDF 6.1. Preserve as pastas do SDK e da compilação.
3. Feche o monitor serial, conecte uma placa por vez e execute `MULTIBOOT_CHECK.cmd`. O comando verifica a placa e as partições sem gravar.
4. Se a verificação passar, execute `MULTIBOOT_UPDATE_FAST.cmd`. Confira **R26 PIX5** em **SETTINGS → UPDATE**.

> [!IMPORTANT]
> O atualizador USB requer uma instalação AMOLED compatível. Se a placa estiver em branco ou a verificação falhar, interrompa a atualização. A versão LCD 1.54 usa [outro projeto de compilação](https://github.com/Rurounik/TamaNest/tree/release-r45).

Para recompilar e atualizar uma instalação compatível, use `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. Quem já usa a DigiNOW1 pode manter o microSD e as partidas.

## Cartão microSD

| Família | Jogos | ROM interna |
| --- | --- | --- |
| Digimon Color | `roms/DMC/` | `bios/internal_rom_221017A.bin` |
| Pendulum Color | `roms/PENC/` | `bios/internal_rom_231024A.bin` |
| Tamagotchi M!X | `roms/MIX/` | — |
| Tamagotchi PIX Wave 2 e PIX Party | `roms/PIX/` | — |
| Demais Tamagotchi Color e ON/Meets | `roms/` | — |
| Clássicos R45 | `classics/roms/` | — |

Os jogos DMC e PenC usam imagens de 8 MiB e ROMs internas de 64 KiB. Dê nomes diferentes aos dois arquivos de Godzilla para manter as partidas separadas. O pacote contém o código-fonte. Use as imagens dos seus próprios aparelhos.

Abra **COLOUR TMGC** e escolha **DIGIMON COLOR** ou **PENDULUM COLOR**. Se a edição aparecer diretamente na lista, selecione o nome dela. Para continuar uma partida existente, escolha **LOAD** quando o jogo apresentar essa opção.

## Como abrir o Debug

Com a tela acesa, pressione **A+B+C** juntos por um instante, solte os três e logo pressione **B+C** juntos. Também é possível soltar apenas A e continuar segurando B+C por um instante. Para o primeiro teste, use a sequência com a pausa curta.

| Onde usar | Resultado |
| --- | --- |
| **IDLE**, com o Digimon em casa e o relógio fechado | O jogo acelera o próprio relógio para cerca de um minuto por segundo. Um evento do jogo ou outro comando pode interromper o avanço. |
| **STATUS → Idade e peso**, com o peso em gramas visível | Abre o menu da ROM com **PARA**, **TIMER** e **IMAGE**. As opções extras variam de acordo com a edição. |

Durante **COUNT!** no PenC, A+B+C continua equivalendo a um movimento manual. Se a tela estiver apagada, acorde o aparelho e solte o botão antes de iniciar a sequência.

## Chegar rapidamente à batalha

1. Aguarde a eclosão. Entre em **STATUS** e pare na página de idade e peso. No DMC Godzilla, avance até aparecer o peso.
2. Pressione **A+B+C**, solte e pressione **B+C**. Escolha **TIMER** com A e confirme com B.
3. Na primeira página, confira o nome **GROWTM**. Pressione **B** para entrar em **SET**. Com a faixa amarela visível, pressione **A+C** juntos para colocar **0** e confirme com **B**.
4. Volte com **C** até o Digimon e aguarde a animação terminar. Repita o procedimento para chegar à fase de batalha. Nos testes, foram duas evoluções a partir do recém-nascido.
5. No PenC e no Xros Wars, ofereça uma refeição se o medidor de fome estiver vazio. Confira também o DP e as condições do personagem. Nos testes do PenC, o JOGRES exigiu mais uma evolução.

O relógio acelerado também afeta fome, sono e cuidados. Para adiantar apenas a próxima avaliação de evolução, use **GROWTM**. O jogo continua escolhendo a evolução e verificando as condições de cada fase. As alterações confirmadas pelo Debug podem ser salvas pelo jogo. **EXPORT SAVE** permite guardar uma cópia antes do teste.

## Conectar dois aparelhos

Use a mesma versão nos dois aparelhos. Deixe apenas a dupla desejada por perto. A comunicação local usa ESP-NOW no canal 6, sem roteador e sem criptografia. Confira se os dois personagens já podem batalhar e se têm DP suficiente.

### Primeira batalha entre DMC e PenC

1. No DMC, selecione o quarto ícone, de batalha. Escolha a segunda opção, **ツウシン**, abaixo de **クエスト**.
2. No PenC, selecione o quarto ícone e entre em **BATTLE → CONNECT → DIGIMON**.
3. Quando as duas telas exibirem **BATTLE**, solte os botões e dê **um toque em B em apenas um aparelho**. Qualquer lado pode começar. Se os dois tocarem juntos, os aparelhos negociam quem dá o primeiro passo.
4. Aguarde o **OK!** nas duas telas e acompanhe a batalha. O rádio pode desligar enquanto a animação ainda está rodando.

### Outras combinações

| Atividade | Aparelho A | Aparelho B |
| --- | --- | --- |
| DMC × DMC | Batalha → segunda opção | Batalha → segunda opção |
| DMC × PenC | Batalha → segunda opção | BATTLE → CONNECT → DIGIMON |
| PenC × PenC | BATTLE → CONNECT → PENDULUM | BATTLE → CONNECT → PENDULUM |
| Xros Wars × DMC | CONNECT → DIGIMON | Batalha → segunda opção |
| Xros Wars × PenC | CONNECT → DIGIMON | BATTLE → CONNECT → DIGIMON |
| Xros Wars × Xros Wars | CONNECT → XROS | CONNECT → XROS |
| JOGRES entre PenC | JOGRES → CONNECT | JOGRES → CONNECT |

Nas edições com texto diferente, procure a opção de conexão no ícone de batalha. O modo **DIGIMON** também funciona entre dois PenC ou dois Xros Wars. Esse modo usa as regras da batalha comum.

**PENDULUM** pode pedir **READY!** e **COUNT!** antes da batalha. Use o movimento do aparelho ou pressione e solte A+B+C para cada pulso. Em **XROS**, faça a sequência da barra quando o jogo pedir. Aguarde os dois lados chegarem à tela de espera.

**JOGRES** exige personagens aptos nos dois jogos. Selecione **CONNECT** em ambos e espere **JOGRES** aparecer nas duas telas. Toque em B em um lado. O jogo decide a evolução de cada personagem. A opção **BACK UP** segue sendo local.

### Se a conexão não começar

- Verifique se os modos coincidem. **PENDULUM**, **DIGIMON**, **XROS** e **JOGRES** procuram parceiros em grupos separados.
- Se o segundo aparelho demorou a entrar, solte B e tente um novo toque quando os dois estiverem prontos. Um pedido pendente expira em 1,5 segundo.
- Toque e solte C para voltar durante a espera. Em caso de interrupção, volte nos dois jogos e entre novamente. Aguarde o fim da conexão antes de abrir o Quick Menu para evitar interromper a sessão.
- Use um par de cada vez. A descoberta é automática e o enlace local no canal 6 não tem criptografia. Não é necessário associar o aparelho a uma rede Wi-Fi nem emparelhar por Bluetooth.
- Se precisar diagnosticar, procure **DigiNOW** no log serial das duas placas. Os indicadores D, P, W e J significam batalha comum, batalha Pendulum, batalha Xros e JOGRES. Uma batalha bem-sucedida costuma terminar com `closed TX 2 RX 2 rejected 0`. Em JOGRES, os dois contadores podem valer 1 ou 2.

### M!X e ON/Meets

Abra a mesma atividade nos dois jogos. Em Playdate, espere os corações e toque em **B** em um aparelho. Para trocar presentes, escolha **GIVE** em um deles e **GET** no outro. O ON e o Meets podem enviar presentes nos dois sentidos. Os modos **App** e **Online** do ON/Meets continuam usando Bluetooth LE.

## Quick Menu

Segure **C sozinho por 2 segundos** para abrir o **Quick Menu do TamaNest**. O menu aparece enquanto C ainda está pressionado. Solte o botão para navegar. Um toque curto em C dentro do jogo mantém a função de voltar.

Para abrir as **configurações do Digimon**, toque em **B+C** juntos na tela de casa, com o relógio fechado e nenhum ícone marcado. Se a tela estiver apagada, acorde o aparelho e solte os botões antes de usar o atalho. Depois de **A+B+C**, o jogo reserva **B+C** para o debug até a sequência terminar ou expirar.

Em **DISPLAY**, acompanhe o recorte do jogo e a faixa de cores abaixo da lista. **LCD COLOURS** altera os tons claros e escuros, inclusive com **LCD EFFECT** desligado. A faixa de cores permite comparar o resultado mesmo no relógio. Se ainda não houver um quadro do jogo, aparece apenas a faixa.

Em **SATURATION**, a tela pausada mostra o resultado a cada passo. Use **A** para diminuir, **B** para aumentar e **C** para salvar e voltar. O ajuste vai de 50% a 200%, em passos de 10 pontos.

Em **BORDER**, os seletores de cor e de imagem mostram a moldura sobre a tela pausada. Use **A** e **B** para percorrer as opções e **C** para voltar. Em 5×, a prévia usa 4× para mostrar a moldura. Ao retomar, o jogo volta a preencher o painel. Escolha de 1× a 4× para ver a moldura durante a partida.

| Item | Função |
| --- | --- |
| **DISPLAY** | Tamanho de 1× a 5×, LCD Colours, saturação de 50% a 200% e orientação dos botões. A partir de 2× há Grid, Matrix e Stripe com intensidade de 1× a 3×. |
| **BORDER** | Cor e imagem da moldura por ROM, corações de fome à esquerda e força à direita, relógio e bateria. Visível de 1× a 4×. Em 5× o jogo ocupa os 480 × 480 pixels. |
| **GAME** | Áudio por ROM, Game Speed e Clock Sync. Piezo continua como padrão. Clock Sync começa desligado e sincroniza a hora ao abrir o jogo ou ao ativar a opção quando o personagem está em casa. |
| **SCREENSHOT IN 3S** | Imagem integral do jogo nas cores originais, sem filtros e sem moldura, em BMP de 384 × 384 em `screenshots/`. A gravação espera uma conexão em curso terminar. |
| **SAVE NOW** e **SAVE AND EXIT** | Gravam a partida e atualizam a prévia do seletor. |
| **EXPORT SAVE** | Copia o estado do TamaNest para `exports/` em um arquivo separado com extensão `.sav`. |
| **RESTART ROM** | Reinicia a execução após confirmação e conserva os dados de flash do jogo. |

Para obter a imagem original, use **LCD COLOURS OFF**, **LCD EFFECT OFF** e **SATURATION 100%**. Os ajustes de cor e tamanho são compartilhados entre DMC e PenC, separados dos Tamagotchi. Orientação, brilho, volume e indicadores de borda seguem os ajustes gerais. O modo AUTO usa azul-claro no DMC e verde-claro no PenC quando não há imagem. Use PNG ou BMP de 480 × 480 em `skins/TMGC COLOUR SHELLS/` ou `skins/<nome da ROM sem extensão>/shell.png`.

**GAME SPEED** começa em 1× a cada abertura. Acima de 1×, acelera a emulação inteira, silencia o áudio do jogo e depende da capacidade da placa. A conexão e o sensor de movimento recebem prioridade em 1×. Para testar o Debug nativo, deixe **GAME SPEED** em 1×.

**Prévias antigas** são renovadas ao abrir o jogo, deixar o Digimon aparecer em casa e salvar. O seletor usa a camada do personagem, com transparência. Se você entrar em Status ou em uma luta, ele conserva a última pose válida da mesma espécie. A captura em três segundos continua mostrando a tela inteira.

## Testes

Os [resultados no Linux](TESTES_DigiNOW2.txt) incluem os dois modos de evolução e as conexões simuladas. A compilação final no ESP-IDF e o teste de rádio em duas placas físicas continuam pendentes.

[Voltar ao README](../README.md) · [Código-fonte](https://github.com/Rurounik/TamaNest/tree/release-amoled-r26) · [Créditos](../NOTICE.md)
