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
    return 0;
}
