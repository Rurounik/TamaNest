#pragma once
#include "t18_nest_stream.h"

/* UART transport for M!X. The ROM owns both buttons and the IR roles.
 * The radio worker owns all fields except the two SPSC byte queues. */
enum { MIX_HEADER=18, MIX_DATA=224, MIX_MTU=MIX_HEADER+MIX_DATA };
typedef struct {
    nest_ir_ring tx,rx;
    uint8_t peer[6],service;  /* 'X' UART, Digimon per contact protocol, or Tamagezi */
    uint32_t local, remote, seen_at, sent_at, retry_at, first_at, hello_ms;
    uint32_t sent, received, retries, duplicates, rejected;
    uint16_t next, received_seq, outstanding;
    bool linked, reply, acknowledge, collecting, sent_any;
} MixAir;

// Contact links carry 16-byte battle records or two-byte IR samples.
// Keep two bounded rings available even on fragmented cartridge heaps.
enum { MIX_CONTACT_CAP=1024 };
void mix_air_init_contact(MixAir *a,uint8_t *storage,uint32_t session,uint8_t service);
void mix_air_init(MixAir *a,uint8_t *storage,uint32_t session);
void mix_air_input(MixAir *a,const uint8_t mac[6],const uint8_t *packet,unsigned n,uint32_t now);
unsigned mix_air_output(MixAir *a,uint8_t dst[6],uint8_t *packet,uint32_t now);
bool mix_air_drained(const MixAir *a);
