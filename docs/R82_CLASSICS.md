# Rurounik R82 · Classics

Os sete VPets usam os mesmos arquivos do microSD e o formato de save da R81. O botão da esquerda é A, o do meio é B e o da direita é C.

## Botões originais

Super Gyaoppi e Nikko usam os três botões físicos na ordem do brinquedo. Áreas de toque do jogo ficam desativadas nesses dois modelos. O menu do TamaNest continua disponível.

| Modelo | A | B | C curto |
| --- | --- | --- | --- |
| Super Gyaoppi | Próximo | Confirmar | Voltar ou relógio |
| Nikko | Esquerdo | Central | Direito |

No Super Gyaoppi, A+B+C abre o histórico. No Nikko a ROM dá a cada botão sua função conforme a tela.

## Botões e touch complementares

Os cinco modelos com mais de três botões usam A para selecionar ou avançar, B para entrar ou confirmar e C curto para cancelar ou voltar. O comando de C segue a lógica do brinquedo, inclusive quando a ROM bloqueia uma animação.

| Modelo | A | B | C curto | Touch do AMOLED |
| --- | --- | --- | --- | --- |
| Big Cat | Próximo | Confirmar | Voltar | Esquerda ou cima aciona D. Direita ou baixo avança. |
| Apollo 2 | Mode | Enter | Exit | Esquerda ou cima aciona Rev. Direita ou baixo avança. |
| Apollo 8 | Direita | Enter | Mode | Esquerda ou cima volta uma opção. Direita ou baixo avança. |
| Prince & Princess | Direita | Enter | Mode | Esquerda ou cima volta uma opção. Direita ou baixo avança. |
| Elfin Twins | Direita | Enter | Esc | Quatro direções independentes. |

No AMOLED, toque perto da borda desejada. O centro é neutro e as zonas são invisíveis. Os botões físicos têm prioridade. Se confirmar enquanto ainda toca uma direção, levante o dedo antes do próximo toque.

No Big Cat e nos três Apollo, deixar o dedo parado dá um único passo. No Elfin Twins, manter o toque permite movimento contínuo. No Apollo 8 e no Prince & Princess, se apertar B enquanto a ROM ainda troca a seleção, o jogo recebe a confirmação assim que volta a aceitar comandos. Outro comando cancela essa espera, limitada a 550 ms.

## Atalhos

- Em ambas as placas, A+C aciona D no Big Cat, Rev no Apollo 2 ou esquerda no Apollo 8, Prince & Princess e Elfin Twins.
- No Elfin Twins do LCD, A+B sobe, B+C desce e A+B+C abre o relógio. No AMOLED, A+B também abre o relógio.
- Segure C sozinho por dois segundos para abrir o menu rápido e consulte **Controls**. Para salvar e sair para a lista de ROMs, toque em C e em menos de meio segundo mantenha C pressionado por dois segundos. O toque curto isolado fica no jogo.

## Instalação e testes

Extraia o incremental na raiz dos fontes da R81. Use `FAST_UPDATE.cmd` para o AMOLED ou `FAST_UPDATE_LCD.cmd` para o LCD com layout compatível. Para instalação completa, faça backup dos saves e preferências e selecione apenas o BIN da placa em `0x0` no ESPConnect.

No Linux, execute `python3 -B tests/r79/check.py` e repita com `R82_LCD=1` para o outro perfil. Os testes opcionais aceitam os sete caminhos de ROM na ordem da [R79](R79_CLASSICS.md). No Prince & Princess e no Apollo 8, a sequência A, A, B, B oferece a primeira refeição após a inicialização do teste. O teste verifica o retorno ao menu, o comando de C e a apresentação dos quadros completos da [R81](R81_CLASSICS.md). A resposta física do touch e dos botões requer teste no aparelho.
