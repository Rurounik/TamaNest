# R10 experimental — ON/Meets
Aplicar sobre R09 nos dois Nests. Executar MULTIBOOT_BUILD_UPDATE_FAST.cmd. Sem erase.

- Lock NO_LIGHT_SLEEP dedicado durante sessão peer; libera no encerramento ou saída da tarefa. Não altera LCD da ROM.
- RX virtual repõe FIFO de 16 bytes quando vazio; atividade RX/TX atualizada por slice. IRQ RX permanece ativa enquanto FIFO contém dados; TX mantém backpressure original.
- Serviço de transporte antes da decisão de fechamento; aguarda filas vazias no encerramento normal, respeita falhas e timeout existentes.
- Timing nativo fora do peer preservado. UUID R09 mantido.

Testes host: echo ARM/SoC 4096 bytes intactos, FIFO/IRQ, baud legado, visibilidade por slice. Sem compilação ESP-IDF ou teste físico. Não garante sucesso da ROM.
