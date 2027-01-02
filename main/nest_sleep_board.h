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
static uint32_t nest_alarm_ms,nest_slept_ms;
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

#if !CONFIG_TAMANEST_BOARD_LCD154
// UI only. Keep the last 128 successful long plans in PSRAM until the
// normal game save. An early key is a useful data point even for a short nap.
typedef struct {
    unsigned plan_ms, slept_ms, wake;
    int pct0, pct1, mv0, mv1;
} MixInterval;
enum { MIX_TRACE_LEN = 128 };
static EXT_RAM_BSS_ATTR MixInterval mix_trace[MIX_TRACE_LEN];
static unsigned mix_trace_n;
#endif

static bool nest_sleep_until(int64_t wake_us)
{
    if(!nest_on_battery() || nest_key_down() || s_power_req || s_low_exit ||
       !s_pet_asleep || !s_awake_released || !s_panel_asleep ||
       s_panel_waking || !s_panel_sleep_ok)return false;
    if(s_spk_dev && !s_audio_task_h)return false;
    // Only the codec task closes I2S. Bound the wait if the driver is busy.
    if(s_audio_task_h){
        __atomic_store_n(&s_minute_audio,1,__ATOMIC_RELEASE);
        xTaskNotifyGive(s_audio_task_h);
        int64_t limit=esp_timer_get_time()+300000;
        while(__atomic_load_n(&s_minute_audio,__ATOMIC_ACQUIRE)!=2){
            if(__atomic_load_n(&s_minute_audio,__ATOMIC_ACQUIRE)==3 ||
               esp_timer_get_time()>=limit || nest_key_down() || s_power_req){
                __atomic_store_n(&s_minute_audio,0,__ATOMIC_RELEASE);
                return false;
            }
            vTaskDelay(1);
        }
    }
    bool ok=false;
    const bool held=s_pm_on[2];
    bool ready=true;
#if !CONFIG_TAMANEST_BOARD_LCD154 && TL_AUTOTEST != 5 && TL_AUTOTEST != 7
    ready=battery_nap_begin();
#endif
    NestDacNap dac={0};
    if (ready && (s_mix_audio || s_t18 || s_color_rtc || s_dmc_active) && s_spk_dev && s_audio_task_h &&
        !nest_key_down() && !s_power_req && wake_us-esp_timer_get_time()>=1000000)
        nest_dac_begin(&dac);
#if !CONFIG_TAMANEST_BOARD_LCD154
    // Sample with the screen and audio parked. Arm the timer *after*
    // sampling so this transaction cannot push the deadline out.
    MixInterval point;
    bool measure = ready && s_mix_audio && !s_power_req && !nest_key_down() &&
                   wake_us - esp_timer_get_time() >= NEST_NAP_US;
    if (measure) point.mv0 = battery_nap_sample(&point.pct0);
#endif
    // The caller already turned off its display and owns the wake sequence.
    pm_hold(s_pm_ui,false);
    // keys_init configured A/B/C as level wake sources.
    int64_t remaining;
    if(ready && s_awake_released && s_pet_asleep && !s_panel_waking &&
       nest_on_battery() && !s_power_req && !s_low_exit &&
       !nest_key_down() && esp_sleep_enable_gpio_wakeup()==ESP_OK &&
       (remaining=wake_us-esp_timer_get_time())>=NEST_MIN_SLEEP_US &&
       esp_sleep_enable_timer_wakeup((uint64_t)remaining)==ESP_OK){
        int64_t start=esp_timer_get_time();
        // Final interlock after I2C and timer setup. Never wait for the
        // full deadline if a key or a power-off request just arrived.
        if(!nest_key_down() && !s_power_req && (TL_AUTOTEST==5 || TL_AUTOTEST==7 || !nest_usb_online()))
            ok=esp_light_sleep_start()==ESP_OK;
        int64_t woke=esp_timer_get_time();
        if(ok){
            // A physical key close to the alarm is still a user wake.
            nest_timer_wake=esp_sleep_get_wakeup_cause()==ESP_SLEEP_WAKEUP_TIMER;
            nest_alarm_ms=(uint32_t)(remaining/1000);
            nest_slept_ms=(uint32_t)((woke-start)/1000);
            s_nap_n++;s_nap_ms+=nest_slept_ms;
            uint8_t raw=0;
            for(int i=0;i<3;i++)
                if(gpio_get_level(s_key_gpio[i])!=s_key_idle[i])raw|=1u<<i;
            nest_wake_key=key_orient(raw);
            nest_timer_wake=nest_timer_wake && !raw;
#if !CONFIG_TAMANEST_BOARD_LCD154
            // Latch the physical key first. Do not count I2C time as sleep.
            if (measure) {
                point.plan_ms = (unsigned)(remaining/1000);
                point.slept_ms = (unsigned)((woke-start)/1000);
                point.wake = nest_timer_wake ? 0 : nest_wake_key ? nest_wake_key : 8;
                point.mv1 = battery_nap_sample(&point.pct1);
                mix_trace[mix_trace_n++ % MIX_TRACE_LEN] = point;
            }
#endif
        }
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
    }
#if !CONFIG_TAMANEST_BOARD_LCD154 && TL_AUTOTEST != 5 && TL_AUTOTEST != 7
    battery_nap_end();
#endif
    // Restore before handing the codec back, including rejected sleeps.
    nest_dac_end(&dac);
    if(ok)nest_key_until=esp_timer_get_time()+50000;
    if(held)pm_hold(s_pm_ui,true);
    __atomic_store_n(&s_minute_audio,0,__ATOMIC_RELEASE);
    return ok;
}
