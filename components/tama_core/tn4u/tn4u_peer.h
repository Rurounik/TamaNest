/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TN4U_PEER_H
#define TN4U_PEER_H
#include "tn4u.h"
typedef struct {
 const uint8_t *tx; uint8_t *rx; size_t tx_len,tx_pos,rx_len,rx_need,rx_cap;
 uint8_t llcp[140]; size_t llcp_len,llcp_pos;
 unsigned state,direction,ns,nr;
 bool armed,selected,activated,continued,ack,done,failed;
} tn4u_peer;
bool tn4u_ndef_valid(const uint8_t *p,size_t n);
void tn4u_peer_init(tn4u_peer *p,uint8_t *rx,size_t cap);
bool tn4u_peer_stage(tn4u_peer *p,const uint8_t *data,size_t n);
void tn4u_peer_reset_link(tn4u_peer *p);
size_t tn4u_peer_exchange(tn4u_peer *p,const uint8_t *in,size_t n,uint8_t *out,size_t cap);
#endif
