// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stdbool.h>

/* The visible ROM must not play the next frames in a burst after a
 * stall. Rebase only on a freshly delivered picture, never mid-frame.
 * Keep the outstanding wall time for the native power-off path. */
static inline bool t18_pace_frame(int64_t *held_us,int64_t *balance,
                                  int64_t elapsed_us,unsigned hz,
                                  bool visible,bool link,int speed)
{
    if(!visible || link || speed!=1)return false;
    int64_t late=*balance+elapsed_us;
    if(late<=1000000LL/(hz?hz:60))return false;
    *held_us+=late;
    *balance=0;
    return true;
}

/* After presenting the first room picture, let the producer catch up
 * by at most one M!X audio buffer. Only use time already spent drawing
 * this frame. Never borrow future guest time or spend old sleep debt. */
static inline void t18_pace_clock(int64_t *held_us,int64_t *balance,
                                  int64_t old_held,int64_t reserve_us)
{
    int64_t pending=*held_us-old_held;
    if(pending<=0 || reserve_us<=0)return;
    if(pending>reserve_us)pending=reserve_us;
    *held_us-=pending;
    *balance+=pending;
}

/* The normal tg18_run_us loop owns clocks, alarms and wake events.
 * Settle at most 10 ms per turn. A key or radio session has priority. */
static inline int64_t t18_pace_sleep(int64_t *held_us,int64_t balance,
                                     bool off,bool active)
{
    if(!off || active || *held_us<=0 || balance>=10000)return 0;
    int64_t room=10000-balance;
    int64_t chunk=*held_us<room?*held_us:room;
    *held_us-=chunk;
    return chunk;
}
