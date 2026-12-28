# Testes locais do ON/Meets

Execute a partir da raiz da R64 em Linux com Bash, compilador C compatível com GCC, Python 3.10 ou mais recente, sed e as ferramentas POSIX usuais. Os testes usam os seus próprios arquivos. Cada script cria uma pasta temporária para os resultados e preserva os arquivos de entrada.

## Navegação, retomada e primeiro quadro

Use um save com o personagem na sala e acesso aos destinos. O terceiro argumento, opcional, é um save no início do minigame do vestido.

```bash
bash tests/r64/check.sh "$ROM" "$SALA" "$VESTIDO"
```

O teste compara arquivos finais com e sem interrupções da composição, confere os pixels no momento da captura e depois de cada entrega, exercita os três modos e verifica a retomada após Restart ROM. O roteiro de vestido envia 97 toques em A. Os roteiros dependem da edição, da idade e dos menus disponíveis.

## Compra

Para o Wonder Garden, use um save no item ACTIVITY RM da loja, com saldo disponível. Para o Fantasy Meets em inglês, use a confirmação de troca de ambiente com NO selecionado. Em ambos os casos o primeiro item da loja de brinquedos deve ser o patinete.

```bash
bash tests/r64/item.sh "$ON" "$LOJA_ON" 412212000000440004
bash tests/r64/item.sh "$MEETS" "$LOJA_MEETS" 4412212000000440004
```

O executável `words` conserva a chamada individual da Wavie. O `replay` habilita o agrupamento. O campo `span` mede o intervalo de programação em milissegundos do jogo. O campo `words` conta palavras de dois bytes agrupadas. A segunda execução de `replay` força uma sessão de rádio e exige zero palavras agrupadas.

## Conexões

```bash
STEP_MS=2 bash tests/r64/radio/check.sh "$ON" "$SALA_ON" "$MEETS" "$SALA_MEETS"
```

O segundo modo inclui a retomada em WAITING e a troca de presente. Acrescente à chamada anterior, nessa ordem, um save do ON na sala com o patinete disponível e dois saves na espera de conexão, ON primeiro. Para testar o passo menor, use `STEP_MS=1`.

A simulação usa duas instâncias independentes da CPU, da ponte de comunicação e do MixAir. Mantém o tradutor de código Xtensa desligado. O adaptador Linux troca as barreiras de instrução por uma interrupção do teste apenas na cópia temporária. As funções de transporte de rádio e telefone são simuladas. A confirmação final depende de dois aparelhos e de um telefone.

## Reprodução de uma sequência

```bash
bash tests/r64/build.sh /tmp/r64-local
FRAME_TIMES=1 TONES=1 /tmp/r64-local/replay "$ROM" "$SALA" /tmp/r64-local/fim.sav 12500 0200200200102441
```

Use um diretório de saída novo. A sequência usa 0 para aguardar, 1 para A, 2 para B e 4 para C. O primeiro comando ocorre aos 2.000 ms, com 120 ms de pressão a cada 800 ms. Ajuste com `FIRST_MS`, `HELD_MS` e `GAP_MS`. A referência de 34 cenas requer os estados privados usados no desenvolvimento. As assinaturas variam com os personagens e as condições do save.
