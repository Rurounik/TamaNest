# AMOLED 2.16 · R45 · R17 para ON e Meets

A versão `1.12.0-r45a17` prioriza a troca de ícones, a abertura dos menus e a volta às animações do quarto. O M!X continua com a implementação da R15. A R17 mantém o áudio de 32 ms do ON/Meets, o formato dos saves, o EZTOOLS e a conexão automática entre Nests.

## Como instalar sobre a R16

1. Feche o monitor serial e extraia o ZIP **Incremental** na raiz da R16 AMOLED, normalmente `C:\TamaNest_AMOLED216`. Aceite a substituição dos arquivos. Preserve `build-amoled216`, `.wavie-sdk`, `.wavie-tools`, `managed_components` e `sdkconfig.amoled216`.
2. Conecte um Nest e execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. O CMake pode refazer a configuração ao detectar a versão nova. O Ninja reaproveita os objetos válidos. Para só compilar, use `MULTIBOOT_BUILD_INCREMENTAL.cmd`.
3. Confirme a versão `1.12.0-r45a17` no primeiro Nest. Para instalar no segundo aparelho, desconecte o primeiro e use `MULTIBOOT_UPDATE_FAST.cmd` com o aplicativo já compilado.
4. A atualização rápida valida o layout OTA da AMOLED antes da gravação. Ela escreve o aplicativo no slot inativo e atualiza os metadados OTA, preservando as demais partições. Mantenha o cartão com as ROMs e os saves como está.

O ZIP **Fontes** contém o projeto inteiro para uma pasta separada. Use apenas um dos dois pacotes. Uma pasta sem cache precisa da compilação inicial. Ambos os pacotes são de código-fonte e incluem testes para PC. O binário do ESP32-S3 é gerado localmente.

## O que observar

Mantenha **FAST MENUS** em **ON** para comparar com as medições. Ele já vem ligado em uma instalação nova. A R17 respeita a preferência gravada. O teste de referência usou o modo de desenho suave a 40 Hz.

- **Ícones e textos.** Toque em A várias vezes. O texto e o realce do ícone devem mudar juntos. Uma animação que termina logo depois do toque já não interrompe imediatamente a aceleração.
- **Alimentação.** Selecione Meal & Snack, Fridge e Baby Food com um bebê. Compare a resposta de cada confirmação e a sequência de mastigação.
- **Quarto.** Volte pelo relógio e feche menus com C. O desenho ganha prioridade durante a transição. O intervalo original entre os movimentos do pet foi mantido.
- **Conexão.** Faça um Playdate pelo menu da própria ROM, aguarde o fim da animação de volta e abra uma segunda conexão. A ponte Bluetooth continua automática.

A R17 não cria opções novas no Nest nem modifica as ROMs. O arquivo `TESTES_R17.txt` descreve o que foi medido em software. A fluidez no painel, o alto-falante, o consumo de energia e o rádio físico ainda dependem do teste na placa.
