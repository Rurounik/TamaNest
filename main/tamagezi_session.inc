// SPDX-License-Identifier: GPL-3.0-or-later
/* The worker owns the interpreter. The UI takes ownership only after the
 * worker has parked, including when putting the board into light sleep. */
#include "tamagezi_store.inc"
#include "tamagezi_host.h"
#include "tamagezi_link.h"

typedef struct {
    Tgz *core, *snapshot;
    TgzState *scratch;
    uint16_t *mail, *last, *pending;
    bool ready;
    int64_t next_frame;
    unsigned updates, transfers, max_draw;
    unsigned frame, waiting, command, state, playing, late, max_late;
    unsigned radio,loan;
    int64_t bridge, stamp, rtc_us;
    uint8_t wake;
} TgzHost;

static TgzHost tg;
enum { TG_RUN, TG_PAUSE, TG_STOP, TG_PARKED, TG_DONE };
static inline unsigned tg_get(const unsigned *p) { return __atomic_load_n(p,__ATOMIC_ACQUIRE); }
static inline void tg_put(unsigned *p,unsigned v) { __atomic_store_n(p,v,__ATOMIC_RELEASE); }

#include "tamagezi_screen.inc"

static void tgz_update_levels(void)
{
    const uint8_t *r=tg.core->s.ram;
    unsigned levels=tgz_has_pet(tg.core) ?
        0x1000u|(r[0x44e]/51)|((r[0x44f]/51)<<4)|((r[0x451]/51)<<8) : 0;
    tg_put(&tgz_levels,levels);
}

/* Producer owns pending. The panel owns mail until it releases frame.
 * Food, shop and status screens end with several small LCD windows
 * followed by no writes at all. Keep the newest completed composite
 * even if the preceding window is in flight. Flush on quiet slices too. */
static void tgz_present(const uint16_t *fb)
{
    TgzState *s=&tg.core->s;
    if (tg.ready && fb==s->fb && s->cmd==0x2c && s->x0<=s->x1 && s->x1<TGZ_W &&
        s->y0<=s->y1 && s->y1<TGZ_H) {
        /* Merge the next finished window into the producer's private
         * copy. A name or cursor only needs a few hundred bytes. */
        if (!s->x0 && s->x1==TGZ_W-1) {
            unsigned start=s->y0*TGZ_W;
            memcpy(tg.pending+start,fb+start,(s->y1-s->y0+1)*TGZ_W*2);
        } else for (int y=s->y0;y<=s->y1;y++) {
            unsigned start=y*TGZ_W+s->x0;
            memcpy(tg.pending+start,fb+start,(s->x1-s->x0+1)*2);
        }
    } else memcpy(tg.pending,fb,sizeof s->fb);
    tg.ready=true;
    tgz_update_levels();
}

static void tgz_publish(int64_t now)
{
    if (!tg.ready || tg_get(&tg.frame) || now<tg.next_frame) return;
    /* All the guest's LCD windows have been merged into the private copy.
     * This also covers the first frame restored from an older checkpoint. */
    tgz_present_labels(tg.core,tg.pending);
    uint16_t *p=tg.mail;
    tg.mail=tg.pending;
    tg.pending=p;
    tg.ready=false;
    tg.next_frame=now+16667;
    tg_put(&tg.frame,1);
}

/* $5766 stores the time when the LCD goes dark. At the hour or on
 * wake, $578c subtracts that time to replay care minutes. Never move
 * the clock under that subtraction or while an RTC event is pending.
 * A backwards correction there could look like nearly a whole day.
 * Return false to defer a sync until the guest is active again. */
static bool tgz_sync(void)
{
    TgzState *s=&tg.core->s;
    if (!s_clock_sync) return true;
    if (!s->lit || s->wait || tg.rtc_us>=TGZ_SCAN_US ||
        s->in_irq || s->pending || (s->ram[0x92]&14)) return false;
    if (!tgz_has_pet(tg.core) || s->rtc[0]>=60 || s->rtc[1]>=60 || s->rtc[2]>=24) return true;
    uint32_t stamp;
    if (!shared_time(&stamp)) return true;
    int now=stamp%86400,old=s->rtc[0]+60*s->rtc[1]+3600*s->rtc[2];
    int delta=now-old;
    if (delta>43200) delta-=86400;
    if (delta<-43200) delta+=86400;
    if (delta>=-1 && delta<=1) return true;
    /* Small phase corrections must never skip or repeat second 00. */
    if (delta>-60 && delta<60 && old/60!=now/60) return true;
    s->rtc[0]=now%60;
    s->rtc[1]=now/60%60;
    s->rtc[2]=now/3600;
    return true;
}

/* Only the emulation task owns the link and its queue views. The UI
 * releases the optional second DMA strip between completed transfers. */
static void tgz_radio_end(const TgzWire *wire)
{
    ESP_LOGI(TAG,"[TgzNOW] closed TX %u RX %u rejected %u",
             wire->sent,wire->received,wire->rejected);
    if (s_pm_peer) esp_pm_lock_release(s_pm_peer);
    tg_put(&tg.radio,0);
}

static void tgz_link_step(TgzWire *wire,Tgz *m,int us,uint8_t keys,int64_t now)
{
    if (!wire->service && m->s.ram[0x80]!=0x85) {
        wire->blocked=false;
        tgz_run(m,us*(TGZ_HZ/1000000),keys);
        return;
    }
    uint8_t service=tgz_service(m);
    if (service && !wire->service && !wire->blocked) {
        if (s_pm_peer) esp_pm_lock_acquire(s_pm_peer);
        tg_put(&tg.radio,1);
        ESP_LOGI(TAG,"[TgzNOW] open %02x",service);
    }
    bool failed=wire->failed;
    NestNowView peer=tgz_wire_poll(wire,service,tg_get(&tg.loan),now);
    if (!failed && wire->failed) ESP_LOGW(TAG,"[TgzNOW] radio unavailable or peer lost");
    if (!wire->service && tg_get(&tg.radio)) tgz_radio_end(wire);
    tgz_wire_run(wire,m,us,keys,peer);
}

static void tgz_worker(void *arg)
{
    (void)arg;
    Tgz *m = tg.core;
    /* Loading a mid-transfer emergency checkpoint must not resend a
     * gift or pair a partially played round with a different board. */
    TgzWire wire={.blocked=tgz_service(m)!=0};
    int64_t last = esp_timer_get_time(), yield_at = last+20000;
    int64_t owed = 0;
    int pulse_us = tg.wake ? 95000 : 0;
    uint8_t pulse = tg.wake;
    tg.wake = 0;
    pm_hold(s_pm_emu,true);
    while (!m->fault && tg_get(&tg.command)!=TG_STOP) {
        if (tg_get(&tg.command)==TG_PAUSE) {
            pm_hold(s_pm_emu,false);
            if (tg.rtc_us && tgz_sleep_us(m)>0) owed=tgz_pace(m,&tg.rtc_us,owed,true);
            tg.stamp = last-owed;
            tg_put(&tg.state,TG_PARKED);
            while (tg_get(&tg.command)==TG_PAUSE) ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(20));
            if (tg_get(&tg.command)==TG_STOP) break;
            last = esp_timer_get_time();
            owed = tg.bridge;
            if (tg.wake) {
                pulse = tg.wake;
                pulse_us = 95000;
                tg.wake = 0;
            }
            yield_at = last+20000;
            tg_put(&tg.state,TG_RUN);
        }
        int64_t now = esp_timer_get_time();
        uint8_t keys=s_btn_mask;
        int64_t idle=(!keys && !pulse && m->s.wait) ? tgz_sleep_us(m) : 0;
        int64_t due=owed+(now-last);
        owed=tgz_pace(m,&tg.rtc_us,due,idle>0);
        if (due>owed) {
            unsigned ms=(unsigned)((due-owed+999)/1000);
            tg_put(&tg.late,tg_get(&tg.late)+1);
            if (ms>tg_get(&tg.max_late)) tg_put(&tg.max_late,ms);
        }
        tgz_publish(now);
        last = now;
        if (owed < 1000) {
            bool quiet=m->s.wait && !(m->s.ram[0x28]&6) && !m->release_cycles;
            if (quiet) pm_hold(s_pm_emu,false);
            ulTaskNotifyTake(pdTRUE,quiet ? pdMS_TO_TICKS(15) : 1);
            continue;
        }
        /* Sleeping wall time is consumed by the real RTC handler. Limit
         * individual batches so a menu or a button can still interrupt. */
        pm_hold(s_pm_emu,true);
        /* $48b1 samples each key on three consecutive 64 Hz IRQs.
         * Carry a short tap through that scan, never merge two keys. */
        if (keys && keys != pulse) { pulse = keys; pulse_us = 90000; }
        if (!keys && pulse_us<=0) pulse = 0;
        /* Only batch the verified dark WAI, and stop before an alarm.
         * All other calls can generate at most 81 samples at 1x. */
        int limit=2500;
        if (idle>limit) limit=idle>1000000?1000000:(int)idle;
        else if (idle>0) limit=(int)idle;
        int slice = owed < limit ? (int)owed : limit;
        tgz_audio_begin();
        /* Never overwrite unread samples during a catch-up burst. The
         * reader can always drain a nearly full queue. Recheck pause and
         * stop on the next iteration so slow I/O cannot lock the menu. */
        bool audible=s_audio_task_h && s_spk_dev && s_sound;
        if (audible && tgz_writer.free_slots<AUDIO_CHUNK) {
            vTaskDelay(1);
            continue;
        }
        m->sample=audible?tgz_sample:NULL;
        m->linear_audio=s_audio_mode!=CL_AUDIO_ORIGINAL;
        tgz_link_step(&wire,m,slice,pulse,now);
        tgz_audio_end(audible && ((m->s.ram[0x28]&6) || m->release_cycles>0));
        bool playing=tgz_minigame(m) || wire.service;
        if (tg_get(&tg.playing)!=playing) tg_put(&tg.playing,playing);
        /* Once the three-scan debounce has latched a game button,
         * follow its actual release, including rapid alternating taps. */
        if (playing && pulse && m->s.ram[0x5e1]==pulse) pulse_us=0;
        tg_put(&tg.waiting,m->s.wait && !m->s.lit &&
               !(m->s.ram[0x28]&6) && !m->release_cycles);
        if (!m->s.lit) tg.ready=false;
        else if (tg.ready) tgz_publish(esp_timer_get_time());
        if (pulse_us>0) pulse_us -= slice;
        owed -= slice;
        if (now >= yield_at) { vTaskDelay(1); yield_at = now+20000; }
    }
    if (wire.service) {
        mix_now_shutdown();
        tgz_radio_end(&wire);
    }
    pm_hold(s_pm_emu,false);
    s_emu_task_h = NULL;
    s_emu_task_alive = false;
    tg_put(&tg.state,TG_DONE);
    emu_task_end();
}

static bool tgz_pause(void)
{
    tg_put(&tg.command,TG_PAUSE);
    while (tg_get(&tg.state)==TG_RUN) vTaskDelay(1);
    return tg_get(&tg.state)==TG_PARKED;
}

static void tgz_continue(bool advance)
{
    tg.bridge = advance ? esp_timer_get_time()-tg.stamp : 0;
    tg_put(&tg.command,TG_RUN);
    if (s_emu_task_h) xTaskNotifyGive(s_emu_task_h);
    while (tg_get(&tg.state)==TG_PARKED) vTaskDelay(1);
}

static void tgz_wake_panel(void)
{
    if (s_lcd_off_shown) {
        low_power(false);
        panel_wake_now();
        bsp_display_brightness_set(s_brightness);
        s_lcd_off_shown = false;
    }
    tg_put(&tgz_dark,0);
    if (s_audio_task_h) xTaskNotifyGive(s_audio_task_h);
}

static void tgz_screen(bool *force)
{
    if (tg_get(&tg.waiting)) {
        if (!s_lcd_off_shown) {
            bsp_display_brightness_set(0);
            panel_fill_black(0,0,SCR_W,SCR_H);
            panel_sleep();
            s_lcd_off_shown = true;
            tg_put(&tgz_dark,1);
            low_power(true);
        }
        if (tg_get(&tg.frame) && tg_get(&tg.waiting)) tg_put(&tg.frame,0);
        *force = true;
        return;
    }
    if (!tg_get(&tg.frame)) return;
    bool waking = s_lcd_off_shown;
    if (waking) {
        tg_put(&tgz_dark,0);
        low_power(false);
        panel_wake_begin();
    }
    pm_hold(s_pm_ui,true);
    int64_t start=esp_timer_get_time();
    if (*force) tgz_border();
    bool ok = tgz_draw(tg.last,tg.mail,*force);
    pm_hold(s_pm_ui,false);
    if (waking) {
        panel_wake_end();
        if (ok) {
            s_lcd_off_shown = false;
            bsp_display_brightness_set(s_brightness);
        } else { panel_sleep(); low_power(true); }
    }
    *force = !ok;
    if (ok) {
        tgz_view=tg.last;
        tg.updates++;
        unsigned dur=(unsigned)(esp_timer_get_time()-start);
        if (dur>tg.max_draw) tg.max_draw=dur;
        tg_put(&tg.frame,0);
    }
}

static void tgz_nap(void)
{
    if (!tgz_pause()) return;
    Tgz *m = tg.core;
    int64_t us = tgz_sleep_us(m);
    if (us && !s_btn_mask && !nest_key_down()) {
        int64_t now = esp_timer_get_time();
        NestNapPlan plan = nest_plan(now,tg.stamp+us,1);
        if (plan.wake_us && nest_sleep_until(plan.wake_us)) {
            /* Account for time before applying a waking key. The
             * minute IRQ can return to WAI with the LCD still off. */
            int64_t delta = esp_timer_get_time()-tg.stamp;
            const bool manual = nest_wake_key || nest_key_down() ||
                (!nest_timer_wake && esp_sleep_get_wakeup_cause()==ESP_SLEEP_WAKEUP_GPIO);
            while (delta>0 && !m->fault && m->s.wait && !m->s.lit) {
                /* An unexpectedly late wake must hand an alarm back
                 * to the normal PCM producer, even during recovery. */
                int64_t left=tgz_sleep_us(m);
                if (left<=0) break;
                int n = delta>1000000 ? 1000000 : (int)delta;
                if (n>left) n=(int)left;
                tgz_run(m,n*(TGZ_HZ/1000000),0);
                tg.stamp += n;
                delta -= n;
            }
            if (manual && !m->fault) {
                /* A GPIO tap can finish before the first post-sleep poll.
                 * The cartridge consumes the first scan as a wake. */
                m->s.press = 1;
                tg.wake = nest_wake_key ? nest_wake_key : 1;
                tg_put(&tgz_dark,0);
                if (s_audio_task_h) xTaskNotifyGive(s_audio_task_h);
            }
        }
    }
    tgz_continue(true);
}

static void tgz_start_core(void)
{
    tg.rtc_us=0;
    tg_put(&tg.playing,tgz_minigame(tg.core));
    tg.core->fast_video=true;
    tg.core->stream_audio=true;
    if (tg.core->s.ram[0x28]&6) tg.core->release_cycles=TGZ_RELEASE;
    for (int i=0;i<2;i++) tg.core->prior[i]=tg.core->s.dac[i].out;
    tg.core->present=tgz_present;
    tg.core->sample=tgz_sample;
}

static void tgz_restart(void)
{
    const uint8_t *pages[64];
    memcpy(pages,tg.core->rom,sizeof pages);
    memcpy(tg.scratch->eeprom,tg.core->s.eeprom,sizeof tg.scratch->eeprom);
    tgz_reset(tg.core,pages);
    memcpy(tg.core->s.eeprom,tg.scratch->eeprom,sizeof tg.scratch->eeprom);
    tgz_start_core();
    tg.ready=false;
    tgz_view=NULL;
    tg_put(&tg.frame,0);
    tg_put(&tgz_levels,0);
    s_shot_at=s_shot_show=0;
}

#include "tamagezi_ez.h"

static void tgz_ez_error(TgzEz state)
{
    const char *why="RETURN TO THE HOME SCREEN WITH AN AWAKE PET AND NO ICON SELECTED.";
    if (state==TGZ_EZ_BUSY) why="LET THE CURRENT EVENT FINISH FIRST.";
    if (state==TGZ_EZ_FINAL) why="YOUR PET IS ALREADY AT THE LAST STAGE.";
    if (state==TGZ_EZ_CARE) why="USE EZCARE FIRST.";
    if (state==TGZ_EZ_WALLET) why="CHECK THE BALANCE IN THE GAME. NO MONEY WAS CHANGED.";
    tool_msg(IC_TOOLS " EZ MENU",why,NULL);
}

/* All three commands run with the worker parked by the Quick Menu. */
static bool tgz_ez_menu(void)
{
    int at=0;
    bool cared=false;
    while (!s_power_req) {
        Tgz *m=tg.core;
        TgzEz state=tgz_ez_ready(m);
        if (state!=TGZ_EZ_OK) { tgz_ez_error(state); break; }
        char money[32],value[12];
        uint32_t amount=0;
        TgzEz wallet=tgz_ez_balance(m,&amount);
        if (wallet==TGZ_EZ_OK) snprintf(value,sizeof value,"%lu",(unsigned long)amount);
        else snprintf(value,sizeof value,"--");
        list_item(money,sizeof money,IC_COIN " EZMONEY",value);
        const char *items[]={IC_GROW " EZGROW",cared?IC_HEART " EZCARE: DONE":IC_HEART " EZCARE",money};
        int pick=run_list(IC_TOOLS " EZ MENU",items,3,at);
        if (pick<0) break;
        at=pick;
        if (pick==0) {
            state=tgz_ez_next(m);
            if (state==TGZ_EZ_OK) {
                const char *ask[]={"GO BACK",IC_GROW " GROW ONE STAGE"};
                if (run_list("EZGROW?",ask,2,0)!=1) continue;
                state=tgz_ez_grow(m);
                if (state==TGZ_EZ_OK) return true;
            }
        } else if (pick==1) {
            state=tgz_ez_care(m);
            if (state==TGZ_EZ_OK) {
                cared=true;
                tgz_update_levels();
                tgz_drawn=~0u;
            }
        } else if (pick==2) {
            state=wallet;
            if (state==TGZ_EZ_OK) {
                uint32_t next=points_edit(amount,TGZ_MONEY_MAX);
                if (next!=amount) state=tgz_ez_money(m,next);
            }
        }
        if (state!=TGZ_EZ_OK) tgz_ez_error(state);
    }
    return false;
}

static bool tgz_menu(bool *power)
{
    int at=0;
    while (!s_power_req) {
        char light[24],volume[24],value[12];
        snprintf(value,sizeof value,"%d%%",s_brightness);
        list_item(light,sizeof light,IC_SUN " BRIGHTNESS",value);
        snprintf(value,sizeof value,"%d%%",s_sound);
        list_item(volume,sizeof volume,IC_SOUND " SOUND",s_sound?value:"OFF");
        enum {
            TG_OPT_RESUME,TG_OPT_LIGHT,TG_OPT_VOLUME,TG_OPT_PICTURE,TG_OPT_SHELL,
            TG_OPT_GAME,TG_OPT_EZ,TG_OPT_SHOT,TG_OPT_QUIT,TG_OPT_OFF,TG_OPT_REBOOT,TG_OPT_EXPORT
        };
        const char *items[]={
            IC_BACK " RESUME",light,volume,IC_SCREEN " PICTURE",IC_SHELL " SHELL",
            IC_EXTRAS " GAME",IC_TOOLS " EZ MENU",
            dc_sb_possible()?IC_CAMERA " SCREENSHOT":IC_CAMERA " SCREENSHOT IN 3S",
            IC_QUIT " SAVE & QUIT",IC_POWER " SAVE & POWER OFF",
            IC_RESTART " RESTART ROM",IC_EXPORT " EXPORT SAVE"
        };
        s_list_sep=TG_OPT_QUIT;
        int r=run_list(IC_QUICK " QUICK MENU",items,sizeof items/sizeof items[0],at);
        s_list_sep=-1;
        if (r<=TG_OPT_RESUME) return false;
        at=r;
        switch (r) {
        case TG_OPT_LIGHT: brightness_edit(); break;
        case TG_OPT_VOLUME: sound_edit(); break;
        case TG_OPT_PICTURE: dc_display_menu(); break;
        case TG_OPT_SHELL: border_menu(); break;
        case TG_OPT_GAME: game_menu(); break;
        case TG_OPT_EZ: if (tgz_ez_menu()) return false; break;
        case TG_OPT_SHOT:
            if (dc_sb_possible()) {
                if (!dc_sb_on) touch_enable(true);
                dc_sb_on=true;
                s_shotbar_state=0;
                dc_sb_until=0;
            } else { s_shot_at=esp_timer_get_time()+3000000; s_shot_show=0; }
            return false;
        case TG_OPT_QUIT: return true;
        case TG_OPT_OFF: {
            const char *ask[]={"GO BACK","SAVE & POWER OFF"};
            if (run_list("POWER OFF?",ask,2,0)==1) { *power=true; return true; }
            break;
        }
        case TG_OPT_REBOOT: {
            const char *ask[]={"GO BACK","RESTART ROM"};
            if (run_list("RESTART ROM?",ask,2,0)==1) {
                if (!tgz_save(s_game_file,tg.core,tg.scratch)) { show_error("SAVE FAILED","CHECK SD CARD"); break; }
                tgz_thumbnail(s_game_file,tg.core);
                tgz_restart();
                return false;
            }
            break;
        }
        case TG_OPT_EXPORT:
            if (tgz_export(s_game_file,tg.core,tg.scratch))
                tool_msg(IC_EXPORT " EXPORT SAVE","SAVE COPIED TO SD CARD IN EXPORTS.",NULL);
            else show_error("EXPORT FAILED","CHECK SD CARD");
            break;
        }
    }
    return true;
}

static const char *tgz_load(const char *file)
{
    char path[RF_PATH_MAX];
    rom_path(path,sizeof path,file);
    struct stat st;
    if (stat(path,&st) || st.st_size!=TGZ_ROM_BYTES) return "CHECK 4 MB ROM";
    tg.core = heap_caps_calloc(1,sizeof(Tgz),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    tg.scratch = heap_caps_malloc(sizeof(TgzState),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    tg.mail = heap_caps_malloc(sizeof tg.core->s.fb,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    tg.pending = heap_caps_malloc(sizeof tg.core->s.fb,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    tg.last = heap_caps_malloc(sizeof tg.core->s.fb,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if (!tg.core || !tg.scratch || !tg.mail || !tg.pending || !tg.last) return "LOW MEMORY";
    FILE *f = fopen(path,"rb");
    if (!f) return "CHECK SD CARD";
    uint32_t crc = 0;
    const uint8_t *pages[64];
    for (unsigned i=0;i<64;i++) {
        uint8_t *p = heap_caps_malloc(65536,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        if (!p) { fclose(f); return "LOW MEMORY"; }
        pages[i] = tg.core->rom[i] = p;
        if (fread(p,1,65536,f)!=65536) { fclose(f); return "ROM READ ERROR"; }
        crc = cls_crc32_add(crc,p,65536);
        draw_loading((i+1)*100/64);
    }
    fclose(f);
    if (crc != TGZ_ROM_CRC) return "CHECK EN ROM";
    tgz_reset(tg.core,pages);
    if (!tgz_restore(file,tg.core)) return "BAD SAVE - KEPT";
    if (tg.core->s.press && tg.core->s.wait) tg.wake = 1;
    tgz_start_core();
    /* Optional immutable copy for autosaves. Allocate only after every
     * required cartridge page, so low memory can use parked saves. */
    tg.snapshot=heap_caps_malloc(sizeof(Tgz),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    /* An R17 checkpoint can resume on an already static item page. */
    if (tg.core->s.lit) tgz_present(tg.core->s.fb);
    return NULL;
}

static void tgz_free(void)
{
    if (tg.core) for (unsigned i=0;i<64;i++) free((void *)tg.core->rom[i]);
    free(tg.core); free(tg.snapshot); free(tg.scratch); free(tg.mail); free(tg.pending); free(tg.last);
    tg = (TgzHost){0};
}

static void tgz_ui_end(void)
{
    if (dc_sb_on) { dc_sb_on=false; touch_enable(false); }
    tgz_view=NULL;
    s_tgz_ui=false;
    s_shot_at=s_shot_show=0;
    s_shot_ok=false;
    s_time_warp=1;
    s_clk_resync=false;
    s_audio_mode=CL_AUDIO_ORIGINAL;
    skin_shell_free();
    free(dc_extra); dc_extra=NULL;
    free(dc_lut); dc_lut=NULL;
}

/* A C press that belongs to a game never becomes a host gesture,
 * even if the result screen disappears before the user lets go.
 * "combo" keeps dc_game_keys in direct mode through that release. */
static uint8_t tgz_buttons(DcHostKeys *host,uint8_t raw,bool playing,int64_t now)
{
    if (playing) {
        *host=(DcHostKeys){.held=(raw&4)!=0,.combo=true};
        return raw;
    }
    return dc_game_keys(host,raw,now);
}

static void tgz_session(const char *file)
{
    rom_display_name(file,s_loading_name,sizeof s_loading_name);
    tg_put(&tgz_levels,0);
    tgz_saved_group=0;
    load_pet_prepare(file);
    loading_begin();
    loading_step(0,100);
    skin_shell_prepare(file,1);
    const char *error = tgz_load(file);
    loading_finish();
    if (error) { skin_shell_free(); tgz_free(); show_error("TAMAGEZI",error); return; }
    dc_release_keys();
    snprintf(s_game_file,sizeof s_game_file,"%s",file);
    s_low_exit = s_lcd_off_shown = false;
    s_btn_mask = 0;
    nest_key_until = 0;
    s_game_hz=0;
    s_time_warp=1;
    s_shot_at=s_shot_show=0;
    dc_sb_on=false;
    s_shotbar_state=0;
    dc_sb_until=0;
    s_food.n=0;
    s_tgz_ui=true;
    tgz_view=NULL;
    s_shell_rom_col=0xe63a;
    shell_load(file);
    tgz_display_load();
    tone_reset();
    tg_put(&tgz_tail,tg_get(&tgz_head));
    memset(&tgz_writer,0,sizeof tgz_writer);
    tgz_writer.w=tg_get(&tgz_head);
    tg_put(&tgz_streaming,0);
    tg_put(&tgz_drops,0);
    tg_put(&tgz_underruns,0);
    tg_put(&tgz_generation,tg_get(&tgz_generation)+1);
    tg_put(&tgz_dark,0);
    tg_put(&tgz_active,1);
    s_emu_running = s_emu_task_alive = true;
    if (!emu_task_create(tgz_worker,"tamagezi",6144)) {
        s_emu_running = s_emu_task_alive = false;
        tg_put(&tgz_active,0);
        tgz_ui_end();
        tgz_free();
        show_error("TAMAGEZI","LOW MEMORY");
        return;
    }
    dc_extra=NULL;
#if !CONFIG_TAMANEST_BOARD_LCD154
    dc_extra=game_second_strip();
#endif
    play_add(file,1);
    esp_lv_adapter_set_dummy_draw(s_disp,true);
    MENU_BAND(false);  // Direct panel mode. Return the launcher DMA band to the system.
    pm_hold(s_pm_ui,false);
    DcHostKeys host = {0};
    bool quit = false, force = true, power = false;
    bool sync_due=s_clock_sync;
    int64_t retry_after=0;
    int64_t status_at=esp_timer_get_time();
    int64_t low = 0, next_nap = 0, save_at = esp_timer_get_time()+60000000;
    while (!quit && tg_get(&tg.state)!=TG_DONE) {
        keys_poll();
        int64_t now = esp_timer_get_time();
        uint8_t keys = tgz_buttons(&host,nest_input(now),tg_get(&tg.playing),now);
        if (keys && !s_btn_mask && s_lcd_off_shown) {
            tg_put(&tgz_dark,0);
            if (s_audio_task_h) xTaskNotifyGive(s_audio_task_h);
        }
        if (keys!=s_btn_mask) {
            s_btn_mask=keys;
            if (s_emu_task_h) xTaskNotifyGive(s_emu_task_h);
        }
        if (tg_get(&tg.radio)) {
            if (dc_extra) { free(dc_extra); dc_extra=NULL; }
            tg_put(&tg.loan,1);
        } else if (tg_get(&tg.loan)) {
            tg_put(&tg.loan,0);
#if !CONFIG_TAMANEST_BOARD_LCD154
            dc_extra=game_second_strip();
#endif
        }
        tgz_screen(&force);
        bool changed=battery_update();
        if (!force && !s_lcd_off_shown) {
            dc_overlay(now,changed);
            tgz_bars();
        }
        dc_sb_update(now);
        if (now-status_at>=10000000) {
            if (!s_lcd_off_shown && nest_usb_online())
                ESP_LOGI(TAG,"[TAMAGEZI] frames=%u transfers=%u in %lld ms max_draw=%u us "
                         "pcm_under=%u pcm_drop=%u late=%u max_deferred_ms=%u",
                         tg.updates,tg.transfers,(long long)((now-status_at)/1000),tg.max_draw,
                         tg_get(&tgz_underruns),tg_get(&tgz_drops),tg_get(&tg.late),tg_get(&tg.max_late));
            tg.updates=tg.transfers=tg.max_draw=0;
            status_at=now;
        }
        if (s_bat_pct>8 || s_bat_chg) s_low_ack = false;
        if (s_bat_pct>=0 && s_bat_pct<=LOW_BAT_PCT && !s_bat_chg && !s_low_ack) {
            if (!low) low = now;
            if (now-low>=15000000) s_low_exit = true;
        } else low = 0;
        bool menu = host.held && !host.combo && now-host.start>=MENU_HOLD_MS*1000LL;
        bool leave = s_low_exit || s_power_req || (menu && host.second);
        bool anchor=sync_due && !s_lcd_off_shown && now>=retry_after && tg_get(&tgz_levels);
        if (menu || leave || ((!tg_get(&tg.radio)) && (now>=save_at || anchor))) {
            if (!tgz_pause()) break;
            /* The worker can cross into a game during the last UI poll.
             * Recheck after it parks, including the double-C shortcut. */
            if (menu && (tgz_minigame(tg.core) || tg_get(&tg.radio))) {
                s_btn_mask=tgz_buttons(&host,nest_input(esp_timer_get_time()),true,now);
                menu=false;
                leave=s_low_exit || s_power_req;
            }
            bool paused_menu = menu || leave;
            if (paused_menu) {
                s_btn_mask = 0;
                s_vlcd_direct = true;
                pm_hold(s_pm_ui,true);
                tgz_wake_panel();
                if (dc_sb_on) dc_sb_close("menu");
                if (!leave) leave = tgz_menu(&power);
                dc_release_keys();
                host = (DcHostKeys){0};
                force = true;
            }
            sync_due=!tgz_sync();
            if (sync_due) retry_after=now+250000;
            s_clk_resync=false;
            if (leave || (now>=save_at && !tg_get(&tg.radio))) {
                /* Copy while parked, then return core 1 to audio and CPU
                 * work before starting any blocking SD reads or writes.
                 * Explicit saves and shutdown keep the worker parked. */
                bool live=!paused_menu && tg.snapshot;
                Tgz *source=tg.core;
                if (live) {
                    memcpy(tg.snapshot,tg.core,sizeof *tg.core);
                    source=tg.snapshot;
                    tgz_continue(true);
                }
                bool ok = tgz_save(file,source,tg.scratch);
                save_at = esp_timer_get_time()+60000000;
                if (ok) tgz_thumbnail(file,source);
                if (live && ok) continue;
                if (!ok) {
                    if (live && !tgz_pause()) break;
                    s_vlcd_direct = true;
                    pm_hold(s_pm_ui,true);
                    tgz_wake_panel();
                    paused_menu = force = true;
                    power = false;
                    if (s_low_exit || s_power_req) {
                        ESP_LOGE(TAG,"[TAMAGEZI] emergency save failed");
                    } else {
                        const char *ask[] = { "GO BACK", "RETRY SAVE", "EXIT WITHOUT SAVE" };
                        int choice;
                        do {
                            choice = run_list("SAVE FAILED",ask,3,0);
                        } while (choice==1 && !tgz_save(file,tg.core,tg.scratch));
                        if (choice==1) tgz_thumbnail(file,tg.core);
                        leave = choice==2 || (leave && choice==1);
                    }
                }
            }
            if (paused_menu) {
                s_vlcd_direct = false;
                pm_hold(s_pm_ui,false);
                if (!leave && tg.core->s.lit) {
                    /* Prefer a completed window to a half-drawn guest frame. */
                    if (tg.ready) tg_put(&tg.frame,0);
                    else if (!tg_get(&tg.frame)) tgz_present(tgz_view?tgz_view:tg.core->s.fb);
                    tg.next_frame=0;
                    tgz_publish(esp_timer_get_time());
                }
            }
            if (leave) { quit = true; break; }
            tgz_continue(!paused_menu);
        }
        if (s_lcd_off_shown && now>=next_nap && !keys && !host.held && !tg_get(&tg.radio) &&
            tg_get(&tg.waiting) && (!s_audio_task_h || !s_spk_dev || !s_sound ||
            tg_get(&tgz_head)==tg_get(&tgz_tail)) &&
            nest_on_battery() && !nest_key_down()) {
            tgz_nap();
            next_nap = esp_timer_get_time()+50000;
        }
        vTaskDelay(pdMS_TO_TICKS(s_lcd_off_shown ? 10 : 3));
    }
    tg_put(&tg.command,TG_STOP);
    while (tg_get(&tg.state)!=TG_DONE) vTaskDelay(1);
    pm_hold(s_pm_ui,true);
    tg_put(&tgz_active,0);
    s_emu_running = false;
    s_btn_mask = 0;
    nest_key_until = 0;
    tgz_wake_panel();
    esp_lv_adapter_set_dummy_draw(s_disp,false);
    if (tg.core->fault) {
        ESP_LOGE(TAG,"[TAMAGEZI] fault %d at %02x:%04x",tg.core->fault,
                 tg.core->s.ram[0x32],tg.core->s.pc);
        show_error("TAMAGEZI STOPPED","SAVE KEPT");
    }
    tgz_ui_end();
    tgz_free();
    s_ui_poke = esp_timer_get_time();
    if (s_low_exit) low_battery_screen();
    if (power) s_power_req = true;
}
