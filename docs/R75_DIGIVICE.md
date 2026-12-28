# R75 · Digivice 25th e D-3

## Desempenho na simulação

A comparação usa as mesmas ROMs, a mesma sequência de botões e o mesmo custo
sintético por operação do emulador. FPS aqui conta quadros gerados pela ROM.
A simulação não mede o tempo do painel, do cartão físico ou das tarefas do
ESP32-S3. Não há garantia de 20 FPS em todos os quadros.

| ROM e sequência | R74 | R75 | Intervalos acima de 55 ms na R74 e na R75 |
|---|---:|---:|---:|
| D-3 Daisuke, Ken e Paildramon, navegação | 14,91 | 19,96 | 705 → 1 de 719 |
| D-3 Daisuke, Ken e Paildramon, botões e movimento | 17,05 | 19,90 | 539 → 141 de 1.564 |
| Digivice 25th White, navegação | 18,12 | 19,91 | 39 → 27 de 719 |
| Digivice 25th White, botões e movimento | 18,98 | 20,07 | 156 → 142 de 1.564 |

Cada um dos três D-3 produziu os mesmos tempos no teste de 1.700 ns. Na
navegação do 25th, os intervalos acima de 100 ms caíram de 26 para zero.
A 2.200 ns, a navegação do D-3 passou de 11,38 para 17,41 FPS e a do 25th
de 16,06 para 19,26 FPS. Na sequência de botões e movimento, as médias
sob essa carga maior passaram de 13,16 para 19,03 e de 17,97 para 19,42 FPS.

## O que mudou

- O D-3 usa 200 pulsos do contador de 4 kHz por período. O 25th pede 199.
  O núcleo compensa até 4 ms de atraso por período, apenas dentro da espera
  verificada da ROM. Uma interrupção longa descarta o atraso acumulado.
- As três famílias podem usar a área de trabalho em RAM interna, a leitura
  direta com alternativa por arquivo, a composição paralela, o agrupamento
  das faixas do painel e a fila de toques. Os comandos de rádio e o modo
  de pausa mantêm a composição síncrona.
- As rotinas de objetos, transformações, brilho, efeitos, texto e áudio usam
  os endereços e as estruturas de cada versão. O D-3 tem 57 trechos compatíveis
  com as rotinas das R73 e R74 e o 25th tem 34. A R75 cobre também diferenças
  de cada programa, como a segunda passagem pelos objetos e as transferências
  pelo cartucho. O núcleo verifica o código em RAM antes de agrupar gravações
  e respeita os limites de página e de tempo.
- O interpretador continua executando trechos sem correspondência ou com
  condições de entrada incompatíveis. Não há alteração nas ROMs, no formato
  dos saves, no volume, na taxa de áudio ou no protocolo dos sensores.

## Como medir no aparelho

1. Use o arquivo correspondente à sua tela. O incremental se aplica sobre
   a R74. Para atualizar apenas o aplicativo, use o FAST_UPDATE da sua tela.
2. Abra `tests/DIGIVICE_USB.cmd` no PC, entre no Digivice e navegue pelo menu.
   Segure C por dois segundos para abrir o menu do Nest e fechar a medição.
3. Grave outro trecho com ações e movimento. Se testar uma evolução, aperte D
   no PC no começo e no fim. Abra o menu logo depois para manter a sequência
   no histórico de 96 blocos.
4. Veja `ROM cadence`, os intervalos acima de 55 ms, os blocos de 20 intervalos
   e os contadores de áudio. A taxa de atualização do painel em Smooth inclui
   imagens extras. O contador de seleção específico do D-Ark depende da arte
   daquele menu. Para os outros modelos, use as métricas gerais por trecho.

## Reprodução em Linux

Use Python 3 e g++ com C++20. O primeiro argumento aponta para a pasta
do código que será instrumentado em uma cópia temporária. O segundo aponta
para uma ROM do próprio usuário. Execute com os dois projetos.

```sh
python3 -B tests/digivice_r75_load.py ../R74 /caminho/rom.bin 1700
python3 -B tests/digivice_r75_load.py . /caminho/rom.bin 1700
```

O teste avança 2.450 quadros. Os primeiros 165 são de inicialização, os
720 seguintes usam NEXT e os últimos 1.565 alternam comandos com movimento.
As cenas variam entre ROMs. O custo é de 1.700 ns por passagem rápida,
quatro vezes isso no interpretador geral, mais 4 µs por chamada e esperas
simuladas. Isso aproxima a pressão sobre a CPU. Não mede o custo exato de
cada instrução nativa. Troque 1700 por 2200 para o ensaio mais pesado.

O argumento `-1` usa fatias fixas para conferir o resultado sem compensação
de tempo. As assinaturas acumuladas dos quadros e do PCM e os saves finais
coincidiram com a R74 nas quatro ROMs acima e nas duas variantes do D-Ark
testadas. As suítes `digivice_r73.cpp`, `digivice_r74.cpp` e `digivice_r75.cpp`
também comparam cada trecho com a execução instrução a instrução. A suíte
R75 recebe uma ROM do D-3 ou 25th. Nenhuma ROM ou save faz parte do projeto.
