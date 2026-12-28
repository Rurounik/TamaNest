# R71 · Desempenho do Digivice

A referência nas sequências de D-Ark testadas é cerca de **20 quadros da ROM por segundo**, com intervalos de aproximadamente **50 ms**. O jogo decide quanto tempo uma cena espera. Uma tela parada pode precisar de poucos envios ao painel. A opção Smooth pode gerar imagens intermediárias em alguns movimentos.

## O que mudou

| Área | Diagnóstico e correção |
| --- | --- |
| CPU do D-Ark | Uma combinação de instruções de pilha passava pela entrada da rotina que trata seis canais de animação. A R71 permite executar esse bloco quando os dados correspondem. Também agrupa operações de leitura, movimentação de objetos e cálculo de posição. |
| Cálculos repetidos | Quando a memória de resultados não tinha uma entrada, a divisão interna voltava ao interpretador. Agora o cálculo rápido também registra os dados lidos e escritos, inclusive as posições temporárias da pilha. |
| D-3 e 25th | As rotinas equivalentes de lista, divisão, transformação e sensor ficam em endereços diferentes. Os atalhos usam as assinaturas verificadas de cada família e podem voltar à execução normal. |
| Tela | A projeção quadrada do seletor atualiza as regiões que mudaram. O AMOLED também pode preparar uma faixa enquanto o painel lê a outra, mesmo quando só existe um buffer de 12 KiB. No 3× Matrix, o renderizador pode reutilizar as cores já calculadas no quadro atual. |
| Cartão | As páginas usadas pela composição voltam a ter preferência no cache. O leitor pode agrupar setores em janelas DMA de 8, 4 ou 2 KiB conforme a memória disponível. Ele libera essa reserva durante o contato pelo rádio. |
| Tempo e áudio | O worker confere se a espera da ROM já terminou durante o processamento antes de dormir por mais um tick. O decodificador de áudio reduz operações no cálculo de fase, mantendo a ordem das somas. O volume e a frequência de reprodução continuam iguais. |

A comparação dos fontes mostrou que o núcleo do Digivice em R70 é o mesmo da R63. Isso limita o que se pode atribuir à restauração da R70. O custo no aparelho também depende da memória disponível, do microSD, da cena e da transferência ao painel.

## Comparação com a R70

Medições locais em computador com entradas e tempos controlados. Os contadores de execução contam passagens pelo interpretador, incluindo o caminho normal, o registro de cálculos e a execução genérica. Um bloco agrupado continua consumindo o orçamento de instruções da ROM.

| Sequência | R70 | R71 | Diferença |
| --- | ---: | ---: | ---: |
| D-Ark Red, 7.126 quadros | 187.135.196 | 175.450.461 | −6,2% |
| D-Ark Blue, 7.126 quadros | 230.961.855 | 220.500.814 | −4,5% |
| Red, trecho da área 2 | 63.534.128 | 58.444.800 | −8,0% |

O roteiro usou inicialização, cartas, menus, seleção, caminhada com movimento, encontro e batalha. O progresso das duas edições é diferente. A comparação foi sempre entre as duas versões do emulador com a mesma ROM e as mesmas entradas. As assinaturas por quadro de imagem, áudio PCM, estado salvo, CPU, buffers de som, regiões de desenho e interpolação coincidiram.

Em seis execuções alternadas de 1.300 apresentações completas em 3× Matrix com 52 imagens de teste do D-Ark, a mediana de CPU no simulador de painel caiu de 91,42 para 70,91 ms por lote (−22,4%). Esse ensaio inclui a cópia para o painel simulado e uma amostragem da imagem. O SPI físico tem custo por transação. A divisão em duas faixas aumenta o número de envios quando falta um segundo buffer.

No roteiro completo do Red, o tempo de CPU do computador variou entre execuções. Numa série intercalada de seis repetições, a mediana passou de 1,790 para 1,822 s. Outros ensaios inverteram a ordem. **O ganho de tempo total no aparelho continua por medir.** Os testes de ritmo em tempo real, com 640 quadros e os dois painéis simulados, ficaram perto de 20 FPS nas duas versões. O teste R71 do AMOLED teve uma entrega acima de 55 ms. O LCD não teve nenhuma. Os dois terminaram sem lacunas nos canais de áudio.

## Cobertura

- D-Ark Red e Blue, D-3 Daisuke, Ken, Paildramon e Digivice 25th White. Comparação adicional de 1.300 quadros por ROM.
- Saves temporários da R70, 800 quadros com botões em sequência por ROM e reabertura na R70. Os arquivos produzidos com as mesmas entradas coincidiram byte a byte.
- Desligamento e retomada, leitura de cartas, setas e sensor em batalha. Testes de composição entre os dois núcleos do processador em Native e Smooth.
- Testes de limites da pilha, orçamento de instruções, relógio de 16 bits, fila de áudio, leituras curtas, cores RGB565, recorte 4× e falhas de envio ao painel. A validação com sanitizadores de endereço e comportamento indefinido cobriu os dois painéis e os testes R42, R52 e R71 no Red.
- Não há ROM, save, log pessoal nem imagem de jogo no incremental. A conexão física entre dois aparelhos e a cadência no ESP32-S3 ainda exigem validação em hardware.

## Como medir no aparelho

1. Mantenha as mesmas opções de tela e a mesma ROM nas duas medições. Conecte o cabo USB de dados e abra `tests\DIGIVICE_USB.cmd`.
2. Jogue cerca de um minuto, incluindo caminhada, entrada e saída dos menus e uma batalha. Segure C por dois segundos para abrir o menu do Nest e fechar a medição.
3. Confira `ROM cadence`, intervalos acima de 55 ms e `longest gap`. O número de atualizações do painel varia com o conteúdo da cena.
4. Compare os campos de leitura do cartão, tempo de composição, tempo do painel, esperas já vencidas e falhas de áudio. Em `SPI strips`, o contador `dual` inclui o uso alternado das duas metades de um buffer.

Para compilar a partir do incremental, extraia os arquivos na raiz da R70. Use `01_BUILD_AMOLED.cmd` ou `01_BUILD_LCD.cmd`. O comando `01_BUILD_INCREMENTAL.cmd` compila os dois modelos. Para atualizar só o aplicativo de uma placa já configurada, use `FAST_UPDATE.cmd` no AMOLED ou `FAST_UPDATE_LCD.cmd` no LCD.
