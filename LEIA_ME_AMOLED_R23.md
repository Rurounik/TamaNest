# R23 • M!X entre dois TamaNests AMOLED 2.16

Use a versão **1.12.0-r45a23 nos dois aparelhos**. O ESP-NOW liga automaticamente na atividade de conexão do M!X. O botão B passa à ROM pela mesma fila dos botões de jogo. Não é preciso segurar B, abrir menu no Nest, conectar ao roteador ou parear os aparelhos.

## Instalação sobre a R22

1. Feche o monitor serial e extraia o pacote **Incremental** diretamente em `C:\TamaNest_AMOLED216`. Substitua os arquivos com o mesmo nome. Confira se `main\mix_air.c` e `main\mix_now.c` ficaram ao lado de `main\main.c`.
2. Preserve `build-amoled216`, `.wavie-sdk`, `.wavie-tools`, `managed_components` e `sdkconfig.amoled216`. A nova versão inclui dois arquivos C. A primeira compilação pode reconfigurar o CMake e o Ninja reaproveita os objetos válidos.
3. Conecte apenas o primeiro Nest por USB e rode `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. Verifique a versão em SETTINGS → UPDATE.
4. Troque o aparelho conectado e rode `MULTIBOOT_UPDATE_FAST.cmd` para gravar o mesmo aplicativo no segundo. Verifique a versão nele também.

Os comandos FAST pressupõem o esquema OTA compatível da AMOLED. Eles gravam o aplicativo na partição inativa e atualizam a seleção de inicialização. Se a verificação de placa ou partições falhar, pare e confira o erro. Mantenha a flash e o microSD com os saves existentes. Para apenas compilar use `MULTIBOOT_BUILD_INCREMENTAL.cmd`.

O pacote **Fontes** é uma alternativa completa para uma pasta separada. Comece com `MULTIBOOT_BUILD.cmd` em uma pasta nova. Os dois pacotes contêm código-fonte e testes. As ROMs e o aplicativo compilado ficam por conta da instalação local.

## Primeiro teste com Playdate

1. Abra o M!X nos dois Nests. Escolha Playdate no menu de conexão do próprio jogo em cada um.
2. Quando os corações aparecerem nos dois, **dê um toque curto no B de apenas um Nest**. Pode ser qualquer um. Deixe o segundo esperando.
3. Observe a resposta ao toque, o som curto e o fim da troca. Repita iniciando pelo outro aparelho.

Se ambos confirmarem ao mesmo tempo, as duas ROMs podem tentar iniciar a troca. Nesse caso, saia da atividade nos dois e entre de novo. Em opções com papéis específicos, siga as escolhas complementares do jogo. Para o convite da Gift, selecione Item Trade → Receive no outro aparelho.

## Alcance da mudança

A R23 substitui a comunicação Bluetooth entre dois M!X por ESP-NOW. O rádio usa Wi-Fi de 2,4 GHz no canal 6 sem associação a uma rede. A descoberta é automática e o tráfego entre os Nests é enviado sem criptografia. Use dois aparelhos de confiança e mantenha outras sessões de M!X fechadas nas proximidades. A identificação da sessão evita que pacotes antigos entrem na fila de uma nova troca. Ela não autentica o outro dispositivo.

O M!X da R23 não se comunica por esse caminho com a R22, o ON/Meets, o celular nem um aparelho original por infravermelho. O Bluetooth do ON/Meets e do 4U/4U+ continua ativo nas respectivas funções. Foram mantidos o áudio do M!X e a exibição do Wonder Garden da R22.

## Leitura do log de um aparelho

Procure `MIX R23 | UART open` e as linhas com a marca `MixNOW`. Uma única captura já ajuda. Os tempos em milissegundos contam desde a entrada da tarefa do rádio, não desde o toque no botão.

| Registro | Interpretação |
| --- | --- |
| `ESP-NOW start` | Tentativa e disponibilidade de RAM interna. |
| `ESP-NOW start failed` | Etapa e erro do driver. O sistema tenta iniciar mais uma vez se a sessão continuar aberta. |
| `ESP-NOW ready` | A estação local iniciou no canal 6. |
| `peer ready` | O outro aparelho respondeu ao protocolo de descoberta. |
| `bytes TX` e `RX` | Bytes confirmados pelo outro lado e recebidos na fila local. |
| `repeats`, `duplicates`, `dropped`, `failed`, `errors`, `rejected` | Reenvios, duplicatas, fila de entrada cheia, falhas de transmissão, erros ao enviar e pacotes recusados. |
| `ESP-NOW off` e `UART closed` | A tarefa do rádio e a sessão do jogo terminaram. |

A conferência em PC está em [TESTES_R23.txt](TESTES_R23.txt). Ainda é necessário medir a inicialização real do Wi-Fi, o áudio, a resposta ao toque e a troca entre dois ESP32-S3.
