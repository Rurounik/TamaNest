// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "nest_minute.h"
// The TG18 has a hardware alarm. Its own power-off state, NOT a dark
// backlight, guarantees there is no ARM code between now and that edge.
// All deadlines are wall microseconds; guest CPU/accounting uses ns.
static inline NestNapPlan t18_plan(int64_t now,int64_t last,int64_t owed,
                                   int64_t until_alarm,int pct)
{
    int64_t limit=(pct<=20 ? 900LL : 43200LL)*1000000;
    if(until_alarm<=0 || owed<0 || owed>=2000000 || last>now) return (NestNapPlan){0};
    if(until_alarm>limit)until_alarm=limit;
    int64_t target=last+until_alarm-owed/1000;
    // No ROM replay cost: leave time for the PMIC and codec restoration.
    int64_t wake=target-30000;
    if(wake-now<NEST_MIN_SLEEP_US)return (NestNapPlan){0};
    return (NestNapPlan){target,wake};
}
// Charge only actual elapsed time, even for an aborted sleep or an early
// button. Never execute the first instruction of a wake in this bulk pass.
static inline int64_t t18_settle(int64_t end,int64_t *last,int64_t *owed,
                                 uint64_t *guest,NestNapPlan plan)
{
    int64_t elapsed=end-*last;
    if(elapsed<=0)return 0;
    int64_t stop=plan.target_us-2000;
    int64_t paid=(end<stop?end:stop)-*last;
    if(paid<0)paid=0;
    for(int64_t left=paid;left>0;){
        uint32_t part=(uint32_t)(left>3600000000LL?3600000000LL:left);
        t18g_run_us(part,0);
        left-=part;
    }
    *guest+=(uint64_t)paid*1000;
    *owed+=(elapsed-paid)*1000;
    *last=end;
    return paid;
}
