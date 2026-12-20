# TamaNest AMOLED 2.16 — R45 R05 (ON/Meets Native BLE recovery)

Versão do firmware: `1.12.0-r45a5`. Atualização incremental sobre R04. O
escopo é a placa AMOLED 2.16 e o transporte de conexão nativa ON/Meets; não
há novo menu, opção de ligar/desligar, patch de ROM, alteração de save ou
mudança nos outros núcleos. As instruções de build e OTA da R04 continuam
em `LEIA_ME_AMOLED_R04.md`; substitua a versão pela R05.

## Causa observada na Fantasy Meets

O log real do teste R04 fornecido pelo usuário mostrou repetidamente
`NestIR: peer scan (519)`, seguido de `Closed: UART sent 0 received 0`.
O ESP já tinha iniciado BLE e anunciado a identidade, mas a operação de
scan simultânea falhou antes da comunicação com outro Nest. A repetição
de start/stop também devolvia e retirava repetidamente os blocos de RAM
do tradutor e fazia o relógio do emulador ficar para trás.

## Correção

- Anúncio conectável e busca passiva alternados em janelas finitas,
  com jitter por identidade/tempo. Nunca solicita scan e anúncio
  simultaneamente. Quem está buscando conecta a quem está anunciando;
  o papel BLE é independente do papel do pet na operação.
- Falha de início de scan/anúncio/GAP não destrói a sessão imediatamente:
  tenta a próxima janela no mesmo controlador, com atraso e timeout
  global de 30 s. Falhas do canal GATT já conectado encerram a sessão.
- Mantém a identificação automática da conexão nativa e acrescenta
  detecção de reativação do receptor UART (inclusive quando o bit RX
  fica ligado entre duas leituras pela plataforma).
- A primeira transmissão UART real pode aguardar o estabelecimento
  do canal por até 5,5 s, sem consumir o timeout de jogo durante esse
  intervalo. Não pausa o usuário na seleção de menu e não acelera
  o jogo para compensar essa espera. Bytes iniciais ficam na fila
  por até 6 s; lixo expirado não é enviado como uma nova conexão.
- Canal bidirecional confirmado, os bytes são entregues em ordem ao
  UART emulado quando RX habilitado, na velocidade de linha do guest.
  As operações e regras de compatibilidade são da própria ROM.
- O aplicativo MyMeets/MixingMeets mantém o seu serviço BLE original
  (FFF0), separado do serviço NestIR. A sessão volta a liberar RAM.
- Nenhuma alteração no sdkconfig.defaults ou schema/roles em relação
  à R04. O número de versão provoca reconfiguração; não há limpeza
  intencional do cache nem mudança de flags do SDK.

## Escopo a validar em ambos os aparelhos

Instale R05 nos **dois** Nests AMOLED 2.16, carregue Fantasy Meets
compatível nos dois e use o menu de conexão original. Para cada teste,
selecione a mesma operação e os papéis nativos solicitados pelo jogo:
Playdate, Item Trade, Travel e casamento/proposta (se disponível nas
ROMs e condições do pet), além das demais conexões de pet suportadas pelo
UART IR do ON/Meets. Repita depois de cancelar e depois de concluir uma
operação, sem reiniciar. Teste separadamente também MyMeets/MixingMeets.
Não há compatibilidade com o infravermelho físico de um Tamagotchi
original: esta implementação é BLE Nest-to-Nest.

Log esperado: `alternating scan and advertising (R05)`,
`Discovery slot: scan`, `Discovery slot: advertise`,
`Peer found, connecting` (num lado), `GAP connected`,
`Peer channel ready (central/peripheral), native UART`.
Após uma operação concluída e a janela de saída, o fechamento deve
mostrar bytes UART transmitidos/recebidos. Se aparecer
`Standalone scan (519)` mesmo sem anúncio concorrente, envie o log
dos dois dispositivos: distinguirá uma restrição do controlador de
um erro na comunicação GATT ou protocolo da ROM.

### Windows — update sobre R04

Extraia o ZIP incremental diretamente na pasta
`C:\TamaNest_AMOLED216`, substituindo os arquivos correspondentes.
Preserve `build-amoled216`, `.wavie-sdk`, `.wavie-tools`,
`managed_components` e `sdkconfig.amoled216`.
Execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd` com um aparelho conectado
por vez. O atualizador existente grava só o app no slot OTA inativo e
a seleção OTA após validar, não apaga os 16 MB; SD/NVS preservados.
A versão antiga no segundo aparelho NÃO serve para testar a correção.

### Limites de validação

Os testes host executam o bridge C real com NimBLE simulado, incluindo
dois endpoints independentes e a restrição reproduzindo 519, fluxo de
bytes, transição de papéis, timeout e teardown. Estes testes não
executam a ROM Fantasy Meets nem comprovam Playdate, Item Trade,
Travel ou casamento em hardware. A toolchain ESP-IDF/XTENSA e os
dois aparelhos físicos não estão disponíveis neste ambiente; compile
e valide no seu Windows. Nenhum BIN pré-compilado foi incluído.
