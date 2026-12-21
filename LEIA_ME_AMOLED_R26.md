# TamaNest AMOLED 2.16 · R26

A versão **1.12.0-r45a26** permite enviar e receber presentes pelo Item Trade entre Meets e ON. Use as ROMs e os saves existentes. O menu continua sendo o do jogo.

## Atualização sobre a R25

1. Feche o monitor serial e extraia o ZIP **Incremental** na raiz de `C:\TamaNest_AMOLED216`, substituindo os arquivos. Confira se `components\t18_core\t18gift.h` apareceu nessa pasta do projeto.
2. Mantenha `build-amoled216`, `.wavie-sdk`, `.wavie-tools`, `managed_components` e `sdkconfig.amoled216`. O CMake pode reconfigurar uma vez por causa da versão. O Ninja aproveita os objetos válidos.
3. Conecte só o primeiro Nest. Execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd` para compilar e atualizar. Verifique **1.12.0-r45a26** em SETTINGS → UPDATE.
4. Troque de Nest e rode `MULTIBOOT_UPDATE_FAST.cmd`. Ele reaproveita a mesma compilação no segundo aparelho. Confira a versão nos dois.

Esses CMDs usam a instalação AMOLED com partições OTA compatíveis. Gravam o aplicativo no slot inativo e os metadados de seleção, sem apagar os 16 MB. Para apenas compilar, rode `MULTIBOOT_BUILD_INCREMENTAL.cmd`.

O pacote **Fontes** contém o projeto completo para uma pasta nova. Use `MULTIBOOT_BUILD.cmd` na primeira compilação. A pasta do LCD 1.54 deve ficar separada.

## Teste nos dois Nests

1. Com os dois jogos abertos, entre em Connection → Tamagotchi ou Tama Meets. Escolha Gift ou Item Trade, conforme a edição.
2. Escolha enviar em um Nest e receber no outro. Selecione um patinete ou um VR Set de que tenha uma unidade.
3. Com ambos na tela de espera, confirme com um toque curto em B em apenas um Nest. Espere os dois voltarem ao quarto.
4. Em Item Box → Item, confira se a unidade saiu de quem enviou e chegou ao outro. Salve e reabra para confirmar. Inverta os papéis e devolva o presente.

O modo entre aparelhos usa ESP-NOW no canal 6. Teste com os dois Nests de confiança, longe de outras sessões ativas. App → Gift/Download e Online usam Bluetooth LE. Nenhum botão ou menu adicional foi criado.

## O que mudou

Na R25 o ON recebia o pacote completo e recusava a edição do parceiro no início da troca. A R26 reconhece a rotina do ON e apresenta o indicador de compatibilidade somente na leitura que verifica o parceiro nas operações de envio e recebimento de presentes. A camada preserva os bytes do pacote, os identificadores, as quantidades e o formato dos saves. Cada jogo continua decidindo se o item pode ser enviado ou recebido.

No Sanrio traduzido testado, a frase de despedida ocupava 31 caracteres. Ao paginar o texto, o jogo lia um byte que sobrava na memória e voltava a um balão vazio. O core reconhece essa frase e a rotina de exibição e fornece o fim de texto correto nessa leitura. O arquivo da ROM permanece intacto.

Os testes em Linux executaram os jogos com rádio simulado. Veja [os resultados](TESTES_R26.txt). Ainda falta validar a compilação ESP-IDF e o funcionamento físico nos dois Nests.
