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
