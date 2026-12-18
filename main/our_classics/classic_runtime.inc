/* TamaNest Classic R2k: ESP-IDF adapter. UI task owns display and SD, core 1 owns CPU.
 * Included only in the existing LCD154 menu integration; all Colour paths untouched. */
#if CONFIG_TAMANEST_BOARD_LCD154
#include "epson6200.h"
#include "classic_render.h"
#include "classic_save.h"
#include "santa_policy.h"
#include "classic_motion.h"
#include "classic_input.h"
#include "classic_yas.h"
#include "classic_dm_link.h"
#include "classic_idle_panel.h"
#include "classic_audio.h"
#include "classic_eztools.h"
#ifndef CLASSIC_HOST_TEST
#include "esp_random.h"
#endif
#ifndef CLASSIC_HOST_TEST
extern bool bsp_vintage_touch_point(int *x,int *y);
#endif
enum {CL_SANTA_GAME=15}; /* append only: original game IDs remain stable */
static const struct {const char *name,*slug,*rom;uint32_t crc;bool alt,tap;uint32_t size,osc3;bool digimon;} cl_games[]={
    {"GENJINTCH","genjintch","TamagotchiGenjintch.bin",0xbbf6b4feu,false,true,16384,1060000,false},
    {"MOTHRA","mothra","TamagotchiMothra.bin",0x85e4bee9u,false,false,16384,1060000,false},
    {"ANGEL","angel","TamagotchiAngel.bin",0x87bcb59fu,true,true,16384,1060000,false},
    {"MORINO","morino","TamagotchiMorino.bin",0x647ea772u,true,true,16384,1060000,false},
    {"UMINO","umino","TamagotchiUmino.bin",0xbaae4199u,false,true,16384,1060000,false},
    {"TAMAOTCH (TEST)","tamaotch","TamagotchiTamaotch.bin",0xa491fb55u,false,true,16384,1060000,false},
    {"P1 US","p1us","TamagotchiP1.bin",0x5c864cb1u,true,false,12288,1600000,false},
    {"P1 JAPAN","p1j","TamagotchiP1J.bin",0x15647a14u,true,false,12288,1600000,false},
    {"P2","p2","TamagotchiP2.bin",0x9f97539eu,true,false,12288,1600000,false},
    {"DIGIMON V1 ES","dv1us","DigimonV1ES.bin",0xbd56e590u,false,false,16384,1060000,true},
    {"DIGIMON V1 JAPAN","dv1j","DigimonV1J.bin",0x08ffac1bu,false,false,16384,1060000,true},
    {"DIGIMON V2 JAPAN","dv2j","DigimonV2J.bin",0x19a9e54eu,false,false,16384,1060000,true},
    {"DIGIMON V3 JAPAN","dv3j","DigimonV3J.bin",0x3000cf30u,false,false,16384,1060000,true},
    {"DIGIMON V4 JAPAN","dv4j","DigimonV4J.bin",0x27df4fd6u,false,false,16384,1060000,true},
    {"YASASHII (TEST)","yasashii","TamagotchiYasashii.bin",0x0549477au,false,false,16384,1060000,false},
    [CL_SANTA_GAME]={"SANTACLAUTCHI (TEST)","santa",TN_SANTA_FILENAME,TN_SANTA_CRC,true,false,TN_SANTA_BYTES,1060000,false}
};
#define CL_COUNT ((int)(sizeof cl_games/sizeof cl_games[0]))
#define CL_BASE "/sdcard/classics/"
#include "classic_pet_ui.inc"
#include "classic_power.h"
static portMUX_TYPE cl_mux=portMUX_INITIALIZER_UNLOCKED;
typedef struct {ep_cpu snapshot;ep_state verify;} cl_ui_scratch;
typedef struct {
    ep_cpu cpu; ep_state snap; cl_ui_scratch *ui; cl_video_latch video;
    uint8_t santa_vram[160], santa_lcd_mode; bool santa_frame_ready;
    uint8_t *rom,*art,*hd; uint16_t *alt_bg,*third_bg; unsigned bg_mode; uint16_t *yas_buttons; uint8_t yas_pressed,yas_last_pressed; uint16_t *bg_cache,*icon_cache,*dot_cache; bool cache_wall,cache_valid; unsigned cache_pal;
    uint8_t keys,physical; bool input_paused;volatile bool input_alive; bool fault,motion_pending,motion_cancel; cl_motion motion; unsigned motion_delivered;
    uint32_t seq,rom_crc,sound_seq,rom_size;
    cl_dm_link *dm; bool dm_request,dm_busy;
    const cl_ez_profile *ez_profile; uint8_t ez_request,ez_result;
    uint8_t ez_morino_interval; int64_t ez_morino_deadline;
    int slot,game;
    uint64_t start_ticks;
    uint32_t max_cpu_us,max_lag_us,loops,frame_count,max_draw_us,draw_rects,draw_pixels,frame_skips;
    char save[2][96];
} cl_session;
static void cl_msg(const char *title,const char *l1,const char *l2){
    vlcd_clear(0);vlcd_title(title);vlcd_text_small_center(57,l1,2);if(l2)vlcd_text_small_center(75,l2,2);vlcd_text_center(134,"B:OK C:BACK",1);vlcd_clock();vlcd_battery();vlcd_present();
    while(!(keys_poll()&6)&&!s_power_req)vTaskDelay(pdMS_TO_TICKS(10));
}
static bool cl_read_exact(const char *path,void *ptr,size_t n){FILE *f=fopen(path,"rb");if(!f)return false;bool ok=fread(ptr,1,n,f)==n&&fgetc(f)==EOF&&!ferror(f);fclose(f);return ok;}
/* Fixed menu names, with no ROM CRC check for Digimon V1-V4. */
static size_t cl_dm_rom_size(const char *path){
    FILE *f=fopen(path,"rb");if(!f)return 0;
    long n=-1;if(fseek(f,0,SEEK_END)==0)n=ftell(f);fclose(f);
    return n==EP_ROM_BYTES||n==EP_ROM_EXPANDED_BYTES?(size_t)n:0;
}
/* Disposable cache of generated battle peers, NOT player saves.
 * DM01 identifies the current generation script and ep_state format. */
#define CL_DM_CACHE_MAGIC 0x31304d44u
static bool cl_dm_cache_ready(const ep_state states[2],uint32_t size){
    for(unsigned i=0;i<2;i++)if(!cl_dm_state_valid(&states[i],size)||
        !cl_dm_waiting(&states[i])||states[i].keys)return false;
    return true;
}
static bool cl_dm_cache_read(const char *path,uint32_t size,uint32_t crc,ep_state states[2]){
    FILE *f=fopen(path,"rb");if(!f)return false;
    uint32_t h[5];const unsigned bytes=2*sizeof *states;
    bool ok=fread(h,1,sizeof h,f)==sizeof h&&h[0]==CL_DM_CACHE_MAGIC&&
        h[1]==size&&h[2]==crc&&h[3]==bytes&&fread(states,1,bytes,f)==bytes&&
        fgetc(f)==EOF&&!ferror(f)&&h[4]==cl_crc32(states,bytes)&&cl_dm_cache_ready(states,size);
    fclose(f);return ok;
}
static bool cl_dm_cache_write(const char *path,uint32_t size,uint32_t crc,const ep_state states[2]){
    if(!cl_dm_cache_ready(states,size))return false;
    const unsigned bytes=2*sizeof *states;
    const uint32_t h[5]={CL_DM_CACHE_MAGIC,size,crc,bytes,cl_crc32(states,bytes)};
    FILE *f=fopen(path,"wb");if(!f)return false;
    bool ok=fwrite(h,1,sizeof h,f)==sizeof h&&fwrite(states,1,bytes,f)==bytes&&fflush(f)==0;
    if(fclose(f)!=0)ok=false;
    return ok;
}
/* Load actual SD ROMs, including mods. Cache is shared across all four
 * games and survives restarts. Only missing/changed/invalid peers are generated. */
static bool cl_dm_generate_yield(void){vTaskDelay(1);return !s_power_req;}
static void cl_dm_load_peers(cl_session *g){
    if(!cl_games[g->game].digimon)return;
    g->dm=heap_caps_calloc(1,sizeof *g->dm,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    if(!g->dm){ESP_LOGI(TAG,"[CLASSIC_DM_R3i] peer RAM unavailable");return;}
    g->dm->player_version=(uint8_t)(g->game<=10?0:g->game-10);
    mkdir(CL_BASE "cache",0777);
    unsigned n=0;
    for(unsigned i=0;i<4;i++){
        unsigned game=10+i;char path[96];snprintf(path,sizeof path,CL_BASE "roms/%s",cl_games[game].rom);
        size_t size=cl_dm_rom_size(path);
        if(i==0&&!size){snprintf(path,sizeof path,CL_BASE "roms/%s",cl_games[9].rom);size=cl_dm_rom_size(path);}
        uint8_t *rom=size?heap_caps_malloc(size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT):NULL;
        ep_state *states=NULL;
        if(rom&&cl_read_exact(path,rom,size)){
            states=heap_caps_malloc(2*sizeof *states,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
            if(states){
                const uint32_t crc=cl_crc32(rom,(unsigned)size);
                char cache[112];snprintf(cache,sizeof cache,CL_BASE "cache/dm-v%u-%08lx.bin",i+1,(unsigned long)crc);
                bool ready=cl_dm_cache_read(cache,(uint32_t)size,crc,states);
                if(ready){ESP_LOGI(TAG,"[DM_PEER] V%u loaded from cache",i+1);}
                else{
                    char msg[24];snprintf(msg,sizeof msg,"DIGIMON V%u",i+1);
                    vlcd_clear(0);vlcd_title("PREPARING BATTLES");vlcd_text_small_center(64,msg,2);vlcd_present();
                    ready=cl_dm_generate(&g->dm->peer,rom,(uint32_t)size,states,cl_dm_generate_yield);
                    if(ready){
                        bool cached=cl_dm_cache_write(cache,(uint32_t)size,crc,states);
                        ESP_LOGI(TAG,"[DM_PEER] V%u generated; cache %s",i+1,cached?"written":"unavailable");
                    }
                }
                if(ready){
                    g->dm->roms[i]=rom;g->dm->rom_sizes[i]=(uint32_t)size;g->dm->opponents[i]=states;n++;continue;
                }
            }
        }
        free(states);free(rom);ESP_LOGW(TAG,"[DM_PEER] V%u unavailable: %s",i+1,path);
        if(s_power_req)break;
    }
    if(!n){free(g->dm);g->dm=NULL;}
    if(g->dm){bool visual=dm_sprite_configure(&g->dm->sprite,&g->cpu,g->dm->player_version);
        ESP_LOGI(TAG,"[DM_PEER] versions=%u roster=%u enhanced_sprite=%d",n,n*12u,visual);}
}
static void cl_dm_free_peers(cl_session *g){if(g->dm){for(unsigned i=0;i<4;i++){free(g->dm->roms[i]);free(g->dm->opponents[i]);}free(g->dm);g->dm=NULL;}}
static bool cl_load_art(cl_session *g){char path[96];snprintf(path,sizeof path,CL_BASE "art/%s.art",cl_games[g->game].slug);FILE *f=fopen(path,"rb");if(!f)return false;uint8_t h[16];bool ok=fread(h,1,16,f)==16&&!memcmp(h,"TCA1",4)&&h[4]==240&&h[5]==0&&h[6]==240&&h[7]==0;uint32_t size=0,crc=0;if(ok){memcpy(&size,h+8,4);memcpy(&crc,h+12,4);ok=size==CL_ART_BYTES&&fread(g->art,1,CL_ART_BYTES,f)==CL_ART_BYTES&&fgetc(f)==EOF&&!ferror(f)&&crc==cl_crc32(g->art,CL_ART_BYTES);}fclose(f);return ok;}
static bool cl_asset(const char *slug,const char *ext,const char *magic,void *data,unsigned n){
    char path[112];snprintf(path,sizeof path,CL_BASE "art/%s.%s",slug,ext);FILE *f=fopen(path,"rb");if(!f)return false;
    uint8_t h[16];uint32_t size=0,crc=0;bool ok=fread(h,1,16,f)==16&&!memcmp(h,magic,4)&&h[4]==240&&h[5]==0&&h[6]==240&&h[7]==0;
    if(ok){memcpy(&size,h+8,4);memcpy(&crc,h+12,4);ok=size==n&&fread(data,1,n,f)==n&&fgetc(f)==EOF&&!ferror(f)&&crc==cl_crc32(data,n);}fclose(f);return ok;
}
static void *cl_optional_art(const char *slug,const char *ext,const char *magic,unsigned n){
    void *p=heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(p&&!cl_asset(slug,ext,magic,p,n)){free(p);p=NULL;}return p;
}
/* Per-ROM backgrounds for Digimon, Santaclautchi and TamaOtch. Original TCA1 and icon masks stay intact. */
enum {CL_BG_OFF, CL_BG_CLASSIC, CL_BG_NEW, CL_BG_THIRD};
static unsigned cl_bg_count(const cl_session *g){return g->alt_bg?(g->third_bg?4:3):2;}
static const char *const cl_bg_names[]={"OFF","CLASSIC","NEW"};
static const char *const cl_santa_bg_names[]={"OFF","CLEAN","TEXTURED"};
static const char *const cl_tamaotch_bg_names[]={"OFF","BG1","BG2","BG3"};
static const char *const *cl_bg_labels(const cl_session *g){
    if(g->game==CL_SANTA_GAME)return cl_santa_bg_names;
    if(!strcmp(cl_games[g->game].slug,"tamaotch"))return cl_tamaotch_bg_names;
    return cl_bg_names;
}
static unsigned cl_bg_valid(int32_t mode,const cl_session *g){
    if(mode>=0&&(unsigned)mode<cl_bg_count(g))return (unsigned)mode;
    return CL_BG_CLASSIC;
}
static void cl_bg_key(const cl_session *g,char key[16]){snprintf(key,16,"%s%s",!strcmp(cl_games[g->game].slug,"tamaotch")?"cbg3":"cbg",cl_games[g->game].slug);}
static unsigned cl_bg_load(const cl_session *g,bool wallpaper){
    char key[16];cl_bg_key(g,key);int32_t mode=wallpaper?CL_BG_CLASSIC:CL_BG_OFF;nvs_handle_t nvs;
    if(nvs_open("settings",NVS_READONLY,&nvs)==ESP_OK){int32_t saved;if(nvs_get_i32(nvs,key,&saved)==ESP_OK)mode=saved;nvs_close(nvs);}
    return cl_bg_valid(mode,g);
}
static bool cl_bg_save(const cl_session *g,unsigned mode){
    if(mode>=cl_bg_count(g))return false;
    char key[16];cl_bg_key(g,key);nvs_handle_t nvs;
    if(nvs_open("settings",NVS_READWRITE,&nvs)!=ESP_OK)return false;
    bool ok=nvs_set_i32(nvs,key,(int32_t)mode)==ESP_OK;
    if(ok)ok=nvs_commit(nvs)==ESP_OK;
    nvs_close(nvs);return ok;
}
static const uint16_t *cl_bg_pixels(const cl_session *g){
    if(g->bg_mode==CL_BG_THIRD&&g->third_bg)return g->third_bg;
    return g->bg_mode==CL_BG_NEW&&g->alt_bg?g->alt_bg:(const uint16_t *)g->art;
}
static void cl_bg_apply(cl_session *g,unsigned mode,bool *wallpaper){
    g->bg_mode=cl_bg_valid((int32_t)mode,g);
    *wallpaper=g->bg_mode!=CL_BG_OFF;
    g->cache_valid=false;
    ESP_LOGI(TAG,"[CLASSIC_R3k_DigimonBG09] %s bg=%s new=%d",cl_games[g->game].slug,cl_bg_labels(g)[g->bg_mode],g->alt_bg!=NULL);
}
/* UI-owned scratch; CPU publishes the state under cl_mux. Never advance the guest here. */
static bool cl_santa_ready(cl_session *g){
    portENTER_CRITICAL(&cl_mux);g->ui->snapshot.s=g->snap;portEXIT_CRITICAL(&cl_mux);
    return tn_santa_safe(&g->ui->snapshot.s);
}
static int cl_restore(cl_session *g){
    if(cl_games[g->game].digimon){int r=cl_dm_save_read(g->save[0],g->rom_size,&g->ui->snapshot.s);if(r==1){g->cpu.s=g->ui->snapshot.s;ep_keys(&g->cpu,0);}return r;}
    ep_state *a=&g->ui->snapshot.s,*b=&g->ui->verify;uint32_t sa=0,sb=0;int ra=cl_save_read(g->save[0],g->rom_crc,a,&sa),rb=cl_save_read(g->save[1],g->rom_crc,b,&sb);
    if(g->game==CL_SANTA_GAME){
        if(ra==1&&!tn_santa_safe(a))ra=-1;
        if(rb==1&&!tn_santa_safe(b))rb=-1;
    }
    if(ra!=1&&rb!=1)return ra==0&&rb==0?0:-1;
    if(ra==1&&(rb!=1||sa>=sb)){g->cpu.s=*a;g->slot=0;g->seq=sa;}else{g->cpu.s=*b;g->slot=1;g->seq=sb;}
    ep_keys(&g->cpu,0);return 1;
}
static bool cl_save_now(cl_session *g,bool stopped){
    ep_state *snap=&g->ui->snapshot.s;if(stopped)*snap=g->cpu.s;else{portENTER_CRITICAL(&cl_mux);if(g->dm_busy){portEXIT_CRITICAL(&cl_mux);return false;}*snap=g->snap;portEXIT_CRITICAL(&cl_mux);}
    if(cl_games[g->game].digimon)return cl_dm_save_write(g->save[0],g->rom_size,snap);
    if(g->game==CL_SANTA_GAME&&!tn_santa_safe(snap))return false;
    /* Never write a faulted/invalid state over the last good slot. */
    int slot=g->slot^1;uint32_t seq=g->seq+1;if(!seq)return false;
    bool ok=cl_save_write_buf(g->save[slot],g->rom_crc,snap,seq,&g->ui->verify);
    if(ok){g->slot=slot;g->seq=seq;}
    ESP_LOGI(TAG,"[CLASSIC_SAVE] %s slot=%d seq=%lu %s",cl_games[g->game].slug,slot,(unsigned long)seq,ok?"OK":"FAILED");return ok;
}
static bool cl_is_yas(const cl_session *g){return !strcmp(cl_games[g->game].slug,"yasashii");}
/* CRC-checked roster entries; only these three case-tap ROMs and Tamaotch. */
static bool cl_case_tap(const cl_session *g){return g->game==2||g->game==3||g->game==4;}
static bool cl_sensor_worker(const cl_session *g){return cl_case_tap(g)||g->game==5;}
/* The five sensor-equipped Epson ROMs need their real native A+C/A+B pins.
 * A+B+C is now the optional manual sensor contact (no guest button bits). */
static bool cl_native_chords(int game){return game==0||game==2||game==3||game==4||game==5||game==CL_SANTA_GAME;}
static uint8_t cl_native_key_mask(unsigned k){return (uint8_t)(((k&1)<<2)|(k&2)|((k&4)>>2));}

static void cl_input_task(void *arg){
    /* InputRAM45: the CPU task must be allocated before sensor/keys start. */
    ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
    cl_session *g=arg;const bool yas=cl_is_yas(g),tama=g->game==5,case_tap=cl_case_tap(g),sensor=cl_sensor_worker(g);
    cl_debounce debounce={0};uint8_t touch=0;int64_t next_touch=0,report=0;
    bool was_paused=false,previous_tap=false;unsigned previous_events=0;
    /* This task exclusively owns QMI8658 for these four ROMs. No LCD/SD work. */
    while(s_emu_running){
        int64_t now=esp_timer_get_time();uint8_t raw=0;
        for(int k=0;k<3;k++)if(gpio_get_level(s_key_gpio[k])!=s_key_idle[k])raw|=(uint8_t)(1u<<k);
        raw=key_orient(raw);
        uint8_t stable=cl_debounce_sample(&debounce,raw,now);
        bool paused,gate=true,power=true;portENTER_CRITICAL(&cl_mux);paused=g->input_paused;
        if(tama){gate=cl_tama_gate(&g->snap);power=(g->snap.ram[0x120]|(g->snap.ram[0x121]<<4))==0x0e;}
        portEXIT_CRITICAL(&cl_mux);
        if(yas&&!paused&&now>=next_touch){int x,y;next_touch=now+10000;touch=0;
            if(bsp_vintage_touch_point(&x,&y)){cl_touch_orient(s_flip,&x,&y);touch=cl_yas_touch(x,y);}
        }else if(paused)touch=0;
        if(sensor&&paused!=was_paused){cl_motion_reset(&g->motion);if(paused)cl_motion_suspend(&g->motion);was_paused=paused;}
        const bool tap=sensor&&stable==7;
        bool shaken=false,new_motion=false;
        if(sensor&&!paused){
            if(case_tap)shaken=cl_motion_case_poll(&g->motion,now,stable!=0);
            else shaken=cl_motion_poll(&g->motion,now,stable!=0,power,gate,true);
            new_motion=g->motion.events!=previous_events;
        }
        if(sensor)previous_events=g->motion.events;
        portENTER_CRITICAL(&cl_mux);
        g->physical=stable;
        g->keys=g->input_paused?0:((cl_native_chords(g->game)?(tap?0:cl_native_key_mask(stable)):cl_map_phys(stable,yas))|touch);
        if(sensor){
            if(g->input_paused||!gate||(stable&&!tap)){g->motion_pending=false;g->motion_cancel=true;}
            else if(new_motion||(tap&&!previous_tap))g->motion_pending=true;
            /* Manual A+B+C is a direct original case-contact pin. */
            if(case_tap&&!g->input_paused&&tap)g->keys=8;
        }
        portEXIT_CRITICAL(&cl_mux);
        (void)shaken;previous_tap=tap;
        if(sensor&&now>=report){report=now+30000000LL;
            ESP_LOGI(TAG,"[CLASSIC_IMU_R3h] %s events=%u samples=%u errors=%u reopens=%u xyz=%d,%d,%d gate=%d",cl_games[g->game].slug,g->motion.events,g->motion.samples,g->motion.errors,g->motion.reopens,g->motion.last[0],g->motion.last[1],g->motion.last[2],!paused&&gate);}
        /* Keep the 2 ms input path when active; 5 ms idle permits tickless sleep.
         * Tamaotch keeps its original sampling cadence in the ROM listening window. */
        vTaskDelay(cl_pm_ticks(cl_pm_input_delay(s_pet_asleep,raw||stable||touch||(tama&&gate))));
    }
    if(sensor)cl_motion_close(&g->motion);
    portENTER_CRITICAL(&cl_mux);g->keys=0;g->motion_pending=false;g->motion_cancel=true;g->input_alive=false;portEXIT_CRITICAL(&cl_mux);vTaskDelete(NULL);
}
/* DM Fluid44: no guest clock changes, no asynchronous DMA ownership changes. */
static unsigned cl_dm44_hz=40;
static inline bool cl_dm44_valid(unsigned hz){return hz==0||hz==30||hz==40||hz==50||hz==60||hz==75||hz==90||hz==100||hz==120;}
static inline unsigned cl_dm44_rate(void){return __atomic_load_n(&cl_dm44_hz,__ATOMIC_RELAXED);}
static inline bool cl_dm44_on(bool dm){return dm&&cl_dm44_rate()!=0;}
static inline int64_t cl_dm44_period(unsigned hz){return hz?(1000000LL+hz-1)/hz:16667LL;}
/* Retain the original catch-up budget if a host transfer made us late. */
static inline unsigned cl_dm44_slice(bool active,uint64_t behind,uint64_t threshold){return active&&behind<=threshold?4000u:20000u;}
static inline void cl_dm44_decode(const uint8_t vram[160],uint8_t mode,uint32_t out[16],uint8_t *icons){
    static const uint8_t cols[32]={40,42,44,46,48,50,52,54,58,60,62,64,66,68,70,72,38,36,34,32,30,28,26,24,16,14,12,10,8,6,4,2};
    static const uint8_t offs[4]={81,80,1,0},ic[8]={137,155,157,159,22,20,18,0};
    *icons=0;
    if(mode&8){memset(out,0,16*sizeof *out);return;}
    if(mode&4){memset(out,0xff,16*sizeof *out);*icons=255;return;}
    for(unsigned q=0;q<4;q++){
        uint32_t a=0,b=0,c=0,d=0;
        for(unsigned x=0;x<32;x++){
            uint32_t n=vram[cols[x]+offs[q]],bit=1u<<x;
            if(n&8)a|=bit;
            if(n&4)b|=bit;
            if(n&2)c|=bit;
            if(n&1)d|=bit;
        }
        out[q*4]=a;out[q*4+1]=b;out[q*4+2]=c;out[q*4+3]=d;
    }
    for(unsigned k=0;k<8;k++)if(vram[ic[k]]&(k<4?8:1))*icons|=1u<<k;
}
/* Matrix-only cached path. Read either the inactive OR active cached run,
 * once per cell, rather than reading the inactive line then overwriting it.
 * The last pixel/row of every cell is paper in both caches. */
static inline void cl_dm44_matrix_line(uint16_t *out,const uint16_t *bg,const uint16_t *dots,
                                     uint32_t bits,int x0,int x1,int y){
    const uint16_t *base=bg+y*CL_W;
    const uint16_t *active=dots+(y-CL_Y)*CL_DOT_W;
    for(int x=x0;x<x1;){
        unsigned cell=(unsigned)(x-CL_X)/CL_PITCH;
        int end=CL_X+(int)(cell+1)*CL_PITCH;if(end>x1)end=x1;
        const uint16_t *src=(bits&(1u<<cell))?active+x-CL_X:base+x;
        for(;x<end;x++){uint16_t p=*src++;*out++=p;*out++=p;}
    }
}
static void cl_emu_task(void *arg){
    cl_session *g=arg;ep_cpu *c=&g->cpu;int64_t t0=esp_timer_get_time();uint64_t base=c->s.ticks;
    const bool s56_enabled=g->game==CL_SANTA_GAME && s56_rom(c->rom,c->rom_size);
    uint32_t last_hz=s56_tag(s56_enabled,c->s.sd,c->s.sound_live,ep_hz(c));tone_push(0,last_hz);
    const bool santa=g->game==CL_SANTA_GAME;uint8_t santa_vram[160],santa_mode=0;bool santa_new=false;
    const bool tama=g->game==5,case_tap=cl_case_tap(g),fast=cl_sensor_worker(g)||cl_is_yas(g);cl_tama_edge edge={0};cl_case_contact contact={0};unsigned delivered=0;uint32_t sound_seq=0;
    while(s_emu_running){
        int64_t begin=esp_timer_get_time();uint64_t wanted=base+ep_profile_wall_ticks((uint64_t)(begin-t0),c->osc3);
        /* Bounded chunks, absolute clock; no lost cycles after LCD or SD delays. */
        const bool dm_fast=cl_dm44_on(true)&&!s_pet_asleep&&!s_vlcd_direct&&!(g->dm&&g->dm->active)&&(!cl_games[g->game].digimon||!cl_dm_waiting(&c->s));
        uint64_t lag_ticks=wanted>c->s.ticks?wanted-c->s.ticks:0;
        uint64_t target=c->s.ticks+ep_profile_wall_ticks(cl_dm44_slice(dm_fast,lag_ticks,ep_profile_wall_ticks(12000u,c->osc3)),c->osc3);if(target>wanted)target=wanted;
        uint8_t keys;bool pending,cancel,dm_request;unsigned ez=0;portENTER_CRITICAL(&cl_mux);keys=g->keys;pending=g->motion_pending;cancel=g->motion_cancel;dm_request=g->dm_request&&!g->input_paused;g->dm_request=false;g->motion_pending=g->motion_cancel=false;ez=g->ez_request;portEXIT_CRITICAL(&cl_mux);
        if(ez&&g->ez_profile){
            portENTER_CRITICAL(&cl_mux);
            ez=g->ez_request;bool ez_paused=g->input_paused;
            if(ez){
                g->ez_request=0;
                bool ok=false;
                if(ez_paused&&!keys&&!g->dm_busy&&!g->fault&&!(g->dm&&g->dm->active)){
                    ep_keys(c,0);
                    ok=cl_ez_apply(&c->s,g->ez_profile,ez);
                    if(ok&&ez==CL_EZ_GROW&&g->ez_profile->family==CL_EZ_MORINO){
                        unsigned interval=c->s.ram[0x50];
                        g->ez_morino_interval=(c->s.ram[0x5d]==2&&interval>=1&&interval<=4)?interval:0;
                        g->ez_morino_deadline=begin+600000000LL;
                    }
                }
                if(ok)g->snap=c->s;
                g->ez_result=ok?1:2;
            }
            portEXIT_CRITICAL(&cl_mux);
        }
        if(g->ez_morino_interval){
            if(keys||begin>=g->ez_morino_deadline||g->fault)g->ez_morino_interval=0;
            else cl_ez_morino_follow(&c->s,g->ez_profile,&g->ez_morino_interval);
        }
        if(dm_request&&g->dm&&!keys)ep_keys(c,0);
        if(dm_request&&g->dm&&!keys&&cl_dm_start(g->dm,c,esp_random)){
            portENTER_CRITICAL(&cl_mux);g->dm_busy=true;portEXIT_CRITICAL(&cl_mux);
            ESP_LOGI(TAG,"[DM_PEER] player V%u id=%u vs V%u id=%u cross_sprite=%d",1u+g->dm->player_version,(unsigned)c->s.ram[11],1u+g->dm->peer_version,(unsigned)g->dm->peer_species,g->dm->sprite.engaged);
        }
        if(g->dm&&g->dm->active)keys&=1u; /* No simultaneous local A/B initiation. C remains guest cancel. */
        if(tama){if(cancel||keys)cl_tama_cancel(&edge,c,keys);else if(pending)cl_tama_arm(&edge,c);ep_keys(c,keys|(edge.phase==2?8:0));}
        else if(case_tap){if(cancel||(keys&7))cl_case_cancel(&contact);else if(pending&&!(keys&8)&&cl_case_arm(&contact,c))delivered++;ep_keys(c,keys|cl_case_level(&contact,c));}
        else ep_keys(c,keys);
        if(c->s.ticks<target){pm_hold(s_pm_emu,true);unsigned poll_count=0;while(c->s.ticks<target){
            if((fast||(dm_fast&&!(g->dm&&g->dm->active)))&&!(poll_count++&127u)){
                uint8_t current;portENTER_CRITICAL(&cl_mux);current=g->keys;portEXIT_CRITICAL(&cl_mux);
                if(current!=keys){keys=current;if(tama&&keys)cl_tama_cancel(&edge,c,keys);else {if(case_tap&&(keys&7))cl_case_cancel(&contact);ep_keys(c,keys|(tama&&edge.phase==2?8:0)|(case_tap?cl_case_level(&contact,c):0));}}
            }
            if(tama&&edge.phase&&cl_tama_step_edge(&edge,c,keys)){delivered++;}
            if(case_tap&&contact.until&&c->s.ticks>=contact.until){cl_case_cancel(&contact);ep_keys(c,keys);}
            if(g->dm&&g->dm->active){
                cl_dm_step(g->dm,c);
                if(!g->dm->active){portENTER_CRITICAL(&cl_mux);g->snap=c->s;g->dm_busy=false;portEXIT_CRITICAL(&cl_mux);
                    ESP_LOGI(TAG,"[CLASSIC_DM_R3i] link %s edges=%u/%u",g->dm->success?"OK":"STOP",g->dm->edges[0],g->dm->edges[1]);}
            }else if(g->dm){bool visual=g->dm->sprite.engaged;cl_dm_step(g->dm,c);
                if(visual&&!g->dm->sprite.engaged)ESP_LOGI(TAG,"[DM_PEER] sprite draws=%lu failures=%lu",(unsigned long)g->dm->sprite.draws,(unsigned long)g->dm->sprite.failures);
            }else if(santa){
                bool was_halted=c->s.halt!=0;ep_step(c);
                if(!was_halted&&c->s.halt&&!c->s.illegal&&c->s.sp==0&&c->s.pc==TN_SANTA_HALT_PC&&c->s.npc==TN_SANTA_HALT_PC){
                    memcpy(santa_vram,c->s.vram,sizeof santa_vram);santa_mode=c->s.io[0x71];santa_new=true;
                }
            }else ep_step(c);
            unsigned hz=s56_tag(s56_enabled,c->s.sd,c->s.sound_live,ep_hz(c));if(hz!=last_hz){tone_push(ep_profile_ns(c->s.ticks-base,c->osc3),hz);if(hz)++sound_seq;last_hz=hz;}if(c->s.illegal)break;}pm_hold(s_pm_emu,false);}
        publish_cycles(ep_profile_ns(c->s.ticks-base,c->osc3));
        portENTER_CRITICAL(&cl_mux);g->snap=c->s;g->fault=c->s.illegal!=0;g->motion_delivered=delivered;g->sound_seq=sound_seq;if(santa_new){memcpy(g->santa_vram,santa_vram,sizeof santa_vram);g->santa_lcd_mode=santa_mode;g->santa_frame_ready=true;santa_new=false;}portEXIT_CRITICAL(&cl_mux);
        uint32_t spent=(uint32_t)(esp_timer_get_time()-begin);if(spent>g->max_cpu_us)g->max_cpu_us=spent;
        if(wanted>c->s.ticks){uint64_t lag=ep_profile_ns(wanted-c->s.ticks,c->osc3)/1000;uint32_t bounded=lag>UINT32_MAX?UINT32_MAX:(uint32_t)lag;if(bounded>g->max_lag_us)g->max_lag_us=bounded;}
        g->loops++;if(c->s.illegal){while(s_emu_running)vTaskDelay(pdMS_TO_TICKS(10));break;}
        /* FreeRTOS yields to the same idle/task system as the official emulators. */
        const bool quiet=!keys&&!pending&&!last_hz&&!edge.phase&&!contact.until&&!(g->dm&&g->dm->active);
        vTaskDelay(cl_pm_ticks(cl_pm_emu_delay(s_pet_asleep,quiet,c->s.ticks>=wanted,(tama||dm_fast)?2:5)));
    }
    pm_hold(s_pm_emu,false);s_emu_task_alive=false;vTaskDelete(NULL);
}
typedef struct {cl_session *g;const uint32_t *rows;unsigned icons;bool wallpaper;} cl_draw_ctx;
static bool cl_send_rect(void *opaque,int x0,int y0,int x1,int y1){
    cl_draw_ctx *d=opaque;const uint16_t *bg=cl_bg_pixels(d->g);const uint8_t *mask=d->g->art+CL_BG_BYTES;int w=2*(x1-x0);if(w<=0||x0<0||x1>240||y0<0||y1>240||y1<=y0)return false;
    /* Physical pixels expanded exactly 2x2 through the official 480x480 BSP presenter. */
    int n=(STRIP_BYTES/(w*2))&~1;if(n<2)return false;
    for(int Y=2*y0;Y<2*y1;Y+=n){int Ye=Y+n<2*y1?Y+n:2*y1;uint16_t *o=s_strip;
        for(int yy=Y;yy<Ye;yy+=2){uint16_t *line=o;
            if(cl_is_yas(d->g)){cl_yas_line(o,d->g->bg_cache,d->g->dot_cache,bg,d->rows,d->g->yas_buttons?0:d->icons,x0,x1,yy/2,d->wallpaper);
                if(d->g->yas_buttons||!d->wallpaper){cl_yas_art_line(o,d->g->yas_buttons,bg,d->icons,d->g->yas_pressed,x0,x1,yy/2,d->wallpaper);}
                o+=w;}
            else if(cl_dm44_on(true)&&d->g->bg_cache&&d->g->dot_cache&&x0>=CL_X&&x1<=CL_X+CL_DOT_W&&yy/2>=CL_Y&&yy/2<CL_Y+CL_DOT_H){
                cl_dm44_matrix_line(o,d->g->bg_cache,d->g->dot_cache,d->rows[(yy/2-CL_Y)/CL_PITCH],x0,x1,yy/2);o+=w;
            }
            else if(d->g->bg_cache){cl_cached_line_retro(o,d->g->bg_cache,d->g->icon_cache,d->g->dot_cache,bg,d->wallpaper,mask,d->rows,d->icons,x0,x1,yy/2);o+=w;}
            else for(int x=x0;x<x1;x++){uint16_t c=cl_wire(cl_pixel(bg,mask,d->rows,d->icons,d->wallpaper,x,yy/2));*o++=c;*o++=c;}
            memcpy(o,line,(size_t)w*2);o+=w;}
        if(esp_lv_adapter_dummy_draw_blit(s_disp,2*x0,Y,2*x1,Ye,s_strip,true)!=ESP_OK)return false;
    }d->g->draw_rects++;d->g->draw_pixels+=(uint32_t)((x1-x0)*(y1-y0));return true;
}
static void cl_prepare_cache(cl_session *g,bool wallpaper){
    if(!g->bg_cache||(g->cache_valid&&g->cache_wall==wallpaper&&g->cache_pal==cl_pal_selected))return;
    cl_cache_bg(g->bg_cache,cl_bg_pixels(g),g->art+CL_BG_BYTES,wallpaper);
    if(g->dot_cache)cl_cache_dots(g->dot_cache,cl_bg_pixels(g),wallpaper);
    if(g->icon_cache)cl_cache_icons(g->icon_cache,cl_bg_pixels(g),g->art+CL_BG_BYTES,wallpaper);
    if(g->hd&&g->icon_cache){
        const uint16_t *bg=cl_bg_pixels(g);
        for(unsigned k=0;k<8;k++)for(int y=0;y<CL_ICON_SIZE;y++)for(int x=0;x<CL_ICON_SIZE;x++){
            unsigned j=(k*CL_ICON_SIZE+(unsigned)y)*CL_ICON_SIZE+(unsigned)x;int xx=cl_ix(k)+x,yy=cl_iy(k)+y;
            uint16_t paper=cl_paper_at(bg,wallpaper,xx,yy);unsigned a=g->hd[j];if(a>64)a=64;
            g->bg_cache[yy*240+xx]=cl_wire(cl_mix64(paper,cl_ghost(paper),a));g->icon_cache[j]=cl_wire(cl_mix64(paper,cl_ink(),a));
        }
    }
    g->cache_valid=true;g->cache_wall=wallpaper;g->cache_pal=cl_pal_selected;
}
/* DM Native43: UI-owned, demand-driven presentation. The Classic latch
 * already coalesces guest LCD writes (3 ms stable / 18 ms bound). Do not
 * change CPU ticks, input, links, codec or the other Classic models. */
#define CL_DM_NATIVE43_PERIOD_US 25000LL
static inline bool cl_dm_native43_due(int64_t now,int64_t next,bool changed){
    return changed && (!next || now>=next);
}
static void cl_video_capture(cl_session *g,int64_t now,bool force){
    if(g->game==CL_SANTA_GAME){
        ep_cpu *snapshot=&g->ui->snapshot;bool ready;
        portENTER_CRITICAL(&cl_mux);ready=g->santa_frame_ready;
        if(ready){memcpy(snapshot->s.vram,g->santa_vram,sizeof g->santa_vram);snapshot->s.io[0x71]=g->santa_lcd_mode;}
        portEXIT_CRITICAL(&cl_mux);
        if(ready){uint32_t rows[16];uint8_t icons;ep_frame(snapshot,true,rows,&icons);
            /* Guest HALT is already an atomic frame boundary; no extra debounce. */
            cl_video_sample(&g->video,rows,icons,now,true);}
        return;
    }
    if(cl_dm44_rate()){
        uint32_t rows[16];uint8_t icons;
        if(cl_games[g->game].digimon){
            uint8_t vram[160],mode;
            portENTER_CRITICAL(&cl_mux);memcpy(vram,g->snap.vram,sizeof vram);mode=g->snap.io[0x71];portEXIT_CRITICAL(&cl_mux);
            cl_dm44_decode(vram,mode,rows,&icons);
        }else{
            /* The original decoders read only LCD VRAM and IO. Reuse UI-owned
             * scratch, no new allocations or guest state writes. Yasashii uses
             * six independent lamp registers; never apply the Digimon map. */
            ep_cpu *snapshot=&g->ui->snapshot;
            portENTER_CRITICAL(&cl_mux);
            memcpy(snapshot->s.vram,g->snap.vram,sizeof g->snap.vram);
            memcpy(snapshot->s.io,g->snap.io,sizeof g->snap.io);
            portEXIT_CRITICAL(&cl_mux);
            if(cl_is_yas(g)){ep_frame_yas(snapshot,rows,&icons);icons=cl_yas_lamps(icons);}
            else ep_frame(snapshot,cl_games[g->game].alt,rows,&icons);
        }
        cl_video_sample(&g->video,rows,icons,now,force);return;
    }

    ep_cpu *snapshot=&g->ui->snapshot;portENTER_CRITICAL(&cl_mux);snapshot->s=g->snap;portEXIT_CRITICAL(&cl_mux);uint32_t rows[16];uint8_t icons;if(cl_is_yas(g)){ep_frame_yas(snapshot,rows,&icons);icons=cl_yas_lamps(icons);}else if(cl_games[g->game].digimon)ep_frame_digimon(snapshot,rows,&icons);else ep_frame(snapshot,cl_games[g->game].alt,rows,&icons);
    cl_video_sample(&g->video,rows,icons,now,force);
}
static uint8_t cl_timing46_yas_keys(cl_session *g){
    portENTER_CRITICAL(&cl_mux);uint8_t k=g->keys;portEXIT_CRITICAL(&cl_mux);
    return (uint8_t)(((k&0x80)>>7)|((k&0x40)>>5)|((k&0x20)>>3)|((k&0x10)>>1)|((k&8)<<1)|((k&4)<<3));
}
static bool cl_present(cl_session *g,uint32_t last[16],uint8_t *lasticons,bool full,bool wallpaper){
    const uint32_t *rows=g->video.shown;uint8_t icons=g->video.shown_icons;
    vp_rows(rows,icons==0&&!g->dm_busy,cl_ink());
    if(g->bg_cache&&(!g->cache_valid||g->cache_wall!=wallpaper||g->cache_pal!=cl_pal_selected))full=true;
    if(cl_is_yas(g))g->yas_pressed=cl_timing46_yas_keys(g);
    if(!full&&!memcmp(last,rows,sizeof g->video.shown)&&icons==*lasticons&&g->yas_pressed==g->yas_last_pressed)return true;
    int64_t t0=esp_timer_get_time();cl_prepare_cache(g,wallpaper);
    cl_draw_ctx d={g,rows,icons,wallpaper};pm_hold(s_pm_disp,true);bool ok=cl_is_yas(g)?((g->yas_buttons||!wallpaper)?cl_dirty(last,rows,0,0,full,cl_send_rect,&d):cl_yas_dirty(last,rows,*lasticons,icons,full,cl_send_rect,&d)):cl_dirty(last,rows,*lasticons,icons,full,cl_send_rect,&d);if(ok&&cl_is_yas(g)&&(g->yas_buttons||!wallpaper)&&!full){unsigned change=(*lasticons^icons)|(g->yas_last_pressed^g->yas_pressed);for(unsigned k=0;k<6;k++)if(change&(1u<<k)){int x=80*(k%3),y=k<3?0:180;if(!cl_send_rect(&d,x,y,x+80,y+60)){ok=false;break;}}}pm_hold(s_pm_disp,false);
    if(ok){g->yas_last_pressed=g->yas_pressed;memcpy(last,rows,sizeof g->video.shown);*lasticons=icons;g->frame_count++;}uint32_t us=(uint32_t)(esp_timer_get_time()-t0);if(us>g->max_draw_us)g->max_draw_us=us;return ok;
}
static void cl_release_keys(void){for(;;){keys_poll();if(!s_keys||s_power_req)break;vTaskDelay(pdMS_TO_TICKS(10));}}
/* Per-model NVS preference. No ROM/save data is changed. */
static void cl_palette_key(char key[12],int game){snprintf(key,12,"clp%02u",(unsigned)game);}
static void cl_custom_key(char key[12],int game){strcpy(key,game==101?"cl4101":"cl4102");}
static unsigned cl_palette_load(int game){
    char key[12];cl_palette_key(key,game);int32_t v=0;nvs_handle_t nvs;cl_pal_custom_valid=false;
    if(nvs_open("settings",NVS_READONLY,&nvs)==ESP_OK){
        if(nvs_get_i32(nvs,key,&v)!=ESP_OK)v=0;
        if(cl_pal_four(game)){size_t n=sizeof cl_pal_custom;cl_custom_key(key,game);cl_pal_custom_valid=nvs_get_blob(nvs,key,cl_pal_custom,&n)==ESP_OK&&n==sizeof cl_pal_custom;}
        nvs_close(nvs);
    }
    return cl_pal_load_valid(game,v,cl_pal_custom_valid);
}
/* 8 x 8 physical swatches (Friends/Tama-Go). Only the previous and new selection are
 * repainted after A. B commits this tone to the temporary palette; C cancels. */
static bool cl_swatch_draw(unsigned index,bool selected){
    int x,y,w,h;cl_swatch_rect(index,&x,&y,&w,&h);
    const int vw=2*w,n=(STRIP_BYTES/(vw*2))&~1;
    for(int Y=2*y;Y<2*(y+h);Y+=n){
        int end=Y+n<2*(y+h)?Y+n:2*(y+h);uint16_t *o=s_strip;
        for(int yy=Y;yy<end;yy+=2){uint16_t *line=o;int dy=yy/2-y;
            for(int dx=0;dx<w;dx++){
                uint16_t c=cl_swatches[index];
                if(selected){int edge=dx<w-1-dx?dx:w-1-dx;int ey=dy<h-1-dy?dy:h-1-dy;if(ey<edge)edge=ey;if(edge<1)c=0x0000;else if(edge<3)c=0xffff;}
                c=cl_wire(c);*o++=c;*o++=c;
            }memcpy(o,line,(size_t)vw*2);o+=vw;
        }
        if(esp_lv_adapter_dummy_draw_blit(s_disp,2*x,Y,2*(x+w),end,s_strip,true)!=ESP_OK)return false;
    }return true;
}
static uint16_t cl_colour_edit(uint16_t c,const char *title){
    unsigned sel=cl_swatch_nearest(c);vlcd_clear(0);vlcd_title(title);
    vlcd_text_center(134,"A:NEXT B:OK C:BACK",1);vlcd_present();
    pm_hold(s_pm_disp,true);bool ok=true;
    for(unsigned i=0;i<CL_SWATCH_COUNT&&ok;i++)ok=cl_swatch_draw(i,i==sel);
    pm_hold(s_pm_disp,false);if(!ok)return c;
    cl_release_keys();
    while(!s_power_req){
        uint8_t down=keys_poll();if(s_power_req||(down&4))break;
        if(down&2){c=cl_swatches[sel];break;}
        if(down&1){unsigned prev=sel;sel=(sel+1)%CL_SWATCH_COUNT;pm_hold(s_pm_disp,true);ok=cl_swatch_draw(prev,false)&&cl_swatch_draw(sel,true);pm_hold(s_pm_disp,false);if(!ok)break;}
        vTaskDelay(pdMS_TO_TICKS(10)>0?pdMS_TO_TICKS(10):1);
    }
    cl_release_keys();return c;
}
static bool cl_custom_save(int game,const uint16_t colors[4]){
    char key[12];nvs_handle_t nvs;if(!cl_pal_four(game)||nvs_open("settings",NVS_READWRITE,&nvs)!=ESP_OK)return false;
    cl_custom_key(key,game);bool ok=nvs_set_blob(nvs,key,colors,8)==ESP_OK;
    cl_palette_key(key,game);if(ok)ok=nvs_set_i32(nvs,key,CL_PAL_CUSTOM)==ESP_OK;
    if(ok)ok=nvs_commit(nvs)==ESP_OK;
    nvs_close(nvs);
    if(ok){memcpy(cl_pal_custom,colors,8);cl_pal_custom_valid=true;cl_pal_selected=CL_PAL_CUSTOM;}
    return ok;
}
/* Real swatches on the physical LCD, drawn with the same 4-level dot formula.
 * The quick menu already owns the blocking panel path. Never touches guest RAM. */
static void cl_custom_preview(const uint16_t colors[4]){
    vlcd_clear(0);vlcd_title("CUSTOM 4 TONES");vlcd_text_small_center(102,"PAPER  LIGHT  MID  DARK",2);
    vlcd_text_center(134,"B:OK C:BACK",1);vlcd_present();
    const int w=384,rows=(STRIP_BYTES/(w*2))&~1;
    pm_hold(s_pm_disp,true);
    for(int y=112;y<288;y+=rows){
        int end=y+rows<288?y+rows:288;uint16_t *o=s_strip;
        for(int yy=y;yy<end;yy+=2){
            uint16_t *line=o;
            for(int x=0;x<w/2;x++){
                unsigned tone=(unsigned)x/48;uint16_t paper=colors[0],ink=tone?colors[tone]:cl_ghost(paper);
                uint16_t v=yy<192?colors[tone]:cl_dot_color(paper,ink,4,x%4,((yy-192)/2)%4);
                v=cl_wire(v);*o++=v;*o++=v;
            }
            memcpy(o,line,(size_t)w*2);o+=w;
        }
        if(esp_lv_adapter_dummy_draw_blit(s_disp,48,y,432,end,s_strip,true)!=ESP_OK)break;
    }
    pm_hold(s_pm_disp,false);cl_release_keys();
    while(!s_power_req&&!keys_poll())vTaskDelay(pdMS_TO_TICKS(10));
    cl_release_keys();
}
static void cl_custom_menu(int game){
    if(!cl_pal_four(game))return;
    uint16_t colors[4],preset[4];for(unsigned i=0;i<4;i++)preset[i]=cl_pal_pick(i,cl_pal_t7_original[i]);
    memcpy(colors,cl_pal_custom_valid?cl_pal_custom:preset,sizeof colors);
    const char *const names[]={"PAPER","LIGHT","MID","DARK"};int sel=0;
    while(!s_power_req){
        const char *const items[]={names[0],names[1],names[2],names[3],"COPY CURRENT PALETTE","RESET ORIGINAL","PREVIEW","APPLY","CANCEL"};
        int r=run_list("CUSTOM 4 TONES",items,9,sel);if(r<0||r==8)return;sel=r;
        if(r<4)colors[r]=cl_colour_edit(colors[r],names[r]);
        else if(r==4)memcpy(colors,preset,sizeof colors);
        else if(r==5)memcpy(colors,cl_pal_t7_original,sizeof colors);
        else if(r==6)cl_custom_preview(colors);
        else if(r==7){if(!cl_custom_save(game,colors))cl_msg("LCD PALETTE","SETTING SAVE FAILED",NULL);return;}
    }
}
static void cl_palette_menu(int game){
    const char *const ura_pal_names[]={"URA BLUE (ORIGINAL)","LCD GREEN","LCD GRAY","BLUE","BERRY","AMBER","MINT","LAVENDER","SEPIA","OCEAN","SUNSET"};
    int r=run_list((game==108||game==100)?"LCD PAPER":"LCD PALETTE",game==108?ura_pal_names:cl_pal_names,(int)cl_pal_menu_count(game),(int)cl_pal_selected);
    if(r==CL_PAL_CUSTOM&&cl_pal_four(game)){cl_custom_menu(game);return;}
    if(r>=0&&cl_pal_preset_valid(game,(unsigned)r)&&r!=(int)cl_pal_selected){char key[12];cl_palette_key(key,game);cl_pal_selected=(unsigned)r;save_flag(key,r);}
}
enum {CL_RESUME, CL_EXIT, CL_RESET};
/* Reset is a new game, not a checkpoint. Remove the older slot first so
 * a failure there leaves the latest state untouched. Only this ROM's two
 * active slots are addressed. Existing backups and other games are untouched. */
static bool cl_reset_slots(const char *path_a,const char *path_b,int slot){
    const char *const paths[2]={path_a,path_b};
    for(int i=0;i<2;i++){
        int k=i==0?(slot^1):slot;
        if(unlink(paths[k])!=0&&errno!=ENOENT){
            ESP_LOGE(TAG,"[VINTAGE_RESET] cannot remove %s: errno=%d",paths[k],errno);
            return false;
        }
    }
    return true;
}
/* R3k AudioModes06: stable per-ROM keys; no changes to guest audio or save data.
 * NVS keys are at most 15 characters (ca + pocketpikachu = 15). */
static const char *const cl_audio_names[CL_AUDIO_COUNT]={"ORIGINAL","FILTERED","ENHANCED"};
static const char *const cl_santa_audio_names[S56_MODE_COUNT]={"ORIGINAL PIEZO","FILTERED","ENHANCED"};
static bool cl_audio_is_santa(const char *slug){return !strcmp(slug,"santa");}
static const char *const *cl_audio_labels(const char *slug){return cl_audio_is_santa(slug)?cl_santa_audio_names:cl_audio_names;}
static unsigned cl_audio_valid(int32_t mode){
    return mode>=0&&mode<CL_AUDIO_COUNT?(unsigned)mode:CL_AUDIO_ENHANCED;
}
static bool cl_audio_key(char key[16],const char *slug){
    /* Pokemon Breeder slug exceeds the NVS 15-byte key limit. */
    /* Old Santa setting was ignored by the tagged mixer. Start with Original,
     * then persist explicit choices using a fresh Santa-only key. */
    int n=snprintf(key,16,"ca%s",cl_audio_is_santa(slug)?"santa2":!strcmp(slug,"pokemonbreeder")?"pkmnbreeder":slug);
    return n>2&&n<16;
}
static unsigned cl_audio_load(const char *slug){
    char key[16];const int32_t def=cl_audio_is_santa(slug)?S56_ORIGINAL:CL_AUDIO_ENHANCED;int32_t v=def;nvs_handle_t nvs;
    if(cl_audio_key(key,slug)&&nvs_open("settings",NVS_READONLY,&nvs)==ESP_OK){
        if(nvs_get_i32(nvs,key,&v)!=ESP_OK)v=def;
        nvs_close(nvs);
    }
    return cl_audio_is_santa(slug)?s56_mode_valid(v):cl_audio_valid(v);
}
static bool cl_audio_save(const char *slug,unsigned mode){
    char key[16];nvs_handle_t nvs;
    if(mode>=CL_AUDIO_COUNT||!cl_audio_key(key,slug)||nvs_open("settings",NVS_READWRITE,&nvs)!=ESP_OK)return false;
    bool ok=nvs_set_i32(nvs,key,(int32_t)mode)==ESP_OK;
    if(ok)ok=nvs_commit(nvs)==ESP_OK;
    nvs_close(nvs);return ok;
}
static void cl_audio_apply(const char *slug,unsigned mode){
    s_vintage_audio=cl_audio_is_santa(slug)?s56_mode_valid((int32_t)mode):cl_audio_valid((int32_t)mode);
    ESP_LOGI(TAG,"[CLASSIC_R3k_AudioModes06] [CLASSIC_R3k_Enhanced08] %s mode=%s",slug,cl_audio_labels(slug)[s_vintage_audio]);
}
static void cl_audio_menu(const char *slug){
    unsigned current=cl_audio_is_santa(slug)?s56_mode_valid((int32_t)s_vintage_audio):cl_audio_valid((int32_t)s_vintage_audio);
    int r=run_list("AUDIO MODE",cl_audio_labels(slug),CL_AUDIO_COUNT,(int)current);
    if(s_power_req||r<0||r>=CL_AUDIO_COUNT||(unsigned)r==current)return;
    if(!cl_audio_save(slug,(unsigned)r)){
        cl_msg("AUDIO MODE","SETTING SAVE FAILED","MODE UNCHANGED");
        cl_release_keys();return;
    }
    cl_audio_apply(slug,(unsigned)r);
}
static void cl_bg_menu(cl_session *g,bool *wallpaper){
    int r=run_list("BACKGROUND",cl_bg_labels(g),cl_bg_count(g),(int)g->bg_mode);
    if(s_power_req||r<0||(unsigned)r>=cl_bg_count(g)||(unsigned)r==g->bg_mode)return;
    if(!cl_bg_save(g,(unsigned)r)){cl_msg("BACKGROUND","SETTING SAVE FAILED","BG UNCHANGED");cl_release_keys();return;}
    cl_bg_apply(g,(unsigned)r,wallpaper);
}
/* Friends V8 setting: UI-task owned; copied to the CPU owner with cl_mux.
 * Original is the default. Do not reset the native daily counter. */
static bool cl_friends_unlimited;
static bool cl_friends_limit_load(void){
    nvs_handle_t nv;int32_t v=0;
    if(nvs_open("settings",NVS_READONLY,&nv)==ESP_OK){
        if(nvs_get_i32(nv,"frbumplim",&v)!=ESP_OK)v=0;
        nvs_close(nv);
    }
    return v==1;
}
static void cl_friends_limit_menu(void){
    const char *const opts[]={"ORIGINAL","UNLIMITED"};
    int r=run_list("BUMP LIMIT",opts,2,cl_friends_unlimited?1:0);
    if(s_power_req||r<0||r>1||cl_friends_unlimited==(r==1))return;
    nvs_handle_t nv;bool ok=false;
    if(nvs_open("settings",NVS_READWRITE,&nv)==ESP_OK){
        ok=nvs_set_i32(nv,"frbumplim",r)==ESP_OK;
        if(ok)ok=nvs_commit(nv)==ESP_OK;
        nvs_close(nv);
    }
    if(!ok){cl_msg("BUMP LIMIT","SETTING SAVE FAILED","LIMIT UNCHANGED");cl_release_keys();return;}
    cl_friends_unlimited=r==1;
}
/* Keep existing shared Digimon preference; independent settings for every other model. */
static void cl_timing46_key(int game,char key[16]){
    if(game>=0&&game<CL_COUNT&&cl_games[game].digimon)strcpy(key,"cldmtiming");
    else snprintf(key,16,"cltim%03u",(unsigned)game);
}
static void cl_dm44_load(int game){
    char key[16];cl_timing46_key(game,key);nvs_handle_t nvs;int32_t v=40;
    if(nvs_open("settings",NVS_READONLY,&nvs)==ESP_OK){
        if(nvs_get_i32(nvs,key,&v)!=ESP_OK)v=40;
        nvs_close(nvs);
    }
    __atomic_store_n(&cl_dm44_hz,cl_dm44_valid((unsigned)v)?(unsigned)v:40u,__ATOMIC_RELAXED);
}
static void cl_timing46_label(char *buf,size_t n){
    unsigned hz=cl_dm44_rate();
    if(hz)snprintf(buf,n,"TIMING: %u HZ",hz);
    else snprintf(buf,n,"TIMING: LEGACY");
}
static void cl_dm44_menu(int game){
    static const unsigned rates[]={0,30,40,50,60,75,90,100,120};
    static const char *const names[]={"LEGACY","30 HZ","40 HZ","50 HZ","60 HZ","75 HZ","90 HZ","100 HZ","120 HZ"};
    const int n=(int)(sizeof rates/sizeof rates[0]);
    unsigned hz=cl_dm44_rate();int sel=2;
    for(int i=0;i<n;i++)if(rates[i]==hz)sel=i;
    int r=run_list("CLASSIC TIMING",names,n,sel);
    if(s_power_req||r<0||r>=n||rates[r]==hz)return;
    char key[16];cl_timing46_key(game,key);nvs_handle_t nvs;bool ok=false;
    if(nvs_open("settings",NVS_READWRITE,&nvs)==ESP_OK){
        ok=nvs_set_i32(nvs,key,(int32_t)rates[r])==ESP_OK&&nvs_commit(nvs)==ESP_OK;
        nvs_close(nvs);
    }
    if(ok){__atomic_store_n(&cl_dm44_hz,rates[r],__ATOMIC_RELAXED);
        ESP_LOGI(TAG,"[CLASSIC_TIMING46] game=%d timing=%u (0=legacy)",game,rates[r]);}
    else cl_msg("CLASSIC TIMING","SETTING SAVE FAILED",NULL);
    cl_release_keys();
}
static void (*cl_dlc21_menu)(void);
static void (*cl_ura_bg_picker)(bool *wallpaper);
static void (*cl_ura_pixel_picker)(void);
static cl_session *cl_ez_session;
static bool (*cl_ez_other_menu)(void); /* SPLB V3/Ura only, set during their quick menu. */
static bool cl_ez_menu(void){
    cl_session *g=cl_ez_session;
    if(!g||!g->ez_profile)return false;
    const char *const items[]={"EZCARE","EZGROW","BACK"};
    const char *const care_only[]={"EZCARE","BACK"};
    const char *const hourly[]={"EZCARE","EZGROW (NEXT HOUR)","BACK"};
    const bool care_only_profile=g->ez_profile->family==CL_EZ_SANTA;
    int r=run_list("EZTOOLS",care_only_profile?care_only:
                   (g->ez_profile->family==CL_EZ_TAMAOTCH?hourly:items),
                   care_only_profile?2:3,0);
    if(r<0||r>=(care_only_profile?1:2)||s_power_req)return false;
    cl_release_keys();
    portENTER_CRITICAL(&cl_mux);
    g->ez_result=0;g->ez_request=(uint8_t)(r==0?CL_EZ_CARE:CL_EZ_GROW);
    portEXIT_CRITICAL(&cl_mux);
    unsigned result=0;
    for(unsigned i=0;i<500&&!s_power_req&&s_emu_running;i++){
        portENTER_CRITICAL(&cl_mux);result=g->ez_result;portEXIT_CRITICAL(&cl_mux);
        if(result)break;
        vTaskDelay(cl_pm_ticks(5));
    }
    portENTER_CRITICAL(&cl_mux);
    g->ez_request=0;result=g->ez_result;
    portEXIT_CRITICAL(&cl_mux);
    if(result==1)return true; /* back to pet, native animation */
    if(!s_power_req){cl_msg("EZTOOLS","NOT AVAILABLE","RETURN TO PET");cl_release_keys();}
    return false;
}
static int cl_quick_ex(bool *wallpaper,bool fixed_art,int game,const char *slug,cl_session *g){
    int sel=0,action=CL_RESUME;s_vlcd_direct=true;pm_hold(s_pm_ui,true);cl_release_keys();
    while(!s_power_req){
        char pal[40],audio[32],bg[32];snprintf(pal,sizeof pal,(game==108||game==100)?"LCD PAPER: %s":"PALETTE: %s",game==108&&cl_pal_selected==0?"URA BLUE":cl_pal_names[cl_pal_selected]);
        snprintf(audio,sizeof audio,"AUDIO: %s",cl_audio_labels(slug)[cl_audio_is_santa(slug)?s56_mode_valid((int32_t)s_vintage_audio):cl_audio_valid((int32_t)s_vintage_audio)]);
        if(g)snprintf(bg,sizeof bg,"BG: %s",cl_bg_labels(g)[g->bg_mode]);
        const char *const items[]={"RESUME","SAVE & EXIT",g?bg:game==108&&cl_ura_bg_picker?"BACKGROUND >":fixed_art?(*wallpaper?"LAYOUT: FIXED":"WALLPAPER: OFF"):(*wallpaper?"WALLPAPER: ON":"WALLPAPER: OFF"),"BRIGHTNESS","SOUND",pal,game==106?"RESTART ROM":"RESET ROM",audio,"DLC >",cl_friends_unlimited?"BUMP LIMIT: UNLIMITED":"BUMP LIMIT: ORIGINAL"};
        const int n=(game==102&&cl_dlc21_menu)?10:cl_dlc21_menu?9:8;
        const bool dm_menu=true; /* all Classics, including the shared 6502 menu */
        const char *dm_items[sizeof items/sizeof items[0]+3];
        const bool ez_menu=(cl_ez_session&&cl_ez_session->ez_profile)||cl_ez_other_menu;
        const bool ura_pixel_menu=(game==108||game==100)&&cl_ura_pixel_picker;
        char timing[32];
        if(dm_menu){
            cl_timing46_label(timing,sizeof timing);
            for(int i=0;i<n;i++)dm_items[i]=items[i];
            dm_items[n]=timing;
            if(ura_pixel_menu)dm_items[n+1]="PIXEL COLOR >";
            if(ez_menu)dm_items[n+1+(ura_pixel_menu?1:0)]="EZTOOLS >";
        }
        int r=run_list("CLASSIC TMGC",dm_menu?dm_items:items,n+(dm_menu?1:0)+(ura_pixel_menu?1:0)+(ez_menu?1:0),sel);
        if(ez_menu&&r==n+1+(ura_pixel_menu?1:0)&&!s_power_req){sel=r;if(cl_ez_other_menu?cl_ez_other_menu():cl_ez_menu())break;continue;}
        if(ura_pixel_menu&&r==n+1&&!s_power_req){sel=r;cl_ura_pixel_picker();continue;}
        if(dm_menu&&r==n&&!s_power_req){sel=r;cl_dm44_menu(game);continue;}if(r<0||r==0)break;sel=r;if(r==1){action=CL_EXIT;break;}
        if(r==6){
            const char *const confirm[]={"CANCEL",game==106?"RESTART / KEEP SAVE":(game==100||game==101||game==102||game==108)?"RESET / KEEP EEPROM":"RESET / NEW GAME"};
            if(run_list(game==106?"RESTART ROM?":"RESET ROM?",confirm,2,0)==1){action=CL_RESET;break;}
        }
        if(r==2&&g)cl_bg_menu(g,wallpaper);else if(r==2&&game==108&&cl_ura_bg_picker)cl_ura_bg_picker(wallpaper);else if(r==2&&!fixed_art){*wallpaper=!*wallpaper;save_flag(game>=0&&game<CL_COUNT&&!strcmp(cl_games[game].slug,"yasashii")?"clyaswall":"clwall",*wallpaper);}else if(r==3)brightness_edit();else if(r==4)sound_edit();else if(r==5)cl_palette_menu(game);else if(r==7)cl_audio_menu(slug);else if(r==8&&cl_dlc21_menu)cl_dlc21_menu();else if(r==9&&game==102)cl_friends_limit_menu();
    }
    /* Keep keys released and UI PM lock held during final save and teardown. */
    cl_release_keys();s_vlcd_direct=false;if(action==CL_RESUME&&!s_power_req)pm_hold(s_pm_ui,false);return s_power_req?CL_EXIT:action;
}
/* Keep the existing shared 6502 options unchanged. */
static int cl_quick(bool *wallpaper,bool fixed_art,int game,const char *slug){return cl_quick_ex(wallpaper,fixed_art,game,slug,NULL);}
static void cl_stop_workers(void){
    s_emu_running=false;
    while(s_emu_task_alive)vTaskDelay(pdMS_TO_TICKS(5)>0?pdMS_TO_TICKS(5):1);
    s_emu_task_h=NULL;s_game_hz=0;s_vintage_audio=false;s_chime_req=false;tone_reset();publish_cycles(0);
}
static void cl_end_display(void){
    pm_hold(s_pm_ui,true);s_vlcd_direct=false;s_game_file[0]=0;
    cl_pm_panel(false); /* defensive: never return to the launcher with the PM lock released */
    game_display_end(); /* official LVGL handover, including panel wake */
}
/* UI-task only. Match the established D-Tector panel sequence. */
static void cl_idle_panel_apply(bool sleep,bool *off,bool *relight,bool *full,int64_t *next_frame,const char *slug){
    if(sleep==*off)return;
    pm_hold(s_pm_disp,true);
    if(sleep){
        esp_err_t bl=bsp_display_brightness_set(0);
        panel_sleep();*relight=false;
        ESP_LOGI(TAG,"[CLASSIC_R3k_DisplayFix01] %s backlight_off_result=%d panel_asleep=%d",slug,(int)bl,s_panel_asleep);
    }
    else{cl_pm_panel(false);panel_wake_now();*relight=true;*full=true;*next_frame=0;}
    pm_hold(s_pm_disp,false);*off=sleep;
    if(sleep)cl_pm_panel(true);
    ESP_LOGI(TAG,"[CLASSIC_LCD_R3k_FIX01] %s %s",slug,sleep?"sleep":"wake");
}
static void cl_idle_panel_restore(bool *off,bool *relight){
    if(!*off&&!*relight)return;
    cl_pm_panel(false);pm_hold(s_pm_disp,true);if(*off)panel_wake_now();bsp_display_brightness_set(s_brightness);pm_hold(s_pm_disp,false);
    *off=false;*relight=false;
}
/* Classic InputRAM45: keep the real sensor task and its full internal stack.
 * All ROM moves occur before classic_emu exists; the verified bytes and CPU
 * state are unchanged. A blocked input worker cannot access the ROM/IMU. */
static bool cl_input45_tight(void){
    const unsigned caps=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT;
    return heap_caps_get_free_size(caps)<24u*1024u||
           heap_caps_get_largest_free_block(caps)<12u*1024u;
}
static bool cl_input45_spill_rom(cl_session *g){
    if(!g->rom||!esp_ptr_internal(g->rom))return false;
    const size_t n=g->rom_size;
    uint8_t *p=heap_caps_malloc(n,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!p)return false; /* original ROM remains valid */
    memcpy(p,g->rom,n);
    uint8_t *old=g->rom;
    g->rom=p;g->cpu.rom=p;
    free(old);
    ESP_LOGI(TAG,"[CLASSIC_INPUT45] %s ROM moved to PSRAM, released %u internal bytes",cl_games[g->game].slug,(unsigned)n);
    return true;
}
static void cl_input45_log(cl_session *g,const char *stage){
    const unsigned caps=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT;
    ESP_LOGI(TAG,"[CLASSIC_INPUT45] %s %s internal=%u largest=%u DMA=%u ROM=%s",cl_games[g->game].slug,stage,
        (unsigned)heap_caps_get_free_size(caps),(unsigned)heap_caps_get_largest_free_block(caps),
        (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA),
        esp_ptr_internal(g->rom)?"internal":"PSRAM");
}
/* Invoked only for existing fast-input models. No guest step before the
 * worker's full stack is allocated. No task/stack is placed in PSRAM. */
static const char *cl_input45_start(cl_session *g,bool touch_active){
    TaskHandle_t input_h=NULL;
    if(cl_input45_tight())cl_input45_spill_rom(g);
    cl_input45_log(g,"before workers");
    g->input_alive=true;
    BaseType_t rc=xTaskCreatePinnedToCore(cl_input_task,"classic_input",4096,g,8,&input_h,0);
    if(rc!=pdPASS&&cl_input45_spill_rom(g)){
        input_h=NULL;
        rc=xTaskCreatePinnedToCore(cl_input_task,"classic_input",4096,g,8,&input_h,0);
    }
    if(rc!=pdPASS){
        g->input_alive=false;s_emu_task_alive=false;
        cl_input45_log(g,"input allocation failed");
        return "INPUT RAM LOW";
    }
    if(touch_active){gpio_set_level(BSP_LCD_TOUCH_RST,1);vTaskDelay(pdMS_TO_TICKS(120));}
    rc=xTaskCreatePinnedToCore(cl_emu_task,"classic_emu",6144,g,7,&s_emu_task_h,1);
    if(rc!=pdPASS&&cl_input45_spill_rom(g)){
        s_emu_task_h=NULL;
        rc=xTaskCreatePinnedToCore(cl_emu_task,"classic_emu",6144,g,7,&s_emu_task_h,1);
    }
    if(rc!=pdPASS){
        s_emu_running=false;s_emu_task_alive=false;
        xTaskNotifyGive(input_h); /* release gate solely for task's normal cleanup */
        while(g->input_alive)vTaskDelay(pdMS_TO_TICKS(5)>0?pdMS_TO_TICKS(5):1);
        if(touch_active)gpio_set_level(BSP_LCD_TOUCH_RST,0);
        cl_input45_log(g,"CPU allocation failed");
        return "CPU RAM LOW";
    }
    xTaskNotifyGive(input_h);
    cl_input45_log(g,"workers started");
    return NULL;
}
static bool cl_play_once(int game){
    if(s_emu_running||s_t18||s_emu){cl_msg("CLASSIC TMGC","OTHER CORE ACTIVE",NULL);return false;}
    cl_session *g=heap_caps_calloc(1,sizeof *g,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);if(!g){cl_msg("CLASSIC TMGC","NOT ENOUGH RAM",NULL);return false;}g->game=game;g->rom_crc=cl_games[game].crc;g->slot=1;bool reset_requested=false,panel_off=false,relight=false;
    const char *error=NULL;bool display_owned=false;char path[112];snprintf(path,sizeof path,CL_BASE "roms/%s",cl_games[game].rom);
    vp_loader_begin(cl_games[game].slug,cl_games[game].name);
    g->rom_size=cl_games[game].digimon?(uint32_t)cl_dm_rom_size(path):cl_games[game].size;
    if(g->rom_size){if(g->rom_size!=EP_ROM_EXPANDED_BYTES&&g->rom_size!=EP_ROM_WIDE_BYTES&&g->rom_size!=EP_ROM_EXTENDED_BYTES)g->rom=heap_caps_malloc(g->rom_size,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);if(!g->rom)g->rom=heap_caps_malloc(g->rom_size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);}
    g->art=heap_caps_malloc(CL_ART_BYTES,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    g->ui=heap_caps_calloc(1,sizeof *g->ui,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!g->rom_size)error="ROM MISSING / SIZE";
    else if(!g->rom||!g->art||!g->ui)error="NOT ENOUGH RAM";
    else if(!cl_read_exact(path,g->rom,g->rom_size))error="ROM MISSING / SIZE";
    else if(!cl_games[game].digimon&&cl_crc32(g->rom,g->rom_size)!=g->rom_crc)error="ROM NOT VERIFIED";
    else if(!cl_load_art(g))error="ART MISSING / BAD CRC";
    if(error)goto done;
    g->ez_profile=cl_ez_find(cl_crc32(g->rom,g->rom_size),g->rom_size);
    vp_loader_step(35);
    g->bg_cache=heap_caps_malloc(CL_BG_BYTES,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT); /* Optional; exact fallback if unavailable. */
    if(g->bg_cache)g->dot_cache=heap_caps_malloc(CL_DOT_BYTES,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(g->bg_cache&&!cl_is_yas(g))g->icon_cache=heap_caps_malloc(CL_ACTIVE_ICON_BYTES,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(g->icon_cache)g->hd=cl_optional_art(cl_games[game].slug,"hd2","TCH2",8*CL_ICON_SIZE*CL_ICON_SIZE);
    if(cl_is_yas(g))g->yas_buttons=cl_optional_art("yasashii","buttons2","TCY2",6*3*80*60*2);
    if(cl_is_yas(g)&&!g->bg_cache){error="NOT ENOUGH RAM FOR TOUCH UI";goto done;}
    mkdir(CL_BASE "saves",0777);
    if(cl_games[game].digimon){const char *name=cl_games[game].rom;snprintf(g->save[0],sizeof g->save[0],CL_BASE "saves/%.*s.sav",(int)strlen(name)-4,name);}
    else for(int k=0;k<2;k++)snprintf(g->save[k],sizeof g->save[k],CL_BASE "saves/%s.%c.sav",game==CL_SANTA_GAME?TN_SANTA_SAVE_SLUG:cl_games[game].slug,'a'+k);
    ep_reset_profile(&g->cpu,g->rom,g->rom_size,cl_games[game].osc3);int restored=cl_restore(g);if(restored<0){error="SAVE INVALID - KEPT";goto done;}
    g->snap=g->cpu.s;g->start_ticks=g->cpu.s.ticks;
    if(game==CL_SANTA_GAME&&g->cpu.s.halt&&!g->cpu.s.illegal&&g->cpu.s.sp==0&&g->cpu.s.pc==TN_SANTA_HALT_PC&&g->cpu.s.npc==TN_SANTA_HALT_PC){memcpy(g->santa_vram,g->cpu.s.vram,sizeof g->santa_vram);g->santa_lcd_mode=g->cpu.s.io[0x71];g->santa_frame_ready=true;}
    cl_dm_load_peers(g);
    vp_loader_step(70);
    const bool is_tamaotch=!strcmp(cl_games[game].slug,"tamaotch");
    const bool yas=cl_is_yas(g),sensor_worker=cl_sensor_worker(g),fast_input=sensor_worker||yas;
    const bool touch_active=yas||g->dm!=NULL;
    cl_pal_selected=cl_palette_load(game);cl_pal_yas=yas;
    bool wallpaper=true;{nvs_handle_t nvs;int32_t v;if(nvs_open("settings",NVS_READONLY,&nvs)==ESP_OK){if(nvs_get_i32(nvs,yas?"clyaswall":"clwall",&v)==ESP_OK)wallpaper=v!=0;nvs_close(nvs);}}
    if(cl_games[game].digimon||game==CL_SANTA_GAME||is_tamaotch){
        g->alt_bg=cl_optional_art(cl_games[game].slug,"bg1","TCB1",CL_BG_BYTES);
        if(is_tamaotch&&g->alt_bg)g->third_bg=cl_optional_art(cl_games[game].slug,"bg2","TCB1",CL_BG_BYTES);
        cl_bg_apply(g,cl_bg_load(g,(game==CL_SANTA_GAME||is_tamaotch)?true:wallpaper),&wallpaper);
    }
    cl_dm44_load(game);
    cl_prepare_cache(g,wallpaper); /* one-time work before the CPU starts */
    vp_loader_step(95);vp_loader_end();
    if(cl_games[game].digimon)ESP_LOGI(TAG,"[CLASSIC_DM] %s bytes=%lu %s",cl_games[game].rom,(unsigned long)g->rom_size,restored?"RESTORED":"NEW");
    else ESP_LOGI(TAG,"TamaNest Classic R3h: %s ROM=%08lx %s state=%u internal=%u PSRAM=%u",cl_games[game].slug,(unsigned long)g->rom_crc,restored?"RESTORED":"NEW",(unsigned)sizeof(ep_state),(unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),(unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    if(cl_games[game].digimon)ESP_LOGI(TAG,"[CLASSIC_DM_R3i] native buzzer + virtual CPU link enabled=%d",g->dm!=NULL);
    cl_release_keys();if(s_power_req)goto done;
    /* Reuse official display ownership and audio service, not Colour presenter/engine. */
    s_present_on=false;while(s_presenting)vTaskDelay(pdMS_TO_TICKS(2));esp_lv_adapter_set_dummy_draw(s_disp,true);display_owned=true;s_vlcd_direct=false;
    snprintf(s_game_file,sizeof s_game_file,"classic/%s",cl_games[game].slug);s_chime_req=false;tone_reset();publish_cycles(0);cl_audio_apply(cl_games[game].slug,cl_audio_load(cl_games[game].slug));s_game_hz=cl_games[game].osc3;s_emu_running=true;s_emu_task_alive=true;
    if(fast_input){
        error=cl_input45_start(g,touch_active);
        if(error){cl_stop_workers();goto done;}
    }else{
        if(xTaskCreatePinnedToCore(cl_emu_task,"classic_emu",6144,g,7,&s_emu_task_h,1)!=pdPASS){s_emu_running=false;s_emu_task_alive=false;s_emu_task_h=NULL;s_game_hz=0;s_vintage_audio=false;error="CPU TASK FAILED";goto done;}
        if(touch_active){gpio_set_level(BSP_LCD_TOUCH_RST,1);vTaskDelay(pdMS_TO_TICKS(120));}
    }
    if(cl_games[game].tap&&!sensor_worker)cl_motion_open(&g->motion);
    pm_hold(s_pm_ui,false);uint32_t last[16]={0};uint8_t lasticons=0;bool full=true,leave=false,fault=false;int64_t c_since=0,last_save=esp_timer_get_time(),next_frame=0,low_since=0,report=last_save;
    bool dm_touch_armed=false,dm_touch_sent=false;int64_t dm_next_touch=0;
    cl_idle_panel idle={0};int64_t idle_report=0;
    cl_pm_begin(cl_games[game].slug);
    vp_begin();
    ESP_LOGI(TAG,"[CLASSIC_TIMING46] %s timing=%u Hz (0=legacy), Epson compact LCD and adaptive CPU slices",cl_games[game].slug,cl_dm44_rate());
    s_vintage_native_chords=cl_native_chords(game);
    while(!leave&&!s_power_req){
        keys_poll();int64_t now=esp_timer_get_time();unsigned k=s_keys;if(fast_input){portENTER_CRITICAL(&cl_mux);k=g->physical;portEXIT_CRITICAL(&cl_mux);}bool tap=cl_games[game].tap&&(cl_native_chords(game)?k==7:(k&5)==5);
        if(!fast_input){
            bool shaken=cl_motion_poll(&g->motion,now,k!=0,cl_games[game].tap,cl_games[game].tap,false);
            uint8_t mapped=tap?8:(uint8_t)(((k&1)<<2)|(k&2)|((k&4)>>2)|(shaken?8:0));
            portENTER_CRITICAL(&cl_mux);g->keys=mapped;portEXIT_CRITICAL(&cl_mux);
        }
        bool dm_busy=false,dm_wait=false,dm_battle=false;uint32_t sound_seq;unsigned motion_seq;uint8_t guest_keys;
        portENTER_CRITICAL(&cl_mux);fault=g->fault;dm_busy=g->dm_busy;dm_wait=g->dm&&!dm_busy&&cl_dm_waiting(&g->snap);dm_battle=cl_games[game].digimon&&cl_dm_battling(&g->snap);sound_seq=g->sound_seq;motion_seq=g->motion_delivered;guest_keys=g->keys;portEXIT_CRITICAL(&cl_mux);if(fault)break;
        /* Touch is inert outside the original CONNECT wait state. Require a
         * release after entry, then a fresh touch. One request per press. */
        if(!dm_wait){dm_touch_armed=false;dm_touch_sent=false;dm_next_touch=0;}
        else if(now>=dm_next_touch){int tx,ty;dm_next_touch=now+10000;
            bool down=bsp_vintage_touch_point(&tx,&ty);
            if(!down){dm_touch_armed=true;dm_touch_sent=false;}
            else if(dm_touch_armed&&!dm_touch_sent&&!k){dm_touch_sent=true;portENTER_CRITICAL(&cl_mux);if(!g->dm_busy&&cl_dm_waiting(&g->snap))g->dm_request=true;portEXIT_CRITICAL(&cl_mux);}
        }
        if((cl_native_chords(game)?k==4:(k&4)!=0)&&!tap&&!dm_busy){if(!c_since)c_since=now;else if(now-c_since>=2000000LL){portENTER_CRITICAL(&cl_mux);g->keys=0;g->input_paused=true;g->dm_request=false;g->motion_pending=false;g->motion_cancel=true;portEXIT_CRITICAL(&cl_mux);if(!sensor_worker)cl_motion_suspend(&g->motion);cl_idle_panel_restore(&panel_off,&relight);cl_ez_session=g;int action=cl_quick_ex(&wallpaper,is_tamaotch,game,cl_games[game].slug,(cl_games[game].digimon||game==CL_SANTA_GAME||is_tamaotch)?g:NULL);cl_ez_session=NULL;idle=(cl_idle_panel){0};leave=action!=CL_RESUME;reset_requested=action==CL_RESET;if(!sensor_worker)cl_motion_reset(&g->motion);portENTER_CRITICAL(&cl_mux);g->input_paused=leave;g->dm_request=false;portEXIT_CRITICAL(&cl_mux);dm_touch_armed=false;dm_touch_sent=false;full=true;c_since=0;next_frame=0;now=esp_timer_get_time();}}
        else c_since=0;
        if(!leave){
            /* Only physical buttons (plus Yasashii's touch keys) extend idle.
             * Synthetic sensor presses and guest frequency changes do not. */
            uint32_t physical=k|(cl_is_yas(g)?((uint32_t)guest_keys<<8):0u);
            /* The native animation continues after the virtual cable disconnects. */
            bool dm_display_hold=dm_busy||dm_wait||dm_battle;
            bool sleep=cl_idle_tick(&idle,now,physical,sound_seq,motion_seq,dm_display_hold,panel_off,false,false);
            if(sleep!=panel_off||!idle_report||now-idle_report>=30000000LL){idle_report=now;ESP_LOGI(TAG,"[CLASSIC_R3k_DisplayFix01] %s idle_ms=%lld keys=%lu sound=%lu motion=%u link=%d off=%d target=%d",cl_games[game].slug,(long long)((now-idle.last_activity)/1000),(unsigned long)physical,(unsigned long)sound_seq,motion_seq,dm_display_hold,panel_off,sleep);}
            cl_idle_panel_apply(sleep,&panel_off,&relight,&full,&next_frame,cl_games[game].slug);
            if(!panel_off){
                if(cl_dm44_on(true)){
                    int64_t draw_now=esp_timer_get_time();
                    cl_video_capture(g,draw_now,next_frame==0);
                    const bool changed=full||relight||
                        (g->bg_cache&&(!g->cache_valid||g->cache_wall!=wallpaper||g->cache_pal!=cl_pal_selected))||
                        lasticons!=g->video.shown_icons||memcmp(last,g->video.shown,sizeof g->video.shown)!=0||
                        (cl_is_yas(g)&&cl_timing46_yas_keys(g)!=g->yas_last_pressed);
                    if(cl_dm_native43_due(draw_now,next_frame,changed)){
                        const int64_t started=esp_timer_get_time();
                        full=!cl_present(g,last,&lasticons,full,wallpaper);
                        /* Only a draw attempt consumes a slot; failed transfers retain full redraw. */
                        if(game==CL_SANTA_GAME){if(!next_frame||started-next_frame>2*cl_dm44_period(cl_dm44_rate()))next_frame=started;g->frame_skips+=cl_advance_frame(&next_frame,esp_timer_get_time(),(unsigned)cl_dm44_period(cl_dm44_rate()));}
                        else next_frame=started+cl_dm44_period(cl_dm44_rate());
                        if(relight&&!full){bsp_display_brightness_set(s_brightness);relight=false;}
                    }
                }else{
                    cl_video_capture(g,now,next_frame==0);if(now>=next_frame){if(!next_frame)next_frame=now;full=!cl_present(g,last,&lasticons,full,wallpaper);if(relight&&!full){bsp_display_brightness_set(s_brightness);relight=false;}g->frame_skips+=cl_advance_frame(&next_frame,esp_timer_get_time(),16667u);}
                }
            }
        }
        if(!reset_requested&&!fault&&!dm_busy&&now-last_save>=SAVE_EVERY_S*1000000LL){
            last_save=now;
            if(!cl_save_now(g,false)&&game==CL_SANTA_GAME&&!tn_santa_safe(&g->ui->snapshot.s))
                last_save=now-SAVE_EVERY_S*1000000LL+250000LL;
        }
        if(s_bat_pct>=0&&s_bat_pct<=LOW_BAT_PCT&&!s_bat_chg){if(!low_since)low_since=now;else if(now-low_since>=15000000LL)leave=true;}else low_since=0;
        if(!sensor_worker&&now-report>=30000000LL){report=now;unsigned delivered;portENTER_CRITICAL(&cl_mux);delivered=g->motion_delivered;portEXIT_CRITICAL(&cl_mux);ESP_LOGI(TAG,"[CLASSIC_PERF] %s frames=%lu drawMaxUs=%lu imuEvents=%u imuDelivered=%u imuSamples=%u imuErrors=%u xyz=%d,%d,%d cache=%d internal=%u PSRAM=%u dotCache=%d rects=%lu pixels=%lu skipped=%lu",cl_games[game].slug,(unsigned long)g->frame_count,(unsigned long)g->max_draw_us,g->motion.events,delivered,g->motion.samples,g->motion.errors,g->motion.last[0],g->motion.last[1],g->motion.last[2],g->bg_cache!=NULL,(unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),(unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),g->dot_cache!=NULL,(unsigned long)g->draw_rects,(unsigned long)g->draw_pixels,(unsigned long)g->frame_skips);}
        cl_pm_report(false);
        vTaskDelay(cl_pm_ticks(cl_pm_ui_delay(panel_off,k||guest_keys||dm_busy||dm_wait,cl_dm44_on(true)&&!panel_off&&!dm_busy&&!dm_wait?2:5)));
    }
    s_vintage_native_chords=false;
    cl_pm_end();
    ESP_LOGI(TAG,"[CLASSIC_EXIT_STAGE] stop %s",cl_games[game].slug);
    pm_hold(s_pm_ui,true);portENTER_CRITICAL(&cl_mux);g->keys=0;g->input_paused=true;portEXIT_CRITICAL(&cl_mux);
    /* Santa: wait briefly for the naturally running CPU to publish a safe, released-key HALT.
     * UI scratch retains that state through worker shutdown if the final CPU state is transient. */
    bool santa_exit_ready=false;
    if(game==CL_SANTA_GAME&&!reset_requested&&!fault){
        const int64_t deadline=esp_timer_get_time()+250000LL;
        do {if(cl_santa_ready(g)){santa_exit_ready=true;break;}
            vTaskDelay(pdMS_TO_TICKS(5)>0?pdMS_TO_TICKS(5):1);
        }while(s_emu_task_alive&&esp_timer_get_time()<deadline);
    }
    cl_stop_workers();while(g->input_alive)vTaskDelay(pdMS_TO_TICKS(5)>0?pdMS_TO_TICKS(5):1);
    cl_motion_close(&g->motion);if(touch_active)gpio_set_level(BSP_LCD_TOUCH_RST,0);
    ESP_LOGI(TAG,"[CLASSIC_EXIT_STAGE] save %s",cl_games[game].slug);
    /* CPU stopped: final state is safe to read. Never save an illegal-opcode crash. */
    if(g->cpu.s.illegal)error="CORE FAULT - SAVE KEPT";else if(g->dm&&g->dm->active)error="LINK INTERRUPTED - SAVE KEPT";else if(reset_requested){if(cl_games[game].digimon){if(unlink(g->save[0])!=0&&errno!=ENOENT)error="RESET FAILED - CHECK SD";}else if(!cl_reset_slots(g->save[0],g->save[1],g->slot))error="RESET FAILED - CHECK SD";}else if(game==CL_SANTA_GAME){
        bool ok=false;
        if(tn_santa_safe(&g->cpu.s))ok=cl_save_now(g,true);
        else if(santa_exit_ready){g->snap=g->ui->snapshot.s;ok=cl_save_now(g,false);}
        else {error="SAFE SAVE NOT READY";ESP_LOGW(TAG,"[SANTA] No safe HALT at exit; previous save kept");}
        if(!ok&&!error)error="SAVE FAILED - CHECK SD";
    }else{ep_keys(&g->cpu,0);if(!cl_save_now(g,true))error="SAVE FAILED - CHECK SD";}
    if(!error){if(reset_requested)vp_remove(cl_games[game].slug);else vp_commit(cl_games[game].slug,vp_age(game,&g->cpu.s,g->rom,g->rom_size));}
    rtc_save_time();
    ESP_LOGI(TAG,"[CLASSIC_EXIT] %s cpuMaxUs=%lu lagMaxUs=%lu frames=%lu drawMaxUs=%lu loops=%lu rects=%lu pixels=%lu skipped=%lu imuEvents=%u imuDelivered=%u imuSamples=%u imuErrors=%u xyz=%d,%d,%d pc=%04x illegal=%lu",cl_games[game].slug,(unsigned long)g->max_cpu_us,(unsigned long)g->max_lag_us,(unsigned long)g->frame_count,(unsigned long)g->max_draw_us,(unsigned long)g->loops,(unsigned long)g->draw_rects,(unsigned long)g->draw_pixels,(unsigned long)g->frame_skips,g->motion.events,g->motion_delivered,g->motion.samples,g->motion.errors,g->motion.last[0],g->motion.last[1],g->motion.last[2],g->cpu.s.pc,(unsigned long)g->cpu.s.illegal);
    if(low_since&&s_bat_pct>=0&&s_bat_pct<=LOW_BAT_PCT&&!s_bat_chg&&!error)error="PLEASE CHARGE";
done:
    vp_loader_end();
    cl_motion_close(&g->motion);
    cl_dm_free_peers(g);free(g->hd);free(g->yas_buttons);free(g->dot_cache);free(g->icon_cache);free(g->bg_cache);free(g->third_bg);free(g->alt_bg);free(g->art);free(g->rom);free(g->ui);free(g);
    if(display_owned){cl_idle_panel_restore(&panel_off,&relight);ESP_LOGI(TAG,"[CLASSIC_EXIT_STAGE] display %s",cl_games[game].slug);cl_end_display();}
    cl_pal_selected=0;cl_pal_yas=false;ESP_LOGI(TAG,"[CLASSIC_EXIT_STAGE] returned, UI stack free=%u",(unsigned)uxTaskGetStackHighWaterMark(NULL));if(error&&!s_power_req)cl_msg("CLASSIC TMGC",error,(!strcmp(error,"INPUT RAM LOW")||!strcmp(error,"CPU RAM LOW"))?"NO SAVE CHANGED":"CHECK SD / USB LOG");
    return reset_requested&&!error&&!s_power_req;
}
static void cl_play(int game){while(cl_play_once(game)){} }
#include "classic_6502.inc"
#include "pmmini_runtime.inc"
#include "devil/devil_runtime.inc"
static void vintage_menu_impl(void){
    if(!s_sd_ok&&!bsp_sdcard){s_sd_err=bsp_sdcard_mount();if(s_sd_err==ESP_OK){s_sd_ok=true;sd_organise();}}
    if(!s_sd_ok){cl_msg("CLASSIC TMGC","SD CARD REQUIRED","COPY CLASSICS FOLDER");return;}
    /* R3k RemovePikachu11: retain stable internal IDs and save names, but
     * do not expose the discontinued Pocket Pikachu in the launcher. */
    const char *items[CL_COUNT+CX_COUNT+1];int cx_ids[CX_COUNT],n=CL_COUNT;
    for(int k=0;k<CL_COUNT;k++)items[k]=cl_games[k].name;
    for(int k=0;k<CX_COUNT;k++){
        if(!strcmp(cx_games[k].slug,"pocketpikachu"))continue;
        cx_ids[n-CL_COUNT]=k;items[n++]=cx_games[k].name;
    }
    const int devil_index=n;items[n++]="DEVILGOTCHI (TEST)";
    ESP_LOGI(TAG,"[CLASSIC_R3k_RemovePikachu11] available=%d",n);
    int sel=0;
    while(!s_power_req){
        /* Same fixed registry, title and selection indices. Reuse the existing
         * two-line pet list renderer; release PSRAM before starting any core. */
        ListPic *pics=heap_caps_calloc((size_t)n,sizeof *pics,MALLOC_CAP_SPIRAM);
        uint16_t *pixels=heap_caps_malloc((size_t)n*VP_N*2,MALLOC_CAP_SPIRAM);
        char (*labels)[64]=heap_caps_calloc((size_t)n,sizeof *labels,MALLOC_CAP_SPIRAM);
        const char *lines[CL_COUNT+CX_COUNT+1];
        bool show=pics&&pixels&&labels;
        if(show){
            for(int i=0;i<n;i++){
                const char *slug=i==devil_index?"devilgotchi":i<CL_COUNT?cl_games[i].slug:cx_games[cx_ids[i-CL_COUNT]].slug;
                bool valid=vp_read(slug,&s_vp_record);char sub[24];
                if(valid&&s_vp_record.age>=0)snprintf(sub,sizeof sub,"AGE %d",(int)s_vp_record.age);
                else snprintf(sub,sizeof sub,"%s",valid&&s_vp_record.w?"LAST PET":"NO PET IMAGE");
                snprintf(labels[i],sizeof labels[i],"%s\n%s",items[i],sub);lines[i]=labels[i];
                if(valid&&s_vp_record.w){int w=s_vp_record.w,h=s_vp_record.h,scale=(w<=32&&h<=32)?2:1;
                    uint16_t *px=pixels+(size_t)i*VP_N;memcpy(px,s_vp_record.px,(size_t)w*h*2);
                    pics[i]=(ListPic){px,(uint8_t)w,(uint8_t)h,(uint8_t)(w*scale),(uint8_t)(h*scale)};
                }
            }
            s_list_pics=pics;s_list_rows=5;
        }
        int r=run_list(IC_EGG " VINTAGE CLASSICS",show?lines:items,n,sel);
        s_list_pics=NULL;s_list_rows=0;free(labels);free(pixels);free(pics);
        if(r<0||r>=n)return;
        sel=r;
        if(r==devil_index)devil_play();
        else if(r<CL_COUNT)cl_play(r);
        else {int id=cx_ids[r-CL_COUNT];if(id==PMM_GAME)pmm_play();else cx_play(id);}
    }
}
#endif
