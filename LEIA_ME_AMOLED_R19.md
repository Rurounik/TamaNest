# R19 experimental para Wonder Garden na AMOLED 2.16

O firmware `1.12.0-r45a19` parte da R17. Ele reconhece o Wonder Garden automaticamente por cinco blocos da ROM. O nome do arquivo pode continuar igual. Os outros ON e Meets usam a execução da R17, inclusive o Fantasy Meets em inglês. Nenhum menu novo foi adicionado.

## Instalar com o cache atual

1. Feche o monitor serial. Extraia o pacote **Incremental** diretamente na raiz da R17 ou R18 AMOLED, normalmente `C:\TamaNest_AMOLED216`. Aceite substituir os arquivos. O pacote já cobre as duas versões.
2. Preserve `build-amoled216`, `.wavie-sdk`, `.wavie-tools`, `managed_components` e `sdkconfig.amoled216`. Mantenha o cartão, a ROM e o save atuais.
3. Conecte um Nest e execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. O CMake pode reconfigurar a versão. O Ninja reaproveita os objetos que continuam válidos. O atualizador verifica o layout e grava o aplicativo no slot OTA inativo e os metadados de seleção. Não é necessário apagar ou gravar os 16 MB.
4. Confira a versão `1.12.0-r45a19` no aparelho. Para atualizar outro Nest com o mesmo aplicativo, desconecte o primeiro e execute `MULTIBOOT_UPDATE_FAST.cmd`.

Para apenas compilar, use `MULTIBOOT_BUILD_INCREMENTAL.cmd`. O pacote **Fontes** é uma alternativa para uma pasta separada, com compilação inicial pelo `MULTIBOOT_BUILD.cmd`. Ambos contêm código-fonte. A compilação do ESP32-S3 é local.

## Teste principal

Use o Wonder Garden que você já tem. O teste no PC usou velocidade normal, **FAST MENUS ON**, desenho **SMOOTH**, 40 Hz e áudio **PIEZO**. As preferências salvas são respeitadas. O log de abertura deve incluir `WG R19 | ARM + M!X raster / R02 / 48 ms`. Uma edição com assinatura diferente segue pela R17.

- Com o pet a partir da fase criança, acordado e livre no quarto, pressione B para o quintal, B para o relógio e B para voltar. Observe se as quatro notas permanecem curtas e se o relógio aparece junto do som. Repita algumas vezes seguidas.
- Use A para percorrer os ícones, entre na alimentação e volte ao quarto. Observe texto, acessórios e animação. O caminho especial das quatro notas só entra quando o próprio jogo inicia a sequência reconhecida.
- A conexão entre Nests continua no menu da ROM. Para conferir, faça um Playdate e abra uma nova sessão depois do retorno. O EZTOOLS e o formato do save continuam os mesmos.

O log `WG R19` informa janelas de desenho, sequências reconhecidas e interrupções por outro som. Esses contadores ajudam a investigar uma falha. As medições do PC estão em [TESTES_R19.txt](TESTES_R19.txt). O teste real da tela, do alto-falante e do rádio depende do aparelho.
