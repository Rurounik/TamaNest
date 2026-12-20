# TamaNest — Rurounik R45 Classics / AMOLED 2.16 — R04

**Versão experimental de fontes**, baseada no firmware oficial 1.12.0 da WavieGotchi. Os demais modos permanecem na implementação oficial dessa base, exceto a ponte IR/BLE do ON/Meets da R04; o provedor de Classics foi substituído integralmente pelo R45 do Rurounik. Não contém firmware pré-compilado, ROMs, saves, imagens proprietárias de microSD ou instalador web oficial.

## R04 — ON/Meets: infravermelho nativo sobre Bluetooth entre dois Nests

**Sem menus adicionais, sem Host/Join manual, sem habilitar Bluetooth pelo usuário, sem alterar as ROMs.** O firmware emulado continua executando o protocolo de conexão com seus menus, bytes, respostas, regras, saves e animações originais.

- Na entrada do menu nativo de conexão, identificado pelo retorno ativo do dispatcher já localizado pelo port T18, o host abre automaticamente a sessão NestIR. Há também detecção de atividade TX do UART e de abertura RX como fallback. Não há tentativa de reproduzir o protocolo no host.
- Ambos os Nests anunciam e procuram um serviço BLE de UUID exclusivo. A comparação determinística dos endereços BLE escolhe quem inicia a conexão e quem atende; isso é invisível à ROM e não define quem inicia a interação do pet.
- O canal troca os mesmos bytes do UART, sem espelhar os bytes para o próprio aparelho, usando escritas GATT com resposta e indicações com confirmação, em blocos de até 20 bytes. O core continua entregando pelo FIFO e tempo de linha originais; não consome bytes enquanto o RX da ROM não estiver habilitado. Filas em PSRAM, 2 KiB em cada direção; overflow, desconexão ou confirmação ausente encerram a sessão, sem inventar respostas. Bytes iniciais vencidos (mais de 1,5 s antes da conexão) são descartados para evitar repetir uma tentativa antiga.
- Ao sair do menu nativo e ficar sem atividade (~3 s), o link encerra e libera a memória; descoberta tem timeout de 30 s, sessão ociosa de 120 s. A sessão será reaberta quando houver novo pedido nativo. Se a assinatura do dispatcher não for reconhecida, a abertura do RX/TX real do UART dispara o fallback; nesses casos a primeira tentativa pode demorar mais.
- MyMeets / MixingMeets continuam usando a implementação original com serviço FFF0. O modo aplicativo tem prioridade quando a ROM entra no seu próprio modo Bluetooth. Não há duas pilhas NimBLE concorrentes.
- Ativa as funções Central/Observer/GATT Client do NimBLE, conservando MAX_CONNECTIONS=1. Por isso o primeiro build R04 reconfigura e recompila parte da SDK, sem eliminar o cache. Em caso de conexão NestIR ativa, o tempo de emulação permanece x1 e o Fast Menus não acelera os passos da conexão. Os fontes dos modos Classics, Vintage, Colors e 4U BLE não foram alterados nesta revisão; o impacto de memória dos papéis BLE adicionais deve ser verificado no dispositivo.
- O modo é experimental para **dois Nests próximos, ambos na R04**, com descoberta automática e sem autenticação/pairing criptográfico de aplicação. Não promete conexão IR com Tamagotchi físico; não implementa casamento, presentes ou jogo por fora da ROM.

### Primeiro teste em dois AMOLEDs

1. Atualize os dois para R04, extraindo o patch sobre a R03 existente (ou usando o pacote completo). Execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd` com um Nest conectado por vez. Não apague o diretório de build, SDK ou microSD.
2. Abra uma ROM ON ou Meets compatível em cada aparelho; para o teste inicial, use a mesma família/versão, pets diferentes. Abra o ícone de conexão nativo nos dois e escolha a interação original normalmente. Nenhum menu extra aparece. Abra primeiro o menu de conexão em ambos para dar tempo à descoberta automática.
3. Comece com visita/brincadeira; depois confira presente e casamento somente após confirmar a comunicação normal. Saia do menu e entre novamente para validar encerramento e reconexão; teste também retorno ao modo MyMeets.
4. Se falhar, capture o log serial dos **dois aparelhos**. As linhas `NestIR: native IR requested`, `Native connection: advertising and scanning`, `Peer channel ready` e `Closed: UART sent ... received ...` distinguem detecção, pareamento, transferência e encerramento. O teste com rádio físico está pendente: não há garantia de que a janela de tempo da primeira tentativa nativa seja suficiente até o pareamento.

### Validação R04

- 4 testes host de detecção nativa ativa vs. retorno antigo na pilha, UART/FIFO/tempo de linha, fluxo GATT simulado dos dois lados e auditoria de escopo/ausência de menu novo.
- 5 regressões do port AMOLED, 9 regressões OTA, 10 testes de metadados/cache incluindo migração dos três papéis BLE = 28 testes aprovados.
- Não foi possível compilar na SDK ESP-IDF/XTENSA deste ambiente nem testar o enlace físico. A R04 é código-fonte para uso de teste; firmware compilado, consumo de RAM e negociação real devem ser verificados no Windows/aparelhos.

## Histórico: correção R03 de validação do build

O log anterior mostrou a R02 completando o link e gerando o BIN de 0x26f1f0 bytes (2.434 MiB), em um slot de 0x300000 bytes; há 0x90e10 bytes livres. O verificador confirmou 55 objetos do provedor R45, o BSP AMOLED e os componentes de Colors. O erro genérico `Wrong/oversized app` veio **depois da compilação**. Como o tamanho informado cabe, a validação de versão é a causa indicada; o valor real do campo versão não aparecia no log e não foi recebido o BIN.

A revisão histórica R03 alterou apenas build, metadados de versão e verificação do atualizador. Naquela revisão, nenhum arquivo de main, BSP ou components foi modificado desde a R02. A versão esperada é fixada no argumento explícito `TAMANEST_VER:STRING`; o script verifica `project_description.json` e o cache CMake. Se um sdkconfig local ativar a substituição ou a exclusão de nome/versão do descritor, normaliza somente essas opções de identificação, sem alterar o restante. Uma divergência de versão na imagem gera no máximo uma reconfiguração e recompilação direcionada do objeto esp_app_desc.c.obj; nenhuma limpeza total. A versão real/esperada e o tamanho são impressos separadamente. O verificador mantém as exigências de imagem, tamanho, mapa de partições, projeto, SHA256 e recibo de build.

Para atualizar uma R02 existente, extraia o **Patch Incremental R03** diretamente sobre `C:\TamaNest_AMOLED216`, preservando todos os diretórios de cache e a SDK. Execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. Não use erase-all. Se houver STOP, envie o novo log (especialmente a linha App descriptor). Caso a placa use um layout antigo com slot de apenas 2 MiB, o atualizador continuará bloqueando uma imagem grande demais, sem gravar; não há reparticionamento automático.

## Correção R02 em relação à R01

- O log do Windows chegou à compilação de main.c e reportou três erros no renderizador `cx_blit`: `bsp_r02_frame_begin`, `bsp_r02_frame_stage` e `bsp_r02_frame_end`. Essas APIs existem somente no BSP LCD154.
- As chamadas foram colocadas exclusivamente no ramo `CONFIG_TAMANEST_BOARD_LCD154`. Na AMOLED, a mesma imagem/snapshot é enviada por tiras RGB565 2×2, usando a API síncrona já utilizada originalmente pelo firmware. Não há mudança na CPU emulada, nos saves, no áudio, no SD, nem nos outros modos.
- Não foi adicionada uma framebuffer nova. A transferência por tiras não equivale ao envio em lote da LCD154; fluidez e ausência de flicker precisam ser conferidas na AMOLED física.
- O patch incremental deve ser extraído **diretamente dentro de C:\TamaNest_AMOLED216**, sobre os arquivos R01 existentes (instrução histórica da R02). Mantenha o diretório `build-amoled216`, `.wavie-sdk`, `.wavie-tools`, `managed_components` e `sdkconfig.amoled216`. A mudança de versão faz uma reconfiguração sem apagar o cache. Depois execute `MULTIBOOT_BUILD_INCREMENTAL.cmd`.

## Base e escopo

- WavieGotchi TamaNest: `2558e52c947878a46a6a9476f0db8de8cb0f1865` (1.12.0).
- Rurounik TamaNest release-r45: `e46c6630b7f2314143b66f4b0c330489227dc3c9`.
- Board alvo exclusiva: Waveshare ESP32-S3-Touch-AMOLED-2.16, painel lógico 480×480, flash 16 MiB, ESP-IDF 6.1.
- Aplicação: `tamanest_amoled216_r45`; versão `1.12.0-r45a4`.
- Preservei os cores Colors e T18/ON/Meets, o BLE 4U existente, os componentes e o fluxo principal upstream. O código principal só recebeu a ligação de Classics, seu mixer e as guardas de atualização/identidade.
- A árvore antiga `main/classic/` e `classic_game.c` não existem no port. A rota de entrada é `our_classics_menu()`. As APIs inertes e trechos UI não alcançáveis são mantidos só por compatibilidade da arquitetura compartilhada, sem CPU/render/save Classics antigo ligado.
- Mantive a geometria clássica 240×240 desenhada em 480×480, com expansão 2×2 e conversão RGB565 já usada no R45. O CST9217 é convertido para as coordenadas 240×240 da lógica R45 e a orientação é aplicada pela própria lógica, uma única vez.
- O PMIC, pinos, áudio ES8311, RTC, SD, tela, e funções de power da AMOLED permanecem da Wavie. Não transplantei pinagem do LCD 1.54 nem o tratamento de B longo específico do LCD.
- Reproduz os recursos da revisão R45 pública, inclusive EZTOOLS, render, Friends V8, V3/URA, PokeMini, D-Power, Devil e Santa. Não se afirma que modelos condicionados a ROM/art externo funcionam sem seus arquivos.

## Como compilar no Windows

1. Extraia em um diretório exclusivo, por exemplo `C:\TamaNest_AMOLED216_R45`, diferente do projeto LCD154.
2. Primeira execução: `MULTIBOOT_BUILD.cmd`. Instala/ativa a SDK oficial v6.1 caso ainda não exista e gera o firmware, mas **não grava USB**.
3. Repetições: `MULTIBOOT_BUILD_INCREMENTAL.cmd`. Reusa `build-amoled216`, dependências e Ninja; só reconfigura quando o grafo ou a configuração mudou. Não apaga a cache.
4. Se quiser reaproveitar a SDK e ferramentas **JÁ instaladas** do LCD154, abra CMD e execute, adaptando os caminhos:

```bat
set "TAMANEST_SDK=C:\TamaNest_LCD154_191\.wavie-sdk"
set "TAMANEST_TOOLS=C:\TamaNest_LCD154_191\.wavie-tools"
MULTIBOOT_BUILD.cmd
```

Essas variáveis servem para a sessão do CMD. **Não reutilize o build-lcd154 ou sdkconfig.lcd154**, porque as configurações e drivers diferem. A versão da SDK e o SHA oficial são verificados.

Após um build válido:
- `build-amoled216\tamanest_amoled216_r45.bin` — aplicação para atualização.
- `build-amoled216\tamanest_amoled216_r45_full.bin` — imagem mesclada de recuperação (não usada por nenhum atualizador incremental; não grave como rotina em 0x0).
- `build-amoled216\validated_app.json` — recibo de validação: projeto, versão, tamanho e SHA256, necessário para o atualizador.

O build verifica os objetos do provedor no compile_commands/linker map e confirma ausência de engine Classics Wavie antes de validar a imagem. Ele exige que o firmware caiba na partição; não diminui a segurança para fazê-lo caber.

## Atualização USB — sem gravar a flash toda

Com **somente a AMOLED 2.16** conectada e o firmware oficial já instalado:

- `MULTIBOOT_CHECK.cmd`: preflight de leitura, confirma o chip, 16 MiB, tabela de partições, app ativo, boot metadata e tamanho. Não grava.
- `MULTIBOOT_UPDATE_FAST.cmd`: atualização rápida com uma sessão USB, autodetecta a COM Serial/JTAG, 2 000 000 baud.
- `MULTIBOOT_UPDATE_AUTO.cmd`: caminho tradicional, sem sessão persistente.
- `MULTIBOOT_BUILD_UPDATE_FAST.cmd`: build incremental + atualização rápida; só atualiza se build bem-sucedido.
- `MULTIBOOT_BUILD_UPDATE_AUTO.cmd`: build + atualizador tradicional.

O atualizador escreve **apenas** o arquivo de app no slot OTA inativo e um setor de 4 KiB de seleção OTA após verificação do app. O slot anterior, NVS, bootloader, tabela de partições, ROM cache e microSD não são apagados nem regravados. O app ativo deve se identificar como `tamanest` (Wavie AMOLED) ou `tamanest_amoled216_r45`; uma imagem de LCD154 é recusada. Se o layout não é reconhecido, ou o app não cabe, o script para antes de escrever. A existência do hardware compatível não pode ser provada só pelo descritor do firmware; conecte o aparelho certo.

Não há CMD de erase-all ou de reparticionamento automático nesta R03. Se ainda não há firmware Wavie compatível instalado na AMOLED, o atualizador não grava; faça a primeira instalação separadamente e confirme o boot antes de migrar.

O updater não faz backup integral — conforme o fluxo LCD. A sessão rápida não faz fallback/retry automático quando há falha. Veja `UPDATE_AUTO.log` e `update_transactions` para diagnóstico. O teste de rollback real requer bootloader/placa física.

O update online/SD do firmware foi desativado de propósito para impedir que uma atualização oficial substitua o port. Wi-Fi, transferência de arquivos e os modos coloridos continuam disponíveis.

## microSD

Reutilize sua própria pasta **`classics/` da R45 LCD** (ROMs, art, saves e demais arquivos compatíveis), preservando a estrutura de subpastas. As ROMs coloridas e do ON/Meets da Wavie continuam usando as pastas anteriores; nenhuma migração é feita automaticamente. Saves Classics da Wavie antiga não são automaticamente compatíveis com a R45; não mova nem sobrescreva os originais sem validar.

A pasta esperada pelo runtime é `/sdcard/classics/`, incluindo `roms/`, `art/` e `saves/`. Os nomes/CRC e as regras de carregamento permanecem os da R45 pública. Faltas de ROM, BIOS, TNX ou arte devem ser resolvidas com os arquivos que você já usa no LCD154.

## Testes e limites

Executados neste ambiente:
- 97 arquivos não-Clássicos/BSP não adaptado comparados byte a byte com a Wavie 1.12.0.
- 194 arquivos do provedor R45 comparados byte a byte com release-r45. Adaptações restritas a 5 arquivos R45 existentes e a um novo header inerte; o port inclui ainda os pontos comuns em main/BSP.
- Teste host adicional compilando a função cx_blit real, sem nenhuma API LCD154 disponível em AMOLED; verifica geometria, tiras síncronas, estágio LCD154, retorno em falha e contagem de pixels: PASS.
- Testes host de API inerte, exclusão do provedor, integridade de fontes, touchscreen, rotação, byte order e bounds de render PokeMini: PASS.
- Atualizador OTA simulado: 9 testes PASS, incluindo os dois slots, ambos layouts oficiais, falhas, check e rejeição da placa errada.
- V3/Uratama R45: teste real de código C com ROM sintética NOP, RAM interna e fallback, round-trip do save, reset EEPROM e release — PASS; não é teste da evolução de um pet real.
- O log real do usuário confirma que a R02 foi compilada e linkada, com 55 objetos Classics e 19% livres no slot de aplicação. Os três erros da R01 não reapareceram.
- R03: nove testes de metadados e fluxo incremental simulado (incluindo imagem sintética válida com o tamanho do BIN da R02, cache antigo, correção do descritor, rejeição de versão/board/tamanho incorretos e recibo) aprovados.
- O build completo da R03 e a atualização física ainda precisam ser executados no Windows do usuário: este ambiente não dispõe da toolchain ESP-IDF/XTENSA. Não há .bin da R03 neste arquivo. Não há .bin gerado nem teste em AMOLED física.

Para validação do primeiro aparelho:
1. Compile e execute o CHECK.
2. Faça atualização rápida e confirme boot, toque/rotação, menus e retorno.
3. Teste LCD nativo, som e tempo em P1/P2; V3/URA; Friends/TamaGO; Digimon; Santa/Devil; e PokeMini, cada qual com arquivos R45 válidos.
4. Teste apagar/acender, retorno ao launcher, saves e retomada, EZTOOLS, e selecione um Colors e um ON/Meets para verificar que não houve regressão.
5. Se ocorrer STOP, envie o trecho do log e não faça erase-all. A calibração de volume, latência e desempenho em 120 Hz em AMOLED depende do teste físico.

Os repositórios remotos não foram alterados nesta entrega experimental. Fonte correspondente desta modificação está neste próprio pacote. Repositórios de referência: https://github.com/WavieGotchi/TamaNest e https://github.com/Rurounik/TamaNest/tree/release-r45. Preserve LICENSE, NOTICE e créditos de todos os autores.
