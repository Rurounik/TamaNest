#pragma once
#include <stdbool.h>
#include <stdint.h>

/* ON/Meets peer, emulator task only. Observe IrLAP delimiters in the outgoing
 * UART stream, independent of ESP-NOW segmentation. Never synthesize a response.
 * A peer can spend >500 guest ms programming flash after a full data frame.
 * Let the local CPU run normally for 160 guest ms, then yield the emulated
 * clock to the other Nest until the first RX byte, with a host-time limit.
 * Only numbered information frames with poll/final bit set qualify.
 * Discovery, U frames (including disconnect), and other protocols pass through. */
#define TN_TURN_RUN_US 160000u
#define TN_TURN_LIMIT_US 8000000LL
typedef struct {
    uint64_t sent_cycle;
    int64_t deadline;
    uint8_t pos,addr,ctrl,last;
    bool arm,waiting,paused,escape;
    unsigned expired;
} tn_turn;
static inline void tn_turn_tx(tn_turn *g,uint8_t b){
    if(b==0xc0){
        g->pos=1;
        g->escape=g->arm=g->waiting=false;
    }else if(b==0xc1){
        /* 0xfe/ff are discovery broadcasts. Session addresses vary. */
        g->last=g->pos==4 && g->addr<0xfe ? g->ctrl : 0;
        g->arm=(g->last&0x11)==0x10;
        g->pos=0;
    }else if(g->pos==1){
        if(!g->escape && b==0x7d){g->escape=true;return;}
        g->addr=g->escape?b^0x20:b;g->pos=2;
    }else if(g->pos==2){
        g->ctrl=b;g->pos=3;
    }else if(g->pos==3)g->pos=4;
}
/* Called once before a CPU slice, after servicing ESP-NOW. No per-byte clocks. */
static inline bool tn_turn_wait(tn_turn *g,bool rx,uint64_t cycles,uint32_t hz,int64_t now){
    if(g->arm){
        g->arm=false;
        g->waiting=true;
        g->sent_cycle=cycles;
        g->deadline=now+TN_TURN_LIMIT_US;
    }
    g->paused=false;
    if(!g->waiting)return false;
    if(rx || cycles<g->sent_cycle){g->waiting=false;return false;}
    if(now>=g->deadline){g->waiting=false;g->expired++;return false;}
    g->paused=(cycles-g->sent_cycle)>=(uint64_t)(hz/1000000u)*TN_TURN_RUN_US;
    return g->paused;
}
