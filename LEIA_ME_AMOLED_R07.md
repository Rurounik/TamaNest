# TamaNest AMOLED 2.16 — R45 R07 (ON/Meets Fast BLE)
Firmware `1.12.0-r45a7`. Patch incremental sobre R06.

## Evidência da R06 em hardware
Log 19/12/2026, Fantasy Meets: sessão anterior finalizada com 2524 bytes TX e 54068 RX, sem erro de overflow/ACK registrado. Na segunda tentativa, GAP conectado em 290623 ms, canal pronto em 290801 ms, menos de 1 s após solicitação. Descoberta corrigida. Enquanto a ROM executava a conexão, velocidade emulada ~0,23–0,34x, CPU adaptada a 25%, ESP ocupado ~96–97% e atraso até ~1990 ms. O log tem chamadas repetidas de programação nativa de 2 bytes. Portanto, não há evidência de que o rádio seja o único gargalo. O log não demonstra sucesso completo de nenhum modo.

## Melhorias
- Negociação iniciada pelo central: preferência ATT 247 (igual ao R11 4U Plus), capacidade de 244 bytes por write/indication; degrada automaticamente para 78 ou 20 se a negociação resultar em MTU 81 ou 23. Cada pacote respeita o MTU efetivo. A capacidade de 244 é um máximo, não um tamanho fixo nem uma garantia de velocidade.
- Solicitação DLE 251 octetos/2120 us; falha não impede descoberta, GATT ou transferências. Não força PHY 2M.
- Dois buffers SPSC de 32 KiB em PSRAM; confirmações GATT e ordem dos bytes preservadas. Nenhum descarte silencioso por overflow; erro explícito em caso de fila esgotada.
- RX UART: conserva períodos de byte vencidos durante backlog contínuo e agenda o próximo byte como evento, inclusive se a ROM espera interrupção. Mantém baud original, FIFO de 16 e gate RX. Sem crédito acumulado após silêncio, RX desativado ou FIFO cheio.
- Aceleração já existente da escrita de flash (SAVE_FP_Q) mantida durante conexão peer estabelecida, sem retroceder para carga integral quando a CPU adaptativa estiver atrasada. Só altera duração modelada das chamadas de programação já verificadas pelo HLE; não altera dados, lógica da ROM nem o modo CPU adaptativo. Restaura a política anterior ao sair.
- Grace de operação estabelecida passa de 12 para 20 s, para evitar desligamento durante pausas intermediárias. Encerramento automático continua.
- Contadores de bytes, tamanhos efetivamente usados, quantidade de pacotes e ocupação das filas; progresso a cada 5 s quando houver dados.
- Mantém descoberta R06 e orçamento runtime de 6 atividades. Nenhuma opção extra, nenhum patch de ROM. O transporte atende todos os menus nativos ON/Meets que usam UART IR, independentemente da ROM, sem afirmar compatibilidade física definitiva de cada operação.
- UUID de serviço revisado para impedir conectar R06 com R07 (R06 só recebe até 20 bytes). Atualize **ambos** os Nests R07 antes de testar. MyMeets/MixingMeets/4U/4U Plus e outros modos não tiveram seu BLE alterado.

## Atualização incremental
1. Extraia o ZIP incremental na pasta `C:\TamaNest_AMOLED216` da R06, substituindo os arquivos.
2. Preserve `build-amoled216`, `.wavie-sdk`, `.wavie-tools`, `sdkconfig` e `managed_components`.
3. Rode `MULTIBOOT_BUILD_UPDATE_FAST.cmd` e instale nos dois dispositivos. Sem apagar flash inteira, sem fullclean. Reconfigure/relink necessário por versão e alterações de fonte; sdkconfig.defaults e scripts de compilação permanecem iguais.
4. Teste Playdate, Item Trade, Travel, casamento e as demais opções disponíveis nativamente em cada ON/Meets. Não precisa abrir menu adicional.
5. Se falhar, capture o serial de **ambas** as placas, desde antes de entrar no menu de conexão até cancelar. Procure:
   - `R07 preferred MTU 247 rc=0`
   - `R07 DLE 251/2120 request rc=...`
   - `R07 ATT MTU 247, UART block <= 244`
   - `R07 native flash timing fast`
   - `R07 transfer TX ... RX ..., pending TX ... RX ..., block ...`
   - `R07 packets TX ... RX ..., largest blocks ... queue peaks ...`
   Os dados permitem separar limitação de rádio, ritmo UART, execução da ROM e cancelamento.

## Validação
Testes host com código de produção e mock NimBLE; dois endpoints independentes, 48 cenários, 64 KiB por direção em MTU 23/81/247. Testes de fallback, confirmação, overflow, encerramento e UART. Não são testes físicos nem executam os modos da ROM. Não há toolchain XTENSA e duas placas disponíveis nesta sessão; é necessário compilar e medir na placa. Nenhuma promessa de ganho ponta a ponta de 12,2x: a ROM ainda controla o ritmo dos dados.

API NimBLE: https://mynewt.apache.org/v1_10_0/network/ble_hs/ble_gatts.html
DLE: https://github.com/espressif/esp-nimble/blob/master/nimble/host/include/host/ble_gap.h
