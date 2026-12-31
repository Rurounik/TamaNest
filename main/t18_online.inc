// SPDX-License-Identifier: GPL-3.0-or-later
// T18 is paused between guest slices, including discovery and local consent.
// WSS belongs to the UI. The 8 KiB ARM guest stack never runs TLS.
static const char *on_title(char a)
{
    switch(a){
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
    bool code=false,paired=false,asked=false,finished=false;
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
        if(paired && !asked && (s_keys&2)){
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

static const char *on_connect(T18Wifi *w,const char *pin)
{
    wifi_creds_load();
    wifi_txt_import();
    if(!s_wifi_ssid[0])return "SET WI-FI FIRST";
    portal_prepare();
    /* Keep the warm full cache when there is room. For leaner boards,
     * leave a small executable arena available through the exchange. */
    if(heap_caps_get_free_size(T18_FAST)<80*1024 || heap_caps_get_largest_free_block(T18_FAST)<16384)
        t18_bt_lend_memory();
    dc_release_keys();
    const char *error="WI-FI FAILED";
    g_wifi_t18=true;
    esp_err_t station=colour_station(&error);
    g_wifi_t18=false;
    if(station==ESP_OK)
        error=colour_room('Z',pin,w,on_exchange,&w->started);
    else if(!error)error="WI-FI FAILED";
    wifi_off();
    return error;
}

static void on_menu(void *arg)
{
    (void)arg;
    if(!s_t18 || !s_emu_parked || !s_emu_task_alive || s_snap_req || s_save_hold ||
       !t18link_wifi_ready())return;
    char activity=t18g_ir_activity();
    if(!activity)return;
    plus_reanchor=true;
    s_btn_mask=0;
    t18_wifi_hold=true;      /* avoid a restore/reloan on the ESP-NOW handoff */
    t18_peer_strip(true);    /* acknowledged by the AMOLED presenter while still running */
    s_present_on=false;
    while(s_presenting)vTaskDelay(1);
    s_vlcd_direct=true;
    pm_hold(s_pm_ui,true);
    tone_reset();
    t18link_stop_now();
    char pin[7]={0};
    const char *error=NULL;
    T18Wifi *w=heap_caps_calloc(1,sizeof(*w),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!w)error="LOW MEMORY";
    else{
        w->activity=activity;
        if(dc_net_choose(pin,'Z'))error=on_connect(w,pin);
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
    t18_peer_strip(false);
    t18_bt_unlend_memory();
    pm_hold(s_pm_ui,false);
}
