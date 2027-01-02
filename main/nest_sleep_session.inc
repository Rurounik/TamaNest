// SPDX-License-Identifier: GPL-3.0-or-later
// Digimon Color and Pendulum Color. Only the UI owns the physical panel,
// battery, codec and sleep entry. The worker alone owns the live GPCE4.
#include "nest_minute.h"
#include "dmc_naps.h"
static unsigned dc_replay_active,dc_cancel,dc_save_keys;
static bool dc_save_failed;
static bool dc_periodic,dc_timed;
static int64_t dc_retry_at,dc_wait_until,dc_save_at,dc_probe_until;
static NestNapPlan dc_plan;
static DmcSleepPath dc_path;
static int64_t dc_yield_at;
static const char *dc_nap_name,*dc_nap_file;
static bool dc_pre_save(void);

static bool dc_replaying(void){
    return __atomic_load_n(&dc_replay_active,__ATOMIC_ACQUIRE)!=0;
}
static void dc_minute_reset(void){
    dc_retry_at=dc_wait_until=0;
    dc_plan=(NestNapPlan){0};
    dc_save_failed=false;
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
    if(dc_busy())return true;
    const int64_t now=esp_timer_get_time();
    if(now>=dc_probe_until)return true;
    // The UI keeps sampling keys on the other core during the entire scan.
    if(now>=dc_yield_at){dc_yield_at=now+30000;vTaskDelay(1);}
    return false;
}
static void *dc_probe_alloc(size_t size){
    if(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)<size+65536u)return NULL;
    return heap_caps_malloc(size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
}

// Absolute time of the last executed guest cycle, including any partial
// step still owed. Keep a measured margin for replay and normal SD saves.
static bool dc_park(Dmc *d,NestMinute *m,bool safe,int64_t base){
    if(!safe || m->left || dc_busy() || s_tone_last ||
       (s_spk_dev && s_tone_head!=s_tone_tail))return false;
    const int64_t start=esp_timer_get_time();
    int64_t limit=s_bat_pct<=20 ? 900000000LL :
                        s_bat_pct<40 ? 3600000000LL : 43200000000LL;
    if(dc_save_at<=base)return false;
    // Never loop on a failed pre-save. Stay within the old SD deadline
    // until a normal periodic checkpoint has succeeded.
    if(dc_save_failed && dc_save_at-base<limit)limit=dc_save_at-base;
    if(limit<NEST_MIN_SLEEP_US)return false;
    dc_probe_until=start+20000000;
    dc_yield_at=start+30000;
    DmcNapInfo info;
    const int64_t span=(int64_t)dmc_sleep_predict(d,&dc_path,(uint64_t)limit,dc_probe_alloc,dc_stop,&info);
    const int64_t now=esp_timer_get_time();
    // Only the last half hour needs replay. Reserve time for its measured
    // cost, restoring RAM and the board hand-off. All times include scanning.
    const int64_t margin=250000+2*(now-start)/(dc_path.count+1);
    const int64_t wake=base+span-margin;
    if(!span || wake-now<NEST_MIN_SLEEP_US || dc_busy()){
        dmc_sleep_discard(d,&dc_path);
        return false;
    }
    dc_log_prepare(start,limit,span,now-start,dmc_clock_seconds(d),&info,dc_path.count,margin);
    if(dc_save_failed && info.end==DMC_NAP_LIMIT && base+span==dc_save_at)dc_entry.reason=10;
    dc_plan=(NestNapPlan){base+span,wake};
    pm_hold(s_pm_emu,false);
    __atomic_store_n(&dc_save_keys,dc_plan.target_us>dc_save_at?8u:0u,__ATOMIC_RELEASE);
    dc_set(DC_PARKED);
    // The UI can block on a card write. Capture short taps on this core
    // until ownership of key sampling returns to the UI, before sleep.
    while(dc_state()==DC_PARKED){
        if((__atomic_load_n(&dc_save_keys,__ATOMIC_ACQUIRE)&8u) && nest_key_down()){
            unsigned raw=0;
            for(int i=0;i<3;i++)
                if(gpio_get_level(s_key_gpio[i])!=s_key_idle[i])raw|=1u<<i;
            __atomic_fetch_or(&dc_save_keys,raw,__ATOMIC_RELEASE);
        }
        vTaskDelay(1);
    }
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
    // Parked is an exclusive transfer of the real cartridge to the UI.
    // Keep the old deadline on SD failure: no unprotected long sleep.
    const bool saved=press || dc_plan.target_us<=autosave || dc_pre_save();
    press|=key_orient(__atomic_exchange_n(&dc_save_keys,0,__ATOMIC_ACQ_REL)&7u);
    if(press)nest_wake_key=press;
    if(s_lcd_off_shown && !s_awake_released && nest_on_battery()){
        esp_pm_lock_release(s_pm_awake); s_awake_released=true;
    }
    const uint32_t before=s_nap_ms;
    dc_timed=saved && !press && !__atomic_load_n(&dc_cancel,__ATOMIC_ACQUIRE) &&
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
