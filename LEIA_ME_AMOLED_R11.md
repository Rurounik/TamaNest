# R11 experimental — ON/Meets
Aplicar sobre R10 nos dois aparelhos. MULTIBOOT_BUILD_UPDATE_FAST.cmd; sem erase.
CPU nativa 100% durante sessão peer, sem adaptação independente; restaura adaptação normal ao sair. Desativa boost de menus e flash durante peer. Encerramento exige ACK_IDLE além das filas vazias. UUID peer atualizado para evitar mistura de versões. MyMeets e UART R10 preservados.
Cinco testes host sintéticos passaram. Sem compilação ESP-IDF ou teste físico. CPU fixa pode aumentar carga e não garante correção da terceira barra. ROMs não alteradas nem auditadas semanticamente.
