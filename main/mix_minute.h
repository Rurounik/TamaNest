// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "nest_minute.h"
#include "mix_night.h"

// Caller owns the M!X guest. A dark screen alone is not a HALT.
static inline bool mix_sleep_quiet(Emu *e)
{
    return !(e->lcd.disp_on && e->lcd.sleep_out) && !tc_mix_ir_enabled(e) &&
           !periph_tone_hz(e);
}

static inline bool mix_sleep_halted(Emu *e)
{
    return e->halted && e->halt_hard && !e->pending_irq && !e->wake_req &&
           !e->stopped && !e->flash_busy && !e->btn_mask &&
           periph_next(e)==UINT32_MAX;
}

// The ROM waits for input at a second HALT after the final animation.
// Only this known PC and flag pair is eligible. It must never make a
// departed pet eligible for care, growth, status bars or home actions.
static inline bool mix_ghost_idle(const Emu *e,const MixPet *m)
{
    if(!e || !m || !m->ghost_halt || !tc_is_mix(e) ||
       e->pc!=0x02000000u+m->ghost_halt || !mix_room(e,m))return false;
    const uint8_t *p=e->a0ram+m->param;
    return (p[0x16]&0x10) && p[0x52]>=1 && p[0x52]<=4 &&
        !e->a0ram[m->seconds] && !e->a0ram[m->seconds+6] &&
        !(e->ioram[0x1908]&2) && !(e->ioram[0x190c]&1);
}

// Three independent phases. RTC :00 is used for calendar events. Pet
// minutes and the repeating 0..1200 call counter tick on the same one-
// second IRQ but need not share its zero. Only read identified layouts.
static inline NestNapPlan mix_sleep_plan(Emu *e,const MixPet *pet,
        int64_t now,int64_t last,int64_t owed,uint64_t gns,unsigned cost)
{
    const NestNapPlan none={0};
    if((!mix_pet_valid(e,pet) && !mix_ghost_idle(e,pet)) || !mix_sleep_quiet(e) || !mix_sleep_halted(e) ||
       (e->ioram[0x1904]&13)!=5 || e->rtc_cyc>=1000 ||
       (e->ioram[0x1910]&15)>9 || owed>=2000000 || owed < -1000000)return none;
    uint32_t rtc=periph_rtc_get(e);
    if(!rtc)return none;
    unsigned pet_sec=e->a0ram[pet->seconds];
    unsigned call=mix_call_counter(e,pet);
    if(call>1200)return none;
    unsigned seconds=60-rtc%60;
    if(60-pet_sec<seconds)seconds=60-pet_sec;
    if(1201-call<seconds)seconds=1201-call;
    // Anchor at the last executed millisecond. Include sub-ms phase and
    // the unpaid wall time, then let nest_plan subtract the adaptive lead.
    int64_t ns=(int64_t)(seconds*1000-e->rtc_cyc)*1000000 -
               (int64_t)(gns%1000000)-owed;
    return nest_plan(now,last+ns/1000,cost);
}

// One HALT stretch ends no later than the next second interrupt. All
// instruction execution, including the IRQ handler, uses ordinary slices.
static inline uint64_t mix_sleep_slice(Emu *e,uint64_t gns,uint32_t hz,uint64_t cycles)
{
    if(cycles<=20000 || e->rtc_cyc>=1000 || !mix_sleep_halted(e))return 0;
    uint64_t ns=(1000-e->rtc_cyc)*1000000ULL-gns%1000000;
    uint64_t cap=ns*hz/1000000000ULL;
    return cycles<cap ? cycles : cap;
}

// Only the portion of a quiet step beyond real elapsed time consumes
// deferred time. Keep the remainder in ns, outside the normal 2 s lag cap.
static inline int64_t mix_sleep_charge(NestMinute *q,bool quiet,int64_t owed,int64_t ns)
{
    owed+=nest_minute_take(q,quiet,ns-owed);
    // A fraction of a cycle can never execute in isolation. Hand the
    // final sub-millisecond back to the normal clock without rounding.
    if(quiet && q->left<1000000)owed+=nest_minute_take(q,true,q->left);
    return owed-ns;
}
