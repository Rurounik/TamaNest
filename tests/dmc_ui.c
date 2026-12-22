/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host integration test. Compile the production UI/session with mock BSP,
 * task scheduler and keys. One process = one virtual board.
 */
#include <assert.h>
#include <ctype.h>
#include <sys/stat.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "dmc.h"
#include "../components/pix/pix_cart.h"
#define MALLOC_CAP_SPIRAM 1
#define MALLOC_CAP_8BIT 2
#define TAG "DMC"
#define ESP_LOGI(t,...) ((void)0)
#define ESP_LOGE(t,...) ((void)0)
#define ESP_LOGW(t,...) ((void)0)
#define SCR_W 480
#define SCR_H 480
#define LOW_BAT_PCT 5
#include <math.h>
#include "../main/our_classics/classic_audio.h"
#include "../main/dmc_piezo.h"
#include "../main/penc_feedback.h"
static PencFeedback s_penc_fx;
enum { FX_OFF, FX_GRID, FX_MATRIX, FX_STRIPES, FX_N };
static const int FX_VAL[]={0,1,2,3};
static const char *const LCD_FX_NAME[]={"OFF","GRID","MATRIX","STRIPE"};
static const char *const FILTER_STRENGTH_NAME[]={"1X","2X","3X"};
static int s_lcd_fx=2;
#define STRIP_BYTES 12288
#define AU_PIEZO CL_AUDIO_COUNT
#define AUDIO_RATE 32000
#define BUZZER_AMPLITUDE 10000
#define IC_SCREEN ""
#define IC_GRID ""
#define IC_CHILD ""
#define PET_KEY 0xf81fu
#define IC_SATUR ""
#define IC_ORIENT ""
#define IC_CAMERA ""
#define IC_EXPORT ""
#define IC_SHELL ""
#define IC_EXTRAS ""
#define IC_RESTART ""
static int s_colour=100,s_flip,s_time_warp=1,s_sound=50;
static bool s_lcd_colours,s_clock_sync,s_clk_resync,s_bars_on,s_shell_pic;
static int64_t s_shot_at;
static int s_shot_show;
static uint16_t s_bezel_col,s_shell_rom_col;
static const char *const ORIENT_NAME[]={"TOP","RIGHT","BOTTOM","LEFT"};
#define IC_SIZE ""
#define IC_SUN ""
#define IC_SOUND ""
#define IC_HOME ""
#define IC_AUDIO ""
#define IC_QUICK ""
#define PET_MAGIC 0x31544550u
#define pdMS_TO_TICKS(t) (t)
#define xSemaphoreTake(m,t) pthread_mutex_lock(&(m))
#define xSemaphoreGive(m) pthread_mutex_unlock(&(m))
#define bsp_display_lock(t) ((void)0)
#define bsp_display_unlock() ((void)0)
#define heap_caps_free free
static size_t heap_caps_get_free_size(int k) { (void)k; return 8000000; }
static void *heap_caps_malloc(size_t size, int cap) { (void)cap; return malloc(size); }
static pthread_mutex_t s_ready_mtx=PTHREAD_MUTEX_INITIALIZER;
static uint16_t s_ready[128][128],s_shown[128][128],s_fb[480*480], *s_col_lut;
static int s_display_hz=60,s_colour_timing_hz=40,s_filter_strength=1,s_size_q=12;
static int s_bat_pct=90,s_audio_mode,s_brightness=30;
static bool s_bat_chg,s_low_ack,s_low_exit,s_lcd_off_shown,s_emu_running,s_emu_task_alive;
static void *s_emu_task_h,*s_disp,*s_emu;
static bool s_vlcd_direct,s_t18,s_dmc_active,s_pix_active,mix_pet,s_cls;
static bool dc_has_frame,dc_show_sample;
static void dc_sample_row(uint16_t *row,int y);
static void dc_menu_ink(uint16_t c,uint16_t *ink,uint16_t *gap);
static void dc_shell_preview(void);
static _Atomic uint8_t s_btn_mask;
static uint8_t s_keys;
static uint32_t s_game_hz;
static int64_t s_ui_poke;
static char s_game_file[64],s_loading_name[24];
typedef struct {int x1,y1,x2,y2;} lv_area_t;
typedef struct {uint32_t magic; uint8_t w,h,x,y; uint16_t px[4096];} PetPic;
static PetPic pet,*s_load_pet=&pet;
static int menu_calls,presents,lit=30,pass;
static _Atomic int notes;
static _Atomic uint64_t elapsed;
static int64_t start;
static const char *mask;
static const char *image_path;
#define EXT_RAM_BSS_ATTR
#include "launcher_test.inc"
static void rom_path(char *path,size_t n,const char *name){
    (void)name;snprintf(path,n,"%s",image_path);
}
#define save_path(out,n,f,e) ((void)(f),snprintf(out,n,"test%s",e))
#ifdef DMC_CLOCK_TEST
static int64_t esp_timer_get_time(void);
static void vTaskDelay(int ticks);
static bool shared_time(uint32_t *secs);
#else
static int64_t esp_timer_get_time(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t);
    return ((int64_t)t.tv_sec*1000000+t.tv_nsec/1000)*5;
}
static void vTaskDelay(int ticks){usleep(ticks*200);}
#endif
static void (*worker)(void *);
static pthread_t thread;
static void *thread_main(void *arg){worker(arg);return NULL;}
static bool emu_task_create(void (*fn)(void *),const char *name,int n) {
    (void)name;(void)n;worker=fn;start=esp_timer_get_time();
    return pthread_create(&thread,NULL,thread_main,NULL)==0;
}
static void emu_task_end(void){}
static void publish_cycles(uint64_t ns){elapsed=ns/1000000;}
static void tone_push(uint64_t ns, uint32_t hz){(void)ns;if(hz)notes++;}
#define ESP_OK 0
#define NVS_READONLY 0
#define NVS_READWRITE 1
typedef int nvs_handle_t;
static char prefs[32][16];
static int vals[32],used;
static int nvs_open(const char *s,int k,int *h){(void)k;assert(!strcmp(s,"settings"));*h=1;return ESP_OK;}
static int nvs_get_i32(int h,const char *key,int32_t *v){
    assert(h==1);
    for(int i=0;i<used;i++)if(!strcmp(key,prefs[i])){*v=vals[i];return 0;}
    return 1;
}
static void save_flag(const char *key,int value){
    int i=0;while(i<used && strcmp(key,prefs[i]))i++;
    if(i==used){assert(i<32 && strlen(key)<16);strcpy(prefs[i],key);used++;}
    vals[i]=value;
}
#define nvs_set_i32(h,k,v) save_flag(k,v)
static void erase_flag(const char *key){
    for(int i=0;i<used;i++)if(!strcmp(prefs[i],key)){
        used--;memmove(prefs[i],prefs[used],16);vals[i]=vals[used];return;
    }
}
#define nvs_erase_key(h,k) erase_flag(k)
#define nvs_commit(h) ((void)0)
#define nvs_close(h) ((void)0)

static void list_item(char *o,size_t n,const char *l,const char *v){snprintf(o,n,"%s %s",l,v);}
static void lcd_fx_info(int k){(void)k;}
static int s_opt_y,opt;
static void vlcd_text_small_center(int y,const char *str,int c){(void)y;(void)str;(void)c;}
static int option_pick(const char *title,const char *const *names,int n,int k,void (*info)(int)){
    (void)info;assert(n==4 && k>=0 && k<n);
    if(strstr(title,"AUDIO")){assert(!strcmp(names[3],"PIEZO"));return opt;}
    assert(strstr(title,"LCD EFFECT") && k==FX_MATRIX);return FX_STRIPES;
}
#include "controls_test.inc"
static uint16_t s_strip[STRIP_BYTES/2];
static bool dummy;
static int fail_dma,rect_width,rect_height;
static uint16_t *game_second_strip(void){return malloc(STRIP_BYTES);}
static void esp_lv_adapter_set_dummy_draw(void *d,bool mode){(void)d;assert(dummy!=mode);dummy=mode;}
static int panel_cmd(int cmd){assert(dummy && !cmd);return ESP_OK;}
static void panel_fill_black(int x,int y,int xe,int ye){
    assert(dummy && !x && !y && xe==480 && ye==480);memset(s_fb,0,sizeof s_fb);
}
static int esp_lv_adapter_dummy_draw_blit(void *d,int x,int y,int xe,int ye,uint16_t *buf,bool wait){
    (void)d;assert(dummy && x>=0 && y>=0 && xe<=480 && ye<=480);
    assert(!((x|y|xe|ye)&1) && x<xe && y<ye && (xe-x)*(ye-y)<=STRIP_BYTES/2);
    if(fail_dma && !wait){fail_dma=0;return 1;}
    rect_width=xe-x;rect_height=ye-y;
    for(int j=y;j<ye;j++)for(int i=x;i<xe;i++)s_fb[j*480+i]=__builtin_bswap16(*buf++);
    presents++;return ESP_OK;
}
static void bsp_display_brightness_set(int v){lit=v;}
static void assert_home_menu(void);
static int64_t next_press;
static uint16_t native_settings[DMC_HEIGHT*DMC_PITCH];
static int opens;
static const char *edit_keys;
static void check_display_list(void);
static void check_editor(void);
static int run_list(const char *title,const char *const *items,int n,int sel){
    assert(dummy && s_vlcd_direct && s_dmc_active && sel>=0 && sel<n);
    if(strstr(title,"QUICK") && next_press){
        assert_home_menu();
        next_press=0;
        if(++opens==1)return 0; // resume, release, then open a second time
    }
    const int cmd[]={3,0,4,2,3,3,1,4,5,-1,4,5,7,10,10};
    assert(menu_calls<15);
    if(strstr(title,"QUICK")){assert(n==11 && strstr(items[3],"DISPLAY") && strstr(items[4],"BORDER") && strstr(items[5],"GAME"));}
    else if(strstr(title,"SIZE")){assert(n==5 && sel==3);}
    else {
        assert(strstr(title,"DISPLAY") && n==6 && strstr(items[4],"SATURATION") && strstr(items[1],"LCD COLOURS"));
        check_display_list();
        if(cmd[menu_calls]==4)edit_keys="bbbbbbc";
    }
    return cmd[menu_calls++];
}
static uint8_t keys_poll(void){
    if(edit_keys){
        check_editor();
        const char c=*edit_keys++;
        assert(c=='a' || c=='b' || c=='c');
        if(c=='c')edit_keys=NULL;
        return c=='a' ? 1 : c=='b' ? 2 : 4;
    }
    int64_t ms=(esp_timer_get_time()-start)/1000;
    assert(ms<30000);
    if(!s_emu_running){s_keys=0;return 0;}
    if(!opens && elapsed<1100){
        // Open the cartridge menu with BC, then hold C on that screen.
        s_keys=elapsed>=250 && elapsed<335 ? 6 : 0;
        return 0;
    }
    if(opens==1){
        // Returning from the launcher must leave the cartridge menu open.
        // Back out with a short C before the next solo C hold.
        static uint64_t resumed;
        if(!resumed)resumed=elapsed;
        const uint64_t t=elapsed-resumed;
        if(t<1300){
            s_keys=t>=250 && t<440 ? 4 : 0;
            return 0;
        }
    }
    if(!next_press)next_press=ms+350;
    s_keys=ms>=next_press ? 4 : 0; // hold solo C until the first draw
    return 0;
}
static void show_error(const char *a,const char *b){fprintf(stderr,"%s %s\n",a,b);abort();}
#define NOOP() ((void)0)
#define brightness_edit NOOP
#define sound_edit NOOP

#define battery_update() false
#define loading_begin NOOP
#define loading_step(lo,hi) NOOP()
#define loading_finish NOOP
#define load_pet_prepare(f) NOOP()

#define tone_reset NOOP
#define low_battery_screen NOOP
static int starts,stops,samples;
static bool connected=true;
static int16_t accel[3]={0,0,8192};
static bool motion_on(void){starts++;return connected;}
static void motion_off(void){stops++;}
static bool motion_sample(int16_t a[3]){samples++;memcpy(a,accel,sizeof accel);return true;}
static const char *substitute(const char *path,uint32_t fp){
    assert(!strcmp(path,dmc_is_penc(fp)?"/sdcard/bios/internal_rom_231024A.bin":"/sdcard/bios/internal_rom_221017A.bin"));
    return mask;
}
#define dmc_open(o,f,b,h,a,r) dmc_open(o,f,substitute(b,h),h,a,r)
#include "../main/mix_now.h"
static int s_pm_peer;
static void esp_pm_lock_acquire(int p){(void)p;abort();}
static void esp_pm_lock_release(int p){(void)p;abort();}
void mix_now_shutdown(void){abort();}
NestNowView digimon_now_poll(uint8_t service,bool open,bool ready,bool aborting,int64_t now){
    (void)service;(void)open;(void)ready;(void)aborting;(void)now;abort();
}
#define GAP_SHADE 20
#define GRAM_W 128
#define GRAM_H 128
static uint16_t *s_shell_raw;
static void skin_shell_prepare(const char *file,int mode){assert(file && mode==1);}
static void shell_load(const char *file){audio_mode_load(file);}
static void skin_shell_free(void){}
static uint16_t shell_at(int x,int y){return s_shell_pic ? (uint16_t)(x*101+y) : s_bezel_col;}
static int clock_minute(void){return 123;}
static bool clock_shown(void){return false;}
static void game_clock_draw(void){}
static void battery_draw(void){}
static void flip_toggle(void){s_flip=(s_flip+1)%4;}
static int seen_border,seen_game;
static void border_menu(void){dc_shell_preview();seen_border++;}
static void game_menu(void){seen_game++;assert(s_audio_mode==AU_PIEZO);}
static void tool_msg(const char *a,const char *b,const uint8_t *p){(void)a;(void)b;(void)p;}
static uint16_t dc_border_px(uint16_t,int,int);
static bool dc_gap(int,int);
static uint16_t lcd_fx_px(uint16_t p,int x,int y){return dc_border_px(p,x,y);}
static bool bezel_at(int x,int y){(void)x;(void)y;return true;}
#ifndef DMC_CLOCK_TEST
static bool shared_time(uint32_t *secs){*secs=0;return false;}
#endif
typedef struct {int year,month,day,hour,minute,second;} rtc_time_t;
static bool rtc_read(rtc_time_t *t,bool *lost){(void)t;(void)lost;return false;}
static bool s_shot_ok,s_shot_bgr,s_shot_inv;
static uint16_t s_shot[128][128];
static void shot_grab(void){memcpy(s_shot,s_shown,sizeof s_shot);s_shot_ok=true;}
#include "panel_test.inc"
#define VL 160
#define XPAL_END 8
#define MENU_GRID_LUT 1
#define colour_fx_on() true
static uint16_t PAL[]={0xb60e,0x5beb,0x0000,0xffff},PAL_GRID[4],XPAL[]={0x4699,0xd5ca,0x5b91,0xcdef};
static uint16_t *s_grid_lut;
static uint8_t s_vlcd[VL*VL];
static int s_ov_text,s_ov_y,s_ovpic_n;
#define ov_pixel(a,b) (0)
#define ovpic_row(...) ((void)0)
static void vlcd_clear(int c){memset(s_vlcd,c,sizeof s_vlcd);}
static void vlcd_rect(int x,int y,int w,int h,int c){
    assert(x>=0 && y>=0 && x+w<=VL && y+h<=VL);
    for(int i=0;i<h;i++)memset(s_vlcd+VL*(y+i)+x,c,w);
}
#include "../main/font_small.h"
static int s_clip_l,s_clip_r=VL;
#define vlcd_text_center(...) ((void)0)
#define vlcd_battery NOOP
#define vlcd_clock NOOP
#define vlcd_title(t) ((void)(t))
#include "menu_test.inc"
#define MENU_HOLD_MS 2000
static unsigned s_nap_ms;
static bool nest_timer_wake;
static bool nest_usb_online(void){return false;}
static bool nest_on_battery(void){return false;}
static bool nest_board_sleep(bool pix,int64_t wake){(void)pix;(void)wake;assert(0);return false;}
static uint8_t nest_input(int64_t now){(void)now;return s_keys&7;}
static void panel_wake_now(void){}
#include "../main/dmc_session.inc"
static int editor_frames;
static void check_display_list(void){
    assert(dc_show_sample && dc_has_frame && s_vlcd_direct);
    vlcd_clear(0);
    vlcd_present();
    assert(s_fb[0]==dc_tint(PAL[0]) && s_fb[2]==dc_dim(dc_tint(PAL[0]),3));
    assert(s_fb[430*480+80]==dc_tint(0x0000));
    assert(s_fb[430*480+180]==dc_tint(0xffff));
    const int z=dc_zoom,h=z==5 ? 100 : 96;
    const int cols=z<=3 ? 96 : 320/z;
    for(int y=0;y<h;y++)for(int x=0;x<cols*z;x++){
        uint16_t raw=s_shown[(96-h/z)/2+y/z][(96-cols)/2+x/z];
        assert(s_fb[(318+y)*480+(480-cols*z)/2+x]==dc_border_px(raw,x,y));
    }
}
static void check_editor(void){
    assert(!dc_show_sample && dc_has_frame && s_vlcd_direct);
    int z=dc_zoom,off=(480-z*96)/2;
    for(int y=0;y<96*z && y+off<436;y+=7)for(int x=0;x<96*z;x+=5){
        uint16_t raw=s_shown[y/z][x/z];
        assert(dc_tint(raw)==dc_rgb(raw));
        assert(s_fb[(off+y)*480+off+x]==dc_border_px(raw,x,y));
    }
    assert(s_fb[436*480+63]==dc_tint(PAL[2]));
    char label[12];snprintf(label,sizeof label,"SAT %d%%",dc_sat);
    assert(5+vlcd_text_small(0,0,label,0,true)<52);
    editor_frames++;
}
static void assert_home_menu(void){
    assert(dc_state()==DC_PAUSED && s_keys==4 && !s_btn_mask);
    assert((esp_timer_get_time()-start)/1000-next_press>=MENU_HOLD_MS);
    if(!opens)assert(!memcmp(native_settings,dmc_screen(dc_guest),sizeof native_settings));
    else assert(dmc_key_mode(dc_guest)==DMC_KEYS_IDLE);
    if(opens>=2){
        // Check the game after leaving Display, then again after reopening
        // the same ROM. Values in the menu alone aren't proof of a redraw.
        assert(dc_lcd && dc_sat==160 && dc_zoom==5 && dc_strength==3 && dc_effect==FX_STRIPES);
        for(int y=0;y<480;y+=7)for(int x=0;x<480;x+=9)
            assert(s_fb[y*480+x]==dc_border_px(s_shown[y/5][x/5],x,y));
    }
}
static void verify_motion(void){
    DcMotion m={0};
    assert(dc_motion_input(&m,false,7,0,0)==7 && !starts);
    assert(dc_motion_input(&m,false,0,250,0)==0 && !starts);
    assert(dc_motion_input(&m,true,0,1000,0)==0 && starts==1 && samples==1);
    assert(dc_motion_input(&m,true,0,5000,4000000)==0 && samples==1);
    for(int t=9;t<89;t+=8)assert(dc_motion_input(&m,true,0,t*1000,t*1000000)==0);
    accel[0]=12000;
    assert(dc_motion_input(&m,true,0,89000,89000000)==0 && samples==12);
    assert(dc_motion_input(&m,true,0,97000,97000000)==DMC_SHAKE);
    assert(dc_motion_input(&m,true,0,102000,102000000)==DMC_SHAKE);
    for(int t=105;t<249;t+=8){
        accel[0]=(t>=193 && t<217) ? -14500 : 0;
        assert(dc_motion_input(&m,true,0,t*1000,t*1000000)==0);
    }
    accel[0]=12000;
    assert(dc_motion_input(&m,true,0,249000,249000000)==0);
    assert(dc_motion_input(&m,true,0,257000,257000000)==DMC_SHAKE);
    assert(dc_motion_input(&m,true,2,265000,265000000)==2);
    for(int t=273;t<393;t+=8){
        accel[0]=(t%16) ? -12000 : 14000;
        assert(dc_motion_input(&m,true,0,t*1000,t*1000000)==0);
    }
    accel[0]=0;
    assert(dc_motion_input(&m,false,0,393000,393000000)==0 && stops==1);
    m=(DcMotion){0};
    connected=false;
    assert(dc_motion_input(&m,true,7,50000,49000000)==DMC_SHAKE);
    assert(dc_motion_input(&m,true,7,100000,99000000)==0 && starts==2);
    assert(dc_motion_input(&m,true,3,105000,104000000)==0);
    assert(dc_motion_input(&m,true,0,140000,139000000)==0);
    assert(dc_motion_input(&m,true,7,180000,179000000)==DMC_SHAKE);
    assert(dc_motion_input(&m,false,4,181000,180000000)==0);
    assert(dc_motion_input(&m,false,0,182000,181000000)==0);
    assert(dc_motion_input(&m,false,4,183000,182000000)==4);
    connected=true;
    puts("PASS PenC motion: contact, polling, jolt suppression, chord, no sensor, release");
}

// Integer-Hz bins over exactly one second, after the attack ramp.
static double dmc_bin(unsigned voice,unsigned bin){
    DmcPiezo osc={0};
    double u=0,v=0;
    for(int i=-32;i<AUDIO_RATE;i++){
        int sample=dc_piezo_sample(&osc,voice,AUDIO_RATE,10000);
        assert(abs(sample)<=30000);
        if(i<0)continue;
        double phi=2*M_PI*bin*i/AUDIO_RATE;
        u+=sample*cos(phi);v+=sample*sin(phi);
    }
    return 2*hypot(u,v)/AUDIO_RATE;
}
static void verify_piezo(void){
    double a=dmc_bin(3948,3948),b=dmc_bin(3948,7896),c=dmc_bin(3948,11844);
    assert(a>9200 && a<9500 && fabs(b/a-.45)<.01 && fabs(c/a-.108)<.01);
    assert(dmc_bin(3948,987)<1);
    double d=dmc_bin(DMC_TONE_PENC|3948,3948);
    assert(fabs(dmc_bin(DMC_TONE_PENC|DMC_TONE_SOFT|3948,3948)/d-.5)<.01);
    assert(fabs(dmc_bin(DMC_TONE_PENC|3948,7896)/d-.505)<.01);
    assert(fabs(dmc_bin(DMC_TONE_PENC|3948,11844)/d-.047)<.01);
    assert(dmc_bin(2792,8376)>4.8*dmc_bin(2792,2792));
    assert(dmc_bin(DMC_TONE_PENC|2792,8376)<1.2*dmc_bin(DMC_TONE_PENC|2792,2792));
    DmcPiezo osc={0};
    unsigned peak=0;
    for(unsigned i=0;i<2;i++)for(unsigned hz=130;hz<=12000;hz+=13){
        unsigned voice=hz | (i?DMC_TONE_PENC:0);
        assert(!dc_piezo_sample(&osc,voice,AUDIO_RATE,0));
        int changed=0;
        for(int n=0;n<128;n++){
            unsigned v=(unsigned)abs(dc_piezo_sample(&osc,voice,AUDIO_RATE,10000));
            if(v)changed++;
            if(v>peak)peak=v;
        }
        assert(changed && peak<=30000);
    }
    for(unsigned i=0;i<40;i++){
        int v=dc_piezo_sample(&osc,0,AUDIO_RATE,10000);
        if(i>=31)assert(!v);
    }
    printf("PASS PCM: menu 3948 Hz, H2/H1 %.3f H3/H1 %.3f, 987 Hz rejected, dual response, sweep peak %u\n",b/a,c/a,peak);
}
static void verify_controls(void){
    verify_piezo();
    int16_t src[256],pcm[256];
    char key[16];audio_key(key,sizeof key,"one.bin");save_flag(key,CL_AUDIO_ORIGINAL);
    s_dmc_active=true;audio_mode_load("one.bin");assert(s_audio_mode==AU_PIEZO);
    assert(!s_clock_sync);
    clock_sync_toggle();assert(s_clock_sync && s_clk_resync);
    audio_mode_load("two.bin");assert(!s_clock_sync && !s_clk_resync);
    audio_mode_load("one.bin");assert(s_clock_sync);
    clock_sync_toggle();audio_mode_load("one.bin");assert(!s_clock_sync);
    render_tone(3948,pcm);
    int changes=0;
    for(int i=1;i<256;i++)if(pcm[i]!=pcm[i-1])++changes;
    assert(changes>200);
    render_tone(0,pcm);for(int i=32;i<256;i++)assert(!pcm[i]);
    opt=0;audio_pick();render_tone(3948 | DMC_TONE_PENC,src);assert(memcmp(pcm,src,sizeof src));
    for(int i=0;i<256;i++)assert(abs(src[i])==5000);
    opt=1;audio_pick();render_tone(7454|DMC_TONE_PENC,pcm);
    opt=2;audio_pick();audio_mode_load("one.bin");assert(s_audio_mode==2);
    render_tone(7454|DMC_TONE_PENC,pcm);
    audio_mode_load("two.bin");assert(s_audio_mode==3);
    for(int mode=0;mode<=AU_PIEZO;mode++){
        s_audio_mode=mode;
        render_tone(0,pcm);
        s_penc_fx.request=2;
        render_tone(0,pcm);
        for(int i=0;i<256;i++)assert(pcm[i]==penc_karakara[i]);
        render_tone(3948|DMC_TONE_PENC,pcm);
        assert(s_penc_fx.pos==512);
        penc_stop(&s_penc_fx);
        render_tone(0,pcm);
        assert(!s_penc_fx.level);
    }
    s_dmc_active=false;audio_mode_load("one.bin");assert(!s_audio_mode);
    audio_mode_load("two.bin");assert(s_audio_mode==2);
    s_pix_active=true;
    audio_mode_load("one.bin");assert(s_audio_mode==CL_AUDIO_ENHANCED && !s_clock_sync);
    opt=3;audio_pick();clock_sync_toggle();
    audio_mode_load("two.bin");assert(s_audio_mode==CL_AUDIO_ENHANCED && !s_clock_sync);
    audio_mode_load("one.bin");assert(s_audio_mode==AU_PIEZO && s_clock_sync);
    opt=2;audio_pick();audio_mode_load("one.bin");assert(s_audio_mode==CL_AUDIO_ENHANCED);
    clock_sync_toggle();s_pix_active=false;
    audio_mode_load("one.bin");assert(!s_audio_mode);
    puts("PASS audio: DMC PIEZO default, 3948 Hz synthesis, envelope, Original, per-ROM NVS");
    static uint16_t lut[65536];s_col_lut=s_grid_lut=lut;
    for(int i=0;i<65536;++i)lut[i]=(uint16_t)~i;
    esp_lv_adapter_set_dummy_draw(s_disp,true);
    for(int y=0;y<96;y++)for(int x=0;x<96;x++)s_ready[y][x]=(uint16_t)(101*y+x*31);
    dc_light=true;
    dc_extra=game_second_strip();
    for(int z=1;z<=5;z++)for(int f=0;f<4;f++)for(int k=1;k<=3;k++){
        dc_zoom=z;dc_effect=f;dc_strength=k;dc_lut=z>1 && f ? s_col_lut : NULL;
        bool force=true;dc_picture=true;
        dc_present(&force);assert(!force);
        int off=(480-z*96)/2;
        for(int y=0;y<480;y++)for(int x=0;x<480;x++){
            uint16_t c=0;
            if(x>=off && x<480-off && y>=off && y<480-off){
                c=s_ready[(y-off)/z][(x-off)/z];
                if(z>1 && f){
                    int a=(x-off)%z,b=(y-off)%z;
                    c=lut[c];
                    if(f==FX_GRID && (a==z-1 || b==z-1)){
                        int g=(z<=3?13:15)-2*(k-1);
                        c=(uint16_t)(((c>>11)*g/16)*2048+((c>>5&63)*g/16)*32+(c&31)*g/16);
                    } else if(f!=FX_GRID)c=r02_lcd_mask(c,a>=(z+1)/2,b>=(z+1)/2,f==FX_MATRIX?2:1,k);
                }
            }
            assert(s_fb[y*480+x]==c);
        }
        int old=presents;
        dc_picture=true;dc_present(&force);assert(presents==old);
        s_ready[95][95]^=1;dc_picture=true;dc_present(&force);
        assert(presents==old+1 && rect_width==z*2 && rect_height==z*2);
    }
    // Pending rows from separate frames must be merged, including the
    // top and bottom partial tiles. Compare each split to a full redraw.
    static uint16_t split[480*480];
    for(int z=1;z<=5;z++)for(int f=0;f<4;f++){
        dc_zoom=z;dc_effect=f;
        bool force=true;dc_picture=true;dc_present(&force);
        unsigned before=presents;
        for(int j=0;j<4;j++){
            int y=(int[]){0,18,57,95}[j];
            int x=(int[]){95,12,78,0}[j];
            dc_rows|=1u<<((y+DMC_LCD_TOP)>>4);
            s_ready[y][x]^=0xf81f;
            s_ready[y][x^1]^=0x5252;
        }
        dc_picture=true;dc_present(&force);
        if(z==5)assert(presents-before==4);
        memcpy(split,s_fb,sizeof split);
        force=dc_picture=true;dc_present(&force);
        assert(!memcmp(split,s_fb,sizeof split));
    }
    puts("PASS panel: accumulated dirty bands, 20 partial vs full draws, four regions");
    fail_dma=1;dc_picture=true;bool full=true;dc_present(&full);
    assert(!full && !dc_extra && !fail_dma);
    dc_light=false;dc_picture=true;dc_present(&full);assert(full && !lit);
    dc_light=dc_picture=true;dc_present(&full);assert(!full && lit==30);
    dc_lut=NULL;s_dmc_active=true;
    for(int z=1;z<=5;z++){
        dc_zoom=z;dc_effect=FX_OFF;
        dc_sat=100;dc_lcd=false;dc_colours();
        assert(!dc_lut && dc_tint(0x241f)==0x241f);
        dc_lcd=true;dc_colours();assert(dc_tint(0)==0x10a3 && dc_tint(0xffff)!=0xffff);
        dc_sat=200;dc_lcd=false;dc_colours();assert(dc_tint(0xead2)!=0xead2);
        s_shell_pic=true;s_bars_on=true;
        dc_stats=0x132;
        dc_picture=full=true;dc_present(&full);
        assert(!full);
        int off=(480-z*96)/2;
        assert(s_fb[off*480+off]==dc_tint(s_ready[0][0]));
        if(z<5){
            assert(s_fb[21*480+45]==dc_tint(shell_at(45,21)));
            int i=(176+3*32+11)*480+20;
            assert(s_fb[i]==dc_tint(0xe987));
            dc_stats=0;dc_bars();assert(s_fb[i]==dc_tint(shell_at(20,i/480)));
        }
        s_shell_pic=s_bars_on=false;
    }
    s_dmc_active=false;s_pix_active=true;
    for(int z=1;z<=3;z++){
        dc_zoom=z;dc_effect=FX_OFF;
        const int off=(480-z*128)/2;
        s_ready[0][0]=0xead2;s_ready[127][127]=0x241f;
        for(int mode=0;mode<3;mode++){
            dc_sat=mode==1 ? 200 : 100;dc_lcd=mode==2;dc_colours();
            dc_picture=full=true;dc_present(&full);assert(!full);
            uint16_t px=s_fb[off*480+off];
            assert(px==dc_tint(0xead2) && (mode ? px!=0xead2 : px==0xead2));
            assert(s_fb[(479-off)*480+479-off]==dc_tint(0x241f));
        }
        s_bars_on=true;dc_stats=0x1000u|6u|(30u<<4);dc_bars();
        assert(s_fb[186*480+24]==dc_tint(0xf2aa));
        assert(s_fb[182*480+455]==dc_tint(0x37ba));
        dc_stats=0x1800u|3u|(50u<<4);dc_bars();
        assert(s_fb[186*480+24]==dc_tint(0x8410));
        assert(s_fb[182*480+455]==dc_tint(0x4208));
        assert(s_fb[278*480+455]==dc_tint(0x37ba));
        dc_stats=0;dc_bars();s_bars_on=false;
    }
    puts("PASS PIX display: 1-3x LCD, saturation, lower edge, status bars");
    s_dmc_active=true;s_pix_active=false;
    dc_zoom=5;dc_lcd=false;dc_sat=100;dc_colours();
    // A/B travel over all 16 saturation levels. Returning to the first
    // value must restore an unmodified picture and avoid an NVS write.
    s_vlcd_direct=true;
    int before=used;
    edit_keys="aaaaa" "bbbbbbbbbbbbbbb" "aaaaaaaaaa" "c";
    dc_saturation_edit();
    assert(!edit_keys && !dc_lut && dc_sat==100 && editor_frames==31 && used==before);
    editor_frames=0;
    dc_lcd=true;dc_sat_set(150);
    assert(dc_lut);
    for(int z=1;z<=5;z++){
        dc_zoom=z;
        for(int fx=0;fx<4;fx++){
            dc_effect=fx;
            dc_show_sample=true;check_display_list();dc_show_sample=false;
            s_shell_pic=true;dc_shell_preview();
            assert(dc_zoom==z);
            dc_zoom=z==5 ? 4 : z;
            assert(s_fb[21*480+43]==dc_border_px(shell_at(43,21),43,21));
            dc_zoom=z;
            s_shell_pic=false;
        }
    }
    dc_preview_frame();memcpy(split,s_fb,sizeof split);
    free(dc_lut);dc_lut=NULL; // force the low-PSRAM fallback
    dc_preview_frame();assert(!memcmp(split,s_fb,sizeof split));
    dc_lcd=false;dc_sat_set(100);
    s_dmc_active=false;vlcd_clear(0);vlcd_present();
    assert(s_fb[0]==lut[PAL[0]] && s_fb[2]==lut[PAL[0]]);
    s_vlcd_direct=false;
    puts("PASS live menu: 16 levels, full scale/FX sweep, borders, low PSRAM and palette isolation");
    char name[80],path[128];
    for(int mode=0;mode<2;mode++){
        s_dmc_active=mode;
        shot_grab();assert(shot_save(name,sizeof name));
        snprintf(path,sizeof path,"screenshots/%s",name);
        FILE *f=fopen(path,"rb");assert(f);
        int w=mode?384:512;
        uint8_t header[54];assert(fread(header,1,54,f)==54);
        assert(header[0]=='B' && header[1]=='M' && (header[18]+256*header[19])==w && (header[22]+256*header[23])==w);
        assert(!fseek(f,0,SEEK_END) && ftell(f)==54+3*w*w);
        fclose(f);remove(path);
    }
    s_dmc_active=false;
    puts("PASS shell at 1x..4x, bars, 5x clipping, independent LCD colours, 200%, BMP 384/512");
    esp_lv_adapter_set_dummy_draw(s_disp,false);
    puts("PASS panel: 60 scale/effect/strength combinations, RGB565, clipping, retry and wake");
}

static void expect_bc(Dmc *d, bool idle){
    DcChords c={0};
    int requests=0;
    assert((dmc_key_mode(d)==DMC_KEYS_IDLE)==idle);
    for(int us=0;us<=40000;us+=5000){
        uint8_t k=dc_chord_keys(&c,dmc_key_mode(d),6,us);
        if(idle){assert(!k || k==DMC_SETTINGS);requests+=k==DMC_SETTINGS;}
        else if(us==40000)assert(k==6);
    }
    assert(requests==idle);
}
static void verify_shortcuts(Dmc *d){
    assert(dmc_save(d,"test.sav")==DMC_OK);
    expect_bc(d,true);
    // Reference only: drive the raw emulated pins directly, bypassing the
    // launcher. Compare BC against the cartridge's original long-C screen.
    assert(dmc_step(d,2600000,4) && dmc_step(d,500000,0));
    assert(dmc_key_mode(d)==DMC_KEYS_GAME);
    memcpy(native_settings,dmc_screen(d),sizeof native_settings);
    expect_bc(d,false);
    const int duration[]={15,80,2600};
    for(int i=0;i<3;i++){
        assert(dmc_resume(d,"test.sav")==DMC_OK);
        DcChords c={0};
        DcHostKeys host={0};
        int requests=0;
        for(int ms=0;ms<duration[i]+700;ms+=5){
            const uint8_t raw=dc_game_keys(&host,ms<duration[i] ? 6 : 0,ms*1000);
            const uint8_t k=dc_chord_keys(&c,dmc_key_mode(d),raw,ms*1000);
            assert(!k || k==DMC_SETTINGS);
            requests+=k==DMC_SETTINGS;
            assert(dmc_step(d,5000,k));
            if(ms==195)assert(dmc_key_mode(d)==DMC_KEYS_GAME);
        }
        assert(requests==1 && !memcmp(native_settings,dmc_screen(d),sizeof native_settings));
        // A short C still backs out, without opening the TamaNest menu.
        for(int ms=0;ms<900;ms+=5){
            const uint8_t raw=dc_game_keys(&host,ms<100 ? 4 : 0,ms*1000);
            const uint8_t k=dc_chord_keys(&c,dmc_key_mode(d),raw,ms*1000);
            assert(dmc_step(d,5000,k));
        }
        assert(dmc_key_mode(d)==DMC_KEYS_IDLE);
    }
    assert(dmc_resume(d,"test.sav")==DMC_OK);
    // The seven selectable icons all share the home screen's scene ID.
    for(int i=0;i<8;i++){
        assert(dmc_step(d,125000,1) && dmc_step(d,475000,0));
        expect_bc(d,i==7);
    }
    assert(dmc_resume(d,"test.sav")==DMC_OK);
    assert(dmc_step(d,125000,2) && dmc_step(d,475000,0));
    expect_bc(d,false); // clock
    assert(dmc_resume(d,"test.sav")==DMC_OK);
    assert(dmc_step(d,150000,7) && dmc_step(d,800000,0));
    expect_bc(d,false); // waiting for BC after ABC
    assert(dmc_step(d,2800000,0));
    expect_bc(d,true);  // native sequence timed out
    assert(dmc_resume(d,"test.sav")==DMC_OK);
}
static void verify_rom_display(Dmc *d,uint32_t fp){
    static uint16_t shown[480*480];
    const uint16_t *src=dmc_screen(d);
    for(int y=0;y<96;y++)memcpy(s_ready[y],src+y*DMC_PITCH,96*2);
    esp_lv_adapter_set_dummy_draw(s_disp,true);
    s_dmc_active=dc_light=true;
    dc_effect=FX_OFF;dc_strength=1;dc_zoom=4;
    int different[4]={0};
    for(int i=0;i<4;i++){
        dc_lcd=i==1;
        dc_sat=(int[]){100,100,50,200}[i];
        dc_colours();
        bool full=true;dc_picture=true;
        dc_present(&full);
        assert(dc_has_frame && !full && !dc_picture);
        for(int y=0;y<96;y++)for(int x=0;x<96;x++){
            const uint16_t raw=src[y*DMC_PITCH+x];
            const uint16_t p=s_fb[(48+y*4)*480+48+x*4];
            assert(s_shown[y][x]==raw && p==dc_rgb(raw));
            different[i]+=raw!=p;
        }
        assert(i ? different[i]>0 : !different[i]);
        memcpy(shown,s_fb,sizeof shown);
        s_vlcd_direct=dc_show_sample=true;
        check_display_list();
        dc_show_sample=false;
        dc_preview_frame();
        assert(!memcmp(shown,s_fb,sizeof shown) && !dc_picture);
        s_vlcd_direct=false;
    }
    printf("PASS colour %08x changed/9216 LCD=%d 50%%=%d 200%%=%d\n",
           (unsigned)fp,different[1],different[2],different[3]);
    dc_lcd=false;dc_sat=100;dc_colours();
    dc_has_frame=s_dmc_active=dc_light=false;
    esp_lv_adapter_set_dummy_draw(s_disp,false);
}
static void verify_thumbnail(const char *file,uint32_t fp){
    Dmc *d=NULL;
    assert(dmc_open(&d,image_path,dmc_is_penc(fp)?"/sdcard/bios/internal_rom_231024A.bin":
        "/sdcard/bios/internal_rom_221017A.bin",fp,dc_alloc,free)==DMC_OK);
    expect_bc(d,false); // cold boot
    bool existing=fp==0xc0f1c9a2u || fp==0xe05f1c5cu || fp==0xd6171aa0u || fp==0x004b3989u || fp==0x8b67f6fbu;
    const char *keys=existing?"..babbaaaaaaaaac..........":"..baaaaaaaaac..........";
    for(const char *k=keys;*k;k++){
        unsigned b=*k=='a'?1:*k=='b'?2:*k=='c'?4:0;
        assert(dmc_step(d,115000,b) && dmc_step(d,285000,0));
    }
    for(int t=0;t<880;t++)assert(dmc_step(d,100000,0));
    if(!dmc_screen_on(d)){
        expect_bc(d,false);
        assert(dmc_step(d,115000,1));
    }
    for(int t=0;t<200;t++){assert(dmc_step(d,5000,0));dmc_take_rows(d);}
    assert(dmc_debug_screen(d));
    verify_shortcuts(d);
    verify_rom_display(d,fp);
    /* A highlights the icon while the pet still walks. Compare the last
     * eligible pose just before B opens the overlay. */
    assert(dmc_step(d,125000,1) && dmc_step(d,475000,0));
    dmc_take_rows(d);
    dc_thumbnail(d,file);
    PetPic before=pet;
    assert(before.magic==PET_MAGIC && before.w<=48 && before.h<=48);
    size_t n=8+2*before.w*before.h;
    size_t transparent=0;
    for(int i=0;i<before.w*before.h;i++)transparent+=before.px[i]==PET_KEY;
    assert(transparent>0 && transparent<before.w*before.h);
    assert(dmc_step(d,125000,2) && dmc_step(d,475000,0));
    dmc_take_rows(d);
    expect_bc(d,false); // Status
    remove("test.pet");
    dc_thumbnail(d,file);
    FILE *f=fopen("test.pet","rb");assert(f);
    assert(fread(&pet,1,n,f)==n && fgetc(f)==EOF && !memcmp(&before,&pet,n));
    fclose(f);remove("test.pet");dmc_close(d);
    memset(&pet,0,sizeof pet);
}
int main(int argc,char **argv){
    assert(argc>=3);mask=argv[1];
    const char *file="plus_color_renamed.bin";
    for(int i=2;i<argc;i++) {
        image_path=argv[i];
        s_ri_n=0;
        const RomInfo *id=rom_info(file);
        const bool pen=dmc_is_penc(id->fp);
        assert(id->known && id->m==(pen?M_PENC:M_DMC) && id->family==4 && dmc_title(id->fp));
        verify_thumbnail(file,id->fp);
        assert(rom_base(file)==id->m && !strcmp(rom_folder_of(file),pen?"PENC":"DMC"));
        char name[24];rom_display_name(file,name,sizeof name);
        assert(!strcmp(name,dmc_title(id->fp)));
        int n=s_ridx_reads;
        s_ridx[s_ridx_n-1].fp=0; // simulate an old RIX1 record
        s_ri_n=0; assert(rom_info(file)->known && s_ridx_reads==n+1);
        rom_idx_save(); s_ridx_n=-1; s_ri_n=0;
        assert(rom_info(file)->known && s_ridx_reads==n+1);
    }
    puts("PASS PET1: transparent native sprite, same file after opening Status");
    puts("PASS launcher: header, title, group, folder and RIX1 cache upgrade");
    verify_motion();
    verify_controls();
    puts("PASS BC matches native settings, C tap returns, icons, clock, Status and ABC timeout");
    for(pass=0;pass<2;pass++){
        presents=0;
        dmc_session(file);
        pthread_join(thread,NULL);
        assert(presents>0 && lit==30 && !s_emu_running && !s_emu_task_alive && !s_btn_mask && !s_game_hz);
        assert(!dc_guest && dc_state()==DC_DONE);
        assert(!dummy && !s_vlcd_direct && !s_dmc_active && !dc_extra);
        assert(dc_zoom==5 && dc_strength==3 && dc_effect==FX_STRIPES);
        assert(!dc_lut && dc_sat==160 && dc_lcd && s_flip==1 && s_time_warp==1);
        if(!pass)assert(menu_calls==14 && seen_border && seen_game);
    }
    // Resume, Save Now, Save and Exit, then Save and Exit on the second launch.
    assert(menu_calls==15 && opens==4 && notes>0 && pet.magic==PET_MAGIC && editor_frames>=7);
    puts("PASS session: C hold at 2s, resume, reopen, display, save, exit and relaunch");
    return 0;
}
