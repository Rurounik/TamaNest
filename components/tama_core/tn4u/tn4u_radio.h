/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TN4U_RADIO_H
#define TN4U_RADIO_H
#include "tn4u.h"
#define TN4U_APDU_REPLY_CAP 0x8000u
#define TN4U_RF_MAX 62u /* excludes CRC added/removed by PN512 */
typedef struct {
 tn4u_card card;
 uint8_t *reply;
 size_t reply_size, reply_pos;
 uint8_t level, selected, iso, pps, block, awaiting_ack;
 uint8_t last[62], last_n;
 size_t full_read_end;
 bool armed, full_read, finishing_full_read;
} tn4u_radio;
void tn4u_radio_init(tn4u_radio *r, uint8_t *reply);
bool tn4u_radio_stage(tn4u_radio *r, const uint8_t *p, size_t n);
void tn4u_radio_reset_link(tn4u_radio *r);
void tn4u_radio_clear(tn4u_radio *r);
/* One RF exchange; no host/guest writes beyond returned bytes. Zero = no response. */
size_t tn4u_radio_exchange(tn4u_radio *r,const uint8_t *p,size_t n,uint8_t *out,size_t cap);
/* One-shot long touch; no repeat before release, no event during link. */
typedef struct { uint64_t start_us; bool down, consumed; } tn4u_hold;
bool tn4u_hold_update(tn4u_hold *h,uint64_t now,bool down,bool permitted);
#endif
