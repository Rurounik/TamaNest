// Digivice Color Evolution, on the two Waveshare displays. Only the worker
// touches the cartridge while running. The UI owns it at a parked boundary.
/* Keep the dedicated USB monitor available on the smaller WARN build.
 * These diagnostics are snapshots at startup or pause, never per pixel. */
#define DV_USB(fmt, ...) do { if (nest_usb_online()) printf(fmt "\n", ##__VA_ARGS__); } while (0)
#include "digivice_input.h"
#include "digivice_meter.h"
#include "digivice_damage.h"
#include "digivice_motion.h"
#include "digivice_handoff.h"
#include "digivice_pcm.h"
#include "digivice_smooth.h"
static inline void dv_strip_input(void);
#include "digivice_smooth.inc"
#include "digivice_panel.inc"

typedef struct {
    Digivice *core;
    Nano *nano;  // alternate 128x128 guest, no mask, motion or interpolation
    void (*poll_keys)(void);   // Nano, UI task only during a frame
    const char *title;
    uint16_t *mail;
    unsigned command, state, frame, keys, taps, off, error;
    bool walk,sensor_failed,refresh,square,ark,restarted;
    bool mail_pad,shown_pad;
    DvBands bands;
    unsigned nbands,posted_frames,panel_peak;
    uint64_t panel_sum;
    DvTween *build,*play,*compose_target;
    unsigned handed,worker_draws,draw_peak,joins;
    uint64_t draw_sum,join_sum;
    int64_t queued_at;
    unsigned latency_peak;
    uint64_t latency_sum;
    bool animate,retry,wake_dark;
    unsigned phase,shown,extra;
    unsigned late,slow_pose,cooldown,redraws;
    int64_t last_change,redraw_after;
    int64_t posted,started;
    int16_t xyz[2][DV_FIFO][3];
    unsigned produced,consumed;
    // SPSC mailbox. The producer never overwrites an unread vector.
    unsigned request,ready;
    int16_t vector[3];
    uint32_t sampled_at;
} DvHost;
static DvHost dvh;

// Two bounded buffers, owned alternately by the UI and the worker.
// Allocate only with the worker parked. A low-memory board stays native.
static bool dv_buffers(bool on)
{
    dvh.phase=0;
    if(on && !dvh.build) {
        dvh.build=heap_caps_malloc(sizeof(DvTween),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        dvh.play=heap_caps_malloc(sizeof(DvTween),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        if(!dvh.build || !dvh.play)on=false;
        else {
            memset(dvh.build->tiles,0,sizeof dvh.build->tiles);
            memset(dvh.play->tiles,0,sizeof dvh.play->tiles);
        }
    }
    if(!on) {
        free(dvh.build);free(dvh.play);
        dvh.build=dvh.play=NULL;
    }
    return on;
}
static int64_t dv_deadline(void)
{
    return dvh.started+(dvh.phase==2?16667:33333);
}

static inline void dv_notify_ui(void)
{
    if(!s_ui_task_h)return;
#if !CONFIG_TAMANEST_BOARD_LCD154
    // A post can land between ulTaskNotifyTake and the next draw, or
    // immediately before parking for a menu. Keep the adapter's colour
    // completion bit clear. The UI takes and clears all bits at once.
    xTaskNotify(s_ui_task_h,1u<<16,eSetBits);
#else
    xTaskNotifyGive(s_ui_task_h);
#endif
}

// The owner of a completed canvas also builds the mailbox. This step
// must finish before the UI can present any part of the new picture.
static bool dv_capture_mail(DvTween *target,bool whole)
{
    const DvBounds *bounds=whole || dvh.refresh?NULL:dv_bounds(dvh.core);
    // R43 row pairs on both displays. A single plan for the whole picture.
    dvh.nbands=dv_capture(dvh.mail,dv_display(dvh.core),&dvh.bands,bounds);
    if(!dvh.refresh && !dvh.nbands)return false;
    dvh.mail_pad=dv_battle_pad(dvh.core);
    dvh.animate=target && target->count && dvh.nbands;
    if(dvh.animate && target->selector) {
        // A projected selector uses different damage coordinates. Preserve
        // the exact scaled final frame and re-map the swept rows before handoff.
        memcpy(target->end,dvh.mail,sizeof target->end);
        dv_project_rows(target);
    }
    dvh.posted=esp_timer_get_time();
    return true;
}

static void dv_publish(DvTween *target,bool whole)
{
    if(!dv_capture_mail(target,whole))return;
    tg_put(&dvh.frame,DV_MAIL_READY);
    dv_notify_ui();
}

static bool dv_claim_draw(bool ui)
{
    if(!dv_claim_mail(&dvh.frame))return false;
    int64_t start=esp_timer_get_time();
    dv_compose_staged(dvh.core);
    bool post=dv_capture_mail(dvh.compose_target,false);
    if(ui) {
        const int64_t end=esp_timer_get_time();
        unsigned draw=(unsigned)(end-start),age=(unsigned)(end-dvh.queued_at);
        dvh.draw_sum+=draw;
        if(draw>dvh.draw_peak)dvh.draw_peak=draw;
        dvh.latency_sum+=age;
        if(age>dvh.latency_peak)dvh.latency_peak=age;
        ++dvh.handed;
    } else ++dvh.worker_draws;
    tg_put(&dvh.frame,post?DV_MAIL_READY:DV_MAIL_FREE);
    if(!ui && post)dv_notify_ui();
    return true;
}

// CPU1 only. Never block on a parked UI, panel DMA, SPI, or a task
// notification shared with audio. CPU0 can only run resident operations
// before it releases DRAWING. While it works, yield to other tasks.
static void dv_join_draw(void)
{
    if(tg_get(&dvh.frame)==DV_MAIL_QUEUED && dv_claim_draw(false))return;
    if(tg_get(&dvh.frame)!=DV_MAIL_DRAWING)return;
    int64_t start=esp_timer_get_time();
    do vTaskDelay(1);while(tg_get(&dvh.frame)==DV_MAIL_DRAWING);
    dvh.join_sum+=(unsigned)(esp_timer_get_time()-start);
    ++dvh.joins;
}

// A failed wake can be recovered either by the worker's next full
// post or by a synchronous redraw after leaving the quick menu. Never
// restore the backlight between sleep-out and display-on.
static void dv_finish_wake(void)
{
    if(!dvh.wake_dark || dvh.refresh || s_lcd_off_shown)return;
    bsp_display_brightness_set(s_brightness);
    dvh.wake_dark=false;
}

static void dv_screen_tick(int64_t now)
{
    const DcRegion full={0,0,DV_SIDE,DV_SIDE};
    DcRegion rects[DV_WINDOWS];
    unsigned state=tg_get(&dvh.frame);
    if(state==DV_MAIL_QUEUED) {
        dv_claim_draw(true);
        now=esp_timer_get_time();
        state=tg_get(&dvh.frame);
    }
    if(state==DV_MAIL_DRAWING || state==DV_MAIL_QUEUED)return;
    if(state==DV_MAIL_READY) {
        // A new guest frame always takes priority, even on a slow panel.
        DvTween *prev=dvh.phase?dvh.play:NULL;
        DvTween *m=dvh.animate?dvh.build:NULL;
        const bool redraw=dvh.refresh || dvh.retry;
        DcRegion windows[DV_WINDOWS];
        const DcRegion *list=windows;
        unsigned n=!redraw?dv_group_ark(&dvh.bands,dvh.nbands,windows):
                           dv_group(&dvh.bands,dvh.nbands,windows);
        if(redraw) {++dvh.redraws;list=&full;n=1;}
        else if(m || prev) {
            n=dv_windows(rects,m,prev,windows,n);
            list=rects;
        }
        dvh.phase=0;
        dvh.retry=false;
        bool ok=false;
        // A one-pixel move at 1x has no intermediate pixel. At 2x the
        // two rounded poses coincide. Don't spend a transfer on a duplicate.
        int travel=0;
        if(m && dc_zoom<3)for(unsigned i=0;i<m->count;i++) {
            const DvPart *a=m->parts+i;
            if(abs(a->dx)>travel)travel=abs(a->dx);
            if(abs(a->dy)>travel)travel=abs(a->dy);
        }
        int span=dc_zoom>=3?dc_zoom:travel*dc_zoom;
        // Never start an intermediate after its slot. If a previous
        // composite occupied a whole interval, leave time for controls,
        // IMU reads and the next complete frame before trying again.
        const bool cooling=dvh.cooldown!=0;
        if(cooling)--dvh.cooldown;
        if(m && (cooling || now-dvh.posted>=16000))++dvh.late;
        // A large interpolated area can outlast a whole presentation slot.
        // The complete mailbox is still available even if a pose is skipped.
        unsigned area=0;
        if(m)for(unsigned i=0;i<n;i++)area+=dc_area(list[i]);
        // Price the larger viewport by the number of transmitted pixels.
        unsigned limit=dc_zoom==4?DV_SIDE*DV_SIDE*9/32:DV_SIDE*DV_SIDE/2;
        if(m && span>1 && !redraw && !cooling && area<=limit && now-dvh.posted<16000) {
            int64_t pose_at=esp_timer_get_time();
            ok=dv_send_pose(m,1,list,n);
            if(ok) {
                dvh.build=dvh.play;
                dvh.play=m;
                dvh.started=dvh.posted;
                int64_t cost=esp_timer_get_time()-pose_at;
                bool slow=cost>=15000;
                if(slow) {
                    ++dvh.slow_pose;
                    if(cost>=24000)dvh.cooldown=6;
                }
                dvh.phase=slow || (dc_zoom==2 && span==2)?3:2;
            } else {list=&full;n=1;}
        }
        if(!ok) {
            const ColourFrame frame={dvh.mail,DV_SIDE,DV_SIDE,DV_SIDE};
            ok=dv_flush(&frame,list,n);
        }
        dvh.refresh=!ok;
        if(!ok)dvh.redraw_after=esp_timer_get_time()+50000;
        if(ok) {
            dv_finish_wake();
            dvh.shown_pad=dvh.mail_pad;
            dvh.shown++;
            dvh.last_change=now;
        }
        unsigned elapsed=(unsigned)(esp_timer_get_time()-now);
        ++dvh.posted_frames;
        dvh.panel_sum+=elapsed;
        if(elapsed>dvh.panel_peak)dvh.panel_peak=elapsed;
        // Even a retry must finish before the next frame can reuse mail.
        tg_put(&dvh.frame,0);
        return;
    }
    if(!dvh.phase || now<dv_deadline())return;
    unsigned n=dv_windows(rects,dvh.play,NULL,NULL,0);
    if(now-dvh.started>=26000)dvh.phase=3;
    // A new publication after we checked the timer wins. Leave play
    // intact so the next update can include this pose's dirty rows.
    if(tg_get(&dvh.frame))return;
    if(dvh.retry) {rects[0]=full;n=1;}
    // The final phase is already available in native format. This also
    // gives a failed transfer the standard single-buffer recovery path.
    const ColourFrame end={dvh.play->end,DV_SIDE,DV_SIDE,DV_SIDE};
    int64_t pose_at=esp_timer_get_time();
    if(dvh.phase==3?dv_flush(&end,rects,n):dv_send_pose(dvh.play,2,rects,n)) {
        ++dvh.shown;
        ++dvh.extra;
        dvh.retry=false;
        if(dvh.phase==2 && esp_timer_get_time()-pose_at>=16000) {
            ++dvh.slow_pose;
            dvh.cooldown=6;
        }
        dvh.phase=dvh.phase==2?3:0;
    } else {
        // Retry the exact end position, never an expired intermediate.
        dvh.retry=true;
        dvh.phase=3;
        dvh.started=now;
    }
}


typedef struct {
    int64_t due;
    unsigned count,errors;
    bool on,tail,direct;
} DvSampler;
// UI task only. Synchronous fill callbacks finish before an input stop.
static DvSampler *dv_active_sensor;

// Only the UI touches I2C. Keep the walking FIFO and the battle
// data-ready stream separate. Neither requires a second sensor task.
// At a menu or standby boundary the worker has parked, so discard any
// incomplete gesture and start with fresh samples on resume.
static void dv_sensor_start(DvSampler *s)
{
    *s=(DvSampler){0};
    dv_active_sensor=s;
    s->on=dvh.walk && motion_on();
    dvh.sensor_failed=dvh.walk && !s->on;
    s->due=esp_timer_get_time()+60000;
}
static void dv_sensor_stop(DvSampler *s)
{
    dv_active_sensor=NULL;
    if(s->on)motion_off();
    s->on=false;
    tg_put(&dvh.ready,0);
    tg_put(&dvh.consumed,tg_get(&dvh.produced));
}
static void dv_sensor_tick(DvSampler *s,int64_t now)
{
    const bool direct=tg_get(&dvh.request)!=0;
    if(direct!=s->direct) {
        s->direct=direct;
        s->count=s->errors=0;
        s->tail=false;
        // STEP COUNTER controls walking. A requested battle input
        // can temporarily use the IMU even with walking turned off.
        if(direct && !s->on) {
            s->on=motion_on();
            dvh.sensor_failed=!s->on;
            s->due=now+60000;
        } else {
            if(!direct && !dvh.walk && s->on) {
                motion_off();s->on=false;
            }
            if(s->due>now+20000)return;
            s->due=now;
        }
    }
    if(!s->on || now<s->due)return;
    if(now-s->due>=100000)s->count=0;
    unsigned period=direct?10000:20000;
    if(direct && tg_get(&dvh.ready))return;
    const unsigned w=tg_get(&dvh.produced);
    if(!direct && w-tg_get(&dvh.consumed)>=2)return;
    s->due+=period;
    // Never catch up by reading a second time before the next physical
    // conversion. The board samples at about 125 Hz.
    if(s->due<=now || (direct && s->due-now<8000))s->due=now+period;
    int16_t (*xyz)[3]=dvh.xyz[w&1];
    if(!motion_sample(direct?dvh.vector:xyz[s->count])) {
        s->count=0;
        if(++s->errors>=5) {
            motion_off();s->on=false;dvh.sensor_failed=true;
        }
        return;
    }
    s->errors=0;
    if(direct) {
        dvh.sampled_at=(uint32_t)now;
        tg_put(&dvh.ready,1);
    } else if(++s->count==DV_FIFO) {
        s->count=0;
        if(dv_moving(xyz,&s->tail))tg_put(&dvh.produced,w+1);
    }
}

// A full panel update can span several data-ready deadlines. The UI
// already owns both the strip producer and the IMU. Check the same clock
// and mailbox between transfers without touching the ROM or duplicating
// a vector. No sensor I/O from the DMA interrupt or emulation core.
static inline void dv_strip_input(void)
{
    if(dvh.poll_keys)dvh.poll_keys();
    DvSampler *s=dv_active_sensor;
    if(s && dvh.ark && tg_get(&dvh.request) && !tg_get(&dvh.ready))
        dv_sensor_tick(s,esp_timer_get_time());
}

static inline void dv_shake_request(bool active,unsigned *clashes)
{
    if(active!=(tg_get(&dvh.request)!=0)) {
        tg_put(&dvh.request,active);
        if(active)++*clashes;
    }
}

static void dv_worker(void *unused)
{
    (void)unused;
    int64_t last=esp_timer_get_time(), yield_at=last+18000;
    unsigned fraction=0,splits=0,peak_due=0,drain=0,expired_waits=0;
    int64_t motion_at=0;
    unsigned delivered=0,stale=0,clashes=0;
    DcWire wire={0};
    bool reading=false,skipped=false;
    int64_t since=last;
    unsigned frames=0,batches=0,busy=0,max_gap=0;
    uint64_t render_sum=0;
    unsigned render_peak=0;
    // Service time from one completed frame to the next, excluding sleeps.
    // The first frame includes cartridge initialization and is counted apart.
    uint64_t work_total=0;
    unsigned work_frame=0,work_peak=0,work_over=0;
    // Count consecutive selector frames only, without timing the trip
    // into the menu, the trip back out, or the pause between sessions.
    bool last_selector=false;
    unsigned selector_gaps=0,selector_peak=0,selector_overdue=0,selector_late=0,selector_over=0;
    uint64_t selector_time=0,selector_work=0;
    DvTiming baseline=dv_timing(dvh.core);
    int64_t previous=0;
    DvCadence cadence={0};
    DvPcm pcm={0};
    unsigned under=tg_get(&tgz_underruns),drops=tg_get(&tgz_drops);
    const DcGuest guest={.dv=dvh.core};
    pm_hold(s_pm_emu,true);
    dv_meter_worker();
    while (tg_get(&dvh.command)!=TG_STOP) {
        // Finish a FIFO read before saving. A partially consumed host
        // sample buffer is intentionally absent from the R27 save format.
        if ((reading || dv_shake_pending(dvh.core)) && tg_get(&dvh.command)==TG_PAUSE && esp_timer_get_time()-motion_at>1500000) {
            // A stuck guest must never strand the UI in its park loop or
            // overwrite a good checkpoint with a partial sensor interrupt.
            tg_put(&dvh.error,2);
            break;
        }
        // A pause may arrive between the object upload and its palette
        // poll. Let the guest finish that pair, with normal IRQ and sound
        // service. Keep parking bounded even for an unknown cartridge.
        bool parking=tg_get(&dvh.command)==TG_PAUSE;
        if(!parking)drain=0;
        if (!reading && !dv_shake_pending(dvh.core) && parking &&
            (!dv_video_pending(dvh.core) || tg_get(&dvh.off) || drain++>=8)) {
            dv_join_video(dvh.core);
            // Draining a deliberately parked producer is a normal end.
            tg_put(&tgz_streaming,0);
            const bool linked=wire.service!=0;
            dc_radio_abort(&wire);
            if(linked)dv_radio_memory(dvh.core,false);
            // No display acknowledgement is required to park. An outstanding
            // post is self-contained and the UI can present or discard it.
            DvSamples cpu0=dv_meter_take(0),cpu1=dv_meter_take(1);
            // One USB diagnostic per pause. No SD writes or per-frame logging.
            int64_t elapsed=esp_timer_get_time()-since;
            if(elapsed>=1000000) {
                char load0[16],load1[16];
                dv_meter_text(load0,cpu0);
                dv_meter_text(load1,cpu1);
#if CONFIG_TAMANEST_BOARD_LCD154
                DV_USB("[DIGIVICE] R78 model %s, LCD154",dvh.title);
#else
                DV_USB("[DIGIVICE] R78 model %s, AMOLED216",dvh.title);
#endif
                if(previous && cadence.block_count && nest_usb_online()) {
                    // The PC anchors markers to this pause. Leave incomplete
                    // blocks out of FPS counts, but include them in the age.
                    uint64_t age=(uint64_t)(esp_timer_get_time()-previous)+dv_tail(&cadence);
                    DV_USB("[DIGIVICE] R78 blocks age %u us count %u",
                        (unsigned)(age>UINT32_MAX?UINT32_MAX:age),(unsigned)cadence.block_count);
                    for(unsigned j=0;j<cadence.block_count;j+=6)
                        DV_USB("[DIGIVICE] R78 blocks %u us %u %u %u %u %u %u",j,
                            dv_block(&cadence,j),dv_block(&cadence,j+1),dv_block(&cadence,j+2),
                            dv_block(&cadence,j+3),dv_block(&cadence,j+4),dv_block(&cadence,j+5));
                }
                DV_USB("[DIGIVICE] R78 video %s zoom %d shape %s fx %d LCD %d sat %d rows R78",
                    dvh.build?"Smooth":"Native",dc_zoom,dvh.square?"Square":"Round",dc_effect,(int)dc_lcd,dc_sat);
                DV_USB("[DIGIVICE] R78 CPU0 %s CPU1 %s (estimated, %u/%u task samples)",
                         load0,load1,(unsigned)(cpu0.busy+cpu0.idle),(unsigned)(cpu1.busy+cpu1.idle));
#if defined(ESP_PLATFORM) && INCLUDE_uxTaskGetStackHighWaterMark
                DV_USB("[DIGIVICE] R78 stack free minimum UI %u, worker %u",
                         (unsigned)uxTaskGetStackHighWaterMark(s_ui_task_h),
                         (unsigned)uxTaskGetStackHighWaterMark(NULL));
#endif
                DvStats stats=dv_stats(dvh.core);
                (void)stats;
                DV_USB("[DIGIVICE] cache %u KiB, total page reads %u, sprite hits %u, decodes %u, voice %u, music %u",
                         stats.cache_kib,stats.page_reads,stats.hits,stats.misses,stats.voice,stats.music);
                DV_USB("[DIGIVICE] DMA staging %u KiB, total page IO %u ms, slowest %u us",
                         stats.dma_kib,stats.io_ms,stats.io_peak_us);
                DV_USB("[DIGIVICE] R78 worker peak %u us, %u splits, total DAC gaps (samples) voice %u music %u",
                         peak_due,splits,stats.stream_gap[0],stats.stream_gap[1]);
                DV_USB("[DIGIVICE] R78 total DAC samples recovered %u",stats.recovered);
                DV_USB("[DIGIVICE] R78 waits already due %u",expired_waits);
                DV_USB("[DIGIVICE] R78 SD ahead %u pages peak %u us",stats.warm_count,stats.warm_peak);
                {
                    const DvTiming t=dv_timing(dvh.core);
                    DV_USB("[DIGIVICE] R78 internal workspace %u",dv_fast_memory(dvh.core)?1u:0u);
                    DV_USB("[DIGIVICE] R78 periods %u late %u recovered ticks %u turns %u capped %u",
                        t.periods-baseline.periods,t.overruns-baseline.overruns,
                        t.repaid_ticks-baseline.repaid_ticks,t.turns-baseline.turns,t.limited-baseline.limited);
                    if(selector_gaps)DV_USB("[DIGIVICE] R78 selector %u gaps avg %u us peak %u us late50 %u late55 %u work %u us over50 %u",
                        selector_gaps,(unsigned)(selector_time/selector_gaps),selector_peak,selector_overdue,selector_late,
                        (unsigned)(selector_work/selector_gaps),selector_over);
                    if(frames>1)DV_USB("[DIGIVICE] R78 core work avg %u us peak %u us over50 %u of %u",
                        (unsigned)(work_total/(frames-1)),work_peak,work_over,frames-1);
                }
                DV_USB("[DIGIVICE] R78 PCM joins %u, restored silence %u samples",pcm.joins,pcm.restored);
                DV_USB("[DIGIVICE] R78 late poses %u, slow poses %u, full retries %u",
                         dvh.late,dvh.slow_pose,dvh.redraws);
                if(frames) {
                    DV_USB("[DIGIVICE] R78 CPU1 compose avg %u us, peak %u us over %u frames (includes tile reads)",
                             (unsigned)(render_sum/frames),render_peak,frames);
                }
                if(frames>1) {
                    unsigned rate=dv_cadence_milli(&cadence,frames-1);
                    DV_USB("[DIGIVICE] R78 ROM cadence %u.%03u fps over %u gaps, <=50000us %u",
                             rate/1000,rate%1000,frames-1,cadence.within_frame);
                    DV_USB("[DIGIVICE] R78 ROM gaps us <=55000 %u <=75000 %u <=100000 %u over %u",
                             cadence.bins[0],cadence.bins[1],cadence.bins[2],cadence.bins[3]);
                    DV_USB("[DIGIVICE] R78 above 55ms: SD only %u, motion only %u, both %u, neither %u",
                             cadence.sd,cadence.motion,cadence.both,cadence.bins[1]+cadence.bins[2]+cadence.bins[3]-
                             cadence.sd-cadence.motion-cadence.both);
                    DV_USB("[DIGIVICE] R78 longest gap %u us, compose %u us, page IO %u ms, motion %u",
                             cadence.peak_gap,cadence.peak_render,cadence.peak_io,cadence.peak_motion);
                    if(cadence.spans)DV_USB("[DIGIVICE] R78 20-frame spans <=1000ms %u, next 50ms %u, over %u, worst %llu us",
                             cadence.on_time,cadence.near_target,cadence.spans-cadence.on_time-cadence.near_target,
                             (unsigned long long)cadence.worst_us);
                    if(cadence.spans)DV_USB("[DIGIVICE] R78 spans <=1010ms %u, >1250ms %u, longest run >55ms %u gaps",
                             cadence.within_1010,cadence.over_1250,cadence.longest_run);
                }
                DV_USB("[DIGIVICE] R78 CPU0 compose %u frames avg %u us peak %u us, CPU1 assists %u, waits %u total %llu us",
                         dvh.handed,dvh.handed?(unsigned)(dvh.draw_sum/dvh.handed):0,
                         dvh.draw_peak,dvh.worker_draws,dvh.joins,(unsigned long long)dvh.join_sum);
                if(dvh.handed)DV_USB("[DIGIVICE] R78 CPU0 queue to ready avg %u us peak %u us",
                         (unsigned)(dvh.latency_sum/dvh.handed),dvh.latency_peak);
                if(dvh.posted_frames) {
                    DV_USB("[DIGIVICE] R78 CPU0 panel avg %u us, peak %u us in %u posts",
                             (unsigned)(dvh.panel_sum/dvh.posted_frames),dvh.panel_peak,dvh.posted_frames);
                }
                unsigned fps10=(unsigned)((frames*10000000LL+elapsed/2)/elapsed);
                unsigned panel10=(unsigned)((dvh.shown*10000000LL+elapsed/2)/elapsed);
                DV_USB("[DIGIVICE] ROM %u.%u fps, panel %u.%u updates/s (%u extra), %u motion IRQs in %us, max gap %ums, panel busy %u, PCM underruns %u, dropped samples %u",
                         fps10/10,fps10%10,panel10/10,panel10%10,dvh.extra,batches,(unsigned)(elapsed/1000000),
                         (max_gap+500u)/1000u,busy,tg_get(&tgz_underruns)-under,tg_get(&tgz_drops)-drops);
            }
            dvh.shown=dvh.extra=dvh.late=dvh.slow_pose=dvh.redraws=0;
            dvh.panel_sum=dvh.panel_peak=dvh.posted_frames=0;
            dvh.draw_sum=dvh.join_sum=dvh.latency_sum=0;
            dvh.handed=dvh.worker_draws=dvh.draw_peak=dvh.latency_peak=dvh.joins=0;
            pm_hold(s_pm_emu,false);
            if(clashes || delivered || stale) {
                DV_USB("[DIGIVICE] shake windows %u, XYZ IRQs %u, expired %u",clashes,delivered,stale);
                clashes=delivered=stale=0;
            }
            tg_put(&dvh.state,TG_PARKED);
            while (tg_get(&dvh.command)==TG_PAUSE) ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
            if (tg_get(&dvh.command)==TG_STOP) break;
            if(dvh.restarted) {
                fraction=0;skipped=false;dvh.restarted=false;
            }
            drain=0;pcm=(DvPcm){0};
            last=esp_timer_get_time();
            since=last;frames=batches=busy=max_gap=0;previous=0;
            cadence=(DvCadence){0};
            render_sum=0;render_peak=0;expired_waits=splits=peak_due=0;
            work_frame=work_peak=work_over=0;work_total=0;
            last_selector=false;
            selector_gaps=selector_peak=selector_overdue=selector_late=selector_over=0;
            selector_time=selector_work=0;
            dv_resync(dvh.core);baseline=dv_timing(dvh.core);
            under=tg_get(&tgz_underruns);drops=tg_get(&tgz_drops);
            yield_at=last+18000;
            pm_hold(s_pm_emu,true);
            tg_put(&dvh.state,TG_RUN);
        }
        if (tg_get(&dvh.off)) {vTaskDelay(1);continue;}
        int64_t now=esp_timer_get_time();
        dv_meter_poll(0,now);
        // Keep the original 250 ms guest timer limit. Usually the clock
        // advances in one pass. After a slow render or SD read, service
        // each DAC boundary before consuming the next block of PCM.
        if(now-last>250000)last=now-250000;
        const unsigned due=(unsigned)(now-last);
        const unsigned delta=dv_work_us(dvh.core,due);
        const bool catching_up=due-delta>=250;
        if(catching_up)++splits;
        if(due>peak_due)peak_due=due;
        last+=delta;
        unsigned keys=tg_get(&dvh.keys)|__atomic_exchange_n(&dvh.taps,0,__ATOMIC_ACQ_REL);
        keys=dc_wire_keys(&wire,keys,now,DV_OK,DV_BACK);
        DvTween *target=!wire.service && !skipped && !tg_get(&dvh.frame) &&
                        !catching_up && due<16000?dvh.build:NULL;
        if(dvh.ark) {
            const bool active=dv_shake_active(dvh.core) && !wire.service;
            dv_shake_request(active,&clashes);
            // Consume between CPU slices, not at the 20 Hz video edge.
            // If IRQ2 is masked, keep one fresh reading and try again.
            if(tg_get(&dvh.ready)) {
                if(!active || parking || (int32_t)((uint32_t)now-dvh.sampled_at)>30000) {
                    ++stale;tg_put(&dvh.ready,0);
                } else if(dv_shake_sample(dvh.core,dvh.vector)) {
                    motion_at=now;++delivered;tg_put(&dvh.ready,0);
                }
            }
        }
        // Lend CPU0 just one frozen display list with resident sources.
        // Radio, missed displays, and park take the synchronous path.
        bool split=!parking && !wire.service && !skipped && !tg_get(&dvh.frame);
        int r=dv_work_split(dvh.core,delta,keys,target,split?dv_join_draw:NULL);
        work_frame+=(unsigned)(esp_timer_get_time()-now);
        bool staged=r==DV_STAGED;
        // Notify the motion sampler before the UI wakes for this frame.
        if(dvh.ark && (staged || r==DV_FRAME)) {
            bool active=dv_shake_active(dvh.core) && !wire.service;
            dv_shake_request(active,&clashes);
        }
        unsigned frame_reads=0,frame_ms=0;
        if(staged) {
            // Snapshot before publishing. The tile counters belong to
            // the compositor until it finishes the queued frame.
            DvStats counters=dv_stats(dvh.core);
            frame_reads=counters.page_reads;
            frame_ms=counters.io_ms;
            r=DV_FRAME;
            dvh.compose_target=target;
            dvh.queued_at=esp_timer_get_time();
            tg_put(&dvh.frame,DV_MAIL_QUEUED);
            dv_notify_ui();
        }
        if (r==DV_ERROR) {tg_put(&dvh.error,1);break;}
        if (r==DV_OFF) {
            dv_join_video(dvh.core);
            reading=false;
            if(wire.service){dc_radio_abort(&wire);dv_radio_memory(dvh.core,false);}
            tg_put(&dvh.off,1);continue;
        }
        const DmcPins pins=dv_link_pins(dvh.core,wire.service!=0);
        const bool linked=wire.service!=0;
        if(!linked && pins.service)dv_radio_memory(dvh.core,true);
        dc_radio_step(&wire,guest,pins,now);
        if(linked && !wire.service)dv_radio_memory(dvh.core,false);
        unsigned audio=delta*32u+fraction;
        fraction=audio%1000u;
        if (audio>=1000) {
            dv_pcm_write(&pcm,dvh.core,audio/1000,s_audio_task_h && s_spk_dev && s_sound);
        }
        if (r==DV_FRAME) {
            int64_t completed=esp_timer_get_time();
            if(previous && completed-previous>max_gap)max_gap=(unsigned)(completed-previous);
            unsigned render_us=dv_last_render_us(dvh.core);
            if(!staged) {
                DvStats counters=dv_stats(dvh.core);
                frame_reads=counters.page_reads;
                frame_ms=counters.io_ms;
            }
            dv_interval(&cadence,previous?(unsigned)(completed-previous):0,
                        frame_reads,frame_ms,render_us,reading);
            const bool selector=dvh.ark && dv_selector_frame(dvh.core);
            if(previous && selector && last_selector) {
                const unsigned gap=(unsigned)(completed-previous);
                ++selector_gaps;
                selector_time+=gap;
                selector_work+=work_frame;
                if(gap>selector_peak)selector_peak=gap;
                if(gap>50000)++selector_overdue;
                if(gap>55000)++selector_late;
                if(work_frame>50000)++selector_over;
            }
            last_selector=selector;
            if(previous) {
                work_total+=work_frame;
                if(work_frame>work_peak)work_peak=work_frame;
                if(work_frame>50000)++work_over;
            }
            work_frame=0;
            previous=completed;
            render_sum+=render_us;
            if(render_us>render_peak)render_peak=render_us;
            frames++;reading=false;
            const unsigned rd=tg_get(&dvh.consumed);
            if(rd!=tg_get(&dvh.produced) && tg_get(&dvh.command)==TG_RUN) {
                if(!wire.service)reading=dv_motion_live(dvh.core,dvh.xyz[rd&1]);
                if(reading) {++batches;motion_at=completed;}
                tg_put(&dvh.consumed,rd+1);
            }
            if(staged)skipped=false;
            else if(!tg_get(&dvh.frame)) {
                dv_publish(wire.service?NULL:target,skipped);
                skipped=false;
            } else {skipped=true;++busy;}
        } else if(!tg_get(&dvh.frame) &&
                  (skipped || (dvh.refresh && now>=dvh.redraw_after))) {
            // A failed transfer needs a full retry even if the ROM no
            // longer changes the picture. Only the worker owns mail here.
            dv_publish(NULL,true);
            skipped=false;
        }
        // A read or a long CPU slice may have consumed the requested
        // wait already. Advance on the next turn with measured time only.
        // Never spin on an unserviceable DAC or suppress the periodic yield.
        bool sleep_wait=r==DV_WAIT && (!catching_up || !delta);
        if(sleep_wait && delta && now<yield_at) {
            unsigned left=dv_wait_us(dvh.core);
            if(left>=13500 && !keys && !parking && !wire.service && !reading) {
                int64_t started=esp_timer_get_time();
                if(dv_prefetch(dvh.core,(unsigned)(started-last)))
                    work_frame+=(unsigned)(esp_timer_get_time()-started);
            }
            if(left && esp_timer_get_time()-last>=left) {
                sleep_wait=false;
                ++expired_waits;
            }
        }
        if (sleep_wait || now>=yield_at) {
            vTaskDelay(1);
            // A slow frame may already have exhausted the old deadline.
            // Start the next watchdog interval after the actual yield.
            yield_at=esp_timer_get_time()+18000;
        }
    }
    dv_join_video(dvh.core);
    dc_radio_abort(&wire);
    pm_hold(s_pm_emu,false);
    s_emu_task_h=NULL;
    s_emu_task_alive=false;
    tg_put(&dvh.state,TG_DONE);
    emu_task_end();
}

static void dv_signal(unsigned cmd)
{
    tg_put(&dvh.command,cmd);
    if (s_emu_task_h) xTaskNotifyGive(s_emu_task_h);
}

static bool dv_picture_load(void)
{
#if !CONFIG_TAMANEST_BOARD_LCD154
    // All Digivices use the same guarded row transfer on AMOLED.
    dv_ark_panel=true;
    dv_strip_posts[0]=dv_strip_posts[1]=dv_drain_errors=0;
#endif
    int32_t size=3,fx=FX_OFF,lcd=0,sat=100,walk=1,smooth=0,square=1;
    nvs_handle_t h;
    if (nvs_open("settings",NVS_READONLY,&h)==ESP_OK) {
        nvs_get_i32(h,dvh.nano?"nb_zoom":"dv_zoom",&size);
        nvs_get_i32(h,dvh.nano?"nb_fx":"dv_fx",&fx);
        nvs_get_i32(h,dvh.nano?"nb_sat":"dv_sat",&sat);
        nvs_get_i32(h,dvh.nano?"nb_lcd":"dv_lcd",&lcd);
        if(!dvh.nano) {
            nvs_get_i32(h,"dv_walk",&walk);
            nvs_get_i32(h,dvh.ark?"ark_smooth":"dv_smooth",&smooth);
            nvs_get_i32(h,dvh.ark?"ark_square":"dv_square",&square);
        }
        nvs_close(h);
    }
    dc_zoom=size>=1 && size<=4?size:3;
    dc_effect=FX_OFF;
    for(int i=0;i<FX_N;i++) if(fx==FX_VAL[i]) dc_effect=fx;
    dc_strength=1;
    dc_lcd=lcd==1;
    dvh.walk=walk==1;
    dvh.square=!dvh.nano && square==1 && dv_has_mask(dvh.core);
    if(!dvh.nano)dv_square(dvh.core,dvh.square);
    dc_sat=sat>=50 && sat<=200 && sat%10==0?sat:100;
    return smooth==1;
}

static void dv_picture(void)
{
#if CONFIG_TAMANEST_BOARD_LCD154
    static const char *const sizes[]={"64 X 64","128 X 128","192 X 192","FULL 256 X 256"};
#else
    static const char *const sizes[]={"128 X 128","256 X 256","384 X 384","FULL 512 X 512"};
#endif
    static const int levels[]={50,60,70,80,90,100,110,120,130,140,150,160,170,180,190,200};
    int at=0;
    while (!s_power_req) {
        int cur=0;
        for(int i=0;i<FX_N;i++) if(dc_effect==FX_VAL[i])cur=i;
        char size[32],lcd[32],fx[32],sat[32],speed[36],shape[36],value[12];
        snprintf(value,sizeof value,"%d%%",dc_sat);
        list_item(size,sizeof size,IC_SIZE " SIZE",sizes[dc_zoom-1]);
        list_item(lcd,sizeof lcd,IC_SCREEN " LCD COLOURS",dc_lcd?"ON":"OFF");
        list_item(sat,sizeof sat,IC_SATUR " SATURATION",value);
        list_item(fx,sizeof fx,IC_GRID " LCD EFFECT",LCD_FX_NAME[cur]);
        list_item(speed,sizeof speed,IC_SPEED " VIDEO",dvh.build?"SMOOTH":"NATIVE");
        const char *items[6]={size,lcd,sat,speed};
        int n=dvh.nano?3:4,shape_row=-1;
        if(!dvh.nano && dv_has_mask(dvh.core)) {
            list_item(shape,sizeof shape,IC_SCREEN " SHAPE",dvh.square?"SQUARE":"ROUND");
            shape_row=n;
            items[n++]=shape;
        }
        if(dc_zoom>1)items[n++]=fx;
        at=run_list(IC_SCREEN " PICTURE",items,n,at<n?at:0);
        if (at<0) return;
        if (!at) {
            int r=run_list(IC_SIZE " SIZE",sizes,4,dc_zoom-1);
            if(r>=0 && r<4){dc_zoom=r+1;save_flag(dvh.nano?"nb_zoom":"dv_zoom",dc_zoom);}
        } else if (at==1) {
            dc_lcd=!dc_lcd;save_flag(dvh.nano?"nb_lcd":"dv_lcd",dc_lcd);dc_colours();
        } else if (at==2) {
            int old=dc_sat;
            int r=level_edit(IC_SATUR " SATURATION",levels,16,old,dc_sat_set);
            dc_sat_set(r<0?old:r);
            if(dc_sat!=old)save_flag(dvh.nano?"nb_sat":"dv_sat",dc_sat);
        } else if(!dvh.nano && at==3) {
            bool enable=!dvh.build;
            if(dv_buffers(enable)==enable)save_flag(dvh.ark?"ark_smooth":"dv_smooth",enable);
            else show_error("SMOOTH","LOW MEMORY");
        } else if(at==shape_row) {
            dvh.square=!dvh.square;
            dv_square(dvh.core,dvh.square);
            save_flag(dvh.ark?"ark_square":"dv_square",dvh.square);
        } else {
            int r=option_pick(IC_GRID " LCD EFFECT",LCD_FX_NAME,FX_N,cur,lcd_fx_info);
            if(r>=0 && r<FX_N){dc_effect=FX_VAL[r];save_flag(dvh.nano?"nb_fx":"dv_fx",dc_effect);}
        }
    }
}

// Quick menu operations run only with the worker parked and Wi-Fi down.
static bool dv_export(void)
{
    char stem[64],path[128];
    snprintf(stem,sizeof stem,"%s",s_game_file);
    char *dot=strrchr(stem,'.');
    if(dot)*dot=0;
    mkdir("/sdcard/exports",0777);
    uint32_t stamp;
    if(!shared_time(&stamp))stamp=(uint32_t)(esp_timer_get_time()/1000000);
    for(int n=0;n<100;n++) {
        snprintf(path,sizeof path,"/sdcard/exports/%s_%lu_%02d%s",stem,(unsigned long)stamp,n,dvh.nano?NANO_SAVE:DV_SAVE);
        struct stat st;
        if(stat(path,&st)==0)continue;
        if(errno!=ENOENT)return false;
        if(dvh.nano?nano_save(dvh.nano,path):dv_save(dvh.core,path))return true;
        remove(path);
        break;
    }
    return false;
}
static bool dv_screenshot(void)
{
    _Static_assert(GRAM_W==DV_SIDE && GRAM_H==DV_SIDE,"Digivice screenshot size");
    if(!s_shot)s_shot=heap_caps_malloc(sizeof(*s_shot)*DV_SIDE,MALLOC_CAP_SPIRAM);
    if(!s_shot)return false;
    // Snapshot of the guest, before any panel effect or menu text.
    memcpy(s_shot,dvh.nano?dvh.mail:dv_display(dvh.core),sizeof(*s_shot)*DV_SIDE);
    s_shot_bgr=s_shot_inv=false;s_shot_ok=true;
    char name[128];
    bool ok=shot_save(name,sizeof name);
    s_shot_ok=false;
    return ok;
}

static bool dv_menu(void)
{
    enum { DV_RESUME, DV_LIGHT, DV_SOUND, DV_TONE, DV_PICTURE, DV_STEPS, DV_SHOT, DV_QUIT, DV_POWER_OFF, DV_REBOOT, DV_EXPORT_SAVE, DV_OPTIONS };
    int at=DV_RESUME,armed=-1;
    while(!s_power_req) {
        char light[32],volume[32],value[12],tone[36],walk[36];
        snprintf(value,sizeof value,"%d%%",s_brightness);
        list_item(light,sizeof light,IC_SUN " BRIGHTNESS",value);
        snprintf(value,sizeof value,"%d%%",s_sound);
        list_item(volume,sizeof volume,IC_SOUND " SOUND",s_sound?value:"OFF");
        list_item(tone,sizeof tone,IC_AUDIO " TONE",audio_name(s_audio_mode));
        list_item(walk,sizeof walk,IC_EXTRAS " STEP COUNTER",dvh.walk?(dvh.sensor_failed?"NO SENSOR":"ON"):"OFF");
        const char *items[]={IC_BACK " RESUME",light,volume,tone,IC_SCREEN " PICTURE",walk,
             IC_CAMERA " SCREENSHOT",IC_QUIT " SAVE & QUIT",
             armed==DV_POWER_OFF?IC_POWER " SAVE+OFF: B AGAIN":IC_POWER " SAVE & POWER OFF",
             armed==DV_REBOOT?IC_RESTART " RESET: B AGAIN":IC_RESTART " RESET ROM",
             armed==DV_EXPORT_SAVE?IC_EXPORT " EXPORT: B AGAIN":IC_EXPORT " EXPORT SAVE"};
        // Blue Lock has no step sensor. Keep the menu's internal IDs stable.
        const int skip=dvh.nano!=NULL;
        if(skip)for(int i=DV_STEPS;i<DV_OPTIONS-1;i++)items[i]=items[i+1];
        s_list_sep=DV_QUIT-skip;
        at=run_list(IC_QUICK " QUICK MENU",items,DV_OPTIONS-skip,at>=DV_STEPS?at-skip:at);
        if(at>=DV_STEPS)at+=skip;
        s_list_sep=-1;
        if(at<=DV_RESUME)return false;
        if(at>=DV_POWER_OFF && armed!=at){armed=at;continue;}
        armed=-1;
        switch(at) {
        case DV_LIGHT:brightness_edit();break;
        case DV_SOUND:sound_edit();break;
        case DV_TONE:audio_pick();break;
        case DV_PICTURE:dv_picture();break;
        case DV_STEPS:
            dvh.walk=!dvh.walk;dvh.sensor_failed=false;save_flag("dv_walk",dvh.walk);break;
        case DV_SHOT:
            if(dv_screenshot())tool_msg(IC_CAMERA " SCREENSHOT","SAVED IN SCREENSHOTS.",NULL);
            else show_error("SCREENSHOT FAILED","CHECK SD CARD");
            break;
        case DV_QUIT:return true;
        case DV_POWER_OFF:s_power_req=true;return true;
        case DV_REBOOT:
            if(dvh.nano)nano_reset(dvh.nano);
            else dv_restart(dvh.core);
            dvh.restarted=true;dvh.phase=dvh.cooldown=0;dvh.retry=dvh.animate=false;
            tg_put(&dvh.off,0);tg_put(&dvh.frame,0);tg_put(&dvh.consumed,tg_get(&dvh.produced));
            tg_put(&tgz_streaming,0);
            return false;
        case DV_EXPORT_SAVE:
            if(dv_export())tool_msg(IC_EXPORT " EXPORT SAVE","SAVED IN EXPORTS.",NULL);
            else show_error("EXPORT FAILED","CHECK SD CARD");
            break;
        }
    }
    return true;
}

static void dv_thumbnail(const char *file)
{
    PetPic *p=s_load_pet;
    if(!p) return;
    const uint16_t *image=dvh.nano?dvh.mail:dv_display(dvh.core);
    bool visible=false;
    for(int y=0;y<64;y++) for(int x=0;x<64;x++) {
        uint16_t c=image[y*2*DV_SIDE+x*2];
        visible|=c!=0;
        p->px[y*64+x]=c;
    }
    if(!visible) return;
    p->magic=PET_MAGIC;p->x=p->y=0;p->w=p->h=64;
    char path[160],tmp[160];
    save_path(path,sizeof path,file,".pet");
    save_path(tmp,sizeof tmp,file,dvh.nano?".nano.pic":".dv.pic");
    FILE *f=fopen(tmp,"wb");
    if(!f)return;
    bool ok=fwrite(p,1,8+64*64*2,f)==8+64*64*2;
    if(fclose(f) || !ok){remove(tmp);return;}
    if(rename(tmp,path) && (errno!=EEXIST || remove(path) || rename(tmp,path)))remove(tmp);
}

static bool dv_restore_file(const char *file)
{
    char path[160];
    static const char *const dv_ext[]={DV_SAVE,".dv.new",".dv.bak"};
    static const char *const nb_ext[]={NANO_SAVE,".nano.new",".nano.bak"};
    const char *const *ext=dvh.nano?nb_ext:dv_ext;
    bool found=false;
    for(int i=0;i<3;i++) {
        struct stat st;
        save_path(path,sizeof path,file,ext[i]);
        if(stat(path,&st)) {
            if(errno==ENOENT)continue;
            ESP_LOGE(TAG,"[%s] R78 save stat %s failed, errno %d",dvh.nano?"NANO":"DIGIVICE",ext[i],errno);
            return false;
        }
        found=true;
        if(dvh.nano?nano_load(dvh.nano,path):dv_load(dvh.core,path)) {
            DV_USB("[%s] R78 restored %s",dvh.nano?"NANO":"DIGIVICE",ext[i]);
            if(!dvh.nano && dv_video_pending(dvh.core))
                DV_USB("[DIGIVICE] R78 pending palette on restore, waiting for completed frame");
            if(!i) return true;
            char target[160];
            save_path(target,sizeof target,file,ext[0]);
            if(remove(target) && errno!=ENOENT) return false;
            return rename(path,target)==0;
        }
        ESP_LOGE(TAG,"[%s] R78 cannot restore %s (%lu bytes)",dvh.nano?"NANO":"DIGIVICE",ext[i],(unsigned long)st.st_size);
    }
    return !found;
}

static bool dv_checkpoint(const char *file)
{
    char path[160],tmp[160],bak[160];
    save_path(path,sizeof path,file,dvh.nano?NANO_SAVE:DV_SAVE);
    save_path(tmp,sizeof tmp,file,dvh.nano?".nano.new":".dv.new");
    save_path(bak,sizeof bak,file,dvh.nano?".nano.bak":".dv.bak");
    if(!(dvh.nano?nano_save(dvh.nano,tmp):dv_save(dvh.core,tmp))) {remove(tmp);return false;}
    struct stat st;
    bool exists=stat(path,&st)==0;
    if(!exists && errno!=ENOENT)return false;
    if(exists) {
        if(remove(bak) && errno!=ENOENT) return false;
        if(rename(path,bak))return false;
    }
    if(rename(tmp,path)) {
        if(exists)(void)rename(bak,path);
        return false;
    }
    dv_thumbnail(file);
    return true;
}

static void dv_present(const uint16_t *image)
{
    const ColourFrame frame={image,DV_SIDE,DV_SIDE,DV_SIDE};
    const DcRegion full={0,0,DV_SIDE,DV_SIDE};
    // Called before launch or while parked, including on panel wake.
    dvh.phase=0;dvh.retry=false;
#if !CONFIG_TAMANEST_BOARD_LCD154
    // The shared menu/border renderer can also be the last user of
    // s_strip. Fence that handoff before writing the first game row.
    if(dv_ark_panel)dv_tx_pending=true;
#endif
    dvh.refresh=!dv_flush(&frame,&full,1);
    if(dvh.refresh)dvh.redraw_after=esp_timer_get_time()+50000;
    dv_finish_wake();
    dvh.shown_pad=!dvh.nano && !dvh.refresh && dv_battle_pad(dvh.core);
    if(dvh.mail!=image)memcpy(dvh.mail,image,DV_SIDE*DV_SIDE*sizeof(*image));
    tg_put(&dvh.frame,0);
}

static void dv_standby(bool native_sleep)
{
    // Native HALT uses a wake edge. On the 25th, a C tap instead parks
    // the running game at its current instruction, including during setup.
    dc_release_keys();
    touch_enable(false);
    tg_put(&tgz_dark,PCM_PARKED);
    // The LCD has an independent PWM backlight. Display-off alone leaves
    // the LEDs lit through standby and the periodic accelerometer checks.
    bsp_display_brightness_set(0);
    s_lcd_off_shown=true;
    panel_sleep();
    bool sensor=native_sleep && dvh.walk && motion_on();
    bool tail=false;
    int errors=0;
    int16_t xyz[DV_FIFO][3];
    int count=0;
    int64_t next=esp_timer_get_time()+60000;
    pm_hold(s_pm_ui,false);
    low_power(true);
    while(!s_power_req && !s_keys) {
        key_irq(true);
        int64_t left=sensor?next-esp_timer_get_time():500000;
        if(left>0) ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS((left+999)/1000));
        keys_poll();
        if(!s_keys && !s_key_irq_on) {vTaskDelay(1);keys_poll();}
        if(s_keys) break;
        if(battery_update() && s_bat_pct>=0 && s_bat_pct<=LOW_BAT_PCT && !s_bat_chg) {s_low_exit=true;break;}
        int64_t now=esp_timer_get_time();
        if(sensor && now>=next) {
            next+=20000;
            if(next<=now) next=now+20000;
            if(!motion_sample(xyz[count])) {
                count=0;
                if(++errors>=5) {motion_off();sensor=false;}
                continue;
            }
            errors=0;
            if(++count==DV_FIFO) {
                count=0;
                if(dv_moving(xyz,&tail) && dv_motion(dvh.core,xyz)!=DV_OFF) break;
            }
        }
    }
    if(sensor) motion_off();
    key_irq(false);
    tg_put(&tgz_dark,0);
    low_power(false);
    pm_hold(s_pm_ui,true);
    panel_wake_begin();
    dv_present(dv_display(dvh.core));
    panel_wake_end();
    dvh.wake_dark=true;
    s_lcd_off_shown=false;
    dv_finish_wake();
    touch_enable(true);
    dc_release_keys();
}

static void digivice_session(const char *file)
{
#if !CONFIG_TAMANEST_BOARD_LCD154
    if(!dv_reclaim_panel()) {
        ESP_LOGE(TAG,"[DIGIVICE] display bus still busy");
        return;
    }
#endif
    const RomInfo *ri=rom_info(file);
    DvModel model=dv_model(ri->fp);
    char path[RF_PATH_MAX];
    rom_path(path,sizeof path,file);
    rom_display_name(file,s_loading_name,sizeof s_loading_name);
    load_pet_prepare(file);
    loading_begin();
    loading_step(0,100);
    dvh=(DvHost){.title=dv_title(model,ri->rv),.ark=model==DV_ARK};
    const char *err=NULL;
    // Reserve the required frame before the core tries its optional caches.
    dvh.mail=heap_caps_malloc(DV_SIDE*DV_SIDE*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
#if CONFIG_TAMANEST_BOARD_LCD154
    DV_USB("[DIGIVICE] R78 open %s, LCD154",dv_title(model,ri->rv));
#else
    DV_USB("[DIGIVICE] R78 open %s, AMOLED216",dv_title(model,ri->rv));
#endif
    if(!dvh.mail)err="LOW MEMORY";
    else {
        // Same internal block lent to the T18 core. During a Digivice
        // session the colour emulator is idle, including while parked.
        void *scratch=!s_emu && !s_t18 && !s_emu_lent &&
                      !s_bt_lent && s_emu_buf && esp_ptr_internal(s_emu_buf) &&
                      esp_ptr_dma_capable(s_emu_buf)
                        ? (void *)s_emu_buf : NULL;
        dvh.core=dv_open_fast(path,ri->fp,&err,scratch,scratch?sizeof(Emu):0);
        if(dvh.core)
            DV_USB("[DIGIVICE] R78 internal workspace %u",dv_fast_memory(dvh.core)?1u:0u);
    }
    bool smooth=false;
    if(dvh.core) {
        // Select the mask before rendering a restored frame. A fresh cart
        // waits for its own first picture, including on D-Ark and 25th.
        smooth=dv_picture_load();
        if(!dv_restore_file(file))err="CHECK DV SAVE";
    }
    loading_finish();
    if(err) {
        ESP_LOGE(TAG,"[DIGIVICE] R78 launch failed: %s",err);
        free(dvh.mail);dv_close(dvh.core);
        dc_release_keys();
        show_error("DIGIVICE",err);
        return;
    }
    dc_release_keys();
    snprintf(s_game_file,sizeof s_game_file,"%s",file);
    s_low_exit=s_lcd_off_shown=false;
    s_btn_mask=0;s_game_hz=0;s_time_warp=1;
    nest_key_until=0;
    s_shot_at=s_shot_show=0;
    dc_sb_on=false;s_shotbar_state=0;dc_sb_until=0;
    s_vlcd_direct=false;
    dv_buffers(smooth);
    dc_colours();
    __atomic_store_n(&dc_radio_loan,false,__ATOMIC_RELEASE);
    dc_extra=NULL;
#if !CONFIG_TAMANEST_BOARD_LCD154
    dv_palette=heap_caps_malloc(sizeof(DvPalette),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    dv_extra_bytes=STRIP_BYTES;
    const uint32_t caps=MALLOC_CAP_DMA|MALLOC_CAP_INTERNAL;
    // A fast path only when a contiguous block and menu headroom remain.
    // Never retain this buffer while the radio is starting.
    if(heap_caps_get_free_size(caps)>DV_WIDE_STRIP+56*1024) {
        dc_extra=heap_caps_malloc(DV_WIDE_STRIP,caps);
        if(dc_extra && heap_caps_get_largest_free_block(caps)<16384u) {
            free(dc_extra);dc_extra=NULL;
        }
    }
    if(dc_extra)dv_extra_bytes=DV_WIDE_STRIP;
    else dc_extra=game_second_strip();
    DV_USB("[DIGIVICE] R78 DMA strips %u + %u KiB",(unsigned)STRIP_BYTES/1024,
             dc_extra?dv_extra_bytes/1024:0u);
#endif
    audio_mode_load(file);
    tone_reset();
    tg_put(&tgz_tail,tg_get(&tgz_head));
    tgz_writer.w=tg_get(&tgz_head);
    tg_put(&tgz_streaming,0);tg_put(&tgz_dark,0);
    tg_put(&tgz_generation,tg_get(&tgz_generation)+1);
    tg_put(&tgz_music_buffer,1);
    tg_put(&tgz_active,1);
    s_touch_game=true;
    touch_enable(true);
    esp_lv_adapter_set_dummy_draw(s_disp,true);
    MENU_BAND(false);  // Direct panel mode. Return the launcher DMA band to the system.
    panel_fill_black(0,0,SCR_W,SCR_H);
    dv_present(dv_display(dvh.core));
    dv_meter_reset();
    s_emu_running=s_emu_task_alive=true;
    if(!emu_task_create(dv_worker,"digivice",7168)) {
        s_emu_task_alive=false;
        err="LOW MEMORY";
    } else {
        play_add(file,1);
        pm_hold(s_pm_ui,false);
    }
    DvSampler sensor={0};
    if(!err)dv_sensor_start(&sensor);
    DvGesture gesture={.blocked=true};
    bool quit=false,first=true;
    int64_t power_start=0,low=0,save_at=esp_timer_get_time()+60000000;
    int64_t ui_yield_at=esp_timer_get_time()+18000;
    unsigned old_keys=0;
    bool chord=false;
    while(!err && !quit && tg_get(&dvh.state)!=TG_DONE) {
        keys_poll();
        int64_t now=esp_timer_get_time();
        dv_meter_poll(1,now);
        dv_sensor_tick(&sensor,now);
        int px=0,py=0;
        bool down=touch_panel(&px,&py);
        unsigned physical=dv_ark_chord(&chord,s_keys);
        unsigned keys=physical|dv_touch_game(&gesture,model,down,px,py,SCR_W,now,
                                              dvh.shown_pad?dc_zoom:0);
        bool standby=tg_get(&dvh.off)!=0;
        if(chord)power_start=0;
        else if(s_keys&4) {
            if(!power_start)power_start=now;
        } else if(power_start) {
            if(model==DV_25)standby=true;
            else keys|=DV_POWER;
            power_start=0;
        }
        bool menu=power_start && now-power_start>=MENU_HOLD_MS*1000LL;
        if(keys & ~old_keys) __atomic_fetch_or(&dvh.taps,keys & ~old_keys,__ATOMIC_RELEASE);
        tg_put(&dvh.keys,keys);
        old_keys=keys;
        // The radio may free dc_extra. A failed display transfer can
        // still own it, even after the frame has been marked for retry.
        if(dv_drain())dc_radio_memory();
#if !CONFIG_TAMANEST_BOARD_LCD154
        if(!dc_extra)dv_extra_bytes=STRIP_BYTES;
#endif
        dv_screen_tick(esp_timer_get_time());
        if(first && dvh.shown) {
            first=false;
            DV_USB("[DIGIVICE] R78 first panel update");
        }
        battery_update();
        if(s_bat_pct>8 || s_bat_chg)s_low_ack=false;
        if(s_bat_pct>=0 && s_bat_pct<=LOW_BAT_PCT && !s_bat_chg && !s_low_ack) {
            if(!low)low=now;
            if(now-low>=15000000)s_low_exit=true;
        } else low=0;
        quit=s_low_exit || s_power_req;
        // Flash/SD pauses must not split a native turn. Explicit user
        // exits and low battery still park the worker and shut down Wi-Fi.
        // Avoid parking the audio producer in the middle of a cutscene.
        // After 15 s allow moving pictures, but do not force a blocking
        // microSD checkpoint into a Digivice soundtrack or the tail of a cue.
        // Sleep, low battery and explicit exits always save immediately.
        bool quiet=!dvh.phase && !tg_get(&dvh.frame) && !tg_get(&tgz_streaming)
                   && now-dvh.last_change>=150000;
        bool audio_busy=tg_get(&tgz_streaming) || tg_get(&tgz_tail)!=tg_get(&tgz_head);
        bool autosave=now>=save_at && !dc_radio_busy() && !audio_busy &&
                      (quiet || now-save_at>=15000000);
        if(menu || standby || quit || autosave) {
            dv_signal(TG_PAUSE);
            while(tg_get(&dvh.state)==TG_RUN)vTaskDelay(1);
            if(tg_get(&dvh.state)!=TG_PARKED)break;
            pm_hold(s_pm_ui,true);
            bool reset_input=menu || standby || quit || tg_get(&dvh.off);
            if(reset_input)dv_sensor_stop(&sensor);
            if(menu && !quit && dv_drain()) {
#if !CONFIG_TAMANEST_BOARD_LCD154
                DV_USB("[DIGIVICE] R78 SPI strips single %u dual %u, drain errors %u",
                                     dv_strip_posts[0],dv_strip_posts[1],dv_drain_errors);
#endif
                s_vlcd_direct=true;
                dc_release_keys();
                quit=dv_menu() || s_power_req;
                if(dvh.restarted) {
                    standby=autosave=false;
                    save_at=esp_timer_get_time()+60000000;
                }
                dc_release_keys();
                s_vlcd_direct=false;
                // Do not insert a black game frame between menu and resume.
                // The direct display API uses the same virtual 480 canvas.
                int pad=(SCR_W-dc_zoom*DV_SIDE)/2;
                if(pad>0) {
                    panel_fill_black(0,0,SCR_W,pad);
                    panel_fill_black(0,SCR_H-pad,SCR_W,SCR_H);
                    panel_fill_black(0,pad,pad,SCR_H-pad);
                    panel_fill_black(SCR_W-pad,pad,SCR_W,SCR_H-pad);
                }
                dv_present(dv_display(dvh.core));
            }
            bool native_sleep=tg_get(&dvh.off)!=0;
            if(native_sleep) {standby=true;tg_put(&dvh.off,0);}
            if(standby || quit || autosave) {
                if(!dv_checkpoint(file)) {
                    ESP_LOGE(TAG,"[DIGIVICE] save failed");
                    if(!s_power_req && !s_low_exit && dv_drain()) {
                        s_vlcd_direct=true;
                        show_error("SAVE FAILED","CHECK SD CARD");
                        s_vlcd_direct=false;
                        quit=standby=false;
                        dv_present(dv_display(dvh.core));
                    }
                }
                save_at=esp_timer_get_time()+60000000;
            }
            if(standby && !quit) dv_standby(native_sleep);
            if(quit || s_power_req || s_low_exit) break;
            if(reset_input) {
                tg_put(&dvh.request,dv_shake_active(dvh.core));
                dv_sensor_start(&sensor);
                gesture=(DvGesture){.blocked=true};
                old_keys=0;power_start=0;chord=false;
                tg_put(&dvh.taps,0);tg_put(&dvh.keys,0);tg_put(&dvh.frame,0);
                tg_put(&tgz_generation,tg_get(&tgz_generation)+1);
            }
            pm_hold(s_pm_ui,false);
            dv_signal(TG_RUN);
            while(tg_get(&dvh.state)==TG_PARKED)vTaskDelay(1);
        }
        // A posted frame or key IRQ wakes the UI. Keep the timeout for
        // touch, IMU and optional tween deadlines on static screens.
        int64_t end=esp_timer_get_time();
        // Under a continuous stream of completed posts the notification
        // below can always be pending. Give the idle task a turn on this
        // core too, even while the game is scrolling and keys are held.
        if(end>=ui_yield_at) {
            vTaskDelay(1);
            ui_yield_at=end+18000;
            continue;
        }
        int64_t next=end+5000;
        bool soon=(sensor.on && (sensor.direct || next>=sensor.due)) || (dvh.phase && next>=dv_deadline());
        ulTaskNotifyTake(pdTRUE,soon || tg_get(&dvh.frame)?1:pdMS_TO_TICKS(4)+1);
    }
    if(!err) {
        dv_signal(TG_STOP);
        while(tg_get(&dvh.state)!=TG_DONE)vTaskDelay(1);
        if(tg_get(&dvh.error)) {
            ESP_LOGE(TAG,"[DIGIVICE] R78 %s at %06lx, save kept",
                     tg_get(&dvh.error)==2?"MOTION TIMEOUT":dv_stop_reason(dvh.core),(unsigned long)dv_pc(dvh.core));
            err="STOPPED - SAVE KEPT";
        }
    }
    dv_sensor_stop(&sensor);
    pm_hold(s_pm_ui,true);
    if(dvh.wake_dark)bsp_display_brightness_set(s_brightness);
    s_emu_running=false;
    tg_put(&tgz_active,0);
    tg_put(&tgz_music_buffer,0);
    s_audio_mode=CL_AUDIO_ORIGINAL;
    touch_enable(false);s_touch_game=false;
    esp_lv_adapter_set_dummy_draw(s_disp,false);
#if CONFIG_TAMANEST_BOARD_LCD154
    free(dc_extra);dc_extra=NULL;
#else
    dv_release_panel();
    free(dv_palette);dv_palette=NULL;
#endif
    free(dc_lut);dc_lut=NULL;
    dv_buffers(false);
    free(dvh.mail);
    dv_close(dvh.core);
    dvh=(DvHost){0};
    s_ui_poke=esp_timer_get_time();
    if(err) {
        ESP_LOGE(TAG,"[DIGIVICE] R78 session failed: %s",err);
        dc_release_keys();
        show_error("DIGIVICE",err);
    }
    if(s_low_exit)low_battery_screen();
}

#undef DV_USB
