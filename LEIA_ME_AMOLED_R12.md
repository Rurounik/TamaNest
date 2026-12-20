# TamaNest AMOLED 2.16 · ON/Meets R12

Versão 1.12.0-r45a12, para teste nos dois Nests. Patch cumulativo sobre R08, R09, R10 ou R11 da sequência AMOLED R45. A versão dos dois precisa coincidir, pois o serviço de conexão entre Nests recebeu um novo UUID.

## Instalar

Para uma cópia nova do GitHub, comece pelas instruções de compilação no [README](README.md). Os passos abaixo descrevem o patch incremental para quem já tem o projeto.

1. Feche o monitor serial. Extraia o incremental dentro de C:\TamaNest_AMOLED216, substituindo os arquivos correspondentes na raiz do projeto. Preserve build-amoled216, .wavie-sdk, .wavie-tools, managed_components e sdkconfig.amoled216. Os fontes completos são uma alternativa.
2. Conecte um Nest por vez. Execute MULTIBOOT_BUILD_UPDATE_FAST.cmd no primeiro. O CMake pode reconfigurar a versão preservando o cache. Confira 1.12.0-r45a12. Use MULTIBOOT_UPDATE_FAST.cmd no segundo para repetir a gravação da mesma compilação. O fluxo OTA mantém as verificações e evita gravar a flash inteira.
3. Com os dois atualizados, use o menu original da ROM. Teste Playdate no Fantasy primeiro, com os mesmos saves independentes. Não há opção nova para ativar. Não precisa resetar o pet.

## O que mudou

No log físico 01:02 da R11, o Fantasy enviou e recebeu 53.917 bytes, esvaziou as filas, voltou para casa e manteve o canal BLE. Isso não identifica o motivo interno do cancelamento. No teste local do Playdate, foi possível reproduzir uma falha de tempo com dois pets independentes. Um lado voltou a transmitir cerca de 500 ms após o bloco e a resposta apareceu cerca de 720 ms após o bloco. O resultado na tela foi FAIL nos dois lados.

A R12 observa os quadros de dados da UART de saída. Após um quadro numerado com solicitação de resposta nos endereços observados, o emulador ainda executa 160 ms de tempo do jogo. Se a resposta não começou, pausa o avanço local do T18, mantendo o serviço Bluetooth. Retoma ao receber dados. A espera expira em 8 segundos reais contados desde a observação do fim do quadro. O limite foi escolhido para cobrir processamento lento no outro Nest. A animação local pode pausar durante uma espera longa. O fluxo normal de descoberta, os quadros de desconexão e o modo de celular ficam fora dessa regra. Nenhum byte é inventado, descartado ou reescrito pela regra. Ela não força o resultado do jogo.

Mantém FIFO virtual, MTU de até 247 e blocos de até 244 bytes, a temporização e o controle de CPU da R11. Não altera formato de save, ROM, menus, 4U, Classics, partições ou scripts CMD.

## Evidências e limites

No computador, duas instâncias do núcleo portátil T18 com memória separada e transporte UART emulado executaram as ROMs fornecidas. Os seguintes resultados foram observados nas telas.

- Fantasy Meets English, Playdate. Com a proteção desativada, ambos mostraram FAIL. Com a proteção, a visita começou e os dois personagens apareceram juntos. Também funcionou com iniciador invertido e com velocidades de execução diferentes.
- Fantasy Meets English e Wondergarden, Playdate. A visita começou nos dois sentidos.
- Fantasy Meets English, Item Trade. O receptor exibiu SCOOTER GOT.
- Fantasy Meets English, Travel. Os dois personagens chegaram juntos ao Tama Hotel.

Para Item Trade e Travel, a preparação dos pets foi acelerada em cópias temporárias de teste com os parâmetros de idade e saldo usados pelos EZTOOLS. O teste do Playdate principal usa dois inícios novos e eventos de botão. O comparativo opcional em tests/playdate_local.py aceita somente a imagem Fantasy English usada no teste e verifica os volumes de ida e volta, sem escrever na imagem. Execute no Linux com Python e GCC, passando o caminho da sua própria ROM. Os testes de transporte com NimBLE simulado ficam separados do teste de ROM.

Os totais do teste local diferem do log físico. Não se comprovou que o mesmo quadro causou a falha na placa. O mantenedor confirmou a conexão em aparelhos físicos, inclusive Meets com ON. As duas sessões registradas terminaram com as filas vazias e nenhuma espera expirada. O código publicado atualiza o endereço e o QR de créditos para esta branch. O pacote original foi testado nas placas antes desse ajuste visual. Casamento e demais combinações de ROM não foram validados. Não há ROMs, saves ou firmware compilado neste pacote.

## Se falhar

Capture um único log serial desde a entrada no menu até uns 10 segundos após o resultado. Informe a ROM em cada lado e qual iniciou. Procure R12 turn, R12 holds, expired, R12 transfer e R12 virtual FIFO. O contador expired registra esperas que atingiram o limite, sem interpretar a aceitação ou recusa da ROM.
