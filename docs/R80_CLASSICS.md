# Rurounik R80 · Classics

Atualização da [R79](https://github.com/Rurounik/TamaNest/commit/2bf7519e036966e351c7ff5c22c4794416dbcc67) para AMOLED 2.16 e LCD 1.54. Preserva nomes de ROM, formato de save e as opções existentes do relógio e de LightSleep. O [guia anterior](R79_CLASSICS.md) traz a instalação, os CRCs aceitos e os cuidados disponíveis.

## AMOLED

- **A confirma**. **B cancela ou volta** usando a ação da ROM. No Apollo 8 e no Prince & Princess, a função equivalente é Mode. No Nikko, A corresponde ao botão direito e B ao central.
- **C curto salva e volta à lista de ROMs**. Segure C por dois segundos para o menu rápido do TamaNest. Quando a tela do Nest está apagada, o primeiro toque no botão apenas acende a tela se a ROM já estiver acordada.
- Toque na borda superior, inferior, esquerda ou direita. Vale a borda mais próxima, com uma zona neutra no centro e sem desenho de controle. O Elfin Twins tem quatro direções elétricas distintas. Os outros aparelhos recebem seus comandos originais em cada área.

| ROM | Esquerda ou cima | Direita ou baixo | A+B |
|---|---|---|---|
| Super Gyaoppi | Voltar ou relógio | Próximo | Histórico |
| Big Cat | D | A do brinquedo | D |
| Apollo 2 | Rev | Mode | Rev |
| Apollo 8 e Prince & Princess | Esquerda | Direita | — |
| Elfin Twins | Esquerda e cima separadas | Direita e baixo separadas | Relógio |
| Nikko | Botão central | Botão esquerdo | — |

## LCD

O LCD mantém a navegação física da R79, incluindo as combinações. A janela para combinar botões foi reduzida de 36 para 22 ms. Consulte **Controls** segurando C. No Elfin Twins, A e C navegam para os lados, B confirma, A+B sobe, B+C desce, A+C sai e A+B+C mostra o relógio.

## Visor e desempenho

O emulador agrupa as gravações da memória LCD antes de compor o quadro. Quando a CPU para ou o desenho estabiliza, são refeitos os pontos e indicadores alterados. Uma limpeza breve entre dois desenhos não precisa virar uma tela vazia. A primeira tela após acordar continua sendo redesenhada por inteiro. O ritmo das animações programadas, o relógio e os eventos sonoros permanecem sob controle da ROM.

O SPLB20 reconhece contagens regressivas e consultas repetidas a RAM. Calcula quantas iterações completas cabem até a próxima interrupção ou amostra de entrada. O teste de regressão compara o resultado com avanços de um microssegundo em quatro frequências. O Nikko usa o núcleo Epson e compartilha a atualização do visor.

## Artes do microSD

Extraia o pacote de artes na raiz do cartão. Use a pasta `skins/<nome da ROM sem extensão>/`. O arquivo `shell.png` emoldura a tela, `screen.png` fica sob a matriz e `icons.png` traz as formas dos indicadores controlados pela ROM. O Nikko tem apenas a matriz. No Elfin Twins, as quatro setas originais aparecem apenas se a ROM ativar os respectivos segmentos e a arte estiver disponível. As zonas de toque são invisíveis.

Selecione o tamanho 3× para ver a moldura completa. Uma moldura personalizada escolhida no menu pode prevalecer sobre a pasta da ROM. Em caso de conflito, volte à opção automática. Se alterou o nome de uma ROM, ajuste o nome da pasta da skin sem renomear o jogo que já possui save.

As referências de hardware e a organização dos segmentos vêm do [BrickEmuPy de Azya](https://github.com/azya52/BrickEmuPy/tree/dfa01d02c11601298fd0469791e097864c03b45d). A branch contém apenas o código, os testes e a documentação da revisão.

## Validação

Use `python3 -B tests/r79/check.py` no Linux. O teste aceita ainda os sete arquivos locais na ordem do guia da R79. A variável `R79_SANITIZE=1` ativa os verificadores de memória e comportamento indefinido.

No aparelho, confira a abertura, os menus e a volta à tela principal do Prince & Princess, incluindo o retorno do repouso. Teste as quatro direções e o relógio do Elfin Twins. Confira as duas placas em velocidade 1× e com o mesmo save. Os testes de software não medem o painel, o toque capacitivo nem a saída física de som.
