/* Dedicated Devilgotchi R55 host adapter. Included in Vintage UI only.
 * The ROM owns every gameplay decision. UI owns runtime, LCD and file I/O.
 * No worker shares the guest state; audio uses an immutable bank or the tone queue. */
#include "devil_bridge.h"
#include "devil_pcm.h"
#include "devil_piezo_ref.h"
#include "psa/crypto.h"
#include <math.h>
#include <time.h>
#define DEVIL_PATH CL_BASE "roms/Devilgotchi.tnx"
#define DEVIL_SAVE CL_BASE "saves/Devilgotchi_R55.sav"
#define DEVIL_HZ 1048576u
#define DEVIL_SETTINGS_ID 200 /* independent of Epson and CX game IDs */
enum {DEVIL_PIEZO,DEVIL_JAVA_MIDI,DEVIL_PHYSICAL_R53,DEVIL_BLACK};
static const char *const devil_sources[]={"PIEZO","JAVA MIDI","PHYSICAL PIEZO R53","BLACK MFI"};
static unsigned devil_setting(const char *key,unsigned fallback){
    nvs_handle_t nvs;int32_t v=(int32_t)fallback;
    if(nvs_open("settings",NVS_READONLY,&nvs)==ESP_OK){if(nvs_get_i32(nvs,key,&v)!=ESP_OK)v=(int32_t)fallback;nvs_close(nvs);}
    return v>=0&&v<=(!strcmp(key,"dvaudio")?3:1)?(unsigned)v:fallback;
}
static bool devil_setting_save(const char *key,unsigned v){
    nvs_handle_t nvs;if(nvs_open("settings",NVS_READWRITE,&nvs)!=ESP_OK)return false;
    bool ok=nvs_set_i32(nvs,key,(int32_t)v)==ESP_OK&&nvs_commit(nvs)==ESP_OK;nvs_close(nvs);return ok;
}
static uint64_t devil_ns(uint64_t cycles){return (cycles/DEVIL_HZ)*1000000000ULL+(cycles%DEVIL_HZ)*1000000000ULL/DEVIL_HZ;}
static void devil_audio_edge(uint64_t cycles,uint8_t midi,void *arg){
    const uint64_t base=*(const uint64_t *)arg;
    unsigned hz=midi?(unsigned)(440.0*pow(2.0,((double)midi-69.0)/12.0)+0.5):0;
    tone_push(devil_ns(cycles>=base?cycles-base:0),hz);
}
/* Native frame and icon state are latched together by the bridge at HALT.
 * Art is a host-only overlay; no writes to the guest RAM. */
typedef struct {const uint16_t *bg;const uint8_t *mask,*hd;const uint32_t *rows;unsigned icons;bool wallpaper,fullscreen,guide;} devil_draw_ctx;
static const uint32_t d54_hints[7][5]={{0x6572760u,0x1525210u,0x2527220u,0x4525240u,0x3725230u},{0x322700u,0x555100u,0x555300u,0x555100u,0x322100u},{0x752600u,0x175100u,0x377500u,0x155500u,0x755600u},{0x149c580u,0x1d44440u,0x1dcc440u,0x1d44440u,0x155dd80u},{0x523300u,0x555500u,0x273300u,0x255100u,0x255100u},{0x352500u,0x575500u,0x577700u,0x575500u,0x355500u},{0x1d59c40u,0x944840u,0x9d4840u,0x954840u,0x959dc0u}};

/* Render directly on the physical LCD154 grid. 240/32 = 7.5, so
 * successive cells have 8 or 7 physical pixels, never a missing paper gap.
 * The 480x480 transport receives identical 2x2 blocks, not a rescaled sprite. */
static inline int devil_full_edge(int cell){return (15*cell+1)/2;}
static inline unsigned devil_full_alpha(int w,int h,int x,int y){
    if(x==w-1||y==h-1)return 0;
    bool ex=x==0||x==w-2,ey=y==0||y==h-2;
    if(ex&&ey)return 40;
    if(x==0||y==0)return 54;
    if(ex||ey)return 59;
    return 64;
}
static uint16_t devil_pixel(const devil_draw_ctx *d,int X,int Y){
    int x=X/2,y=Y/2;
    if(d->guide&&y>=3&&y<13&&x>=88&&x<152&&(d->icons&127u)){
        unsigned bit=(unsigned)__builtin_ctz(d->icons&127u);
        if((d54_hints[bit][(y-3)/2]>>((x-88)/2))&1u)return cl_ink();
    }
    if(d->fullscreen&&y>=60&&y<180){
        int dx=x,dy=y-60,cx=dx*2/15,cy=dy*2/15;
        int lx=devil_full_edge(cx),ly=devil_full_edge(cy);
        int w=devil_full_edge(cx+1)-lx,h=devil_full_edge(cy+1)-ly;
        int bx=CL_X+dx*CL_DOT_W/240,by=CL_Y+dy*CL_DOT_H/120;
        uint16_t paper=cl_paper_at(d->bg,d->wallpaper,bx,by);
        uint16_t ink=((d->rows[cy]>>cx)&1u)?cl_ink():cl_ghost(paper);
        unsigned a=devil_full_alpha(w,h,dx-lx,dy-ly);
        return a==64?ink:a?cl_mix64(paper,ink,a):paper;
    }
    uint16_t paper=cl_paper_at(d->bg,d->wallpaper,x,y);
    if(!d->fullscreen&&x>=CL_X&&x<CL_X+CL_DOT_W&&y>=CL_Y&&y<CL_Y+CL_DOT_H){
        unsigned dx=(unsigned)(x-CL_X),dy=(unsigned)(y-CL_Y);
        bool active=(d->rows[dy/CL_PITCH]>>(dx/CL_PITCH))&1u;
        return cl_dot_color(paper,active?cl_ink():cl_ghost(paper),CL_PITCH,dx%CL_PITCH,dy%CL_PITCH);
    }
    if((y>=16&&y<60)||(y>=180&&y<224)){
        unsigned k=(unsigned)x/60u+(y>=180?4u:0u);int xx=x-cl_ix(k),yy=y-cl_iy(k);
        if(xx>=0&&xx<CL_ICON_SIZE&&yy>=0&&yy<CL_ICON_SIZE){
            unsigned a=d->hd?d->hd[(k*CL_ICON_SIZE+yy)*CL_ICON_SIZE+xx]:cl_icon_alpha(d->mask,k,xx,yy);
            if(a>64u)a=64u;
            if(!(d->icons&(1u<<k)))a=(a*11u+32u)/64u;
            return cl_mix64(paper,cl_ink(),a);
        }
    }
    return paper;
}
static bool devil_draw_rect(void *arg,int x0,int y0,int x1,int y1){
    const devil_draw_ctx *d=arg;
    if(x1<=x0||x0<0||x1>CL_W||y0<0||y1>CL_H||y1<=y0)return false;
    int X0=2*x0,Y0=2*y0,X1=2*x1,Y1=2*y1;
    /* cl_dirty emits logical dot-aligned rectangles and icon rectangles.
     * Remap only matrix rectangles; full-screen and icons remain unchanged. */
    if(d->fullscreen&&x0>=CL_X&&x1<=CL_X+CL_DOT_W&&y0>=CL_Y&&y1<=CL_Y+CL_DOT_H){
        X0=2*devil_full_edge((x0-CL_X)/CL_PITCH);X1=2*devil_full_edge((x1-CL_X)/CL_PITCH);
        Y0=120+2*devil_full_edge((y0-CL_Y)/CL_PITCH);Y1=120+2*devil_full_edge((y1-CL_Y)/CL_PITCH);
    }
    int w=X1-X0,step=(STRIP_BYTES/(w*2))&~1;if(step<2)return false;
    for(int Y=Y0;Y<Y1;Y+=step){
        int end=Y+step<Y1?Y+step:Y1;uint16_t *p=s_strip;
        for(int yy=Y;yy<end;yy+=2){
            /* Use 2x2 identical pixels for the LCD154 hardware downsampler. */
            uint16_t *line=p;
            for(int x=X0;x<X1;x+=2){uint16_t v=cl_wire(devil_pixel(d,x,yy));*p++=v;*p++=v;}
            memcpy(p,line,(size_t)w*sizeof(uint16_t));p+=w;
        }
        if(esp_lv_adapter_dummy_draw_blit(s_disp,X0,Y,X1,end,s_strip,true)!=ESP_OK)return false;
    }
    return true;
}
/* Piezo has its own four modes; MIDI keeps its existing NVS setting. */
static unsigned devil_piezo_filter_load(void){
    nvs_handle_t nvs;int32_t v=3;
    if(nvs_open("settings",NVS_READONLY,&nvs)==ESP_OK){
        if(nvs_get_i32(nvs,"dvpfilter",&v)!=ESP_OK)v=3;
        nvs_close(nvs);
    }
    return v>=0&&v<=3?(unsigned)v:3u;
}
static void devil_audio_pause(devil_session *d,bool pcm){
    devil_ref_set(false);
    devil_set_midi(d,NULL);if(pcm){d48_submit(-1,0);d48_detach();while(d48_busy())vTaskDelay(1);}
    tone_reset();publish_cycles(0);
}
static void devil_audio_resume(devil_session *d,const uint8_t *bank,bool pcm,unsigned audio,uint64_t *base){
    tone_reset();publish_cycles(0);
    unsigned filter=pcm?cl_audio_load(audio==DEVIL_PHYSICAL_R53?"devilpie":"devilgotchi"):devil_piezo_filter_load();
    devil_set_voice(d,audio==DEVIL_JAVA_MIDI||audio==DEVIL_BLACK);
    cl_audio_apply("devilgotchi",filter<3u?filter:CL_AUDIO_ENHANCED);
    if(pcm)d48_set_filter(filter);
    devil_ref_set(!pcm && filter==3u);
    if(pcm){d54_attach(bank,audio==DEVIL_BLACK?2u:audio==DEVIL_PHYSICAL_R53?1u:0u);devil_set_midi(d,d48_submit);}else devil_audio_edge(*base,devil_pitch(d),base);
}
/* Separate preference: the Java MIDI filters remain the three existing modes. */
static void devil_filter_menu(unsigned audio){
    if(audio!=DEVIL_PIEZO){const char *slug=audio==DEVIL_PHYSICAL_R53?"devilpie":"devilgotchi";cl_audio_apply(slug,cl_audio_load(slug));cl_audio_menu(slug);return;}
    const char *const modes[]={"ORIGINAL","FILTERED","ENHANCED","REAL PIEZO"};
    unsigned current=devil_piezo_filter_load();
    int r=run_list("PIEZO FILTER",modes,4,(int)current);
    if(r<0||r>3||s_power_req||r==(int)current)return;
    if(!devil_setting_save("dvpfilter",(unsigned)r)){
        cl_msg("AUDIO MODE","SETTING SAVE FAILED",NULL);return;
    }
    cl_audio_apply("devilgotchi",r<3?(unsigned)r:CL_AUDIO_ENHANCED);
}
static uint32_t devil_wall_time(void){
    time_t t=time(NULL);
    return t>=1577836800 && (uint64_t)t<=UINT32_MAX?(uint32_t)t:0u;
}
static uint8_t *devil_bank_load(unsigned mode){
    if(mode==DEVIL_PIEZO)return NULL;
    const char *ext=mode==DEVIL_BLACK?"mfi":mode==DEVIL_PHYSICAL_R53?"pie":"pcm";
    uint32_t crc=mode==DEVIL_BLACK?D54_BLACK_CRC:mode==DEVIL_PHYSICAL_R53?D53_PIEZO_CRC:D48_CRC;
    uint8_t *p=cl_optional_art("devilgotchi",ext,"TCD1",D48_BANK_BYTES);
    if(p&&cl_crc32(p,D48_BANK_BYTES)!=crc){free(p);p=NULL;}
    return p;
}
static bool devil_commit_save(devil_session *d){
    devil_stamp(d,devil_wall_time());
    return devil_save(d,DEVIL_SAVE);
}
static int devil_quick_menu(devil_session *d,bool *wallpaper,bool *fullscreen,unsigned *audio,uint8_t **bank){
    s_vlcd_direct=true;pm_hold(s_pm_ui,true);cl_release_keys();int sel=0,action=CL_RESUME;
    while(!s_power_req){
        char pal[40],timing[32],snd[32],filter[32];snprintf(pal,sizeof pal,"PALETTE: %s",cl_pal_names[cl_pal_selected]);
        cl_timing46_label(timing,sizeof timing);snprintf(filter,sizeof filter,"FILTER: %s",*audio==DEVIL_PIEZO?(devil_piezo_filter_load()==3u?"REAL PIEZO":cl_audio_names[devil_piezo_filter_load()]):cl_audio_names[cl_audio_load(*audio==DEVIL_PHYSICAL_R53?"devilpie":"devilgotchi")]);snprintf(snd,sizeof snd,"AUDIO: %s",devil_sources[*audio]);
        const char *const items[]={"RESUME","SAVE & EXIT",*wallpaper?"WALLPAPER: ON":"WALLPAPER: OFF","BRIGHTNESS","SOUND",pal,"RESET ROM",snd,timing,*fullscreen?"SIZE: FULL SCREEN":"SIZE: ORIGINAL",filter,devil_fast(d)?"ANIMATION: JAVA":"ANIMATION: PHYSICAL","JAVA MENU",devil_offline(d)?"OFFLINE TIME: ON":"OFFLINE TIME: OFF","SUSPEND","EZTOOLS"};
        int r=run_list("DEVILGOTCHI",items,16,sel);if(r<=0)break;sel=r;
        if(r==1){action=CL_EXIT;break;}
        if(r==2){unsigned v=!*wallpaper;if(devil_setting_save("dvwall",v))*wallpaper=v;else cl_msg("WALLPAPER","SETTING SAVE FAILED",NULL);}
        else if(r==3)brightness_edit();else if(r==4)sound_edit();else if(r==5)cl_palette_menu(DEVIL_SETTINGS_ID);
        else if(r==6){const char *const confirm[]={"CANCEL","RESET / NEW GAME"};if(run_list("RESET ROM?",confirm,2,0)==1&&!s_power_req){action=CL_RESET;break;}}
        else if(r==7){
            int a=run_list("AUDIO SOURCE",devil_sources,4,(int)*audio);
            if(a>=0&&a<4&&(unsigned)a!=*audio&&!s_power_req){
                uint8_t *replacement=devil_bank_load((unsigned)a);
                if(!replacement&&a!=DEVIL_PIEZO)cl_msg("AUDIO MODE","MISSING / CRC / RAM","CHECK SD FILES");
                else if(!devil_setting_save("dvaudio",(unsigned)a)){free(replacement);cl_msg("AUDIO MODE","SETTING SAVE FAILED",NULL);}
                else{free(*bank);*bank=replacement;*audio=(unsigned)a;}
            }
        }else if(r==8)cl_dm44_menu(DEVIL_SETTINGS_ID);
        else if(r==9){const char *const sizes[]={"ORIGINAL","FULL SCREEN"};int a=run_list("DISPLAY SIZE",sizes,2,*fullscreen?1:0);if(a>=0&&a<2&&!s_power_req){if(devil_setting_save("dvsize2",(unsigned)a))*fullscreen=a!=0;else cl_msg("DISPLAY SIZE","SETTING SAVE FAILED",NULL);}}
        else if(r==10)devil_filter_menu(*audio);
        else if(r==11){const char *const modes[]={"PHYSICAL (500 ms)","JAVA (400 ms)"};int a=run_list("ANIMATION SPEED",modes,2,devil_fast(d)?1:0);if(a>=0&&a<2&&!s_power_req)devil_set_speed(d,a==1);}
        else if(r==12){devil_menu_key(d);break;}
        else if(r==13){
            const char *const choices[]={"OFF","ON - USE REAL TIME"};
            int k=run_list("OFFLINE TIME",choices,2,devil_offline(d)?1:0);
            if(!s_power_req&&k>=0&&k<=1)devil_offline_enable(d,k==1,devil_wall_time());
        }
        else if(r==14){
            const char *const resume[]={"RESUME"};
            uint32_t start=devil_wall_time();
            devil_stamp(d,start);
            run_list("SUSPENDED",resume,1,0);
            if(!s_power_req){devil_app_resume(d);if(!devil_elapsed(d,devil_wall_time()))cl_msg("OFFLINE TIME","INTERVAL TOO LONG",NULL);}
            break;
        }
        else if(r==15){
            const char *const tools[]={"EZCARE","EZGROW","BACK"};
            int e=run_list("EZTOOLS",tools,3,0);
            if(e>=0&&e<2&&!s_power_req){
                if(devil_eztools(d,(unsigned)e+1u)){
                    if(e==1)cl_msg("EZGROW","NEXT NATIVE MINUTE",NULL);
                    break;
                }
                cl_msg("EZTOOLS","NOT AVAILABLE NOW","RETURN TO ROOM");
            }
        }
        cl_release_keys();
    }
    cl_release_keys();s_vlcd_direct=false;if(action!=CL_EXIT&&!s_power_req)pm_hold(s_pm_ui,false);return s_power_req?CL_EXIT:action;
}
static void devil_play(void){
    if(s_emu_running||s_t18||s_emu){cl_msg("DEVILGOTCHI","OTHER CORE ACTIVE",NULL);return;}
    uint8_t *rom=heap_caps_malloc(DEVIL_ROM_BYTES,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!rom){cl_msg("DEVILGOTCHI","NOT ENOUGH PSRAM",NULL);return;}
    vp_loader_begin("devilgotchi","DEVILGOTCHI");
    if(!cl_read_exact(DEVIL_PATH,rom,DEVIL_ROM_BYTES)){vp_loader_end();free(rom);cl_msg("DEVILGOTCHI","ROM MISSING / SIZE","COPY DEVILGOTCHI.TNX");return;}
    vp_loader_step(30);
    uint8_t sha[32];devil_session *d=NULL;
    /* ESP-IDF 6.1 / Mbed TLS 4: same SHA-256 digest through the PSA API. */
    size_t sha_len=0;
    if(psa_crypto_init()==PSA_SUCCESS &&
       psa_hash_compute(PSA_ALG_SHA_256,rom,DEVIL_ROM_BYTES,sha,sizeof sha,&sha_len)==PSA_SUCCESS &&
       sha_len==sizeof sha)d=devil_open(rom,DEVIL_ROM_BYTES,sha);
    if(!d){vp_loader_end();free(rom);cl_msg("DEVILGOTCHI","TNX INVALID / RAM LOW","CHECK USB LOG");return;}
    mkdir(CL_BASE "saves",0777);
    bool restored=devil_restore(d,DEVIL_SAVE);
    vp_loader_step(65);
    /* Ignore legacy or invalid saves. No import, no extra ROM copy. */
    /* TamaNest default for a new life: physical cadence. Restored preferences remain intact. */
    if(!restored)devil_set_speed(d,false);
    uint8_t *art=cl_optional_art("devilgotchi","art","TCA1",CL_ART_BYTES);
    uint8_t *hd=cl_optional_art("devilgotchi","hd2","TCH2",8*CL_ICON_SIZE*CL_ICON_SIZE);
    if(!art){vp_loader_end();free(hd);devil_close(d);free(rom);cl_msg("DEVILGOTCHI","ART MISSING / BAD CRC","COPY R55 SD FILES");return;}
    vp_loader_step(90);vp_loader_end();
    cl_release_keys();if(s_power_req){free(hd);free(art);devil_close(d);free(rom);return;}
    if(restored>0&&!devil_elapsed(d,devil_wall_time()))cl_msg("OFFLINE TIME","INTERVAL TOO LONG",NULL);
    unsigned audio=devil_setting("dvaudio",DEVIL_PIEZO);
    uint8_t *bank=devil_bank_load(audio);
    if(audio!=DEVIL_PIEZO&&!bank){audio=DEVIL_PIEZO;cl_msg("AUDIO MODE","USING PIEZO","CHECK SD FILES");}
    int64_t next_offline=0;
    bool use_pcm=bank!=NULL;
    bool wallpaper=devil_setting("dvwall",1)!=0,fullscreen=devil_setting("dvsize2",0)!=0;
    cl_pal_selected=cl_palette_load(DEVIL_SETTINGS_ID);cl_pal_yas=false;cl_dm44_load(DEVIL_SETTINGS_ID);
    ESP_LOGI(TAG,"[DEVIL_R55] audio=%s timing=%u full=%d",devil_sources[audio],cl_dm44_rate(),fullscreen);
    s_present_on=false;while(s_presenting)vTaskDelay(1);esp_lv_adapter_set_dummy_draw(s_disp,true);
    s_vlcd_direct=false;s_vintage_native_chords=true;s_chime_req=false;
    snprintf(s_game_file,sizeof s_game_file,"classic/devilgotchi");
    s_game_hz=DEVIL_HZ;s_emu_running=true;
    cl_pm_begin("devilgotchi");pm_hold(s_pm_ui,false);
    uint64_t base=devil_cycles(d),generation=UINT64_MAX;int64_t t0=esp_timer_get_time(),last_save=t0,c_since=0,next_frame=0,low_since=0,report=t0;
    bool full=true,leave=false,panel_off=false,relight=false;cl_idle_panel idle={0};const char *error=NULL;uint32_t sound_seq=0;uint8_t previous_pitch=devil_pitch(d);
    uint32_t last_rows[16]={0};unsigned last_icons=0;bool last_guide=false;
    devil_audio_resume(d,bank,use_pcm,audio,&base);
    ESP_LOGI(TAG,"[DEVIL_R55] %s PSRAM=%u internal=%u",restored?"RESTORED":"NEW",(unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),(unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    vp_begin();
    while(!leave&&!s_power_req&&!devil_fault(d)){
        keys_poll();int64_t now=esp_timer_get_time();uint8_t k=s_keys&7;
        if(k==4){if(!c_since)c_since=now;else if(now-c_since>=2000000LL){
            devil_buttons(d,0);cl_idle_panel_restore(&panel_off,&relight);devil_audio_pause(d,use_pcm);use_pcm=false;
            int action=devil_quick_menu(d,&wallpaper,&fullscreen,&audio,&bank);
            if(action==CL_EXIT){leave=true;break;}
            if(action==CL_RESET){
                if(!devil_reset_game(&d,rom,DEVIL_ROM_BYTES,sha,DEVIL_SAVE)){
                    cl_msg("RESET ROM","RESET FAILED",NULL);cl_release_keys();
                }else{vp_remove("devilgotchi");vp_begin();}
                generation=UINT64_MAX;memset(last_rows,0,sizeof last_rows);last_icons=0;sound_seq=0;
            }
            use_pcm=bank!=NULL;
            /* Host menu pauses the virtual clock, never injects catch-up gameplay. */
            base=devil_cycles(d);t0=esp_timer_get_time();now=t0;last_save=t0;c_since=0;full=true;next_frame=0;idle=(cl_idle_panel){0};
            previous_pitch=devil_pitch(d);devil_audio_resume(d,bank,use_pcm,audio,&base);k=0;
        }}else c_since=0;
        devil_buttons(d,(uint8_t)(((k&1)<<2)|(k&2)|((k&4)>>2)));
        if(devil_take_exit(d)){leave=true;break;}
        if(!k&&devil_offline(d)&&devil_pending_minutes(d)&&now>=next_offline){
            unsigned used=devil_advance(d,16);
            next_offline=now+(used?50000:3000000);
            if(used){base=devil_cycles(d);now=t0=esp_timer_get_time();full=true;next_frame=0;}
        }
        uint64_t elapsed=(uint64_t)(now-t0),target=base+(elapsed/1000000ULL)*DEVIL_HZ+(elapsed%1000000ULL)*DEVIL_HZ/1000000ULL;
        pm_hold(s_pm_emu,true);
        /* 8 bounded slices per UI iteration, absolute target preserves debt. */
        for(unsigned i=0;i<8&&devil_cycles(d)<target&&!devil_fault(d);i++){
            uint64_t old=devil_cycles(d);devil_run(d,target,use_pcm?NULL:devil_audio_edge,&base);if(devil_cycles(d)==old)break;
        }
        pm_hold(s_pm_emu,false);publish_cycles(devil_ns(devil_cycles(d)-base));
        uint8_t pitch=devil_pitch(d);if(pitch!=previous_pitch){if(pitch)++sound_seq;previous_pitch=pitch;}
        bool sleep=cl_idle_tick(&idle,now,k,sound_seq,0,false,panel_off,false,false);
        cl_idle_panel_apply(sleep,&panel_off,&relight,&full,&next_frame,"devilgotchi");
        uint64_t gen=devil_generation(d);
        if(!panel_off&&devil_visual_ready(d)&&(full||gen!=generation)&&now>=next_frame){
            devil_draw_ctx draw={(const uint16_t *)art,art+CL_BG_BYTES,hd,devil_rows(d),devil_icons(d),wallpaper,fullscreen,devil_guide(d)};
            vp_rows(draw.rows,draw.icons==0,cl_ink());
            if(last_guide!=draw.guide||(draw.guide&&last_icons!=draw.icons))full=true;
            const int64_t started=esp_timer_get_time();
            pm_hold(s_pm_disp,true);
            bool ok=cl_dirty(last_rows,draw.rows,last_icons,draw.icons,full,devil_draw_rect,&draw);
            pm_hold(s_pm_disp,false);
            if(ok){memcpy(last_rows,draw.rows,sizeof last_rows);last_icons=draw.icons;last_guide=draw.guide;full=false;generation=gen;if(relight){bsp_display_brightness_set(s_brightness);relight=false;}}else full=true;
            next_frame=started+cl_dm44_period(cl_dm44_rate());
        }
        if(now-last_save>=SAVE_EVERY_S*1000000LL){last_save=now;if(!devil_commit_save(d))ESP_LOGW(TAG,"[DEVIL_R55] autosave failed");}
        if(s_bat_pct>=0&&s_bat_pct<=LOW_BAT_PCT&&!s_bat_chg){if(!low_since)low_since=now;else if(now-low_since>=15000000LL)leave=true;}else low_since=0;
        if(now-report>=30000000LL){report=now;ESP_LOGI(TAG,"[DEVIL_R55] cycles=%llu debt=%llu stack=%u guestSP=%u PSRAM=%u",(unsigned long long)devil_cycles(d),(unsigned long long)(target>devil_cycles(d)?target-devil_cycles(d):0),(unsigned)uxTaskGetStackHighWaterMark(NULL),devil_minsp(d),(unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));}
        cl_pm_report(false);vTaskDelay(1);
    }
    pm_hold(s_pm_ui,true);devil_buttons(d,0);
    if(devil_fault(d)){ESP_LOGE(TAG,"[DEVIL_R55] fault pc=%04x opcode=%04x cycles=%llu guestSP=%u internal=%u PSRAM=%u",devil_pc(d),devil_opcode(d),(unsigned long long)devil_cycles(d),devil_minsp(d),(unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),(unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));error="CORE FAULT";}
    else if(!devil_commit_save(d))error="SAVE FAILED - CHECK SD";
    if(!error)vp_commit("devilgotchi",-1);
    s_vintage_native_chords=false;cl_pm_end();cl_stop_workers();
    devil_audio_pause(d,use_pcm);free(bank);
    cl_pal_selected=0;cl_pal_yas=false;
    rtc_save_time();
    cl_idle_panel_restore(&panel_off,&relight);cl_end_display();free(hd);free(art);devil_close(d);free(rom);
    if(error&&!s_power_req)cl_msg("DEVILGOTCHI",error,"CHECK USB LOG");
}
