/* Host-only ESP-IDF and scheduler doubles shared by startup and paired replays. */
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "mix_air.h"
#include "mix_now.h"

#define EXT_RAM_BSS_ATTR
#define pdPASS 1
#define pdMS_TO_TICKS(n) (n)
#define ESP_NOW_MAX_DATA_LEN 250
#define ESP_LOGI(tag,...) do { (void)(tag); if (0) printf(__VA_ARGS__); } while(0)
#define ESP_LOGW ESP_LOGI
enum { MALLOC_CAP_INTERNAL=1,MALLOC_CAP_8BIT=2,MALLOC_CAP_SPIRAM=4,
       ESP_OK=0, WIFI_STORAGE_RAM=1, WIFI_MODE_STA=2,
       WIFI_SECOND_CHAN_NONE=0, WIFI_PS_NONE=0, WIFI_IF_STA=0, ESP_NOW_SEND_SUCCESS=0 };
typedef int esp_err_t;
typedef struct {
    int static_tx_buf_num,dynamic_tx_buf_num,cache_tx_buf_num,ampdu_tx_enable,ampdu_rx_enable;
    int amsdu_tx_enable,rx_ba_win,nvs_enable,mgmt_sbuf_num,rx_mgmt_buf_num;
} wifi_init_config_t;
#define WIFI_INIT_CONFIG_DEFAULT() ((wifi_init_config_t){16,32,24,1,1,1,2,1,32,5})
typedef struct {uint8_t *src_addr;} esp_now_recv_info_t;
typedef struct {int unused;} esp_now_send_info_t;
typedef int esp_now_send_status_t;
typedef struct {uint8_t peer_addr[6];int ifidx,channel;bool encrypt;} esp_now_peer_info_t;
typedef void (*rx_cb)(const esp_now_recv_info_t *,const uint8_t *,int);
typedef void (*tx_cb)(const esp_now_send_info_t *,esp_now_send_status_t);

static unsigned tick,init_call,init_fail,hw,heap,starts,session;
static int fail_create,fail_heap,worker_deleted,peer_added;
static void (*worker)(void *);
static rx_cb rcb;
static tx_cb tcb;
static uint8_t local_mac[6]={2,2,3,4,5,1},remote_mac[6]={2,2,3,4,5,2};
static uint32_t esp_random(void) {return ++session;}
static int64_t esp_timer_get_time(void) {return tick*1000LL;}
static const char *esp_err_to_name(esp_err_t e) {(void)e;return "mock";}
static unsigned heap_caps_get_free_size(int c) {assert(c==3);return 100000;}
static unsigned heap_caps_get_largest_free_block(int c) {assert(c==3);return 48000;}
static void *heap_caps_malloc(size_t n,int caps) {
    assert(!heap && n==2*NEST_IR_CAP && caps==6);
    if (fail_heap) return NULL;
    heap++;return malloc(n);
}
static void heap_caps_free(void *p) {assert(p && heap==1);heap--;free(p);}
static int xTaskCreatePinnedToCore(void (*f)(void *),const char *name,unsigned size,void *arg,int prio,void *out,int core) {
    assert(mix_now_busy() && !worker && !strcmp(name,"mix_now") && size>=4096 && !arg && !out && prio==5 && !core);
    starts++;
    if (fail_create) return 0;
    worker=f;return pdPASS;
}
static void vTaskDelete(void *p) {assert(!p && !hw && !rcb && !tcb);worker_deleted++;}
static void vTaskDelay(unsigned n);
static int check_step(void) {return ++init_call==init_fail ? -1:0;}
esp_err_t wifi_peer_prepare(void) {assert(!hw);return check_step();}
static int esp_wifi_init(wifi_init_config_t *c) {
    assert(!c->nvs_enable && c->static_tx_buf_num==4 && c->dynamic_tx_buf_num==6 && !c->rx_ba_win);
    assert(c->mgmt_sbuf_num==8 && c->rx_mgmt_buf_num==3);
    if (check_step()) return -1;
    hw=1;return 0;
}
static int esp_wifi_set_storage(int c) {assert(hw==1 && c==WIFI_STORAGE_RAM);return check_step();}
static int esp_wifi_set_mode(int c) {assert(hw==1 && c==WIFI_MODE_STA);return check_step();}
static int esp_wifi_start(void) {assert(hw==1);if (check_step()) return -1;hw=2;return 0;}
static int esp_wifi_set_channel(int c,int s) {assert(hw==2 && c==6 && s==0);return check_step();}
static int esp_wifi_set_ps(int c) {assert(hw==2 && c==WIFI_PS_NONE);return check_step();}
static int esp_now_init(void) {assert(hw==2);if (check_step()) return -1;hw=3;return 0;}
static int esp_now_add_peer(const esp_now_peer_info_t *p) {
    assert(hw==3 && p->ifidx==WIFI_IF_STA && p->channel==6 && !p->encrypt);
    if (p->peer_addr[0]==255) return check_step();
    assert(!memcmp(p->peer_addr,remote_mac,6) && !peer_added);
    peer_added=1;return 0;
}
static int esp_now_del_peer(const uint8_t *p) {assert(hw==3 && p && peer_added);peer_added=0;return 0;}
static int esp_now_register_send_cb(tx_cb cb) {assert(hw==3);if(check_step())return -1;tcb=cb;return 0;}
static int esp_now_register_recv_cb(rx_cb cb) {assert(hw==3);if(check_step())return -1;rcb=cb;return 0;}
static int esp_now_unregister_send_cb(void) {assert(hw==3 && tcb);tcb=NULL;return 0;}
static int esp_now_unregister_recv_cb(void) {assert(hw==3 && rcb);rcb=NULL;return 0;}
static int esp_now_deinit(void) {assert(hw==3 && !rcb && !tcb);hw=2;peer_added=0;return 0;}
static int esp_wifi_stop(void) {assert(hw==2);hw=1;return 0;}
static int esp_wifi_deinit(void) {assert(hw==1);hw=0;return 0;}
