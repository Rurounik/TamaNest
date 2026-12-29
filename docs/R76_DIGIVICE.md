# R76 · Digivice 25th e D-3

Esta versão de teste parte da R75. O objetivo é diminuir os quadros que passam
de 50 ms. A taxa no ESP32-S3 precisa ser medida no aparelho. Os números
abaixo são de uma simulação com a mesma carga por instrução nas duas versões.

## Mudanças

- No D-2 em **Square**, o relógio após o logo da Bandai e a animação de abrir e
  fechar o menu deixam de exibir a moldura circular. O recorte preserva os
  128 × 128 pixels da cena. O filtro exige a assinatura dos dados originais,
  os atributos esperados e o posicionamento das peças. **Round** mantém a moldura.
- O 25th tem uma pilha menor em várias rotinas de animação. O núcleo agora trata
  a estrutura de cada versão ao montar sprites, reservar posições livres,
  atualizar contadores, preparar transformações e consultar o objeto pai.
- O menu do D-3 e o do 25th usam um terceiro arranjo dos canais de animação.
  O núcleo agrupa os canais constantes. Se há movimento, a ROM recebe os argumentos
  e executa a chamada original. Foi corrigida a verificação do ponteiro da pilha
  que impedia o uso da rotina rápida de preparação dos descritores.
- O núcleo calcula o tamanho de cada bloco de textura com a tabela da ROM,
  processa o escurecimento da paleta e agrupa comparações na ordenação de objetos.
  O endereço de retorno separa chamadas semelhantes no cache dos dois modelos.
  Cada acerto continua exigindo igualdade dos registros e das entradas de memória.
- A versão mantém o relógio da ROM, o formato dos saves e as configurações de áudio.
  O interpretador assume a execução quando os dados ou o tempo disponível impedem
  uma operação agrupada.

## Comparação sob carga

O teste parte do início do jogo e abre a lista de evoluções. A coluna de atrasos
conta intervalos acima de 55 ms. Inclui a abertura de cada cena e não descarta picos.
Cada linha usa o mesmo roteiro na R75 e na R76.

| Cena | Custo simulado | FPS R75 | FPS R76 | Atrasos R75 → R76 | Intervalos |
| --- | ---: | ---: | ---: | ---: | ---: |
| Menu D-2 | 1.700 ns | 20,06 | 20,07 | 5 → 4 | 209 |
| Agumon → Greymon | 1.700 ns | 19,77 | 20,02 | 31 → 6 | 441 |
| Menu D-3 | 1.700 ns | 19,85 | 19,86 | 1 → 1 | 162 |
| V-mon → Fladramon | 1.700 ns | 19,99 | 19,99 | 1 → 1 | 794 |
| Menu D-2 | 2.200 ns | 19,62 | 19,84 | 13 → 10 | 209 |
| Agumon → Greymon | 2.200 ns | 18,52 | 19,51 | 92 → 55 | 441 |
| Menu D-3 | 2.200 ns | 17,48 | 19,78 | 78 → 28 | 162 |
| V-mon → Fladramon | 2.200 ns | 19,96 | 19,97 | 3 → 3 | 794 |

Nos quadros 757 a 831 do teste do D-2, a 1.700 ns, a contagem caiu de 24
para zero intervalos acima de 55 ms em 74. A 2.200 ns a média desse trecho
passou de 15,07 para 17,92 FPS. Ainda há quedas. O 25th usa 199 pulsos do
contador por período e o D-3 usa 200. Uma janela curta pode superar 20 FPS.

## Reprodução no computador

Use Linux com Python 3, g++ e uma imagem própria do 25th White ou D-3 Paildramon.
Rode o script desta versão apontando para cada uma das pastas dos fontes.
O teste só instrumenta uma cópia temporária do núcleo.

```sh
python3 -B R76/tests/digivice_r75_load.py R75 /caminho/imagem.bin 2200 evolution
python3 -B R76/tests/digivice_r75_load.py R76 /caminho/imagem.bin 2200 evolution
```

Troque 2200 por 1700 para a carga menor ou por -1 para comparar ciclos fixos,
PCM e o estado salvo. Em Square a remoção da moldura altera a soma dos quadros do
25th. A carga simula um custo por entrada do interpretador e quatro vezes esse
custo no caminho de execução individual. Ela não mede os custos de cache,
microSD, barramento do painel, interrupções ou da tarefa de áudio no ESP32-S3.

## Como medir no dispositivo

1. Use o firmware da placa correta. No menu, confira a versão R76 e o modo Native.
2. No PC, abra `tests/DIGIVICE_USB.cmd`. No D-2 em Square, confira o relógio
   logo após o logo da Bandai, abra o menu e navegue entre os ícones.
3. Com a janela do leitor em foco, aperte **D** no teclado no início e no fim da
   evolução. Logo depois, segure **C** no aparelho por dois segundos para abrir o
   menu do TamaNest e fechar a medição.
4. Faça gravações separadas para a evolução no D-2, a evolução no D-3 e a
   navegação no D-3. O leitor mantém compatibilidade com as versões R74 e R75.
