// SPDX-License-Identifier: GPL-3.0-or-later
// The real mix_now.c task runs synchronously here. vTaskDelay advances an
// independent MixAir peer and calls the emulation thread's public API.
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "mix_air.h"
typedef int esp_err_t,esp_now_send_status_t,esp_now_send_info_t;
typedef struct { const uint8_t *src_addr; } esp_now_recv_info_t;
typedef struct { uint8_t peer_addr[6],ifidx,channel,encrypt; } esp_now_peer_info_t;
typedef struct {
    unsigned nvs_enable, static_tx_buf_num,dynamic_tx_buf_num,cache_tx_buf_num,
        mgmt_sbuf_num,rx_mgmt_buf_num,ampdu_tx_enable,ampdu_rx_enable,amsdu_tx_enable,rx_ba_win;
} wifi_init_config_t;
enum { ESP_OK=0,ESP_NOW_SEND_SUCCESS=0,WIFI_IF_STA=0,WIFI_MODE_STA=1,
       WIFI_STORAGE_RAM=1,WIFI_SECOND_CHAN_NONE=0,WIFI_PS_NONE=0,pdPASS=1,
       MALLOC_CAP_INTERNAL=1,MALLOC_CAP_8BIT=2,MALLOC_CAP_SPIRAM=4 };
#define ESP_NOW_MAX_DATA_LEN 250
#define WIFI_INIT_CONFIG_DEFAULT() ((wifi_init_config_t){1,8,8,8,12,8,1,1,1,2})
#define EXT_RAM_BSS_ATTR
#define ESP_LOGI(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
#define pdMS_TO_TICKS(n) (n)
#define heap_caps_get_free_size(x) 26000
#define heap_caps_get_largest_free_block(x) 16500
#define usb_serial_jtag_is_connected() false
#define heap_caps_free(p) free(p)
static unsigned ticks,boots,frees,created,failed_tasks,fail_boot,heap_calls;
static bool allow_heap;
static void *heap_caps_malloc(unsigned n,int caps) {
    assert(caps==(MALLOC_CAP_8BIT|MALLOC_CAP_SPIRAM));
    heap_calls++;
    return allow_heap?malloc(n):NULL;
}
static int64_t esp_timer_get_time(void){return 1000LL*ticks;}
static unsigned esp_random(void){return 0x1000+created;}
static int wifi_peer_prepare(void){return 0;}
static int esp_wifi_init(wifi_init_config_t *cfg) {
    assert(!cfg->nvs_enable && cfg->static_tx_buf_num<=4);
    boots++;
    if(fail_boot){--fail_boot;return 257;}
    return 0;
}
static int esp_wifi_set_storage(int n){assert(n==WIFI_STORAGE_RAM);return 0;}
static int esp_wifi_set_mode(int m){assert(m==WIFI_MODE_STA);return 0;}
static int esp_wifi_start(void){return 0;}
static int esp_wifi_set_channel(int n,int s){assert(n==6 && s==0);return 0;}
static int esp_wifi_set_ps(int n){assert(n==0);return 0;}
static int esp_now_init(void){return 0;}
static int esp_now_add_peer(esp_now_peer_info_t *p){assert(p->channel==6);return 0;}
static void esp_now_del_peer(const uint8_t *p){assert(p);}
static void esp_wifi_stop(void){}
static void esp_wifi_deinit(void){frees++;}
static void esp_now_deinit(void){}
static void (*rx_cb)(const esp_now_recv_info_t *,const uint8_t *,int);
static void (*tx_cb)(const esp_now_send_info_t *,esp_now_send_status_t);
static int esp_now_register_recv_cb(__typeof__(rx_cb) cb){rx_cb=cb;return 0;}
static int esp_now_register_send_cb(__typeof__(tx_cb) cb){tx_cb=cb;return 0;}
static void esp_now_unregister_recv_cb(void){rx_cb=NULL;}
static void esp_now_unregister_send_cb(void){tx_cb=NULL;}
static int esp_now_send(const uint8_t *,const uint8_t *,unsigned);
static void vTaskDelay(unsigned);
static void vTaskDelete(void *p){assert(!p);}
static void (*task)(void *);
static int xTaskCreatePinnedToCore(void (*f)(void *),const char *name,int bytes,void *arg,int pri,void *h,int cpu){
    assert(!task && name && bytes>0 && !arg && pri>0 && !h && cpu==0);
    created++;
    if(failed_tasks){failed_tasks--;return 0;}
    task=f;return pdPASS;
}
#include "mix_now.c"

static MixAir peer;
static uint8_t io[2*MIX_CONTACT_CAP];
static const uint8_t remote[6]={2,0,0,0,0,2},local[6]={2,0,0,0,0,1};
static unsigned service,echoes;
static bool lost,release_sent;
static NestNowView poll_guest(bool on){
    return service>=TGZ_NOW_BASE?tamagezi_now_poll(service,on,true,false,esp_timer_get_time()):
                                digimon_now_poll(service,on,true,false,esp_timer_get_time());
}
static int esp_now_send(const uint8_t *mac,const uint8_t *p,unsigned n) {
    assert(mac[0]==255 || !memcmp(mac,remote,6));
    assert(n>=MIX_HEADER && p[2]==service);
    if(!lost && n>MIX_HEADER)lost=true;
    else mix_air_input(&peer,local,p,n,ticks);
    tx_cb(NULL,ESP_NOW_SEND_SUCCESS);
    return 0;
}
static void vTaskDelay(unsigned delta) {
    ticks+=delta;
    if(!rx_cb || !service)return;
    assert(ticks<15000);
    uint8_t p[MIX_MTU],dst[6],record[16];
    unsigned n=mix_air_output(&peer,dst,p,ticks);
    if(n){
        esp_now_recv_info_t info={remote};
        rx_cb(&info,p,n);
        if(n>MIX_HEADER)rx_cb(&info,p,n);
    }
    if(nest_ir_peek(&peer.rx,record,16)==16){
        assert(nest_ir_push(&peer.tx,record,16));
        nest_ir_consume(&peer.rx,16);
    }
    if(release_sent)return;
    NestNowView v=poll_guest(true);
    assert(!v.failed);
    if(!v.paired)return;
    if(echoes==0){
        assert(v.tx && v.rx && v.tx->capacity==MIX_CONTACT_CAP);
        for(int i=0;i<16;i++)record[i]=i;
        assert(nest_ir_push(v.tx,record,16));echoes++;
    } else if(nest_ir_peek(v.rx,record,16)==16) {
        for(int i=0;i<16;i++)assert(record[i]==(uint8_t)(i+echoes-1));
        nest_ir_consume(v.rx,16);
        if(echoes==80){
            assert(poll_guest(false).closing);release_sent=true;
        }else{
            for(int i=0;i<16;i++)record[i]++;
            assert(nest_ir_push(v.tx,record,16));echoes++;
        }
    }
}
static void run_task(void) {
    assert(task);
    void (*fn)(void *)=task;
    task=NULL;
    fn(NULL);
    assert(!rx_cb && !tx_cb && !live);
}
static void exercise(unsigned mode) {
    ticks=1;service=mode;echoes=0;release_sent=lost=false;
    mix_air_init_contact(&peer,io,0x2000,mode);
    unsigned start=created;
    failed_tasks=1;fail_boot=2;
    for(unsigned i=0;i<16 && !release_sent;i++){
        NestNowView v=poll_guest(true);
        assert(!v.failed);
        if(task)run_task();
        ticks+=150;
    }
    assert(release_sent && lost && echoes==80 && peer.received==1280 && peer.sent==1280);
    assert(created==start+3 && heap_calls==0 && !poll_guest(false).closing && !mix_now_busy());
    assert(link_state.duplicates && link_state.retries && !storage);
}
int main(void){
    for(const char *p="DAV3PWJ";*p;p++)exercise(*p);
    for(unsigned s=TGZ_NOW_BASE;s<=TGZ_NOW_MARRY;s++)exercise(s);
    assert(boots==42 && frees==14);
    // A permanent failure must stop retrying. Cancel releases ownership.
    fail_boot=30;
    for(int i=0;i<20;i++){poll_guest(true);if(task)run_task();ticks+=600;}
    assert(poll_guest(true).failed && boots==48 && !poll_guest(false).closing);
    // M!X and T18 retain their original capacity and pre-start buffering.
    service=0;fail_boot=0;allow_heap=true;
    mix_now_tx(42);
    mix_now_service(true,true,esp_timer_get_time());
    assert(link_state.tx.capacity==NEST_IR_CAP && nest_ir_count(&link_state.tx)==1);
    mix_now_service(false,false,0);run_task();mix_now_shutdown();
    NestNowView u=nest_now_poll(true,true,false,esp_timer_get_time());
    assert(u.tx && u.tx->capacity==32768 && !nest_ir_count(u.tx));
    assert(nest_now_poll(false,false,true,0).closing);run_task();
    assert(!nest_now_poll(false,false,true,0).closing && !mix_now_busy() && !storage);
    puts("14 contact services: worker recovery, loss, duplicates, ring wrap, shutdown and full UART capacity passed");
}
