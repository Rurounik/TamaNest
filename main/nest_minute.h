// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stdbool.h>

#define NEST_NAP_US INT64_C(60000000)
#define NEST_MIN_SLEEP_US INT64_C(200000)
#define NEST_START_COST 10u  // 10 ms per deferred second until measured

typedef struct {
    int64_t target_us, wake_us;
} NestNapPlan;

// Absolute deadlines keep park, panel and codec handshakes inside the
// budget. Reserve 150 ms for wake-up in addition to silent emulation.
static inline NestNapPlan nest_plan(int64_t now,int64_t target,unsigned cost) {
    NestNapPlan p={0,0};
    if(target<=now || target-now>NEST_NAP_US)return p;
    int64_t wake=target-150000-((target-now)*cost+999)/1000;
    if(wake-now<NEST_MIN_SLEEP_US)return p;
    p.target_us=target;
    p.wake_us=wake;
    return p;
}
// Learn only from silent recoveries. Allow 25% extra, increase immediately
// and reduce gradually. An unexpectedly slow run still uses the full FIFO.
static inline unsigned nest_cost(unsigned cost,unsigned slept_ms,unsigned recovery_ms) {
    if(slept_ms<1000)return cost;
    uint64_t measured=((uint64_t)recovery_ms*1250+slept_ms-1)/slept_ms;
    unsigned next=measured>250?250:(measured<2?2:(unsigned)measured);
    return next>cost?next:cost-(cost-next+3)/4;
}

// Deferred time is a FIFO of *unexecuted* guest time. A quiet step may
// borrow only up to the next native step. A visible/audible step borrows
// nothing, so even two complete wake cycles inside one nap play in order.
// Ordinary wall time still advances during replay and while paying it down.
typedef struct {
    int64_t left, started;
    unsigned events;
    bool showing;
} NestMinute;

static inline void nest_minute_begin(NestMinute *m, int64_t elapsed_us,
                                     int64_t now, unsigned scale) {
    // DMC uses microseconds. Pix uses microseconds times 75, preserving
    // the fractional part of every 1/75-second interval.
    *m=(NestMinute){.left=elapsed_us>0 ? elapsed_us*scale : 0,.started=now,
                    .events=0,.showing=false};
}
static inline int64_t nest_minute_take(NestMinute *m, bool quiet, int64_t room) {
    if(!m->left)return 0;
    if(!quiet) {
        if(!m->showing)++m->events;
        m->showing=true;
        return 0;
    }
    m->showing=false;
    if(room<=0)return 0;
    if(room>m->left)room=m->left;
    m->left-=room;
    return room;
}
