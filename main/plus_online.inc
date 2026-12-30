// SPDX-License-Identifier: GPL-3.0-or-later
// Included by main.c after the shared Wi-Fi room UI and transport.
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
    PcLink link;
    Emu original;
    uint16_t gram[GRAM_H][GRAM_W];
    uint8_t sectors[OVL_SLOTS][OVL_SIZE];
} PlusCheckpoint;

static const char *plus_connect(char mode,const char *pin)
{
    wifi_creds_load();
    wifi_txt_import();
    if(!s_wifi_ssid[0])return "SET WI-FI FIRST";
    PlusCheckpoint *backup=heap_caps_malloc(sizeof(*backup),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!backup)return "LOW MEMORY";
    Emu *e=s_emu;
    memcpy(&backup->original,e,sizeof(*e));
    memcpy(backup->gram,e->lcd.gram,sizeof backup->gram);
    for(int i=0;i<OVL_SLOTS;i++)memcpy(backup->sectors[i],e->ovl.mem[i],OVL_SIZE);
    pc_reset(&backup->link,e,mode);
    const char *error="WI-FI FAILED";
    dc_release_keys();
    dc_net_card("ONLINE","WI-FI","CONNECTING");
    portal_prepare();
    g_wifi_lean=true;
    esp_err_t status=wifi_connect(s_wifi_ssid,s_wifi_pass,12000,&error);
    g_wifi_lean=false;
    if(status==ESP_OK){
        // No host LCD, sound or save side effects until both guests finish.
        tc_io_write_hook=NULL;tc_flash_hook=NULL;
        tc_lcd_row_hook=NULL;tc_lcd_done_hook=NULL;
        tc_ir_setup(0,0);
        irl_plus=&backup->link;
        error=dc_net_room(mode,pin,irl_plus,plus_exchange);
        plus_sync();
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
    heap_caps_free(backup);
    return error;
}

static void plus_menu(void *arg)
{
    (void)arg;
    if(!s_emu_parked || !s_date_plus || !s_emu || !s_emu_task_alive ||
       !__atomic_load_n(&plus_offer,__ATOMIC_ACQUIRE) || !irl_plus_idle(pc_armed(s_emu)))return;
    plus_reanchor=true;
    s_btn_mask=0;
    s_present_on=false;
    while(s_presenting)vTaskDelay(1);
    s_vlcd_direct=true;
    pm_hold(s_pm_ui,true);
    tone_reset();
    const char mode=pc_mode(s_emu,s_hexa);
    // Stop the local radio before asking for a room. Never run two drivers.
    irl_game_end();
    const char *error=NULL;
    char pin[7]={0};
    if(!irl_plus_stopped())error="RADIO BUSY";
    else if(dc_net_choose(pin,mode)){
        irl_strip_release(true);
        error=plus_connect(mode,pin);
        irl_strip_release(false);
    }
    if(error){
        dc_net_card("ONLINE   C BACK","ERROR",error);
        int64_t until=esp_timer_get_time()+20000000;
        while(esp_timer_get_time()<until && !keys_poll() && !s_power_req && !s_low_exit)vTaskDelay(pdMS_TO_TICKS(10));
    }
    dc_release_keys();
    tc_ir_touched=0;
    irl_game_start(0,0,M_PLUS,s_emu_task_h);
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
    if(input->touch!=offer){
        input->touch=offer;
        if(offer)s_touch_game=true;
        if(!s_shotbar_on)touch_enable(offer);
        if(!offer)s_touch_game=false;
    }
    int x=0,y=0;
    bool finger=offer && touch_panel(&x,&y);
    bool tap=finger && !input->down && !s_keys && !s_btn_mask;
    input->down=finger;
    bool hold=dc_net_hold(&input->a,offer,s_keys,now);
    if(!hold && !tap)return false;
    input->a=0;
    s_btn_mask=0;
    return emu_call_here(plus_menu,NULL);
}
