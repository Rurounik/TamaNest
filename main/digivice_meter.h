// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/idf_additions.h"
#endif

// Read the peer core from the normal play loops. The observation is
// approximate and diagnostic only. Never dereference a sampled handle.
// No tick/idle hook, extra timer, task or changes to the scheduler.
typedef struct { uint32_t busy,idle; } DvSamples;

#if defined(ESP_PLATFORM) || defined(DV_METER_TEST)
typedef struct {
    TaskHandle_t idle;
    DvSamples samples;
    int64_t due;
} DvMeter;
static DvMeter dv_meters[2];

// Before the worker starts there are no observers. The UI binds CPU 0,
// then the pinned worker publishes CPU 1's own idle task at startup.
static void dv_meter_reset(void)
{
    dv_meters[0]=(DvMeter){.idle=xTaskGetIdleTaskHandle()};
    dv_meters[1]=(DvMeter){0};
}
static void dv_meter_worker(void)
{
    __atomic_store_n(&dv_meters[1].idle,xTaskGetIdleTaskHandle(),__ATOMIC_RELEASE);
}
static inline void dv_meter_poll(unsigned peer,int64_t now)
{
    DvMeter *m=&dv_meters[peer];
    if(now<m->due)return;
    TaskHandle_t idle=__atomic_load_n(&m->idle,__ATOMIC_ACQUIRE);
    if(!idle)return;
    // Vary the minimum interval to reduce phase locking to audio/video.
    // A late poll samples once and never tries to replay missed samples.
    m->due=now+3000+((uint32_t)now&2047u);
    TaskHandle_t current=xTaskGetCurrentTaskHandleForCore(peer);
    if(current==idle)++m->samples.idle;
    else if(current)++m->samples.busy;
}
// Called by the worker after the UI released TG_PAUSE, before PARKED.
// Neither producer polls again until play resumes.
static DvSamples dv_meter_take(unsigned cpu)
{
    DvSamples v=dv_meters[cpu].samples;
    dv_meters[cpu].samples=(DvSamples){0};
    dv_meters[cpu].due=0;
    return v;
}
#else
static void dv_meter_reset(void) {}
static void dv_meter_worker(void) {}
static void dv_meter_poll(unsigned peer,int64_t now) {(void)peer;(void)now;}
static DvSamples dv_meter_take(unsigned cpu) {(void)cpu;return (DvSamples){0};}
#endif

static void dv_meter_text(char text[16],DvSamples s)
{
    uint64_t total=(uint64_t)s.busy+s.idle;
    if(!total){snprintf(text,16,"n/a");return;}
    unsigned pct=(unsigned)(((uint64_t)s.busy*1000+total/2)/total);
    snprintf(text,16,"%u.%u%%",pct/10,pct%10);
}

// Gaps between completed ROM frames, including identical pictures.
// Count overlaps separately. A page read or a motion IRQ in a slow
// interval is a correlation, not a measurement of its entire cost.
typedef struct {
    unsigned bins[4],sd,motion,both;
    unsigned pages,io_ms,peak_gap,peak_io,peak_render,peak_motion;
    unsigned recent[20],head,count,spans,on_time,near_target;
    unsigned within_1010,over_1250,late_run,longest_run;
    unsigned within_frame;
    uint64_t span_us,worst_us,gap_total;
    // Last 96 disjoint blocks of 20 ROM intervals, newest at block_pos-1.
    // The sliding sum above remains the source of the aggregate counters.
    uint32_t blocks[96],block_pos,block_count;
} DvCadence;

static inline void dv_interval(DvCadence *c,unsigned gap,unsigned pages,unsigned io_ms,
                               unsigned render_us,bool motion)
{
    if(gap) {
        c->gap_total+=gap;
        c->within_frame+=gap<=50000;
        // One sliding sum of 20 completed ROM intervals. No new timer,
        // per-frame logging or interpolation samples. Reset at each pause.
        if(c->count==20)c->span_us-=c->recent[c->head];
        else ++c->count;
        c->recent[c->head]=gap;
        if(++c->head==20)c->head=0;
        c->span_us+=gap;
        if(!c->head) {
            c->blocks[c->block_pos]=c->span_us>UINT32_MAX?UINT32_MAX:(uint32_t)c->span_us;
            if(++c->block_pos==96)c->block_pos=0;
            if(c->block_count<96)++c->block_count;
        }
        if(c->count==20) {
            ++c->spans;
            if(c->span_us<=1000000)++c->on_time;
            else if(c->span_us<=1050000)++c->near_target;
            // Keep the strict R50 bins. These two counters separately
            // identify small timing errors and sustained drops below 16 Hz.
            if(c->span_us<=1010000)++c->within_1010;
            if(c->span_us>1250000)++c->over_1250;
            if(c->span_us>c->worst_us)c->worst_us=c->span_us;
        }
        unsigned bin=(gap>55000)+(gap>75000)+(gap>100000);
        ++c->bins[bin];
        c->late_run=bin?c->late_run+1:0;
        if(c->late_run>c->longest_run)c->longest_run=c->late_run;
        bool sd=pages!=c->pages;
        if(bin) {
            if(sd && motion)++c->both;
            else if(sd)++c->sd;
            else if(motion)++c->motion;
        }
        if(gap>c->peak_gap) {
            c->peak_gap=gap;
            c->peak_io=io_ms-c->io_ms;
            c->peak_render=render_us;
            c->peak_motion=motion;
        }
    }
    c->pages=pages;c->io_ms=io_ms;
}

static inline unsigned dv_block(const DvCadence *c,unsigned back)
{
    return back<c->block_count?c->blocks[(c->block_pos+95-back)%96]:0;
}

static inline uint64_t dv_tail(const DvCadence *c)
{
    uint64_t tail=0;
    for(unsigned j=0;j<c->head;j++)tail+=c->recent[j];
    return tail;
}

// Count only complete intervals. A launch, menu dwell or the last partial
// interval must not depress this measure. Keep the session FPS as well.
static inline unsigned dv_cadence_milli(const DvCadence *c,unsigned gaps)
{
    return c->gap_total?(unsigned)((1000000000ULL*gaps+c->gap_total/2)/c->gap_total):0;
}
