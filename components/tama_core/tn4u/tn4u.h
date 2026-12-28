/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TN4U_H
#define TN4U_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define TN4U_SERVICE_UUID "544e3400-7455-4c45-8000-000000000001"
#define TN4U_RX_UUID "544e3401-7455-4c45-8000-000000000001"
#define TN4U_TX_UUID "544e3402-7455-4c45-8000-000000000001"
#define TN4U_MAX_FRAME 262144u
#define TN4U_MAX_CARD (71u+0xF000u)
enum {TN4U_HELLO=1,TN4U_HELLO_ACK,TN4U_READY,TN4U_PHONE_DATA,TN4U_GUEST_ACK,TN4U_GUEST_NDEF,TN4U_ERROR,TN4U_CANCEL};
typedef bool (*tn4u_frame_cb)(void *,uint8_t,const uint8_t *,size_t);
/* Single owner, caller-owned storage (PSRAM on target). Callback data valid only during callback. */
typedef struct { uint8_t hdr[5],*buf; size_t cap,used,want; unsigned head; bool failed; } tn4u_stream;
void tn4u_stream_init(tn4u_stream *,uint8_t *,size_t);
bool tn4u_stream_feed(tn4u_stream *,const uint8_t *,size_t,tn4u_frame_cb,void *);
bool tn4u_header(uint8_t out[5],uint8_t op,size_t n);
/* Borrowed immutable card bytes; lifetime must cover all native read sessions. */
typedef struct { const uint8_t *uid,*file2,*file3; size_t file3_len; bool authenticated; } tn4u_card;
bool tn4u_card_open(tn4u_card *,const uint8_t *,size_t);
void tn4u_card_activation_reset(tn4u_card *);
/* APDU layer only. Output includes SW1/SW2. Return 0 if output buffer too small.
 * Synthetic R04 cards are read-only; writes explicitly rejected. No BLE ACK emitted. */
size_t tn4u_card_apdu(tn4u_card *,const uint8_t *,size_t,uint8_t *,size_t);
#endif
