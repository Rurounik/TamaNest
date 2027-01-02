// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dmc.h"
#include "nest_minute.h"

// Worker-owned. The board RTC reports whole local seconds. Pick the
// midpoint of that one-second interval and ignore its uncertainty.
typedef struct {
    int64_t next,nap_after;
    bool anchor;
    unsigned reads,sets,trims,failures;
    int last_ms,peak_ms;
} DcClock;

static inline int64_t dc_clock_offset(uint32_t board,int64_t guest_us)
{
    const int64_t day=INT64_C(86400000000);
    int64_t diff=(int64_t)(board%86400u)*1000000+500000-guest_us;
    if(diff>day/2)diff-=day;
    if(diff< -day/2)diff+=day;
    return diff;
}

// A wake check runs BEFORE repayment. Account for the still-pending
// wall time and the parked interval exactly once. Ordinary drift changes
// only the duration to execute, never the order of native minute IRQs.
static void dc_clock_check(DcClock *c,Dmc *d,int64_t now,int64_t pending,NestMinute *nap)
{
    if(!s_clock_sync || s_time_warp!=1 || s_btn_mask || (!nap && now<c->next))return;
    if(nap && nap->left<1000000)return;
    int64_t local;
    c->next=now+1000000;
    if(dmc_voice(d) || !dmc_clock_sample(d,&local))return;
    uint32_t board;
    if(!shared_time(&board)){c->failures++;return;}
    c->reads++;
    const int64_t diff=dc_clock_offset(board,local+pending+(nap?nap->left:0));
    const int64_t magnitude=diff<0?-diff:diff;
    c->last_ms=(int)(diff/1000);
    if(magnitude/1000>c->peak_ms)c->peak_ms=(int)(magnitude/1000);
    if(nap){
        // A long sleep may drift by more than a minute. Settle reasonable
        // differences through the same verified prefix and foreground FIFO.
        // Reject implausible RTC edits and never erase all elapsed time.
        if(magnitude>5000000+nap->left/20 || nap->left+diff<=0){c->next=0;return;}
        if(magnitude>520000){
            nap->left+=diff;
            c->trims++;
        }
    }else{
        const uint32_t target=board%86400u;
        const uint32_t native=(uint32_t)(local/1000000);
        // Opening the game, opting in and resuming the paused Quick Menu
        // are explicit time anchors. In play, avoid jumping a minute edge
        // in either direction during play, even after a bad RTC sample.
        if(native!=target && (c->anchor || magnitude>1000000)){
            if(!c->anchor && native/60!=target/60)return;
            if(!dmc_sync_clock(d,target))return;
            c->sets++;
        }
    }
    c->anchor=false;
    c->next=now+15000000;
}
