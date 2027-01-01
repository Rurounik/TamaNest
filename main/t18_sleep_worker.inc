// SPDX-License-Identifier: GPL-3.0-or-later
#include "t18_sleep.h"
enum { T18_RUN, T18_ASK, T18_PARKED, T18_RETURN };
static struct {
    int phase;
    NestNapPlan plan;
    int64_t retry_at; // UI only
} t18_nap;
static inline int t18_phase(void)
{
    return __atomic_load_n(&t18_nap.phase,__ATOMIC_ACQUIRE);
}
static bool t18_change(int from,int to)
{
    return __atomic_compare_exchange_n(&t18_nap.phase,&from,to,false,
                                       __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
}
static bool t18_park(int64_t *last,int64_t *owed,uint64_t *gns,bool busy)
{
    if(busy || s_t18_scr_on || !s_pet_asleep || s_vlcd_direct || !s_emu_running ||
       s_btn_mask || s_kq_over || s_kq_last || s_kq_head!=s_kq_tail ||
       s_time_warp!=1 || s_snap_req || s_emu_job || s_clk_resync ||
       t18link_on() || t18link_peer_active() || s_t18rec ||
       s_tone_last || (s_spk_dev && s_tone_head!=s_tone_tail) ||
       ezgrow_state()!=EG_IDLE){
        t18_change(T18_ASK,T18_RUN);
        return false;
    }
    NestNapPlan plan=t18_plan(esp_timer_get_time(),*last,*owed,t18g_alarm_us(),s_bat_pct);
    if(!plan.wake_us){t18_change(T18_ASK,T18_RUN);return false;}
    t18_nap.plan=plan;
    pm_hold(s_pm_emu,false);
    if(!t18_change(T18_ASK,T18_PARKED))return false;
    while(t18_phase()==T18_PARKED)vTaskDelay(1);
    t18_settle(esp_timer_get_time(),last,owed,gns,plan);
    s_t18rec_gns=*gns;
    publish_cycles(*gns);
    __atomic_store_n(&t18_nap.phase,T18_RUN,__ATOMIC_RELEASE);
    return true;
}
