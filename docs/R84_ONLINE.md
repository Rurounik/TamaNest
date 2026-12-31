# R84 | Salas online em AMOLED e LCD

A R84 corrige a abertura de sala no Digimon Color e no Pendulum Color. Mantém o formato dos saves, a estrutura do cartão e a conexão local por ESP-NOW. O servidor já está no projeto do Vault.

## Abrir uma sala

1. Grave o BIN do modelo correto nos dois aparelhos. Confira **R84** no menu inicial. Quem já tem o Wi-Fi salvo pode usá-lo. Para configurar outra rede, abra **Settings → Update → Wi-Fi**.
2. Chegue à tela **BATTLE** da ROM. Para Digimon Color contra Pendulum Color, selecione **DIGIMON** no Pendulum. Para dois Pendulum, escolha o mesmo modo nos dois.
3. Toque na tela ou segure **A** por 0,8 segundo. Um dos jogadores escolhe **HOST**. A tela passa por **WI-FI**, **VAULT** e então **ROOM CODE**. O número de seis dígitos só aparece depois da confirmação do servidor.
4. No outro aparelho, escolha **JOIN**, digite todos os dígitos e confirme em **OK**. O convidado usa o número do anfitrião. O teclado aceita toque ou A para avançar e B para escolher. DEL apaga um dígito.
5. Quando os dois mostrarem **CONNECTED**, um jogador aperta **B**. Use C para voltar ou cancelar. Para jogar localmente, pressione **B na tela original** sem abrir o online.

A sala aguarda o convidado por cerca de 90 segundos. Após a entrada, vocês têm cerca de 32 segundos para começar. Guarde o código apenas entre os dois jogadores. Para uma revanche, crie outra sala.

## Diagnóstico da conexão

A tela de erro permanece por até 20 segundos ou até o toque em um botão físico. Anote a mensagem completa e o modelo da placa. O log USB identifica a etapa com a marca `[R84]`.

| Mensagem | O que conferir |
|---|---|
| WI-FI / CONNECTING | O aparelho está entrando na rede e aguardando um endereço IP. |
| VAULT / OPENING ROOM | O Wi-Fi conectou e o aparelho está solicitando a sala por HTTPS. |
| RETRY / VAULT WSS | A primeira conexão falhou antes de enviar o pedido. O aparelho tenta a conexão alternativa. |
| DNS FAILED / TCP CONNECT | A rede não resolveu o nome ou não alcançou o servidor. Confira o acesso à internet. |
| CERT ou TLS seguido de números | Registre o código. A validação de certificado e nome do servidor continua ligada. |
| HTTP ou LINK seguido de números | Registre o código exato da resposta ou do transporte. |
| CODE OR MODE | Confira o número, o modo nos dois aparelhos, o prazo e a disponibilidade da vaga. |
| NET LOW MEMORY / HTTP LOW MEMORY | Faltou memória na abertura. O jogo tenta voltar ao ponto de espera. |

## Implementação e testes

A conexão principal usa HTTPS com IPv4, TLS 1.2 e o cliente de atualizações do ESP-IDF. O tráfego fica em uma tarefa própria, com uma pilha de 12 KiB. O emulador está pausado durante a troca. O firmware disponibiliza a RAM interna reservada a outro núcleo inativo, depois de garantir uma substituição em PSRAM. A operação não precisa reiniciar o aparelho para recuperar essa memória.

A função `tn84-room` compartilha a sala existente com `tn83-wire`. Um identificador aleatório de sessão viaja somente no corpo protegido da requisição. A troca não usa uma conta do Vault e não envia arquivos de ROM, BIOS ou save. O servidor valida os quatro registros da batalha. O resultado continua a cargo das ROMs.

Após uma resposta perdida, repetir o mesmo registro não acrescenta outro turno. O firmware não repete automaticamente um pedido de abertura já enviado. Se houver falha antes da confirmação final, o firmware tenta restaurar o estado em memória. Uma queda durante a entrega da última confirmação ainda pode deixar um lado mais adiantado.

Os testes de controle e transporte podem ser executados com `bash tests/r83/check.sh`. O teste de integração `node tests/r84/live.mjs` abre salas reais com dados sintéticos. A compilação no GitHub verifica AMOLED e LCD e compara os arquivos da segunda compilação incremental. Os testes em software não substituem uma partida física entre as placas.

O ZIP de fontes incremental é para extrair sobre os fontes da R83. Use `01_BUILD_AMOLED.cmd`, `01_BUILD_LCD.cmd` ou `01_BUILD_INCREMENTAL.cmd`. Nada da pasta `online` precisa ir no microSD.
