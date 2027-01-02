// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "dmc.h"
#include "nest_minute.h"

// Worker-owned. The board RTC reports whole local seconds. Compare the
// midpoint of that one-second interval with the phase of the 2 Hz timer.
typedef struct {
    int64_t next,nap_after;
    int64_t suspect,observed,hold;
    bool anchor,locked;
    unsigned reads,sets,trims,failures,recovered;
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

static inline uint8_t dc_clock_keys(const DcClock *c,uint8_t buttons,bool normal)
{
    return normal && s_clock_sync && c->locked && !c->anchor ?
           (uint8_t)(buttons|DMC_FOLLOW_CLOCK) : buttons;
}

// Only a verified, quiet standby absorbs a lead. Nothing previously
// executed is rewound. A key, audio, link or motion always takes priority.
static inline int64_t dc_clock_hold(DcClock *c,int64_t elapsed,bool idle)
{
    if(!s_clock_sync || s_time_warp!=1 || c->anchor)c->hold=0;
    if(!idle || !c->hold || elapsed<=0)return elapsed;
    int64_t used=elapsed<c->hold?elapsed:c->hold;
    c->hold-=used;
    if(!c->hold)c->next=0;
    return elapsed-used;
}

// The return value is elapsed guest time to run through the ordinary
// minute FIFO. Only the worker can accept it, at a silent standby.
// A wake check runs BEFORE repayment and includes the parked time once.
static int64_t dc_clock_check(DcClock *c,Dmc *d,int64_t now,int64_t pending,NestMinute *nap)
{
    if(!s_clock_sync || s_time_warp!=1 || s_btn_mask || (!nap && now<c->next))return 0;
    if(nap && nap->left<1000000)return 0;
    int64_t local;
    c->next=now+1000000;
    if(dmc_voice(d) || !dmc_clock_sample(d,&local))return 0;
    uint32_t board;
    if(!shared_time(&board)){
        c->failures++;c->locked=false;c->suspect=c->hold=0;return 0;
    }
    c->reads++;
    c->locked=true;
    const int64_t diff=dc_clock_offset(board,local+pending+(nap?nap->left:0));
    const int64_t magnitude=diff<0?-diff:diff;
    c->last_ms=(int)(diff/1000);
    if(magnitude/1000>c->peak_ms)c->peak_ms=(int)(magnitude/1000);
    if(nap && magnitude<=5000000+nap->left/20 && nap->left+diff>0){
        if(magnitude>520000){
            nap->left+=diff;
            c->trims++;
        }
    }else if(!nap && c->anchor){
        // Explicit clock selection / loading a save is a new time origin.
        const uint32_t target=board%86400u;
        if((uint32_t)(local/1000000)!=target){
            if(!dmc_sync_clock(d,target))return 0;
            c->sets++;
        }
    }else if(magnitude>1000000){
        // A bad I2C sample must not create minutes of activity. Require
        // two consistent measurements spanning a second. Reject large
        // unsolicited edits. Never jump the live HH:MM across an IRQ.
        const int64_t change=diff-c->suspect;
        if(magnitude>180000000){
            c->suspect=c->hold=0;
            c->next=now+15000000;
            return 0;
        }
        if(nap || !c->suspect || change>1100000 || change< -1100000 ||
           now-c->observed>5000000){
            c->suspect=diff;c->observed=now;
            c->nap_after=now+1500000;
            c->hold=0;
            return 0;
        }
        if(now-c->observed<1000000)return 0;
        return diff;
    }
    c->anchor=false;
    c->hold=c->suspect=0;
    c->next=now+15000000;
    return 0;
}

// Do not borrow time from the next animation or press. The worker
// consumes positive corrections in ordinary steps of at most 5 ms.
static inline int64_t dc_clock_accept(DcClock *c,int64_t adjustment,int64_t now,bool idle)
{
    if(!idle || !adjustment)return 0;
    c->suspect=0;
    c->recovered++;
    c->next=now+1000000;
    c->hold=adjustment<0 ? -adjustment : 0;
    if(c->hold)c->nap_after=now+c->hold+10000;
    return adjustment>0 ? adjustment : 0;
}
