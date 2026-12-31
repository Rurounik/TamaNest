// SPDX-License-Identifier: GPL-3.0-or-later
// Two independent ESP32-S3 VMs. Real IDF TLS, sockets, task stacks, timers,
// room UI, wire state machine and live relay. OpenEth substitutes for the radio.
// No ROMs or saves here: the network test replays anonymous battle records.
#include <stdio.h>
#include <assert.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_memory_utils.h"
#include "esp_timer.h"
#include "esp_eth.h"
#include "esp_eth_mac_openeth.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "driver/uart.h"
#include "dmc_online.h"
static const char *TAG="room";
static SemaphoreHandle_t ip;
static void got_ip(void *a,esp_event_base_t e,int32_t id,void *d){xSemaphoreGive(ip);}
static void network(void){
    ip=xSemaphoreCreateBinary();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    eth_mac_config_t mc=ETH_MAC_DEFAULT_CONFIG();
    eth_phy_config_t pc=ETH_PHY_DEFAULT_CONFIG();
    pc.reset_gpio_num=-1;
    pc.autonego_timeout_ms=500;
    esp_eth_mac_t *mac=esp_eth_mac_new_openeth(&mc);
    esp_eth_phy_t *phy=esp_eth_phy_new_generic(&pc);
    esp_eth_config_t eth=ETH_DEFAULT_CONFIG(mac,phy);
    esp_eth_handle_t dev;
    ESP_ERROR_CHECK(esp_eth_driver_install(&eth,&dev));
    esp_netif_config_t cfg=ESP_NETIF_DEFAULT_ETH();
    esp_netif_t *net=esp_netif_new(&cfg);
    ESP_ERROR_CHECK(esp_netif_attach(net,esp_eth_new_netif_glue(dev)));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT,IP_EVENT_ETH_GOT_IP,got_ip,NULL));
    ESP_ERROR_CHECK(esp_eth_start(dev));
}

static unsigned scenario;
static unsigned expected(uint8_t m){return m=='J' && scenario!=34 && scenario!=35?2:4;}
struct Dmc {uint8_t mode,turn,ticks;bool done;};
DmcPins dmc_pins(const Dmc *d){
    if(d->done || (d->turn+1==expected(d->mode) && !d->ticks))return (DmcPins){0};
    return (DmcPins){d->mode,d->ticks>0,d->ticks==0};
}
bool dmc_step(Dmc *d,uint32_t elapsed,uint8_t k){
    if(d->turn==expected(d->mode))d->done=true;
    if(!d->ticks && (k||d->turn))d->ticks=2;
    else if(d->ticks)d->ticks--;
    return true;
}
static bool screen_ready;
static void sample(uint8_t mode,int turn,uint8_t *p){
    // Four payloads from each offline cartridge test. No IDs or save data.
    static const uint8_t records[5][4][8]={
        { // Color / Color
            { 0x00,0x00,0x0b,0x00,0x64,0x00,0x01,0x00 },
            { 0x00,0x00,0x0b,0x00,0x64,0x00,0x01,0x00 },
            { 0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00 },
            { 0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00 },
        },
        { // Pen / Pen, Pendulum mode
            { 0x00,0x00,0x0b,0x00,0x3f,0x00,0x03,0x00 },
            { 0x00,0x00,0x0b,0x00,0x3f,0x00,0x03,0x00 },
            { 0x33,0x00,0x00,0x00,0x00,0x00,0x03,0x00 },
            { 0x33,0x00,0x01,0x00,0x27,0x00,0x03,0x00 },
        },
        { // Color / Pen
            { 0x00,0x00,0x0b,0x00,0x64,0x00,0x01,0x00 },
            { 0x05,0x00,0xff,0xff,0x3f,0x00,0x03,0x00 },
            { 0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00 },
            { 0x33,0x00,0x00,0x00,0x00,0x00,0x00,0x00 },
        },
        { // Pen / Color
            { 0x05,0x00,0xff,0xff,0x3f,0x00,0x03,0x00 },
            { 0x00,0x00,0x0b,0x00,0x64,0x00,0x01,0x00 },
            { 0x33,0x00,0x00,0x00,0x00,0x00,0x00,0x00 },
            { 0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00 },
        },
        { // Pen / Pen, Digimon mode
            { 0x05,0x00,0xff,0xff,0x3f,0x00,0x03,0x00 },
            { 0x05,0x00,0xff,0xff,0x3f,0x00,0x03,0x00 },
            { 0x33,0x00,0x00,0x00,0x00,0x00,0x00,0x00 },
            { 0x33,0x00,0x00,0x00,0x00,0x00,0x00,0x00 },
        },
    };
    assert(turn>=0 && turn<4);
    memset(p,0,DMC_PACKET);memcpy(p,mode=='W'?"DGXW":mode=='D'?"DGCL":"DGpD",4);
    p[4]=dc_opcode(mode)+turn;
    if(scenario>=32){p[6]=scenario==34?8+(turn&1):scenario==35?3+(turn&1):scenario==36?5+(turn&1):1;p[8]=2;p[10]=3;p[12]=4;}
    else memcpy(p+6,records[scenario][turn],8);
    unsigned sum=0;
    for(int i=0;i<14;i+=2)sum+=p[i]+256*p[i+1];
    p[14]=sum;p[15]=sum>>8;
}
static unsigned sent;
bool dmc_contact_read(const Dmc *d,uint8_t mode,uint8_t p[DMC_PACKET]){
    sent++;sample(mode,d->turn,p);return true;
}
static unsigned got;
bool dmc_contact_write(Dmc *d,uint8_t mode,const uint8_t p[DMC_PACKET]){
    int t=p[4]-dc_opcode(mode);
    if(t<0 || t>3)return false;
    uint8_t reference[DMC_PACKET];sample(mode,t,reference);
    if(mode!=d->mode || memcmp(p,reference,DMC_PACKET))return false;
    // UART only, anonymous fixtures. The runner hashes the received records
    // in their original order to compare with the private two-core run.
    char line[34]={'F'};
    for(int i=0;i<DMC_PACKET;i++)snprintf(line+1+2*i,3,"%02x",p[i]);
    printf("TN RX %d %s\n",t,line);
    got++;d->turn=t+1;
    return true;
}
static bool rollback;
bool dmc_online_checkpoint(Dmc *d,bool undo){rollback=undo;return true;}

enum {VL=160,LOW_BAT_PCT=5,DC_PAUSED=2};
#include "plus_wire.h"
#define TN_PLUS_TASK 1
static void plus_dispatch(void (*)(void *),void *);
static Emu *s_emu_buf,*s_emu;
static Dmc *dc_guest;
static bool s_t18,s_cls,s_emu_lent,s_bt_lent,s_dmc_active=true;
static int dc_state(void){return DC_PAUSED;}
static void portal_prepare(void){}
static bool s_low_exit,s_power_req,s_bat_chg,s_low_ack,g_wifi_lean;
static int s_bat_pct=90;
static uint8_t s_vlcd[VL*VL],s_keys;
static void vlcd_clear(int c){memset(s_vlcd,c,sizeof s_vlcd);}
static void vlcd_rect(int x,int y,int w,int h,int c){
    assert(x>=0 && y>=0 && x+w<=VL && y+h<=VL);
    while(h-->0)memset(s_vlcd+x+y++*VL,c,w);
}
#define vlcd_frame vlcd_rect
static int connected,step;
static char pin[7],role,mode;
static void vlcd_text(int x,int y,const char *s,int c){
    if(!strcmp(s,"B FUSE?") || !strcmp(s,"B RECEIVE?") || !strcmp(s,"B SEND?") || !strcmp(s,"CONNECTED") || !strcmp(s,"B START") || !strcmp(s,"B MARRY?")){connected=1;puts("TN PAIRED");}
    if(!strcmp(s,"ERROR"))puts("TN ERROR");
    if(y==68 && strlen(s)==6 && strspn(s,"0123456789")==6){
        printf("TN PIN %s\n",s);fflush(stdout);
    }
    vlcd_rect(x,y,8*strlen(s),8,c);
}
static void vlcd_text_center(int y,const char *s,int c){vlcd_text((VL-8*strlen(s))/2,y,s,c);}
static void vlcd_present(void){}
static uint8_t keys_poll(void){
    step++;
    if(connected && (scenario>=16 || (role=='H')==(scenario>=5?(scenario&1)!=0:mode=='D'))){connected=0;if(scenario>=9)puts("TN START");return s_keys=2;}
    return s_keys=0;
}
static bool touch_panel(int *x,int *y){
    if(scenario>=21 && step==0 && !screen_ready)return false;
    if(scenario>=21 && step==0){*x=240;*y=240;return true;}
    if(step%2)return false;
    if(step==2 && scenario!=15){*x=240;*y=role=='H'?150:300;return true;}
    int i=step/2-(scenario==15?1:2);
    if(i<0 || i>6 || role!='J')return false;
    int k=i==6?11:pin[i]=='0'?10:pin[i]-'1';
    *x=(k%3*2+1)*80;*y=(28+k/3*33+16)*3;
    return true;
}
static char s_wifi_ssid[]="test",s_wifi_pass[]="";
static void wifi_creds_load(void){}
static void wifi_txt_import(void){}
static const bool *g_wifi_online_cancel;
static void dc_release_keys(void){s_keys=0;}
static size_t internal_before;
static int wifi_on(void){
    assert(g_wifi_lean && (s_dmc_active?!s_emu:s_emu==s_emu_buf) && esp_ptr_external_ram(s_emu_buf));
    size_t now=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    assert(now>=internal_before+sizeof(Emu)-2048);
#if CONFIG_TAMANEST_BOARD_LCD154
    const char *panel="lcd";
#else
    const char *panel="amoled";
#endif
    printf("TN RAM RESERVE %u bytes %s\n",(unsigned)(now-internal_before),panel);
    return ESP_OK;
}
static int wifi_connect(const char *s,const char *p,int ms,const char **why){
    return xSemaphoreTake(ip,pdMS_TO_TICKS(ms))==pdTRUE?ESP_OK:ESP_FAIL;
}
static void wifi_off(void){if(scenario>=9)puts("TN CLOSED");}
#define TN_4U_TASK 1
#include "u4_dress.h"
#include "dmc_online.inc"
#include "../../../r86/replay.inc"

void app_main(void){
    s_emu_buf=heap_caps_calloc(1,sizeof(Emu),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    assert(s_emu_buf);
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0,1024,0,0,NULL,0));
    network();
    puts("TN READY");fflush(stdout);
    char line[8];
    for(int i=0;i<8;i++){
        if(uart_read_bytes(UART_NUM_0,line+i,1,pdMS_TO_TICKS(65000))!=1){
            puts("TN FAIL INPUT");return;
        }
    }
    role=line[0];scenario=(unsigned)(line[1]-'0');
    assert(scenario<=36);
    if(scenario>=5 && scenario<=31){
        memcpy(pin,line+2,6);
        if(scenario>=25){
            s_date_plus=false;
            u4_offer=mode=four_pairs[scenario-25][role=='J'];
            test_room_ui();
        }else if(scenario==15){
            s_date_plus=false;id_kind=M_PS;
            id_offer=mode=role=='H'?'4':'W';
            test_room_ui();
        }else if(scenario>=9)test_id();else test_plus();
        fflush(stdout);
        return;
    }
    mode=scenario==32?'W':scenario>=33?'J':scenario==1?'P':'D';memcpy(pin,line+2,6);
    Dmc pet={.mode=mode};dc_guest=&pet;
    assert(xTaskCreatePinnedToCore(parked,"dmc_parked",8192,NULL,7,&s_emu_task_h,1)==pdPASS);
    internal_before=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    dc_net_menu(&pet);
    if(!rollback && got*2==expected(mode) && got==sent && step>1 && !dmc_pins(&pet).service){
        printf("TN PASS %c %c\n",role,mode);
    }else puts("TN FAIL ROOM");
    fflush(stdout);
}
