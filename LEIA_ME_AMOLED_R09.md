# R45 R09 — ON/Meets peer timing (experimental)
Base R08, firmware 1.12.0-r45a9. Instalar nos dois Nests sobre R08.
- Restaura custo nativo das chamadas HLE de flash durante peer (2895 ciclos antes do multiplicador CPU), em vez de 1/16. Mantém aceleração de saves fora do peer.
- Reduz chamadas ao relógio host no TX por byte, atualizando atividade por fatia.
- Limpa solicitação antiga de descoberta ao encerrar peer. UUID novo impede mistura R08/R09.
- Mantém FIFO virtual, MTU, saves, ROMs e outros modelos.
Instalação: extrair sobre projeto R08, preservar build-amoled216 e SDK; executar MULTIBOOT_BUILD_UPDATE_FAST.cmd nos dois, sem erase.
Teste com saves independentes, pois o teste anterior usou saves clonados. Testar Playdate e Item Trade; capturar log até resultado final. Não apagar saves existentes.
Validação: cinco testes host selecionados passaram (echo ARM/SoC, FIFO/IRQ, orçamento por fatia, baud legado, hold limitado). Não foi compilado para ESP32 nem testado fisicamente. A causa exata do cancelamento não está comprovada. A alteração de timing é uma hipótese testável; não garante velocidade física maior.
