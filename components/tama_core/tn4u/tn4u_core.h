/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TN4U_CORE_H
#define TN4U_CORE_H
#include "tn4u_radio.h"
#include "tn4u_peer.h"
#include "tc.h"
/* All calls on guest owner task (or before starting/after stopping it). */
int tc_dep_role(void);
void tc_dep_checkpoint(void);
bool tc_dep_begin(Emu *e,int role);
void tc_dep_end(bool commit);
unsigned tc_dep_take(uint8_t *b);
bool tc_dep_give(const uint8_t *b,unsigned n);
bool tc_dep_finished(void);
void tc_tn4u_enable(bool enabled);
void tc_tn4u_exact(bool exact);
void tc_tn4u_bump_end(void);
uint32_t tc_tn4u_skipped(void);
void tc_tn4u_bump_perf(uint32_t out[6]);
void tc_tn4u_select_mode(unsigned mode);
void tc_tn4u_begin(uint8_t *reply);
void tc_tn4u_end(void);
void tc_tn4u_detach(void);
bool tc_tn4u_rf_open(void);
bool tc_tn4u_sleep_ready(void);
void tc_tn4u_resume_idle(Emu *e);
bool tc_tn4u_stage(const uint8_t *p,size_t n);
void tc_tn4u_clear(void);
void tc_tn4u_peer_buffer(uint8_t *rx,size_t cap);
bool tc_tn4u_peer_stage(const uint8_t *p,size_t n);
bool tc_tn4u_peer_ack(void);
bool tc_tn4u_peer_failed(void);
const uint8_t *tc_tn4u_peer_done(size_t *n);
unsigned tc_tn4u_activity(void);
/* Incremented only on native RF polling, not on UI/guessed screen addresses. */
unsigned tc_tn4u_poll(unsigned *mode);
bool tc_tn4u_card_active(void);
bool tc_tn4u_card_read(void);
bool tc_tn4u_field_ready(void);
/* Passive BUMP: only release early after the guest arms RF-off. */
bool tc_tn4u_field_off_ready(void);
uint32_t tc_tn4u_bump_rf_state(void);
void tc_tn4u_field(Emu *e,bool on);
#endif
