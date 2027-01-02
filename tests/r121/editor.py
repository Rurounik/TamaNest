#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run the firmware's date editor with a synthetic board clock and keys."""
from pathlib import Path
import subprocess, tempfile
s=Path("main/main.c").read_text()
start=s.index("static bool edit_datetime(void)\n{")
editor=s[start:s.index("\n}",start)+2]
rtc=Path("main/rtc_pcf85063.c").read_text()
calendar=rtc[rtc.index("static int64_t days_from_civil"):rtc.index("#if CONFIG_TAMANEST_BOARD_LCD154")]
stub=r"""
#include "rtc_pcf85063.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#define VL 160
#define vlcd_clear(...)
#define vlcd_title(...)
#define vlcd_rect(...)
#define vlcd_text(...)
#define vlcd_text_center(...)
#define vlcd_ampm(...)
#define vlcd_present()
#define ESP_LOGI(...)
#define vTaskDelay(...)
static int64_t now;
static uint32_t base,written;
static int s_keys,s_clock24,phase,delay,steps,writes;
static bool lost,remembered,read_error;
static const char *sequence;
static int64_t esp_timer_get_time(void){return now;}
static bool sys;
static void sys_time_from_rtc(void){sys=true;}
static uint8_t keys_poll(void){
    assert(steps++<1000);
    now+=delay;
    char c=*sequence++;
    return c=='B'?2:c=='A'?1:c=='C'?4:0;
}
static uint32_t live(void){return base+(now+phase)/1000000;}
bool rtc_read(rtc_time_t *t,bool *flag){
    if(read_error && steps)return false;
    rtc_from_secs(live(),t);*flag=lost;return true;
}
bool rtc_write(const rtc_time_t *t){
    ++writes;written=rtc_to_secs(t);return true;
}
bool rtc_restored(void){return remembered;}
"""
main=r"""
static void run(rtc_time_t t,const char *keys,int d,int expected){
    sequence=keys;base=rtc_to_secs(&t);delay=d;written=0;
    now=steps=writes=0;sys=false;
    assert(edit_datetime()==(expected!=-1));
    if(expected<=0)assert(!writes && !sys);
    else{
        assert(writes==1 && sys);
        assert(written==live()+expected-1);
    }
}
int main(void){
    int count=0;
    for(s_clock24=0;s_clock24<=1;++s_clock24)for(int s=0;s<60;++s)
      for(phase=0;phase<1000000;phase+=250000){
        rtc_time_t t={atoi(__DATE__+7),12,31,23,59,s};
        run(t,"BBBBB",200000,0);
        run(t,"BBBBB",14000000,0);
        run(t,"C",100000,-1);
        t.hour=9;t.minute=18;
        run(t,"BBBBAB",200000,61);
        run(t,"BBBABB",250000,3601);
        run(t,"BBBBAB",14000000,61);
        lost=remembered=true;run(t,"BBBBB",200000,1);
        lost=remembered=false;
        count+=7;
      }
    phase=0;read_error=true;
    run((rtc_time_t){atoi(__DATE__+7),12,31,23,58,59},"BBBBAB",100000,61);
    printf("%d editor confirmations, rollovers and cancellations OK\n",count+1);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/"editor"
    src=Path(tmp)/"editor.c"
    src.write_text(stub+calendar+editor+main)
    subprocess.run(["cc","-std=gnu17","-O2","-Imain",str(src),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
