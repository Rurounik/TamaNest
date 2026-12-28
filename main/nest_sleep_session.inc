// SPDX-License-Identifier: GPL-3.0-or-later
// Shared by the two direct-display sessions. UI owns panel, LVGL and
// sleep entry. Worker owns time and the ROM. No mutex held during sleep.
#include "nest_minute.h"
static unsigned dc_replay_active;
static bool dc_periodic; // UI publishes before DC_REQUEST, worker reads after acquire
static int64_t dc_retry_at,dc_wait_until;
// The DMC worker publishes its plan before DC_PARKED. Pix keeps the
// fixed relative timer and never sets the plan.
static NestNapPlan dc_plan;
// UI writes the nap numbers before DC_RETURN. Worker publishes the
// recovery numbers before clearing dc_replay_active. No SD log.
typedef struct {
    int64_t report_at;
    uint64_t sleep_ms;
    unsigned count, rejected, last_ms, peak_ms, windows, multi;
    unsigned cost,lead_ms,late;
    bool measuring;
} NestNapStats;
static NestNapStats dc_naps;
static bool dc_replaying(void) {
    return __atomic_load_n(&dc_replay_active,__ATOMIC_ACQUIRE)!=0;
}
static void dc_minute_reset(void) {
    dc_retry_at=dc_wait_until=0;
    dc_plan=(NestNapPlan){0};
    dc_naps=(NestNapStats){.cost=NEST_START_COST};
    __atomic_store_n(&dc_replay_active,0,__ATOMIC_RELEASE);
}
static void dc_minute_credit(NestMinute *m,int64_t start,int64_t end,unsigned scale) {
    nest_minute_begin(m,end-start,end,scale);
    __atomic_store_n(&dc_replay_active,m->left!=0,__ATOMIC_RELEASE);
}
static int64_t dc_minute_park(NestMinute *m,bool safe,unsigned scale) {
    if(!safe || m->left || s_time_warp!=1 || s_btn_mask || dc_radio_busy()){
        dc_set(DC_RUN);
        return 0;
    }
    int64_t start=esp_timer_get_time();
    dc_set(DC_PARKED);
    // Explicit chip sleep suspends both cores, including the tick. This
    // short yield only runs during entry and exit.
    while(dc_state()==DC_PARKED)vTaskDelay(1);
    int64_t end=esp_timer_get_time();
    dc_minute_credit(m,start,end,scale);
    dc_set(DC_RUN);
    return end-start;
}
static int64_t dc_digimon_park(NestMinute *m,int64_t target) {
    dc_plan=nest_plan(esp_timer_get_time(),target,dc_naps.cost);
    return dc_minute_park(m,dc_plan.wake_us!=0,1);
}
// One background save per timed wake. Adding the SD write time to
// the next deadline would miss every other minute. A native call
// can span a second minute. Let it finish before touching the SD.
static bool dc_save_ready(int64_t now,int64_t periodic_at) {
    if(dc_wait_until && (s_keys || s_btn_mask))dc_wait_until=0;
    if(!dc_wait_until)return now>=periodic_at;
    return now>=dc_wait_until && s_lcd_off_shown && now>=periodic_at;   /* (TamaNest: hourly while asleep, not after every nap) */
}
static void dc_minute_paid(NestMinute *m) {
    if(m->left || !dc_replaying())return;
    if(dc_naps.measuring){
        int64_t now=esp_timer_get_time();
        unsigned ms=(unsigned)((now-m->started)/1000);
        if(dc_plan.target_us){
            if(now>dc_plan.target_us)dc_naps.late++;
            if(!m->events)dc_naps.cost=nest_cost(dc_naps.cost,dc_naps.last_ms,ms);
        }
        if(ms>dc_naps.peak_ms)dc_naps.peak_ms=ms;
        dc_naps.windows+=m->events;
        if(m->events>1)dc_naps.multi++;
        dc_naps.measuring=false;
    }
    __atomic_store_n(&dc_replay_active,0,__ATOMIC_RELEASE);
}
static bool dc_minute_sleep(bool pix,bool busy,int64_t now) {
    if((dc_naps.count || dc_naps.rejected) && now>=dc_naps.report_at && !dc_replaying()){
        dc_naps.report_at=now+5000000;
        if(nest_usb_online()){
            ESP_LOGI(TAG,"[NEST] naps=%u rejected=%u last_ms=%u sleep_ms=%llu "
                     "windows=%u multi=%u peak_replay_ms=%u",
                     dc_naps.count,dc_naps.rejected,dc_naps.last_ms,
                     (unsigned long long)dc_naps.sleep_ms,dc_naps.windows,
                     dc_naps.multi,dc_naps.peak_ms);
            if(!pix)ESP_LOGI(TAG,"[NEST] lead_ms=%u late=%u cost_ms_s=%u",
                             dc_naps.lead_ms,dc_naps.late,dc_naps.cost);
        }
    }
    if(busy || !s_lcd_off_shown || s_keys || s_btn_mask || s_time_warp!=1 ||
       dc_replaying() || s_low_exit || s_shot_at || dc_radio_busy()){
        dc_retry_at=0;
        return false;
    }
    // Do not park again during the margin or the first steps of a call.
    if(now<dc_wait_until)return false;
    if(!dc_retry_at)dc_retry_at=now+350000;
    if(now<dc_retry_at)return false;
    dc_retry_at=now+2000000;
    if(!nest_on_battery())return false;
    int old=DC_RUN;
    if(!__atomic_compare_exchange_n(&dc_phase,&old,DC_NAP_REQUEST,false,
                                     __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return false;
    if(s_emu_task_h)xTaskNotifyGive(s_emu_task_h);   /* (TamaNest: the worker may be in its plain 500 ms nap) */
    while(dc_state()==DC_NAP_REQUEST)vTaskDelay(1);
    if(dc_state()!=DC_PARKED)return true;
    /* (TamaNest) USB may have been unplugged since the toy went dark (as mix_sleep_ui does) */
    if(s_lcd_off_shown && !s_awake_released && nest_on_battery()){ esp_pm_lock_release(s_pm_awake); s_awake_released=true; }
    /* (TamaNest 2026-12-23) our Digimon session already put the panel to sleep and called low_power(true) when the
     * toy went dark, so the nap keeps it that way (keep_dark) instead of waking the board's display state after each nap */
    const uint32_t nap0=s_nap_ms;   // (TamaNest: keep_dark does not reset s_nap_ms through low_power - count this nap alone)
    bool slept=pix ? nest_board_sleep(pix,dc_plan.wake_us) : nest_board_sleep_mode(false,dc_plan.wake_us,true);
    const unsigned nap_ms=(unsigned)(s_nap_ms-nap0);
    dc_wait_until=0;
    if(slept){
        if(!pix && nest_timer_wake)
            dc_wait_until=dc_plan.target_us+350000;
        dc_naps.count++;
        dc_naps.lead_ms=(unsigned)((dc_plan.target_us-dc_plan.wake_us)/1000);
        dc_naps.last_ms=nap_ms;
        dc_naps.sleep_ms+=nap_ms;
        dc_naps.measuring=true;
    }else dc_naps.rejected++;
    dc_set(DC_RETURN);
    while(dc_state()==DC_RETURN)vTaskDelay(1);
    dc_retry_at=esp_timer_get_time()+(slept?350000:2000000);
    return true;
}
