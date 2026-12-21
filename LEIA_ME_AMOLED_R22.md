# R22 para AMOLED 2.16 • Wonder Garden e M!X

A versão de teste é `1.12.0-r45a22`. Use a mesma versão nos dois Nests. O Incremental se aplica à R21 da AMOLED 2.16. Os ZIPs contêm fontes, testes e instruções. A compilação do aplicativo é feita no seu PC.

## Instalação sobre a R21

1. Feche o monitor serial. Extraia o **Incremental** diretamente em `C:\TamaNest_AMOLED216`, substituindo os arquivos correspondentes. Confira se `main\mix_tap.h` ficou ao lado de `main\main.c`.
2. Mantenha `build-amoled216`, `.wavie-sdk`, `.wavie-tools`, `managed_components` e `sdkconfig.amoled216`. A mudança de versão pode reconfigurar o CMake. O Ninja pode reaproveitar objetos válidos.
3. Conecte só o primeiro Nest e execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. Confira a versão em SETTINGS → UPDATE.
4. Desconecte o primeiro e conecte o segundo. Execute `MULTIBOOT_UPDATE_FAST.cmd` para usar o mesmo aplicativo já compilado. Confira a versão no segundo aparelho.

O atualizador exige o mapa de partições compatível da instalação AMOLED. Ele grava o aplicativo no slot OTA inativo e os metadados de seleção. Não é preciso apagar os 16 MB, trocar ROMs ou recriar os saves. Para compilar sem gravar, use `MULTIBOOT_BUILD_INCREMENTAL.cmd`.

O pacote **Fontes** serve para uma pasta separada. A primeira compilação nessa pasta usa `MULTIBOOT_BUILD.cmd`. Escolha apenas um pacote.

## Teste do M!X

1. Abra um M!X em cada Nest. Para o primeiro teste, use dois pets com saves independentes e selecione Playdate em ambos.
2. Espere aparecerem os corações nas duas telas. Confirme com B em **um** dos Nests. Ouça o som do botão e confira se a visita aparece nos dois. O Bluetooth é automático.
3. Volte ao jogo e faça outra tentativa, confirmando no outro aparelho. Experimente também cancelar com C durante a procura e entrar de novo.

A confirmação fica pendente se o Bluetooth ainda está procurando o outro Nest. O limite dessa espera é 5,5 s de jogo. Quando o canal está pronto, o Nest no papel de periférico aguarda até 380 ms para dar prioridade ao outro se os dois confirmarem juntos. Esses papéis são automáticos. A espera acontece antes da entrega do botão à ROM. Se a outra ROM já iniciou a conversa, a confirmação concorrente é descartada.

A CPU do M!X continua rodando durante a procura. Só o temporizador de comunicação recebe mais margem durante a negociação inicial. O primeiro pacote pode ficar até 8 ms na fila para reunir os bytes produzidos em duas etapas. Os bytes, respostas, escolhas e verificações continuam vindo dos jogos.

O áudio reconhece a confirmação de quatro notas que o próprio jogo tocou ao entrar. Se os dois primeiros ataques e a pausa coincidem na tela dos corações, o áudio termina o toque no ritmo gravado. Uma sequência diferente segue os eventos normais. O ajuste de reprodução fica restrito à sessão de conexão. Os filtros, a velocidade de jogo, o timbre escolhido e os saves do M!X foram preservados.

## Teste do Wonder Garden

Abra o mesmo save e observe quarto → quintal → relógio → quarto com B. Teste também os ícones e o menu de comida, com o tamanho e o filtro que já usa. Para conferir a volta do repouso, deixe o LCD do jogo apagar e acorde o pet.

A primeira imagem e o despertar mantêm o caminho da R21. Nas mudanças grandes, a R22 prepara todas as linhas ampliadas e filtradas antes do primeiro envio. Linhas idênticas de um mesmo pixel usam uma única cópia. A memória externa serve para a preparação. O painel recebe apenas os buffers internos de 12 KiB. Com pouca memória, durante o empréstimo de memória ao Bluetooth ou na recuperação de um erro, a R22 mantém a transferência da R21.

O teste em PC verifica os pixels preparados. A placa não disponibiliza à aplicação o sinal de sincronismo do painel. Ainda é preciso conferir no AMOLED se a varredura visível desapareceu.

## Se algo falhar

Um log serial de um aparelho já ajuda. Capture desde a entrada no jogo até a falha. No M!X, anote as edições e qual Nest recebeu B. Procure `MIX R22`, `peer RAM preflight`, `Peer channel ready`, `B delivered` e os totais de TX e RX. A indicação `B delivered` só aparece no Nest que entregou o comando à ROM.

No Wonder Garden, `WG22 | prepared lines 1` indica que a preparação foi ativada. `staged` conta envios preparados, `compose` mede a preparação e `submit` mede a submissão das faixas antes da espera final. `paint` inclui a espera. Esses tempos são de software. Um vídeo curto de B → B ajuda a distinguir uma transição do jogo da varredura física.
