// SPDX-License-Identifier: GPL-3.0-or-later
// The game loop owns the display, the key queue producer and power
// transitions. The worker owns the clock and checks the exact ROM alarm.
static bool t18_sleep_ui(int64_t now,int64_t *last_save)
{
    if(t18_phase()!=T18_RUN)return false;
    if(!s_pet_asleep || s_t18_scr_on || !s_lcd_off_shown || s_t18_wake_primed ||
       s_keys || s_btn_mask || !s_emu_running || !s_emu_task_alive || !s_emu_task_h ||
       !s_present_on || s_vlcd_direct || s_time_warp!=1 || s_snap_req || s_emu_job ||
       s_power_req || s_low_exit || s_shot_at || s_game_broken){
        t18_nap.retry_at=0;
        return false;
    }
    if(!t18_nap.retry_at)t18_nap.retry_at=now+150000;
    if(now<t18_nap.retry_at)return false;
    t18_nap.retry_at=now+500000;
    if(!nest_on_battery()){
        if(nest_usb_online() || s_bat_chg || battery_usb_power())mix_power.usb=true;
        return false;
    }
    if(s_presenting || nest_key_down() || !t18_change(T18_RUN,T18_ASK))return false;
    xTaskNotifyGive(s_emu_task_h);
    int64_t stop=esp_timer_get_time()+300000;
    while(t18_phase()==T18_ASK){
        if(!s_emu_task_alive || s_power_req || nest_key_down() || esp_timer_get_time()>=stop){
            if(t18_change(T18_ASK,T18_RUN))return false;
            break;
        }
        vTaskDelay(1);
    }
    if(t18_phase()!=T18_PARKED)return false;
    if(s_pet_asleep && !s_awake_released && nest_on_battery()){
        esp_pm_lock_release(s_pm_awake);
        s_awake_released=true;
    }
    bool ok=true;
    if(t18_nap.plan.wake_us-*last_save>=SAVE_ASLEEP_S*1000000LL &&
       now-*last_save>5000000 && !nest_key_down()){
        ok=t18g_snapshot() && save_write_snap(s_game_file);
        if(ok)*last_save=esp_timer_get_time();
    }
    uint32_t before=s_nap_ms;
    bool slept=ok && s_pet_asleep && s_lcd_off_shown && !s_presenting &&
               !s_t18_scr_on && !s_t18_wake_primed && nest_sleep_until(t18_nap.plan.wake_us);
    mix_power_note(slept,s_nap_ms-before);
    if(slept && nest_wake_key){
        // Publish the edge now even when the user releases it before the
        // first debounce poll. kq_push de-duplicates a continued press.
        s_btn_mask=nest_wake_key;
        kq_push(nest_wake_key);
    }
    int64_t t=esp_timer_get_time();
    t18_nap.retry_at=t+(slept?350000:2000000);
    __atomic_store_n(&t18_nap.phase,T18_RETURN,__ATOMIC_RELEASE);
    // Return ownership before a save, quick menu, key, reset or exit.
    while(t18_phase()==T18_RETURN)vTaskDelay(1);
    return true;
}
