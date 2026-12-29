# Rurounik R81 · Classics

Correção sobre a [R80](https://github.com/Rurounik/TamaNest/commit/7be04abb93f6ed4a8cc0c5942a00cf640b64b564). O formato de save, as ROMs, o relógio e as pastas das skins permanecem os mesmos.

## Como voltar

No AMOLED, solte **C** após um toque curto para enviar o comando de retorno do aparelho original. O jogo continua aberto. **A** confirma, **B** mantém sua função de cancelar e o toque na tela continua direcional. Segure **C** por dois segundos para abrir o menu rápido sem enviar um novo comando de voltar. Para salvar e sair para a lista de ROMs, toque em C e, em menos de meio segundo, pressione C novamente por dois segundos.

| VPet | Comando enviado pelo C curto no AMOLED |
| --- | --- |
| Super Gyaoppi e Big Cat | C do brinquedo |
| Apollo 2 | Exit |
| Apollo 8 e Prince & Princess | Mode |
| Elfin Twins | Esc |
| Nikko | Botão central |

Nos brinquedos com uma única ação de retorno, B e C usam o mesmo comando. A ROM define o efeito conforme a tela. Algumas animações aceitam comandos apenas no final. Se só a tela do Nest estiver apagada, o primeiro botão a acende.

O LCD 1.54 conserva os controles físicos da R79. No Prince & Princess e no Apollo 8 use **A+C** para Mode. Consulte **Controls** no menu rápido de cada jogo.

## Prince & Princess e Apollo 8

Na refeição de teste, o Prince & Princess redesenhou uma pose ao longo de 116 ms. A R80 enviava quadros ao completar 48 ms de escritas contínuas. Isso podia mostrar o sprite durante o apagamento ou a reconstrução. A R81 conserva o último quadro completo até a CPU parar ou até a memória do visor permanecer estável por 12 ms. O limite de segurança para escritas contínuas nesses dois modelos passou para 250 ms. Ele não é uma espera fixa por quadro.

As ROMs desses dois modelos também consultam o botão novamente após o primeiro contato. O emulador mantém pulsos curtos por pelo menos 136 ms do tempo do brinquedo para atender à segunda leitura. No LCD, a detecção de combinações continua antes do pulso.

## Instalação e testes

- Se já usa a R80, extraia o incremental na raiz do projeto. Os comandos `FAST_UPDATE.cmd` e `FAST_UPDATE_LCD.cmd` atualizam apenas o aplicativo nas respectivas placas compatíveis. Para ESPConnect, use somente a imagem completa da sua placa em `0x0`. Faça backup de saves e preferências.
- No microSD, use `roms/CLASSIC OTHER/` e `skins/<nome da ROM sem extensão>/`. Escolha **Size → Perfect** no AMOLED ou **Size → Normal** no LCD para mostrar a moldura. Evite renomear jogos com saves.
- Execute `python3 -B tests/r79/check.py` no Linux. Os testes sintéticos exercitam o C, os pulsos, o despertar, a manutenção do quadro durante uma atualização longa e os controles existentes. Com as sete ROMs locais na ordem da [R79](R79_CLASSICS.md), o teste também abre a comida, alimenta o pet, verifica o retorno do menu e aciona C nos dois Apollo compatíveis. Ative `R79_SANITIZE=1` para usar ASan e UBSan.
- No hardware, testar a alimentação com as skins ligadas e desligadas, o retorno de um submenu, o C longo e o despertar. A simulação não mede a aparência no painel físico.
