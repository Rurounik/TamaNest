// SPDX-License-Identifier: GPL-3.0-or-later
/* One independent machine per shared object. Only the RF medium, phone,
 * system clock and board memory allocator are simulated. */
#include "r64.h"
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16;
#include "t18_game.h"
#include "t18_nest_link.h"
#include "mix_air.h"
#include "mix_now.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static u8 cart[8388608],storage[2*NEST_IR_CAP];
static unsigned id,ms;
static MixAir radio;
static bool active;
static unsigned generation;
static bool fail_first,started;
int64_t esp_timer_get_time(void){return ((int64_t)ms+10000)*1000;}
bool t18ble_on(void){return false;}
void t18ble_service(bool a,bool b){(void)a;(void)b;}
void t18ble_stop_now(void){}
bool t18_peer_dma_ready(void){return true;}
bool t18_bt_shrink_memory(size_t n){(void)n;return false;}
void t18_bt_unshrink_memory(void){}
bool t18_bt_lend_memory(void){return false;}
void t18_bt_unlend_memory(void){}
void t18rec_ble(int type,const u8 *p,int n){(void)type;(void)p;(void)n;}
void tg18_link_out(const u8 *p,int n){(void)p;(void)n;}
void mix_now_shutdown(void){active=false;}
NestNowView nest_now_poll(bool open,bool ready,bool preempt,int64_t now){
    (void)ready;(void)preempt;(void)now;
    if(!open){active=false;return (NestNowView){0};}
    if(!started && fail_first){
        started=true;
        return (NestNowView){.failed=true};
    }
    if(!active){
        mix_air_init(&radio,storage,id*0x10000+(++generation));
        active=true;
    }
    return (NestNowView){.tx=&radio.tx,.rx=&radio.rx,.paired=radio.linked,
        .seen_ms=radio.seen_at,.priority=radio.local>radio.remote};
}
int emit(u8 *p){
    u8 dst[6];
    return active?mix_air_output(&radio,dst,p,ms+10000):0;
}
void receive(const u8 *p,unsigned n,unsigned from){
    const u8 mac[6]={2,1,2,3,4,from};
    if(active)mix_air_input(&radio,mac,p,n,ms+10000);
}
void init_peer(const char *path,const char *state,unsigned unit){
    id=unit;fail_first=getenv("SIM_FAIL_FIRST")!=NULL;
    FILE *f=fopen(path,"rb");assert(f);
    assert(fread(cart,1,sizeof cart,f)==sizeof cart);fclose(f);
    const u8 *banks[128];
    for(int i=0;i<128;i++)banks[i]=cart+i*65536;
    assert(t18g_open(banks,NULL));
    assert(t18g_load(state));
}
int step_peer(unsigned time,int key,void *frame,unsigned step){
    ms=time;
    if(!(ms%step)){
        t18link_service();
        bool busy=t18link_on();
        t18g_radio_busy(busy);
        unsigned words=t18_r64.words;
        if(!t18link_peer_waiting())t18g_run_us(1000*step,key);
        assert(!busy || words==t18_r64.words);
    }
    assert(!t18g_cow_fails());
    bool repeat;
    const u16 *p=t18g_take_view(&repeat);
    if(p)memcpy(frame,p,32768);
    return (int)(p!=NULL) | (active<<1) | ((active&&radio.linked)<<2) |
        (t18link_peer_waiting()<<3) | (t18g_ble_discoverable()<<4);
}

/* The link preserves the header, sequence numbers and IrLAP frames.
 * Require an acknowledged end of the native exchange on both sides. */
int closed_peer(void){
    return !active && radio.sent && radio.received && mix_air_drained(&radio);
}
int save_peer(const char *name){
    return t18g_snapshot() && t18g_write_snapshot(name);
}
void finish_peer(void){
    t18link_stop_now();
    t18g_close();
}
