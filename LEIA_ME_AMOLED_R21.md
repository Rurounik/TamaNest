# R21 para Wonder Garden na AMOLED 2.16

A versão `1.12.0-r45a21` trata a tela preta ao abrir o Wonder Garden com o áudio e os botões ainda funcionando. A R21 preserva o save e a ROM. Nenhum novo menu foi adicionado.

## Instalar sobre a R20 ou R19

1. Feche o monitor serial. Extraia o ZIP **Incremental** diretamente em `C:\TamaNest_AMOLED216`, na pasta que contém os CMDs. Aceite substituir os arquivos.
2. Preserve `build-amoled216`, `.wavie-sdk`, `.wavie-tools`, `managed_components` e `sdkconfig.amoled216`. Mantenha a ROM, o cartão e o save atuais.
3. Conecte o Nest e execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. A mudança de versão e das opções de link exige reconfigurar o CMake. O Ninja reaproveita os objetos válidos. A gravação usa o slot OTA inativo e os metadados de seleção, sem apagar os 16 MB.
4. Confira `1.12.0-r45a21` em SETTINGS → UPDATE. Abra a mesma ROM do Wonder Garden. Se o pet estiver dormindo, use B para acordar como de costume.

Para só compilar, use `MULTIBOOT_BUILD_INCREMENTAL.cmd`. O ZIP **Fontes** é uma alternativa para uma pasta separada. Nesse caso a primeira compilação usa `MULTIBOOT_BUILD.cmd`. Os pacotes contêm código-fonte para compilar localmente.

## O que mudou

O primeiro quadro do Wonder Garden podia seguir um caminho de vídeo específico da R20. A R21 remove os dois interceptadores de SPI e o buffer extra de 450 KiB. O emulador guarda uma cópia própria da imagem completa de 128 × 128 pixels antes de entregá-la à tarefa de tela. O painel volta a receber dados pelos buffers internos de 12 KiB usados na R19.

A primeira imagem com conteúdo força uma atualização completa da área de jogo. Se o driver informar uma falha no envio, a R21 solicita uma nova pintura completa com um buffer e aguarda a conclusão de cada faixa. Se a falha persistir, a próxima atualização normal tenta novamente. Isso evita um ciclo contínuo de tentativas.

Continuam presentes a confirmação das páginas com B, a otimização de espera do processador emulado e a sequência de áudio da R20. A transferência física voltou a ser por faixas internas. O teste em bancada ainda precisa confirmar a aparência da transição no AMOLED.

## Verificação rápida

Abra o mesmo save, teste o retorno do menu rápido e use B no quarto, no quintal e no relógio com o pet acordado e livre. Para comparar as transições, os testes usaram velocidade normal, SMOOTH, 40 Hz e FAST MENUS ligado. A correção da tela funciona independentemente de FAST MENUS no teste local.

Se a tela continuar preta, capture o log desde a abertura da ROM até cerca de 10 segundos depois. Procure `WG21 | R19 internal strips` e as linhas `WG21 | lit`.

- `lit` mostra se a ROM considera a tela ligada. `awake` mostra se o software saiu do modo de tela apagada.
- `pictures` conta publicações do emulador. `first` indica em qual envio o driver aceitou a primeira imagem com conteúdo. Um zero persistente merece investigação.
- `frames` e `errors` contam os envios concluídos e as falhas detectadas na sessão. A confirmação do driver não garante que o painel acendeu.
- `page`, `key-ready`, `paint` e `total` acompanham as trocas com B. Os tempos estão em microssegundos.

Os resultados estão em [TESTES_R21.txt](TESTES_R21.txt).
