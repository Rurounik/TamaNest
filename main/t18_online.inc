// SPDX-License-Identifier: GPL-3.0-or-later
// T18 is paused between guest slices, including discovery and local consent.
// WSS belongs to the UI. The 8 KiB ARM guest stack never runs TLS.
#include "mix_session.h"
_Static_assert(sizeof(MixCheckpoint)==sizeof(PlusSnapshot),"M!X rollback space");

static char on_route_mode(const T18Wifi *w)
{
    return w->mix_tick || w->activity=='L' || w->activity=='D'?'K':'Z';
}

static const char *on_title(char a)
{
    switch(a){
    case 'L':case 'p':return "M!X PLAY";
    case 'f':return "M!X FORTUNE";
    case 'm':return "M!X PROPOSE";
    case 'g':return "M!X ITEM GIVE";
    case 'D':case 'r':return "M!X ITEM RECEIVE";
    case 's':return "M!X GIFT";
    case 'P':return "PLAYDATE";
    case 'G':return "GIFT - GIVE";
    case 'R':return "GIFT - RECEIVE";
    case 'M':return "MARRY";
    case 'V':return "TRAVEL - VISIT";
    case 'I':return "TRAVEL - INVITE";
    default:return "TAMA PET";
    }
}

static const char *on_exchange(esp_transport_handle_t ws,void *ctx,const char *pin)
{
    T18Wifi *w=ctx;
    char *in=(char *)w->in;
    bool code=false,paired=false,asked=false,finished=false,accept_b=false;
    int64_t until=esp_timer_get_time()+15000000,redraw=0;
    for(;;){
        int64_t now=esp_timer_get_time();
        if(now>=until)return "TIMEOUT";
        if(dc_net_cancel())return "CANCELLED";
        if(w->active && !finished){
            plus_dispatch(t18_wifi_step,w);
            plus_sync();
            if(w->result==ON_ERROR)return "SYNC ERROR";
            if(w->result==ON_MORE)continue;
            if(w->result==ON_WRITE){
                int count=(int)w->nout;
                if(esp_transport_ws_send_raw(ws,WS_TRANSPORT_OPCODES_FIN|DC_BINARY,
                                             (char *)w->out,count,3500)!=count)return "LINK FAILED";
                if(now>=redraw){
                    char msg[21];
                    snprintf(msg,sizeof msg,"IR %u   C CANCEL",w->frames%10000u);
                    dc_net_card(on_title(w->activity),"LINKING",msg);
                    redraw=now+400000;
                }
                continue;
            }
            if(w->result==ON_DONE){
                char ok='A';
                if(!dc_net_send(ws,&ok,1))return "LINK FAILED";
                finished=true;
                dc_net_card(on_title(w->activity),"SYNC","WAITING FOR PEER");
            }
        }
        // A held OK/HOST must not count as consent to the activity.
        if(!(s_keys&2))accept_b=true;
        if(paired && accept_b && !asked && (s_keys&2)){
            char go[2]={'B',w->activity};
            if(!dc_net_send(ws,go,2))return "LINK FAILED";
            asked=true;
            dc_net_card(on_title(w->activity),"READY","WAITING   C CANCEL");
        }
        bool binary=false;
        int n=dc_net_frame(ws,in,ON_CAP,&binary);
        if(n<0)return "DISCONNECTED";
        if(!n)continue;
        if(binary){
            if(!w->active || finished || w->result!=ON_READ)return "SYNC ERROR";
            w->nin=(unsigned)n;
            continue;
        }
        if(n==7 && in[0]=='C' && !*pin && !code && !paired){
            for(int i=1;i<=6;i++)if(in[i]<'0' || in[i]>'9')return "BAD CODE";
            dc_net_card("ROOM CODE",in+1,"WAITING   C BACK");
            code=true;
            until=now+93000000;
        }else if(n!=1)return "SYNC ERROR";
        else if(*in=='R' && !paired && (code || *pin)){
            paired=true;
            accept_b=w->mix_tick || !(s_keys&2);
            dc_net_card(on_title(w->activity),"B START","B ON BOTH   C BACK");
            until=now+34000000;
        }else if((*in=='S' || *in=='W') && asked && !w->started){
            w->started=true;
            if(!t18_wifi_begin(w,*in=='S'))return "LOW MEMORY";
            dc_net_card(on_title(w->activity),"LINKING","C  CANCEL");
            until=now+120000000;
        }else if(*in=='M')return "CHECK ACTIVITIES";
        else if(*in=='X')return "ROOM CLOSED";
        else if(*in=='K' && finished)return NULL;
        else return "SYNC ERROR";
    }
}

static const char *mix_connect_room(T18Wifi *w,const char *pin)
{
    wifi_creds_load();
    wifi_txt_import();
    if(!s_wifi_ssid[0])return "SET WI-FI FIRST";
    portal_prepare();
    if(!s_snap || s_snap_req || s_save_hold || !s_pg_on)return "SAVE BUFFER BUSY";
    IdPages *pages=heap_caps_malloc(sizeof(*pages),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!pages)return "LOW MEMORY";
    MixCheckpoint *save=(MixCheckpoint *)(void *)s_snap;
    colour_reserve();
    dc_release_keys();
    const char *error="WI-FI FAILED";
    dc_net_card("M!X ONLINE","WI-FI","CONNECTING");
    if(colour_station(&error)==ESP_OK){
        tc_flash_hook=NULL;tc_lcd_row_hook=NULL;tc_lcd_done_hook=NULL;
        mix_checkpoint(s_emu,save,pages);
        error=colour_room('K',pin,w,on_exchange,&w->started);
        bool commit=!error && w->active && w->result==ON_DONE && id_pages_ok(s_emu);
        if(!commit && !error)error="SYNC ERROR";
        mix_finish(save,commit);
        tc_mix_tx=mix_now_tx;tc_mix_rx=mix_now_rx;
        tc_flash_hook=flash_hook;tc_lcd_row_hook=lcd_row_hook;tc_lcd_done_hook=lcd_done_hook;
    }else if(!error)error="WI-FI FAILED";
    wifi_off();
    colour_restore();
    heap_caps_free(pages);
    return error;
}

// The existing T18 task is parked. Let it drain ESP-NOW and associate
// while the UI handles HOST/JOIN. No socket is opened before confirmation.
// TLS still uses its dedicated stack, never the 8 KiB ARM guest stack.
typedef struct { bool cancel; const char *error; } OnSetup;
static void on_prepare(void *arg)
{
    OnSetup *job=arg;
    t18link_stop_now();
    if(__atomic_load_n(&job->cancel,__ATOMIC_ACQUIRE))return;
    wifi_creds_load();
    wifi_txt_import();
    if(!s_wifi_ssid[0]){job->error="SET WI-FI FIRST";return;}
    portal_prepare();
    if(__atomic_load_n(&job->cancel,__ATOMIC_ACQUIRE))return;
    if(heap_caps_get_free_size(T18_FAST)<80*1024 || heap_caps_get_largest_free_block(T18_FAST)<16384)
        t18_bt_lend_memory();
    const char *why=NULL;
    g_wifi_t18=&job->cancel;
    esp_err_t status=colour_station(&why);
    g_wifi_t18=NULL;
    if(status!=ESP_OK)job->error=why?why:"WI-FI FAILED";
}

static const char *on_choose(T18Wifi *w,char pin[7])
{
    OnSetup job={0};
    w->age_ms=t18link_wifi_age();
    plus_dispatch(on_prepare,&job);
    char mode=on_route_mode(w);
    bool go=dc_net_choose(pin,mode);
    if(go && __atomic_load_n(&plus_fn,__ATOMIC_ACQUIRE)){
        dc_net_card("ONLINE",pin[0]?"JOIN":"HOST","WI-FI   C CANCEL");
        while(__atomic_load_n(&plus_fn,__ATOMIC_ACQUIRE)){
            if(dc_net_cancel()){go=false;break;}
            vTaskDelay(pdMS_TO_TICKS(4));
        }
    }
    if(!go)__atomic_store_n(&job.cancel,true,__ATOMIC_RELEASE);
    // Join the worker on every path, including C, timeout and power-off.
    // Nothing may reclaim the arenas or use the setup result before this.
    plus_sync();
    const char *error=NULL;
    if(go)error=job.error?job.error:colour_room(mode,pin,w,on_exchange,&w->started);
    wifi_off();
    return error;
}

static void on_menu(void *arg)
{
    (void)arg;
    if(!s_emu_parked || !s_emu_task_alive || s_snap_req || s_save_hold)return;
    bool mix=!s_t18;
    char activity=mix?mix_online_offer():(t18link_wifi_ready()?t18g_ir_activity():0);
    if(!activity)return;
    plus_reanchor=true;
    s_btn_mask=0;
    t18_wifi_hold=!mix;      /* avoid a restore/reloan on the ESP-NOW handoff */
    t18_peer_strip(true);    /* acknowledged by the AMOLED presenter while still running */
    s_present_on=false;
    while(s_presenting)vTaskDelay(1);
    s_vlcd_direct=true;
    pm_hold(s_pm_ui,true);
    tone_reset();
    if(mix)mix_now_shutdown();
    char pin[7]={0};
    const char *error=NULL;
    T18Wifi *w=heap_caps_calloc(1,sizeof(*w),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!w){if(!mix)t18link_stop_now();error="LOW MEMORY";}
    else{
        w->activity=activity;
        if(mix){
            w->mix_tick=mix_online_tick;
            if(dc_net_choose(pin,'K'))error=mix_connect_room(w,pin);
        }else error=on_choose(w,pin);
        t18_wifi_end(w,!error && w->active && w->result==ON_DONE);
        heap_caps_free(w);
    }
    if(error){
        dc_net_card("ONLINE   C BACK","ERROR",error);
        int64_t end=esp_timer_get_time()+20000000;
        while(esp_timer_get_time()<end && !keys_poll() && !s_power_req && !s_low_exit)
            vTaskDelay(pdMS_TO_TICKS(10));
    }
    dc_release_keys();
    tone_reset();
    s_btn_mask=0;
    kq_reset();
    __atomic_store_n(&plus_offer,false,__ATOMIC_RELEASE);
    xSemaphoreTake(s_ready_mtx,portMAX_DELAY);
    if(mix){
        memcpy(s_ready,s_gram,GRAM_W*GRAM_H*sizeof(uint16_t));
        s_r02_frame_madctl=s_emu->lcd.madctl;s_r02_frame_inv=s_emu->lcd.inverted;
        s_r02_frame_valid=true;
    }
    s_ready_new=true;s_ready_big=false;s_ready_t=esp_timer_get_time();
    xSemaphoreGive(s_ready_mtx);
    s_vlcd_direct=false;
    panel_fill_black(0,0,SCR_W,SCR_H);
    bezel_draw();
    s_lcd_off_shown=false;
    s_clock_redraw=s_bars_redraw=s_show_all=s_bat_redraw=true;
    s_present_on=true;
    xSemaphoreGive(s_present_req);
    t18_wifi_hold=false;
    // M!X keeps the DMA loan until the native UART closes or retries locally.
    if(!mix){
        t18_peer_strip(false);
        t18_bt_unlend_memory();
    }
    pm_hold(s_pm_ui,false);
}
