/* SPDX-License-Identifier: GPL-3.0-or-later
 * Included from dmc_session.inc. The UI owns the paused guest exactly as in
 * the Bank. Do not run a socket on the ESP-NOW or emulator task. */
#include "esp_transport.h"
#include "esp_transport_ssl.h"
#include "esp_transport_ws.h"
#include "esp_crt_bundle.h"
static void dc_net_big(int x,int y,const char *s)
{
    int w=(int)strlen(s)*16;
    if(x<0)x=(VL-w)/2;
    /* Double the existing 8x8 font in place, bottom-right first. */
    vlcd_text(x,y,s,2);
    for(int r=7;r>=0;r--) for(int j=w/2-1;j>=0;j--){
        uint8_t c=s_vlcd[(y+r)*VL+x+j];
        vlcd_rect(x+j*2,y+r*2,2,2,c);
    }
}
static void dc_net_card(const char *title,const char *big,const char *bottom)
{
    vlcd_clear(0);
    vlcd_text_center(19,title,2);
    vlcd_rect(6,52,148,48,1);
    dc_net_big(-1,68,big);
    vlcd_text_center(130,bottom,2);
    vlcd_present();
}
static bool dc_net_cancel(void)
{
    return (keys_poll()&4) || s_low_exit || s_power_req ||
      (s_bat_pct>=0 && s_bat_pct<=LOW_BAT_PCT && !s_bat_chg && !s_low_ack);
}
/* A moves focus and B selects. C backs out. One hit per touch, even if
 * the finger remains on the panel while changing screens. */
static bool dc_net_choose(char pin[7],uint8_t mode)
{
    bool held=true,pad=false,redraw=true;
    int focus=0,n=0;
    int64_t end=esp_timer_get_time()+90000000;
    while (esp_timer_get_time()<end && !s_power_req && !s_low_exit){
        if(redraw){
            vlcd_clear(0);
            if(!pad){
                vlcd_text_center(9,mode==DMC_PORT_PEN?"PENDULUM ONLINE":"DIGIMON ONLINE",2);
                for(int k=0;k<2;k++){
                    vlcd_rect(4,29+k*54,152,49,1);
                    if(focus==k)vlcd_frame(4,29+k*54,152,49,2);
                    dc_net_big(-1,45+k*54,k?"JOIN":"HOST");
                }
                vlcd_text_center(143,"C  LOCAL",2);
            }else{
                char digits[]="------";
                memcpy(digits,pin,n);
                dc_net_big(-1,6,digits);
                for(int k=0;k<12;k++){
                    int x=(k%3)*160/3,y=28+(k/3)*33;
                    int d=dc_net_digit(k);
                    char s[2]={(char)('0'+d),0};
                    vlcd_rect(x+1,y+1,51,31,1);
                    if(focus==k)vlcd_frame(x+1,y+1,51,31,2);
                    if(d>=0)dc_net_big(x+18,y+8,s);
                    else vlcd_text(x+16,y+12,k==9?"DEL":"OK",2);
                }
            }
            vlcd_present();redraw=false;
        }
        vTaskDelay(pdMS_TO_TICKS(10)?pdMS_TO_TICKS(10):1);
        uint8_t key=keys_poll();
        int x=0,y=0;
        bool down=touch_panel(&x,&y);
        int hit=down && !held ? dc_net_hit(pad,x/3,y/3) : -1;
        held=down;
        if(key&4){
            if(!pad)return false;
            n=0;pin[0]=0;focus=1;pad=false;redraw=true;continue;
        }
        if(key&1){focus=(focus+1)%(pad?12:2);redraw=true;continue;}
        if(key&2)hit=focus;
        if(hit<0)continue;
        focus=hit;redraw=true;
        if(!pad){
            if(!hit)return true;
            pad=true;focus=0;continue;
        }
        if(hit==11){if(n==6)return true;continue;}
        if(hit==9){if(n)pin[--n]=0;continue;}
        if(n<6){
            pin[n++]=(char)('0'+dc_net_digit(hit));
            pin[n]=0;
            if(n==6)focus=11;
        }
    }
    return false;
}
static bool dc_net_send(esp_transport_handle_t ws,char *p,int n)
{
    /* IDF masks the bytes in place before restoring them. Always use RAM. */
    return esp_transport_ws_send_raw(ws,WS_TRANSPORT_OPCODES_FIN|WS_TRANSPORT_OPCODES_TEXT,
                                     p,n,2000)==n;
}
static int dc_net_read(esp_transport_handle_t ws,char *p)
{
    int m=esp_transport_poll_read(ws,18);
    if(m<=0)return m;
    int n=esp_transport_read(ws,p,33,1500);
    /* With control propagation off the IDF answers ping and consumes pong
     * internally. Both return zero with a cleared frame header. */
    if(n==0 && esp_transport_ws_get_read_opcode(ws)==WS_TRANSPORT_OPCODES_NONE)return 0;
    if(n<1)return -1;
    int size=esp_transport_ws_get_read_payload_len(ws);
    if(size<n || size>33 || !esp_transport_ws_get_fin_flag(ws) ||
       esp_transport_ws_get_read_opcode(ws)!=WS_TRANSPORT_OPCODES_TEXT)return -1;
    while(n<size){
        m=esp_transport_read(ws,p+n,size-n,1500);
        if(m<=0)return -1;
        n+=m;
    }
    p[n]=0;
    return n;
}
static const char *dc_net_exchange(esp_transport_handle_t ws,DcBattle *b,const char *pin)
{
    char in[34],out[34]={pin[0]?'J':'H',(char)b->mode};
    if(pin[0])memcpy(out+2,pin,6);
    if(!dc_net_send(ws,out,pin[0]?8:2))return "LINK FAILED";
    bool paired=false,asked=false,code=false;
    int64_t until=esp_timer_get_time()+12000000;
    while(!b->done){
        if(esp_timer_get_time()>=until)return "TIMEOUT";
        if(dc_net_cancel()){
            out[0]='X';dc_net_send(ws,out,1);return "CANCELLED";
        }
        if(paired && !asked && !b->started && (s_keys&2)){
            out[0]='B';
            if(!dc_net_send(ws,out,1))return "LINK FAILED";
            asked=true;
        }
        int n=dc_net_read(ws,in);
        if(n<0)return "DISCONNECTED";
        if(!n)continue;
        if(n==7 && *in=='C' && !pin[0] && !code && !paired){
            for(int j=1;j<=6;j++)if(in[j]<'0'||in[j]>'9')return "BAD CODE";
            code=true;
            dc_net_card("ROOM CODE",in+1,"WAITING   C BACK");
            until=esp_timer_get_time()+93000000;
        }else if(n==1 && *in=='R' && !paired && (code||pin[0])){
            paired=true;
            dc_net_card("CONNECTED","B START","C  CANCEL");
            until=esp_timer_get_time()+34000000;
        }else{
            if(n==1 && *in=='N')return "CODE OR MODE";
            if(n==1 && *in=='L')return "TRY LATER";
            if(n==1 && *in=='T')return "ROOM BUSY";
            if(n==1 && *in=='X')return "ROOM CLOSED";
            if(!paired)return "LINK FAILED";
            if(!b->started){
                dc_net_card("ONLINE","BATTLE","SYNCING");
                until=esp_timer_get_time()+19000000;
            }
            int send=dc_net_step(b,in,n,out);
            if(send<0)return "SYNC ERROR";
            if(send && !dc_net_send(ws,out,send))return "LINK FAILED";
        }
    }
    return NULL;
}
#include "dmc_https.inc"

#ifdef ESP_PLATFORM
/* The color Tamagotchi buffer is idle in DMC. Guarantee a replacement
 * BEFORE yielding it to Wi-Fi, so a fragmented heap cannot force a reset.
 * Never release DMC's own buffers or touch another active emulator. */
static bool dc_borrowed;
static void dc_net_memory(Dmc *d)
{
    if(!d || d!=dc_guest || dc_state()!=DC_PAUSED || !s_dmc_active || dc_borrowed ||
       s_emu || s_t18 || s_cls || s_emu_lent || s_bt_lent || !s_emu_buf ||
       !esp_ptr_internal(s_emu_buf))return;
    portal_prepare();
    Emu *alternate=heap_caps_calloc(1,sizeof(Emu),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!alternate)return;
    Emu *idle=s_emu_buf;
    s_emu_buf=alternate;
    heap_caps_free(idle);
    dc_borrowed=true;
}
static void dc_net_return(void)
{
    if(!dc_borrowed || !s_emu_buf || s_emu || s_t18 || s_cls || s_emu_lent || s_bt_lent)return;
    for(int i=0;i<5;i++){
        Emu *fast=heap_caps_calloc(1,sizeof(Emu),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
        if(fast){
            Emu *old=s_emu_buf;
            s_emu_buf=fast;
            heap_caps_free(old);
            dc_borrowed=false;
            return;
        }
        vTaskDelay(pdMS_TO_TICKS(60));
    }
    ESP_LOGW(TAG,"[R84] idle emulator buffer kept in PSRAM");
}
#endif
static const char *dc_net_wss(DcBattle *b,const char *pin,const char *original)
{
    /* Only reached if no room command went out. Retry via the original
     * WebSocket service, allowing TLS version negotiation on this pass. */
    dc_net_card("ONLINE","RETRY","VAULT   WSS");
    esp_transport_handle_t ssl=esp_transport_ssl_init();
    if(!ssl)return "TLS LOW MEMORY";
    esp_transport_ssl_crt_bundle_attach(ssl,esp_crt_bundle_attach);
    esp_transport_ssl_set_addr_family(ssl,ESP_TLS_AF_INET);
    esp_transport_handle_t ws=esp_transport_ws_init(ssl);
    const char *error="WSS LOW MEMORY";
    if(ws){
        esp_transport_ws_set_path(ws,"/functions/v1/tn83-wire");
        if(esp_transport_connect(ws,DC_VAULT_HOST,443,15000)==0){
            error=dc_net_exchange(ws,b,pin);
        }else{
            int code=0,flags=0;
            esp_err_t e=esp_tls_get_and_clear_last_error(esp_transport_get_error_handle(ssl),&code,&flags);
            int status=esp_transport_ws_get_upgrade_request_status(ws);
            error=original;
            if(e>0 || code || flags || status>0){
                dc_net_diagnose(dc_net_detail,0,e,code,flags,status);
                error=dc_net_detail;
            }
        }
        esp_transport_close(ws);
        esp_transport_destroy(ws);
    }
    esp_transport_destroy(ssl);
    return error;
}
static const char *dc_net_connect(Dmc *d,uint8_t mode,const char *pin)
{
    DcBattle b={.guest=d,.mode=mode};
    const char *error="WI-FI FAILED";
    dc_release_keys();
    dc_net_card("ONLINE","WI-FI","CONNECTING");
#ifdef ESP_PLATFORM
    dc_net_memory(d);
    ESP_LOGW(TAG,"[R84] Wi-Fi begin free=%u largest=%u psram=%u loan=%d",
        (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
        (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
        (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),dc_borrowed);
#endif
    g_wifi_lean=true;
    esp_err_t e=wifi_connect(s_wifi_ssid,s_wifi_pass,12000,&error);
    g_wifi_lean=false;
    if(e==ESP_OK){
        bool retry=false;
        error=dc_net_https(&b,pin,&retry);
        if(retry)error=dc_net_wss(&b,pin,error);
    }
    wifi_off();
#ifdef ESP_PLATFORM
    dc_net_return();
    ESP_LOGW(TAG,"[R84] %s, UI stack min %u",error?error:"battle confirmed",
             (unsigned)uxTaskGetStackHighWaterMark(NULL));
#endif
    return error;
}
static void dc_net_menu(Dmc *d)
{
    DmcPins port=dmc_pins(d);
    if(!dc_net_port(port))return;
    char pin[7]={0};
    if(!dc_net_choose(pin,port.service))return;
    wifi_creds_load();
    wifi_txt_import();
    const char *error="SET WI-FI FIRST";
    if(s_wifi_ssid[0])error="NOT READY";
    if(s_wifi_ssid[0] && dmc_online_checkpoint(d,false)){
        error=dc_net_connect(d,port.service,pin);
        if(error && !dmc_online_checkpoint(d,true))error="RESTORE FAILED";
    }
    if(error){
        dc_net_card("ONLINE   C BACK","ERROR",error);
        int64_t until=esp_timer_get_time()+20000000;
        while(esp_timer_get_time()<until && !keys_poll() && !s_power_req)vTaskDelay(pdMS_TO_TICKS(10)?pdMS_TO_TICKS(10):1);
    }
}
