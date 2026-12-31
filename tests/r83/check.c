// SPDX-License-Identifier: GPL-3.0-or-later
// Run the firmware's menu, wire parser and cleanup with fake GPIO, Wi-Fi
// and transport. guest.cpp and matrix.cpp run with the actual DMC core.
#include <assert.h>
#include <stdio.h>
#include "dmc_online.h"

enum { VL=160, LOW_BAT_PCT=5, ESP_OK=0, WS_TRANSPORT_OPCODES_FIN=128,
       WS_TRANSPORT_OPCODES_TEXT=1, WS_TRANSPORT_OPCODES_NONE=256 };
static uint8_t s_vlcd[VL*VL],s_keys;
static bool s_low_exit,s_power_req,s_bat_chg,s_low_ack,g_wifi_lean;
static int s_bat_pct=90;
static int64_t clock_us;
static int64_t esp_timer_get_time(void){return clock_us;}
static void vTaskDelay(int t){clock_us+=10000*t;}
#define pdMS_TO_TICKS(ms) ((ms)/10)
static void vlcd_clear(int c){memset(s_vlcd,c,sizeof s_vlcd);}
static void vlcd_rect(int x,int y,int w,int h,int c){
    assert(x>=0 && x+w<=VL && y>=0 && y+h<=VL);
    while(h-->0){memset(s_vlcd+x+y*VL,c,w);y++;}
}
#define vlcd_frame vlcd_rect
static void vlcd_text(int x,int y,const char *s,int c){vlcd_rect(x,y,8*strlen(s),8,c);}
static void vlcd_text_center(int y,const char *s,int c){vlcd_text((VL-8*strlen(s))/2,y,s,c);}
static void vlcd_present(void){}

static int width=480;
static const char *events;
static char event;
static uint8_t keys_poll(void){
    event=*events;
    if(event)events++;
    return s_keys=event=='A'?1:event=='B'?2:event=='C'?4:0;
}
static bool touch_panel(int *x,int *y){
    int k=event=='0'?10:event=='<'?9:event=='>'?11:event-'1';
    if(event=='H'||event=='J'){*x=240;*y=event=='H'?150:300;return true;}
    if(k<0||k>11)return false;
    *x=(k%3*2+1)*width/6*(480/width);
    *y=(28+k/3*33+16)*width/VL*(480/width);
    return true;
}

struct Dmc { uint8_t mode,turn; int ticks; bool ack; };
static Dmc saved;
static int undos,offs,loads;
static bool configured=true,bad_tls;
DmcPins dmc_pins(const Dmc *d){
    if(d->ack)return (DmcPins){0};
    return (DmcPins){d->mode,d->ticks>0,d->ticks==0};
}
bool dmc_online_checkpoint(Dmc *d,bool undo){
    if(undo){*d=saved;undos++;}else saved=*d;
    return true;
}
bool dmc_step(Dmc *d,uint32_t elapsed,uint8_t k){
    assert(elapsed==1000);
    if(d->turn==dc_records(d->mode))d->ack=true;
    if(!d->ticks && (k||d->turn))d->ticks=207;
    else if(d->ticks)d->ticks--;
    return true;
}
bool dmc_contact_read(const Dmc *d,uint8_t mode,uint8_t p[DMC_PACKET]){
    memset(p,0,DMC_PACKET);
    p[4]=d->turn+dc_opcode(mode);
    return true;
}
bool dmc_contact_write(Dmc *d,uint8_t mode,const uint8_t p[DMC_PACKET]){
    if(mode!=d->mode || p[15])return false;
    d->turn=p[4]-dc_opcode(mode)+1;
    return true;
}

typedef int esp_err_t;
typedef void *esp_transport_handle_t;
static char s_wifi_ssid[33],s_wifi_pass[65];
static void wifi_creds_load(void){loads++;s_wifi_ssid[0]=configured?'x':0;}
static void wifi_txt_import(void){}

static int wifi_connect(const char *s,const char *p,int ms,const char **why){
    assert(s[0]=='x' && !p[0] && ms>0 && why && g_wifi_lean);
    return ESP_OK;
}
static void wifi_off(void){assert(!g_wifi_lean);offs++;}
static void *esp_transport_ssl_init(void){return &saved;}
#define esp_crt_bundle_attach 1
enum {ESP_ERR_TIMEOUT=1,ESP_ERR_NO_MEM=2,ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME=0x8001,
      ESP_ERR_ESP_TLS_FAILED_CONNECT_TO_HOST=0x8004,ESP_ERR_ESP_TLS_CONNECTION_TIMEOUT=0x8006,
      ESP_TLS_AF_INET=1};
static int ws_connects,upgrade;
static char header[32];
static int esp_transport_ws_set_headers(void *h,const char *s){
    assert(h && strlen(s)<sizeof header);
    strcpy(header,s);
    return ESP_OK;
}
#define ESP_LOGW(...) ((void)0)
static void esp_transport_ssl_set_addr_family(void *h,int family){assert(h && family==ESP_TLS_AF_INET);}
static int esp_transport_ws_get_upgrade_request_status(void *h){assert(h);return upgrade;}
static void *esp_transport_get_error_handle(void *h){return h;}
static int esp_tls_get_and_clear_last_error(void *h,int *code,int *flags){
    assert(h);*code=-1234;*flags=0;return 0;
}

static void esp_transport_ssl_crt_bundle_attach(void *s,int bundle){assert(s && bundle);}
static void *esp_transport_ws_init(void *s){assert(s);return &clock_us;}
static void esp_transport_ws_set_path(void *ws,const char *p){assert(ws && !strcmp(p,"/battle"));}
static int esp_transport_connect(void *ws,const char *host,int port,int ms){
    assert(ws && !strcmp(host,"tamanest-link.tamanest.workers.dev") && port==443 && ms>0);ws_connects++;return bad_tls || upgrade?-1:0;
}
static void esp_transport_close(void *ws){assert(ws);}
static void esp_transport_destroy(void *s){assert(s);}
static const char **input;
static int part,opcode,size,nsent,limit;
static char sent[12][34];
static int esp_transport_ws_send_raw(void *ws,int flags,char *s,int n,int ms){
    assert(ws && flags==129 && n>0 && n<=33 && nsent<12 && ms>0);
    memcpy(sent[nsent],s,n);sent[nsent++][n]=0;
    return n;
}
static int esp_transport_poll_read(void *ws,int ms){
    assert(ws);
    clock_us+=ms*1000;
    return *input!=NULL;
}
static int esp_transport_ws_get_read_payload_len(void *ws){assert(ws);return size;}
static int esp_transport_ws_get_read_opcode(void *ws){assert(ws);return opcode;}
static bool esp_transport_ws_get_fin_flag(void *ws){assert(ws);return true;}
static int esp_transport_read(void *ws,char *p,int n,int ms){
    assert(ws && n>0 && ms>0 && *input);
    const char *s=*input;
    if(!*s){opcode=WS_TRANSPORT_OPCODES_NONE;input++;return 0;}
    if(*s=='!')return -1;
    opcode=WS_TRANSPORT_OPCODES_TEXT;
    size=strlen(s);
    if(n>limit)n=limit;
    if(n>size-part)n=size-part;
    memcpy(p,s+part,n);part+=n;
    if(part==size){input++;part=0;}
    return n;
}
#include "dmc_online.inc"
static void dc_net_memory(Dmc *d){assert(d);}
static void dc_net_return(void){}
static struct { struct { bool nfc_pn512; } dev; } *s_emu;
static void irl_game_end(void){assert(false);}
static bool irl_plus_stopped(void){return true;}
static void irl_strip_release(bool on){(void)on;assert(false);}
static void portal_prepare(void){assert(false);}
static void colour_reserve(void){assert(false);}
static void colour_restore(void){assert(false);}
static const bool *g_wifi_online_cancel;
static int colour_station(const char **err){
    g_wifi_lean=true;
    int status=wifi_connect(s_wifi_ssid,s_wifi_pass,12000,err);
    g_wifi_lean=false;
    return status;
}
static void (*plus_fn)(void *);
static void plus_dispatch(void (*fn)(void *),void *arg){fn(arg);}
static void plus_sync(void){}
#include "online_setup.inc"
static void run(int mode,const char *buttons,const char **messages,int fail){
    Dmc d={.mode=mode};
    int old=undos,off=offs,load=loads;
    input=messages;events=buttons;nsent=part=0;
    dc_net_menu(&d);
    assert(loads==load+1 && undos==old+(fail && configured) && offs==off+configured);
    if(fail)assert(!d.turn && dc_net_port(dmc_pins(&d)));
}

int main(void){
    int64_t held=0;
    assert(!dc_net_hold(&held,true,1,1) && !dc_net_hold(&held,true,1,800000));
    assert(dc_net_hold(&held,true,1,800001));
    assert(!dc_net_hold(&held,true,2,900000) && !held);
    assert(!dc_net_hold(&held,false,1,2000000) && !held);
    assert(!dc_net_port((DmcPins){'D',true,true}));
    assert(!dc_net_port((DmcPins){'P',false,false}));
    for(const char *p="JW";*p;p++)assert(dc_net_port((DmcPins){*p,false,true}));
    for(const char *p="A3V";*p;p++) assert(!dc_net_port((DmcPins){*p,false,true}));
    assert(dc_net_hit(true,0,27)==-1 && dc_net_hit(true,159,159)==11);
    assert(dc_net_hit(false,25,80)==-1 && dc_net_hit(true,160,70)==-1);
    for(width=240;width<=480;width+=240){
        for(int i=0;i<12;i++){
            event="123456789<0>"[i];
            int x,y;assert(touch_panel(&x,&y) && dc_net_hit(true,x/3,y/3)==i);
        }
        char pin[7]={0};
        events=".J.00.2.<.>.1.2.3.4.5.>";
        assert(dc_net_choose(pin,'P') && !strcmp(pin,"012345"));
        events="ABBBBBBBB";
        assert(dc_net_choose(pin,'D') && !strcmp(pin,"111111"));
        events=".J.3.C.C";
        assert(!dc_net_choose(pin,'D') && !pin[0]);
    }
    width=480;
    const char *host[]={"C000012","","R","S","F00000000010000000000000000000000",
                        "F00000000030000000000000000000000","K",NULL};
    const char *join[]={"R","W","F00000000100000000000000000000000",
                        "F00000000120000000000000000000000","K",NULL};
    for(limit=1;limit<=33;limit++){
        run('D',".H...B",host,0);
        assert(nsent==4 && !strcmp(header,"X-TamaNest: HD\r\n") && !strcmp(sent[0],"B") && !strcmp(sent[3],"A"));
        run('P',".J.0.0.0.0.1.2.>",join,0);
        assert(nsent==2 && !strcmp(header,"X-TamaNest: JP000012\r\n") && !strncmp(sent[0],"F0000000011",11));
    }
    const char *xros[]={"C123456","","R","S","F00000000210000000000000000000000","F00000000230000000000000000000000","K",NULL};
    const char *evolve[]={"C123456","","R","S","F00000000150000000000000000000000","K",NULL};
    run('W',".H...B",xros,0);
    assert(nsent==4 && !strcmp(header,"X-TamaNest: HW\r\n"));
    run('J',".H...B",evolve,0);
    assert(nsent==3 && !strcmp(header,"X-TamaNest: HJ\r\n") && !strcmp(sent[2],"A"));
    run('J',".H",evolve,1);
    run('J',".HBBBBBBBBB",evolve,1);
    const char *early[]={"R",NULL}, *empty[]={NULL};
    const char *lost[]={"C333333","R","S","!",NULL};
    const char *wrong[]={"C333333","R","S","F00000000110000000000000000000000",NULL};
    const char *bad[]={"C333333","R","S","F00000000010000000000000000000001",NULL};
    const char *replay[]={"C333333","R","S",host[4],host[4],NULL};
    const char *invalid[]={"C333333","R","S","F0000000001000000000000000000000z",NULL};
    const char *large[]={"C333333","R","S","F000000000100000000000000000000000",NULL};
    const char *noack[]={"C333333","R","S",host[4],host[5],"X",NULL};
    const char **failures[]={early,empty,lost,wrong,bad,replay,invalid,large,noack};
    for(size_t i=0;i<sizeof failures/sizeof failures[0];i++)run('D',"B",failures[i],1);
    run('D',".HC",host,1);
    assert(nsent==1 && !strcmp(sent[0],"X"));
    bad_tls=true;run('D',"B",empty,1);
    assert(!strcmp(dc_net_detail,"TLS 04D2"));
    bad_tls=false;
    upgrade=404;run('D',".J.0.0.0.0.1.2.>",empty,1);
    assert(!nsent && !strcmp(dc_net_detail,"CODE OR MODE"));
    upgrade=429;run('D',"B",empty,1);
    assert(!nsent && !strcmp(dc_net_detail,"TRY LATER"));
    configured=false;run('D',"B",empty,1);
    puts("R85 menu 240/480, WSS splits 1..33, guest turns, cancel, timeout and cleanup OK");
}
