// SPDX-License-Identifier: GPL-3.0-or-later
// Included by main.c after the shared Wi-Fi room UI and transport.
#ifdef TN_ID_TASK
#include "id_pages.h"
#endif
extern PcLink *irl_plus;
extern bool irl_plus_stopped(void);

// The UI owns all socket I/O after TLS negotiation. The already allocated
// colour task stack handles both the TLS handshake and guest execution.
static void *plus_arg;
static void (*plus_fn)(void *);
static void plus_sync(void)
{
    while(__atomic_load_n(&plus_fn,__ATOMIC_ACQUIRE))vTaskDelay(1);
}
static void plus_dispatch(void (*fn)(void *),void *arg)
{
    plus_sync();
    plus_arg=arg;
    __atomic_store_n(&plus_fn,fn,__ATOMIC_RELEASE);
}
static void plus_service(void)
{
    void (*fn)(void *)=__atomic_load_n(&plus_fn,__ATOMIC_ACQUIRE);
    if(fn){
        fn(plus_arg);
        __atomic_store_n(&plus_fn,NULL,__ATOMIC_RELEASE);
    }
}
typedef struct { PcLink *link; char *out; int result; } PlusJob;
static void plus_run(void *arg)
{
    PlusJob *job=arg;
    for(int i=0;i<24;i++){
        job->result=pc_step(job->link,job->out);
#ifdef TN_ID_TASK
        if(pc_carrier(job->link->mode) && !id_pages_ok(job->link->e)){job->result=-1;break;}
#endif
        if(job->result!=PC_MORE)break;
    }
}
static int plus_advance(PcLink *link,char *out)
{
    PlusJob job={link,out,PC_MORE};
    plus_dispatch(plus_run,&job);
    plus_sync();
    return job.result;
}
#include "plus_exchange.inc"

typedef struct {
    Emu original;
    uint8_t sectors[OVL_SLOTS][OVL_SIZE];
    uint16_t gram[GRAM_H][GRAM_W];
} PlusSnapshot;
#include "plus_lcd_memory.inc"
_Static_assert(sizeof(PlusSnapshot)==sizeof(Emu)+SAVE_POOL_BYTES+SAVE_GRAM_BYTES,"Plus snapshot layout");

static esp_err_t colour_station(const char **why)
{
    g_wifi_lean=true;
    esp_err_t status=wifi_on();
    if(status!=ESP_OK){
        wifi_off();
        vTaskDelay(pdMS_TO_TICKS(120));
        status=wifi_on();
    }
    if(status!=ESP_OK){
        static char reason[21];
        snprintf(reason,sizeof reason,"WI-FI START %04X",(unsigned)status&65535u);
        *why=reason;
    }else status=wifi_connect(s_wifi_ssid,s_wifi_pass,12000,why);
    g_wifi_lean=false;
    return status;
}
// Retry once only for a pre-upgrade PSA allocation failure, after the
// previous transport and its TLS job have both finished. Never replay data.
static const char *colour_room(char mode,const char *pin,void *ctx,
                               RoomExchange exchange,const bool *started)
{
    const char *error=dc_net_room(mode,pin,ctx,exchange);
    plus_sync();
    if(error!=colour_tls_ram || *started)return error;
    vTaskDelay(pdMS_TO_TICKS(150));
    if(dc_net_cancel())return "CANCELLED";
    error=dc_net_room(mode,pin,ctx,exchange);
    plus_sync();
    return error;
}
#ifdef TN_ID_TASK
#include "id_online.inc"
#endif

static const char *plus_connect(char mode,const char *pin)
{
    wifi_creds_load();
    wifi_txt_import();
    if(!s_wifi_ssid[0])return "SET WI-FI FIRST";
    // Reuse the reserved snapshot only while its producer and writer are
    // blocked in this menu. No SD write or second full PSRAM checkpoint.
    if(!s_snap || s_snap_req || s_save_hold)return "SAVE BUFFER BUSY";
    PlusSnapshot *backup=(PlusSnapshot *)(void *)s_snap;
    PcLink *link=heap_caps_malloc(sizeof(*link),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!link)return "LOW MEMORY";
    portal_prepare();
    colour_reserve();
    Emu *e=s_emu;
    memcpy(&backup->original,e,sizeof(*e));
    memcpy(backup->gram,e->lcd.gram,sizeof backup->gram);
    for(int i=0;i<OVL_SLOTS;i++)memcpy(backup->sectors[i],e->ovl.mem[i],OVL_SIZE);
    pc_reset(link,e,mode);
    const char *error="WI-FI FAILED";
    dc_release_keys();
    dc_net_card("ONLINE","WI-FI","CONNECTING");
    esp_err_t status=colour_station(&error);
    if(status==ESP_OK){
        // No host LCD, sound or save side effects until both guests finish.
        tc_io_write_hook=NULL;tc_flash_hook=NULL;
        tc_lcd_row_hook=NULL;tc_lcd_done_hook=NULL;
        tc_ir_setup(0,0);
        irl_plus=link;
        error=colour_room(mode,pin,irl_plus,plus_exchange,&link->started);
        irl_plus=NULL;
        tc_ir_off();
        tc_io_write_hook=tone_hook;tc_flash_hook=flash_hook;
        tc_lcd_row_hook=lcd_row_hook;tc_lcd_done_hook=lcd_done_hook;
    }else if(!error)error="WI-FI FAILED";
    wifi_off();
    if(error){
        memcpy(e,&backup->original,sizeof(*e));
        memcpy(e->lcd.gram,backup->gram,sizeof backup->gram);
        for(int i=0;i<OVL_SLOTS;i++)memcpy(e->ovl.mem[i],backup->sectors[i],OVL_SIZE);
    }
    heap_caps_free(link);
    colour_restore();
    return error;
}

static void plus_menu(void *arg)
{
    (void)arg;
    if(!s_emu_parked || !s_emu || !s_emu_task_alive ||
       !__atomic_load_n(&plus_offer,__ATOMIC_ACQUIRE))return;
    char mode;
#ifdef TN_4U_TASK
    const bool four=s_emu->dev.nfc_pn512;
    if(four){
        mode=tn4u_online_offer(s_emu);
        if(!mode || mode!=__atomic_load_n(&u4_offer,__ATOMIC_ACQUIRE))return;
        // A timed return may never fall through to HOST / JOIN.
        if(arg && (!u4_returning(mode) || esp_timer_get_time()>=u4_dress.until))return;
    }else
#else
    const bool four=false;
#endif
    if(s_date_plus){
        if(!irl_plus_idle(pc_armed(s_emu)))return;
        mode=pc_mode(s_emu,s_hexa);
    }
#ifdef TN_ID_TASK
#ifdef TN_PS_TASK
    else if(id_kind==M_PS){
        if(!id_offer || !irl_id_idle())return;
        if(ps_peer_armed(s_emu)){
            if(!strchr("SNAOQUB",id_offer))return;
            if(s_emu->pc==0x02500fc6u && ps_peer_wait_mode(s_emu)!=id_offer)return;
        }else if(ps_armed(s_emu)!=id_offer)return;
        mode=id_offer;
    }
#endif
    else if(id_kind && id_offer && id_armed(s_emu) && irl_id_idle())mode=id_offer;
#endif
    else return;
    plus_reanchor=true;
    s_btn_mask=0;
    s_present_on=false;
    while(s_presenting)vTaskDelay(1);
    s_vlcd_direct=true;
    pm_hold(s_pm_ui,true);
    tone_reset();
    // Stop the local radio before asking for a room. Never run two drivers.
    if(!four)irl_game_end();
    const char *error=NULL;
    char pin[7]={0};
    bool resume=false;
#ifdef TN_4U_TASK
    if(four)resume=u4_rejoin(mode,pin,esp_timer_get_time());
#endif
    if(!four && !irl_plus_stopped())error="RADIO BUSY";
    else if(resume || (!arg && dc_net_choose(pin,mode))){
        irl_strip_release(true);
#ifdef TN_ID_TASK
        if(!s_date_plus)error=id_connect(mode,pin);
        else
#endif
            error=plus_connect(mode,pin);
        irl_strip_release(false);
#ifdef TN_4U_TASK
        // Single use, including cancellation or a failed return. The TLS
        // memory retry within id_connect still uses the same ticket.
        if(resume)u4_forget();
#endif
    }
    if(error){
        dc_net_card("ONLINE   C BACK","ERROR",error);
        int64_t until=esp_timer_get_time()+20000000;
        while(esp_timer_get_time()<until && !keys_poll() && !s_power_req && !s_low_exit)vTaskDelay(pdMS_TO_TICKS(10));
    }
    dc_release_keys();
    if(!four){
    tc_ir_touched=0;
#ifdef TN_ID_TASK
#ifdef TN_PS_TASK
    if(id_kind==M_PS)irl_game_start(0xdb3,0,M_PS,s_emu_task_h);
    else
#endif
    if(!s_date_plus)irl_game_start(0,id_ctx,id_kind,s_emu_task_h);
    else
#endif
        irl_game_start(0,0,M_PLUS,s_emu_task_h);
    }
    tone_reset();
    s_btn_mask=0;
    __atomic_store_n(&plus_offer,false,__ATOMIC_RELEASE);
    xSemaphoreTake(s_ready_mtx,portMAX_DELAY);
    memcpy(s_ready,s_gram,GRAM_W*GRAM_H*sizeof(uint16_t));
    s_ready_new=true;s_ready_big=false;s_ready_t=esp_timer_get_time();
    s_r02_frame_madctl=s_emu->lcd.madctl;s_r02_frame_inv=s_emu->lcd.inverted;
    s_r02_frame_valid=true;
    xSemaphoreGive(s_ready_mtx);
    s_vlcd_direct=false;
    panel_fill_black(0,0,SCR_W,SCR_H);
    bezel_draw();
    s_lcd_off_shown=false;
    s_clock_redraw=s_bars_redraw=s_show_all=s_bat_redraw=true;
    s_present_on=true;
    xSemaphoreGive(s_present_req);
    pm_hold(s_pm_ui,false);
}
static bool plus_poll(PlusInput *input,int64_t now,bool allowed)
{
    bool offer=allowed && __atomic_load_n(&plus_offer,__ATOMIC_ACQUIRE) &&
        !s_shotbar_on && !s_low_exit && !s_power_req && !s_lcd_off_shown;
#ifdef TN_4U_TASK
    bool four=!s_t18 && s_emu && s_emu->dev.nfc_pn512;
    bool mix_input=!s_t18 && s_emu && tc_is_mix(s_emu);
    static int64_t touch_after;
#endif
    if(input->touch!=offer){
        input->touch=offer;
        if(offer)s_touch_game=true;
        input->warm=0;
        if(!s_shotbar_on){
            if(offer && s_t18){
                // Keep keys and the game loop running during touch startup.
                gpio_set_level(BSP_LCD_TOUCH_RST,1);
                input->warm=esp_timer_get_time()+120000;
            }else touch_enable(offer);
        }
#ifdef TN_4U_TASK
        if((four || mix_input) && offer){
            input->down=true;
            touch_after=esp_timer_get_time()+60000;
        }
#endif
        if(!offer)s_touch_game=false;
    }
    int x=0,y=0;
    if(input->warm && now>=input->warm){
        touch_ready(true);
        input->down=true;
        input->warm=0;
    }
    bool finger=offer && !input->warm && touch_panel(&x,&y);
    bool tap=finger && !input->down && !s_keys && !s_btn_mask;
    input->down=finger;
    bool hold=dc_net_hold(&input->a,offer,s_keys,now);
#ifdef TN_4U_TASK
    if(mix_input && now<touch_after){input->down=true;tap=false;}
    if(four){
        char mode=__atomic_load_n(&u4_offer,__ATOMIC_ACQUIRE);
        bool request=u4_request;
        u4_request=false;
        if(!offer || !mode || (s_keys&4))return false;
        if(u4_returning(mode) && now<u4_dress.until){
            s_btn_mask=0;
            return emu_call_here(plus_menu,&u4_dress);
        }
        if(now<touch_after){input->down=true;tap=false;}
        // The only shortcut is the explicit 4U WI-FI quick menu item.
        hold=mode=='r' && request;
    }
#endif
    if(!hold && !tap)return false;
    input->a=0;
    s_btn_mask=0;
#ifdef TN_MEETS_TASK
    if(s_t18 || mix_pet)return emu_call_here(on_menu,NULL);
#endif
    return emu_call_here(plus_menu,NULL);
}
