#ifndef TN_CLASSIC_POWER_H
#define TN_CLASSIC_POWER_H
#include "classic_power_policy.h"
#include "esp_pm.h"
/* Included in main.c, after official low_power(), audio and PM helpers. UI task
 * owns transitions; idle callback does not log, allocate, touch SD or block. */
static uint32_t cl_pm_sleep_us,cl_pm_sleep_count,cl_pm_reject_count;
static bool cl_pm_registered;
#if CONFIG_PM_LIGHT_SLEEP_CALLBACKS
static esp_err_t cl_pm_after_sleep(int64_t us,void *arg){
    (void)arg;
    /* IDF 5.5.1 calls this even when the sleep request is rejected.
     * Count only attempts with a reported wake cause; zero means no attempt.
     * Duration includes entry/exit overhead, not pure silicon residency. */
    if(us>0){
        if(esp_sleep_get_wakeup_cause()!=ESP_SLEEP_WAKEUP_UNDEFINED){__atomic_fetch_add(&cl_pm_sleep_us,(uint32_t)us,__ATOMIC_RELAXED);__atomic_fetch_add(&cl_pm_sleep_count,1u,__ATOMIC_RELAXED);}
        else __atomic_fetch_add(&cl_pm_reject_count,1u,__ATOMIC_RELAXED);
    }
    return ESP_OK;
}
#endif
static struct {
    const char *slug;int64_t start,report,off_at;uint64_t off_us,prev_off;
    uint32_t sleep_us,count,reject;bool off,configured,logged_locks;
} cl_pm_trace;
static TickType_t cl_pm_ticks(unsigned ms){TickType_t t=pdMS_TO_TICKS(ms);return t?t:1;}
static void cl_pm_begin(const char *slug){
#if CONFIG_PM_LIGHT_SLEEP_CALLBACKS
    if(!cl_pm_registered){
        esp_pm_sleep_cbs_register_config_t cfg={.exit_cb=cl_pm_after_sleep};
        esp_err_t e=esp_pm_light_sleep_register_cbs(&cfg);
        cl_pm_registered=e==ESP_OK;
        if(e!=ESP_OK)ESP_LOGW(TAG,"[CLASSIC_PM_R3k] callback registration failed: %d",(int)e);
    }
#endif
    memset(&cl_pm_trace,0,sizeof cl_pm_trace);cl_pm_trace.slug=slug;
    esp_pm_config_t cfg={0};cl_pm_trace.configured=esp_pm_get_configuration(&cfg)==ESP_OK&&cfg.light_sleep_enable;
    cl_pm_trace.start=cl_pm_trace.report=esp_timer_get_time();
    cl_pm_trace.sleep_us=__atomic_load_n(&cl_pm_sleep_us,__ATOMIC_RELAXED);
    cl_pm_trace.count=__atomic_load_n(&cl_pm_sleep_count,__ATOMIC_RELAXED);
    cl_pm_trace.reject=__atomic_load_n(&cl_pm_reject_count,__ATOMIC_RELAXED);
    ESP_LOGI(TAG,"[CLASSIC_PM_R3k] %s begin autoLS=%d callback=%d cpu=%d..%d MHz USB=%d",slug,cl_pm_trace.configured,cl_pm_registered,cfg.min_freq_mhz,cfg.max_freq_mhz,battery_usb_power());
}
static void cl_pm_panel(bool off){
    if(off==s_pet_asleep)return;
    int64_t now=esp_timer_get_time();
    if(off){cl_pm_trace.off=true;cl_pm_trace.off_at=now;}
    else if(cl_pm_trace.off){cl_pm_trace.off_us+=(uint64_t)(now-cl_pm_trace.off_at);cl_pm_trace.off=false;}
    /* Official routine pauses LVGL, releases/reacquires the NO_LIGHT_SLEEP
     * lock on battery and retains the USB-debug safeguard. */
    low_power(off);
    if(!off&&s_audio_task_h)xTaskNotifyGive(s_audio_task_h);
}
static void cl_pm_report(bool final){
    if(!cl_pm_trace.slug)return;
    int64_t now=esp_timer_get_time();
    if(!final&&now-cl_pm_trace.report<60000000LL)return;
    uint32_t total=__atomic_load_n(&cl_pm_sleep_us,__ATOMIC_RELAXED),count=__atomic_load_n(&cl_pm_sleep_count,__ATOMIC_RELAXED);
    uint64_t wall=(uint64_t)(now-cl_pm_trace.report),off_total=cl_pm_trace.off_us+(cl_pm_trace.off?(uint64_t)(now-cl_pm_trace.off_at):0u);
    uint64_t off=off_total-cl_pm_trace.prev_off;uint32_t sleep=cl_pm_delta(total,cl_pm_trace.sleep_us),n=cl_pm_delta(count,cl_pm_trace.count);
    uint32_t reject=__atomic_load_n(&cl_pm_reject_count,__ATOMIC_RELAXED),rejected=cl_pm_delta(reject,cl_pm_trace.reject);
    bool usb=battery_usb_power();
    /* -1 means not measurable. Never equate display-off or vTaskDelay with LS. */
    int64_t measured=cl_pm_registered?(int64_t)sleep:-1;
    int64_t awake=cl_pm_registered&&sleep<=wall?(int64_t)(wall-sleep):-1;
    ESP_LOGI(TAG,"[CLASSIC_PM_R3k] %s wall_us=%llu lcd_off_us=%llu light_sleep_window_us=%lld outside_window_us=%lld entries=%lu rejected=%lu autoLS=%d usb=%d",cl_pm_trace.slug,(unsigned long long)wall,(unsigned long long)off,(long long)measured,(long long)awake,(unsigned long)n,(unsigned long)rejected,cl_pm_trace.configured,usb);
    /* One small append per minute and at exit: evidence survives USB disconnect. */
    FILE *f=fopen(CL_BASE "power_R3k.csv","a");
    if(f){
        if(fseek(f,0,SEEK_END)==0&&ftell(f)==0)fprintf(f,"game,uptime_us,interval_us,lcd_off_us,light_sleep_window_us,outside_window_us,sleep_entries,rejected,auto_ls,usb,callback,final\n");
        fprintf(f,"%s,%lld,%llu,%llu,%lld,%lld,%lu,%lu,%d,%d,%d,%d\n",cl_pm_trace.slug,(long long)now,(unsigned long long)wall,(unsigned long long)off,(long long)measured,(long long)awake,(unsigned long)n,(unsigned long)rejected,cl_pm_trace.configured,usb,cl_pm_registered,final);
        if(cl_pm_registered&&!sleep&&off>=30000000u&&!usb&&!cl_pm_trace.logged_locks){
            cl_pm_trace.logged_locks=true;
            FILE *locks=fopen(CL_BASE "power_R3k_locks.txt","a");
            if(locks){fprintf(locks,"\n%s at %lld us\n",cl_pm_trace.slug,(long long)now);esp_pm_dump_locks(locks);fclose(locks);}
        }
        fclose(f);
    }else ESP_LOGW(TAG,"[CLASSIC_PM_R3k] cannot append SD power log");
    cl_pm_trace.report=now;cl_pm_trace.prev_off=off_total;cl_pm_trace.sleep_us=total;cl_pm_trace.count=count;cl_pm_trace.reject=reject;
}
static void cl_pm_end(void){cl_pm_report(true);cl_pm_panel(false);cl_pm_trace.slug=NULL;}
#endif
