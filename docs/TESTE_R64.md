# Rurounik R64 · ON/Meets

Registro histórico da R64. Veja a [versão atual](../README.md) para baixar e compilar a R69.

27 de dezembro de 2026 · AMOLED 2,16″ e LCD 1,54″ · ESP32-S3

**Base** — Versão modificada do [TamaNest 1.18.0 da WavieGotchi](https://github.com/WavieGotchi/TamaNest/tree/cabe62f0bbb580983478c6fb03a214f7b410acb7). O pacote contém o projeto de firmware completo, os comandos de compilação e os testes. A R63 foi preservada separadamente.

**Validação local em 27/12/2026** — Os testes foram executados no Linux com o núcleo ARM da Wavie, as ROMs e cópias de saves. A [compilação no GitHub Actions](https://github.com/Rurounik/TamaNest/commit/5ad0357ee7813b35a5b07c6dbf2d75745c2c67af) verifica os dois firmwares com ESP-IDF 6.1 a cada envio para esta branch. Os testes em placas reais estão pendentes. O ZIP não inclui BINs, ROMs, saves ou gravações.

## Correção de 28/12/2026

O projeto passou a excluir `nest_on` da descoberta de componentes do ESP-IDF. Isso evita que uma pasta mantida da R63 registre um segundo núcleo junto com `t18_core`. O projeto do LCD herda a mesma exclusão. A correção preserva o cache incremental.

## Compilação no Windows

Extraia o ZIP em uma pasta nova, como `C:\Rurounik_R64`. O núcleo e a árvore de fontes mudaram em relação à R63. Reutilize essa mesma pasta a cada teste da R64 para manter o cache. Se necessário, execute `00_PREPARAR.cmd` uma vez para preparar o ESP-IDF 6.1. Para indicar uma instalação existente, use a variável `TN_IDF_PATH`.

| Comando | Compila | BIN completo para ESPConnect |
|---|---|---|
| `01_BUILD_AMOLED.cmd` | Só AMOLED | `build\ESPConnect\TamaNest_AMOLED216.bin` |
| `01_BUILD_LCD.cmd` | Só LCD | `build\ESPConnect\TamaNest_LCD154.bin` |
| `01_BUILD_INCREMENTAL.cmd` | Os dois modelos | Ambos os arquivos acima |

Os três comandos usam Ninja incremental e não iniciam gravação por USB. O primeiro build de cada placa cria o cache. As pastas de compilação são `build\amoled216` e `build\lcd154`. Um build individual preserva a exportação anterior da outra placa.

Para uma instalação existente com tabela compatível, `FAST_UPDATE.cmd` compila e grava o aplicativo AMOLED. `FAST_UPDATE_LCD.cmd` faz o mesmo no LCD. A instalação pela USB é uma operação separada da geração dos BINs completos. Na tela inicial e em About, confira **RUROUNIK R64**. A versão usada na comparação de atualizações continua em 1.18.0. Instalar uma atualização oficial da Wavie pode substituir as alterações locais.

## O que mudou no ON/Meets

- O processador ARM7, o tradutor Xtensa (XJIT), o áudio, os temporizadores e os periféricos vêm da Wavie. Os drivers das duas telas, o Bluetooth, o transporte ESP-NOW, o Wi-Fi e os demais núcleos permanecem na base 1.18.0.
- A composição de imagem da R63 foi adaptada à memória e às interrupções dessa base. A ROM termina a chamada de desenho e só então o quadro RGB565 fica disponível para a atualização da tela. As etapas intermediárias com índices de cor ficam privadas. A região de uma barra vazia não produz um quadro novo.
- As pequenas alterações são agrupadas. A taxa escolhida se aplica a partir da última imagem nova, evitando descartar uma atualização por aplicar o limite duas vezes. Em velocidade normal, a apresentação evita despejar vários quadros após um atraso. O tempo pendente pode ser compensado com o brinquedo desligado, em blocos de até 10 ms.
- Em rotinas reconhecidas, a R64 dispensa o atalho de retorno à casa e a aceleração por botão. A opção Fast Menus fica oculta nesse caso. Em uma rotina gráfica desconhecida, o caminho original da Wavie continua disponível.
- Para o save de itens, a R64 identifica o laço de programação da memória da ROM. Agrupa palavras intermediárias dentro de uma página de 256 bytes, respeitando o limite de execução e os bancos de memória. O controlador, as cópias das páginas modificadas e a invalidação do cache continuam sendo os da Wavie. Fora do padrão verificado ou com o rádio ocupado, as gravações seguem o caminho individual.
- O formato de save segue na versão 1. Em uma pausa durante o desenho, a posição é guardada em campos inativos da cópia serializada. A R64 também lê o marcador de desenho da R63. Em caso de falha ao alocar a cópia de uma página, a criação de um novo save é recusada. A troca do arquivo usa um nome temporário para permitir recuperação se a renomeação falhar.
- A ponte ON/Meets restaura a escuta ao abrir um save em WAITING. Se a inicialização da comunicação falhar antes do primeiro byte transmitido ou recebido, há uma nova tentativa. Durante a conexão entre aparelhos, o tempo de gravação fica no ritmo original da Wavie.

## Resultados medidos

Os testes de imagem usaram o modo Smooth a 40 Hz. O comparador leu os 32.768 bytes de cada quadro de 128 × 128 pixels entregue pelo núcleo. As 34 cenas foram executadas duas vezes, em passos de 1 ms e de 2 ms, contra a R63 no mesmo passo.

| Verificação | Resultado observado |
|---|---|
| Sequência de imagens | 34 de 34 cenas, com 1.074 quadros idênticos byte a byte em cada rodada |
| Tempo de apresentação | 26 cenas coincidiram também nos instantes dos quadros. No parque e no TamaDepa a maior diferença foi de 17 ms. A maior diferença geral foi de 68 ms na cena do ovo |
| Ovo | 76 quadros no Wonder Garden e 67 no Fantasy em inglês |
| Vestido | 97 toques de A, com 46 ms de pressão a cada 104 ms. Os dois exibiram o vestido pronto. Também foram testados toques lentos e ausência de entrada |
| Reinício e tela em espera | Primeira imagem completa após Restart ROM e após acordar com B nas duas ROMs. As sete ROMs da rodada de inicialização também começaram com uma imagem completa |
| Pausa durante o desenho | Ao fechar e reabrir durante a composição, o arquivo final de cada ROM foi idêntico ao da execução contínua de navegação |
| Navegação | Wonder Garden e Fantasy em inglês mantiveram os 21 quadros da sequência de referência nos três modos de desenho |
| Comunicação | 11 cenários passaram em 1 ms e 2 ms. O teste com perda descartou 98 pacotes em cada rodada |
| Compilação e USB | Os testes dos scripts verificaram a seleção de placa, o cache, o destino dos arquivos, a falha de um build e a separação da gravação USB. Usaram ferramentas simuladas |

As cenas incluíram ON Wonder Garden, Fairy, Magic, Fantasy Meets em japonês e inglês e Sanrio Meets em japonês e inglês. A cobertura varia por edição. A planilha `docs/R64_cenas.csv` registra as diferenças por cena e por passo.

### Compra e transferência do patinete

A comparação desativou somente o agrupamento de escritas na mesma R64, mantendo o desenho, o controlador e a aceleração individual da Wavie. O intervalo começa no passo com a primeira programação e termina ao final do passo com a última programação da compra.

| ROM | Escritas individuais | R64 agrupada | Redução | Setores de 4 KiB iguais aos da R63 |
|---|---:|---:|---:|---:|
| Wonder Garden | 1.098 ms | 536 ms | 51,2% | 9 de 9 |
| Fantasy Meets EN | 1.098 ms | 536 ms | 51,2% | 28 de 28 |

São milissegundos do jogo em passos de 2 ms. A medição inclui a espera da própria ROM entre escritas. Não mede a velocidade do cartão microSD, o FPS da placa ou o tempo total do menu. Os setores foram comparados com a R63 a partir do mesmo estado inicial de cada jogo. Em ambos, o inventário voltou a mostrar uma unidade de SCOOTER após recarregar. Em outro teste, o Wonder Garden enviou o patinete ao Fantasy. O receptor exibiu SCOOTER GOT e os 55 setores recebidos no save coincidiram com a referência da R63.

### Som e comunicação

Com passos de 1 ms, a ordem dos 2.216 eventos de tom coincidiu. Em nove cenas os instantes mudaram, com diferença máxima de 21 ms. Com passos de 2 ms, o Wonder Garden registrou uma pausa adicional de 8 ms entre dois tons na ida ao TamaDepa. A saída de áudio do aparelho ainda precisa ser ouvida. O caminho de áudio da Wavie foi mantido.

O teste de comunicação executou duas instâncias do núcleo, a ponte UART e o código MixAir. Simulou o meio de transmissão, o relógio e a disponibilidade do rádio. Cobriu Playdate nos dois sentidos, dois ON, dois Meets, Travel, Gift, atraso com perda, retorno de WAITING, falha inicial, segundo aparelho tardio e abertura do App sem tráfego de pares. O teste do App verificou a separação dos modos. A conexão com um telefone real continua pendente.

O executor de testes compila o despachante ARM e os caminhos nativos. A geração de código Xtensa fica desativada no computador. Os testes não exercitam o painel, a memória real sob carga de rádio, o DAC, o Bluetooth físico ou o consumo em repouso.

## Primeiro teste nas placas

1. Compile a placa escolhida em uma pasta nova e confirme RUROUNIK R64. Para o primeiro teste, use uma cópia do save habitual.
2. Abra Wonder Garden ou Fantasy Meets. Execute Restart ROM, aguarde a tela apagar em Continue / Reset All e acorde com B. Observe se a primeira imagem aparece inteira.
3. Em velocidade normal, alterne casa, relógio e menus. Vá ao parque e ao TamaDepa, observando o ritmo da saída e ouvindo os tons.
4. Compre um item, feche o jogo normalmente e confira o inventário ao reabrir. No vestido, alterne toques lentos e rápidos de A.
5. Entre AMOLED e LCD, faça Playdate, Travel e uma troca de presente. Feche a conexão e confira o App Bluetooth separadamente.

Os testes reproduzíveis estão em `tests/r64`. Os dados de entrada ficam com o proprietário das ROMs.
