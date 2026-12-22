// SPDX-License-Identifier: GPL-3.0-or-later
// One virtual board per process. Reuse the actual DMC session, the ROM's
// own startup and the host BSP. Only task scheduling and the RTC differ.
#define DMC_CLOCK_TEST 1
#define main dmc_ui_main
#include "dmc_ui.c"
#undef main

extern int64_t test_phase(Dmc *);
static int64_t now_us,origin_us,skew_us,per_nap,finish_us;
static int64_t next_save=60000000,next_park=6500000;
static unsigned reads,naps,wakes;
static bool was_lit,menu_pending;

static int64_t esp_timer_get_time(void){return now_us+=2;}
static bool shared_time(uint32_t *secs){
    ++reads;
    *secs=1759968000u+(origin_us+now_us+skew_us)/1000000;
    return true;
}
static void vTaskDelay(int ticks){
    if(dc_state()==DC_PARKED){
        assert(dc_plan.wake_us>now_us);
        dc_naps.last_ms=(dc_plan.wake_us-now_us)/1000;
        now_us=dc_plan.wake_us;
        skew_us+=per_nap;
        ++naps;
        next_park=dc_wait_until=dc_plan.target_us+350000;
        dc_naps.measuring=true;
        dc_set(DC_RETURN);
        return;
    }
    if(dc_state()==DC_PAUSED){
        now_us+=dc_periodic?73000:30000000;
        next_save=now_us+60000000;
        dc_set(DC_RUN);
        return;
    }
    assert(dc_state()==DC_RUN);
    if(dc_light!=was_lit){
        if(dc_light)++wakes;
        was_lit=dc_light;
        next_park=now_us+350000;
    }
    s_lcd_off_shown=!dc_light;
    s_btn_mask=now_us>1000000 && now_us<1100000?2:0;
    if(!dc_replaying()){
        if(now_us>=finish_us){dc_set(DC_END);return;}
        if(menu_pending && now_us>=10000000){
            menu_pending=false;
            dc_wait_until=0;
            dc_periodic=false;
            dc_set(DC_REQUEST);
            return;
        }
        if(dc_save_ready(now_us,next_save)){
            dc_wait_until=0;
            dc_periodic=true;
            dc_set(DC_REQUEST);
            return;
        }
        // Finish awake so the final measurement contains no unexecuted credit.
        if(now_us>=next_park && now_us<finish_us-60000000 && !dc_light){
            next_park=now_us+2000000;
            dc_set(DC_NAP_REQUEST);
            return;
        }
    }
    now_us+=ticks*1000;
}

void clock_run(Dmc *d,unsigned hours,const char *scenario){
    const int64_t day=INT64_C(86400000000);
    dc_guest=d;
    s_emu_running=s_emu_task_alive=s_dmc_active=true;
    s_clock_sync=strcmp(scenario,"off")!=0;
    menu_pending=strcmp(scenario,"base")!=0;
    if(!strcmp(scenario,"ahead"))per_nap=125000;
    if(!strcmp(scenario,"behind"))per_nap=-125000;
    origin_us=test_phase(d);
    finish_us=hours*INT64_C(3600000000);
    assert(dc_clock_offset(0,day-250000)==750000);
    assert(dc_clock_offset(86399,250000)==-750000);
    dc_minute_reset();
    dc_set(DC_RUN);
    dc_worker(NULL);
    assert(dc_state()==DC_DONE && !menu_pending && naps && wakes);
    int64_t diff=(test_phase(d)-origin_us-now_us-skew_us+3*day+day/2)%day-day/2;
    printf("%s %uh, %u reads, %u naps, %u wakes, end error %+.3fs\n",
           scenario,hours,reads,naps,wakes,diff/1e6);
    fflush(stdout);
    if(s_clock_sync)assert(reads>3 && llabs(diff)<1500000);
    else assert(!reads && llabs(diff+30000000)<100000);
}
