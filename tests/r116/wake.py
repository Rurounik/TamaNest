#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run from the R116 source root. No ROM, network, SDK or board required.
Models GPIO capture and worker acknowledgments, with no pending key interrupt.
Uses the checkout's own sleep UI, key decoding and fallback wait condition.
The real RTC, ROM execution, FreeRTOS scheduling and display are not modeled.
"""
import sys, subprocess as sp, tempfile, re
from pathlib import Path as P
ui=P('main/nest_sleep_session.inc').read_text()
board=P('main/nest_sleep_board.h').read_text()
core=P('main/dmc_session.inc').read_text()
def body(s,anchor):
    begin=s.index(anchor)
    return s[begin:s.index('\n}',begin)+2]
slow,=re.findall(r'const bool slow = s_pet_asleep .*?;',core)
ab,=re.findall(r'if\(dc_timed && !nest_timer_wake\)wake_press=.*?;',core)
code=r'''
#include <assert.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include "nest_minute.h"
#include "dmc_keys.h"
enum {DC_RUN,DC_NAP_REQUEST,DC_PARKED,DC_RETURN};
static int dc_phase, s_time_warp=1, s_emu_task_h, s_pm_awake;
static bool s_lcd_off_shown=true,s_awake_released=true,s_low_exit,s_power_req,s_shot_at;
static bool s_pet_asleep=true,nest_timer_wake,dc_timed;
static int s_keys,s_btn_mask,s_key_gpio[3]={0,1,2},s_key_idle[3],s_nap_ms;
static int64_t now,delay,dc_retry_at,dc_wait_until,dc_save_at,nest_key_until;
static unsigned dc_cancel,dc_save_keys;
static uint8_t btn,raw_press,nest_wake_key,wake_press;
static NestNapPlan dc_plan;
static int dc_state(void){return dc_phase;}
static void dc_set(int x){dc_phase=x;}
static int64_t esp_timer_get_time(void){return now;}
static bool dc_replaying(void){return false;}
static bool dc_pre_save(void){return true;}
static bool dc_radio_busy(void){return false;}
static bool nest_on_battery(void){return true;}
static bool nest_key_down(void){return dc_phase==DC_NAP_REQUEST && raw_press;}
static int gpio_get_level(int pin){return (raw_press>>pin)&1;}
static int key_orient(int q){return q;}
#define esp_pm_lock_release(x) ((void)(x))
#define xTaskNotifyGive(x) ((void)(x))
#define mix_power_note(x,y) ((void)(x),(void)(y))
static bool nest_sleep_until(int64_t target){
    if(btn==255)return false;
    now+=8000000;
    nest_timer_wake=!btn;
    nest_wake_key=btn;
    nest_key_until=now+50000;
    return true;
}
static void vTaskDelay(int t){
    now+=t*1000;
    if(dc_phase==DC_NAP_REQUEST){dc_set(DC_PARKED);return;}
    assert(dc_phase==DC_RETURN);
    now+=delay;
    @ab@
    dc_set(DC_RUN);
}
@input@
@sleep@
static int run(int ms,int source,int cancel){
    now=dc_retry_at=2000000; delay=ms*1000; dc_wait_until=0;
    btn=source; raw_press=cancel>7?0:cancel; wake_press=0; dc_phase=DC_RUN;
    dc_save_keys=cancel>7?cancel:0;
    nest_wake_key=4; nest_key_until=0; s_btn_mask=0;
    assert(dc_minute_sleep(false,now,60000000));
    assert(dc_phase==DC_RUN);
    const int64_t first=now,last_key_t=0;
    DcHostKeys host={0};
    int pulse=0,first_c=-1,fast=0,seen=wake_press;
    while(now-first<1200000){
        s_btn_mask=dc_game_keys(&host,nest_input(now),now);
        seen|=s_btn_mask;
        @slow@
        if(now-first<140000 && !slow)fast++;
        if(s_btn_mask==4){
            if(first_c<0)first_c=(now-first)/1000;
            pulse+=slow?1000:5;
        }
        now+=slow?1000000:5000;
    }
    if(source==255){assert(!seen);return 1;}
    if(source!=4 && (!cancel || cancel==9 || cancel==10)){assert(seen==(cancel?(cancel&7):source));return 1;}
    return seen==4 && first_c==50 && pulse==90 && fast==28 && !host.held;
}
int main(int argc,char**argv){
    const int ms[]={0,10,25,40,48,49,50,51,55,75,99,100};
    int n=0,fail=0;
    for(int i=0;i<12;i++){
        for(int k=0;k<9;k++){const int keys[]={0,1,2,4,255,0,0,0,0};
            fail+=!run(ms[i],keys[k],k==5?4:k==6?9:k==7?10:k==8?12:0);n++;
        }
    }
    printf("Wake UI: %d/%d checks passed (including C latency and release)\n",n-fail,n);
    return fail?1:0;
}
'''
code=code.replace('@input@',body(board,'static uint8_t nest_input(')).replace('@sleep@',body(ui,'static bool dc_minute_sleep(')).replace('@slow@',slow).replace('@ab@',ab)
with tempfile.TemporaryDirectory() as d:
    src=P(d)/'wake.c'
    src.write_text(code)
    exe=P(d)/'wake'
    sp.run(['cc','-std=gnu17','-O2','-Imain','-Icomponents/dmc',str(src),'-o',str(exe)],check=True)
    sys.exit(sp.run([str(exe)]).returncode)
