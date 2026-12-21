# TamaNest R45 · AMOLED 2.16 · M!X R15

A versão de teste é `1.12.0-r45a15`. O pacote Incremental se aplica à R14 AMOLED. O pacote Fontes contém o projeto completo para uma instalação separada. Use apenas um deles.

## Atualize os dois Nests

1. Feche o monitor serial e extraia o **Incremental** em `C:\TamaNest_AMOLED216`, substituindo os arquivos correspondentes. O arquivo `main\mix_pet.h` deve ficar junto de `main\main.c`. Mantenha `build-amoled216`, `.wavie-sdk`, `.wavie-tools`, `managed_components` e `sdkconfig.amoled216`.
2. Com o primeiro Nest conectado, execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. O CMake pode reconfigurar o projeto pela mudança de versão. O comando reaproveita os objetos válidos, grava o aplicativo no slot OTA inativo e atualiza os metadados OTA. O layout compatível da R14 é necessário. Não faça erase nem grave os 16 MiB.
3. Confirme a versão. Desconecte o primeiro e conecte o segundo. Execute `MULTIBOOT_UPDATE_FAST.cmd` para reutilizar o aplicativo já compilado e validado.
4. Em Colors, abra TMGC M!X. Mantenha o nome de cada imagem de 8 MiB em `roms/MIX/` e os saves existentes no microSD. Os pacotes contêm código-fonte e testes. ROMs e firmware compilado ficam fora dos ZIPs.

## Confira primeiro o som

Retome a 20th Anniversary, abra o menu, dê comida e ouça a música e os intervalos entre as notas. Para conferir o nascimento sem apagar seu progresso, use uma cópia da sua própria ROM com outro nome.

A R14 interpretava como 937 Hz uma pausa do temporizador. A R15 silencia essa combinação e confirma mudanças de frequência por 1 ms emulado antes de enviá-las à fila com a marca de tempo original. As pausas entram imediatamente. O áudio segue os ciclos executados, mesmo quando o relógio do jogo recupera tempo perdido. A espera de referência é 48 ms. A primeira nota ainda em andamento pode usar uma reserva de 96 ms.

O perfil PIEZO atenua os harmônicos agudos do M!X acima de 6 kHz. É o padrão para uma edição reconhecida sem preferência salva. Se o seu jogo já tinha outra escolha, selecione PIEZO em AUDIO para ouvir esse ajuste. As correções do temporizador e da fila valem para todos os perfis.

## Conexões nativas

Use dois saves independentes para o primeiro teste. No menu de conexão da ROM, escolha a primeira opção de conexão com outro M!X. Deixe os dois chegarem à tela de espera e, se necessário, aperte B em apenas um para iniciar. O Bluetooth LE acompanha a porta de comunicação da ROM. O Nest não exige um novo menu nem pareamento manual.

| Atividade | Primeiro Nest | Segundo Nest |
| --- | --- | --- |
| Playdate | Brincar | Brincar |
| Fortune | Adivinhação | Adivinhação |
| Item Trade | Dar e selecionar um item disponível | Receber |
| Convite da Gift | Segunda opção após liberar o passeio | Item Trade e depois Receber |
| Propose | Propor com um adulto | Propor com outro adulto compatível |

A Gift tem um convite no lugar de Fortune. Cada ROM controla o que está disponível, inclusive requisitos de idade e compatibilidade. Para cancelar, use a saída normal da ROM. Aguarde a volta ao jogo antes de tentar novamente. O teste automatizado cobre pares da mesma edição. A compatibilidade entre edições diferentes ou entre M!X e ON/Meets continua em aberto. O modo de celular MyMeets permanece no ON/Meets. O M!X não ganhou emulação de celular, PC ou DLC.

## EZTOOLS e controles

Com o pet acordado no quarto, fora de cenas ou conexões e em velocidade x1, segure C por dois segundos e abra EZTOOLS. Os EZTOOLS só alteram os dados quando o vetor de inicialização e a assinatura da página de vetores correspondem a um dos seis perfis reconhecidos.

- **EZGOTCHI** ajusta os pontos de 0 até 65.535.
- **EZCARE** completa a fome e a felicidade de acordo com o estágio. O tratamento de doença continua com o jogo.
- **EZGROW** prepara o próximo estágio. A ROM escolhe a evolução e executa a animação. Aguarde a cena terminar antes de usar novamente. Uma evolução já pendente fica a cargo da ROM.

As barras de fome e felicidade acompanham o estágio. O M!X usa a fila de botões do ON/Meets, com leitura mais frequente enquanto o jogo está ativo. FAST MENUS vem ligado com preferência própria e acelera o desenho após o toque até a primeira janela concluída ou 300 ms emulados. O jogo volta à velocidade normal durante a conexão. A R15 preserva a ordem RGB, o formato dos saves e as rotinas de gravação rápida da R14.

## Diagnóstico

Se houver falha, o log de um Nest já ajuda. Registre desde a abertura do jogo até o retorno ao quarto, indicando a edição, a operação, o lado que iniciou a conexão e o perfil de áudio.

- `MIX R15` mostra o ritmo da CPU, operações aceleradas e retornos ao interpretador. `audio waits` conta blocos de espera antes de tocar. `starved` conta blocos com tempo insuficiente durante uma nota. `full` registra tentativas de escrita com a fila cheia.
- `UART open` e `UART closed` delimitam a sessão. Durante a conexão, o segundo buffer de tela é cedido para o Bluetooth. A exibição usa um buffer até a liberação do rádio.
- `NestIR` identifica a camada BLE compartilhada. As etiquetas R06 e R12 ainda aparecem nessa camada. Confira a memória em `peer RAM preflight`, os totais TX/RX e as filas pendentes no encerramento.

Os [testes da R15](TESTES_R15.txt) foram executados em computador. Falta validar o binário ESP32-S3, o alto-falante, a fluidez e o rádio em duas placas reais.
