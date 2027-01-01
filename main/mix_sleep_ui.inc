// SPDX-License-Identifier: GPL-3.0-or-later
// Called only from game_loop_run. Do not hold a display, audio or SD lock
// while requesting a worker stop. Only RUN allows another request.
static bool mix_sleep_ui(int64_t now,int64_t *last_save)
{
    if(mix_sleep_phase()!=MIX_RUN)return false;
    if((mix_nap.naps || mix_nap.rejected) && now>=mix_nap.report_at){
        mix_nap.report_at=now+5000000;
        if(nest_usb_online())
            ESP_LOGI(TAG,"[NEST] MIX naps=%u rejected=%u last_ms=%u sleep_ms=%llu "
                     "windows=%u peak_replay_ms=%u lead_ms=%u late=%u cost_ms_s=%u rtc_s=%u redraws=%u",
                     mix_nap.naps,mix_nap.rejected,mix_nap.last_ms,(unsigned long long)mix_nap.total_ms,
                     mix_nap.windows,mix_nap.peak_ms,mix_nap.lead_ms,mix_nap.late,mix_nap.cost,
                     mix_nap.verified,mix_nap.folded);
    }
    if(!s_pet_asleep || !s_lcd_off_shown || s_keys || s_btn_mask ||
       !s_emu_running || !s_emu_task_alive || !s_emu_task_h || !s_present_on ||
       s_vlcd_direct || s_time_warp!=1 || s_snap_req || s_emu_job ||
       s_low_exit || s_power_req || s_shot_at || ezgrow_state()!=EG_IDLE){
        mix_nap.retry_at=0;
        return false;
    }
    if(now<mix_nap.wait_until)return false;
    if(!mix_nap.retry_at)mix_nap.retry_at=now+350000;
    if(now<mix_nap.retry_at)return false;
    mix_nap.retry_at=now+1000000;
    if(!nest_on_battery()){
        if (nest_usb_online() || s_bat_chg || battery_usb_power()) mix_power.usb=true;
        return false;
    }
    if(s_presenting || nest_key_down())return false;
    if(!mix_sleep_transition(MIX_RUN,MIX_REQUEST))return false;
    xTaskNotifyGive(s_emu_task_h);
    int64_t limit=esp_timer_get_time()+1100000;
    while(mix_sleep_phase()==MIX_REQUEST){
        if(!s_emu_task_alive || s_power_req || esp_timer_get_time()>=limit || nest_key_down()){
            if(mix_sleep_transition(MIX_REQUEST,MIX_RUN))return false;
            break;
        }
        vTaskDelay(1);
    }
    if(mix_sleep_phase()!=MIX_PARKED)return false;
    // USB may have been unplugged since the panel first went dark.
    if(s_pet_asleep && !s_awake_released && nest_on_battery()){
        esp_pm_lock_release(s_pm_awake);
        s_awake_released=true;
    }
    // Save the live state before crossing an hourly checkpoint. The
    // worker is parked and the preview has no access to this snapshot.
    bool saved=true;
    if(mix_nap.plan.wake_us-*last_save>=SAVE_ASLEEP_S*1000000LL &&
       now-*last_save>5000000 && !nest_key_down()){
        snap_capture();
        saved=save_write_snap(s_game_file);
        if(saved)*last_save=esp_timer_get_time();
    }
    uint32_t before=s_nap_ms;
    bool slept=saved && s_pet_asleep && s_lcd_off_shown && !s_presenting &&
               nest_sleep_until(mix_nap.plan.wake_us);
    mix_power_note(slept,s_nap_ms-before);
    mix_nap.wait_until=0;
    mix_nap.wake=0;
    if(slept){
        if(nest_timer_wake)mix_nap.wait_until=mix_nap.plan.target_us+350000;
        mix_nap.wake=nest_wake_key;
        s_btn_mask|=nest_wake_key; // keep the edge through the first debounce poll
        mix_nap.naps++;
        mix_nap.last_ms=s_nap_ms-before;
        mix_nap.lead_ms=(unsigned)((mix_nap.plan.target_us-mix_nap.plan.wake_us)/1000);
        mix_nap.total_ms+=mix_nap.last_ms;
        mix_nap.measuring=true;
    }else mix_nap.rejected++;
    mix_nap.retry_at=esp_timer_get_time()+(slept?350000:2000000);
    mix_sleep_set(MIX_REPLAY);
    return true;
}
