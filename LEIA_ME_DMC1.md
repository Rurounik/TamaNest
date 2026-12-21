# Rurounik R45 · AMOLED 2.16 · R26 DMC1

Versão de teste **1.12.0-r45a26-dmc1** para a Waveshare ESP32-S3-Touch-AMOLED-2.16. A base é a R26 com a compatibilidade de presentes ON/Meets. O Digimon Color usa um núcleo próprio. Os arquivos de código não contêm os dumps do Digimon.

## Instalação no Windows

1. Se o projeto já está na R25 ou R26 original do AMOLED, feche o monitor serial e extraia o **Incremental** diretamente em `C:\TamaNest_AMOLED216`. Mantenha as pastas de build, SDK, ferramentas e componentes instalados. O incremental inclui as mudanças da R26 para quem vem da R25.
2. Se preferir começar em outra pasta, extraia o pacote **Fontes** e execute `MULTIBOOT_BUILD.cmd` nela. Escolha apenas um dos dois pacotes de código.
3. Extraia o pacote **microSD** na raiz do cartão. Confira os caminhos `bios/internal_rom_221017A.bin` e `roms/DMC/DMC_V1_Base.bin`. Evite duplicar a pasta roms. Quem já tem as mesmas imagens no cartão pode mantê-las onde estão e acrescentar a BIOS. O menu ignora arquivos com nomes repetidos.
4. Para atualizar um aparelho com o esquema OTA AMOLED atual, conecte apenas ele e execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. Os scripts existentes verificam o modelo, a versão e o tamanho do aplicativo. A tabela de partições e os arquivos CMD permanecem iguais aos da R26.
5. No menu principal, abra **ABOUT & CREDITS** e confira **R26 + DMC1 MODIFIED**. Em **COLOUR TMGC → DIGIMON COLOR**, selecione a edição. Se houver uma única ROM do grupo, ela aparece diretamente na lista de cores.

A compilação para ESP32-S3 usa o ESP-IDF 6.1. Este pacote contém código-fonte e testes de computador. O executável para gravação e as medições em placa ainda dependem da compilação e do teste físico.

## Primeira partida

A V1 e a V2 fornecidas já têm registros na memória do jogo. A opção japonesa **ロード** carrega o progresso. **リセット** abre a confirmação de reinício. Para manter os dados recebidos, escolha a primeira opção. O relógio usa **A** para horas, **B** para minutos e **C** para confirmar. O ajuste segue a própria ROM.

| Ação | Comando |
| --- | --- |
| Percorrer opções e confirmar | A e B |
| Voltar ou confirmar o relógio | Toque em C e solte |
| Abrir o Quick Menu | Segure C sozinho por 2 segundos |
| Alterar a escala | SIZE alterna 4× centralizado e 5× em tela cheia |
| Salvar e continuar | SAVE NOW |
| Reiniciar o aparelho virtual mantendo a memória gravada pelo jogo | RESTART ROM |
| Guardar o estado e voltar à lista | SAVE AND EXIT |
| Acordar a tela do jogo | Toque em um dos três botões |

O LCD virtual tem 96 × 96 pixels. O painel usa escala inteira. O ajuste de tamanho feito no Quick Menu vale para a sessão. O núcleo usa os filtros de tela do launcher e encaminha os eventos do buzzer para a fila de áudio do projeto. O toque curto em C é entregue ao soltar, evitando que abrir o menu confirme ações sem querer.

## Progresso e arquivos

- O núcleo identifica cada imagem pelo conteúdo e valida a ROM interna de 64 KiB e a externa de 8 MiB. A DMC1 está configurada para os oito dumps recebidos. Edições alteradas podem ser recusadas.
- O arquivo `saves/DMC_V1_Base.sav`, por exemplo, contém CPU, RAM, temporizadores, controlador LCD e os dados graváveis da flash virtual. O nome segue a ROM. Mantenha o mesmo nome para continuar a partida.
- O emulador grava o estado a cada 60 segundos durante a sessão e ao usar SAVE AND EXIT. Um arquivo temporário permite concluir uma troca interrompida no cartão. A miniatura da lista usa o centro da tela de saída. A ROM do cartão é aberta somente para leitura.
- O relógio continua durante o repouso da tela. A partida fica pausada no Quick Menu e depois de sair. O tempo fora da sessão não é reposto.
- A emulação local inclui cuidados e treino. As batalhas por conexão entre aparelhos não foram implementadas. A compatibilidade de Godzilla, Monster Hunter e Xros Wars com a ROM interna 221017A usa adaptações experimentais. Os testes não cobrem todas as evoluções e eventos.

## Diagnóstico

| Mensagem | O que conferir |
| --- | --- |
| CHECK BIOS FOLDER | Nome e conteúdo de `bios/internal_rom_221017A.bin` |
| UNKNOWN DMC ROM | Tamanho e integridade da imagem externa |
| BAD DMC SAVE | A edição, a versão ou o conteúdo do estado divergem. O arquivo é preservado. |
| SAVE FAILED | Espaço livre e gravação no microSD |
| DMC STOPPED | O log USB informa o endereço da parada. O último estado gravado é mantido. |

## Repetir os testes

No Linux com Python 3, GCC e G++ com C++20, execute na raiz do projeto, ajustando o ponto de montagem do cartão.

```sh
python3 tests/dmc_test.py /media/sd/bios/internal_rom_221017A.bin /media/sd/roms/DMC --captures /tmp/dmc-frames
python3 -m unittest discover -s tests -p 'test_*.py'
python3 -m unittest test_update_fast
```

As imagens produzidas pelo teste são quadros RGB do emulador. O teste usa diretórios temporários para os estados. Consulte [TESTES_DMC1.txt](TESTES_DMC1.txt) e [origem do núcleo](components/dmc/ORIGIN.md). As instruções específicas da R26 sobre presentes entre jogos continuam em [LEIA_ME_AMOLED_R26.md](LEIA_ME_AMOLED_R26.md).
