// SPDX-License-Identifier: GPL-3.0-or-later
// Use the production writer. No ROM, board or filesystem mount required.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dmc.h"
static bool s_autotest,s_power_req,s_low_exit,dc_power_pen,nest_timer_wake,oom;
static bool s_sd_ok=true;
static int s_bat_pct=87;
static struct {int64_t start;}mix_power={9000000};
static unsigned nest_wake_key,nest_alarm_ms,nest_slept_ms;
#define heap_caps_malloc(n,cap) (oom ? NULL:malloc(n))
static unsigned opens;
static FILE *open_trace(const char *name,const char *mode){
    assert(!strcmp(name,dc_power_pen ? "/sdcard/R121PLOG.CSV":"/sdcard/R121DLOG.CSV"));
    ++opens;
    return fopen("test.csv",mode);
}
#define fopen open_trace
#include "dmc_naps.h"
#undef fopen
static void emit(unsigned i){
    const bool button=i%2;
    DmcNapInfo info={button?DMC_NAP_STOP:DMC_NAP_LIMIT,7};
    dc_log_prepare(11000000,900000000,480000000,150090,82800,&info,0,150000);
    nest_timer_wake=!button;
    nest_wake_key=button?4:0;
    nest_alarm_ms=479000;
    nest_slept_ms=button?18500:479000;
    dc_log_return(i!=516,400000,400077,525077,18500000,9,0,1120);
}
int main(void){
    oom=true;emit(1);dc_log_finish();assert(!opens && !dc_log);
    oom=false;dc_logged=0;
    for(unsigned i=1;i<=516;i++)emit(i);
    assert(!opens && !dc_watch);
    s_low_exit=true;dc_log_finish();assert(!opens);s_low_exit=false;
    dc_log_finish();
    dc_power_pen=true;dc_logged=dc_dumped=0;
    DmcNapInfo info={DMC_NAP_SCREEN,648};
    dc_log_prepare(11000000,43200000000LL,38899330000LL,7000000,72040,&info,21,450000);
    dc_entry.sync_on=dc_entry.rtc_sample=1;
    dc_entry.rtc_diff_ms=dc_entry.adjust_ms=-1125;dc_entry.recoveries=1;
    dc_entry.saved=1;dc_entry.checkpoint=65000;nest_timer_wake=true;nest_wake_key=0;
    dc_log_return(true,500000,500020,600020,38898780000ULL,0,21,24539);
    dc_log_finish();
    assert(opens==2);
    FILE *f=fopen("test.csv","r"); assert(f);
    char buf[512];int n=0;
    while(fgets(buf,sizeof buf,f)){
        unsigned commas=0;
        for(const char *p=buf;*p;++p)commas+=*p==',';
        assert(commas==33);
        if(!n)assert(strstr(buf,"forecast_us,alarm_ms,sleep_ms"));
        if(n==1)assert(strstr(buf,",5,516,2000,82800,87,900000,budget,7,480000,150090,479000,18500,key,4,77,18500,125000,9,"));
        if(n==2)assert(strstr(buf,",battery,7,480000,150090,479000,479000,timer,0,"));
        if(n==512)assert(strstr(buf,",0,0,rejected,0,"));
        if(n==513){assert(strstr(buf,",1,1,2000,72040,87,43200000,screen,648,38899330,"));assert(strstr(buf,",21,37800000,450,saved,65000,24539,1,1,-1125,-1125,1"));}
        ++n;
    }
    assert(n==514);
    fclose(f);remove("test.csv");free(dc_log);
    puts("R121 diary OK");
}
