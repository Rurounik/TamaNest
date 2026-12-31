# Rurounik R79 · Classics

Versão de teste sobre a [R78](https://github.com/Rurounik/TamaNest/tree/f399d6a0b52144dc7353b4c29d6cf2a1405fe8f7). A R79 acrescenta seis aparelhos Sunplus SPLB20 e o Nikko da família Epson E0C6200. Os dois modelos do TamaNest usam o mesmo núcleo de emulação e os mesmos formatos de save.

## Instalação

1. Faça uma cópia dos saves do microSD e anote as preferências. A imagem completa para ESPConnect é gravada no endereço `0x0` e pode redefinir a configuração interna. Use somente a imagem da sua placa, AMOLED 2.16 ou LCD 1.54. Remova a outra da seleção de gravação.
2. Para compilar com a árvore completa da R78, extraia o incremental na raiz do projeto substituindo os arquivos. Também é possível usar diretamente a [branch Classics](https://github.com/Rurounik/TamaNest/tree/Classics). Use `01_BUILD_AMOLED.cmd` ou `01_BUILD_LCD.cmd` para uma placa e `01_BUILD_INCREMENTAL.cmd` para ambas. O primeiro build depois da mudança do CMake pode recompilar mais componentes.
3. Quem já usa o layout da R78 e quer atualizar apenas o aplicativo por USB pode usar `FAST_UPDATE.cmd` no AMOLED ou `FAST_UPDATE_LCD.cmd` no LCD. A imagem completa de ESPConnect não serve para gravar em um slot de aplicativo.
4. Coloque seus arquivos `.bin` em `/roms/CLASSIC OTHER/` no microSD. O scanner identifica os dumps da tabela pelo conteúdo e a organização automática pode mover os arquivos reconhecidos. Dê a cada um um nome diferente e estável para preservar o vínculo com o save. Nenhuma ROM acompanha a atualização.

## Controles

Segure **C** por dois segundos para abrir o menu rápido e consulte **Controls**. Toques curtos continuam no jogo. O LCD usa botões físicos. O AMOLED aceita também as áreas de toque da tela.

| Aparelho | CRC32 da ROM | A | B | C | Combinações |
|---|---|---|---|---|---|
| Super Gyaoppi 9 in 1 | C000FCE7 | Mudar | Confirmar | Relógio ou voltar | A+B+C histórico |
| Big Cat 9 in 1 | 45298004 | A | B | C | A+C botão D |
| Apollo 2 in 1 | F5FEBE97 | Mode | Enter | Exit | A+C Rev |
| Apollo 8 in 1 | 00F3994B | Esquerda | Enter | Direita | A+C Mode |
| Apollo Prince & Princess | 9EE37F2D | Esquerda | Enter | Direita | A+C Mode |
| Elfin Twins | C0D2D738 | Esquerda | Enter | Direita | A+B subir, B+C descer, A+C sair, A+B+C relógio |
| Nikko | 2228B081 | Esquerda | Centro | Direita | Três botões nativos |

As seis ROMs SPLB20 têm 32 KiB cada. A do Nikko tem 12 KiB. O tamanho sozinho não identifica o jogo.

No AMOLED, toque à esquerda, ao centro ou à direita para A, B ou C. No Big Cat e nos três Apollo, o terço superior equivale a A+C. No Elfin Twins, a faixa superior tem sair, subir e relógio, nessa ordem. A faixa central tem esquerda, confirmar e direita. A inferior serve para descer.

**Prince & Princess** usa inglês por padrão. A opção **Next Reset** alterna EN e CH no próximo reinício da ROM. A retomada do save preserva o idioma em uso. Faça um backup antes de escolher **Restart ROM**, pois essa ação reinicia o progresso.

## O que foi integrado

- Biblioteca de ROMs, menu rápido, ajustes de velocidade, som, paletas, bordas, skins, captura, retomada e backups do fluxo Classic. A prévia usa os pontos da tela. O recorte do pet depende da cena.
- Mapeamento da matriz de cada aparelho. Os indicadores externos do SPLB20 têm pictogramas próprios. É possível ocultá-los ou usar uma skin compatível. O Nikko usa matriz de 32 × 20.
- Relógio e sincronização nos sete perfis. A sincronização espera o relógio da ROM avançar, para evitar interferência no acerto manual.
- LightSleep nos sete perfis pelo gerenciamento de energia da R78. Na bateria, em velocidade normal, com tela apagada e sem som, entrada ou trabalho pendente, a tarefa pode aguardar até 250 ms por vez. O núcleo contabiliza o tempo decorrido em passos pequenos e força a atualização do quadro ao acordar. Alimentação USB e tarefas ativas podem impedir o repouso.
- Super Gyaoppi, Big Cat e os três Apollo têm leitura de idade, fome e humor e **EZCARE** para os dois medidores. Elfin Twins tem idade, fome e **EZCARE FOOD**. Use na tela normal com o pet ativo e o menu do jogo fechado. O código evita alterar estados incompatíveis. As posições de memória são específicas dos dumps conhecidos.
- O Nikko mantém os cuidados e o treino nativos. Os campos de saúde do Nikko, o humor do Elfin Twins e alterações de crescimento, pontos ou erros de cuidado não foram mapeados com segurança. Essas ações ficam fora do menu.

## Comunicação

Os sete perfis de referência descrevem entradas diretas e não definem um periférico de troca entre aparelhos. Não foi identificado um protocolo de conexão para expor via ESP-NOW. A R79 preserva a implementação da R78 para os núcleos com comunicação. A cobertura de testes de software desses núcleos não certifica alcance ou pareamento por rádio.

## Conferência

`python3 -B tests/r79/check.py` roda no Linux com GCC e binutils sem precisar de ROMs. Para exercitar os jogos, acrescente os sete caminhos locais na ordem da tabela. A opção de ambiente `R79_SANITIZE=1` ativa AddressSanitizer e UndefinedBehaviorSanitizer. Testes com arquivos particulares ficam fora da CI.

O teste confere a distribuição dos pixels e indicadores, os botões e as áreas de toque. Com as ROMs, exercita inicialização, som gerado pelo núcleo, relógio, controles, desenho, retomada, rejeição de saves inválidos e equivalência de execução em blocos curtos ou agrupados. A CI compila cada placa com ESP-IDF 6.1, repete a compilação incremental e compara as imagens.

### Roteiro para as duas placas

1. Abrir cada pet, ajustar a hora, confirmar botões e combinações, escutar o início e repetir a entrada e saída do menu rápido. No AMOLED, repetir pelo toque.
2. Trocar a paleta, aplicar uma skin, conferir ícones, capturar a imagem e reabrir pelo seletor. Alternar um SPLB20, o Nikko e um Classic anterior.
3. Com o pet ativo, salvar, retomar e verificar hora, fase de vida e indicadores. Nos seis SPLB20, testar EZCARE na tela normal e observar os medidores na própria ROM.
4. Desconectar o USB, usar velocidade 1× e apagar a tela. Verificar consumo, alertas, horário após 10 minutos e após uma noite, primeiro quadro e primeiro botão ao acordar. Medir fluidez e ouvir o alto-falante nas animações.
5. Para regressão de rádio, testar em dois aparelhos um par já suportado, como D-Ark e Pendulum Color. O teste de bancada continua necessário.

Referência de hardware e disposição do LCD — [BrickEmuPy, de Azya, revisão dfa01d0](https://github.com/azya52/BrickEmuPy/tree/dfa01d02c11601298fd0469791e097864c03b45d) sob CC0-1.0. A R79 usa um núcleo C para SPLB20 e o emulador Epson do TamaNest para Nikko.
