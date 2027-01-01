// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise both sides of the production rendezvous. No game files required.
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
#include <pthread.h>
#include <sched.h>
#include <string.h>

static int64_t wall,alarm,paid,last,owed,early;
static uint64_t guest,s_t18rec_gns;
static bool s_pet_asleep=true,s_lcd_off_shown=true,s_emu_running=true;
static bool s_emu_task_alive=true,s_present_on=true,s_awake_released;
static int s_emu_task_h=1,s_pm_emu,s_pm_awake=1,s_time_warp=1,s_bat_pct;
static bool s_t18_scr_on,s_t18_wake_primed,s_vlcd_direct,s_snap_req,s_emu_job;
static bool s_clk_resync,s_power_req,s_low_exit,s_shot_at,s_game_broken;
static bool s_presenting,s_t18rec,s_spk_dev=true,s_bat_chg,radio,no_save,fail;
static int s_keys,s_btn_mask,s_kq_over,s_kq_last,s_kq_head,s_kq_tail;
static int s_tone_last,s_tone_head,s_tone_tail,s_game_file;
static unsigned s_nap_ms,nest_wake_key,key,attempts,nap,writes;
static struct { bool usb; } mix_power;
enum { EG_IDLE, SAVE_ASLEEP_S=3600 };
static int ezgrow_state(void){return EG_IDLE;}
static int64_t esp_timer_get_time(void){return __atomic_load_n(&wall,__ATOMIC_ACQUIRE);}
static void tick(int64_t dt){__atomic_add_fetch(&wall,dt,__ATOMIC_RELEASE);}
static void vTaskDelay(int n){(void)n;sched_yield();}
static void pm_hold(int h,bool on){assert(!h&&!on);}
static void esp_pm_lock_release(int h){assert(h==1);}
static bool nest_on_battery(void){return !s_bat_chg&&s_bat_pct>5;}
static bool nest_key_down(void){return false;}
static bool nest_usb_online(void){return false;}
static bool battery_usb_power(void){return false;}
static bool t18link_on(void){return radio;}
static bool t18link_peer_active(void){return false;}
static int64_t t18g_alarm_us(void){return alarm;}
static void t18g_run_us(uint32_t n,int mask){assert(n<=3600000000u&&!mask);paid+=n;}
static void publish_cycles(uint64_t t){assert(t==guest);}
#include "t18_sleep_worker.inc"
static void *worker(void *arg){
    (void)arg;
    t18_park(&last,&owed,&guest,false);
    return NULL;
}
static pthread_t th;
static void xTaskNotifyGive(int t){assert(t==1&&!pthread_create(&th,NULL,worker,NULL));}
static void kq_push(int m){assert(m&&m==(int)key);++s_kq_head;}
static bool t18g_snapshot(void){assert(t18_phase()==T18_PARKED);return true;}
static bool save_write_snap(int file){(void)file;tick(150000);writes++;return !no_save;}
static bool nest_sleep_until(int64_t edge){
    assert(t18_phase()==T18_PARKED&&s_awake_released);
    int64_t us=edge-esp_timer_get_time();
    if(fail||us<200000)return false;
    if(key && early<us)us=early;
    tick(us);s_nap_ms+=us/1000;nest_wake_key=key;
    return true;
}
static void mix_power_note(bool ok,unsigned ms){attempts++;if(ok){assert(ms);nap++;}}
#include "t18_sleep_ui.inc"
int main(void){
    int64_t start=100000000000LL,save=0;
    assert(!t18_plan(start,start,0,0,80).wake_us);
    assert(!t18_plan(start,start,0,200000,80).wake_us);
    assert(!t18_plan(start,start,2000000,5000000,80).wake_us);
    s_bat_pct=80;t18_nap.retry_at=start;s_bat_chg=true;
    assert(!t18_sleep_ui(start,&save)&&mix_power.usb);
    s_bat_chg=false;
    for(unsigned i=0;i<2048;i++){
        alarm=i%2?47511124218LL:59251271;
        wall=start;last=start-123;owed=543000;paid=guest=attempts=nap=writes=0;
        t18_nap.retry_at=start;s_awake_released=false;
        s_btn_mask=s_kq_head=0;
        radio=i%17==0;fail=i%13==0;no_save=i%11==0;
        key=(1u<<(i%3))*(i%4!=0);early=(int64_t)(i+1)*1111;
        s_bat_pct=(i&2)?20:80;save=start-600000000LL;
        bool ok=t18_sleep_ui(start,&save);
        assert(!pthread_join(th,NULL));
        assert(t18_phase()==T18_RUN&&ok==!radio&&attempts==ok);
        if(!ok){assert(!paid&&!nap&&!writes);continue;}
        int64_t limit=i&2?900000000LL:43200000000LL;
        assert(t18_nap.plan.target_us==start-123-543+(alarm>limit?limit:alarm));
        assert(writes==((i&3)==1));
        assert(nap==(!fail&&!(writes&&no_save)));
        assert(s_kq_head==(int)(nap&&key));
        assert(guest==(uint64_t)paid*1000 && paid+owed/1000==last-start+123+543);
        assert(paid<alarm&&last==wall);
    }
    guest=0;paid=0;last=start;owed=0;
    t18_settle(start+66000000,&last,&owed,&guest,t18_plan(start,start,0,60000000,100));
    assert(paid==59998000&&owed==6002000000LL);
    puts("T18 RTC: 2048 rendezvous and delayed wake passed");
}
