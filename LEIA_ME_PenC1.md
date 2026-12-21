# TamaNest R45 AMOLED 2.16 · R26 DMC3 + PenC1

Versão de teste `1.12.0-r45a26-dmc3-penc1`. O Pendulum Color ganhou um grupo próprio em **COLOUR TMGC → PENDULUM COLOR**. Se houver uma única imagem, ela aparece diretamente na lista.

## Atualização da DMC3

1. Feche o monitor serial. Extraia **Rurounik_R45_AMOLED216_R26_DMC3_PenC1_Incremental.zip** na raiz do projeto que compilou a DMC3. Aceite a substituição dos fontes. Conserve o SDK, o cache e as configurações da placa.
2. Extraia **PenC1_microSD_Privado.zip** na raiz do microSD. Mescle as pastas. Conserve a BIOS do DMC e a pasta de saves. Se você já tiver arquivos pessoais com os mesmos nomes, preserve os seus.
3. Com a placa conectada por USB, execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. Confira **R26 DMC3 PENC1** em **UPDATE** e **R26 + PENC1 MODIFIED** nos créditos. Não é preciso apagar a flash.
4. Abra **COLOUR TMGC → PENDULUM COLOR** e escolha uma edição. O teste mais curto começa em **1 NATURE SPIRITS**. Aperte B na abertura, ajuste a hora e finalize com C.

Para uma pasta nova, extraia **Rurounik_R45_AMOLED216_R26_DMC3_PenC1_Fontes.zip** e execute `MULTIBOOT_BUILD.cmd` para preparar o ESP-IDF 6.1 e compilar. Os dois pacotes de código usam os scripts e as partições da DMC3. Somente o pacote privado contém os arquivos do cartão.

## Cartão

| Família | Pasta de jogos | ROM interna |
| --- | --- | --- |
| Pendulum Color | `roms/PENC/` | `bios/internal_rom_231024A.bin` |
| Digimon Color | `roms/DMC/` | `bios/internal_rom_221017A.bin` |

O launcher identifica a edição pelo conteúdo e escolhe a BIOS de 64 KiB. O núcleo confere os 8 MiB de cada imagem antes de iniciar. Os jogos abrem em modo de leitura. A memória gravável do brinquedo fica dentro do estado do TamaNest em `saves/`. Mantenha nomes de arquivos distintos, inclusive para as duas versões de Godzilla. Renomear um arquivo muda a chave da partida e a preferência de áudio.

| Edição enviada | Fluxo ao iniciar pela primeira vez |
| --- | --- |
| 0 Virus Busters | Ajuste da hora |
| 1 Nature Spirits | Ajuste da hora |
| 2 Deep Savers | Ajuste da hora |
| 3 Nightmare Soldiers | LOAD ou RESET |
| 4 Wind Guardians | Ajuste da hora |
| 5 Metal Empire | Ajuste da hora |
| 6 Saiyu Warriors | LOAD ou RESET |
| 7 Toho Braves | LOAD ou RESET |
| Godzilla | Ajuste da hora |

**LOAD** carrega o estado que veio na imagem. Na Nightmare Soldiers recebida, aparece uma lápide após ajustar a hora. **RESET** inicia uma partida nova dentro do jogo e descarta o progresso emulado anterior. Para começar com o ovo, escolha RESET apenas se quiser recomeçar. O comando **RESTART ROM** do menu do TamaNest reinicia a CPU e mantém a memória gravável emulada.

As três imagens `spi_cleaned_231107A` também são aceitas. A primeira coincide com Nature Spirits. A segunda e a terceira só diferem das edições 2 e 3 nos últimos 16 KiB de dados graváveis. O pacote do cartão mantém as nove imagens da coleção, uma por edição.

## Como jogar

- Use os botões A, B e C normalmente. Segure **C sozinho por 2 segundos** para abrir o menu rápido.
- Durante **COUNT!**, mova o aparelho com pulsos curtos. O acelerômetro QMI8658 liga quando o programa habilita o pêndulo. O jogo também pede o sensor na fase de ovo. O filtro descarta os primeiros instantes após ligar e os impactos dos botões.
- Para jogar sem movimento, pressione **A+B+C juntos** e solte os três a cada pulso. O atalho atua quando o jogo escuta o sensor. Manter o conjunto pressionado conta uma vez. O próprio jogo determina quais pulsos aceita.
- **AUDIO → PIEZO** usa o perfil PenC da segunda gravação em todas as nove edições. O jogo conserva o controle de mudo e os dois níveis sonoros. O nível baixo usa metade da amplitude como aproximação. O controle **SOUND** ajusta o volume geral.
- **DISPLAY** mantém tamanho de 1× a 5×, tela limpa com **LCD EFFECT → OFF**, GRID, MATRIX, STRIPE e intensidade de 1× a 3×. Em 1× a tela é nativa. DMC e PenC compartilham os ajustes de tela e guardam o modo de áudio por arquivo.
- **SAVE NOW** salva sem encerrar. **SAVE AND EXIT** guarda a partida e a miniatura. O salvamento periódico continua a cada 60 segundos de sessão. O relógio do jogo avança com a tela apagada enquanto a sessão roda.

## Escopo do teste

As nove edições passaram pelo teste de abertura, ovo, nascimento, treino, repouso, relógio e retomada no Linux. O Godzilla usa uma adaptação experimental das chamadas para a BIOS 231024A e dos identificadores do ovo. As edições 6 e 7 têm endereços próprios para o sensor. O código mantém o processamento de tempo, crescimento e pontuação nas ROMs. Conexões entre brinquedos ainda não estão implementadas. Não houve teste de todas as evoluções.

Na placa, vale conferir a sensibilidade do sensor primeiro em Nature Spirits e depois no Godzilla. Compare o treino parado com cinco movimentos bem separados e repita usando A+B+C. Confira o som nos dois níveis, a rolagem no treino e a retomada depois de salvar. A compilação ESP-IDF e os testes físicos na Waveshare ainda estão pendentes. Os resultados reproduzíveis estão em [TESTES_PenC1.txt](TESTES_PenC1.txt).
