// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the production handshake on two cooperative host stacks. Share
// the same timer/GPIO/codec doubles used for Digimon and Pix.
#include <ucontext.h>
#include <string.h>
#define main direct_sleep_checks
#include "nest_minute_test.c"
#undef main
#include "tc.h"
static uint32_t rs_fnv(const uint8_t *p,size_t n){(void)p;(void)n;return 0;}
#include "mix_pet.h"
#include "mix_minute.h"

static Emu guest,*s_emu=&guest;
static const MixPet layout={.param=0x100,.seconds=0x600};
static uint32_t second=15,tone,deadline=UINT32_MAX;
static bool ir;
uint32_t g_tc_rtc_wr;
uint32_t periph_rtc_get(Emu *e){return (e->ioram[0x1908]&2)?0:36000+second;}
uint32_t periph_tone_hz(Emu *e){(void)e;return tone;}
uint32_t periph_next(Emu *e){(void)e;return deadline;}
bool tc_mix_ir_enabled(const Emu *e){(void)e;return ir;}
static bool mix_now_busy(void){return radio;}
static bool s_emu_running=true,s_emu_task_alive=true,s_pet_asleep=true,s_present_on=true;
static bool s_presenting,s_emu_job,s_snap_req,s_clk_resync,s_vlcd_direct;
static int s_pm_emu,s_emu_task_h=2,grow;
static unsigned s_rtc_wr_seen,s_tone_last,s_tone_head,s_tone_tail;
static uint8_t s_btn_hide,s_pulse_keys;
enum {EG_IDLE};
static int ezgrow_state(void){return grow;}
static void esp_pm_lock_release(int lock){assert(lock==s_pm_awake);}
static bool timeout,busy,inside;
static int64_t last,anchor;
static unsigned char stack[65536];
static ucontext_t ui,worker;
static void handoff(int n){
    now+=1000*n;
    if(!timeout){
        if(inside){inside=false;assert(!swapcontext(&worker,&ui));inside=true;}
        else {inside=true;assert(!swapcontext(&ui,&worker));inside=false;}
    }
}
static void notify(int id){assert(id==s_emu_task_h);}
#define vTaskDelay handoff
#define xTaskNotifyGive notify
#include "mix_sleep_session.inc"
#include "mix_sleep_ui.inc"
#undef xTaskNotifyGive
#undef vTaskDelay
static void run(void){mix_sleep_park(&last,0,0,busy);}
static void ready(void){
    mix_sleep_reset();
    now+=3000000;
    anchor=last=now;
    mix_nap.retry_at=now;
    assert(!getcontext(&worker));
    worker.uc_link=&ui;
    worker.uc_stack.ss_sp=stack;
    worker.uc_stack.ss_size=sizeof stack;
    makecontext(&worker,run,0);
}
static void finish(void){
    assert(mix_sleep_phase()==MIX_REPLAY);
    handoff(1);
    assert(!panels && !s_minute_audio && !timer && !armed && s_awake_released && s_pm_on[2]);
    assert(mix_nap.minute.left==(last-anchor)*1000 && last==now-1000);
    int64_t ns=mix_nap.minute.left;
    assert(mix_sleep_charge(&mix_nap.minute,true,0,ns)==0);
    mix_sleep_paid();
    assert(mix_sleep_phase()==MIX_RUN);
}
static void plan(void){
    guest.dev.ttbr_reset=0x02000000;
    guest.halted=guest.halt_hard=true;
    guest.ioram[0x1904]=5;
    guest.a0ram[layout.param+0x52]=2;
    mix_pet=&layout;
    uint8_t *p=guest.a0ram+layout.seconds;
    *p=15;guest.rtc_cyc=250;
    NestNapPlan a=mix_sleep_plan(s_emu,mix_pet,1000000,999000,500000,250000,10);
    assert(a.target_us==45748250 && a.wake_us==45150767);
    guest.rtc_cyc=0;
#define NEXT() mix_sleep_plan(s_emu,mix_pet,0,0,0,0,10).target_us
    assert(NEXT()==45000000);
    *p=45;assert(NEXT()==15000000);
    p[4]=1198&255;p[5]=1198>>8;assert(NEXT()==3000000);
    p[4]=255;assert(!NEXT());
    p[4]=p[5]=0;*p=60;assert(!NEXT());
    *p=15;second=59;guest.rtc_cyc=900;assert(!NEXT());
    guest.rtc_cyc=0;second=15;
    assert(!mix_sleep_plan(s_emu,NULL,0,0,0,0,10).target_us);
    assert(mix_sleep_slice(s_emu,250000,30000000,999999999)==29992500);
    guest.pending_irq=1;assert(!NEXT() && !mix_sleep_slice(s_emu,0,30000000,999999999));
    guest.pending_irq=0;guest.ioram[0x1908]=2;assert(!NEXT());guest.ioram[0x1908]=0;
    guest.ioram[0x1910]=0x1b;assert(!NEXT());guest.ioram[0x1910]=0x15;
    deadline=1000;assert(!NEXT());deadline=UINT32_MAX;
    guest.lcd.sleep_out=guest.lcd.disp_on=true;assert(!NEXT());guest.lcd.disp_on=false;
#undef NEXT
}
int main(void){
    plan();
    s_awake_released=true;
#define REFUSE(flag) do{ready();flag=1;assert(!mix_sleep_ui(now));flag=0;assert(mix_sleep_phase()==MIX_RUN && !sleeps);}while(0)
    REFUSE(usb);REFUSE(charging);REFUSE(s_bat_chg);REFUSE(radio);REFUSE(ir);
    REFUSE(tone);REFUSE(s_tone_head);REFUSE(s_btn_mask);REFUSE(s_keys);
    REFUSE(s_snap_req);REFUSE(s_clk_resync);REFUSE(s_emu_job);REFUSE(s_vlcd_direct);
    REFUSE(s_power_req);REFUSE(s_shot_at);REFUSE(s_presenting);REFUSE(grow);
    REFUSE(busy);REFUSE(timeout);REFUSE(guest.wake_req);REFUSE(guest.flash_busy);
    ready();s_time_warp=2;assert(!mix_sleep_ui(now));s_time_warp=1;
    ready();s_bat_pct=5;assert(!mix_sleep_ui(now));s_bat_pct=80;
    ready();blocked=true;assert(mix_sleep_ui(now));finish();blocked=false;
    assert(!sleeps && mix_nap.rejected==1);
    ready();int64_t start=now;
    assert(mix_sleep_ui(now) && now==start+44400010);
    assert(mix_nap.wait_until==start+45350000 && mix_nap.naps==1);
    finish();assert(!mix_sleep_ui(now) && sleeps==1);
    ready();early=true;s_awake_released=false;
    assert(mix_sleep_ui(now) && !mix_nap.wait_until && mix_nap.last_ms==3210);
    assert(nest_input(now)==2 && mix_nap.wake==2);
    finish();assert(sleeps==2);
    assert(!mix_sleep_keys(2,true,true) && mix_sleep_keys(0,false,true)==2);
    assert(!mix_sleep_keys(2,true,false) && s_btn_hide==2 && !mix_nap.wake);
    NestMinute m;
    nest_minute_begin(&m,58000000,now,1000);
    int64_t debt=m.left;
    for(int i=0;i<2;i++){
        assert(!mix_sleep_charge(&m,true,1000000,1001000000));
        debt-=1000000000;
        for(int j=0;j<7000;j++){
            assert(!mix_sleep_charge(&m,false,1000000,1000000));
            assert(m.left==debt);
        }
    }
    assert(m.events==2 && m.left==56000000000LL);
    assert(mix_sleep_charge(&m,true,0,m.left-3)==3 && !m.left);
    return 0;
}
