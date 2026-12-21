# TamaNest R45 AMOLED 2.16 · R14 de teste para M!X

A versão é `1.12.0-r45a14`. O incremental requer os fontes da R13 AMOLED. Quem já instalou a R13 pode retomar o mesmo save.

## Instalação

1. Feche o monitor serial. Extraia o ZIP incremental por cima de `C:\TamaNest_AMOLED216` e aceite substituir os arquivos. Mantenha `build-amoled216`, `.wavie-sdk`, `.wavie-tools`, `managed_components` e `sdkconfig.amoled216`. O ZIP Fontes já contém as alterações e serve para uma instalação separada.
2. Com o Nest conectado e o layout OTA da R13, execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. A mudança de versão pode chamar o CMake. O comando reutiliza o cache, grava o aplicativo no slot inativo e atualiza a seleção OTA. Não é necessário gravar os 16 MiB.
3. Confirme a versão e abra a mesma edição em Colors. Preserve os nomes dos arquivos de 8 MiB em `roms/MIX/` e os saves no microSD. Os ZIPs não incluem ROMs.

## O que muda no M!X

- O emulador reconhece as rotinas de desenho das seis edições testadas e acelera a montagem e o envio dos pixels. Efeitos não reconhecidos continuam no interpretador. O relógio configurado permanece em 30 MHz e o tempo de incubação continua definido pelo jogo.
- O M!X usa RGB direto. O emulador também corrige a ordem de cores na memória ao retomar um estado da R13. O formato dos saves e as rotinas de gravação e exclusão continuam os mesmos.
- A espera programada para o áudio passa de 100 para 48 ms. Com o jogo acordado e o volume acima de zero, o circuito de som permanece ligado para evitar a demora ao reativá-lo. Isso pode elevar o consumo durante o uso.
- O transporte Bluetooth do ON/Meets continua o da R12. O M!X continua com jogo local.

## Conferência no aparelho

Retome a Spacy ou a 20th Anniversary. Confira a cor do fundo e dos ícones, abra e feche o menu e ofereça comida. Ouça se o som acompanha os movimentos. Para conferir o nascimento sem apagar o progresso, use uma edição sem save ou outra cópia da sua ROM com nome diferente.

No monitor serial, procure `MIX R14`. Durante uma animação em clock alto, `CPU x1.00` indica que a CPU emulada acompanha os 30 MHz de referência. A razão pode cair em repouso ou com clock reduzido. `native pixels` conta cálculos acelerados e `fallback` conta retornos ao interpretador. `audio waits` mostra quantas vezes o áudio precisou esperar no último intervalo. A ordem esperada é `RGB direct`.

Os testes no computador estão em [TESTES_R14.txt](TESTES_R14.txt). A velocidade, o áudio e a cor no AMOLED ainda precisam de validação na placa.
