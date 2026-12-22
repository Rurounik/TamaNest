// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include "pix_pcm.h"

// The worker publishes only the most recent window. The UI copies it
// under s_ready_mtx. The serial monitor on the PC is the only recorder.
enum { PX_WINDOW_US=3000000 };
typedef struct {
    unsigned ms,ticks,draws,sent,cpu_us,render_us,blit_us,lag_us,late;
    unsigned min_fill,gaps,shorts,lost,loads,coalesced,extended,restored;
    unsigned cam,advance_us,key_us;
} PxRow;
typedef struct {
    int64_t start;
    PxRow curr,latest;
    uint32_t total,prev_sent,prev_gaps,prev_short,prev_lost,prev_loads;
    uint32_t displayed,panel_max,prev_extended,prev_restored;
} PxReport;
static inline uint32_t px_counter(const uint32_t *n) {
    return __atomic_load_n(n,__ATOMIC_RELAXED);
}
static inline void px_meter_start(PxReport *d,const PxPcm *q,int64_t t,unsigned loads) {
    d->start=t;d->curr=(PxRow){.min_fill=PX_PCM_CAP};
    d->prev_sent=px_counter(&d->displayed);d->prev_gaps=px_counter(&q->audible_gaps);
    d->prev_short=px_counter(&q->underruns);d->prev_lost=px_counter(&q->dropped);
    d->prev_extended=px_counter(&q->extended);d->prev_restored=px_counter(&q->restored);
    d->prev_loads=loads;
}
static inline void px_meter_finish(PxReport *d,const PxPcm *q,int64_t t,unsigned loads) {
    PxRow r=d->curr;
    if(r.ticks && t-d->start>=250000) {
        r.ms=(unsigned)((t-d->start+500)/1000);
        if(!r.ms)r.ms=1;
        r.sent=px_counter(&d->displayed)-d->prev_sent;
        r.blit_us=__atomic_exchange_n(&d->panel_max,0,__ATOMIC_RELAXED);
        r.gaps=px_counter(&q->audible_gaps)-d->prev_gaps;
        r.shorts=px_counter(&q->underruns)-d->prev_short;
        r.lost=px_counter(&q->dropped)-d->prev_lost;
        r.extended=px_counter(&q->extended)-d->prev_extended;
        r.restored=px_counter(&q->restored)-d->prev_restored;
        r.loads=loads-d->prev_loads;
        d->latest=r;
        d->total++;
    }
    px_meter_start(d,q,t,loads);
}
static inline void px_row_text(char *buf,size_t n,const PxRow *r,unsigned index) {
    unsigned speed=(unsigned)((r->ticks*100000ULL+75u*r->ms/2)/(75u*r->ms));
    unsigned fps=(unsigned)((r->sent*10000ULL+r->ms/2)/r->ms);
    snprintf(buf,n,"[PIX] #%u ms=%u speed=%u%% ticks=%u render=%u updates=%u.%u "
             "step_us=%u ppu_us=%u lcd_us=%u lag_us=%u late=%u merged=%u "
             "pcm_min=%u empty=%u gaps=%u drop=%u pages=%u hold_ms=%u trim_ms=%u cam=%u nav_ms=%u key_us=%u",
             index,r->ms,speed,r->ticks,r->draws,fps/10,fps%10,r->cpu_us,
             r->render_us,r->blit_us,r->lag_us,r->late,r->coalesced,r->min_fill==PX_PCM_CAP ? 0 : r->min_fill,
             r->shorts,r->gaps,r->lost,r->loads,(r->extended+16)/32,(r->restored+16)/32,
             r->cam,(r->advance_us+500)/1000,r->key_us);
}
