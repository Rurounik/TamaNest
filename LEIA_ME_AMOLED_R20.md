# R20 para Wonder Garden no TamaNest R45 AMOLED 2.16

Firmware de teste `1.12.0-r45a20`. A base é a R19 híbrida. O objetivo é fazer a passagem do quarto para o quintal, do quintal para o relógio e de volta para o quarto acontecer em uma troca de imagem limpa, com as quatro notas no ritmo do jogo.

## Instalar sobre a R19

1. Feche o monitor serial. Extraia o ZIP **Incremental** em `C:\TamaNest_AMOLED216`, na mesma pasta que já contém os CMDs da R19. Aceite a substituição dos arquivos.
2. Mantenha `build-amoled216`, `.wavie-sdk`, `.wavie-tools`, `managed_components` e `sdkconfig.amoled216`. Preserve o cartão, a ROM e o save que já usa.
3. Conecte um Nest e execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. O CMake pode reconfigurar o projeto por causa da nova versão e de `wg_panel.c`. O Ninja reaproveita os objetos válidos. O atualizador verifica a instalação e grava o aplicativo no slot OTA inativo e os metadados de seleção. Dispensa apagar a flash ou escrever os 16 MB.
4. Confira a versão `1.12.0-r45a20` no aparelho. Para gravar a mesma compilação em outro Nest compatível, conecte apenas o segundo e execute `MULTIBOOT_UPDATE_FAST.cmd`.

Para compilar sem gravar, execute `MULTIBOOT_BUILD_INCREMENTAL.cmd`. Se a base instalada no computador for anterior à R19, use o ZIP **Fontes** em uma pasta separada e faça a primeira compilação com `MULTIBOOT_BUILD.cmd`. Os dois pacotes contêm código-fonte. O firmware para o ESP32-S3 precisa ser compilado localmente.

## Como comparar com a R19

Use o mesmo save, o mesmo tamanho de tela e o mesmo filtro nos dois testes. Mantenha a velocidade normal, FAST MENUS ligado, desenho SMOOTH e 40 Hz. Os três perfis de áudio foram testados no PC. A R20 preserva o perfil salvo.

- Com o pet acordado e livre no quarto, a partir da fase criança, aperte B três vezes com uma pausa entre elas. Observe se o último quadro fica estável até a página nova estar pronta, especialmente ao abrir o relógio. Escute se alguma nota se alonga.
- Repita com toques mais próximos. Confira também os ícones com A, a alimentação, o retorno com C e a imagem ao acordar o aparelho.
- O jogo continua decidindo quando uma ação é permitida. Um evento, a fase de bebê ou uma conexão podem mudar o resultado de B. A R20 não adiciona um menu.

## O que mudou

O ON continua executando a sua ROM ARM. O M!X usa outro processador emulado. A R20 compartilha com ele a preparação de imagem, o tratamento das teclas e o relógio do áudio já introduzidos na R19. A lógica destas melhorias é ativada automaticamente no Wonder Garden reconhecido pelos cinco blocos da ROM. As demais edições continuam com os caminhos da R19.

1. Depois do toque, a tela anterior permanece estável até o jogo escolher a nova página e terminar uma janela inteira. O envio pode começar nesse ponto. Se a página ficar inalterada durante 70 ms ou o desenho não for confirmado em cerca de 167 ms de jogo, o controle volta ao fluxo normal.
2. O emulador reaproveita trechos repetidos de espera do quarto, verificando registradores, leituras, gravações e limites de interrupção. A redução adicional do tempo cobrado pelo desenho só vale para a janela completa da troca confirmada com FAST MENUS.
3. O som usa a sequência de quatro notas reconhecida na ROM. Assim que a imagem é publicada, o próximo bloco de áudio pode consumir a primeira nota, se já estiver disponível. Outros sons seguem o temporizador normal.
4. Para atualizações grandes, o caminho novo monta o retângulo ampliado em até 450 KiB de PSRAM antes de enviá-lo ao AMOLED. O limite do controlador define a quantidade de transferências. Se o DMA direto falhar, o código reenvia a mesma imagem em faixas de memória interna e desativa o DMA direto para aquela sessão. Se faltar espaço para o quadro ampliado, continua disponível o caminho anterior de faixas. Alterações pequenas cabem em uma faixa.

## Como ler o log

Na abertura, procure `WG R20 | ARM + M!X`. O texto `panel staged` indica que foi possível reservar a imagem ampliada. `strips (memory reserve)` indica que a memória foi reservada para o jogo.

A linha periódica `WG20 | page` traz a última troca medida. Os tempos estão em microssegundos. Divida por 1.000 para obter milissegundos.

| Campo | O que mede |
| --- | --- |
| key-ready | Do processamento de B pelo emulador até o quadro do jogo ficar disponível |
| wait+scale | Espera pela tarefa de tela, comparação, ampliação e filtros |
| send | Do começo do envio até a conclusão informada pelo driver |
| total | Do processamento de B ao fim desse envio |
| batches | Quantidade de envios da última troca medida |
| staged | Quadros enviados diretamente da PSRAM sobre o total de atualizações medidas, inclusive as pequenas |
| errors | Falhas detectadas no caminho preparado e nas tentativas de reenvio |
| paced | Quantas vezes o emulador cedeu um tick por atraso acumulado |
| max paint | Maior duração de preparação e envio medida pela tarefa de tela na sessão |

A linha de conclusão do driver não mede a luz emitida pelo painel. A placa usada pelo projeto não fornece ao firmware a sincronização da varredura. Ainda é possível ver uma divisão entre imagens durante a atualização física. Se persistir, as linhas `WG R20` e `WG20 | page` logo após a sequência ajudam a separar o tempo do jogo do tempo de envio.

Os resultados e os limites da validação local estão em [TESTES_R20.txt](TESTES_R20.txt).
