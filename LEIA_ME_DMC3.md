# TamaNest R45 AMOLED 2.16 · R26 DMC3

A DMC3 ajusta o som das oito edições e reduz o trabalho do processador e do painel. A versão é `1.12.0-r45a26-dmc3`. O pacote traz o código para compilar com ESP-IDF 6.1 pelos mesmos scripts do projeto. A etapa de compilação e gravação na Waveshare ESP32-S3-Touch-AMOLED-2.16 ainda precisa de validação física.

## Atualizar a DMC2

1. Feche o monitor serial e extraia **Rurounik_R45_AMOLED216_R26_DMC3_Incremental.zip** na raiz da pasta que compilou a DMC2. Aceite substituir os arquivos correspondentes. Mantenha a pasta do SDK, o cache de compilação e o microSD.
2. Conecte a placa por USB e execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. Confira **R26 + DMC3 MODIFIED** em **ABOUT & CREDITS**.
3. Entre em **COLOUR TMGC → DIGIMON COLOR** e selecione a mesma ROM que já usava. O cartão segue com a BIOS em `bios/internal_rom_221017A.bin`, imagens em `roms/DMC/` e partidas em `saves/`. Mantenha o nome da ROM para que o launcher encontre o save.
4. Segure **C sozinho por 2 segundos** e confira **AUDIO → PIEZO**. A DMC3 preserva sua escolha anterior por ROM, inclusive ORIGINAL, FILTERED e ENHANCED. Use A para navegar, B para confirmar e C para voltar.

Para uma pasta nova, extraia **Rurounik_R45_AMOLED216_R26_DMC3_Fontes.zip** e use `MULTIBOOT_BUILD.cmd` para preparar o projeto. O Incremental também cobre R25, R26 e DMC1 do AMOLED. Os scripts CMD e as partições permanecem iguais. Os pacotes de código não incluem BIOS, ROMs, gravações ou partidas pessoais.

## O que ouvir

As duas gravações deram origem a curvas de resposta por frequência. O áudio é sintetizado em tempo real a partir da saída do jogo. O ajuste corrige o bip de menu de 987 Hz para cerca de 3.948 Hz. Os dois perfis têm intensidades diferentes para o tom fundamental e para os harmônicos. O gerador reaproveita a forma de onda enquanto a nota e o perfil permanecem iguais. O volume geral continua no controle do TamaNest.

| Edição | Perfil em PIEZO |
| --- | --- |
| V1, V2, V3, V4, V5, Godzilla e Monster Hunter | Digimon Color da primeira gravação |
| Xros Wars | Seleção automática por sequência entre Digimon Color e PenC da segunda gravação |

O mapeamento do Xros Wars foi inferido das melodias e durações. As sequências 3 a 8, 10, 24 e 25 coincidem com melodias da V1. A abertura 2 usa DMC. O bip curto de 55,5 ms e as demais sequências usam PenC. As pausas da sequência 15 foram conferidas em dois trechos do segundo áudio. As notas graves fora das gravações usam uma aproximação. O perfil PenC ficou separado no código para a futura integração dos Pendulum Color. O launcher continua aceitando as oito imagens DMC conhecidas.

## O que testar na placa

- Na V1, compare o bip de menu com a primeira gravação. Abra e feche o relógio com B. Repita a rolagem dos disparos com o som ligado.
- No Xros Wars, confira o bip curto dos botões, a melodia de nascimento e os efeitos do minigame. O timbre acompanha cada sequência.
- Verifique **DISPLAY → SIZE → 5X FULL** com **LCD EFFECT → OFF** e com o efeito que costuma usar. As opções de escala e intensidade da DMC2 foram mantidas.
- Para conferir a fluidez no aparelho, compare `guest` e `real` nas linhas `[DMC]` do log USB. Os campos `max_step`, `max_lag` e `max_draw` registram os maiores tempos em microssegundos. O campo `dma` mostra quantos buffers de transferência estavam ativos.

Veja [as medições e os comandos de teste](TESTES_DMC3.txt), o [guia dos controles](LEIA_ME_DMC2.md) e a [origem do núcleo](components/dmc/ORIGIN.md).
