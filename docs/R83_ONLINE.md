# R83 | Digimon Color e Pendulum Color

A R83 usa a base da R82 em AMOLED 2.16 e LCD 1.54. A pasta de ROMs, os saves e a tabela de partições continuam iguais. O servidor das salas já está no projeto Supabase do Vault. O jogador só precisa do firmware e de acesso à internet.

## Como jogar

1. Nos dois TamaNest, salve a rede em **Settings → Update → Wi-Fi**. Cada jogador pode usar uma rede diferente.
2. Entre na batalha de conexão da ROM até aparecer **BATTLE**, depois da seleção e da contagem, quando houver. Use o mesmo modo nas duas pontas.
3. Nos dois aparelhos, toque na tela de espera ou segure **A por 0,8 segundo**. Se o botão de captura estiver ativo, feche-o primeiro. Para jogar perto de outro aparelho, basta continuar com **B** na tela original.
4. Um jogador toca em **HOST** e passa o código de seis dígitos ao outro. O segundo escolhe **JOIN**, digita todos os dígitos, inclusive os zeros iniciais, e toca em **OK**. **DEL** apaga um dígito. Com botões físicos, **A** avança e **B** confirma.
5. Quando ambos virem **CONNECTED / B START**, qualquer um pode apertar **B**. A ROM de cada lado continua a batalha. A sala serve para uma única partida.
6. **C** volta do teclado, fecha o menu ou cancela a espera. Para uma revanche, abra outra sala.

| Par | Modo nas ROMs | Título no TamaNest |
|---|---|---|
| Digimon Color × Digimon Color | Batalha normal de conexão | DIGIMON ONLINE |
| Digimon Color × Pendulum Color | DIGIMON no Pendulum | DIGIMON ONLINE |
| Pendulum Color × Pendulum Color | PENDULUM nos dois ou DIGIMON nos dois | PENDULUM ONLINE ou DIGIMON ONLINE |

A edição Xros Wars tem a opção comum DIGIMON. O protocolo exclusivo Xros, Jogres, Digivice e os demais núcleos continuam locais. A R83 mantém a compatibilidade entre modos que as próprias ROMs oferecem.

## Se a sala fechar

- **SET WI-FI FIRST** ou **WI-FI FAILED** pede a configuração ou revisão da rede. **TLS FAILED** indica que a conexão segura ao servidor falhou.
- **CODE OR MODE** pede a conferência do código, do título nos dois aparelhos e do prazo da sala. A sala aceita um convidado. Use um novo código após cancelamento.
- O host espera cerca de 90 segundos. Após o pareamento há cerca de 32 segundos para apertar B. A troca tem limite de 17,5 segundos. **TRY LATER** indica o limite de tentativas ou de salas.
- Em caso de erro antes da confirmação, o aparelho tenta restaurar o ponto de espera guardado em RAM. **RESTORE FAILED** indica que isso falhou. Se a rede cair na entrega da confirmação final, um dos aparelhos pode avançar sozinho. Confira os dois antes de repetir a batalha.

## Funcionamento

O menu só é oferecido quando a porta da ROM aguarda uma batalha compatível e o enlace local está livre. Ao optar por internet, o firmware pausa o emulador, libera o ESP-NOW e usa Wi-Fi com WebSocket e validação TLS. O relógio emulado avança em passos de 1 ms durante a sinalização dos pinos e fica parado durante a espera pela rede. O Wi-Fi é encerrado ao sair. A rotina local volta a controlar a porta do jogo.

A função `tn83-wire` coordena o primeiro B e encaminha os quatro registros de 16 bytes gerados pelas ROMs. Verifica modo, ordem, tamanho e soma de verificação. A ROM calcula o resultado. O tráfego inclui código, comandos e campos nativos de batalha, sem transferir arquivos de ROM, BIOS, saves ou credenciais do Vault. Quem souber o código pode ocupar a vaga. Compartilhe apenas com seu adversário.

A função usa credenciais só no ambiente do servidor. O esquema `tn83` guarda temporariamente as salas e os limites de acesso. Registros expirados deixam de ser aceitos e são limpos ao criar ou entrar em uma sala. O limite é de 18 tentativas por minuto por origem e até 128 salas. Não há alterações nas tabelas de depósito do Vault. Os arquivos em `online/` são para manutenção do servidor. Não rode a migração novamente nem copie esses arquivos no microSD.

## Compilação e testes

- Extraia o incremental por cima da árvore de fontes da R82. Use `01_BUILD_AMOLED.cmd`, `01_BUILD_LCD.cmd` ou `01_BUILD_INCREMENTAL.cmd`. Na primeira compilação o ESP-IDF pode recompilar componentes por causa do suporte a WebSocket e da configuração de mensagens de assert. As verificações de assert continuam ligadas.
- No diretório do projeto, `bash tests/r83/check.sh` testa os controles, a leitura parcial das mensagens, sequências inválidas, erros, cancelamento e restauração com entradas simuladas. `bash tests/r78/check.sh` verifica a camada de conexão local.
- `node tests/r83/live.mjs` com Node 24 testa as salas reais pela internet com dados sintéticos. `tests/r83/rooms.sql` é um teste transacional para o administrador, entre BEGIN e ROLLBACK.
- Para testes privados, compile cada adaptador abaixo com o core. Use uma cópia de teste por ROM salva em BATTLE, antes do primeiro B. Não publique os arquivos privados.

```bash
root="$PWD"
m="$root/components/dmc"
work=$(mktemp -d)
cd "$work"
for name in guest matrix
do
  g++ -O2 -std=c++20 -I"$m" -I"$m/compat" -I"$root/main" \
    "$root/tests/r83/$name.cpp" "$m/dmc.cpp" "$m/gpce4.cpp" \
    "$m/st7735.cpp" "$m/isa/unsp_amalgam.cpp" -o "$name"
done
POST_MS=24000 ./matrix "$ROM1" "$MASK1" "$WAIT1" "$ROM2" "$MASK2" "$WAIT2"
node "$root/tests/r83/real.mjs" "$ROM1" "$MASK1" "$WAIT1" "$ROM2" "$MASK2" "$WAIT2"
```

A matriz aceita mais trios de arquivos do mesmo modo e testa os pares ordenados localmente. O teste de internet usa dois processos e o servidor real. Nos testes de desenvolvimento, foram preparados estados de espera em RAM, sem alterar as ROMs. A verificação no computador cobre a troca e a continuidade da execução, não comprova a experiência física ou todos os resultados possíveis.

Para validar em bancada, use um AMOLED e um LCD em redes diferentes. Inverta HOST e JOIN, tente um código errado, cancele em cada lado, repita com a rede desligada e faça uma batalha local logo em seguida. Confira animação, resultado, som, volta ao jogo e persistência após salvar.
