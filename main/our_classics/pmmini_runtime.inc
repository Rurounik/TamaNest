/* Pokémon Mini session, isolated from the existing 22 Classics. Included
 * after classic_6502.inc solely to reuse its verified dual-slot SD saves. */
#include "pmmini_core.h"
#include "pmmini_layout.h"
#define PMM_GAME 7
#define PMM_SLUG "pokemonbreeder"
typedef struct {
    cx_session *save;
    uint8_t frame[PMM_PIXELS],work[PMM_PIXELS],last[PMM_PIXELS];
    uint8_t keys,start_frames;
    bool paused,failed;
    uint32_t frame_seq,sound_seq,total_frames;
} pmm_session;
static void pmm_worker(void *arg){
    pmm_session *p=arg;cx_session *g=p->save;
    int64_t origin=esp_timer_get_time();uint64_t frames=0;bool sounded=false;
    while(s_emu_running){
        int64_t now=esp_timer_get_time();
        uint64_t target=(uint64_t)(now-origin)*72u/1000000u+1u;
        unsigned batch=0;
        while(s_emu_running&&frames<target&&batch<4){
            uint8_t k;bool req;
            portENTER_CRITICAL(&cl_mux);
            k=p->paused?0:p->keys;
            if(!p->paused&&p->start_frames){k|=PMM_C;--p->start_frames;}
            req=g->request;g->request=false;
            portEXIT_CRITICAL(&cl_mux);
            pm_hold(s_pm_emu,true);
            pmm_core_keys(k);int r=pmm_core_frame(p->work);
            bool ok=!req||r<0||pmm_core_save(g->state);
            pm_hold(s_pm_emu,false);
            portENTER_CRITICAL(&cl_mux);
            if(r<0||!ok){p->failed=true;portEXIT_CRITICAL(&cl_mux);goto finish;}
            if(memcmp(p->frame,p->work,PMM_PIXELS)){memcpy(p->frame,p->work,PMM_PIXELS);p->frame_seq++;}
            p->total_frames++;
            if(r&&!sounded)p->sound_seq++;
            if(req)g->ready=true;
            portEXIT_CRITICAL(&cl_mux);
            if(r&&s_audio_task_h)xTaskNotifyGive(s_audio_task_h);
            sounded=r!=0;frames++;batch++;
            publish_cycles(frames*1000000000ull/72u);
        }
        int64_t wait=origin+(int64_t)(frames*1000000ull/72u)-esp_timer_get_time();
        /* Keep a timed yield even on catch-up, never spin or skip guest frames. */
        unsigned ms=wait>2000?(unsigned)(wait/1000u-1u):1u;
        if(ms>12)ms=12;
        vTaskDelay(cl_pm_ticks(ms));
    }
finish:
    pm_hold(s_pm_emu,false);s_emu_task_alive=false;vTaskDelete(NULL);
}
static pmm_view pmm_view_load(void){
    nvs_handle_t nvs;int32_t value=0;
    if(nvs_open("settings",NVS_READONLY,&nvs)==ESP_OK){
        if(nvs_get_i32(nvs,"pmmview",&value)!=ESP_OK||value<0||value>3)value=0;
        nvs_close(nvs);
    }
    return pmm_view_decode((unsigned)value);
}
static bool pmm_view_save(pmm_view v){
    nvs_handle_t nvs;
    if(nvs_open("settings",NVS_READWRITE,&nvs)!=ESP_OK)return false;
    bool ok=nvs_set_i32(nvs,"pmmview",(int32_t)pmm_view_encode(v))==ESP_OK;
    if(ok)ok=nvs_commit(nvs)==ESP_OK;
    nvs_close(nvs);return ok;
}
static bool pmm_present(const uint8_t *frame,bool full,pmm_view view){
    const int y0=full?0:pmm_y0(view),y1=full?480:pmm_y0(view)+64*pmm_scale(view);
    const int n=(STRIP_BYTES/(480*2))&~1;if(n<2)return false;
    pm_hold(s_pm_disp,true);bool ok=true;
    uint16_t pal[256],edge[256];for(unsigned k=0;k<256;k++){
        pal[k]=cl_wire(pmm_gray((uint8_t)k));
        edge[k]=cl_wire(pmm_gray(pmm_grid_dark((uint8_t)k)));
    }
    uint16_t black=cl_wire(0);
    for(int y=y0;y<y1&&ok;y+=n){
        int end=y+n<y1?y+n:y1;uint16_t *dst=s_strip;
        for(int yy=y;yy<end;yy++,dst+=480)pmm_render_row(dst,frame,yy,view,pal,edge,black);
        ok=esp_lv_adapter_dummy_draw_blit(s_disp,0,y,480,end,s_strip,true)==ESP_OK;
    }
    pm_hold(s_pm_disp,false);return ok;
}
static int pmm_menu(pmm_view *view){
    s_vlcd_direct=true;pm_hold(s_pm_ui,true);cl_release_keys();int action=CL_RESUME,sel=0;
    while(!s_power_req){
        char audio[32];unsigned mode=pmm_audio_mode();snprintf(audio,sizeof audio,"AUDIO: %s",cl_audio_names[cl_audio_valid((int32_t)mode)]);
        char timing[32];cl_timing46_label(timing,sizeof timing);
        const char *const items[]={"RESUME","SAVE & EXIT","BRIGHTNESS","SOUND",view->small?"SCALE: 2X":"SCALE: 2.5X",view->grid?"PIXEL GRID: ON":"PIXEL GRID: OFF","RESTART ROM","RECORD AUDIO",audio,timing};
        int r=run_list("POKEMON BREEDER",items,10,sel);if(r==9&&!s_power_req){sel=r;cl_dm44_menu(100+PMM_GAME);continue;}if(r<0||r==0)break;sel=r;
        if(r==1){action=CL_EXIT;break;}
        if(r==2)brightness_edit();else if(r==3)sound_edit();
        else if(r==4||r==5){
            pmm_view next=*view;
            if(r==4){const char *const scales[]={"2X (192 X 128)","2.5X (240 X 160)"};int choice=run_list("LCD SCALE",scales,2,view->small?0:1);if(choice<0||choice>1)continue;next.small=choice==0;}
            else{const char *const modes[]={"OFF","ON"};int choice=run_list("PIXEL GRID",modes,2,view->grid?1:0);if(choice<0||choice>1)continue;next.grid=choice==1;}
            if(pmm_view_encode(next)!=pmm_view_encode(*view)){
                *view=next;
                if(!pmm_view_save(next))cl_msg("LCD SETTINGS","SETTING SAVE FAILED","SESSION ONLY");
            }
        }
        else if(r==8){
            int choice=run_list("AUDIO MODE",cl_audio_names,CL_AUDIO_COUNT,(int)mode);
            if(choice>=0&&choice<CL_AUDIO_COUNT&&(unsigned)choice!=mode){
                if(cl_audio_save(PMM_SLUG,(unsigned)choice))pmm_audio_set_mode((unsigned)choice);
                else{cl_msg("AUDIO MODE","SETTING SAVE FAILED","MODE UNCHANGED");cl_release_keys();}
            }
        }
        else if(r==7){if(pmm_capture_arm())break;cl_msg("RECORD AUDIO","ALREADY ARMED / NO RAM","RESUME TO PLAY");}
        else if(r==6){const char *const confirm[]={"CANCEL","RESTART / KEEP SAVE"};if(run_list("RESTART ROM?",confirm,2,0)==1){action=CL_RESET;break;}}
    }
    cl_release_keys();s_vlcd_direct=false;if(action==CL_RESUME&&!s_power_req)pm_hold(s_pm_ui,false);return s_power_req?CL_EXIT:action;
}
static void pmm_play(void){
    if(s_emu_running||s_t18||s_emu)return;
    s_pmm_b_hold_inhibit=true; /* B is gameplay, not host power, for this session only. */
    pmm_session *p=heap_caps_calloc(1,sizeof *p,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    cx_session *g=heap_caps_calloc(1,sizeof *g,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    uint8_t *bios=NULL;const char *err=NULL;bool live=false,owned=false,touch_on=false,off=false,relight=false;
    if(!p||!g){err="NOT ENOUGH RAM";goto done;}
    p->save=g;g->game=PMM_GAME;g->crc=PMM_ROM_CRC;g->slot=1;g->core_size=g->state_size=PMM_STATE_SIZE;
    g->rom=heap_caps_malloc(PMM_ROM_SIZE,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    bios=heap_caps_malloc(PMM_BIOS_SIZE,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    g->state=heap_caps_malloc(PMM_STATE_SIZE,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    g->verify=heap_caps_malloc(PMM_STATE_SIZE,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!g->rom||!bios||!g->state||!g->verify){err="NOT ENOUGH RAM";goto done;}
    if(!cl_read_exact(CL_BASE "roms/PokemonBreederMini.min",g->rom,PMM_ROM_SIZE)||cl_crc32(g->rom,PMM_ROM_SIZE)!=PMM_ROM_CRC){err="BREEDER ROM MISSING / BAD CRC";goto done;}
    if(!cl_read_exact(CL_BASE "roms/pokemini/bios.min",bios,PMM_BIOS_SIZE)||cl_crc32(bios,PMM_BIOS_SIZE)!=PMM_BIOS_CRC){err="POKEMON MINI BIOS BAD / MISSING";goto done;}
    mkdir(CL_BASE "saves",0777);for(int i=0;i<2;i++)snprintf(g->save[i],sizeof g->save[i],CL_BASE "saves/" PMM_SLUG ".%c.minx",'a'+i);
    int restored=cx_restore(g);if(restored<0){err="SAVE INVALID / MISSING - KEPT";goto done;}
    if(!pmm_core_start(g->rom,bios)){err="MINX INIT FAILED";goto done;}live=true;free(bios);bios=NULL;
    if(restored&&!pmm_core_load(g->state)){err="MINX STATE INVALID - KEPT";goto done;}
    pmm_core_keys(0);pmm_core_video(p->frame);
    cl_release_keys();if(s_power_req)goto done;
    s_present_on=false;while(s_presenting)vTaskDelay(cl_pm_ticks(2));
    esp_lv_adapter_set_dummy_draw(s_disp,true);owned=true;s_vlcd_direct=false;
    snprintf(s_game_file,sizeof s_game_file,"classic/" PMM_SLUG);
    gpio_set_level(BSP_LCD_TOUCH_RST,1);touch_on=true;vTaskDelay(cl_pm_ticks(120));
    s_chime_req=false;tone_reset();publish_cycles(0);s_vintage_audio=0;s_game_hz=4000000u;
    pmm_audio_set_mode(cl_audio_load(PMM_SLUG));
    ESP_LOGI(TAG,"[PMM_AUDIO_KEYS08] B hold protected; mode=%s",cl_audio_names[pmm_audio_mode()]);
    pmm_audio_enable(true);s_emu_running=true;s_emu_task_alive=true;
    if(xTaskCreatePinnedToCore(pmm_worker,"pokemonmini",8192,p,7,&s_emu_task_h,1)!=pdPASS){s_emu_running=false;s_emu_task_alive=false;s_emu_task_h=NULL;s_game_hz=0;err="CPU TASK FAILED";goto done;}
    ESP_LOGI(TAG,"[CLASSIC_R3k_PokemonBreeder] [PMM_AUDIO_RESTORE_RTC_FIX03] [PMM_LCD_GRID_FIX02] [PMM_AUDIO_NATIVE05] restored=%d state=%u",restored,(unsigned)PMM_STATE_SIZE);
    cl_dm44_load(100+PMM_GAME);
    ESP_LOGI(TAG,"[CLASSIC_TIMING46] %s timing=%u Hz (0=legacy)",PMM_SLUG,cl_dm44_rate());
    pm_hold(s_pm_ui,false);cl_pm_begin(PMM_SLUG);
    pmm_view view=pmm_view_load();
    cl_idle_panel idle={0};bool leave=false,full=true,save_pending=false,save_error=false,c_held=false,c_consumed=false;
    uint32_t seen=0;int64_t c_since=0,touch_due=0,next_frame=0,last_save=esp_timer_get_time(),low_since=0,report=last_save;uint8_t touch=0;
    while(!leave&&!s_power_req){
        keys_poll();int64_t now=esp_timer_get_time();uint8_t k=s_keys&7u;
        if(now>=touch_due){int x=0,y=0;touch=0;touch_due=now+(off?20000:8000);
            if(bsp_vintage_touch_point(&x,&y)){cl_touch_orient(s_flip,&x,&y);touch=pmm_touch(x,y);}}
        bool fail,ready;uint32_t snd,seq,total;
        portENTER_CRITICAL(&cl_mux);p->keys=(uint8_t)(pmm_physical(k)|touch);fail=p->failed;ready=g->ready;snd=p->sound_seq;seq=p->frame_seq;total=p->total_frames;portEXIT_CRITICAL(&cl_mux);
        if(fail){err="MINX CORE FAULT - SAVE KEPT";break;}
        if(k&4u){if(!c_held){c_held=true;c_since=now;c_consumed=false;}
            else if(!c_consumed&&now-c_since>=2000000LL){
                c_consumed=true;portENTER_CRITICAL(&cl_mux);p->paused=true;p->keys=0;p->start_frames=0;portEXIT_CRITICAL(&cl_mux);
                pmm_audio_enable(false);cl_idle_panel_restore(&off,&relight);int a=pmm_menu(&view);
                leave=a==CL_EXIT;idle=(cl_idle_panel){0};full=true;next_frame=0;touch=0;
                if(a==CL_RESET&&!s_power_req){
                    /* Stop the guest owner before accessing CPU, EEPROM or state. Do not
                     * release display ownership or return to the TamaNest launcher. */
                    cl_stop_workers();
                    pmm_core_keys(0);
                    bool saved=!p->failed&&pmm_core_save(g->state)&&cx_write(g);
                    if(saved){
                        if(!pmm_core_restart()){err="MINX RESTART FAILED";break;}
                        pmm_core_video(p->frame);++p->frame_seq;
                        ESP_LOGI(TAG,"[PMM_AUDIO_RESTORE_RTC_FIX03] BIOS soft reset; guest RTC and EEPROM retained");
                    }else{
                        ESP_LOGW(TAG,"[PMM_AUDIO_RESTORE_RTC_FIX03] restart cancelled: checkpoint failed");
                        s_vlcd_direct=true;cl_msg("POKEMON BREEDER","SAVE FAILED - RESTART CANCELLED","CHECK SD");cl_release_keys();s_vlcd_direct=false;
                    }
                    if(p->failed){err="MINX CORE FAULT - SAVE KEPT";break;}
                    if(s_power_req){leave=true;break;}
                    g->request=g->ready=false;save_pending=false;save_error=!saved;last_save=esp_timer_get_time();
                    p->paused=false;p->keys=p->start_frames=0;
                    s_game_hz=4000000u;pmm_audio_enable(true);s_emu_running=true;s_emu_task_alive=true;
                    if(xTaskCreatePinnedToCore(pmm_worker,"pokemonmini",8192,p,7,&s_emu_task_h,1)!=pdPASS){
                        s_emu_running=false;s_emu_task_alive=false;s_emu_task_h=NULL;s_game_hz=0;err="CPU TASK FAILED";break;
                    }
                    pm_hold(s_pm_ui,false);continue;
                }
                portENTER_CRITICAL(&cl_mux);p->paused=leave;p->keys=0;portEXIT_CRITICAL(&cl_mux);
                if(!leave)pmm_audio_enable(true);
            }
        }else if(c_held){if(!c_consumed){portENTER_CRITICAL(&cl_mux);p->start_frames=2;portEXIT_CRITICAL(&cl_mux);}c_held=false;}
        if(save_pending&&ready){save_error=!cx_write(g);portENTER_CRITICAL(&cl_mux);g->ready=false;portEXIT_CRITICAL(&cl_mux);save_pending=false;last_save=now;}
        if(!save_pending&&now-last_save>=SAVE_EVERY_S*1000000LL){portENTER_CRITICAL(&cl_mux);g->ready=false;g->request=true;portEXIT_CRITICAL(&cl_mux);save_pending=true;}
        if(!leave){bool sleep=cl_idle_tick(&idle,now,k|((uint32_t)touch<<8),snd,0,false,off,false,false);
            cl_idle_panel_apply(sleep,&off,&relight,&full,&next_frame,PMM_SLUG);}
        if(!leave&&!off&&now>=next_frame){
            unsigned rate=cl_dm44_rate();
            const bool changed=full||seq!=seen||(rate&&relight);
            if(changed){
                const int64_t started=esp_timer_get_time();
                portENTER_CRITICAL(&cl_mux);memcpy(p->last,p->frame,PMM_PIXELS);seen=p->frame_seq;portEXIT_CRITICAL(&cl_mux);
                full=!pmm_present(p->last,full||(rate&&relight),view);if(relight&&!full){bsp_display_brightness_set(s_brightness);relight=false;}
                if(rate)next_frame=started+cl_dm44_period(rate);
            }
            if(!rate)next_frame=now+16667;
        }
        if(s_bat_pct>=0&&s_bat_pct<=LOW_BAT_PCT&&!s_bat_chg){if(!low_since)low_since=now;else if(now-low_since>=15000000LL)leave=true;}else low_since=0;
        if(now-report>=30000000LL){uint32_t u,d,native,output;pmm_audio_stats(&u,&d);pmm_audio_counts(&native,&output);ESP_LOGI(TAG,"[POKEMON_MINI_PERF] frames=%lu audio_underruns=%lu audio_dropped=%lu native=%lu output=%lu internal=%u PSRAM=%u",(unsigned long)total,(unsigned long)u,(unsigned long)d,(unsigned long)native,(unsigned long)output,(unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),(unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));report=now;}
        cl_pm_report(false);vTaskDelay(cl_pm_ticks(off?10:cl_dm44_rate()?2:4));
    }
    cl_pm_end();pm_hold(s_pm_ui,true);pmm_audio_enable(false);cl_stop_workers();
    if(p->failed&&!err)err="MINX CORE FAULT - SAVE KEPT";
    if(!err){pmm_core_keys(0);if(!pmm_core_save(g->state)||!cx_write(g))err="SAVE FAILED - CHECK SD";else save_error=false;}
    if(save_error&&!err)err="AUTOSAVE FAILED";
    rtc_save_time();
    int capture=pmm_capture_save(CL_BASE "pokemonbreeder_native.wav",CL_BASE "pokemonbreeder_output.wav");
    if(capture)ESP_LOGI(TAG,"[PMM_AUDIO_NATIVE05] capture=%d",capture);
done:
    if(live)pmm_core_stop();
    if(touch_on)gpio_set_level(BSP_LCD_TOUCH_RST,0);
    free(bios);if(g){free(g->rom);free(g->state);free(g->verify);free(g);}free(p);
    if(owned){cl_idle_panel_restore(&off,&relight);cl_end_display();}
    if(err&&!s_power_req)cl_msg("POKEMON BREEDER",err,"CHECK SD / USB LOG");
    s_pmm_b_hold_inhibit=false;
}
