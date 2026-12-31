// SPDX-License-Identifier: GPL-3.0-or-later
// Blue Lock shares the 128x128 panel mailbox, picture controls and checkpoint
// protocol with Digivice. Only the worker owns the machine while running.
#include "nano_input.h"
_Static_assert((int)NANO_SIDE==(int)DV_SIDE,"Nano viewport");

typedef struct {
    uint64_t sum;
    unsigned count,peak;
} NanoGaps;

typedef struct {
    int64_t stamp;
    bool pause_time;
    unsigned wake,lag_peak,late_us;
    int64_t poll_at;
    NanoButtons pad;
    DvBounds clip;
    unsigned mail_cue;  // carried by the same release/acquire as the pixels
    NanoBall mail_ball,last_ball;
    int64_t ball_at;
    NanoGaps gaps[3];
} NanoHost;
static NanoHost nb;

static unsigned nb_poll_keys(int64_t now)
{
    keys_poll();
    nb.poll_at=now+1000;
    unsigned raw=nest_input(now);
    if(nb_enqueue(&nb.pad,raw,now)) {
        if(nb.pad.previous && (!s_lcd_off_shown || (nb.pad.previous&2)))dc_audio_prime();
        if(s_emu_task_h)xTaskNotifyGive(s_emu_task_h);
    }
    return raw;
}

static void nb_strip_input(void)
{
    // Panel task only. Bound the polling rate even with very short strips.
    int64_t now=esp_timer_get_time();
    if(now>=nb.poll_at)nb_poll_keys(now);
}

static void nb_worker(void *unused)
{
    (void)unused;
    Nano *n=dvh.nano;
    uint64_t ns=0;
    int64_t cursor=esp_timer_get_time(),yield_at=cursor+18000;
    int64_t barrier=cursor;
    unsigned pulse=nano_asleep(n)?2:0;
    unsigned remaining=pulse?110000:0;
    nb_set_training(&nb.pad,nano_training(n));
    pm_hold(s_pm_emu,true);
    for(;;) {
        unsigned cmd=tg_get(&dvh.command);
        if(cmd==TG_STOP)break;
        if(cmd==TG_PAUSE) {
            nb.stamp=cursor;
            pm_hold(s_pm_emu,false);
            tg_put(&dvh.state,TG_PARKED);
            while(tg_get(&dvh.command)==TG_PAUSE)ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
            if(tg_get(&dvh.command)==TG_STOP)break;
            pm_hold(s_pm_emu,true);
            int64_t now=esp_timer_get_time();
            if(nb.pause_time) {
                cursor=now;
                pulse=remaining=0;
                nb_set_training(&nb.pad,nano_training(n));
            }
            // A wake edge belongs after the elapsed sleep interval. Do not
            // turn a tap into a minute-long hold while replaying timers.
            barrier=now;
            if(nb.wake) {pulse=nb.wake;remaining=110000;}
            yield_at=now+18000;
            tg_put(&dvh.state,TG_RUN);
        }
        int64_t now=esp_timer_get_time();
        if(now>=yield_at) {
            vTaskDelay(1);
            yield_at=now+18000;
            continue;
        }
        int64_t due=now-cursor;
        if(due<500) {
            ulTaskNotifyTake(pdTRUE,nano_asleep(n)?pdMS_TO_TICKS(18)+1:1);
            continue;
        }
        const bool replay=cursor<barrier;
        if(replay && due>barrier-cursor)due=barrier-cursor;
        if(!replay && due>nb.lag_peak && !nano_asleep(n))nb.lag_peak=(unsigned)due;
        unsigned buttons=replay?0:remaining?pulse:nb_level(&nb.pad,n);
        // Long steps stop exactly at the native minute boundary. The
        // first visible instruction and its audio always run in small slices.
        unsigned idle=buttons?0:nano_sleep_us(n);
        unsigned limit=idle?(idle>1000000?1000000:idle):1000;
        unsigned step=due>limit?limit:(unsigned)due;
        // A stalled SD read or a late LCD transfer must not make the
        // guest sprint through the next poses. Normal 1 ms scheduling
        // jitter can catch up inside one input period. The 2 Hz clock
        // and the audio IRQ still get all elapsed time. Standby uses
        // the cartridge's own replay, without this foreground limiter.
        // Allow the normal panel transfer to overlap execution. Keep
        // a slow panel from spending the next pose's whole dwell time.
        bool blocked=tg_get(&dvh.frame)!=DV_MAIL_FREE &&
                     (nano_ready(n) || now-dvh.posted>=32000);
        bool wait=!replay && !nano_asleep(n) && (due>4000 || blocked);
        if(wait)nb.late_us+=step;
        if(!(wait?nano_wait(n,step,ns,tone_push):nano_step(n,step,buttons,ns,tone_push))) {
            tg_put(&dvh.error,1);
            break;
        }
        if(!replay && !wait)remaining=remaining>step?remaining-step:0;
        nb_set_training(&nb.pad,nano_training(n));
        cursor+=step;
        ns+=step*1000ULL;
        publish_nano_cycles(ns,s_tone_hz?nano_pwm_us(n):0);
        if(nano_powered_off(n)) {
            tg_put(&dvh.off,2);
            dv_notify_ui();
            break;
        }
        if(nano_asleep(n)) {
            if(!tg_get(&dvh.off)){tg_put(&dvh.off,1);dv_notify_ui();}
        } else if(nano_ready(n) && tg_get(&dvh.frame)==DV_MAIL_FREE) {
            bool clip=nano_bounds(n,nb.clip.left,nb.clip.right);
            dvh.nbands=dv_capture(dvh.mail,nano_pixels(n),&dvh.bands,clip?&nb.clip:NULL);
            unsigned cue=nano_lift_cue(n);
            bool cue_change=cue!=nb.mail_cue;
            nb.mail_cue=cue;
            nano_posted(n);
            bool wake=tg_get(&dvh.off)!=0;
            if(wake)tg_put(&dvh.off,0);
            if(dvh.nbands || wake || dvh.refresh || cue_change) {
                if(!dvh.nbands && cue_change)dvh.refresh=true;
                nb.mail_ball=nano_ball(n);
                dvh.posted=esp_timer_get_time();
                tg_put(&dvh.frame,DV_MAIL_READY);
                dv_notify_ui();
            }
        }
    }
    pm_hold(s_pm_emu,false);
    s_emu_task_h=NULL;
    s_emu_task_alive=false;
    tg_put(&dvh.state,TG_DONE);
    emu_task_end();
}

static void nb_panel_on(void)
{
    if(!s_lcd_off_shown)return;
    pm_hold(s_pm_ui,true);
    low_power(false);
    key_irq(false);
    panel_wake_now();
    s_lcd_off_shown=false;
    dvh.wake_dark=true;
}

// Compare consecutive completed presentations on the same trajectory.
// No SD writes, sampling task, timer interrupts or prints during play.
static void nb_ball_shown(NanoBall b)
{
    if(b.ticks==7 || b.ticks==10 || b.ticks==13) {
        int64_t t=esp_timer_get_time();
        NanoBall prev=nb.last_ball;
        if(prev.ticks==b.ticks && prev.path==b.path && b.index==prev.index+1) {
            NanoGaps *g=&nb.gaps[(b.ticks-7)/3];
            unsigned us=(unsigned)(t-nb.ball_at);
            g->sum+=us;
            ++g->count;
            if(us>g->peak)g->peak=us;
        }
        nb.ball_at=t;
    }
    nb.last_ball=b;
}

// UI only. Take the tag before dv_screen_tick releases the mailbox.
// A failed panel transfer must never open a new input window.
static void nb_present_mail(int64_t now)
{
    nb_panel_on();
    unsigned cue=nb.mail_cue;
    NanoBall ball=nb.mail_ball;
    unsigned shown=dvh.shown;
    dvh.poll_keys=nb_strip_input;
    dv_screen_tick(now);
    dvh.poll_keys=NULL;
    bool ok=dvh.shown!=shown;
    nb.pad.shown=ok?cue:NANO_LIFT_CLOSED;
    nb_ball_shown(ok?ball:(NanoBall){0});
}

static void nb_redraw(void)
{
    // Called only at a parked boundary, also after a failed transfer.
    nb.last_ball=(NanoBall){0};
    dv_present(dvh.mail);
    nb.pad.shown=dvh.refresh?NANO_LIFT_CLOSED:nb.mail_cue;
}

static void nb_panel_off(void)
{
    if(s_lcd_off_shown)return;
    bsp_display_brightness_set(0);
    s_lcd_off_shown=true;
    panel_sleep();
    dvh.refresh=true;
    low_power(true);
    pm_hold(s_pm_ui,false);
}

// Called with the worker parked and the panel already dark. The ROM can
// request an alert at the next minute. No host event schedule is invented.
static int64_t nb_nap(void)
{
    int64_t now=esp_timer_get_time();
    unsigned sleep=nano_sleep_us(dvh.nano);
    if(!sleep || !nest_on_battery() || nest_key_down())return now+450000;
    NestNapPlan plan=nest_plan(now,nb.stamp+sleep,2);
    if(!plan.wake_us)return now+450000;
    if(!s_awake_released) {
        esp_pm_lock_release(s_pm_awake);
        s_awake_released=true;
    }
    if(!nest_sleep_until(plan.wake_us))return esp_timer_get_time()+1000000;
    nb.wake=nest_wake_key;
    return nest_timer_wake?plan.target_us+250000:esp_timer_get_time()+500000;
}

static void nb_run(const char *file,const char **err)
{
    int64_t low=0,save_at=esp_timer_get_time()+60000000,nap_at=0;
    int64_t retry=0;
    while(tg_get(&dvh.state)!=TG_DONE) {
        int64_t now=esp_timer_get_time();
        unsigned raw=nb_poll_keys(now);
        key_irq(s_lcd_off_shown && !raw);
        bool menu=nb_menu_due(&nb.pad,now,MENU_HOLD_MS);
        if(tg_get(&dvh.frame)==DV_MAIL_READY) {
            nb_present_mail(now);
        }
        battery_update();
        if(s_bat_pct>8 || s_bat_chg)s_low_ack=false;
        if(s_bat_pct>=0 && s_bat_pct<=LOW_BAT_PCT && !s_bat_chg && !s_low_ack) {
            if(!low)low=now;
            if(now-low>=15000000)s_low_exit=true;
        } else low=0;
        bool quit=s_power_req || s_low_exit;
        bool off=tg_get(&dvh.off)!=0;
        bool nap=off && !raw && now>=nap_at;
        bool autosave=now>=save_at && !s_tone_hz && now-dvh.last_change>=100000;
        if(menu || quit || (off && !s_lcd_off_shown) || nap || autosave ||
           (!off && dvh.refresh && now>=retry)) {
            dv_signal(TG_PAUSE);
            while(tg_get(&dvh.state)==TG_RUN)vTaskDelay(1);
            if(tg_get(&dvh.state)!=TG_PARKED)break;
            nb.pause_time=false;nb.wake=0;nb.last_ball=(NanoBall){0};
            off=nano_asleep(dvh.nano);
            if(tg_get(&dvh.frame)==DV_MAIL_READY) {
                nb_present_mail(esp_timer_get_time());
            }
            if(!off && dvh.refresh && now>=retry) {
                nb_panel_on();
                nb_redraw();
                retry=esp_timer_get_time()+50000;
            }
            if(menu && !quit && dv_drain()) {
                nb_panel_on();
                if(dvh.wake_dark){bsp_display_brightness_set(s_brightness);dvh.wake_dark=false;}
                nb.pause_time=true;
                nb.pad=(NanoButtons){0};  // worker parked, discard stale edges
                s_game_hz=0;tone_reset();
                s_vlcd_direct=true;
                dc_release_keys();
                dvh.restarted=false;
                quit=dv_menu() || s_power_req;
                dc_release_keys();
                s_vlcd_direct=false;
                nest_key_until=0;
                if(!quit) {
                    panel_fill_black(0,0,SCR_W,SCR_H);
                    if(dvh.restarted) {
                        nb.mail_cue=0;
                        memset(dvh.mail,0,DV_SIDE*DV_SIDE*2);
                        off=autosave=false;
                        save_at=esp_timer_get_time()+60000000;
                    } else {
                        nb_redraw();
                        if(off)nb.wake=2;
                    }
                    s_game_hz=NANO_EXEC_HZ;
                }
            }
            bool entering=off && !s_lcd_off_shown && !nb.pause_time;
            if(quit || autosave || entering) {
                bool ok=dv_checkpoint(file);
                save_at=esp_timer_get_time()+60000000;
                if(!ok) {
                    ESP_LOGE(TAG,"[NANO] save failed");
                    if(!s_power_req && !s_low_exit) {
                        nb_panel_on();
                        bsp_display_brightness_set(s_brightness);
                        s_vlcd_direct=true;
                        show_error("SAVE FAILED","CHECK SD CARD");
                        s_vlcd_direct=false;
                        nb_redraw();
                        quit=false;
                    }
                }
            }
            if(quit)break;
            if(off && !nb.pause_time && dv_drain()) {
                nb_panel_off();
                if(nap)nap_at=nb_nap();
            }
            dv_signal(TG_RUN);
            while(tg_get(&dvh.state)==TG_PARKED)vTaskDelay(1);
        }
        ulTaskNotifyTake(pdTRUE,s_lcd_off_shown?pdMS_TO_TICKS(18)+1:1);
    }
    dv_signal(TG_STOP);
    while(tg_get(&dvh.state)!=TG_DONE)vTaskDelay(1);
    if(tg_get(&dvh.error)) {
        ESP_LOGE(TAG,"[NANO] stopped at %06lx",(unsigned long)nano_pc(dvh.nano));
        *err="STOPPED - SAVE KEPT";
    } else if(nano_powered_off(dvh.nano)) {
        nano_reset(dvh.nano);
        if(!dv_checkpoint(file))*err="CHECK SD CARD";
    }
}

static void nano_session(const char *file)
{
#if !CONFIG_TAMANEST_BOARD_LCD154
    if(!dv_reclaim_panel()){show_error("NANO","DISPLAY BUS BUSY");return;}
#endif
    char path[RF_PATH_MAX];
    rom_path(path,sizeof path,file);
    rom_display_name(file,s_loading_name,sizeof s_loading_name);
    load_pet_prepare(file);
    loading_begin();loading_step(0,100);
    dvh=(DvHost){0};nb=(NanoHost){0};
    dvh.mail=dc_alloc(NANO_SIDE*NANO_SIDE*2);
    const char *err="LOW MEMORY";
    if(dvh.mail)dvh.nano=nano_open(path,&err,dc_alloc,heap_caps_free);
    if(dvh.nano && !dv_restore_file(file))err="CHECK NANO SAVE";
    loading_finish();
    dc_release_keys();
    if(!err) {
        memset(dvh.mail,0,NANO_SIDE*NANO_SIDE*2);
        if(nano_powered_off(dvh.nano))nano_reset(dvh.nano);
        snprintf(s_game_file,sizeof s_game_file,"%s",file);
        s_low_exit=s_lcd_off_shown=false;
        s_btn_mask=0;s_time_warp=1;nest_key_until=0;
        s_shot_at=s_shot_show=0;dc_sb_on=false;s_shotbar_state=0;dc_sb_until=0;
        s_vlcd_direct=false;
        dv_picture_load();
        dc_colours();
        dc_extra=NULL;
#if !CONFIG_TAMANEST_BOARD_LCD154
        dv_extra_bytes=STRIP_BYTES;
        dc_extra=game_second_strip();
#endif
        s_nano_active=true;
        audio_mode_load(file);
        tone_reset();publish_nano_cycles(0,0);s_game_hz=NANO_EXEC_HZ;
        dc_audio_prime();
        esp_lv_adapter_set_dummy_draw(s_disp,true);
        MENU_BAND(false);  // Direct panel mode. Return the launcher DMA band to the system.
        panel_fill_black(0,0,SCR_W,SCR_H);
        nb_redraw();
        s_emu_running=s_emu_task_alive=true;
        if(!emu_task_create(nb_worker,"nano",7168)) {
            s_emu_task_alive=false;
            err="LOW MEMORY";
        } else {
            play_add(file,1);
            nb_run(file,&err);
            key_irq(false);
        }
        nb_panel_on();
        pm_hold(s_pm_ui,true);
        if(dvh.wake_dark)bsp_display_brightness_set(s_brightness);
        s_emu_running=false;s_game_hz=0;
        tone_reset();s_nano_active=false;s_audio_mode=CL_AUDIO_ORIGINAL;
        esp_lv_adapter_set_dummy_draw(s_disp,false);
#if !CONFIG_TAMANEST_BOARD_LCD154
        dv_release_panel();
#endif
        free(dc_lut);dc_lut=NULL;
        ESP_LOGI(TAG,"[NANO] R58 panel updates %u, peak awake backlog %u us, paced %u us",dvh.shown,nb.lag_peak,nb.late_us);
        for(unsigned i=0;i<3;++i) {
            const NanoGaps *g=&nb.gaps[i];
            if(g->count)ESP_LOGI(TAG,"[NANO] R58 ball %u ticks, %u intervals, display avg %u us, peak %u us",
                                 7+3*i,g->count,(unsigned)(g->sum/g->count),g->peak);
        }
    }
    free(dvh.mail);
    nano_close(dvh.nano);
    dvh=(DvHost){0};
    s_ui_poke=esp_timer_get_time();
    if(err){dc_release_keys();show_error("NANO BLUE LOCK",err);}
    if(s_low_exit)low_battery_screen();
}
