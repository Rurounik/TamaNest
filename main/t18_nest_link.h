#pragma once
#include <stdbool.h>
#include <stdint.h>
/* The T18 Bluetooth owner initializes/stops NimBLE; the link never starts a second host. */
bool t18nest_prepare(void);
bool t18nest_register(void);
void t18nest_sync(uint8_t own_addr);
void t18nest_reset(void);
void t18nest_close(void);
void t18nest_release(void);
bool t18nest_service(int64_t now); /* false = stopped, lost connection or fatal error */
bool t18nest_ready(void);
void t18nest_tx(uint8_t byte);
int t18nest_rx(uint8_t *byte);
int t18nest_rx_avail(void);
unsigned t18nest_rx_count(void);
unsigned t18nest_tx_space(void);
unsigned t18nest_rx_many(uint8_t *data,unsigned n);
bool t18nest_active(void);

bool t18nest_drained(void);
