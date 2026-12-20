# TamaNest AMOLED 2.16 — R45 R08 (ON/Meets Virtual UART)
Firmware `1.12.0-r45a8`. Patch incremental sobre R07. Instalar nos dois Nests.

## O log físico R07 mostrou
- DLE solicitado com retorno 0, MTU negociado 247, capacidade de 244 bytes.
- 47 amostras de transferência. Últimos contadores: 140.870 TX e 47.325 RX, filas vazias. Maior pacote efetivo 93 bytes em ambas as direções. Maior ocupação observada nas amostras: 115 TX e 160 RX (não é o pico absoluto entre amostras).
- Durante os blocos longos, realtime x0,13–0,21, ESP ocupado 95–97%, CPU emulada adaptada a 25%, atraso ~1996 ms. Entre blocos, realtime volta a ~1,0.
- As filas praticamente vazias e o tráfego contínuo não têm a assinatura de saturação do BLE. O log não confirma por que a operação não concluiu e não contém confirmação de êxito no menu. Não confundir dados transmitidos com conclusão de Playdate/Item Trade/Travel.

## Correção
- A R07 simulava o baud e o tempo de cada byte físico do UART mesmo após o BLE ter entregue o byte. A R08 usa FIFO virtual em rajadas, somente em peer GATT estabelecido. Dados já recebidos são disponibilizados através do FIFO nativo de 16 bytes, nunca antes de RX habilitado, sem inventar ACK da ROM. TX aceita bytes na fila de transporte, sinaliza espaço/idle local e mantém backpressure quando restam menos de 16 bytes livres. O estado de TX local não significa recebimento remoto.
- Remove o agendamento de eventos por byte físico durante essa sessão; mantém temporizadores, IRQ, registros UART e modelo de 16 bytes. O caminho anterior permanece quando não há peer.
- Visibilidade da fila RX congelada no início de cada fatia ARM de 2 ms. Dados que chegam no host durante a fatia entram apenas na próxima; assim o mecanismo de idle verificado pode pular loops repetitivos de leitura do status UART. Acesso ao registrador de dados continua não estável. Limpa o memo de idle ao trocar os modelos.
- Acelera a carga de ciclos das chamadas HLE verificadas de escrita de 2 bytes (1/16 durante peer, em vez de 1/4 da R07). A programação de flash continua síncrona e com os mesmos bytes; fora da conexão restaura a regra anterior. O campo de gravação de parâmetros de replay passa a codificar também esse valor.
- Mantém MTU 247, DLE, filas SPSC 32 KiB, confirmações GATT, descoberta e capacidade do controlador R06. Novo UUID de versão para impedir sessões mistas R07/R08. Outros modos, MyMeets/4U, SDK, partições e scripts sem alteração.
- O campo de estado runtime novo fica após st_end, fora do estado serializado; formato de save inalterado. Não modifica ROMs.

## Validação host
Programa ARM sintético original de echo UART executa CPU e SoC T18 reais no host, com 4096 bytes e blocos de 244 a cada fatia de 2 ms. Todas as sequências são verificadas byte a byte.
- CPU emulada 100%: UART legado ~356 ms de tempo emulado; virtual ~34 ms (10,47x).
- CPU emulada 25%: legado ~356 ms; virtual ~34 ms (10,47x).
- Blocos de 93 bytes a cada 10 ms, CPU 25%: 4096 bytes íntegros, ~442 ms, idle skip ativo.
- Testes adicionais: FIFO, RX gate, esvaziamento, IRQ, backpressure, retorno ao clock original, orçamento congelado por fatia e fallback BLE.
- O teste CPU/SoC usa o interpretador portátil, não o JIT Xtensa nem a ROM proprietária. A razão medida é de tempo emulado sintético, não promessa de BLE nem de velocidade física da operação. Sem toolchain da placa/hardware neste ambiente. Necessária validação física em ON/Meets de ambos os lados.

## Instalação
Extraia o incremental na pasta C:\TamaNest_AMOLED216 R07 e substitua os arquivos. Preserve build-amoled216, .wavie-sdk, .wavie-tools, managed_components e sdkconfig. Rode MULTIBOOT_BUILD_UPDATE_FAST.cmd nos dois, sem apagar 16 MB. Teste todos os modos nos menus originais, sem menu adicional.

Diagnóstico: se ainda cancelar ou parar, capture os logs de ambos os dispositivos desde o início até a mensagem final e indique o modo (Playdate, Item Trade, Travel, casamento) e versão da ROM de cada um. Procure:
- R08 ATT MTU 247, UART block <= 244
- R08 virtual FIFO enabled
- R08 native flash timing fast
- R08 virtual FIFO RX ... TX ..., RX batches ... max ..., RX pending ... TX space ...
- R08 transfer TX ... RX ...
- realtime x..., CPU %, ESP busy
