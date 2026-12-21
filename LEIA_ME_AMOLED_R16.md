# TamaNest AMOLED 2.16 · R45 · R16 para ON e Meets

Versão de teste `1.12.0-r45a16`. Este pacote inclui o código e os testes. A compilação do aplicativo para o ESP32-S3 é feita no seu ambiente Windows. O M!X da R15 continua em Colors. As ROMs, os saves e a tabela de partições permanecem como estão.

## Atualizar os dois Nests

1. Se a pasta já contém a **R15 AMOLED**, extraia o **Incremental** diretamente em `C:\TamaNest_AMOLED216`, aceitando substituir os arquivos. Confira se `main\main.c` ficou junto de `main\t18_game.c`. Para uma instalação separada ou uma base mais antiga, use apenas o ZIP **Fontes**.
2. Mantenha `build-amoled216`, `.wavie-sdk`, `.wavie-tools`, `managed_components` e `sdkconfig.amoled216`. Feche o monitor serial. Conecte o primeiro Nest e execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`.
3. O CMake pode reconfigurar a versão. O Ninja reutiliza os objetos válidos. O atualizador confere a versão, o aplicativo e as partições antes de escrever no slot OTA inativo e atualizar os metadados de inicialização. Não é preciso apagar a flash nem gravar os 16 MiB.
4. Confira `1.12.0-r45a16`, desconecte o primeiro e conecte o segundo. Use `MULTIBOOT_UPDATE_FAST.cmd` para instalar o aplicativo já validado. A atualização rápida requer o layout AMOLED compatível.

## O que mudou

- **Som.** O temporizador do ON/Meets agora descarta níveis PWM constantes. A fila confirma mudanças de frequência por 1 ms emulado e conserva a hora de início da nota. O silêncio entra imediatamente. A reserva para um bipe completo é de 32 ms. Uma nota inicial ainda em andamento pode usar 96 ms. Se o jogo parar durante uma espera de comunicação e o áudio acabar, a última nota se apaga suavemente.
- **PIEZO.** O perfil original do ON/Meets agora usa entrada e saída de 1 ms e reduz os harmônicos acima de 6 kHz. É o padrão quando não há preferência gravada. A R15 podia representar ENHANCED pela ausência de uma chave. Se esse era o seu perfil, selecione-o uma vez em AUDIO. A R16 passa a guardar a escolha também no M!X. Com a tela ativa e som habilitado, o codec fica pronto para o primeiro bipe. Isso pode aumentar o consumo.
- **Quadros e botões.** A entrega de cada quadro elimina uma cópia intermediária de 32 KiB. A tela pode usar o primeiro quadro válido ao acordar. Os botões são consultados a cada tick durante o uso ativo. A fila conserva os mínimos de 32 ms pressionado e 16 ms solto. O modo de repouso continua usando a interrupção de botão.
- **FAST MENUS.** A aceleração do desenho começa quando o emulador recebe a tecla e termina com o primeiro quadro alterado, a espera do jogo ou o limite de 300 ms. A aceleração de gravação da flash do jogo continua separada. Durante a comunicação entre Nests, o temporizador, a CPU e as gravações usam o ritmo nativo da R12.
- **Bluetooth LE.** A abertura do receptor durante o nascimento ou no quarto reconhecido deixa de iniciar sozinha a procura. Entrar na conexão da ROM ou enviar dados continua acionando a ponte. Em caso de pouca RAM, a tela pode ceder a segunda faixa DMA entre desenhos. A primeira continua ativa. Após a volta ao quarto, a ponte permite confirmar os últimos dados e libera a memória. Não há menu novo. A conexão com aplicativos de celular continua separada.
- **EZTOOLS.** EZGOTCHI e EZCARE verificam a situação do pet ao aplicar a alteração e conferem o resultado. No quarto reconhecido, use o pet acordado em x1, sem conexão ou evolução em curso. EZGROW prepara um estágio por vez e preserva a idade quando a evolução já venceu. A ROM decide o personagem e executa a cena. Se o jogo não permitir identificar os dados necessários, a escrita é recusada.

## Teste recomendado no aparelho

1. Abra Fantasy Meets ou ON Wonder Garden. Ouça a melodia, os bipes curtos, os intervalos ao navegar e o som de alimentação. Para conferir o nascimento sem excluir seu progresso, use outra cópia da sua imagem com um nome diferente.
2. Com saves independentes, entre em Playdate pelo menu de cada ROM. Quando os dois estiverem esperando, aperte B em apenas um. Espere a cena e a volta ao quarto. Reabra a conexão sem reiniciar. Se disponíveis, confira também Item Trade e Travel.
3. Teste os EZTOOLS fora da conexão. Espere a animação de cada evolução terminar antes de tentar a próxima.
4. Se algo falhar, um log de apenas um Nest já ajuda. Inclua a edição, o modo, o perfil de áudio e quem iniciou. As linhas `ON/Meets R16` informam a espera inicial, blocos curtos de áudio, fila cheia e empréstimo de memória. `NestIR: R12` continua identificando a proteção de respostas do protocolo.

As medições e os limites dos testes ficam em [TESTES_R16.txt](TESTES_R16.txt).
