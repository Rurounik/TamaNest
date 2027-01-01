// SPDX-License-Identifier: GPL-3.0-or-later
// This session is separate from the direct-display games. game_present
// owns the dark panel. The UI owns the board and the worker owns the CPU.
#include "ps_sleep.h"
enum { MIX_RUN, MIX_REQUEST, MIX_PARKED, MIX_REPLAY };
static struct {
    int phase;
    NestNapPlan plan;
    NestMinute minute;
    int64_t retry_at, wait_until, report_at;
    unsigned cost, naps, rejected, late, peak_ms, windows, last_ms, lead_ms;
    unsigned verified, folded;
    uint64_t total_ms;
    uint8_t wake;
    bool measuring;
} mix_nap;

static int mix_sleep_phase(void)
{
    return __atomic_load_n(&mix_nap.phase,__ATOMIC_ACQUIRE);
}
static void mix_sleep_set(int phase)
{
    __atomic_store_n(&mix_nap.phase,phase,__ATOMIC_RELEASE);
}
static bool mix_sleep_transition(int from,int to)
{
    return __atomic_compare_exchange_n(&mix_nap.phase,&from,to,false,
                                       __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
}
static void mix_sleep_reset(void)
{
    memset(&mix_nap,0,sizeof mix_nap);
    mix_nap.cost=NEST_START_COST;
}

// The waking edge belongs after the deferred time. Preserve a tap
// through release, and consume it if an alert already lit the display.
static inline uint8_t mix_sleep_keys(uint8_t want,bool replay,bool dark)
{
    if(replay && dark){
        mix_nap.wake|=want;
        return 0;
    }
    if(mix_nap.wake){
        if(dark)want|=mix_nap.wake;
        else{
            s_btn_hide|=mix_nap.wake;
            want&=(uint8_t)~mix_nap.wake;
            mix_nap.wake=0;
        }
    }
    return want|s_pulse_keys;
}

// Return a verified quiet prefix if planning takes too long. The UI can
// cancel it at any tick. The clock keeps running throughout the request.
static int64_t mix_probe_until;
static bool mix_event_cancel(void)
{
    return mix_sleep_phase()!=MIX_REQUEST || s_btn_mask || s_power_req ||
           !s_emu_running || esp_timer_get_time()>=mix_probe_until;
}

// Only the guest task reads the native NFC chip and its transaction state.
static inline bool color_link_quiet(void)
{
    if(s_color_rtc==COLOR_RTC_4U || s_color_rtc==COLOR_RTC_4UP)return tn4u_ble_sleep_ready();
    if(s_color_rtc>=COLOR_RTC_PLUS)return irl_plus_sleep_ready() && tc_ir_gpio_idle(s_emu);
    return irl_ps_sleep_ready() && (s_color_rtc==COLOR_RTC_PS || tc_ir_uart_idle(s_emu));
}

// Worker. Reference the last wall sample, even if the UI woke us in the
// middle of the old one-second wait. Never charge the parked time twice.
static void mix_sleep_park(int64_t *last,int64_t owed,uint64_t *guest,
                           uint64_t *next_ms,uint64_t *audio_ns,bool busy)
{
    int64_t start=esp_timer_get_time();
    if(busy || mix_nap.minute.left || !s_emu_running || !s_pet_asleep ||
       s_time_warp!=1 || s_vlcd_direct || s_btn_mask || s_pulse_keys ||
       s_btn_hide || s_snap_req || s_emu_job || s_clk_resync ||
       s_rtc_wr_seen!=g_tc_rtc_wr || s_tone_last ||
       (s_color_rtc ? (color_grow_state()!=CG_IDLE || s_game_broken || !color_link_quiet())
                   : mix_now_busy()) ||
       (s_spk_dev && s_tone_head!=s_tone_tail)){
        mix_sleep_transition(MIX_REQUEST,MIX_RUN);
        return;
    }
    uint64_t gns=*guest;
    MixPreview *buf=NULL;
    unsigned verified=0;
    int64_t phase=s_emu->rtc_cyc*1000000LL+(int64_t)(gns%1000000);
    NestNapPlan plan=s_color_rtc ? (NestNapPlan){0} : mix_sleep_plan(s_emu,mix_pet,start,*last,owed,gns,mix_nap.cost);
    if(owed<2000000 && owed>=-1000000 &&
       (s_color_rtc ? ps_event_ready(s_emu) : mix_event_ready(s_emu,mix_pet))){
        pm_hold(s_pm_emu,true);
        buf=heap_caps_malloc(sizeof *buf,MALLOC_CAP_SPIRAM);
    }
    if(buf){
        // Shorten the battery check interval near the low power warning.
        unsigned limit=s_bat_pct<=20 ? 900u : MIX_EVENT_LIMIT;
        mix_probe_until=start+(s_color_rtc?150000:850000);
        verified=s_color_rtc ? ps_event_run(buf,s_emu,gns,limit,mix_event_cancel)
                             : mix_event_run(buf,s_emu,mix_pet,gns,limit,mix_event_cancel);
        int64_t now=esp_timer_get_time();
        if(verified || buf->ticks){
            // The next interrupt is the first unverified one. Allow for
            // the measured cost of recomputing the elapsed prefix.
            unsigned edge=verified<limit ? verified+1 : limit;
            int64_t target=*last+(edge*MIX_SECOND_NS-phase-owed)/1000;
            int64_t wake=target-120000-(now-start)*5/4;
            if(wake-now>=NEST_MIN_SLEEP_US)plan=(NestNapPlan){target,wake};
            else {verified=0;plan=(NestNapPlan){0};}
        }
    }
    if(!plan.wake_us || mix_sleep_phase()!=MIX_REQUEST || (s_color_rtc && !color_link_quiet())){
        free(buf);
        mix_sleep_transition(MIX_REQUEST,MIX_RUN);
        return;
    }
    mix_nap.plan=plan;
    pm_hold(s_pm_emu,false);
    if(!mix_sleep_transition(MIX_REQUEST,MIX_PARKED)){free(buf);return;}
    while(mix_sleep_phase()==MIX_PARKED)vTaskDelay(1);
    int64_t end=esp_timer_get_time();
    *last+=end-start;
    nest_minute_begin(&mix_nap.minute,end-start,end,1000);
    if(s_color_rtc && verified && mix_nap.minute.left>0){
        int64_t before=mix_nap.minute.left;
        pm_hold(s_pm_emu,true);
        mix_nap.verified+=ps_event_apply(s_emu,buf,gns,verified,&mix_nap.minute.left);
        *guest+=before-mix_nap.minute.left;
        *next_ms=(*guest/1000000+1)*1000000;
    }else if(verified && mix_nap.minute.left>0){
        // Don't charge the old wall sample or the sub-ms remainder twice.
        unsigned ticks=mix_event_elapsed(verified,phase,mix_nap.minute.left);
        if(ticks){
            pm_hold(s_pm_emu,true);
            if(mix_event_run(buf,s_emu,mix_pet,gns,ticks,NULL)==ticks){
                int64_t paid=ticks*MIX_SECOND_NS+1000000-phase;
                mix_event_apply(s_emu,buf);
                *guest+=paid;
                *next_ms=(*guest/1000000+1)*1000000;
                *audio_ns+=paid;
                mix_nap.minute.left-=paid;
                mix_nap.folded+=buf->redraws;
                mix_nap.verified+=ticks;
            }
            // On any mismatch the original FIFO still owns ALL elapsed time.
        }
    }
    free(buf);
}
static void mix_sleep_paid(void)
{
    if(mix_nap.measuring){
        int64_t now=esp_timer_get_time();
        unsigned ms=(unsigned)((now-mix_nap.minute.started)/1000);
        if(now>mix_nap.plan.target_us)mix_nap.late++;
        if(ms>mix_nap.peak_ms)mix_nap.peak_ms=ms;
        mix_nap.windows+=mix_nap.minute.events;
        if(!mix_nap.minute.events && mix_nap.last_ms<=60000)
            mix_nap.cost=nest_cost(mix_nap.cost,mix_nap.last_ms,ms);
        mix_nap.measuring=false;
    }
    mix_sleep_set(MIX_RUN);
}
