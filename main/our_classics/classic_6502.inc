/* R2k 6502 adapter. Native C, separate from E0C6200 and Colour.
 * Paramix-Studio (mameise, GPLv3), V3 based on BrickEmuPy CC0, T7 based on
 * asterick/tamago BSD. No ARM JIT, no hardware-specific Paradise code. */
#include "classic_6502/v3cpu.h"
#include "classic_6502/v3lcd.inc"
#include "classic_6502/uracpu.h"
#include "classic_ez_splb.h"
#include "classic_6502/uralcd.inc"
#include "classic_6502/tn_6502_api.h"
#include "classic_6502/tn_t7_port.h"
#include "classic_6502/friends_v8_selector.h"
#include "classic_6502/friends_v8_disk.h"
#include "classic_6502/friends_v8_local_api.h"
#include "classic_6502/friends_v8_peer_disk.h"
#include "classic_6502/friends_v8_legacy.h"
#include "classic_6502/friends_v8_policy.h"
extern uint8_t vintage_t7_ram_read(uint16_t);
extern void vintage_t7_ram_write(uint16_t,uint8_t);
typedef struct f8_device f8_device;
#include "classic_6502/mini191x.h"
#include "classic_6502/dpower_port.h"
#include "classic_dpower_input.h"
#define g_icons cx_icons_v3
#include "classic_6502/icons_v3.h"
#undef g_icons
#define g_icons cx_icons_t7
#include "classic_6502/icons.h"
#undef g_icons
#include "classic_6502/icons_friends.h"
#include "classic_steps.h"
#include "classic_wave_light.h"
#include "pikachu_m37520.h"
#include "pikachu_layout.h"
#include <dirent.h>
#include <sys/stat.h>
#include "classic_dlc21.h"
extern void vintage_figure_rom_set_active(const unsigned char *,unsigned int);
extern void vintage_tn_t7_figure_disconnect(void);
extern void vintage_tn_friends_bump_reset(void);
extern bool vintage_tn_friends_v8_limit(bool unlimited);
extern unsigned vintage_tn_friends_bump_wait(void),vintage_tn_friends_bump_active(void);
extern unsigned vintage_tn_friends_bump_tick(uint64_t,unsigned,bool,uint32_t);
#define CX_COUNT 9
#define CX_URA 8
static inline bool cx_splb(int game){return game==0||game==CX_URA;}
static inline bool cx_icons_enabled(int game){return game<3||game==CX_URA;}
static inline bool cx_has_sensor(int game){return game>=4&&game<CX_URA;}
#define CX_PIXELS (48*31)
#define CX_ICON 40
#define CX_HZ 4000000u
#define CX_SAVE_MAGIC 0x31583654u
static const struct {const char *name,*slug,*rom;uint32_t size,crc;int w,h,pitch;} cx_games[CX_COUNT]={
    {"CONNECTION V3 TEST","connectionv3","Tamagotchi_v3_us_eu.bin",524288,0x301f0e87u,32,30,6},
    {"TAMA-GO TEST","tamago","tamago.bin",655360,0x57401bedu,48,31,5},
    {"FRIENDS TEST","friends","tamagotchi-friends.bin",786432,0xe9b7ab38u,48,31,5},
    {"MINI 2017 TEST","mini2017","TamagotchiMini2017.bin",262144,0x00200c10u,16,16,13},
    {"D-TECTOR US V2 TEST","dtector","DTectorDigiviceUSv2.bin",262144,0x09ff669fu,30,32,7},
    {"D-POWER EU 1.01 TEST","dpower","DPowerDigiviceEU101.bin",98304,0x44ac8f7cu,32,16,7},
    {"POCKET PIKACHU TEST","pocketpikachu","PocketPikachu.bin",PP_ROM_SIZE,PP_ROM_CRC,36,30,5},
    {"POKEMON BREEDER MINI TEST","pokemonbreeder","PokemonBreederMini.min",524288,0xc0460385u,96,64,0},
    {"URATAMA","uratama","TamagotchiUratama_v16.0.bin",524288,0xce2dbaf4u,32,30,6}
};
typedef struct {
    uint8_t pix[CX_PIXELS],icons[10]; bool lcd_on,wave_light,vintage_dp_home,dp_sound;
} cx_frame;
typedef struct {
    int game,slot;uint32_t seq,crc,state_size,core_size;
    uint8_t *rom,*state,*verify,keys;
    pp_core *pp;
    uint8_t *fig_inbox,*fig_next,*fig_active;
    size_t fig_inbox_len,fig_next_len;
    bool fig_command; uint64_t fig_at;
    uint8_t bump_wait,bump_request;bool bump_busy,bump_unlimited;
    f8_device *fv8;
    uint16_t pp_palette[4];uint8_t pp_start_pending;
    uint16_t *icon_cache,*art,*wall_dots;uint8_t *hd;bool wallpaper;cl_motion motion;cl_steps steps;unsigned step_events,step_pending,step_delivered,step_dropped;volatile bool sensor_alive;int64_t touch_due;uint8_t touch;uint32_t card_epoch,card_pending_epoch,card_pending_us;bool card_busy;
    uint16_t dot_tiles[4][13*13];
    bool request,ready,failed,paused;
    const cx_ez_profile *ez_profile;uint8_t ez_request,ez_result;uint32_t ez_value;
    cx_frame frame;cx_frame *ui_frames;
    uint64_t cycles;
    uint32_t sound_seq;
    unsigned ura_bg;
    unsigned ura_pixel;
    uint32_t frames,max_cpu_us,max_draw_us,draw_rects,draw_pixels,frame_skips;
    char save[2][96];
} cx_session;
static int cx_save_read(cx_session *g,int slot,uint8_t *out,uint32_t *seq){
    FILE *f=fopen(g->save[slot],"rb");if(!f)return errno==ENOENT?0:-1;
    cl_save_hdr h;
    bool ok=fread(&h,1,sizeof h,f)==sizeof h&&h.magic==CX_SAVE_MAGIC&&h.version==1&&h.rom_crc==g->crc&&h.sequence&&h.size==g->state_size&&fread(out,1,g->state_size,f)==g->state_size&&fgetc(f)==EOF&&!ferror(f)&&h.crc==cl_crc32(out,g->state_size);
    fclose(f);if(!ok)return -1;*seq=h.sequence;return 1;
}
static int cx_restore(cx_session *g){
    uint32_t a=0,b=0;int ra=cx_save_read(g,0,g->state,&a),rb=cx_save_read(g,1,g->verify,&b);
    if(ra!=1&&rb!=1)return ra==0&&rb==0?0:-1;
    if(rb==1&&(ra!=1||b>a)){memcpy(g->state,g->verify,g->state_size);g->slot=1;g->seq=b;}
    else{g->slot=0;g->seq=a;}return 1;
}
static bool cx_write(cx_session *g){
    const uint32_t seq=g->seq+1;int slot=g->slot^1;if(!seq)return false;
    cl_save_hdr h={CX_SAVE_MAGIC,1,g->crc,seq,g->state_size,cl_crc32(g->state,g->state_size)};
    FILE *f=fopen(g->save[slot],"wb");if(!f)return false;
    bool ok=fwrite(&h,1,sizeof h,f)==sizeof h&&fwrite(g->state,1,g->state_size,f)==g->state_size&&fflush(f)==0&&fsync(fileno(f))==0;
    if(fclose(f))ok=false;
    uint32_t q=0;if(ok)ok=cx_save_read(g,slot,g->verify,&q)==1&&q==seq&&!memcmp(g->state,g->verify,g->state_size);
    if(ok){g->seq=seq;g->slot=slot;}
    ESP_LOGI(TAG,"[CLASSIC6502_SAVE] %s seq=%lu %s",cx_games[g->game].slug,(unsigned long)seq,ok?"OK":"FAILED");return ok;
}
static bool cx_snapshot(cx_session *g){
    if(g->game==6){memcpy(g->state,&g->pp->s,sizeof(pp_state));return true;}
    if(g->game==CX_URA){vintage_ura_state_save(g->state);return true;}
    if(g->game==0){vintage_v3_state_save(g->state);return true;}
    if(g->game==5){vintage_dp_save(g->state);return true;}
    if(g->game>=3){vintage_mini_save(g->state);return true;}
    vintage_t7_eeprom_flush();
    if(vintage_t7_serialize_state(g->state,g->core_size)!=g->core_size)return false;
    vintage_tn_t7_ee_export(g->state+g->core_size);return true;
}
#include "friends_v8_board.inc"
static void cx_keys(cx_session *g,uint8_t keys){if(g->game==6)pp_input(g->pp,keys,g->pp->s.reflect);else if(g->game==CX_URA)vintage_ura_set_keys(keys);else if(g->game==0)vintage_v3_set_keys(keys);else if(g->game==5)vintage_dp_keys(keys);else if(g->game>=3)vintage_mini_keys(keys);else vintage_t7_set_buttons(keys);}
static uint32_t cx_tone(cx_session *g){uint8_t level=0;return g->game==6?pp_tone(g->pp):g->game==CX_URA?vintage_ura_tone_hz():g->game==0?vintage_v3_tone_hz():g->game==5?vintage_dp_tone():g->game>=3?vintage_mini_tone():vintage_t7_snd_tone_hz(&level);}
static void cx_read_frame(cx_session *g,cx_frame *f){
    f->lcd_on=true;f->wave_light=false;f->vintage_dp_home=false;f->dp_sound=false;
    if(g->game==6){pp_frame(g->pp,f->pix,f->icons);return;}
    if(g->game==5){vintage_dp_display(f->pix);f->lcd_on=vintage_dp_lcd_on();f->vintage_dp_home=vintage_dp_home();f->dp_sound=vintage_dp_tone()!=0;return;}
    if(g->game>=3&&g->game!=CX_URA){if(g->game==4){vintage_dt_display(f->pix);f->lcd_on=vintage_dt_lcd_on();
        f->wave_light=dt_glow_active(f->lcd_on,vintage_dt_wave_pin_enabled(),vintage_dt_wave_state(),vintage_dt_wave_elapsed());
    }else vintage_mini_display(f->pix);return;}
    if(!cx_splb(g->game)){vintage_t7_get_display(f->pix);vintage_t7_get_icons(f->icons);return;}
    int mode;const uint8_t *v=g->game==CX_URA?vintage_ura_present_vram(&mode):vintage_v3_present_vram(&mode);
    static const uint8_t seg[10][2]={{0,7},{1,0},{1,1},{1,2},{1,3},{6,3},{6,2},{6,1},{6,0},{5,7}};
    for(int y=0;y<30;y++)for(int x=0;x<32;x++){
        unsigned k=g->game==CX_URA?URA_LCD[y][x]:V3_LCD[y][x];f->pix[y*32+x]=(mode==2||(mode==1&&((v[k>>3]>>(k&7))&1)))?3:0;
    }
    for(int i=0;i<10;i++){unsigned k=g->game==CX_URA?URA_ICONS[i]:seg[i][0]*8+seg[i][1];f->icons[i]=(mode==2||(mode==1&&((v[k>>3]>>(k&7))&1)))?3:0;}
}
static void cx_dt_sensor_task(void *arg){
    cx_session *g=arg;bool was_paused=false;dp_swipe_state swipe={0};
    while(s_emu_running){
        int64_t now=esp_timer_get_time();bool paused;
        portENTER_CRITICAL(&cl_mux);paused=g->paused;portEXIT_CRITICAL(&cl_mux);
        if(paused!=was_paused){g->steps=(cl_steps){0};was_paused=paused;if(paused)swipe=(dp_swipe_state){.down=true,.blocked=true};}
        if(cl_motion_step_sample(&g->motion,now)){
            bool hit=cl_steps_sample(&g->steps,now,g->motion.last);
            if(hit&&!paused){portENTER_CRITICAL(&cl_mux);if(!g->paused){g->step_events++;if(g->step_pending<32)g->step_pending++;else g->step_dropped++;}portEXIT_CRITICAL(&cl_mux);}
        }
        if(!paused&&now>=g->touch_due){int tx=0,ty=0;uint8_t touch=0;g->touch_due=now+10000;
            bool down=bsp_vintage_touch_point(&tx,&ty);if(down)cl_touch_orient(s_flip,&tx,&ty);
            uint32_t duration=0,epoch=0;bool busy=false;
            if(g->game==5){
                portENTER_CRITICAL(&cl_mux);epoch=g->card_epoch;busy=g->card_busy;portEXIT_CRITICAL(&cl_mux);
                duration=dp_swipe_tick(&swipe,epoch,down,tx,ty,esp_timer_get_time());
                if(down&&!busy&&!swipe.blocked&&!swipe.crossed)touch=dp_touch_mask(tx,ty);
            }else if(g->game==6){if(down)touch=pp_touch_mask(tx,ty);}
            else if(down)touch=tx<120?16:32;
            portENTER_CRITICAL(&cl_mux);
            g->touch=g->paused?0:touch;
            if(duration&&!g->paused&&epoch&&epoch==g->card_epoch&&!g->card_pending_us){g->card_pending_us=duration;g->card_pending_epoch=epoch;}
            portEXIT_CRITICAL(&cl_mux);
        }else if(paused){portENTER_CRITICAL(&cl_mux);g->touch=0;portEXIT_CRITICAL(&cl_mux);}
        vTaskDelay(pdMS_TO_TICKS(5)>0?pdMS_TO_TICKS(5):1);
    }
    cl_motion_close(&g->motion);g->sensor_alive=false;vTaskDelete(NULL);
}
/* R3k ClassicDLC21: UI owns files, emulation task owns SPI and mounted memory. */
static cx_session *cx_dlc_session;
#define CX_DLC_FILES 32
#define CX_DLC_NAME 96
static bool cx_dlc_suffix(const char *s,const char *ext){
    size_t a=strlen(s),b=strlen(ext);if(a<b)return false;
    for(size_t i=0;i<b;i++){unsigned x=(unsigned char)s[a-b+i],y=(unsigned char)ext[i];if(x>='A'&&x<='Z')x+=32;if(x!=y)return false;}return true;
}
static void cx_fig_post(cx_session *g,uint8_t *buf,size_t n){
    portENTER_CRITICAL(&cl_mux);uint8_t *old=g->fig_inbox;g->fig_inbox=buf;g->fig_inbox_len=n;g->fig_command=true;portEXIT_CRITICAL(&cl_mux);free(old);
}
static void cx_fig_tick(cx_session *g,uint64_t cycles){
    uint8_t *next=NULL;size_t n=0;bool cmd;
    portENTER_CRITICAL(&cl_mux);cmd=g->fig_command;
    if(cmd){next=g->fig_inbox;n=g->fig_inbox_len;g->fig_inbox=NULL;g->fig_inbox_len=0;g->fig_command=false;}portEXIT_CRITICAL(&cl_mux);
    if(cmd){
        vintage_tn_t7_figure_disconnect();vintage_figure_rom_set_active(NULL,0);
        free(g->fig_active);free(g->fig_next);g->fig_active=NULL;g->fig_next=next;g->fig_next_len=n;g->fig_at=cycles+CX_HZ*5ull/2;
        ESP_LOGI(TAG,"[CLASSIC_DLC21] figure removed; pending=%u",(unsigned)n);
    }
    if(g->fig_next&&cycles>=g->fig_at){
        g->fig_active=g->fig_next;g->fig_next=NULL;
        vintage_figure_rom_set_active(g->fig_active,(unsigned)g->fig_next_len);vintage_t7_figure_set(1);
        ESP_LOGI(TAG,"[CLASSIC_DLC21] figure inserted bytes=%u",(unsigned)g->fig_next_len);
    }
}
static void cx_dlc_notice(const char *a,const char *b){cl_release_keys();cl_msg("DLC",a,b);cl_release_keys();}
static void cx_dlc_menu(void){
    cx_session *g=cx_dlc_session;if(!g||(g->game!=1&&g->game!=2))return;
    const bool fig=g->game==1;
    const char *dir=fig?CL_BASE "dlc/tamago":CL_BASE "dlc/friends";
    mkdir(CL_BASE "dlc",0777);mkdir(dir,0777);
    char (*names)[CX_DLC_NAME]=heap_caps_calloc(CX_DLC_FILES,CX_DLC_NAME,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!names){cx_dlc_notice("NOT ENOUGH RAM",NULL);return;}
    DIR *d=opendir(dir);unsigned n=0;bool more=false;
    if(d){struct dirent *e;while((e=readdir(d))!=NULL){size_t z=strlen(e->d_name);
        if(z>=CX_DLC_NAME||!z||e->d_name[0]=='.'||strchr(e->d_name,'/')||strchr(e->d_name,'\\')||!cx_dlc_suffix(e->d_name,fig?".bin":".txt"))continue;
        if(n>=CX_DLC_FILES){more=true;break;}memcpy(names[n++],e->d_name,z+1);
    }closedir(d);}
    for(unsigned i=1;i<n;i++)for(unsigned j=i;j>0&&strcmp(names[j-1],names[j])>0;j--){char tmp[CX_DLC_NAME];memcpy(tmp,names[j],sizeof tmp);memcpy(names[j],names[j-1],sizeof tmp);memcpy(names[j-1],tmp,sizeof tmp);}
    char (*labels)[22]=heap_caps_calloc(CX_DLC_FILES,22,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!labels){free(names);cx_dlc_notice("NOT ENOUGH RAM",NULL);return;}
    const char *items[CX_DLC_FILES+2];int count=0;items[count++]="BACK";if(fig)items[count++]="REMOVE FIGURE";int base=count;
    for(unsigned i=0;i<n;i++){snprintf(labels[i],22,"%02u %.16s",i+1,names[i]);items[count++]=labels[i];}
    if(!n)cx_dlc_notice(fig?"COPY FIGURE .BIN":"COPY CODE .TXT",fig?"CLASSICS/DLC/TAMAGO":"CLASSICS/DLC/FRIENDS");
    if(more)cx_dlc_notice("FIRST 32 FILES ONLY","ORGANIZE SD FOLDER");
    int r=run_list(fig?"DLC / FIGURES":"DLC / PC CODES",items,count,0);
    if(!s_power_req&&fig&&r==1){cx_fig_post(g,NULL,0);cx_dlc_notice("FIGURE REMOVED","RESUME GAME");}
    else if(!s_power_req&&r>=base&&r<count){
        char path[160];snprintf(path,sizeof path,"%s/%s",dir,names[r-base]);
        struct stat st;
        if(stat(path,&st)!=0||!S_ISREG(st.st_mode)||st.st_size<=0){cx_dlc_notice("FILE NOT READABLE",NULL);}
        else if(fig){
            size_t len=(size_t)st.st_size,used=cx_fig_size(len);
            uint8_t *p=used?heap_caps_malloc(len,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT):NULL;
            if(!used)cx_dlc_notice("BAD FIGURE SIZE",NULL);
            else if(!p)cx_dlc_notice("NOT ENOUGH PSRAM","REMOVE OLD FIGURE");
            else if(!cl_read_exact(path,p,len)||!cx_fig_header(p,used)){free(p);cx_dlc_notice("INVALID FIGURE BIN","AA55 HEADER REQUIRED");}
            else{cx_fig_post(g,p,used);cx_dlc_notice("FIGURE SELECTED","RESUME AND WAIT");}
        }else{
            uint8_t data[128];char code[15];size_t len=(size_t)st.st_size;
            if(len>sizeof data||!cl_read_exact(path,data,len)||!cx_friend_code(data,len,code))cx_dlc_notice("INVALID PC CODE","14 CHARACTERS");
            else{char a[8],b[8];memcpy(a,code,7);a[7]=0;memcpy(b,code+7,8);
                cl_release_keys();cl_msg("ENTER IN PC MENU",a,b);cl_release_keys();}
        }
    }
    free(labels);free(names);
}

#include "classic_splb_present.h"
/* Requests are served between guest chunks by the CPU owner, not the UI task. */
static void cx_ez_service(cx_session *g){
    if(!g->ez_profile)return;
    portENTER_CRITICAL(&cl_mux);
    unsigned cmd=g->ez_request;
    if(cmd){
        bool ok=false;uint32_t value=g->ez_value;
        if(g->paused&&!g->keys&&!g->touch&&!g->failed&&cx_splb(g->game)){
            uint8_t *ram=g->game==CX_URA?vintage_ura_ram():vintage_v3_ram();
            if(cx_ez_ura_wait(ram,g->ez_profile)){portEXIT_CRITICAL(&cl_mux);return;}
            ok=cx_ez_apply(ram,g->ez_profile,cmd,&value);
            if(g->game==CX_URA){
                /* Snapshot on CPU owner; log outside the critical section. */
                const cx_ez_profile *p=g->ez_profile;
                unsigned st=ram[p->stage-0x40],state=ram[p->state-0x40],menu=ram[p->menu-0x40],sub=ram[p->menu_sub-0x40];
                unsigned happy=ram[p->happy-0x40],hunger=ram[p->hunger-0x40];
                unsigned limit=ram[p->grow_limit-0x40]+16u*ram[p->grow_limit+1-0x40];
                g->ez_value=value;g->ez_request=0;g->ez_result=ok?1:2;
                portEXIT_CRITICAL(&cl_mux);
                ESP_LOGI(TAG,"[URA_EZ_R34] cmd=%u ok=%u stage=%u state=%02x menu=%02x sub=%02x happy=%u hunger=%u limit=%u",cmd,(unsigned)ok,st,state,menu,sub,happy,hunger,limit);
                return;
            }
        }else if(g->paused&&!g->keys&&!g->touch&&!g->failed&&(g->game==1||g->game==2)&&
                 !g->bump_busy&&!g->bump_wait&&!g->fig_command&&!g->card_busy&&
                 (g->game!=2||(!vintage_tn_friends_bump_active()&&!vintage_tn_friends_bump_wait()&&!vintage_tn_friends_local_gate_pending()&&(!g->fv8||g->fv8->phase==F8_IDLE)))){
            ok=cx_ez_t7_apply(vintage_t7_ram_read,vintage_t7_ram_write,g->ez_profile,cmd,&value);
        }
        g->ez_value=value;g->ez_request=0;g->ez_result=ok?1:2;
    }
    portEXIT_CRITICAL(&cl_mux);
}
static cx_session *cx_ez_session;
static bool cx_ez_call(cx_session *g,unsigned cmd,uint32_t *value){
    if(!g||!g->ez_profile||!value||s_power_req||!s_emu_running)return false;
    portENTER_CRITICAL(&cl_mux);
    g->ez_value=*value;g->ez_result=0;g->ez_request=(uint8_t)cmd;
    portEXIT_CRITICAL(&cl_mux);
    /* R34: native Ura C animations differ by stage. Use a real elapsed
     * deadline, with slack for slower guest execution on hardware. */
    const int64_t ura_deadline=esp_timer_get_time()+15000000LL;
    for(unsigned i=0;!s_power_req&&s_emu_running&&
        (g->game==CX_URA?esp_timer_get_time()<ura_deadline:i<500u);++i){
        portENTER_CRITICAL(&cl_mux);unsigned result=g->ez_result;portEXIT_CRITICAL(&cl_mux);
        if(result)break;
        vTaskDelay(cl_pm_ticks(5));
    }
    portENTER_CRITICAL(&cl_mux);
    g->ez_request=0;unsigned result=g->ez_result;*value=g->ez_value;
    portEXIT_CRITICAL(&cl_mux);
    if(g->game==CX_URA&&!result)ESP_LOGW(TAG,"[URA_EZ_R34] cmd=%u timeout/cancel",cmd);
    return result==1&&!s_power_req;
}
static bool cx_ez_menu(void){
    cx_session *g=cx_ez_session;
    if(!g||!g->ez_profile)return false;
    const char *const items[]={"EZCARE","EZGOTCHI","EZGROW","BACK"};
    int r=run_list("EZTOOLS",items,4,0);
    if(r<0||r>=3||s_power_req)return false;
    cl_release_keys();uint32_t value=0;bool ok=false;
    if(r==0)ok=cx_ez_call(g,CX_EZ_CARE,&value);
    else if(r==2)ok=cx_ez_call(g,CX_EZ_GROW,&value);
    else if(cx_ez_call(g,CX_EZ_READ_POINTS,&value)){
        uint32_t nv=points_edit(value,g->ez_profile->max_points);
        cl_release_keys();
        if(!s_power_req){ok=(nv==value)||cx_ez_call(g,CX_EZ_WRITE_POINTS,&nv);}
    }
    if(ok)return true;
    if(!s_power_req){cl_msg("EZTOOLS","NOT AVAILABLE","RETURN TO PET");cl_release_keys();}
    return false;
}
static void cx_emu_task(void *arg){
    cx_session *g=arg;int64_t start=esp_timer_get_time();uint64_t cycles=0;
    uint32_t last_hz=0,sound_seq=0;cx_frame f={0};cl_step_burst burst={0};uint8_t wave_last=0,prev_state=0,prev_touch=0;uint64_t wave_end=0,pp_step_end=0,pp_step_next=0,pp_start_end=0,pp_start_next=0;pp_lcd_cache pp_lcd={0};bool sensor_hold=false;dp_input_state dp_in={0};uint32_t card_serial=0,card_window=0;
    bool bump_applied=g->bump_unlimited;
    tn_splb_audio audio_gate={0};
    while(s_emu_running){
        cx_ez_service(g);
        if(g->game==1)cx_fig_tick(g,cycles);
        int64_t begin=esp_timer_get_time();
        if(g->fv8&&f8_cpu_service(g,cycles)){
            /* No catch-up for suspended UI time. Maintain guest counters. */
            start=begin-(int64_t)(cycles/4u);
            if(last_hz){tone_push(cycles*250u,0);last_hz=0;publish_cycles(cycles*250u);}
            vTaskDelay(cl_pm_ticks(1));continue;
        }
        uint64_t goal=(uint64_t)(begin-start)*4u;
        uint64_t target=goal<cycles+80000u?goal:cycles+80000u;
        if(cycles<target){
            pm_hold(s_pm_emu,true);
            while(cycles<target&&s_emu_running){
                uint8_t k;bool paused;portENTER_CRITICAL(&cl_mux);paused=g->paused;k=paused?0:(g->keys|(cx_has_sensor(g->game)?g->touch:0));portEXIT_CRITICAL(&cl_mux);
                if(g->fv8&&g->fv8->visit_settling)k=0;
                if(g->game==4){
                    /* CD0 step bursts are paced by guest time, not the screen refresh. */
                    bool enabled=vintage_dt_step_input_ready(),start_step=false;
                    if(enabled&&!paused&&!burst.phases){portENTER_CRITICAL(&cl_mux);if(g->step_pending){g->step_pending--;g->step_delivered++;start_step=true;}portEXIT_CRITICAL(&cl_mux);}
                    if(cl_step_burst_tick(&burst,cycles,start_step,enabled))k|=8;
                    /* A touch is one wave, not a held switch. Only pulse inside the
                     * ROM's listening windows; actual falling edge makes the choice. */
                    uint8_t state=vintage_dt_wave_state(),elapsed=vintage_dt_wave_elapsed(),touch=k&32;
                    bool gate=vintage_dt_wave_pin_enabled(),in_wave=gate&&state>=0x80&&state<=0x85;
                    /* Original optical reader and its trigger are separate pins. A
                     * single-touch display cannot hold both: latch the trigger only
                     * while the ROM has actually enabled its Wave input. */
                    if(!in_wave||paused||(k&4))sensor_hold=false;
                    else if(k&16)sensor_hold=true;
                    if(sensor_hold)k|=16;
                    bool listening=in_wave&&(state==0x81||state==0x83||state==0x85);
                    if(!paused&&touch&&!prev_touch&&listening&&elapsed>=10){wave_end=cycles+64000;wave_last=state;}
                    /* Outside Wave battle windows keep legacy touch behavior for other
                     * optical protocols (barcodes / scanning). */
                    if(gate&&state>=0x80&&state<=0x86){k&=(uint8_t)~32u;if(!paused&&listening&&state==wave_last&&cycles<wave_end)k|=32;}
                    if(paused)wave_end=0;
                    if(state!=prev_state&&state>=0x80&&state<=0x86)ESP_LOGI(TAG,"[DTECTOR_WAVE] state=%02x elapsed=%u result=%u",state,elapsed,vintage_dt_wave_result());
                    prev_state=state;prev_touch=touch;
                }
                if(g->game==5){
                    bool start_step=false;
                    if(!paused&&dp_step_idle(&dp_in)&&vintage_dp_step_ready()){portENTER_CRITICAL(&cl_mux);if(g->step_pending){g->step_pending--;g->step_delivered++;start_step=true;}portEXIT_CRITICAL(&cl_mux);}
                    const unsigned phase=vintage_dp_card_phase();uint32_t duration=0;
                    if(paused||phase!=DP_CARD_WAIT)card_window=0;
                    else if(!card_window){if(!++card_serial)++card_serial;card_window=card_serial;}
                    portENTER_CRITICAL(&cl_mux);
                    g->card_epoch=card_window;g->card_busy=phase!=DP_CARD_IDLE;
                    if(g->card_pending_us){if(!paused&&card_window&&g->card_pending_epoch==card_window)duration=g->card_pending_us;g->card_pending_us=0;}
                    portEXIT_CRITICAL(&cl_mux);
                    if(phase!=DP_CARD_IDLE){ /* no touch-direction events in reader; physical keys still cancel */
                        portENTER_CRITICAL(&cl_mux);k=paused?0:g->keys;portEXIT_CRITICAL(&cl_mux);
                    }
                    k=(uint8_t)((k&15u)|dp_card_tick(&dp_in,cycles,phase,duration,paused));
                    if(duration)ESP_LOGI(TAG,"[DPOWER_SLASH] duration=%lu us phase=%u",(unsigned long)duration,phase);
                    k=dp_input_tick(&dp_in,cycles,k,paused,start_step);
                }
                if(g->game==6){
                    if(paused){pp_step_end=0;pp_step_next=0;pp_start_end=0;pp_start_next=0;}
                    if(!paused&&cycles>=pp_start_next){bool pulse=false;portENTER_CRITICAL(&cl_mux);if(g->pp_start_pending){--g->pp_start_pending;pulse=true;}portEXIT_CRITICAL(&cl_mux);
                        if(pulse){pp_start_end=cycles+PP_START_CYCLES;pp_start_next=pp_start_end+PP_START_GAP;}}
                    if(!paused&&cycles<pp_start_end)k|=PP_KEY_START;
                    if(!paused&&cycles>=pp_step_next){bool step_ready=false;portENTER_CRITICAL(&cl_mux);if(g->step_pending){g->step_pending--;g->step_delivered++;step_ready=true;}portEXIT_CRITICAL(&cl_mux);
                        if(step_ready){pp_step_end=cycles+80000;pp_step_next=cycles+240000;}}
                    pp_input(g->pp,k,!paused&&cycles<pp_step_end);
                }else cx_keys(g,k);
                if(g->game==2){
                    unsigned tap;bool unlimited;portENTER_CRITICAL(&cl_mux);tap=g->bump_request;g->bump_request=0;unlimited=g->bump_unlimited;portEXIT_CRITICAL(&cl_mux);
                    if(unlimited!=bump_applied){
                        if(!vintage_tn_friends_v8_limit(unlimited)){portENTER_CRITICAL(&cl_mux);g->failed=true;portEXIT_CRITICAL(&cl_mux);break;}
                        bump_applied=unlimited;
                        ESP_LOGI(TAG,"[FRIENDS_V8_LIMIT] %s",unlimited?"UNLIMITED":"ORIGINAL");
                    }
                    unsigned event=g->fv8?vintage_tn_friends_local_drive(cycles,paused,g->fv8->session_seed):vintage_tn_friends_bump_tick(cycles,tap,paused,tap?esp_random():0);
                    unsigned wait=vintage_tn_friends_bump_wait();bool active=vintage_tn_friends_bump_active()!=0||(g->fv8&&f8_phase_get(g)!=F8_IDLE);
                    portENTER_CRITICAL(&cl_mux);unsigned previous_wait=g->bump_wait;g->bump_wait=(uint8_t)wait;g->bump_busy=active;portEXIT_CRITICAL(&cl_mux);
                    if(event||previous_wait!=wait)ESP_LOGI(TAG,"[FRIENDS_BUMP22] event=%u request=%02x wait=%02x active=%d",event,tap,wait,active);
                }
                uint32_t step=(uint32_t)(target-cycles);if(step>4000)step=4000;
                if(g->game==CX_URA){(void)vintage_ura_run((uint64_t)step*URA_TICKS);cycles+=step;}
                else if(g->game==0){(void)vintage_v3_run((uint64_t)step*V3_TICKS);cycles+=step;}
                else if(g->game==6){if(!pp_run(g->pp,step)){ESP_LOGE(TAG,"[POCKET_PIKACHU_FAULT] PC=%04x opcode=%02x",(unsigned)g->pp->s.pc,(unsigned)g->pp->s.op);portENTER_CRITICAL(&cl_mux);g->failed=true;portEXIT_CRITICAL(&cl_mux);break;}cycles+=step;}
                else if(g->game==5){if(!vintage_dp_run_us(step/4u)){ESP_LOGE(TAG,"[DPOWER_FAULT] PC=%04x opcode=%02x",(unsigned)vintage_dp_pc(),(unsigned)vintage_dp_fault_opcode());portENTER_CRITICAL(&cl_mux);g->failed=true;portEXIT_CRITICAL(&cl_mux);break;}cycles+=step;}
                else if(g->game>=3){if(!vintage_mini_run((g->game==4?(uint32_t)(((cycles+step)*3072u/5u)-(cycles*3072u/5u)):step*384u))){ESP_LOGE(TAG,"[MINI191X_FAULT] PC=%04x opcode=%02x",(unsigned)vintage_mini_pc(),(unsigned)vintage_mini_fault_opcode());portENTER_CRITICAL(&cl_mux);g->failed=true;portEXIT_CRITICAL(&cl_mux);break;}cycles+=step;}
                else{uint32_t did=vintage_t7_step_cycles(step);if(g->fv8&&vintage_tn_friends_local_gate_pending()){cycles+=did;break;}if(!did){portENTER_CRITICAL(&cl_mux);g->failed=true;portEXIT_CRITICAL(&cl_mux);break;}cycles+=did;}
                uint32_t hz=cx_tone(g);
                /* Reject transient timer/reload combinations, not guest notes or alarms. */
                if(cx_splb(g->game))hz=tn_splb_audio_tick(&audio_gate,hz,cycles);
                if(hz!=last_hz){tone_push(cycles*250u,hz);if(hz)++sound_seq;last_hz=hz;}
            }
            pm_hold(s_pm_emu,false);
        }
        publish_cycles(cycles*250u);
        bool video_changed=g->game!=6||pp_lcd_changed(&pp_lcd,g->pp->s.lcd,g->pp->s.io[0x39]);
        if(video_changed)cx_read_frame(g,&f);
        /* Both SPLB cores supply guest-transaction-latched snapshots; do not
         * release incomplete frames on a host-time deadline. */
        if(cx_splb(g->game))video_changed=memcmp(&g->frame,&f,sizeof f)!=0;
        bool save,fail;portENTER_CRITICAL(&cl_mux);if(video_changed)g->frame=f;g->cycles=cycles;g->sound_seq=sound_seq;save=g->request&&(!g->fv8||(g->fv8->phase==F8_IDLE&&!vintage_tn_friends_local_gate_pending()));if(save)g->request=false;fail=g->failed;portEXIT_CRITICAL(&cl_mux);
        if(save&&!fail){bool ok=cx_snapshot(g);portENTER_CRITICAL(&cl_mux);g->ready=ok;g->failed=!ok;portEXIT_CRITICAL(&cl_mux);}
        uint32_t spent=(uint32_t)(esp_timer_get_time()-begin);if(spent>g->max_cpu_us)g->max_cpu_us=spent;
        if(fail)break;
        /* Keep 1 ms while active/behind. Wall-clock target and all 1 ms
         * guest slices remain unchanged; only the idle wait is longer. */
        bool quiet;portENTER_CRITICAL(&cl_mux);quiet=!g->keys&&!g->touch&&!g->card_busy&&!g->step_pending&&!g->request&&!g->pp_start_pending&&!g->bump_wait&&!g->bump_busy&&!g->ez_request;portEXIT_CRITICAL(&cl_mux);
        quiet=quiet&&!last_hz&&!burst.phases&&!sensor_hold&&!(g->game==6&&(cycles<pp_step_end||cycles<pp_start_next));
        vTaskDelay(cl_pm_ticks(cl_pm_emu_delay(s_pet_asleep,quiet,cycles>=goal,1)));
    }
    pm_hold(s_pm_emu,false);s_emu_task_alive=false;vTaskDelete(NULL);
}
static uint16_t cx_palette(const cx_session *g,unsigned v){
    /* Ura original blue LCD, RGB565: paper #a7cbd2, ink #277eab. */
    static const uint16_t ura[4]={0xa65au,0x8dd9u,0x5517u,0x23f5u};
    return cl_pal_pick(v,g->game==CX_URA?ura[v&3u]:cl_pal_t7_original[v&3u]);
}
/* Pixel tint independent of LCD paper, including wallpaper. Keep the
 * exact R02 Ura Blue active and inactive blend as the default. */
static const char *const cx_ura_pixel_names[]={"URA BLUE (ORIGINAL)","BLACK","GRAY","ROYAL BLUE","CYAN","GREEN","MINT","PURPLE","PINK","RED","AMBER","BROWN","CUSTOM COLOR >"};
static const char *const cx_v3_pixel_names[]={"URA BLUE","BLACK (ORIGINAL)","GRAY","ROYAL BLUE","CYAN","GREEN","MINT","PURPLE","PINK","RED","AMBER","BROWN","CUSTOM COLOR >"};
static const uint16_t cx_ura_pixel_rgb[]={0x23f5u,0x18c3u,0x632cu,0x196fu,0x0a6bu,0x21c5u,0x1229u,0x490du,0xa271u,0xb104u,0x9a60u,0x4184u};
#define CX_URA_PIXEL_COUNT (sizeof cx_ura_pixel_rgb/sizeof cx_ura_pixel_rgb[0])
#define CX_URA_CUSTOM_BASE 0x10000u
static unsigned cx_ura_pixel_valid(int32_t v){return (v>=0&&((unsigned)v<CX_URA_PIXEL_COUNT||((unsigned)v>=CX_URA_CUSTOM_BASE&&(unsigned)v<=CX_URA_CUSTOM_BASE+0xffffu)))?(unsigned)v:0u;}
static uint16_t cx_ura_pixel_rgb_get(unsigned p){return p>=CX_URA_CUSTOM_BASE?(uint16_t)(p-CX_URA_CUSTOM_BASE):cx_ura_pixel_rgb[p<CX_URA_PIXEL_COUNT?p:0];}
static uint16_t cx_ink_at(const cx_session *g,uint16_t paper,unsigned v){
    if(g->game==CX_URA)return cl_mix64(paper,cx_ura_pixel_rgb_get(g->ura_pixel),v?54:6);
    /* V3 retains the original dark ink by default, independent of paper. */
    if(g->game==0)return v?cx_ura_pixel_rgb_get(g->ura_pixel):g->ura_pixel==1?cl_ghost(paper):cl_mix64(paper,cx_ura_pixel_rgb_get(g->ura_pixel),6);
    return v?cx_palette(g,v):cl_ghost(paper);
}
static void cx_cache_dots(cx_session *g){
    if(g->game==6){for(unsigned v=0;v<4;v++)g->pp_palette[v]=cl_wire(cx_palette(g,v));return;}
    int pitch=cx_games[g->game].pitch;
    uint16_t paper=cx_palette(g,0);
    if(g->wall_dots&&g->art){int gx=(240-cx_games[g->game].w*pitch)/2,gy=(240-cx_games[g->game].h*pitch)/2,w=cx_games[g->game].w*pitch,h=cx_games[g->game].h*pitch;
        for(unsigned v=0;v<4;v++)for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            uint16_t bg=cl_paper_at(g->art,g->wallpaper,gx+x,gy+y);uint16_t ink=cx_ink_at(g,bg,v);
            g->wall_dots[(v*h+y)*w+x]=cl_wire(cl_dot_color(bg,ink,pitch,x%pitch,y%pitch));
        }
    }
    for(unsigned v=0;v<4;v++)for(int y=0;y<pitch;y++)for(int x=0;x<pitch;x++){
        uint16_t ink=cx_ink_at(g,paper,v);
        g->dot_tiles[v][y*pitch+x]=cl_wire(cl_dot_color(paper,ink,pitch,x,y));
    }
}
/* Physical icon geometry: reserve 30px above/below the V3's 192x180 LCD.
 * T7/Friends retain their 40px artwork. HD2 file stride stays 40. */
static int cx_icon_size(const cx_session *g){return cx_splb(g->game)?28:CX_ICON;}
static int cx_icon_x(const cx_session *g,int i){return (i%5)*48+(48-cx_icon_size(g))/2;}
static int cx_icon_y(const cx_session *g,int i){int n=cx_icon_size(g);return i<5?(cx_splb(g->game)?1:2):240-(cx_splb(g->game)?1:2)-n;}
static unsigned cx_icon_bit(const unsigned int *p,int x,int y){return x>=0&&x<20&&y>=0&&y<20&&((p[y]>>(19-x))&1u);}
/* Pixel-centred bilinear coverage, precomputed once per game (32x32 icons). */
static unsigned cx_alpha(const unsigned int *p,int x,int y,int size){
    int sx=((2*x+1)*20*8)/size-8,sy=((2*y+1)*20*8)/size-8,ix=(sx+16)/16-1,iy=(sy+16)/16-1;
    unsigned fx=(unsigned)(sx-16*ix),fy=(unsigned)(sy-16*iy);
    unsigned a=cx_icon_bit(p,ix,iy)*(16-fx)*(16-fy)+cx_icon_bit(p,ix+1,iy)*fx*(16-fy)+cx_icon_bit(p,ix,iy+1)*(16-fx)*fy+cx_icon_bit(p,ix+1,iy+1)*fx*fy;
    return (a+2)/4;
}
static void cx_cache_icons(cx_session *g){
    const unsigned int (*m)[20]=g->game==CX_URA?ura_icon_masks:g->game==0?cx_icons_v3:g->game==1?cx_icons_t7:g_icons_fr;
    int size=cx_icon_size(g);
    for(int i=0;i<10;i++)for(int v=0;v<4;v++)for(int y=0;y<size;y++)for(int x=0;x<size;x++){
        int hx=(2*x+1)*CX_ICON/(2*size),hy=(2*y+1)*CX_ICON/(2*size);
        unsigned a=g->hd?g->hd[(i*CX_ICON+hy)*CX_ICON+hx]:cx_alpha(m[i],x,y,size);if(a>64)a=64;
        uint16_t paper=g->art&&g->wallpaper?cl_paper_at(g->art,true,cx_icon_x(g,i)+x,cx_icon_y(g,i)+y):cx_palette(g,0),ink=cx_ink_at(g,paper,(unsigned)v);
        g->icon_cache[((i*4+v)*size+y)*size+x]=cl_wire(cl_mix64(paper,ink,a));
    }
}
static void cx_icons_line(cx_session *g,const cx_frame *f,uint16_t *out,int x0,int x1,int y){
    if(!cx_icons_enabled(g->game))return;
    int size=cx_icon_size(g),first=y>=cx_icon_y(g,5)?5:0,yy=y-cx_icon_y(g,first);
    if(yy<0||yy>=size)return;
    for(int i=first;i<first+5;i++){
        int a=cx_icon_x(g,i),l=a>x0?a:x0,r=a+size<x1?a+size:x1;
        const uint16_t *tile=g->icon_cache+((i*4+(f->icons[i]&3))*size+yy)*size;
        for(int x=l;x<r;x++)out[2*(x-x0)]=out[2*(x-x0)+1]=tile[x-a];
    }
}
static int cx_x(cx_session *g){return (240-cx_games[g->game].w*cx_games[g->game].pitch)/2;}
static int cx_y(cx_session *g){return (240-cx_games[g->game].h*cx_games[g->game].pitch)/2;}
/* Render one scanline from cached dot shapes, avoiding division and RGB
 * arithmetic for every output pixel. Full, clipped and dirty rects share it. */
static void cx_line_base(cx_session *g,const cx_frame *f,uint16_t *out,int x0,int x1,int y){
    int pitch=cx_games[g->game].pitch,w=cx_games[g->game].w,h=cx_games[g->game].h;
    int gx=cx_x(g),gy=cx_y(g),right=gx+w*pitch;
    uint16_t paper=cl_wire(cx_palette(g,0));
    if(g->art&&g->wallpaper&&g->wall_dots){
        int l=x0>gx?x0:gx,r=x1<right?x1:right;
        if(y<gy||y>=gy+h*pitch||l>=r){l=x1;r=x1;}
        for(int x=x0;x<l;x++){uint16_t c=cl_wire(cl_paper_at(g->art,true,x,y));out[2*(x-x0)]=out[2*(x-x0)+1]=c;}
        if(l<r){int dy=y-gy,x=l,dx=l-gx,cell=dx/pitch,sub=dx%pitch;const uint8_t *row=f->pix+(dy/pitch)*w;
            while(x<r){unsigned v=row[cell]&3u;int n=pitch-sub;if(n>r-x)n=r-x;
                const uint16_t *tile=g->wall_dots+((v*h*pitch+dy)*w*pitch)+(x-gx);
                for(int k=0;k<n;k++){uint16_t c=tile[k];out[2*(x+k-x0)]=out[2*(x+k-x0)+1]=c;}x+=n;cell++;sub=0;}
        }
        for(int x=r;x<x1;x++){uint16_t c=cl_wire(cl_paper_at(g->art,true,x,y));out[2*(x-x0)]=out[2*(x-x0)+1]=c;}
        cx_icons_line(g,f,out,x0,x1,y);return;
    }
    if(y>=gy&&y<gy+h*pitch){
        int l=x0>gx?x0:gx,r=x1<right?x1:right;
        if(l<r){
            int dy=y-gy,cell=(l-gx)/pitch,sub=(l-gx)%pitch,x=l,ty=(dy%pitch)*pitch;
            const uint8_t *row=f->pix+(dy/pitch)*w;
            for(int k=x0;k<l;k++){*out++=paper;*out++=paper;}
            while(x<r){
                const uint16_t *tile=g->dot_tiles[row[cell]&3u]+ty;
                int n=pitch-sub;if(n>r-x)n=r-x;
                for(int k=0;k<n;k++){uint16_t v=tile[sub+k];*out++=v;*out++=v;}
                x+=n;cell++;sub=0;
            }
            for(int k=r;k<x1;k++){*out++=paper;*out++=paper;}
            return;
        }
    }
    for(int x=x0;x<x1;x++){out[2*(x-x0)]=paper;out[2*(x-x0)+1]=paper;}
    cx_icons_line(g,f,out,x0,x1,y);
}
/* Compose the lamp AFTER the normal cached LCD, including clipped strips.
 * Off state is bit-identical to R3c. No effect on the CPU or touch input. */
static void cx_line(cx_session *g,const cx_frame *f,uint16_t *out,int x0,int x1,int y){
    if(g->game==6){pp_render_line(f->pix,f->icons,out,x0,x1,y,g->pp_palette);return;}
    cx_line_base(g,f,out,x0,x1,y);
    if(g->game==4&&f->wave_light)dt_glow_line(out,x0,x1,y);
}
/* Use the existing bounded span planner in 7px units (conservative cost),
 * then map logical cell boundaries to exact fractional physical positions. */
typedef struct {cl_rect_cb emit;void *arg;} pp_span_ctx;
static bool pp_span_emit(void *opaque,int x0,int y0,int x1,int y1){
    pp_span_ctx *p=opaque;return p->emit(p->arg,pp_edge(x0/7),PP_LCD_TOP+pp_edge(y0/7),pp_edge(x1/7),PP_LCD_TOP+pp_edge(y1/7));
}
/* Span planner uses the same bounded cost model as the Epson games. */
static bool cx_dirty(cx_session *g,const cx_frame *last,const cx_frame *f,bool full,cl_rect_cb emit,void *arg){
    if(full)return emit(arg,0,0,240,240);
    int w=cx_games[g->game].w,h=cx_games[g->game].h,p=cx_games[g->game].pitch;
    int left[32],right[32];
    for(int y=0;y<h;y++){
        const uint8_t *a=last->pix+y*w,*b=f->pix+y*w;
        int l=0,r=w;while(l<r&&a[l]==b[l])l++;
        while(r>l&&a[r-1]==b[r-1])r--;
        left[y]=l;right[y]=r;
    }
    if(cx_splb(g->game)){
        /* One bounding rectangle for changed cells AND icons. Stage all its
         * scanlines first, then transfer in a single synchronous BSP transaction. */
        int x0=240,y0=240,x1=0,y1=0;
        for(int y=0;y<h;y++)if(left[y]<right[y]){
            int l=cx_x(g)+left[y]*p,r=cx_x(g)+right[y]*p,t=cx_y(g)+y*p,b=t+p;
            if(l<x0)x0=l;
            if(r>x1)x1=r;
            if(t<y0)y0=t;
            if(b>y1)y1=b;
        }
        for(int i=0;i<10;i++)if(f->icons[i]!=last->icons[i]){
            int l=cx_icon_x(g,i),t=cx_icon_y(g,i),r=l+cx_icon_size(g),b=t+cx_icon_size(g);
            if(l<x0)x0=l;
            if(r>x1)x1=r;
            if(t<y0)y0=t;
            if(b>y1)y1=b;
        }
        return x0>=x1||y0>=y1||emit(arg,x0,y0,x1,y1);
    }else if(g->game==6){pp_span_ctx ctx={emit,arg};if(!cl_spans(left,right,h,0,0,7,pp_span_emit,&ctx))return false;}
    else if(!cl_spans(left,right,h,cx_x(g),cx_y(g),p,emit,arg))return false;
    /* A lamp transition must invalidate the region even when no LCD dot changed.
     * Redraw from the clean base on both edges: no accumulated tint or residue. */
    if(g->game==4&&last->wave_light!=f->wave_light)
        if(!emit(arg,DT_GLOW_X,DT_GLOW_Y,DT_GLOW_X+DT_GLOW_W,DT_GLOW_Y+DT_GLOW_H))return false;
    if(g->game==6){
        for(int i=0;i<8;i++)if(f->icons[i]!=last->icons[i]){
            int x=i<5?85+i*30:i==5?50:i==6?0:25;
            if(!emit(arg,x,0,x+(i<5?30:25),PP_LCD_TOP))return false;
        }
    }
    if(cx_icons_enabled(g->game))for(int i=0;i<10;i++)if(f->icons[i]!=last->icons[i]){
        int x=cx_icon_x(g,i),y=cx_icon_y(g,i),size=cx_icon_size(g);
        if(!emit(arg,x,y,x+size,y+size))return false;
    }
    return true;
}
static bool cx_blit(cx_session *g,const cx_frame *f,int x0,int y0,int x1,int y1){
    int w=2*(x1-x0);if(w<=0||x0<0||x1>240||y0<0||y1>240||y1<=y0)return false;
    int n=(STRIP_BYTES/(w*2))&~1;if(n<2)return false;
    /* LCD154 alone has the 480-to-240 staged shadow-buffer API.
       AMOLED has a native 480x480 panel: send the same snapshot in sync strips. */
#if CONFIG_TAMANEST_BOARD_LCD154
    const bool staged=cx_splb(g->game);
    if(staged)bsp_r02_frame_begin();
#endif
    for(int Y=2*y0;Y<2*y1;Y+=n){
        int end=Y+n<2*y1?Y+n:2*y1;uint16_t *o=s_strip;
        for(int yy=Y;yy<end;yy+=2){uint16_t *line=o;
            if(g->game==6&&yy>Y&&yy/2>PP_LCD_TOP&&pp_row(yy/2)==pp_row(yy/2-1))memcpy(o,o-w,(size_t)w*2);
            else cx_line(g,f,o,x0,x1,yy/2);
            o+=w;
            memcpy(o,line,(size_t)w*2);o+=w;
        }
#if CONFIG_TAMANEST_BOARD_LCD154
        if(staged)bsp_r02_frame_stage(2*x0,Y,2*x1,end,s_strip);
        else
#endif
        if(esp_lv_adapter_dummy_draw_blit(s_disp,2*x0,Y,2*x1,end,s_strip,true)!=ESP_OK)return false;
    }
#if CONFIG_TAMANEST_BOARD_LCD154
    if(staged&&!bsp_r02_frame_end(2*x0,2*y0,2*x1,2*y1,true))return false;
#endif
    g->draw_rects++;g->draw_pixels+=(uint32_t)((x1-x0)*(y1-y0));return true;
}
typedef struct {cx_session *g;const cx_frame *f;} cx_draw_ctx;
static bool cx_emit(void *opaque,int x0,int y0,int x1,int y1){
    cx_draw_ctx *d=opaque;return cx_blit(d->g,d->f,x0,y0,x1,y1);
}
static bool cx_present(cx_session *g,cx_frame *last,bool full){
    cx_frame *f=&g->ui_frames[0];portENTER_CRITICAL(&cl_mux);*f=g->frame;portEXIT_CRITICAL(&cl_mux);
    if((cx_splb(g->game)||g->game==1||g->game==2||g->game==3)&&f->lcd_on){
        bool clear=true;for(int i=0;i<10;i++)if(f->icons[i])clear=false;
        if(vp_due(clear))vp_observe(f->pix,cx_games[g->game].w,cx_games[g->game].h,cx_splb(g->game)?cx_ura_pixel_rgb_get(g->ura_pixel):cl_ink());
    }
    if(!full&&!memcmp(last,f,sizeof *f))return true;
    int64_t begin=esp_timer_get_time();pm_hold(s_pm_disp,true);
    cx_draw_ctx d={g,f};bool ok=cx_dirty(g,last,f,full,cx_emit,&d);
    pm_hold(s_pm_disp,false);if(ok){*last=*f;g->frames++;}
    uint32_t spent=(uint32_t)(esp_timer_get_time()-begin);if(spent>g->max_draw_us)g->max_draw_us=spent;return ok;
}
/* V3 / Tama-GO / Friends: keep the active checkpoint and EEPROM.
 * Other 6502 models: cold reset, no checkpoint or backup of the old pet.
 * Pokemon Mini has its own unchanged native reset path in pmmini_runtime.inc. */
static bool cx_reset_keeps_eeprom(int game){return (game>=0&&game<=2)||game==CX_URA;}
static cx_session *cx_ura_bg_session;
static void cx_ura_pixel_menu(void){
    cx_session *g=cx_ura_bg_session;if(!g)return;
    unsigned old=g->ura_pixel;int sel=old>=CX_URA_CUSTOM_BASE?(int)CX_URA_PIXEL_COUNT:(int)old;
    int r=run_list("PIXEL COLOR",g->game==0?cx_v3_pixel_names:cx_ura_pixel_names,(int)CX_URA_PIXEL_COUNT+1,sel);
    if(r<0)return;
    if(r==(int)CX_URA_PIXEL_COUNT){
        uint16_t before=cx_ura_pixel_rgb_get(old),after=cl_colour_edit(before,"PIXEL COLOR");
        if(after==before)return;
        g->ura_pixel=CX_URA_CUSTOM_BASE+after;
    }else if(r<(int)CX_URA_PIXEL_COUNT)g->ura_pixel=(unsigned)r;else return;
    if(g->ura_pixel!=old)save_flag(g->game==0?"cv3pix":"curapix",(int)g->ura_pixel);
}
static const char *const cx_ura_bg_names[]={"OFF","ORIGINAL BLUE","SOFT","COOL"};
static const char *const cx_ura_bg_ext[]={NULL,"art","bg1","bg2"};
static void cx_ura_bg_menu(bool *wallpaper){
    cx_session *g=cx_ura_bg_session;if(!g)return;
    int r=run_list("URA BACKGROUND",cx_ura_bg_names,4,(int)g->ura_bg);
    if(r<0||r>3||r==(int)g->ura_bg)return;
    if(r){
        uint16_t *newart=cl_optional_art("uratama",cx_ura_bg_ext[r],"TCA1",CL_ART_BYTES);
        if(!newart){cl_msg("BACKGROUND","FILE MISSING / INVALID",NULL);return;}
        if(!g->wall_dots)g->wall_dots=heap_caps_malloc(4u*192u*180u*2u,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
        if(!g->wall_dots){free(newart);cl_msg("BACKGROUND","NOT ENOUGH RAM",NULL);return;}
        free(g->art);g->art=newart;
    }
    g->ura_bg=(unsigned)r;*wallpaper=r!=0;save_flag("curabg",r);
}
static bool cx_play_once(int game,bool restart){
    if(game<0||(game>=7&&game!=CX_URA)||s_emu_running||s_t18||s_emu)return false;
    cx_session *g=heap_caps_calloc(1,sizeof *g,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    if(!g){cl_msg("CLASSIC TMGC","NOT ENOUGH RAM",NULL);return false;}
    g->game=game;g->crc=cx_games[game].crc;g->slot=1;
    if(game==6)s_pmm_b_hold_inhibit=true;
    const char *err=NULL;bool t7_started=false,display_owned=false,dt_panel_off=false,dt_relight=false,reset_requested=false;char path[112];
    vp_loader_begin(cx_games[game].slug,cx_games[game].name);
    g->rom=heap_caps_malloc(cx_games[game].size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(cx_icons_enabled(game))g->icon_cache=heap_caps_malloc(10*4*cx_icon_size(g)*cx_icon_size(g)*sizeof(uint16_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    g->core_size=game==6?sizeof(pp_state):game==CX_URA?vintage_ura_state_size():game==0?vintage_v3_state_size():game==5?vintage_dp_state_size():game>=3?vintage_mini_state_size():vintage_t7_serialize_state(NULL,0);
    if(!g->core_size||g->core_size>65536u){err="CORE STATE SIZE";goto done;}
    g->state_size=g->core_size+(game==1||game==2?TN_T7_EE_BYTES:0);
    g->state=heap_caps_malloc(g->state_size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    g->verify=heap_caps_malloc(g->state_size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    g->ui_frames=heap_caps_calloc(2,sizeof(cx_frame),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!g->rom||(cx_icons_enabled(game)&&!g->icon_cache)||!g->state||!g->verify||!g->ui_frames){err="NOT ENOUGH RAM";goto done;}
    snprintf(path,sizeof path,CL_BASE "roms/%s",cx_games[game].rom);
    if(!cl_read_exact(path,g->rom,cx_games[game].size)||cl_crc32(g->rom,cx_games[game].size)!=g->crc){err="ROM MISSING / BAD CRC";goto done;}
    if(cx_splb(game))g->ez_profile=cx_ez_find(g->crc,cx_games[game].size);
    else if(game==1||game==2)g->ez_profile=cx_ez_t7_find(g->crc,cx_games[game].size);
    vp_loader_step(30);
    if(game==2&&!fv8_assets_bind(g->rom,cx_games[game].size)){err="FRIENDS ROM ASSETS";goto done;}
    mkdir(CL_BASE "saves",0777);for(int k=0;k<2;k++)snprintf(g->save[k],sizeof g->save[k],CL_BASE "saves/%s.%c.6502",cx_games[game].slug,'a'+k);
    if(game==CX_URA){
        int32_t bg=1,pixel=0;nvs_handle_t nv;
        if(nvs_open("settings",NVS_READONLY,&nv)==ESP_OK){if(nvs_get_i32(nv,"curabg",&bg)!=ESP_OK)bg=1;if(nvs_get_i32(nv,"curapix",&pixel)!=ESP_OK)pixel=0;nvs_close(nv);}
        g->ura_pixel=cx_ura_pixel_valid(pixel);
        if(bg<0||bg>3)bg=1;
        if(bg)g->art=cl_optional_art("uratama",cx_ura_bg_ext[bg],"TCA1",CL_ART_BYTES);
        if(g->art){g->wall_dots=heap_caps_malloc(4u*192u*180u*2u,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(!g->wall_dots){free(g->art);g->art=NULL;}}
        g->ura_bg=g->art?(unsigned)bg:0;g->wallpaper=g->ura_bg!=0;
    }else if(cx_splb(game)||game==3){g->art=cl_optional_art(cx_games[game].slug,"art","TCA1",CL_ART_BYTES);if(g->art){unsigned w=cx_games[game].w*cx_games[game].pitch,h=cx_games[game].h*cx_games[game].pitch;g->wall_dots=heap_caps_malloc(4*w*h*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);if(!g->wall_dots){free(g->art);g->art=NULL;}else {g->wallpaper=true;nvs_handle_t nv;int32_t v;if(nvs_open("settings",NVS_READONLY,&nv)==ESP_OK){if(nvs_get_i32(nv,"clwall",&v)==ESP_OK)g->wallpaper=v!=0;nvs_close(nv);}}}}
    if(game==0){
        int32_t pixel=1;nvs_handle_t nv;
        if(nvs_open("settings",NVS_READONLY,&nv)==ESP_OK){if(nvs_get_i32(nv,"cv3pix",&pixel)!=ESP_OK)pixel=1;nvs_close(nv);}
        g->ura_pixel=cx_ura_pixel_valid(pixel);
        if(pixel!=0&&g->ura_pixel==0)g->ura_pixel=1;
    }
    if(cx_splb(game))g->hd=cl_optional_art(cx_games[game].slug,"hd2","TCH2",10*CX_ICON*CX_ICON);
    vp_loader_step(55);
    int restored=cx_restore(g);if(restored<0){err="SAVE INVALID - KEPT";goto done;}
    if(game==CX_URA){
        if(restart&&restored!=1){err="URA RESTART SAVE MISSING - KEPT";goto done;}
        vintage_ura_init(g->rom,cx_games[game].size);
        if(restored&&!vintage_ura_state_load(g->state,g->core_size)){err="URA SAVE INVALID - KEPT";goto done;}
        if(restart){uint32_t before=cl_crc32(vintage_ura_eeprom(),URA_EE_SIZE);vintage_ura_reset();
            if(cl_crc32(vintage_ura_eeprom(),URA_EE_SIZE)!=before){err="URA EEPROM RESET FAILED - KEPT";goto done;}}
    }
    else if(game==0){
        /* V3's HT24LC08 EEPROM is embedded in the existing full checkpoint.
         * On reset, restore it first, then execute the native reset vector.
         * The active A/B checkpoint is verified by cx_play_once; no extra backup. */
        if(restart&&restored!=1){err="V3 RESTART SAVE MISSING - KEPT";goto done;}
        vintage_v3_init(g->rom,cx_games[game].size);
        if(restored&&!vintage_v3_state_load(g->state,g->core_size)){err="V3 SAVE INVALID - KEPT";goto done;}
        if(restart){
            const uint32_t before=cl_crc32(vintage_v3_eeprom(),V3_EE_SIZE);
            vintage_v3_reset(); /* resets CPU/RAM/peripherals, preserves S.ee */
            if(cl_crc32(vintage_v3_eeprom(),V3_EE_SIZE)!=before){err="V3 EEPROM RESET FAILED - KEPT";goto done;}
            ESP_LOGI(TAG,"[CLASSIC_R3k_V3NativeReset08] PC=%04lx EEPROM CRC=%08lx",(unsigned long)vintage_v3_pc(),(unsigned long)before);
        }
        ESP_LOGI(TAG,"[CLASSIC_R3k_V3SaveFix02] %s restored=%d seq=%lu",restart?"reset":"open",restored,(unsigned long)g->seq);
    }
    else if(game==6){
        g->pp=heap_caps_calloc(1,sizeof(pp_core),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
        if(!g->pp){err="NOT ENOUGH RAM";goto done;}
        pp_init(g->pp,g->rom);
        if(restart&&restored!=1){err="PIKACHU SAVE MISSING - KEPT";goto done;}
        if(restored){memcpy(&g->pp->s,g->state,sizeof(pp_state));if(!pp_state_valid(&g->pp->s)){err="PIKACHU SAVE INVALID - KEPT";goto done;}}
        pp_input(g->pp,0,false);
        ESP_LOGI(TAG,"[CLASSIC_R3k_PocketPikachu] [POCKET_PIKACHU_FULL10] restored=%d PC=%04x",restored,(unsigned)g->pp->s.pc);
    }
    else if(game==5){if(!vintage_dp_init(g->rom,cx_games[game].size)||(restored&&!restart&&!vintage_dp_load(g->state,g->core_size))){err="D-POWER STATE INVALID - KEPT";goto done;}}
    else if(game>=3){if(!(game==4?vintage_dt_init(g->rom,cx_games[game].size):vintage_mini_init(g->rom,cx_games[game].size))||(restored&&!restart&&!vintage_mini_load(g->state,g->core_size))){err="MINI STATE INVALID - KEPT";goto done;}}
    else{
        vintage_tn_t7_bind(g->rom,cx_games[game].size);if(restored)vintage_tn_t7_ee_import(g->state+g->core_size);
        vintage_t7_snd_set_mode(0);if(!vintage_t7_init()){vintage_t7_release();err="T7 INIT FAILED";goto done;}t7_started=true;
        if(vintage_t7_is_friends()!=(game==2)){err="T7 ROM TYPE MISMATCH";goto done;}
        if(restored&&!restart&&!vintage_t7_deserialize_state(g->state,g->core_size)){err="T7 SAVE INVALID - KEPT";goto done;}
        vintage_tn_t7_figure_disconnect();vintage_figure_rom_set_active(NULL,0);vintage_tn_friends_bump_reset();
        if(game==2){
            ESP_LOGI(TAG,"[FV8_FIX08] Friends entry reset_reason=%d UI stack free=%u internal heap=%u",(int)esp_reset_reason(),(unsigned)uxTaskGetStackHighWaterMark(NULL),(unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
            cl_friends_unlimited=cl_friends_limit_load();g->bump_unlimited=cl_friends_unlimited;
            if(!vintage_tn_friends_v8_limit(g->bump_unlimited)){err="FRIENDS ROM LIMIT CHECK FAILED";goto done;}
            g->fv8=heap_caps_calloc(1,sizeof *g->fv8,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
            if(!g->fv8){err="FRIENDS UI RAM";goto done;}
            if(restored&&!restart){
                fv8_list list;fv8_id id;fs_disk d;fs_journal next;
                bool native_ok=vintage_tn_friends_local_roster(&list,&id);
                uint32_t native_crc=cl_crc32(g->state,g->state_size);
                if(native_ok&&!fp_recover(CL_BASE "saves",&id,g->seq,native_crc)){
                    err="FRIENDS PEER CHECK - SAVE KEPT";goto done;
                }
                if(native_ok&&fs_disk_open(&d,CL_BASE "saves",&id)){
                    if(!fv8_import_legacy(&d,CL_BASE "saves",&list,g->seq,native_crc))
                        ESP_LOGW(TAG,"[FV8] incomplete legacy friend import, old data kept");
                    if(fs_journal_reconcile(&next,&d.journal,&list)&&
                       !fs_disk_commit(&d,CL_BASE "saves",&next))ESP_LOGW(TAG,"[FV8] metadata recover failed");
                }
            }
            vintage_tn_friends_local_gate_enable(true);
        }
        vintage_t7_ir_bridge_enable(0);vintage_t7_snd_capture(0);vintage_t7_snd_config(CX_HZ,32000);vintage_t7_snd_set_mode(1);
    }
    vp_loader_step(90);vp_loader_end();
    cl_pal_selected=cl_palette_load(100+game);cl_pal_yas=false;
    cx_keys(g,0);cx_cache_dots(g);if(cx_icons_enabled(game))cx_cache_icons(g);cx_read_frame(g,&g->frame);
    cl_release_keys();if(s_power_req)goto done;
    s_present_on=false;while(s_presenting)vTaskDelay(pdMS_TO_TICKS(2));
    esp_lv_adapter_set_dummy_draw(s_disp,true);display_owned=true;s_vlcd_direct=false;
    snprintf(s_game_file,sizeof s_game_file,"classic/%s",cx_games[game].slug);
    s_chime_req=false;tone_reset();publish_cycles(0);cl_audio_apply(cx_games[game].slug,cl_audio_load(cx_games[game].slug));s_game_hz=CX_HZ;s_emu_running=true;s_emu_task_alive=true;
    if(xTaskCreatePinnedToCore(cx_emu_task,"classic6502",game==2?10240:6144,g,7,&s_emu_task_h,1)!=pdPASS){
        s_emu_running=false;s_emu_task_alive=false;s_emu_task_h=NULL;s_game_hz=0;s_vintage_audio=false;err="CPU TASK FAILED";goto done;
    }
    if(game==2){gpio_set_level(BSP_LCD_TOUCH_RST,1);vTaskDelay(pdMS_TO_TICKS(120));ESP_LOGI(TAG,"[FRIENDS_BUMP22] touch ready (BFF/SPECIAL)");}
    if(cx_has_sensor(game)){gpio_set_level(BSP_LCD_TOUCH_RST,1);vTaskDelay(pdMS_TO_TICKS(120));
        g->sensor_alive=true;if(xTaskCreatePinnedToCore(cx_dt_sensor_task,"dtector_imu",3072,g,8,NULL,0)!=pdPASS){g->sensor_alive=false;ESP_LOGE(TAG,"[DIGIVICE_IMU] task allocation failed");if(game==5||game==6){cl_stop_workers();err="SENSOR TASK FAILED";goto done;}}
    }
    if(game==1||game==2)ESP_LOGI(TAG,"[CLASSIC_DLC21] menu ready %s",cx_games[game].slug);
    if(cx_icons_enabled(game))ESP_LOGI(TAG,"[CLASSIC_LCD_SIZE20] %s %dx%d scale=%d",cx_games[game].slug,cx_games[game].w*cx_games[game].pitch,cx_games[game].h*cx_games[game].pitch,cx_games[game].pitch);
    ESP_LOGI(TAG,"TamaNest Classic R3g: %s CRC=%08lx restored=%d state=%lu",cx_games[game].slug,(unsigned long)g->crc,restored,(unsigned long)g->state_size);
    pm_hold(s_pm_ui,false);cx_frame *last=&g->ui_frames[1];bool full=true,leave=false,save_pending=false,save_error=false;
    int64_t c_since=0,next_frame=0,last_save=esp_timer_get_time(),report=last_save,low_since=0;dp_phys_state dp_phys={0};pp_controls pp_phys={0};cl_idle_panel idle={0};bool prev_lcd=true;int64_t idle_report=0;
    cl_dm44_load(100+game);
    ESP_LOGI(TAG,"[CLASSIC_TIMING46] %s timing=%u Hz (0=legacy)",cx_games[game].slug,cl_dm44_rate());
    cl_pm_begin(cx_games[game].slug);
    vp_begin();
    while(!leave&&!s_power_req){
        keys_poll();int64_t now=esp_timer_get_time();uint8_t k=s_keys&7;
        pp_controls_event pe={0};if(game==6)pe=pp_controls_tick(&pp_phys,k,now);
        uint8_t guest=game==6?pe.keys:game==5?dp_physical_tick(&dp_phys,k,now):k;
        if(game==4&&!g->sensor_alive&&now>=g->touch_due){int tx,ty;uint8_t touch=0;g->touch_due=now+12000;
            if(bsp_vintage_touch_point(&tx,&ty)){cl_touch_orient(s_flip,&tx,&ty);touch=g->game==5?dp_touch_mask(tx,ty):(tx<120?16:32);}
            portENTER_CRITICAL(&cl_mux);g->touch=touch;portEXIT_CRITICAL(&cl_mux);
        }
        if(g->fv8){
            f8_phase phase=f8_phase_get(g);
            if(phase==F8_ERROR){err="FRIENDS LINK ERROR - SAVE KEPT";break;}
            if(phase==F8_SELECT||phase==F8_COMMAND||phase==F8_SAVE){
                portENTER_CRITICAL(&cl_mux);g->keys=0;portEXIT_CRITICAL(&cl_mux);
                cl_idle_panel_restore(&dt_panel_off,&dt_relight);
                bool native_wait=phase==F8_SELECT&&fs_text(g->fv8->op)&&!g->fv8->abort;
                if(native_wait&&!g->fv8->native_presented){
                    g->fv8->native_presented=cx_present(g,last,true);
                    if(g->fv8->native_presented&&dt_relight){bsp_display_brightness_set(s_brightness);dt_relight=false;}
                }
                /* Never accept a tap before the native CONNECT frame is visible. */
                /* Text must not wait for a successful LCD transfer; no user selector. */
                (void)f8_ui_service(g,k,&save_pending,&save_error,&last_save);
                idle=(cl_idle_panel){0};
                if(phase==F8_SELECT)full=true;
                else if(phase==F8_COMMAND&&!fs_text(g->fv8->op))full=true;
                else if(phase==F8_SAVE&&g->fv8->op!=4&&g->fv8->op!=5&&g->fv8->op!=0x10)full=true;
                next_frame=0;c_since=0;
                vTaskDelay(cl_pm_ticks(1));continue;
            }
            /* Preserve physical release before returning to the native screen. */
            if(g->fv8->input_blocked){
                int tx,ty;bool touch=bsp_vintage_touch_point(&tx,&ty);
                guest=0;
                if(!k&&!touch)g->fv8->input_blocked=false;
            }
        }
        bool ready,fail;uint32_t sound_seq;portENTER_CRITICAL(&cl_mux);g->keys=guest;if(game==6&&pe.start&&g->pp_start_pending<4)++g->pp_start_pending;ready=g->ready;fail=g->failed;sound_seq=g->sound_seq;portEXIT_CRITICAL(&cl_mux);
        if(fail){err="CORE FAULT - SAVE KEPT";break;}
        bool open_menu=game==6?pe.menu:false;
        if(game!=6){if(k&4){if(!c_since)c_since=now;else if(now-c_since>=2000000LL)open_menu=true;}else c_since=0;}
        if(g->fv8&&f8_phase_get(g)!=F8_IDLE)open_menu=false;
        if(open_menu){
            portENTER_CRITICAL(&cl_mux);g->paused=true;g->keys=0;g->touch=0;g->pp_start_pending=0;g->bump_request=0;g->card_epoch=0;g->card_pending_us=0;portEXIT_CRITICAL(&cl_mux);
            unsigned prev_pal=cl_pal_selected,prev_bg=g->ura_bg,prev_pixel=g->ura_pixel;bool wallpaper=g->wallpaper;cl_idle_panel_restore(&dt_panel_off,&dt_relight);cx_dlc_session=g;cl_dlc21_menu=(game==1||game==2)?cx_dlc_menu:NULL;if(cx_splb(game)){cx_ura_bg_session=g;cl_ura_pixel_picker=cx_ura_pixel_menu;if(game==CX_URA)cl_ura_bg_picker=cx_ura_bg_menu;}cx_ez_session=g->ez_profile?g:NULL;cl_ez_other_menu=g->ez_profile?cx_ez_menu:NULL;int action=cl_quick(&wallpaper,!g->art,100+game,cx_games[game].slug);cl_ez_other_menu=NULL;cx_ez_session=NULL;cl_ura_bg_picker=NULL;cl_ura_pixel_picker=NULL;cx_ura_bg_session=NULL;cl_dlc21_menu=NULL;cx_dlc_session=NULL;idle=(cl_idle_panel){0};leave=action!=CL_RESUME;reset_requested=action==CL_RESET;bool changed_wall=wallpaper!=g->wallpaper;g->wallpaper=wallpaper;
            if(!leave&&(changed_wall||prev_bg!=g->ura_bg||prev_pixel!=g->ura_pixel||prev_pal!=cl_pal_selected||cl_pal_selected==CL_PAL_CUSTOM)){cx_cache_dots(g);if(cx_icons_enabled(game))cx_cache_icons(g);}
            portENTER_CRITICAL(&cl_mux);if(game==2)g->bump_unlimited=cl_friends_unlimited;g->paused=leave;g->keys=0;portEXIT_CRITICAL(&cl_mux);full=true;c_since=0;next_frame=0;now=esp_timer_get_time();if(game==5)dp_phys=(dp_phys_state){0};if(game==6)pp_phys=(pp_controls){0};prev_lcd=true;
        }
        if(!reset_requested&&save_pending&&ready){save_error=!cx_write(g);portENTER_CRITICAL(&cl_mux);g->ready=false;portEXIT_CRITICAL(&cl_mux);save_pending=false;last_save=now;}
        if(!reset_requested&&!save_pending&&(!g->fv8||f8_phase_get(g)==F8_IDLE)&&now-last_save>=SAVE_EVERY_S*1000000LL){portENTER_CRITICAL(&cl_mux);g->ready=false;g->request=true;portEXIT_CRITICAL(&cl_mux);save_pending=true;}
        if(!leave){
            bool lcd_on=true,home=false,card=false;uint8_t touch=0;
            if(game==2){portENTER_CRITICAL(&cl_mux);card=g->bump_busy||g->bump_wait;portEXIT_CRITICAL(&cl_mux);}
            if(cx_has_sensor(game)){portENTER_CRITICAL(&cl_mux);lcd_on=game==6?true:g->frame.lcd_on;home=game==5&&g->frame.vintage_dp_home;touch=g->touch;card=game==5&&g->card_busy;portEXIT_CRITICAL(&cl_mux);}
            bool native_wake=cx_has_sensor(game)&&lcd_on&&!prev_lcd;prev_lcd=lcd_on;
            uint32_t physical=k|((uint32_t)touch<<8);
            bool sleep=cl_idle_tick(&idle,now,physical,sound_seq,0,card,dt_panel_off,home,native_wake);
            /* The Digivices keep their native LCD-off rule; a real LCD-on edge
             * wakes immediately. The host fallback also covers a stuck home flag. */
            if(cx_has_sensor(game)&&!lcd_on)sleep=true;
            if(sleep!=dt_panel_off||!idle_report||now-idle_report>=30000000LL){idle_report=now;ESP_LOGI(TAG,"[CLASSIC_R3k_DisplayFix01] %s idle_ms=%lld keys=%lu sound=%lu lcd=%d home=%d card=%d off=%d target=%d",cx_games[game].slug,(long long)((now-idle.last_activity)/1000),(unsigned long)physical,(unsigned long)sound_seq,lcd_on,home,card,dt_panel_off,sleep);}
            cl_idle_panel_apply(sleep,&dt_panel_off,&dt_relight,&full,&next_frame,cx_games[game].slug);
        }
        if(!leave&&!dt_panel_off){
            unsigned rate=cl_dm44_rate();
            if(!rate){if(now>=next_frame){if(!next_frame)next_frame=now;full=!cx_present(g,last,full);if(dt_relight&&!full){bsp_display_brightness_set(s_brightness);dt_relight=false;}g->frame_skips+=cl_advance_frame(&next_frame,esp_timer_get_time(),16667u);}}
            else if(!next_frame||now>=next_frame){
                /* cx_present already takes a coherent frame snapshot and rejects
                 * duplicates. Do not consume a slot unless a draw was attempted. */
                const int64_t started=esp_timer_get_time();uint32_t before=g->frames;
                full=!cx_present(g,last,full||dt_relight);
                if(full||g->frames!=before)next_frame=started+cl_dm44_period(rate);
                if(dt_relight&&!full){bsp_display_brightness_set(s_brightness);dt_relight=false;}
            }
        }
        if(s_bat_pct>=0&&s_bat_pct<=LOW_BAT_PCT&&!s_bat_chg){if(!low_since)low_since=now;else if(now-low_since>=15000000LL)leave=true;}else low_since=0;
        if(now-report>=30000000LL){uint64_t cyc;portENTER_CRITICAL(&cl_mux);cyc=g->cycles;portEXIT_CRITICAL(&cl_mux);report=now;ESP_LOGI(TAG,"[CLASSIC6502_PERF] %s cycles=%llu frames=%lu drawMaxUs=%lu internal=%u PSRAM=%u rects=%lu pixels=%lu skipped=%lu",cx_games[game].slug,(unsigned long long)cyc,(unsigned long)g->frames,(unsigned long)g->max_draw_us,(unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),(unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),(unsigned long)g->draw_rects,(unsigned long)g->draw_pixels,(unsigned long)g->frame_skips);}
        cl_pm_report(false);
        vTaskDelay(cl_pm_ticks(cl_pm_ui_delay(dt_panel_off,k||guest||save_pending,1)));
    }
    cl_pm_end();
    ESP_LOGI(TAG,"[CLASSIC6502_EXIT_STAGE] stop %s",cx_games[game].slug);
    pm_hold(s_pm_ui,true);portENTER_CRITICAL(&cl_mux);g->paused=true;g->keys=0;portEXIT_CRITICAL(&cl_mux);cl_stop_workers();while(g->sensor_alive)vTaskDelay(pdMS_TO_TICKS(5)>0?pdMS_TO_TICKS(5):1);
    ESP_LOGI(TAG,"[CLASSIC6502_EXIT_STAGE] save %s",cx_games[game].slug);
    if(g->failed&&!err)err="CORE FAULT - SAVE KEPT";
    if(g->fv8&&g->fv8->phase!=F8_IDLE&&!err)err="FRIENDS LINK INTERRUPTED - SAVE KEPT";
    if(!err&&!g->failed){
        if(reset_requested&&!cx_reset_keeps_eeprom(game)){
            if(!cl_reset_slots(g->save[0],g->save[1],g->slot))err="RESET FAILED - CHECK SD";
            else save_error=false;
        }else{
            /* Native-reset devices retain their original active save slots.
             * Commit current EEPROM via the normal A/B checkpoint before reopening.
             * No .before-reset file, no unlink, no EEPROM wipe. */
            cx_keys(g,0);
            if(!cx_snapshot(g)||!cx_write(g))err="SAVE FAILED - CHECK SD";
            else save_error=false;
        }
    }
    if(save_error&&!err)err="AUTOSAVE FAILED";
    if(!err){if(reset_requested)vp_remove(cx_games[game].slug);else vp_commit(cx_games[game].slug,-1);}
    rtc_save_time();
    ESP_LOGI(TAG,"[CLASSIC6502_EXIT] %s cpuMaxUs=%lu drawMaxUs=%lu frames=%lu rects=%lu pixels=%lu skipped=%lu",cx_games[game].slug,(unsigned long)g->max_cpu_us,(unsigned long)g->max_draw_us,(unsigned long)g->frames,(unsigned long)g->draw_rects,(unsigned long)g->draw_pixels,(unsigned long)g->frame_skips);
done:
    vp_loader_end();
    if(cx_has_sensor(game)){ESP_LOGI(TAG,"[DTECTOR_IMU] footfalls=%u delivered=%u dropped=%u samples=%u errors=%u reopens=%u",g->step_events,g->step_delivered,g->step_dropped,g->motion.samples,g->motion.errors,g->motion.reopens);gpio_set_level(BSP_LCD_TOUCH_RST,0);}
    if(game==CX_URA)vintage_ura_release();
    if(game==0)vintage_v3_release();
    if(game==5)vintage_dp_release();
    free(g->pp);
    if(game==2)gpio_set_level(BSP_LCD_TOUCH_RST,0);
    if(t7_started){vintage_tn_friends_bump_reset();vintage_tn_t7_figure_disconnect();vintage_figure_rom_set_active(NULL,0);vintage_t7_snd_set_mode(0);vintage_t7_release();}
    free(g->fig_inbox);free(g->fig_next);free(g->fig_active);
    if(game==1||game==2)vintage_tn_t7_bind(NULL,0);
    if(game==2)fv8_assets_unbind();
    free(g->art);free(g->wall_dots);free(g->hd);free(g->verify);free(g->state);free(g->icon_cache);free(g->rom);free(g->ui_frames);free(g->fv8);free(g);
    if(display_owned){cl_idle_panel_restore(&dt_panel_off,&dt_relight);ESP_LOGI(TAG,"[CLASSIC6502_EXIT_STAGE] display %s",cx_games[game].slug);cl_end_display();}
    cl_pal_selected=0;cl_pal_yas=false;ESP_LOGI(TAG,"[CLASSIC6502_EXIT_STAGE] returned, UI stack free=%u",(unsigned)uxTaskGetStackHighWaterMark(NULL));
    if(game==6)s_pmm_b_hold_inhibit=false;
    if(err&&!s_power_req)cl_msg("CLASSIC TMGC",err,"CHECK SD / USB LOG");
    return reset_requested&&!err&&!s_power_req;
}
static void cx_play(int game){bool restart=false;while(cx_play_once(game,restart))restart=cx_reset_keeps_eeprom(game);}
