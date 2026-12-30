# R85 | Batalha pela internet

Use a R85 nos dois aparelhos. O servidor de salas mudou para a Cloudflare.
Quem estiver na R83 ou na R84 verá salas de outro servidor. Os saves, as ROMs
do cartão e a tabela de partições continuam no formato anterior.

## Como jogar em redes diferentes

1. Configure a rede de cada aparelho em **Settings → Update → Wi-Fi**.
2. Na ROM, entre em uma batalha de conexão até chegar à espera em **BATTLE**.
   No Pendulum, termine a contagem primeiro. Para enfrentar um Digimon Color,
   escolha **DIGIMON** no Pendulum. Para o modo **PENDULUM**, ambos precisam
   selecionar esse mesmo modo.
3. Toque na tela de espera ou segure **A por 0,8 segundo**. Os dois títulos
   precisam coincidir. Feche a captura de tela se estiver ativa.
4. Um jogador escolhe **HOST** e envia os seis dígitos ao adversário. O outro
   escolhe **JOIN**, informa o código com os zeros iniciais e confirma em **OK**.
   Com botões, **A** muda a seleção, **B** confirma e **C** volta. **DEL** apaga
   o último dígito. Compartilhe o código apenas com o adversário.
5. Quando aparecer **CONNECTED / B START**, qualquer um pode apertar **B**.
   Cada ROM calcula o resultado e mostra sua batalha. Para uma revanche, crie
   outra sala.

Para jogar perto, pressione **B** na tela original de espera. O ESP-NOW continua
local. Jogres, o modo exclusivo Xros, Digivice e outros sistemas ficam fora das
salas D/P desta versão. Cada sala admite um único adversário.

## Se der erro

- **SET WI-FI FIRST** ou **WI-FI FAILED** pede que você confira a rede salva.
  O endereço de [estado do servidor](https://tamanest-link.tamanest.workers.dev/health)
  pode ser aberto no celular. TLS e CERT indicam falha na conexão segura.
- **CODE OR MODE** pede que você confira o título, os seis dígitos e a idade
  da sala. A espera pelo convidado dura 90 segundos. Depois há 32 segundos
  para apertar B e 17,5 segundos para trocar os dados.
- **TRY LATER** pede uma pausa nas tentativas. **ROOM BUSY** pede outra sala.
- **C** cancela a espera. Durante a negociação TLS pode ser preciso aguardar a
  conclusão da chamada de rede. Se a confirmação falhar, o aparelho restaura
  o ponto de espera em memória. **RESTORE FAILED** indica falha nessa etapa.
  Uma queda na entrega da última confirmação pode fazer apenas um aparelho
  avançar. Confira o resultado nos dois antes de repetir.

## Implementação e testes

O cliente faz uma conexão WSS com verificação de certificado e nome do
servidor. O cabeçalho X-TamaNest escolhe o modo e a sala. A aplicação do
servidor não registra códigos nem grava os quatro registros de 16 bytes.
A configuração do Wi-Fi, as ROMs, a BIOS e os saves permanecem no aparelho.
O servidor valida a ordem, o modo e a soma de verificação. O Wi-Fi sai ao
voltar ao jogo. A batalha dispensa conta ou login do Vault.

- O build incremental atualiza a configuração de certificados uma vez.
  O teste de build confere os dois modelos, a imagem completa e sua repetição.
- Rode `bash tests/r83/check.sh` para os controles e a recuperação de falhas.
  Rode `node --test online/cloudflare/room.test.mjs` para a lógica de salas.
- O teste de rede usa dois QEMU ESP32-S3 com PSRAM, ESP-IDF 6.1, OpenEth no
  lugar do rádio e SHA por software no emulador. Ele percorre HOST e JOIN com
  registros de batalhas de referência, alternando quem inicia entre os modos.
- O teste de cartuchos usa duas máquinas independentes e o core DMC. Os
  insumos privados entram localmente na imagem vazia. Ele verifica os quatro
  registros, a confirmação, o avanço das telas, os contadores e a volta ao jogo.
  A comunicação local desse teste e o teste WSS público são etapas separadas.

As imagens de teste para QEMU são exclusivas para simulação. No aparelho use
o BIN ESPConnect correspondente ao seu painel. A emulação não mede alcance,
consumo, áudio nem resposta do painel físico.
