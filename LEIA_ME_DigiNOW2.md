# TamaNest AMOLED 2.16 · R26 DigiNOW2

A versão `1.12.0-r45a26-diginow2` parte da DigiNOW1. O Debug Mode do próprio jogo fica disponível nas oito edições de Digimon Color e nas nove de Pendulum Color. Os dois comandos funcionam com o aparelho desconectado do USB, sem soldar jumper, reiniciar a ROM ou abrir o Quick Menu.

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
5. No PenC e no Xros Wars, ofereça uma refeição se o medidor de fome estiver vazio. Confira também o DP e as condições do personagem. Para o teste de JOGRES no PenC usei uma evolução adicional.

O relógio acelerado também afeta fome, sono e cuidados. Para adiantar apenas a próxima avaliação de evolução, use **GROWTM**. O jogo continua escolhendo a evolução e verificando as condições de cada fase. As alterações confirmadas pelo Debug podem ser salvas pelo jogo. **EXPORT SAVE** permite guardar uma cópia antes do teste.

## Conectar dois TamaNests

No DMC comum, selecione o quarto ícone e **ツウシン**. No PenC, escolha **BATTLE → CONNECT → DIGIMON**. Para ligar o Xros Wars a outras edições, escolha também **DIGIMON**. Quando aparecer **BATTLE** nos dois aparelhos, toque em **B** em um deles. Em uma sessão dedicada, escolha **PENDULUM** nos dois PenC ou **XROS** nos dois Xros Wars. Para JOGRES, selecione **JOGRES → CONNECT** nos dois PenC. Consulte [o guia de conexão](LEIA_ME_DigiNOW1.md) para o restante do fluxo.

## Quick Menu

Segure **C sozinho por dois segundos**.

| Item | Função |
| --- | --- |
| **DISPLAY** | Tamanho de 1× a 5×, LCD Colours, saturação de 50% a 200% e orientação dos botões. A partir de 2× há Grid, Matrix e Stripe com intensidade de 1× a 3×. |
| **BORDER** | Cor e imagem da moldura por ROM, corações de fome à esquerda e força à direita, relógio e bateria. Visível de 1× a 4×. Em 5× o jogo ocupa os 480 × 480 pixels. |
| **GAME** | Áudio por ROM, Game Speed e Clock Sync. Piezo continua como padrão. Clock Sync começa desligado e sincroniza a hora ao abrir o jogo ou ao ativar a opção quando o personagem está em casa. |
| **SCREENSHOT IN 3S** | Imagem integral do jogo, sem moldura, em BMP de 384 × 384 em `screenshots/`. A gravação espera uma conexão em curso terminar. |
| **SAVE NOW** e **SAVE AND EXIT** | Gravam a partida e atualizam a prévia do seletor. |
| **EXPORT SAVE** | Copia o estado do TamaNest para `exports/` em um arquivo separado com extensão `.sav`. |
| **RESTART ROM** | Reinicia a execução após confirmação e conserva os dados de flash do jogo. |

Para obter a imagem original, use **LCD COLOURS OFF**, **LCD EFFECT OFF** e **SATURATION 100%**. Os ajustes de cor e tamanho são compartilhados entre DMC e PenC, separados dos Tamagotchi. Orientação, brilho, volume e indicadores de borda seguem os ajustes gerais. O modo AUTO usa azul-claro no DMC e verde-claro no PenC quando não há imagem. Use PNG ou BMP de 480 × 480 em `skins/TMGC COLOUR SHELLS/` ou `skins/<nome da ROM sem extensão>/shell.png`.

**GAME SPEED** começa em 1× a cada abertura. Acima de 1×, acelera a emulação inteira, silencia o áudio do jogo e depende da capacidade da placa. A conexão e o sensor de movimento recebem prioridade em 1×. Para testar o Debug nativo, deixe **GAME SPEED** em 1×.

**Prévias antigas** são renovadas ao abrir o jogo, deixar o Digimon aparecer em casa e salvar. O seletor usa a camada do personagem, com transparência. Se você entrar em Status ou em uma luta, ele conserva a última pose válida da mesma espécie. A captura em três segundos continua mostrando a tela inteira.

## Instalação

Quem já usa a DigiNOW1 pode manter o microSD e as partidas como estão.

1. Extraia o pacote incremental na raiz do projeto AMOLED, sobrepondo os arquivos. Preserve o SDK e o diretório de build. O pacote de fontes completas é a alternativa para uma pasta nova.
2. Com uma placa conectada e o terminal serial fechado, execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. Em uma pasta nova, prepare o ambiente com `MULTIBOOT_BUILD.cmd`.
3. Confira **SETTINGS → UPDATE → R26 DIGINOW2**. Conecte a segunda placa e execute `MULTIBOOT_UPDATE_FAST.cmd` na mesma pasta.

As pastas continuam sendo `roms/DMC/` e `roms/PENC/`. Mantenha as ROMs internas em `bios/internal_rom_221017A.bin` e `bios/internal_rom_231024A.bin`, respectivamente. Use nomes de arquivo distintos para os dois Godzilla. A atualização preserva o formato de save, as partições e os scripts de gravação.

Os arquivos distribuídos contêm código-fonte e testes. A validação foi feita em Linux com as ROMs fornecidas. A compilação final no ESP-IDF e o teste físico nas placas continuam pendentes. Consulte [os resultados](TESTES_DigiNOW2.txt).
