// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "nano.h"
#include "dmc_keys.h"

// One UI producer and one CPU consumer. Store both edges, so two taps
// separated by a release cannot collapse into a synthetic long press.
// This is host state only. Clear it with the worker parked at menu entry.
typedef struct {
    DcHostKeys host;
    unsigned training,rd,wr;
    uint8_t events[16];
    unsigned previous,level,scan;
    // shown/press/down belong to the UI. cue belongs to the worker.
    uint8_t shown,press,cue;
    bool down,pending;
} NanoButtons;

static inline void nb_set_training(NanoButtons *b,bool playing)
{
    if(__atomic_load_n(&b->training,__ATOMIC_RELAXED)!=(unsigned)playing)
        __atomic_store_n(&b->training,(unsigned)playing,__ATOMIC_RELEASE);
}

static inline bool nb_enqueue(NanoButtons *b,unsigned keys,int64_t now)
{
    DcHostKeys *h=&b->host;
    // Decide C on press and latch the decision through any scene change.
    // Holding C in training must never open the Nest over the game.
    if((keys&4) && !h->held && __atomic_load_n(&b->training,__ATOMIC_ACQUIRE)) {
        h->held=h->combo=true;
        h->start=now;
    }
    keys=dc_game_keys(h,keys,now);
    h->pulse=0; // a single queue entry suffices for a tap outside training
    // Tag the physical down edge with the *presented* cue. Holding A
    // during the blank interval cannot turn into a tap when it lights.
    if((keys&1) && !b->down)b->press=b->shown;
    b->down=(keys&1)!=0;
    if(b->shown==NANO_LIFT_CLOSED || b->shown!=b->press)keys&=~1u;
    if(keys==b->previous)return false;
    unsigned w=__atomic_load_n(&b->wr,__ATOMIC_RELAXED);
    if(w-__atomic_load_n(&b->rd,__ATOMIC_ACQUIRE)>=sizeof b->events)return false;
    b->events[w%sizeof b->events]=(uint8_t)(keys | ((keys&1)?b->press<<3:0));
    __atomic_store_n(&b->wr,w+1,__ATOMIC_RELEASE);
    b->previous=keys;
    return true;
}

static inline bool nb_menu_due(const NanoButtons *b,int64_t now,unsigned ms)
{
    return b->host.held && !b->host.combo && now-b->host.start>=ms*1000LL;
}

static inline unsigned nb_checked(NanoButtons *b,const Nano *n)
{
    // A delayed edge must still belong to this window on the guest
    // side. Drop only A, preserving simultaneous B/C and their releases.
    if((b->level&1) && b->cue!=nano_lift_cue(n))b->level&=~1u;
    return b->level;
}

static inline unsigned nb_level(NanoButtons *b,const Nano *n)
{
    unsigned scan=nano_scans(n);
    if(b->pending && scan==b->scan && !nano_asleep(n))return nb_checked(b,n);
    unsigned rd=__atomic_load_n(&b->rd,__ATOMIC_RELAXED);
    if(rd!=__atomic_load_n(&b->wr,__ATOMIC_ACQUIRE)) {
        unsigned event=b->events[rd%sizeof b->events];
        b->level=event&7;b->cue=event>>3;
        __atomic_store_n(&b->rd,rd+1,__ATOMIC_RELEASE);
        b->scan=scan;
        b->pending=true;
    } else b->pending=false;
    return nb_checked(b,n);
}
