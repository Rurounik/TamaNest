# TamaNest AMOLED 2.16 · R26 DigiNOW1

A versão de teste `1.12.0-r45a26-diginow1` parte da DMC3 + PenC1. Ela conecta dois TamaNests por ESP-NOW para batalhar com Digimon Color e Pendulum Color ou fazer JOGRES entre dois Pendulum Color. Você escolhe a atividade dentro do próprio jogo. Não há menu de host ou cliente.

## Atualizar os dois aparelhos

1. Feche o monitor serial. Extraia **Rurounik_R45_AMOLED216_R26_DigiNOW1_Incremental.zip** na raiz do projeto AMOLED que compilou a PenC1 e aceite a substituição dos arquivos. Mantenha o SDK, o cache e as configurações da placa.
2. Conecte apenas a primeira placa e execute `MULTIBOOT_BUILD_UPDATE_FAST.cmd`. Confira **R26 DIGINOW1** em **SETTINGS → UPDATE**.
3. Desconecte a primeira placa. Conecte a segunda e execute `MULTIBOOT_UPDATE_FAST.cmd` na mesma pasta para gravar a aplicação já compilada. Confira a versão na segunda placa também.

Se preferir uma pasta nova, extraia **Rurounik_R45_AMOLED216_R26_DigiNOW1_Fontes.zip** e execute `MULTIBOOT_BUILD.cmd` para preparar o ESP-IDF 6.1 e compilar antes de usar o atualizador. O incremental também contém as mudanças anteriores desde a R25 AMOLED. Os dois ZIPs são alternativas de código-fonte.

**Quem já roda a PenC1 pode manter o cartão como está.** A tabela de partições, os comandos do Windows e o formato dos saves foram preservados. Não é necessário apagar a flash. Os pacotes não contêm jogos, BIOS, partidas ou firmware pré-compilado.

| Família | Jogos | ROM interna no microSD |
| --- | --- | --- |
| Digimon Color | `roms/DMC/` | `bios/internal_rom_221017A.bin` |
| Pendulum Color | `roms/PENC/` | `bios/internal_rom_231024A.bin` |

Mantenha nomes distintos para os dois Godzilla. O nome do arquivo identifica o save e a preferência de áudio.

## Primeiro teste sugerido

Use a Ver. 1 do DMC em um aparelho e Nature Spirits no outro. Nos dois jogos, espere o Digimon chegar à fase em que o próprio jogo libera a batalha. Confira as condições do personagem e o DP disponível.

1. No DMC, selecione o quarto ícone, de batalha. Escolha a segunda opção, **ツウシン**, abaixo de **クエスト**.
2. No PenC, selecione o quarto ícone e entre em **BATTLE → CONNECT → DIGIMON**.
3. Quando as duas telas exibirem **BATTLE**, solte os botões e dê **um toque em B em apenas um aparelho**. Qualquer lado pode começar. Se os dois tocarem juntos, os aparelhos negociam quem dá o primeiro passo.
4. Aguarde o **OK!** nas duas telas e acompanhe a batalha. O rádio pode desligar enquanto a animação ainda está rodando.

## Outras combinações

| Atividade | Aparelho A | Aparelho B |
| --- | --- | --- |
| DMC × DMC | Batalha → segunda opção | Batalha → segunda opção |
| DMC × PenC | Batalha → segunda opção | BATTLE → CONNECT → DIGIMON |
| PenC × PenC | BATTLE → CONNECT → PENDULUM | BATTLE → CONNECT → PENDULUM |
| Xros Wars × DMC | CONNECT → DIGIMON | Batalha → segunda opção |
| Xros Wars × PenC | CONNECT → DIGIMON | BATTLE → CONNECT → DIGIMON |
| Xros Wars × Xros Wars | CONNECT → XROS | CONNECT → XROS |
| JOGRES entre PenC | JOGRES → CONNECT | JOGRES → CONNECT |

Nas edições com texto diferente, procure a opção de conexão no ícone de batalha. O modo **DIGIMON** também funciona entre dois PenC ou dois Xros Wars. Esse modo usa as regras da batalha comum.

**PENDULUM** pode pedir **READY!** e **COUNT!** antes da batalha. Use o movimento do aparelho ou pressione e solte A+B+C para cada pulso. Em **XROS**, faça a sequência da barra quando o jogo pedir. Aguarde os dois lados chegarem à tela de espera.

**JOGRES** exige personagens aptos nos dois jogos. Selecione **CONNECT** em ambos e espere **JOGRES** aparecer nas duas telas. Toque em B em um lado. O jogo decide a evolução de cada personagem. A opção **BACK UP** segue sendo local.

## Se a troca não começar

- Verifique se os modos coincidem. **PENDULUM**, **DIGIMON**, **XROS** e **JOGRES** procuram parceiros em grupos separados.
- Se o segundo aparelho demorou a entrar, solte B e tente um novo toque quando os dois estiverem prontos. Um pedido pendente expira em 1,5 segundo.
- Toque e solte C para voltar durante a espera. Em caso de interrupção, volte nos dois jogos e entre novamente. Segurar C por dois segundos abre o menu rápido e encerra a sessão de rádio.
- Use um par de cada vez. A descoberta é automática e o enlace local no canal 6 não tem criptografia. Não é necessário associar o aparelho a uma rede Wi-Fi nem emparelhar por Bluetooth.
- Se precisar diagnosticar, procure **DigiNOW** no log serial das duas placas. Os indicadores D, P, W e J significam batalha comum, batalha Pendulum, batalha Xros e JOGRES. Uma batalha bem-sucedida costuma terminar com `closed TX 2 RX 2 rejected 0`. Em JOGRES, os dois contadores podem valer 1 ou 2.

## O que foi verificado

A bateria no Linux usou duas instâncias do núcleo, as ROMs fornecidas e o código do rádio com uma simulação das chamadas do ESP-IDF. A verificação física da gravação, do alcance, do som e do desempenho em duas Waveshare continua pendente. A conexão é entre dois TamaNests com esta implementação. Brinquedos originais com contatos físicos precisam de uma interface elétrica própria.

Confira [o relatório de testes](TESTES_DigiNOW1.txt) e [a tabela por combinação](TESTES_DigiNOW1.csv). Os guias [DMC3](LEIA_ME_DMC3.md) e [PenC1](LEIA_ME_PenC1.md) descrevem as versões anteriores e os controles de áudio e tela.
