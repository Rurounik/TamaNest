// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "nest_minute.h"
// UI task only, after the active emulator worker has parked.
// Nothing is saved or written to the SD card by this routine.
static bool nest_usb_online(void){return usb_serial_jtag_is_connected();}
static bool nest_on_battery(void)
{
#if TL_AUTOTEST == 5 || TL_AUTOTEST == 7
    return s_pm_awake;   /* (test build only: nap on USB power and while charging) */
#endif
    return s_pm_awake && !s_bat_chg && s_bat_pct>LOW_BAT_PCT &&
           !nest_usb_online() && !battery_usb_power();
}
static bool nest_timer_wake;
static uint8_t nest_wake_key;
static int64_t nest_key_until;
static uint8_t nest_input(int64_t now) {
    return s_keys ? s_keys&7 : now<nest_key_until ? nest_wake_key : 0;
}
static bool nest_key_down(void)
{
    for(int i=0;i<3;i++)
        if(gpio_get_level(s_key_gpio[i])!=s_key_idle[i])return true;
    return false;
}

static bool nest_sleep_until(int64_t wake_us)
{
    if(!nest_on_battery() || nest_key_down() || s_power_req)return false;
    if(s_spk_dev && !s_audio_task_h)return false;
    // Only the codec task closes I2S. Bound the wait if the driver is busy.
    if(s_audio_task_h){
        __atomic_store_n(&s_minute_audio,1,__ATOMIC_RELEASE);
        xTaskNotifyGive(s_audio_task_h);
        int64_t limit=esp_timer_get_time()+300000;
        while(__atomic_load_n(&s_minute_audio,__ATOMIC_ACQUIRE)!=2){
            if(esp_timer_get_time()>=limit || nest_key_down()){
                __atomic_store_n(&s_minute_audio,0,__ATOMIC_RELEASE);
                return false;
            }
            vTaskDelay(1);
        }
    }
    bool ok=false;
    const bool held=s_pm_on[2];
    // The caller already turned off its display and owns the wake sequence.
    pm_hold(s_pm_ui,false);
    // keys_init configured A/B/C as level wake sources.
    int64_t remaining;
    if(s_awake_released && nest_on_battery() && !s_power_req &&
       !nest_key_down() && esp_sleep_enable_gpio_wakeup()==ESP_OK &&
       (remaining=wake_us-esp_timer_get_time())>=NEST_MIN_SLEEP_US &&
       esp_sleep_enable_timer_wakeup((uint64_t)remaining)==ESP_OK){
        int64_t start=esp_timer_get_time();
        ok=esp_light_sleep_start()==ESP_OK;
        int64_t woke=esp_timer_get_time();
        if(ok){
            // A physical key close to the alarm is still a user wake.
            nest_timer_wake=esp_sleep_get_wakeup_cause()==ESP_SLEEP_WAKEUP_TIMER;
            s_nap_n++;s_nap_ms+=(uint32_t)((woke-start)/1000);
            uint8_t raw=0;
            for(int i=0;i<3;i++)
                if(gpio_get_level(s_key_gpio[i])!=s_key_idle[i])raw|=1u<<i;
            nest_wake_key=key_orient(raw);
            nest_key_until=woke+50000;
        }
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
    }
    if(held)pm_hold(s_pm_ui,true);
    __atomic_store_n(&s_minute_audio,0,__ATOMIC_RELEASE);
    return ok;
}
