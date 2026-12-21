# TamaNest R45 AMOLED 2.16 · R26 DMC2

Versão de teste `1.12.0-r45a26-dmc2` para a Waveshare ESP32-S3-Touch-AMOLED-2.16. Esta atualização mantém as oito edições da DMC1. Os pacotes trazem código-fonte e testes. A compilação para o ESP32-S3 usa ESP-IDF 6.1 e os scripts do projeto.

## Atualizar a DMC1

1. Feche o monitor serial. Extraia **Rurounik_R45_AMOLED216_R26_DMC2_Incremental.zip** sobre a pasta de projeto que já compilou a DMC1. Aceite a substituição dos arquivos correspondentes. Mantenha o SDK, o cache de build e o microSD.
2. Conecte a placa e execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. O script compila antes de iniciar a atualização. Use a instalação OTA existente.
3. Confira **R26 + DMC2 MODIFIED** em **ABOUT & CREDITS**. Abra o jogo em **COLOUR TMGC → DIGIMON COLOR**. Uma edição sozinha pode aparecer diretamente na lista.
4. Para retomar a partida, mantenha os mesmos nomes de arquivo e use a entrada habitual. O estado continua em `saves/<nome da ROM>.sav`. A atualização preserva o formato da DMC1.

Quem usa uma pasta nova pode extrair apenas o ZIP **Fontes** e executar `MULTIBOOT_BUILD.cmd` para preparar a compilação. O Incremental também inclui as alterações acumuladas desde as versões R25 e R26 do AMOLED. As partições e os scripts CMD permanecem iguais aos da DMC1.

## Controles durante o jogo

Segure **C sozinho por 2 segundos**. Use **A** para navegar, **B** para confirmar e **C** para voltar.

| Quick Menu | Ajuste |
| --- | --- |
| AUDIO | PIEZO por padrão, com ORIGINAL, FILTERED e ENHANCED disponíveis |
| DISPLAY → SIZE | 1X nativo, 2X, 3X, 4X ou 5X em tela cheia |
| DISPLAY → LCD EFFECT | OFF, GRID, MATRIX ou STRIPE |
| DISPLAY → INTENSITY | Cada toque em B alterna entre 1X, 2X e 3X |
| SAVE NOW | Salva e volta ao jogo |
| RESTART ROM | Reinicia o aparelho virtual e mantém a memória gravada pelo jogo |
| SAVE AND EXIT | Salva e volta à lista |

**Para uma tela limpa em tamanho máximo**, escolha **SIZE → 5X FULL** e **LCD EFFECT → OFF**. OFF envia as cores originais RGB565 sem a grade, a máscara, a tonalidade LCD ou a alteração de saturação do launcher. Em 1X nativo, cada ponto da ROM ocupa um pixel físico e o menu oculta os filtros. INTENSITY aparece quando um efeito está ativo.

O DMC parte do tamanho 4X ou 5X e das preferências visuais do launcher. Cada ajuste modificado passa a valer para todas as edições do DMC. Os outros aparelhos mantêm as próprias configurações. A DMC2 inicia com PIEZO mesmo após testes de outros modos na DMC1. O menu AUDIO guarda as escolhas posteriores por nome de ROM. O sistema de áudio usa o filtro e a fila de eventos do TamaNest com latência de referência de 32 ms.

## Desempenho e eclosão

- Na V1 à V5, o núcleo usa a tabela de sprites da própria edição para montar e movimentar os elementos. A rolagem com imagens espelhadas e as faixas da tela do relógio ganharam rotinas diretas. O temporizador do jogo continua controlando a ação.
- O AMOLED recebe apenas o retângulo alterado. A composição reaproveita as linhas repetidas da escala inteira. Quando há memória interna, dois buffers permitem sobrepor a composição e a transferência. Se o envio falhar, o firmware repete o quadro inteiro com um buffer.
- O Xros Wars obtém da própria ROM os índices das duas sequências do ovo. A tabela em RAM que a BIOS 221017A deixava vazia passa a ser inicializada também ao carregar estados antigos. Um estado da DMC1 salvo durante a incubação conserva a imagem gravada até o jogo redesenhar o ovo. Um personagem que já nasceu continua na fase atual.

## Cartão e diagnóstico

A BIOS continua em `bios/internal_rom_221017A.bin` e os arquivos de 8 MiB em `roms/DMC/`. O núcleo abre as imagens do cartão em modo de leitura. O pacote de código não inclui ROMs. As edições verificadas são V1 a V5, Godzilla, Monster Hunter e Xros Wars. Pendulum Color e batalhas externas seguem fora da cobertura.

Para conferir o desempenho físico, abra a V1, use B na tela principal para entrar e sair do relógio, e repita o treino com a rolagem dos disparos. No log USB, procure as linhas `[DMC]`. Durante o uso, o firmware registra intervalos de aproximadamente 10 segundos.

| Campo | Leitura |
| --- | --- |
| guest / real | Tempo emulado e tempo de referência em ms. Os valores devem ficar próximos |
| max_step / max_lag | Maior duração de uma etapa de emulação e maior intervalo acumulado, em µs |
| updates | Quantidade de envios com mudanças de imagem no intervalo |
| max_draw | Maior tempo de composição e envio, em µs. Inclui redesenhos completos |
| dma | Quantidade de buffers internos ativos, 1 ou 2 |

Os números de computador e os limites de validação estão em [TESTES_DMC2.txt](TESTES_DMC2.txt). Consulte o [guia DMC1](LEIA_ME_DMC1.md) para a configuração inicial das ROMs, e a [origem do núcleo](components/dmc/ORIGIN.md) para créditos e licenças.
