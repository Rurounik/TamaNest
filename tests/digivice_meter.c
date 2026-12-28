// SPDX-License-Identifier: GPL-3.0-or-later
// gcc -std=gnu17 -O2 -Wall -Wextra -Werror -Imain tests/digivice_meter.c -o /tmp/dvmeter && /tmp/dvmeter
#include <assert.h>
#include <string.h>
#include <stdint.h>
#define DV_METER_TEST 1
typedef void *TaskHandle_t;
static int idle[2],task;
static unsigned core,observations;
static TaskHandle_t active;
static TaskHandle_t xTaskGetIdleTaskHandle(void){return &idle[core];}
static TaskHandle_t xTaskGetCurrentTaskHandleForCore(int peer) {
    assert(peer==1-(int)core);
    ++observations;
    return active;
}
#include "digivice_meter.h"
static void check(unsigned cpu,const char *expected) {
    char text[16];
    dv_meter_text(text,dv_meter_take(cpu));
    assert(!strcmp(text,expected));
}
int main(void) {
    core=0;
    dv_meter_reset();
    dv_meter_poll(1,1000); // worker still starting
    assert(!observations);
    core=1;dv_meter_worker();
    int64_t now=1000;
    for(int i=0;i<100;i++) {
        for(core=0;core<2;core++) {
            active=i<(core?25:75)?&task:&idle[1-core];
            dv_meter_poll(1-core,now);
            dv_meter_poll(1-core,now+1); // no repeated observation
        }
        now+=6000;
    }
    assert(observations==200);
    check(0,"25.0%");check(1,"75.0%");
    check(0,"n/a");check(1,"n/a");
    now+=9000000000LL;
    core=1;active=&task;dv_meter_poll(0,now);
    core=0;active=&idle[1];dv_meter_poll(1,now);
    assert(observations==202);
    check(0,"100.0%");check(1,"0.0%");
    active=NULL;dv_meter_poll(1,now+8000);
    check(1,"n/a");
    dv_meter_reset();dv_meter_poll(1,now+9000);
    assert(observations==203);
    DvCadence c={0};
    dv_interval(&c,0,10,90,70,false);
    dv_interval(&c,55000,11,95,30,false);
    dv_interval(&c,55001,11,95,33,false);
    dv_interval(&c,75000,12,103,39,false);
    dv_interval(&c,75001,12,103,51,true);
    dv_interval(&c,100000,13,106,6000,true);
    dv_interval(&c,100001,15,114,7250,true);
    assert(c.bins[0]==1 && c.bins[1]==2 && c.bins[2]==2 && c.bins[3]==1);
    assert(c.sd==1 && c.motion==1 && c.both==2);
    assert(c.peak_gap==100001 && c.peak_io==8 && c.peak_render==7250 && c.peak_motion);
    c=(DvCadence){0};
    dv_interval(&c,0,0,0,0,false);
    for(unsigned i=0;i<19;i++)dv_interval(&c,50000,0,0,0,false);
    assert(!c.spans && c.count==19);
    dv_interval(&c,50000,0,0,0,false);
    assert(c.spans==1 && c.on_time==1 && c.worst_us==1000000);
    dv_interval(&c,50001,0,0,0,false);
    dv_interval(&c,99999,0,0,0,false);
    assert(c.near_target==2 && c.span_us==1050000);
    dv_interval(&c,50001,0,0,0,false);
    assert(c.spans==4 && c.on_time==1 && c.near_target==2 && c.worst_us==1050001);
    for(unsigned i=0;i<20;i++)dv_interval(&c,50000,0,0,0,false);
    assert(c.spans==24 && c.on_time==2 && c.span_us==1000000 && c.worst_us==1050001);
    c=(DvCadence){0};
    for(unsigned i=0;i<10;i++) {
        dv_interval(&c,90000,0,0,0,false);
        dv_interval(&c,10000,0,0,0,false);
    }
    assert(c.on_time==1 && c.bins[2]==10);
    assert(c.within_frame==10 && dv_cadence_milli(&c,20)==20000);
    for(unsigned i=0;i<20;i++)dv_interval(&c,UINT32_MAX,0,0,0,false);
    assert(c.worst_us==20ULL*UINT32_MAX);
    assert(c.gap_total==1000000+20ULL*UINT32_MAX && dv_cadence_milli(&c,40)==0);
    assert(c.longest_run==20 && c.over_1250>0);
    c=(DvCadence){0};
    for(unsigned i=0;i<19;i++)dv_interval(&c,50000,0,0,0,false);
    dv_interval(&c,60000,0,0,0,false);
    assert(c.spans==1 && c.within_1010==1 && c.on_time==0);
    dv_interval(&c,50001,0,0,0,false);
    assert(c.spans==2 && c.within_1010==1 && c.near_target==2);
    dv_interval(&c,289999,0,0,0,false);
    assert(c.span_us==1250000 && !c.over_1250);
    dv_interval(&c,55001,0,0,0,false);
    assert(c.over_1250==1 && c.longest_run==2);
    dv_interval(&c,55000,0,0,0,false);
    assert(!c.late_run && c.longest_run==2);
    c=(DvCadence){0};
    assert(!dv_cadence_milli(&c,0));
    for(unsigned i=0;i<1000;i++)dv_interval(&c,50001,0,0,0,false);
    assert(!c.within_frame && dv_cadence_milli(&c,1000)==20000);
    dv_interval(&c,100000,0,0,0,false);
    assert(dv_cadence_milli(&c,1001)==19980);
    c=(DvCadence){0};
    for(unsigned i=0;i<100;i++)for(unsigned j=0;j<20;j++)
        dv_interval(&c,50000+i,0,0,0,false);
    assert(c.block_count==96 && dv_block(&c,0)==1001980 && dv_block(&c,95)==1000080);
    assert(!dv_block(&c,96) && !dv_tail(&c));
    for(unsigned j=0;j<7;j++)dv_interval(&c,40000,0,0,0,false);
    assert(dv_tail(&c)==280000 && dv_block(&c,0)==1001980);
    c=(DvCadence){0};
    for(unsigned j=0;j<20;j++)dv_interval(&c,UINT32_MAX,0,0,0,false);
    assert(dv_block(&c,0)==UINT32_MAX && dv_tail(&c)==0);
    return 0;
}
