# Rurounik R45 AMOLED 2.16 · R13 de teste

Versão `1.12.0-r45a13` para ESP32-S3-Touch-AMOLED-2.16. O patch incremental parte da R12 AMOLED, tanto do ZIP quanto da branch `release-amoled-r12`. A versão completa já contém o patch.

## Como instalar

1. Feche o monitor serial. Extraia o incremental em `C:\TamaNest_AMOLED216`, substituindo os arquivos correspondentes. Mantenha `build-amoled216`, `.wavie-sdk`, `.wavie-tools`, `managed_components` e `sdkconfig.amoled216`.
2. Com um Nest já configurado para o OTA da R12 conectado, execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. Confira a versão `1.12.0-r45a13`. O CMake pode reconfigurar a versão. O comando reaproveita a pasta de compilação e o atualizador grava o aplicativo no slot inativo e os metadados de seleção OTA. A tabela de partições segue igual.
3. No microSD, crie `roms/MIX/` e coloque os arquivos `.bin` de 8 MiB descompactados. Mantenha um nome único por arquivo e conserve o nome para reencontrar o save. O pacote de código não inclui ROMs.
4. Abra Colors e escolha TMGC M!X. Com uma única edição o jogo aparece diretamente. Com duas ou mais, selecione a edição no grupo. O reconhecimento usa o vetor inicial de cada ROM.

## Conferência no aparelho

- Comece pela Melody. Espere a música de abertura, ajuste data e hora com A e B, escolha o nome e confirme. Espere o ovo chocar. Confira o som e as bordas da imagem.
- Use A para abrir o menu e C para sair. Volte ao launcher pelo menu rápido. Reabra a mesma edição e confira a retomada. Abra outra edição para conferir a separação dos saves.
- As seis edições reconhecidas são Melody, Spacy, 20th Anniversary, Sanrio, Dream e Gift.

## Escopo

O perfil M!X usa o S1C33 dos Colors. Ele tem mapa de memória, temporizadores, interrupções, portas, relógio, leitura da bateria, áudio e janela do LCD próprios. Os 32 KiB adicionais de RAM do jogo ficam na PSRAM reservada para o estado dos Colors. O formato do estado dos outros aparelhos foi preservado. O perfil usa 30 MHz como estimativa. A frequência e o som ainda precisam de comparação com o aparelho físico.

O teste local executa as ROMs no computador, com as rotinas de identificação, armazenamento paginado e captura/restauração de estado do firmware. A gravação no microSD e o funcionamento na placa precisam de validação física. O M!X ainda não tem conexão entre Nests, DLC ou EZTOOLS. O código de conexão ON/Meets continua o da R12.

Para repetir os testes no Linux com Python 3 e GCC, execute `python3 tests/mix_local.py` para o teste sintético ou `python3 tests/mix_local.py /caminho/para/MIX/*.bin` para incluir as ROMs locais. Os resultados desta revisão estão em [TESTES_R13.txt](TESTES_R13.txt).
