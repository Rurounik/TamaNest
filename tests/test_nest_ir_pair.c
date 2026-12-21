/* Deterministic ESP-NOW backend for routing, lifetime and FIFO tests.
 * The paired ROM harness separately runs both full Wi-Fi workers. */
#include <assert.h>
#include <string.h>
#include "mix_now.h"
#include "t18_ble.h"
static uint32_t when;
static bool radio_present,paired,stale,blocked;
static unsigned opens,closes,stop_at;
static nest_ir_ring out,in;
static uint8_t bytes[2*NEST_IR_CAP];
unsigned station_ms(void) {return when;}
bool mix_now_busy(void) {return radio_present;}
void mix_now_shutdown(void) {
    if (radio_present) closes++;
    radio_present=false;
    stop_at=0;
}
NestNowView nest_now_poll(bool open,bool memory_ready,bool preempt,int64_t us) {
    assert(!t18ble_on() && us==when*1000LL);
    if (open) {
        if (!memory_ready || blocked) return (NestNowView){0};
        if (!radio_present) {
            opens++; radio_present=true;
            nest_ir_init(&out,bytes);nest_ir_init(&in,bytes+NEST_IR_CAP);
        }
        return (NestNowView){.tx=&out,.rx=&in,.paired=paired,.seen_ms=stale?when-1100:when};
    }
    if (radio_present) {
        if (!stop_at) stop_at=when+(preempt?30u:180u);
        if (when>=stop_at) mix_now_shutdown();
    }
    return (NestNowView){.closing=radio_present};
}
