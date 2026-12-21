/* Host-only NimBLE peripheral. Advertise and exchange real characteristic
 * callbacks, but provide no central/peer API. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "host/ble_hs.h"
#include "mix_now.h"
#define BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN 13
#define BLE_GATT_CHR_F_NOTIFY 16
#define BLE_GATT_CHR_F_WRITE_NO_RSP 4
#define BLE_UUID16_INIT(x) {.u={16},.value=(x)}
#define ESP_OK 0
#define pdPASS 1
#define pdMS_TO_TICKS(n) (n)
typedef int esp_err_t;
const char *esp_err_to_name(int e) {(void)e;return "test";}
static struct {void (*sync_cb)(void);void (*reset_cb)(int);} ble_hs_cfg;
static unsigned phones,adverts,notified;
static int powered,adv;
static struct os_mbuf last;
static int nimble_port_init(void) {assert(!powered && !mix_now_busy());phones++;powered=1;return 0;}
static void nimble_port_deinit(void) {assert(powered);powered=0;}
static void nimble_port_stop(void) {assert(powered);}
static void nimble_port_freertos_init(void (*fn)(void*)) {(void)fn;ble_hs_cfg.sync_cb();}
static void nimble_port_run(void) {}
static void nimble_port_freertos_deinit(void) {}
static void ble_svc_gap_init(void) {}
static void ble_svc_gatt_init(void) {}
static void ble_svc_gap_device_name_set(const char *name) {assert(!strcmp(name,"TMGC_meets"));}
static int ble_hs_util_ensure_addr(int i) {return i;}
static int ble_hs_id_infer_auto(int i,uint8_t *p) {*p=0;return i;}
static int xTaskCreatePinnedToCore(void (*f)(void*),const char*n,unsigned stack,void*a,int p,void*h,int c) {
    assert(!strcmp(n,"mymeets") && stack>=4096 && p==5 && !h && !c);
    f(a);return pdPASS;
}
static void vTaskDelay(int i) {(void)i;abort();}
static void vTaskDelete(void *p) {assert(!p);}
int ble_gatts_count_cfg(const struct ble_gatt_svc_def *svc) {
    assert(((const ble_uuid16_t*)svc[0].uuid)->value==0xfff0 && !svc[1].type);return 0;
}
int ble_gatts_add_svcs(const struct ble_gatt_svc_def *svc) {
    const struct ble_gatt_chr_def *ch=svc[0].characteristics;
    assert(((const ble_uuid16_t*)ch[0].uuid)->value==0xfff1 && ch[0].flags==BLE_GATT_CHR_F_NOTIFY);
    assert(((const ble_uuid16_t*)ch[1].uuid)->value==0xfff2 && ch[1].flags==(BLE_GATT_CHR_F_WRITE|BLE_GATT_CHR_F_WRITE_NO_RSP));
    *ch[0].val_handle=8;*ch[1].val_handle=10;
    return 0;
}
int ble_gap_adv_set_fields(const struct ble_hs_adv_fields *f) {
    assert(powered && !mix_now_busy() && f->name_len==10 && !memcmp(f->name,"TMGC_meets",10));
    assert(f->num_uuids16==1 && f->uuids16->value==0xfff0);return 0;
}
int ble_gap_adv_start(uint8_t a,const ble_addr_t*b,int32_t n,const struct ble_gap_adv_params *p,gap_fn*f,void*arg) {
    assert(!a && !b && n==BLE_HS_FOREVER && p->itvl_min==32 && p->itvl_max==48 && f && !arg);
    adv=1;adverts++;return 0;
}
int ble_gap_adv_stop(void) {adv=0;return 0;}
int ble_gap_terminate(uint16_t h,uint8_t why) {assert(h==77 && why==BLE_ERR_REM_USER_CONN_TERM);return 0;}
int ble_hs_mbuf_to_flat(const struct os_mbuf*m,void*d,uint16_t n,uint16_t*got) {
    assert(m->len<=n);memcpy(d,m->d,m->len);*got=m->len;return 0;
}
struct os_mbuf *ble_hs_mbuf_from_flat(const void*d,uint16_t n) {
    assert(n<=sizeof last.d);memcpy(last.d,d,n);last.len=n;return &last;
}
static int ble_gatts_notify_custom(uint16_t c,uint16_t a,struct os_mbuf*m) {
    assert(c==77 && a==8 && m==&last && powered && !mix_now_busy());notified++;return 0;
}
