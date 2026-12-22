// SPDX-License-Identifier: GPL-3.0-or-later
// Drive the same UI, board and worker helpers with a synchronous clock.
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include "nest_minute.h"
#define LOW_BAT_PCT 5
#define CONFIG_TAMANEST_BOARD_LCD154 0
#define ESP_OK 0
#define BSP_LCD_TOUCH_INT 11
#define GPIO_INTR_LOW_LEVEL 0
#define ESP_LOGI(...) ((void)0)
static bool s_bat_chg,s_power_req,s_awake_released,s_pm_on[]={0,0,1};
static int s_bat_pct=91,s_pm_awake=1,s_pm_ui=2,s_spk_dev=1,s_audio_task_h=1;
static unsigned s_minute_audio,s_nap_n,s_nap_ms,s_keys,s_btn_mask;
static int s_key_gpio[]={0,1,2},s_key_idle[]={1,0,1},level[12]={[0]=1,[2]=1,[11]=1};
static bool blocked,charging,usb,armed,timer,audio_busy,early;
static int64_t now,armed_us,setup_us;
static int panels,sleeps;
static bool usb_serial_jtag_is_connected(void){return usb;}
static bool battery_usb_power(void){return charging;}
static int gpio_get_level(int i){return level[i];}
static int64_t esp_timer_get_time(void){return now;}
static void xTaskNotifyGive(int h){assert(h==1);if(!audio_busy)s_minute_audio=2;}
static void vTaskDelay(int ticks);
static void panel_sleep(void){panels++;now+=setup_us;}
static void low_power(bool on){s_awake_released=on;if(on)s_nap_n=s_nap_ms=0;}
static void pm_hold(int l,bool on){s_pm_on[l]=on;}
static int gpio_wakeup_enable(int n,int l){assert(n==11 && !l);armed=true;return 0;}
static void gpio_wakeup_disable(int n){assert(n==11 && armed);armed=false;}
static int esp_sleep_enable_gpio_wakeup(void){return 0;}
static int esp_sleep_enable_timer_wakeup(int64_t t){assert(t>=NEST_MIN_SLEEP_US && t<=NEST_NAP_US);armed_us=t;timer=true;return 0;}
#define ESP_SLEEP_WAKEUP_TIMER 4
static int esp_sleep_get_wakeup_cause(void){assert(timer);return early?7:ESP_SLEEP_WAKEUP_TIMER;}
static void esp_sleep_disable_wakeup_source(int kind){assert(kind==4 && timer);timer=false;}
static int esp_light_sleep_start(void){
    assert(s_awake_released && !s_pm_on[2] && timer && s_minute_audio==2);
    if(blocked)return -1;
    now+=early?3210123:armed_us;
    if(early)level[1]=1;
    sleeps++;
    return 0;
}
static uint8_t key_orient(uint8_t raw){return raw;}
#include "nest_sleep_board.h"
enum {DC_RUN,DC_NAP_REQUEST,DC_PARKED,DC_RETURN};
static int dc_phase,s_time_warp=1;
static bool s_lcd_off_shown=true,s_low_exit,s_shot_at,radio,simulate_ui;
static bool dc_radio_busy(void){return radio;}
static int dc_state(void){return dc_phase;}
static void dc_set(int v){dc_phase=v;}
#include "nest_sleep_session.inc"

static void vTaskDelay(int ticks){
    now+=1000*ticks;
    if(audio_busy)return;
    if(simulate_ui){
        assert(dc_state()==DC_PARKED);
        assert(nest_board_sleep(!dc_plan.target_us,dc_plan.wake_us));
        dc_set(DC_RETURN);
    }else if(dc_state()==DC_NAP_REQUEST)dc_set(DC_PARKED);
    else {assert(dc_state()==DC_RETURN);dc_set(DC_RUN);}
}
static void restored(void){
    assert(s_pm_on[2] && !s_awake_released && !s_minute_audio && !armed && !timer);
}
static void check_board(void){
    usb=true;assert(!nest_board_sleep(true,0));usb=false;
    charging=true;assert(!nest_board_sleep(false,now+NEST_NAP_US));charging=false;
    s_bat_chg=true;assert(!nest_board_sleep(false,now+NEST_NAP_US));s_bat_chg=false;
    s_bat_pct=5;assert(!nest_board_sleep(false,now+NEST_NAP_US));s_bat_pct=91;
    level[0]=0;assert(!nest_board_sleep(true,0));level[0]=1;
    audio_busy=true;assert(!nest_board_sleep(true,0));audio_busy=false;
    assert(now==300000 && !panels);restored();
    level[11]=0;assert(!nest_board_sleep(true,0));level[11]=1;restored();
    blocked=true;assert(!nest_board_sleep(true,0));blocked=false;restored();
    assert(!sleeps);
    dc_minute_reset();assert(!dc_periodic);
    radio=true;assert(!dc_minute_sleep(false,false,now));radio=false;
    s_time_warp=2;assert(!dc_minute_sleep(false,false,now));s_time_warp=1;
    assert(!dc_minute_sleep(true,true,now));
    assert(!dc_minute_sleep(true,false,now));
    now+=349999;assert(!dc_minute_sleep(true,false,now));
    now++;assert(dc_minute_sleep(true,false,now));restored();
    assert(armed_us==NEST_NAP_US && !nest_timer_wake && !dc_wait_until);
    assert(sleeps==1 && s_nap_ms==60000 && dc_state()==DC_RUN);
    assert(dc_naps.count==1 && dc_naps.last_ms==60000 && dc_naps.sleep_ms==60000);
    simulate_ui=true;early=true;
    NestMinute q={0};
    dc_set(DC_NAP_REQUEST);
    assert(!dc_minute_park(&q,false,75) && dc_state()==DC_RUN);
    dc_set(DC_NAP_REQUEST);
    int64_t t=dc_minute_park(&q,true,75);
    assert(t==3211123 && q.left==t*75 && dc_replaying());
    level[1]=0;
    assert(nest_input(now)==2 && !nest_input(now+50000));
    assert(!dc_minute_sleep(true,false,now+3000000));
    assert(!nest_minute_take(&q,false,1000000) && q.left==t*75);
    int64_t got=0;
    while(q.left)got+=nest_minute_take(&q,true,1000000);
    assert(got==t*75);
    dc_minute_paid(&q);restored();
    assert(!dc_replaying() && sleeps==2 && s_nap_n==1 && s_nap_ms==3210);
}
static void check_boundary(void){
    dc_minute_reset();
    NestMinute q={0};
    // Large absolute clock, 45 seconds until the next guest minute.
    now=INT64_C(86415123456);
    const int64_t start=now,target=start+45000000;
    NestNapPlan p=nest_plan(now,target,dc_naps.cost);
    assert(p.target_us==target && p.wake_us==target-600000);
    assert(nest_plan(now,now+NEST_NAP_US,10).wake_us==now+59250000);
    assert(!nest_plan(now,0,10).wake_us);
    assert(!nest_plan(now,now+60000001,10).wake_us);
    assert(!nest_plan(now,now+350000,10).wake_us);
    assert(nest_cost(10,500,400)==10 && nest_cost(10,50000,1200)==30);
    assert(nest_cost(30,50000,400)==25 && nest_cost(10,50000,20000)==250);
    assert(nest_cost(2,50000,0)==2);

    early=false;simulate_ui=true;setup_us=73000;
    dc_set(DC_NAP_REQUEST);
    assert(!dc_digimon_park(&q,0) && dc_state()==DC_RUN);
    dc_set(DC_NAP_REQUEST);
    int64_t parked=dc_digimon_park(&q,target);
    assert(parked==44400000 && q.left==parked && now==p.wake_us);
    assert(armed_us==parked-setup_us-1000 && dc_state()==DC_RUN);
    dc_naps.measuring=true;dc_naps.last_ms=s_nap_ms;
    while(q.left)nest_minute_take(&q,true,5000);
    now+=490000;dc_minute_paid(&q);
    assert(!dc_naps.late && dc_naps.cost==14);
    restored();
    // A slow panel handoff must not wrap a negative timer into a long nap.
    assert(!nest_board_sleep(false,now+50000));restored();
    assert(!nest_board_sleep(false,now+250000));restored();
    setup_us=0;
    simulate_ui=false;dc_plan=p;now=start;dc_retry_at=start;
    assert(dc_minute_sleep(false,false,now));
    assert(nest_timer_wake && now==p.wake_us+1000 && dc_naps.lead_ms==600);
    assert(!dc_minute_sleep(false,false,target-1) && !dc_save_ready(target,start));
    assert(dc_save_ready(target+350000,target+423337));
    s_lcd_off_shown=false;
    assert(!dc_save_ready(target+500000,start) && !dc_save_ready(target+80000000,start));
    s_lcd_off_shown=true;
    assert(dc_save_ready(target+81000000,start));
    s_keys=1;
    assert(!dc_save_ready(now,now+1) && !dc_wait_until);
    s_keys=0;
    dc_minute_reset();
    assert(!dc_save_ready(now,now+1) && dc_save_ready(now,now));
    // A physical wake only credits the measured time, then re-plans.
    early=true;simulate_ui=true;dc_set(DC_NAP_REQUEST);
    int64_t at=now+45000000;
    parked=dc_digimon_park(&q,at);
    assert(!nest_timer_wake && parked==3211123 && q.left==parked && nest_input(now)==2);
    level[1]=0;
    while(q.left)nest_minute_take(&q,true,5000);
    dc_minute_paid(&q);
    p=nest_plan(now,at,dc_naps.cost);
    assert(p.wake_us==at-150000-((45000000-parked)*10+999)/1000);
    restored();
}
// Two native windows begin within the same 60 seconds. The second lasts
// beyond the original interval. Do not accelerate either visible window.
static void check_sequence(int hz,int scale){
    NestMinute q;
    int64_t dt=1000000LL*scale/hz;
    int wall=60*hz,g=0,first=0,second=0;
    dc_minute_credit(&q,0,NEST_NAP_US,scale);
    while(q.left){
        bool a=g>=3*hz && g<34*hz;
        bool b=g>=56*hz && g<116*hz;
        int64_t borrowed=nest_minute_take(&q,!a && !b,dt);
        assert(g<151*hz);
        if(a || b){
            assert(!borrowed && dc_replaying());
            if(a){assert(!second);first++;}
            if(b){assert(first==31*hz);second++;}
            wall++;
        }else assert(borrowed==dt);
        g++;
        assert(q.left==(wall-g)*dt);
    }
    dc_minute_paid(&q);
    assert(!dc_replaying() && wall==g && wall==151*hz);
    assert(q.events==2 && first==31*hz && second==60*hz);
}
int main(void){
    check_board();
    check_boundary();
    dc_minute_reset();
    dc_naps.measuring=true;
    check_sequence(200,1);
    assert(dc_naps.multi==1 && dc_naps.windows==2);
    check_sequence(75,75);
    return 0;
}
