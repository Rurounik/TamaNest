#pragma once
#include <stdbool.h>
#include <stdint.h>

/* ON/Meets. The emulator owns both interfaces. Only the UART travels
 * over ESP-NOW. SPI radio commands retain the normal phone service. */
void t18link_service(void);
void t18link_stop_now(void);
bool t18link_on(void);
bool t18link_peer_active(void);
bool t18link_peer_waiting(void);

/* Display task releases its optional DMA strip between blits. */
bool t18_peer_dma_ready(void);
