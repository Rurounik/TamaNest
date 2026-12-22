// SPDX-License-Identifier: GPL-3.0-or-later
// Included after the shared direct panel helpers in main.c.
// Core 1 owns the machine, including its camera. Core 0 alone owns the
// display, LVGL and menus. DC_PAUSED hands the machine to core 0.
#include "pix_keys.h"
#include "pix_colour.h"
_Static_assert(GRAM_W==PIX_W && GRAM_H==PIX_H, "PIX needs native 128x128 buffers");

static PxCart *px_cart;
static PxResult px_fault;
static PxView px_view;
static unsigned px_pending,px_bar_state,px_auto,px_input_at;
static int px_action;
static bool px_portrait_dirty;
// Called only on a completed picture. Keep the last good room pose
// through menus, camera sessions, sleep and the save dialog.
static void px_pet_frame(int64_t now,int64_t *next)
{
    PixPet p;
    if(!pix_pet(&p)){
        __atomic_store_n(&dc_stats,0,__ATOMIC_RELEASE);
        return;
    }
    unsigned stats=p.stage ? 0x1000u|p.food|((unsigned)p.happy<<4)|(p.happy_max==100?0x800u:0) : 0;
    __atomic_store_n(&dc_stats,stats,__ATOMIC_RELEASE);
    if(now<*next || !s_load_pet || px_view.recent || !pix_room_sprite())return;
    if(pix_portrait(s_load_pet->px,PET_KEY,&s_load_pet->w,&s_load_pet->h)){
        px_portrait_dirty=true;
        *next=now+1500000;
    }else *next=now+200000;
}


#include "pix_timing.h"
#include "pix_diag.h"
static PxReport px_report;
// Private to the worker. Keep the temporary mono block off the task
// stack, including on boards with a fragmented internal heap.
static EXT_RAM_BSS_ATTR int16_t px_samples[640];
static unsigned px_serial_row;
static void px_window(int64_t t) {
    if(!usb_serial_jtag_is_connected()){
        px_meter_start(&px_report,&s_pix_pcm,t,px_page_reads(px_cart));
        __atomic_store_n(&px_report.panel_max,0,__ATOMIC_RELAXED);
        return;
    }
    xSemaphoreTake(s_ready_mtx,portMAX_DELAY);
    px_meter_finish(&px_report,&s_pix_pcm,t,px_page_reads(px_cart));
    __atomic_store_n(&px_serial_row,px_report.total,__ATOMIC_RELEASE);
    xSemaphoreGive(s_ready_mtx);
}

static void px_worker(void *unused)
{
    (void)unused;
    int16_t *pcm=px_samples;
    uint8_t pad=0;
    uint64_t ns=0,until=0;
    int64_t now=esp_timer_get_time(),due=now*PX_TICK_HZ,rested=now;
    uint16_t (*back)[128]=s_gram;
    PxPace video={0};
    bool force=true,lit=false;
    int64_t portrait_at=0,clock_at=0;
    PxNav nav={0};
    NestMinute minute={0};
    int64_t meters_at=0;
    unsigned step=0;
    PxRow *r=&px_report.curr;
    px_meter_start(&px_report,&s_pix_pcm,now,px_page_reads(px_cart));
    pm_hold(s_pm_emu,true);
    while(dc_state()!=DC_END) {
        if(dc_state()==DC_NAP_REQUEST){
            bool safe=!lit && !force && !pix_power() && !pad && !px_action &&
                !px_view.recent && !px_view.hold && !px_view.delay &&
                !__atomic_load_n(&px_pending,__ATOMIC_ACQUIRE);
            due+=dc_minute_park(&minute,safe,PX_TICK_HZ)*PX_TICK_HZ;
            rested=esp_timer_get_time();
            continue;
        }
        if(dc_state()==DC_REQUEST) {
            int64_t paused=esp_timer_get_time();
            bool autosave=dc_periodic && !lit && s_time_warp==1;
            px_window(paused);
            pm_hold(s_pm_emu,false);
            dc_set(DC_PAUSED);
            while(dc_state()==DC_PAUSED)vTaskDelay(1);
            if(dc_state()==DC_END)break;
            if(!dc_replaying())minute=(NestMinute){0};
            pm_hold(s_pm_emu,lit);
            pad=0;until=0;step=0;nav=(PxNav){0};portrait_at=meters_at=0;
            rested=esp_timer_get_time();
            if(autosave){
                dc_minute_credit(&minute,paused,rested,PX_TICK_HZ);
                due+=(rested-paused)*PX_TICK_HZ;
            }else due=rested*PX_TICK_HZ;
            px_meter_start(&px_report,&s_pix_pcm,rested,px_page_reads(px_cart));
            video=(PxPace){0};
            force=true;
            continue;
        }
        now=esp_timer_get_time();
        // Keep the original 75 Hz phase. Give each off tick to the RTC
        // individually and stop borrowing on the first Sonix power-up.
        const bool catchup=minute.left && !lit;
        if(minute.left)due-=nest_minute_take(&minute,catchup,due-now*PX_TICK_HZ);
        if(now*PX_TICK_HZ<due) {
            if(catchup && !minute.left)dc_minute_paid(&minute);
            int ms=(int)((due-now*PX_TICK_HZ)/(1000*PX_TICK_HZ));
            vTaskDelay(ms>1?pdMS_TO_TICKS(ms-1):1);
            rested=now;
            continue;
        }
        const int64_t late=now*PX_TICK_HZ-due;
        // Bound recovery after slow SD reads. No game tick or note is skipped.
        if(!minute.left && late>PX_MAX_DEBT_US*PX_TICK_HZ)due=now*PX_TICK_HZ-PX_MAX_DEBT_US*PX_TICK_HZ;
        const unsigned speed=(unsigned)s_time_warp;
        if(s_clock_sync && !minute.left && speed==1 && lit && (s_clk_resync || now>=clock_at)) {
            PixPet pet;
            uint32_t board;
            s_clk_resync=false;
            clock_at=now+1000000;
            if(pix_pet(&pet) && shared_time(&board) && pix_sync_time(board))clock_at=now+60000000;
        }
        if(!catchup)mix_key_step(ns,&pad,&until);
        ns+=1000000000u/PX_TICK_HZ;
        unsigned picked=__atomic_exchange_n(&px_pending,0,__ATOMIC_ACQ_REL);
        if(picked && px_view.recent)px_pick(px_cart,&px_view,(int)picked-1,true);
        unsigned context=PX_NAV_NONE;
        if(pad && !(pad&PX_TOUCH_PAD) && !px_action && !px_view.recent &&
           px_fast && speed==1 && (nav.kind || !nav.last)) {
            if(pix_icon_menu())context=PX_NAV_ICONS;
            else if(pix_letter_menu())context=PX_NAV_LETTERS;
            else if(pad==PIX_BUTTON_A && pix_room_sprite())context=PX_NAV_ROOM;
        }
        if(pad && !nav.last){
            uint32_t stamp=__atomic_exchange_n(&px_input_at,0,__ATOMIC_RELAXED);
            uint32_t dt=(uint32_t)esp_timer_get_time()-stamp;
            if(stamp && dt<1000000 && dt>r->key_us)r->key_us=dt;
        }
        unsigned keys=px_nav_key(&nav,pad,context);
        if(px_action) {
            keys=px_gesture(px_action,step++);
            if(!keys)px_action=0;
        }
        if(keys & (PIX_BUTTON_C|PIX_SHUTTER))px_view.delay=px_view.hold=0;
        keys|=px_view_step(&px_view);
        if(!px_fast || speed!=1 || px_view.recent || px_action)nav.burst=0;
        bool advance=nav.burst!=0;
        if(advance)nav.burst--;
        due+=1000000/speed;
        pix_camera_fps(px_sensor_rate(&px_view,keys,speed==1 && late>13000*PX_TICK_HZ));
        px_fault=px_frame(px_cart,keys);
        if(px_fault!=PX_OK)break;
        bool on=pix_power()!=0;
        if(on!=lit || force)pm_hold(s_pm_emu,on);
        if(on!=lit){
            px_pcm_clear(&s_pix_pcm);
            s_pix_asleep=!on;
            if(on)px_meter_start(&px_report,&s_pix_pcm,now,px_page_reads(px_cart));
            else px_window(esp_timer_get_time());
        }
        int n=pix_audio(pcm,sizeof px_samples/sizeof px_samples[0]);
        if(on && speed==1 && n>0){
            unsigned fill=px_pcm_fill(&s_pix_pcm);
            if(r->ticks>=5 && fill<r->min_fill)r->min_fill=fill;
            PixPulse tail=pix_audio_tail();
            unsigned skip=0;
            int64_t produced=esp_timer_get_time();
            if(produced-now>=35000 && fill<PX_PCM_START)
                __atomic_store_n(&s_pix_pcm.pressure,1,__ATOMIC_RELAXED);
            if(advance) {
                unsigned gain=px_menu_credit(pcm,(unsigned)n,tail,fill,
                                              px_nav_spare(due,produced),&skip);
                due-=gain;
                r->advance_us+=gain/PX_TICK_HZ;
            }
            px_pcm_push(&s_pix_pcm,pcm,(unsigned)n-skip,tail);
        }
        if(!on && lit && pix_flash_dirty(0)>=0)__atomic_store_n(&px_auto,1,__ATOMIC_RELEASE);
        unsigned bar=on && px_view.recent ? 1u+(unsigned)(px_view.selected+1) : 0;
        __atomic_store_n(&px_bar_state,bar,__ATOMIC_RELEASE);
        int64_t ready=esp_timer_get_time();
        if(on){
            if(px_view.recent)r->cam++;
            unsigned us=(unsigned)(ready-now), lag=(unsigned)(late/PX_TICK_HZ);
            if(us>r->cpu_us)r->cpu_us=us;
            if(lag>r->lag_us)r->lag_us=lag;
            if(ready*PX_TICK_HZ>due)r->late++;
            r->ticks++;
        }
        int64_t behind=ready-due/PX_TICK_HZ;
        if(force || on!=lit || (on && px_draw_due(&video,ready,behind) &&
           !(speed==1 && behind>3500 && px_sound_first(&video,ready,behind,px_pcm_fill(&s_pix_pcm))) &&
           !pix_picture_same())) {
            // Only the worker touches emulated memory. Alternate the existing
            // two 32 KiB buffers. Core 0 holds the front stable under the lock
            // while it computes damage, then sends from its own s_shown.
            if(on){
                pix_picture565(&back[0][0]);
                if(force || on!=lit || ready>=meters_at){
                    px_pet_frame(ready,&portrait_at);
                    meters_at=ready+200000;
                }
                px_draw_commit(&video,ready);
                unsigned us=(unsigned)(esp_timer_get_time()-ready);
                if(us>r->render_us)r->render_us=us;
                r->draws++;
            }
            px_fault=px_status(px_cart);
            if(px_fault!=PX_OK)break;
            xSemaphoreTake(s_ready_mtx,portMAX_DELAY);
            if(on){
                if(dc_picture)r->coalesced++;
                uint16_t (*prev)[128]=dc_pix_front?dc_pix_front:s_ready;
                dc_pix_front=back;
                back=prev;
            }
            dc_light=on;dc_picture=true;dc_rows=0xff;
            xSemaphoreGive(s_ready_mtx);
            force=false;lit=on;
        }
        if(catchup && !minute.left)dc_minute_paid(&minute);
        if(on && ready-px_report.start>=PX_WINDOW_US)px_window(esp_timer_get_time());
        // A normal pacing wait already yielded. Only force a tick for the
        // watchdog if the emulator has been continuously busy catching up.
        if(now-rested>=40000){vTaskDelay(1);rested=now;}
    }
    pm_hold(s_pm_emu,false);
    s_emu_task_h=NULL;s_emu_task_alive=false;
    dc_set(px_fault==PX_OK?DC_DONE:DC_FAULT);
    emu_task_end();
}

// The 3x image occupies y=48..431. Put the camera selector entirely in
// the top bezel. Both the coloured chip and its padding are touch targets.
static void px_bar(unsigned state)
{
    if(!state) {
        if(s_bezel_col || s_shell_pic)bezel_rect(0,0,SCR_W,PX_BAR_H);
        else panel_fill_black(0,0,SCR_W,PX_BAR_H);
        if(clock_shown() || s_shot_show)game_clock_draw();
        battery_draw();
        return;
    }
    enum { W=PX_CELL*PX_SWATCHES, ROWS=12 };
    _Static_assert(W*ROWS*2<=STRIP_BYTES,"swatch DMA band");
    int sel=(int)state-2;
    for(int y=0;y<PX_BAR_H;y+=ROWS) {
        uint16_t *p=s_strip;
        for(int j=0;j<ROWS;j++)for(int i=0;i<W;i++) {
            int k=i/PX_CELL,x=i%PX_CELL-PX_CELL/2,t=y+j-PX_BAR_H/2;
            int r=x*x+t*t;
            uint16_t c=r<=225 ? px_colours[k] : r<=289 ? 0xffff :
                       k==sel && r<=441 ? 0x3fbe : 0x10e6;
            *p++=__builtin_bswap16(c);
        }
        esp_lv_adapter_dummy_draw_blit(s_disp,PX_BAR_X,y,PX_BAR_X+W,y+ROWS,s_strip,true);
    }
}
static bool px_jpeg(void)
{
    FILE *f=fopen("/sdcard/pix_camera.jpg","rb");
    if(!f)return false;
    long len=fseek(f,0,SEEK_END)?0:ftell(f);
    rewind(f);
    int w=0,h=0;
    uint8_t *data=len>0 && len<=512*1024 ? heap_caps_malloc((size_t)len,MALLOC_CAP_SPIRAM):NULL;
    uint16_t *rgb=data ? heap_caps_malloc(PIX_CAM_W*PIX_CAM_H*2,MALLOC_CAP_SPIRAM):NULL;
    bool ok=rgb && fread(data,1,(size_t)len,f)==(size_t)len &&
        jpg_thumb(data,(size_t)len,rgb,PIX_CAM_W,PIX_CAM_H,&w,&h) && w>0 && h>0;
    fclose(f);
    if(ok)px_camera(px_cart,rgb,w,h);
    free(rgb);free(data);
    return ok;
}
static bool px_camera_menu(void)
{
    const char *opts[]={"COLOUR CHART","RED","YELLOW","BLUE","WHITE","BLACK","PIX_CAMERA.JPG"};
    int r=run_list(IC_CAMERA " PIX CAMERA",opts,7,px_view.selected+1);
    if(r<0)return false;
    if(r==6 && !px_jpeg()){show_error("PIX_CAMERA.JPG","CHECK JPEG ON SD");return false;}
    px_view.delay=px_view.hold=0;
    px_view.settle=96;
    pix_camera_fps(4);
    if(r==0)px_chart(px_cart);
    if(r==0 || r==6)px_view.selected=-1;
    else px_pick(px_cart,&px_view,r-1,px_view.recent!=0);
    return true;
}
// A submenu action closes both lists. C goes back one level.
static bool px_functions(void)
{
    static const char *const items[]={IC_CAMERA " SHUTTER",IC_CAMERA " PIX CAMERA","SWIPE LEFT","SWIPE RIGHT"};
    int sel=0;
    for(;;){
        sel=run_list(IC_CAMERA " PIX FUNCTIONS",items,4,sel);
        if(sel<0)return false;
        if(sel==1){if(px_camera_menu())return true;continue;}
        px_action=sel==0 ? PIX_SHUTTER : sel==2 ? PX_LEFT : PX_RIGHT;
        return true;
    }
}

static bool px_tools(void)
{
    PixPet pet;
    if(s_time_warp!=1 || !pix_pet(&pet) || !pet.stage || !pet.awake || px_view.recent) {
        tool_msg(IC_TOOLS " EZTOOLS","TRY WITH YOUR PET AWAKE AND HEALTHY AT HOME AT X1.",NULL);
        return false;
    }
    // Refresh the sprite table under the pause handshake. A menu may
    // have opened between the last display deadline and the last tick.
    pix_picture565(&s_shown[0][0]);
    if(!pix_room_sprite()){
        tool_msg(IC_TOOLS " EZTOOLS","RETURN TO THE HOME SCREEN AND TRY AGAIN.",NULL);
        return false;
    }
    int sel=0;
    bool done=false;
    for(;;){
        if(!pix_pet(&pet))return false;
        char gp[32],buf[12];
        snprintf(buf,sizeof buf,"%lu",(unsigned long)pet.points);
        list_item(gp,sizeof gp,IC_COIN " EZGOTCHI",buf);
        const char *items[]={gp,done?IC_HEART " EZCARE DONE":IC_HEART " EZCARE",IC_HEART " EZGROW"};
        int n=pet.stage<4 && pet.remaining>1 ? 3 : 2;
        sel=run_list(IC_TOOLS " EZTOOLS",items,n,sel);
        if(sel<0)return false;
        if(sel==0){
            uint32_t v=points_edit(pet.points,99999);
            if(v==pet.points || pix_tool(PIX_POINTS,v))continue;
        }else if(sel==1){
            if(pix_tool(PIX_CARE,0)){done=true;continue;}
        }else{
            const char *ask[]={"CANCEL","NEXT STAGE"};
            if(run_list(IC_TOOLS " EZGROW",ask,2,0)!=1)continue;
            if(pix_tool(PIX_GROW,0))return true;
        }
        tool_msg(IC_TOOLS " EZTOOLS","NOT READY. RETURN HOME AND TRY AGAIN.",NULL);
        return false;
    }
}
static bool px_checkpoint(void)
{
    // Last chance on a manual save just after a change of stage. Sleep
    // and non-room screens keep the previous complete portrait in RAM.
    if(s_load_pet && pix_power() && !px_view.recent && pix_picture_same() &&
       pix_portrait(s_load_pet->px,PET_KEY,&s_load_pet->w,&s_load_pet->h)) px_portrait_dirty=true;
    if(!px_save(px_cart,time(NULL)))return false;
    if(px_portrait_dirty && dc_write_pet(s_game_file,s_load_pet))px_portrait_dirty=false;
    return true;
}
static bool px_menu(void)
{
    int sel=0;
    for(;;) {
        char light[24],volume[24],value[12];
        snprintf(value,sizeof value,"%d%%",s_brightness);
        list_item(light,sizeof light,IC_SUN " BRIGHTNESS",value);
        snprintf(value,sizeof value,"%d%%",s_sound);
        list_item(volume,sizeof volume,IC_SOUND " SOUND",s_sound?value:"OFF");
        const char *items[]={"RESUME",IC_CAMERA " PIX FUNCTIONS",light,volume,
            IC_SCREEN " DISPLAY",IC_SHELL " BORDER",IC_EXTRAS " GAME",IC_TOOLS " EZTOOLS",
            IC_CAMERA " SCREENSHOT IN 3S","SAVE NOW",IC_RESTART " RESTART ROM",
            IC_EXPORT " EXPORT SAVE",IC_HOME " SAVE AND EXIT"};
        int r=run_list(IC_QUICK " QUICK MENU",items,sizeof items/sizeof items[0],sel);
        if(r<=0)return false;
        sel=r;
        if(r==1){if(px_functions())return false;}
        else if(r==2)brightness_edit();
        else if(r==3)sound_edit();
        else if(r==4)dc_display_menu();
        else if(r==5)border_menu();
        else if(r==6)game_menu();
        else if(r==7){if(px_tools())return false;}
        else if(r==8){s_shot_at=esp_timer_get_time()+3000000;s_shot_show=0;return false;}
        else if(r==10){
            const char *ask[]={"CANCEL","RESTART ROM"};
            if(run_list("KEEP FLASH DATA",ask,2,0)==1){
                dc_minute_reset();pix_restart();
                px_view=(PxView){.selected=px_view.selected,.last=(uint32_t)pix_stat(PIX_STAT_CAMERA_FRAMES)};
                px_action=px_pending=px_bar_state=0;
                s_clk_resync=s_clock_sync;
                s_pix_asleep=false;dc_has_frame=false;
                s_shot_at=s_shot_show=0;
                px_pcm_clear(&s_pix_pcm);
                return false;
            }
        }else if(r==11){
            char path[128];
            if(dc_export_path(path,sizeof path) && px_export(px_cart,path,time(NULL)))
                tool_msg(IC_EXPORT " EXPORT SAVE","SAVE COPIED TO SD CARD IN EXPORTS.",NULL);
            else show_error("EXPORT FAILED","CHECK SD CARD");
        }else if(px_checkpoint()){
            if(r==12)return true;
            tool_msg("PIX","GAME SAVED TO SD CARD.",NULL);
        }else{
            show_error("SAVE FAILED","CHECK SD CARD");
            if(r==12){
                const char *ask[]={"GO BACK","EXIT WITHOUT SAVE"};
                if(run_list("SAVE FAILED",ask,2,0)==1)return true;
            }
        }
    }
}
static void px_error(PxResult result)
{
    switch(result){
    case PX_MEMORY:show_error("PIX LOW MEMORY","RESTART TAMANEST");break;
    case PX_SD:show_error("PIX READ ERROR","CHECK SD CARD");break;
    case PX_UNKNOWN:show_error("UNKNOWN PIX ROM","WAVE 2 OR PARTY");break;
    case PX_SAVE:show_error("BAD PIX SAVE","FILE KEPT");break;
    case PX_CPU:show_error("PIX STOPPED","SAVE KEPT");break;
    default:break;
    }
}
static void pix_session(const char *filename)
{
    char path[160],save[160];
    rom_path(path,sizeof path,filename);
    save_path(save,sizeof save,filename,".sav");
    const uint32_t fp=rom_info(filename)->fp;
    if(!px_id(fp)){px_error(PX_UNKNOWN);return;}
    if(!s_ready_mtx || !s_gram || !s_ready || !s_shown || !s_strip){px_error(PX_MEMORY);return;}
    rom_display_name(filename,s_loading_name,sizeof s_loading_name);
    load_pet_prepare(filename);loading_begin();loading_step(0,85);
    skin_shell_prepare(filename,1);
    // No colour machine is live during a PIX session. Its existing
    // internal allocation can host a display strip plus hot guest banks.
    // Never lend it if a different emulator, Wi-Fi or Bluetooth owns it.
    uint8_t *arena=NULL;
    unsigned bytes=0;
    if(s_emu_buf && !s_emu && !s_emu_lent && !s_bt_lent && esp_ptr_internal(s_emu_buf)) {
        arena=(uint8_t *)s_emu_buf;
        bytes=sizeof(*s_emu_buf);
    }
    bool loan=arena && bytes>=STRIP_BYTES && esp_ptr_dma_capable(arena);
    if(loan){arena+=STRIP_BYTES;bytes-=STRIP_BYTES;}
    px_fault=px_open_with_ram(&px_cart,path,fp,save,AUDIO_RATE,time(NULL),arena,bytes);
    loading_step(85,100);loading_finish();
    if(px_fault!=PX_OK){px_close(px_cart);px_cart=NULL;skin_shell_free();px_error(px_fault);return;}
    px_chart(px_cart);
    px_view=(PxView){.selected=-1,.last=(uint32_t)pix_stat(PIX_STAT_CAMERA_FRAMES)};
    if(usb_serial_jtag_is_connected())
        ESP_LOGI(TAG,"[PIX] R26 PIX6 %s 75 ticks/s video<=60 PCM=32000 Hz PSRAM=%u KiB",
                 pix_rom_id()==PIX_ROM_ID_PARTY?"PARTY":"WAVE2",
                 (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)/1024));
    snprintf(s_game_file,sizeof s_game_file,"%s",filename);
    s_shell_rom_col=fp==PX_FP_PARTY?0xf4da:0x867e;
    s_pix_active=true;s_pix_asleep=!pix_power();
    s_time_warp=1;
    px_portrait_dirty=false;
    __atomic_store_n(&dc_stats,0,__ATOMIC_RELEASE);
    shell_load(filename);
    s_clk_resync=s_clock_sync;
    dc_release_keys();
    s_low_exit=s_lcd_off_shown=false;
    s_touch_game=true;touch_enable(true);
    dc_has_frame=dc_show_sample=dc_picture=dc_light=false;
    dc_display_load();
    dc_borrowed=loan;
    dc_extra=loan ? (uint16_t *)s_emu_buf : NULL;
    s_game_hz=0;s_btn_mask=0;
    s_shot_at=s_shot_show=0;
    px_auto=px_action=px_pending=px_bar_state=px_input_at=0;
    dc_pix_front=NULL;
    dc_sent=dc_blit_peak=0;
    unsigned logged=0;
    memset(&px_report,0,sizeof px_report);
    __atomic_store_n(&px_serial_row,0,__ATOMIC_RELAXED);
    px_pcm_clear(&s_pix_pcm);
    kq_reset();tone_reset();
    esp_lv_adapter_set_dummy_draw(s_disp,true);
    s_emu_task_alive=s_emu_running=true;
    dc_minute_reset();
    dc_set(DC_RUN);
    unsigned largest=heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    unsigned stack=largest>=14848u && largest<16384u ? 14336u : 16384u;
    if(!emu_task_create(px_worker,"pix_task",stack)){
        s_emu_task_alive=false;px_fault=PX_MEMORY;dc_set(DC_FAULT);
    }
    // The task stack takes priority over an optional DMA strip.
    // Never fragment the heap before the worker has its stack.
    if(dc_state()!=DC_FAULT && !loan &&
       heap_caps_get_free_size(MALLOC_CAP_INTERNAL)>=STRIP_BYTES+24576u)
        dc_extra=game_second_strip();
    if(usb_serial_jtag_is_connected() && dc_state()!=DC_FAULT)
        ESP_LOGI(TAG,"[PIX] stack=%s stack_bytes=%u banks_kib=%u dma=%d fast=%d",
                 s_emu_caps?"psram":"internal",stack,bytes/4096u*4u,dc_extra?2:1,(int)px_fast);
    bool quit=false,force=true,touch_held=false,picking=false;
    PxKeys keys={0};
    unsigned drawn=0, previous_zone=0;
    int64_t low=0,autosave=esp_timer_get_time()+300000000;
    while(!quit && dc_state()!=DC_FAULT) {
        keys_poll();
        int64_t now=esp_timer_get_time();
        unsigned bar=__atomic_load_n(&px_bar_state,__ATOMIC_ACQUIRE);
        int x=0,y=0;
        bool touch=touch_panel(&x,&y);
        if(touch && !touch_held){
            int pick=bar ? px_swatch(x,y) : -1;
            picking=pick>=0;
            if(picking)__atomic_store_n(&px_pending,(unsigned)pick+1,__ATOMIC_RELEASE);
        }
        touch_held=touch;
        unsigned zone=touch && !picking ? px_zone(x,SCR_W) : 0;
        if(px_crossed(previous_zone,zone))kq_push(PIX_BUTTON_B|PX_TOUCH_PAD);
        previous_zone=zone;
        keys.camera=bar!=0;
        unsigned input=px_keys(&keys,nest_input(now),zone,now,MENU_HOLD_MS);
        if(input && !s_btn_mask)__atomic_store_n(&px_input_at,(uint32_t)esp_timer_get_time(),__ATOMIC_RELAXED);
        s_btn_mask=(uint8_t)(input | (input && keys.zone ? PX_TOUCH_PAD:0));
        kq_push(s_btn_mask);
        bool repaint=force;
        dc_present(&force);
        if(dc_blit_peak){
            __atomic_store_n(&px_report.displayed,dc_sent,__ATOMIC_RELAXED);
            if(dc_blit_peak>px_counter(&px_report.panel_max))
                __atomic_store_n(&px_report.panel_max,dc_blit_peak,__ATOMIC_RELAXED);
            dc_blit_peak=0;
        }
        unsigned newest=__atomic_load_n(&px_serial_row,__ATOMIC_ACQUIRE);
        if(newest!=logged){
            char line[400];
            xSemaphoreTake(s_ready_mtx,portMAX_DELAY);
            logged=px_report.total;
            PxRow row=px_report.latest;
            xSemaphoreGive(s_ready_mtx);
            px_row_text(line,sizeof line,&row,logged);
            if(usb_serial_jtag_is_connected())
                ESP_LOGI(TAG,"%s %s zoom=%d fx=%d dma=%d",line,fp==PX_FP_PARTY?"Party":"Wave2",
                         dc_zoom,dc_effect,dc_extra?2:1);
        }
        bool changed=battery_update();
        if(!force && !s_lcd_off_shown){
            if (!bar || s_shot_at || s_shot_show) {
                dc_overlay(now,changed);
                if(bar) repaint=true;
            }
            if(drawn!=bar || (repaint && bar)) {px_bar(bar);drawn=bar;}
        }
        if(s_bat_pct>8 || s_bat_chg)s_low_ack=false;
        if(s_bat_pct>=0 && s_bat_pct<=LOW_BAT_PCT && !s_bat_chg && !s_low_ack){
            if(!low)low=now;
            if(now-low>=15000000)s_low_exit=true;
        } else low=0;
        const bool needed=!dc_replaying() && __atomic_exchange_n(&px_auto,0,__ATOMIC_ACQ_REL)!=0;
        if(s_low_exit || s_power_req || keys.menu || needed || (now>=autosave && !dc_replaying())) {
            if(!dc_pause(!keys.menu && !s_low_exit && !s_power_req))break;
            if(keys.menu || s_low_exit || s_power_req) {
                s_btn_mask=0;kq_reset();s_emu_running=false;s_vlcd_direct=true;
                px_pcm_clear(&s_pix_pcm);
                if(s_lcd_off_shown){panel_wake_now();bsp_display_brightness_set(s_brightness);}
                s_lcd_off_shown=false;s_ui_poke=esp_timer_get_time();
                if(s_low_exit || s_power_req){
                    if(!px_checkpoint())show_error("SAVE FAILED","CHECK SD CARD");
                    quit=true;
                } else {
                    quit=px_menu();
                    dc_release_keys();
                }
                force=true;drawn=previous_zone=0;keys=(PxKeys){0};
                touch_held=picking=true;
                s_vlcd_direct=false;
                if(!quit)s_emu_running=true;
            } else if(pix_flash_dirty(0)>=0 && !px_checkpoint()) {
                ESP_LOGW(TAG,"[PIX] checkpoint failed, previous save kept");
            }
            autosave=esp_timer_get_time()+300000000;
            dc_set(quit?DC_END:DC_RUN);
        }
        if(!quit && dc_minute_sleep(true,low || touch || zone || keys.zone ||
                keys.first || keys.latch || keys.shutter || keys.until>now || bar,now))continue;
        vTaskDelay(pdMS_TO_TICKS(s_pix_asleep?5:2));
    }
    while(dc_state()!=DC_DONE && dc_state()!=DC_FAULT)vTaskDelay(1);
    dc_pix_front=NULL;
    s_emu_running=false;s_pix_active=s_pix_asleep=false;
    s_game_hz=0;s_btn_mask=0;kq_reset();tone_reset();
    s_audio_mode=CL_AUDIO_ORIGINAL;s_time_warp=1;s_clk_resync=false;
    __atomic_store_n(&dc_stats,0,__ATOMIC_RELEASE);
    px_pcm_clear(&s_pix_pcm);
    s_shot_at=s_shot_show=0;dc_has_frame=dc_show_sample=false;
    esp_lv_adapter_set_dummy_draw(s_disp,false);
    touch_enable(false);s_touch_game=false;
    dc_drop_extra();free(dc_lut);dc_lut=NULL;
    skin_shell_free();
    if(s_lcd_off_shown){panel_wake_now();bsp_display_brightness_set(s_brightness);}
    s_lcd_off_shown=false;
    px_close(px_cart);px_cart=NULL;
    if(px_fault!=PX_OK)px_error(px_fault);
    s_ui_poke=esp_timer_get_time();
    if(s_low_exit)low_battery_screen();
}
