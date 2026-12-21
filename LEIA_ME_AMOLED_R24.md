# TamaNest AMOLED 2.16 • M!X R24

A versão desta revisão é **1.12.0-r45a24**. Use a mesma versão nos dois aparelhos.

## Atualização a partir da R23

1. Feche o monitor serial. Extraia o pacote **Incremental** em `C:\TamaNest_AMOLED216`, substituindo os arquivos da R23. Confira se `main\main.c` está na pasta habitual do projeto.
2. Preserve `build-amoled216`, `.wavie-sdk`, `.wavie-tools`, `sdkconfig.amoled216` e `managed_components`. O CMake pode reconfigurar a versão e o Ninja pode reaproveitar os objetos válidos.
3. Conecte apenas o primeiro aparelho e execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. Confira a versão em SETTINGS → UPDATE.
4. Desconecte o primeiro e conecte o segundo. Execute `MULTIBOOT_UPDATE_FAST.cmd` e confira a mesma versão nele.

Os comandos FAST pressupõem a instalação AMOLED com o mapa de partições OTA compatível. Eles gravam o aplicativo no slot inativo e os metadados de seleção. Mantenha as ROMs e os saves. Não é preciso apagar os 16 MB. Para compilar sem gravar, use `MULTIBOOT_BUILD_INCREMENTAL.cmd`.

O pacote **Fontes** é a alternativa para quem prefere começar em outra pasta. A primeira compilação nele usa `MULTIBOOT_BUILD.cmd`. Escolha um dos dois pacotes. Ambos são de código-fonte.

## Como testar o M!X 20th Anniversary

Abra Playdate nos dois jogos. Aguarde a tela dos corações em ambos e **toque B em apenas um Nest**. O outro fica esperando. Repita invertendo o aparelho que inicia. Se os dois confirmarem juntos, as duas ROMs podem tentar iniciar a sessão. Nesse caso, saia da atividade nos dois e entre de novo.

Para as atividades com escolhas diferentes em cada lado, siga o fluxo da ROM. O convite da Gift usa Item Trade → Receive no segundo Nest.

A comunicação entre M!X usa ESP-NOW no canal 6 sem roteador, celular ou menu adicional. O transporte é automático e sem criptografia. Use dois aparelhos de confiança e mantenha outras sessões M!X afastadas. Esta revisão não implementa trocas entre M!X e ON/Meets, telefone ou infravermelho físico. O Bluetooth do ON/Meets e do 4U/4U+ continua nos modos correspondentes.

## O que mudou

Na captura da R23, a descoberta levou 129 e 126 ms. As tentativas pararam com 856 e 245 bytes, em sentidos opostos. O teste de carga com o núcleo anterior reproduziu esse ponto. A ROM receptora estava desenhando a tela diretamente no LCD enquanto o outro jogo repetia a solicitação.

- A R24 reconhece a rotina desse desenho nas seis edições testadas e usa o compositor acelerado do M!X. Se a rotina for desconhecida, o emulador mantém a interpretação normal.
- Enquanto a porta de comunicação da ROM está aberta, a recuperação de atraso da emulação tem limite de 4 ms. O relógio do pet continua contando.
- Durante uma troca já em andamento, um bloco de pelo menos 64 bytes confirmado pelo transporte pode exigir processamento demorado. Após 120 ms sem resposta, a R24 reduz temporariamente o avanço do temporizador de comunicação enquanto o parceiro permanece ativo. A primeira resposta restabelece a cadência normal. A proteção também termina se o rádio perder contato por 900 ms ou se a espera total alcançar 5,8 s. Esse limite não é uma espera aplicada ao botão B.
- Os botões seguem direto para a fila do jogo. O código que produz áudio e o desenho do Wonder Garden continuam como na R23.

## Se houver falha

Uma captura serial de apenas um Nest é útil. Comece antes de entrar na tela de corações e continue até aparecer `UART closed`. Procure as linhas `MIX R24` e `MixNOW`.

| Linha | O que indica |
| --- | --- |
| `ESP-NOW ready` e `peer ready` | Início do rádio e descoberta do segundo aparelho. |
| `bytes TX` e `RX` | Dados confirmados no outro Nest e recebidos na fila local. |
| `extended replies` | Quantas respostas demoradas receberam tempo adicional. |
| `direct pixels` | Quantos pixels da rotina de conexão usaram a aceleração. |
| `peak lag` | Maior atraso observado em microssegundos antes do limite de recuperação. |

Os números e limites dos testes estão em [TESTES_R24.txt](TESTES_R24.txt). A confirmação física ainda depende dos dois ESP32-S3.
