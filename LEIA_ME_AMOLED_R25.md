# AMOLED 2.16 • ON/Meets R25

Use **1.12.0-r45a25 nos dois Nests**. A ROM continua escolhendo o tipo de conexão. O firmware identifica a porta usada pelo jogo, mesmo quando duas opções de menus diferentes têm o mesmo nome.

| O que o jogo aciona | Exemplos | Como a R25 conecta |
| --- | --- | --- |
| Infravermelho | Playdate, Item Trade, Travel, Connection → Download e Tama m!x nas edições compatíveis | ESP-NOW entre Nests |
| Módulo Bluetooth | App → Visit, App → Gift/Download, Online e aplicativos compatíveis como MyMeets e Mixing-Meets | Bluetooth LE do Nest |

O roteamento vale para toda a porta de infravermelho do ON/Meets. A disponibilidade das atividades, dos itens e de cada combinação de edições continua a cargo dos jogos. O Nest não emite infravermelho físico. As funções online ainda dependem do aplicativo e do serviço correspondente.

## Atualizar a R24

1. Feche o monitor serial. Extraia o **Incremental** sobre a raiz do projeto R24 em `C:\TamaNest_AMOLED216`, substituindo os arquivos. Verifique se `main\main.c` está na pasta habitual.
2. Mantenha `build-amoled216`, `.wavie-sdk`, `.wavie-tools`, `sdkconfig.amoled216` e `managed_components`. A primeira compilação pode reconfigurar o CMake por causa da versão e das unidades alteradas. O Ninja reutiliza os objetos válidos.
3. Conecte só o primeiro Nest. Execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd` e confira a versão em SETTINGS → UPDATE.
4. Troque de aparelho. Execute `MULTIBOOT_UPDATE_FAST.cmd` para usar a mesma compilação no segundo. Confira a versão nele também.

Os CMDs de atualização exigem a instalação AMOLED com partições OTA compatíveis. Gravam o aplicativo no slot inativo e os metadados de seleção, sem apagar os 16 MB. Mantenha as ROMs e os saves. Para compilar sem gravar use `MULTIBOOT_BUILD_INCREMENTAL.cmd`.

O pacote **Fontes** serve para uma pasta nova. Use `MULTIBOOT_BUILD.cmd` na primeira compilação. Os dois pacotes contêm código-fonte. Mantenha a pasta da LCD 1.54 separada.

## Conectar

- Em Playdate, chegue à tela de espera nos dois aparelhos e dê um toque curto em **B em apenas um deles**. A ROM que inicia determina o sentido da troca. Se os dois iniciarem juntos, saia da atividade nos dois e tente novamente.
- Em Item Trade e Travel, siga as opções complementares da ROM, como enviar e receber. Na conexão com M!X, use a opção Tama m!x quando disponível e a atividade correspondente no M!X.
- Para usar o celular, entre em App ou Online como de costume. Não há menu de rádio, pareamento entre Nests ou botão para definir o anfitrião.

O ESP-NOW usa o canal 6 sem roteador. A descoberta é automática, sem criptografia. Teste com dois Nests de confiança e longe de outras sessões ativas. O firmware encerra a sessão ao concluir a troca e dá prioridade ao Bluetooth quando o jogo pede o módulo do App.

## Conferência pelo log de um aparelho

| Marcador | Significado |
| --- | --- |
| `NestNOW` e `R25 \| native IR requested` | A ROM abriu a comunicação entre aparelhos. |
| `ESP-NOW ready` e `peer ready` | Rádio pronto e outro Nest encontrado. |
| `UART closed` | Contadores de transmissão, recepção, esperas e perdas da porta emulada. |
| `MyMeets TMGC_meets` | Serviço Bluetooth do App. |

## Limites do teste

O patinete (Scooter) foi entregue entre jogos da mesma edição. Entre Fantasy Meets English e Wonder Garden a troca falhou nos dois sentidos, mesmo com todos os bytes entregues. A R24 com Bluetooth também falhou nesse cenário. Outros itens podem ter resultados diferentes.

Os testes usam ROMs emuladas em Linux e rádios simulados. Ainda falta validar o firmware nos ESP32-S3 e com o celular. Veja [TESTES_R25.txt](TESTES_R25.txt).
