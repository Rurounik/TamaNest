#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Limit repayment of wall-clock debt only when the native UART is active. */
#define MIX_LINK_LAG_NS 4000000LL

/* M!X emulator task, with no button or role arguments. */
void mix_now_tx(uint8_t byte);
int mix_now_rx(uint8_t *byte);
void mix_now_service(bool uart,bool memory_ready,int64_t now_us);
void mix_now_shutdown(void);
bool mix_now_busy(void);
// Only before native data flows. Gift's automatic discovery can be restarted.
bool mix_now_can_switch(bool automatic);
/* True only during a late reply to a delivered block, with a live peer. */
bool mix_now_reply_pending(void);

#include "t18_nest_stream.h"
/* One emulator owns the radio. Only the two byte rings are shared with
 * the radio task. Views are valid until the next poll or shutdown. */
typedef struct {
    nest_ir_ring *tx,*rx;
    uint32_t seen_ms;
    bool paired,failed,closing,priority;
} NestNowView;
NestNowView nest_now_poll(bool open,bool memory_ready,bool preempt,int64_t now_us);
/* Digimon uses a separate wire service. Never share its frames with UART. */
NestNowView digimon_now_poll(uint8_t service,bool open,bool memory_ready,bool preempt,int64_t now_us);

/* Five game tags, gifts and marriage occupy distinct discovery domains. */
enum { TGZ_NOW_BASE=0xa0, TGZ_NOW_GIFT=TGZ_NOW_BASE+5, TGZ_NOW_MARRY=TGZ_NOW_BASE+6 };
NestNowView tamagezi_now_poll(uint8_t service,bool open,bool memory_ready,bool preempt,int64_t now_us);
