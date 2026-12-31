// SPDX-License-Identifier: GPL-3.0-or-later
// Runs on the parked guest task. No TLS, socket, room code, screen input
// or guest execution here. Only one guest can own the station at a time.
static void net_prepare(void *arg)
{
    NetJob *j=arg;
    if(j->dmc){
        dc_net_memory(j->dmc);
    }
#ifdef TN_MEETS_TASK
    else if(s_t18){
        t18link_stop_now();
    }else if(j->mode=='K'){
        mix_now_shutdown();
    }
#endif
    else{
        if(!s_emu->dev.nfc_pn512){
            irl_game_end();
            if(!irl_plus_stopped()){j->error="RADIO BUSY";return;}
        }
        irl_strip_release(true);
        j->strip=true;
    }
    if(__atomic_load_n(&j->cancel,__ATOMIC_ACQUIRE))return;
    wifi_creds_load();
    wifi_txt_import();
    if(!s_wifi_ssid[0]){j->error="SET WI-FI FIRST";return;}
    if(!j->dmc){
        portal_prepare();
#ifdef TN_MEETS_TASK
        if(s_t18){
            if(heap_caps_get_free_size(T18_FAST)<80*1024 ||
               heap_caps_get_largest_free_block(T18_FAST)<16384)t18_bt_lend_memory();
        }else
#endif
        {
            colour_reserve();
            j->colour=true;
        }
    }
    if(__atomic_load_n(&j->cancel,__ATOMIC_ACQUIRE))return;
    j->station=true;
    const char *why=NULL;
    g_wifi_online_cancel=&j->cancel;
    esp_err_t status=colour_station(&why);
    g_wifi_online_cancel=NULL;
    if(status!=ESP_OK)j->error=why?why:"WI-FI FAILED";
}

// The UI is live throughout association. Join the worker even on timeout,
// cancellation or power-off before moving memory or returning this stack.
static bool net_choose(NetJob *j,char pin[7],bool resume)
{
    plus_dispatch(net_prepare,j);
    // W on /ps is the native group guest. W on /battle is Xros Wars.
    bool go=resume || dc_net_choose(pin,!j->dmc && j->mode=='W'?'?':j->mode);
    if(go && __atomic_load_n(&plus_fn,__ATOMIC_ACQUIRE)){
        dc_net_card("ONLINE",resume?"REJOIN":pin[0]?"JOIN":"HOST","WI-FI   C CANCEL");
        while(__atomic_load_n(&plus_fn,__ATOMIC_ACQUIRE)){
            if(dc_net_cancel()){go=false;break;}
            vTaskDelay(pdMS_TO_TICKS(4)?pdMS_TO_TICKS(4):1);
        }
    }
    if(!go)__atomic_store_n(&j->cancel,true,__ATOMIC_RELEASE);
    plus_sync();
    if(!go)j->error=NULL;
    return go && !j->error;
}

static void net_finish(NetJob *j)
{
    if(j->station)wifi_off();
    if(j->dmc)dc_net_return();
    if(j->colour)colour_restore();
    if(j->strip)irl_strip_release(false);
}
