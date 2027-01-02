// SPDX-License-Identifier: GPL-3.0-or-later
// Digimon Color and Pendulum Color. Only the UI owns the physical panel,
// battery, codec and sleep entry. The worker alone owns the live GPCE4.
#include "nest_minute.h"
#include "dmc_naps.h"
static unsigned dc_replay_active,dc_cancel;
static bool dc_periodic,dc_timed;
static int64_t dc_retry_at,dc_wait_until,dc_save_at,dc_probe_until;
static NestNapPlan dc_plan;

static bool dc_replaying(void){
    return __atomic_load_n(&dc_replay_active,__ATOMIC_ACQUIRE)!=0;
}
static void dc_minute_reset(void){
    dc_retry_at=dc_wait_until=0;
    dc_plan=(NestNapPlan){0};
    __atomic_store_n(&dc_replay_active,0,__ATOMIC_RELEASE);
}
static void dc_minute_credit(NestMinute *m,int64_t start,int64_t end,unsigned scale){
    nest_minute_begin(m,end-start,end,scale);
    __atomic_store_n(&dc_replay_active,m->left!=0,__ATOMIC_RELEASE);
}
static void dc_minute_paid(NestMinute *m){
    if(!m->left)__atomic_store_n(&dc_replay_active,0,__ATOMIC_RELEASE);
}

static bool dc_busy(void){
    return __atomic_load_n(&dc_cancel,__ATOMIC_ACQUIRE) || s_btn_mask ||
        s_power_req || s_low_exit || !s_emu_running || s_vlcd_direct ||
        s_time_warp!=1 || s_clk_resync || dc_radio_busy() || mix_now_busy();
}
static bool dc_stop(void){
    return dc_busy() || esp_timer_get_time()>=dc_probe_until;
}
static void *dc_probe_alloc(size_t size){
    return heap_caps_malloc(size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
}

// Absolute time of the last executed guest cycle, including any partial
// step still owed. Keep a measured margin for replay and normal SD saves.
static bool dc_park(Dmc *d,NestMinute *m,bool safe,int64_t base){
    if(!safe || m->left || dc_busy() || s_tone_last ||
       (s_spk_dev && s_tone_head!=s_tone_tail))return false;
    const int64_t start=esp_timer_get_time();
    int64_t limit=s_bat_pct<=20 ? 900000000LL : 3600000000LL;
    const bool save=dc_save_at-base<=limit;
    if(save)limit=dc_save_at-base;
    if(limit< NEST_MIN_SLEEP_US)return false;
    dc_probe_until=start+150000;
    DmcNapInfo info;
    uint32_t span=dmc_sleep_forecast(d,(uint32_t)limit,dc_probe_alloc,dc_stop,&info);
    const int64_t now=esp_timer_get_time();
    const int64_t wake=base+span-120000-(now-start)*5/4;
    if(!span || wake-now<NEST_MIN_SLEEP_US || dc_busy())return false;
    dc_log_prepare(start,limit,span,now-start,dmc_clock_seconds(d),&info,save);
    dc_plan=(NestNapPlan){base+span,wake};
    pm_hold(s_pm_emu,false);
    dc_set(DC_PARKED);
    while(dc_state()==DC_PARKED)vTaskDelay(1);
    pm_hold(s_pm_emu,true);
    return true;
}
static bool dc_save_ready(int64_t now,int64_t periodic_at){
    if(dc_wait_until && (s_keys || s_btn_mask))dc_wait_until=0;
    return now>=periodic_at && (!dc_wait_until || (now>=dc_wait_until && s_lcd_off_shown));
}
static bool dc_minute_sleep(bool busy,int64_t now,int64_t autosave){
    if(busy || !s_lcd_off_shown || s_keys || s_btn_mask || s_time_warp!=1 ||
       dc_replaying() || s_low_exit || s_power_req || s_shot_at || dc_radio_busy()){
        dc_retry_at=0;
        return false;
    }
    if(now<dc_wait_until)return false;
    if(!dc_retry_at)dc_retry_at=now+350000;
    if(now<dc_retry_at)return false;
    dc_retry_at=now+2000000;
    if(!nest_on_battery() || nest_key_down())return false;
    dc_save_at=autosave;
    __atomic_store_n(&dc_cancel,0,__ATOMIC_RELEASE);
    int old=DC_RUN;
    if(!__atomic_compare_exchange_n(&dc_phase,&old,DC_NAP_REQUEST,false,
                                     __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return false;
    if(s_emu_task_h)xTaskNotifyGive(s_emu_task_h);
    // Latch taps during the bounded forecast, even if released before
    // the game task can poll again. C still follows its normal menu path.
    uint8_t press=0;
    while(dc_state()==DC_NAP_REQUEST){
        if(nest_key_down()){
            uint8_t raw=0;
            for(int i=0;i<3;i++)
                if(gpio_get_level(s_key_gpio[i])!=s_key_idle[i])raw|=1u<<i;
            press|=key_orient(raw);
            __atomic_store_n(&dc_cancel,1,__ATOMIC_RELEASE);
        }
        vTaskDelay(1);
    }
    if(press){
        nest_wake_key=press;
        nest_key_until=esp_timer_get_time()+50000;
    }
    if(dc_state()!=DC_PARKED)return true;
    if(s_lcd_off_shown && !s_awake_released && nest_on_battery()){
        esp_pm_lock_release(s_pm_awake); s_awake_released=true;
    }
    const uint32_t before=s_nap_ms;
    dc_timed=!press && !__atomic_load_n(&dc_cancel,__ATOMIC_ACQUIRE) &&
             nest_sleep_until(dc_plan.wake_us);
    mix_power_note(dc_timed,s_nap_ms-before);
    dc_wait_until=dc_timed && nest_timer_wake ? dc_plan.target_us+350000 : 0;
    dc_set(DC_RETURN);
    while(dc_state()==DC_RETURN)vTaskDelay(1);
    // A/B are also latched by the worker. C is interpreted by the UI
    // on release. A slow RTC check before DC_RUN must not consume the
    // UI's entire press window. Never re-arm stale input on a failed nap.
    const int64_t resumed=esp_timer_get_time();
    if(press || (dc_timed && (nest_wake_key&4)))nest_key_until=resumed+50000;
    dc_retry_at=resumed+(dc_timed?350000:2000000);
    return true;
}
