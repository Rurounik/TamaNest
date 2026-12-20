# TamaNest AMOLED 2.16 — R45 R06 (NestIR: controller budget)

Firmware `1.12.0-r45a6`. Atualização incremental sobre R05.

## Evidência física R05 — Fantasy Meets English

Log fornecido pelo proprietário, COM13, 19/12/2026:
- 173 inícios de scan bem-sucedidos;
- 170 falhas de anúncio `Standalone advertising (519)`;
- 0 anúncios bem-sucedidos, 0 peers encontrados, 0 conexões GAP;
- 14 inícios UART enfileirados pela ROM, portanto a detecção da operação nativa já chegou ao UART;
- 5 sessões expiradas com zero bytes entregues.

O código 519 é 0x207, o erro HCI 0x07 na faixa NimBLE: capacidade de memória do controlador excedida. Não se trata de incompatibilidade específica de Playdate, Item Trade ou Travel nessa etapa. Em R04, o anúncio inicial funcionou e o scan falhou; em R05, o scan inicial funcionou e o anúncio falhou. Esse comportamento é coerente com o orçamento demasiado limitado de duas atividades no controlador. A quantidade exata de recursos reservados internamente pelo controlador fechado não foi medida; a hipótese precisa de confirmação física.

## Correção R06

A configuração pública do controlador ESP32-S3 no ESP-IDF v6.1 aceita de
1 a 10 atividades, com padrão 6. Cada uma custa cerca de 828 bytes.
O SDK usado pelo projeto cria uma configuração local na inicialização do
controlador. A R06 ajusta `ble_max_act` para pelo menos 6 **apenas durante
a chamada síncrona de inicialização do NestIR**. Usa a opção GNU ld
`--wrap=esp_bt_controller_init` em uma unidade do projeto. A implementação
original do SDK recebe a estrutura, com os demais campos intactos, e
continua sendo responsável pela inicialização/limpeza. O escopo é
encerrado mesmo se a inicialização falhar. O build verifica presença do
wrapper no mapa/link e o firmware verifica se o controlador aceitou
a chamada. Não modifica fontes rastreadas do SDK.

O `sdkconfig.defaults` permanece byte a byte igual ao R05, inclusive
`CONFIG_BT_CTRL_BLE_MAX_ACT=2`. A capacidade 6 é solicitada em tempo de
execução exclusivamente para Nest-to-Nest, enquanto MyMeets/MixingMeets,
4U, 4U Plus e demais chamadas do controlador mantêm o orçamento original.
O host continua limitado a uma conexão GATT. O custo estimado adicional
de quatro atividades é ~3312 bytes de RAM durante a sessão peer; o
preflight de RAM interna byte-addressable e a condição de empréstimo do
tradutor foram ajustados somente para esse modo.

Preservados da R05: scan/anúncio alternados; transporte UART bruto
bidirecional; seleção nativa na ROM; timeout inicial limitado;
nenhum menu adicional; sem ativação manual; sem alteração de ROMs/saves.
Não há novo serviço MyMeets nem mudança nos outros núcleos.

## Teste esperado na placa

Instale R06 em **ambos** os dispositivos. Entre no menu original da
Fantasy Meets English nos dois, selecione a operação Playdate, depois
Item Trade e Travel, e as demais conexões autorizadas pelas ROMs.
O log serial de cada unidade deve conter:

```
NestIR: R06 peer RAM preflight (free ... largest ...)
NestIR: R06 peer controller activities: 2 -> 6 (1 GATT connection)
NestIR: Native connection: alternating scan and advertising (R06)
NestIR: Discovery slot: scan
NestIR: Discovery slot: advertise
NestIR: Peer found, connecting (...)
NestIR: GAP connected, establishing UART channel
NestIR: Peer channel ready (central/peripheral), native UART
```

Após a sessão, a R06 inclui contadores de scan/anúncio bem-sucedidos/erros
e bytes enviados/recebidos. Caso ainda dê 519, envie os logs dos dois
Nests, em especial a linha `R06 peer controller activities` e o resumo
de discovery. Caso a mensagem `R06 controller budget hook not applied`
apareça, envie a saída de compilação e o link/map — a R06 para aquela
sessão em vez de repetir silenciosamente o budget insuficiente.

## Build

Extraia o patch incremental dentro de `C:\TamaNest_AMOLED216` R05;
preserve a pasta build-amoled216, .wavie-sdk, .wavie-tools, sdkconfig e
managed_components. Execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd` em um
aparelho por vez. O cache do SDK é preservado; a mudança de versão e da
opção de link dispara reconfigure e relink normais. Não há fullclean ou
gravação integral de 16 MB. OTA grava app inativo e seletor após validar.

O diagnóstico antigo TN4U_R08 informa o BIN de outro caminho/cache; a
identidade serial R05 é o indicador relevante nesta captura. Na R06,
use os marcadores seriais acima.

## Validação e fontes de referência

A implementação do controlador no commit exato do ESP-IDF foi conferida
nos arquivos oficiais:
- https://github.com/espressif/esp-idf/blob/fff9895c82d744c7237be8847347bdd1b07c6643/components/bt/controller/esp32c3/bt.c#L1806-L1834
- https://github.com/espressif/esp-idf/blob/fff9895c82d744c7237be8847347bdd1b07c6643/components/bt/include/esp32c3/include/esp_bt.h#L430-L435
- https://docs.espressif.com/projects/esp-idf/en/release-v6.1/esp32s3/api-reference/kconfig-reference.html
- https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/ble/ble-multiconnection-guide.html

Teste host do wrapper em objetos separados e link GNU real: verifica
capacidade 2->6 no peer, 2->2 nos demais, preservação dos outros campos,
capacidade maior preservada e limpeza de escopo em erro. O par de links
é executado em simulação, inclusive modelo de reserva persistente
compatível com a falha R05 e a capacidade ampliada. Isso NÃO executa
o controlador Espressif nem a ROM. A toolchain XTENSA e as duas placas
não estão disponíveis aqui; não foi gerado BIN e não afirmo que as
operações Playdate, Item Trade, Travel ou casamento já passaram em
hardware. Teste também MyMeets e 4U como regressão física.
