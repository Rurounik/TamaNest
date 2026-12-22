// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stdbool.h>

// The Sonix core advances its clock in 1/75 s steps. Presentation runs
// independently at up to 60 Hz. Use absolute deadlines: resetting a 16.67
// ms timer on each 13.33 ms tick would allow only one in two pictures.
enum { PX_TICK_HZ=75, PX_VIDEO_HZ=60, PX_MAX_DEBT_US=120000 };
typedef struct { int64_t next,last; } PxPace;
static inline bool px_draw_due(const PxPace *p,int64_t us,int64_t late) {
    if(us*PX_VIDEO_HZ < p->next)return false;
    // During catch-up keep synthesizing all samples. When a frame overruns,
    // defer redundant presentations for at most two display intervals.
    return !p->next || us-p->last >= (late>13000?33333:9000);
}
// The speaker drains 256 samples every 8 ms. While catching up, spend
// up to one more display interval on the next guest/audio tick if there
// are fewer than three codec blocks left. Never postpone a first frame.
static inline bool px_sound_first(const PxPace *p,int64_t us,int64_t late,unsigned fill) {
    return p->next && (late>13000 || (late>3500 && fill<512)) &&
           fill<768 && us-p->last<50000;
}
static inline void px_draw_commit(PxPace *p,int64_t us) {
    int64_t scaled=us*PX_VIDEO_HZ;
    if(!p->next || scaled-p->next>=1000000)p->next=scaled;
    p->next+=1000000;
    p->last=us;
}

// Use only spare CPU time in the input window. The result is in the
// same units as the absolute tick deadline (microseconds times 75).
// Leave every native step intact. A slow tick never borrows from the next.
static inline unsigned px_nav_spare(int64_t due,int64_t now) {
    int64_t slack=due-now*PX_TICK_HZ;
    return slack>550000 ? 550000 : slack>0 ? (unsigned)slack : 0;
}
