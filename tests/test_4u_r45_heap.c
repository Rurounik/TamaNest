/* Host-only deterministic mock of ESP/NimBLE APIs, executing the real
 * tn4u_ble.c lifecycle, parser, native profile and NFC peer/radio code.
 * No actual controller, phone, RTOS scheduling or native RF transfer. */
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdatomic.h>
#include "tc.h"
#define ESP_LOGI(tag, ...) ((void)0)
#define ESP_LOGW(tag, ...) ((void)0)
#define ESP_LOGE(tag, ...) ((void)0)
#define ESP_OK 0
#define ESP_PM_NO_LIGHT_SLEEP 0
#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_8BIT 2
#define MALLOC_CAP_SPIRAM 4
#define pdPASS 1
#define portMAX_DELAY 0xffffffffu
#define BLE_HS_CONN_HANDLE_NONE 0xffffu
#define BLE_ATT_ERR_UNLIKELY 14
#define BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN 13
#define BLE_GATT_ACCESS_OP_WRITE_CHR 1
#define BLE_GATT_SVC_TYPE_PRIMARY 1
#define BLE_GATT_CHR_F_WRITE 1
#define BLE_GATT_CHR_F_NOTIFY 2
#define BLE_HS_ADV_F_DISC_GEN 2
#define BLE_HS_ADV_F_BREDR_UNSUP 4
#define BLE_GAP_CONN_MODE_UND 1
#define BLE_GAP_DISC_MODE_GEN 2
#define BLE_HS_FOREVER 0
#define BLE_ERR_REM_USER_CONN_TERM 0x13
#define BLE_GAP_EVENT_CONNECT 1
#define BLE_GAP_EVENT_MTU 2
#define BLE_GAP_EVENT_CONN_UPDATE 3
#define BLE_GAP_EVENT_DISCONNECT 4
#define BLE_GAP_EVENT_SUBSCRIBE 5
#define BLE_GAP_EVENT_ADV_COMPLETE 6
typedef int esp_err_t;
typedef void *SemaphoreHandle_t;
typedef void *esp_pm_lock_handle_t;
typedef struct {int u;} ble_uuid128_t;
#define BLE_UUID128_INIT(...) {0}
struct os_mbuf{size_t n;uint8_t data[512];};
#define OS_MBUF_PKTLEN(m) ((m)->n)
struct ble_gatt_access_ctxt{int op;struct os_mbuf*om;};
struct ble_gatt_chr_def{const int *uuid;int (*access_cb)(uint16_t,uint16_t,struct ble_gatt_access_ctxt*,void*);uint16_t *val_handle;int flags;};
struct ble_gatt_svc_def{int type;const int *uuid;struct ble_gatt_chr_def *characteristics;};
struct ble_hs_adv_fields{int flags;ble_uuid128_t*uuids128;int num_uuids128,uuids128_is_complete;const uint8_t*name;int name_len,name_is_complete;};
struct ble_gap_adv_params{int conn_mode,disc_mode,itvl_min,itvl_max;};
struct ble_gap_conn_desc{int conn_itvl,conn_latency;};
struct ble_gap_upd_params{int itvl_min,itvl_max,latency,supervision_timeout,min_ce_len,max_ce_len;};
struct ble_gap_event{int type;struct{int status;uint16_t conn_handle;}connect;struct{int value;}mtu;struct{int status;uint16_t conn_handle;}conn_update;struct{int reason;}disconnect;struct{uint16_t attr_handle,conn_handle;bool cur_notify;}subscribe;};
static struct{void(*sync_cb)(void);void(*reset_cb)(int);}ble_hs_cfg;
static unsigned allocs, adv_starts, host_inits, host_deinits, notifications, fail_alloc, fail_init, fail_deinit, fake_poll, fake_activity;
static bool advertised;
static bool model_heap;
static size_t model_free,model_before,model_after,model_released;
static void *model_reserved;
static size_t model_reserve_size;
static unsigned fail_task,reserve_count,reserve_freed,model_preflight;

static long long fake_now;
static void (*queued)(void*);static void *queued_arg;
static void finish_host(void);
static void *heap_caps_malloc(size_t n,int caps){
 if(fail_alloc&&caps==MALLOC_CAP_SPIRAM){fail_alloc--;return NULL;}
 bool reserve=(caps==(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)&&n>=14*1024);
 if(model_heap&&reserve&&n>model_before)return NULL;
 void *p=malloc(n);if(p)allocs++;
 if(reserve&&p){assert(!model_reserved);model_reserved=p;model_reserve_size=n;reserve_count++;}
 return p;
}
static void heap_caps_free(void*p){if(p){assert(allocs);allocs--;
 if(p==model_reserved){model_reserved=NULL;model_released=model_reserve_size;model_reserve_size=0;reserve_freed++;}
 free(p);}}
static size_t heap_caps_get_free_size(int c){
 if(!model_heap||c==MALLOC_CAP_SPIRAM)return 1024*1024;
 return c==(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT)?model_free:model_free+4352;
}
static size_t heap_caps_get_largest_free_block(int c){
 if(!model_heap||c==MALLOC_CAP_SPIRAM)return 512*1024;
 if(c==MALLOC_CAP_INTERNAL)return model_before;
 model_preflight++;
 assert(!model_reserved);
 return model_released>model_after?model_released:model_after;
}
static SemaphoreHandle_t xSemaphoreCreateMutex(void){return heap_caps_malloc(1,0);}
static void vSemaphoreDelete(SemaphoreHandle_t m){heap_caps_free(m);}
static void xSemaphoreTake(SemaphoreHandle_t m,unsigned d){assert(m);(void)d;}
static void xSemaphoreGive(SemaphoreHandle_t m){assert(m);}
static int esp_pm_lock_create(int a,int b,const char*c,esp_pm_lock_handle_t *p){(void)a;(void)b;(void)c;*p=heap_caps_malloc(1,0);return *p?0:1;}
static int esp_pm_lock_acquire(esp_pm_lock_handle_t p){assert(p);return 0;}
static void esp_pm_lock_release(esp_pm_lock_handle_t p){assert(p);}
static void esp_pm_lock_delete(esp_pm_lock_handle_t p){heap_caps_free(p);}
static long long esp_timer_get_time(void){return fake_now;}
static int xTaskCreatePinnedToCore(void(*fn)(void*),const char*n,int stack,void*arg,int prio,void*out,int cpu){(void)n;(void)stack;(void)prio;(void)out;(void)cpu;if(fail_task){fail_task--;return 0;}assert(!queued);queued=fn;queued_arg=arg;return pdPASS;}
static void vTaskDelete(void*p){(void)p;}
static void vTaskDelay(int n){(void)n;}
static int nimble_port_init(void){if(fail_init){fail_init--;return 1;}host_inits++;return 0;}
static void nimble_port_run(void){}
static int nimble_port_stop(void){finish_host();return 0;}
static int nimble_port_deinit(void){if(fail_deinit){fail_deinit--;return 1;}host_deinits++;return 0;}
static int ble_att_set_preferred_mtu(int n){(void)n;return 0;}
static void ble_svc_gap_init(void){}
static void ble_svc_gatt_init(void){}
static int ble_gatts_count_cfg(const struct ble_gatt_svc_def*s){(void)s;return 0;}
static int ble_gatts_add_svcs(const struct ble_gatt_svc_def*s){*s->characteristics[0].val_handle=10;*s->characteristics[1].val_handle=11;return 0;}
static void ble_svc_gap_device_name_set(const char*n){(void)n;}
static int ble_hs_util_ensure_addr(int n){(void)n;return 0;}
static int ble_hs_id_infer_auto(int n,uint8_t*p){(void)n;*p=0;return 0;}
static int ble_gap_adv_set_fields(const struct ble_hs_adv_fields*f){(void)f;return 0;}
static int ble_gap_adv_rsp_set_fields(const struct ble_hs_adv_fields*f){(void)f;return 0;}
static int ble_gap_adv_start(int a,void*b,int c,struct ble_gap_adv_params*d,int(*cb)(struct ble_gap_event*,void*),void*e){(void)a;(void)b;(void)c;(void)d;(void)cb;(void)e;advertised=true;adv_starts++;return 0;}
static void ble_gap_adv_stop(void){advertised=false;}
static void ble_gap_terminate(uint16_t h,int n){(void)h;(void)n;}
static int ble_gap_conn_find(uint16_t h,struct ble_gap_conn_desc*d){(void)h;*d=(struct ble_gap_conn_desc){0};return 0;}
static int ble_gap_update_params(uint16_t h,const struct ble_gap_upd_params*p){(void)h;(void)p;return 0;}
static int ble_hs_mbuf_to_flat(struct os_mbuf*m,uint8_t*b,size_t n,uint16_t*g){assert(n>=m->n);memcpy(b,m->data,m->n);*g=m->n;return 0;}
static struct os_mbuf*ble_hs_mbuf_from_flat(const uint8_t*b,size_t n){static struct os_mbuf m;assert(n<=sizeof m.data);m.n=n;memcpy(m.data,b,n);return &m;}
static int ble_gatts_notify_custom(uint16_t c,uint16_t a,struct os_mbuf*m){(void)c;(void)a;assert(m->n);notifications++;return 0;}
/* Compile the actual application module, not a second implementation. */
#include "tn4u_ble.c"
static void finish_host(void){atomic_store(&host_exited,true);}
static tn4u_peer mock_peer;
static tn4u_radio mock_card;
static bool mock_rf;
void tc_tn4u_enable(bool x){(void)x;}
void tc_tn4u_exact(bool x){(void)x;}
void tc_tn4u_bump_end(void){}
uint32_t tc_tn4u_skipped(void){return 0;}
void tc_tn4u_bump_perf(uint32_t out[6]){memset(out,0,6*sizeof(*out));}
void tc_tn4u_select_mode(unsigned m){(void)m;}
void tc_tn4u_begin(uint8_t*p){tn4u_radio_init(&mock_card,p);}
void tc_tn4u_end(void){tc_tn4u_detach();fake_poll=fake_activity=0;}
void tc_tn4u_detach(void){tn4u_radio_init(&mock_card,NULL);tn4u_peer_init(&mock_peer,NULL,0);}
bool tc_tn4u_rf_open(void){return mock_rf;}
void tc_tn4u_resume_idle(Emu*e){(void)e;}
bool tc_tn4u_stage(const uint8_t*p,size_t n){return tn4u_radio_stage(&mock_card,p,n);}
void tc_tn4u_clear(void){tn4u_radio_clear(&mock_card);tn4u_peer_init(&mock_peer,mock_peer.rx,mock_peer.rx_cap);}
void tc_tn4u_peer_buffer(uint8_t*p,size_t n){tn4u_peer_init(&mock_peer,p,n);}
bool tc_tn4u_peer_stage(const uint8_t*p,size_t n){return tn4u_peer_stage(&mock_peer,p,n);}
bool tc_tn4u_peer_ack(void){return mock_peer.ack;}
bool tc_tn4u_peer_failed(void){return mock_peer.failed;}
const uint8_t*tc_tn4u_peer_done(size_t*n){*n=mock_peer.rx_len;return mock_peer.done?mock_peer.rx:NULL;}
unsigned tc_tn4u_activity(void){return fake_activity;}
unsigned tc_tn4u_poll(unsigned*m){*m=1;return fake_poll;}
bool tc_tn4u_card_active(void){return mock_card.armed;}
bool tc_tn4u_card_read(void){return false;}
bool tc_tn4u_field_ready(void){return false;}
bool tc_tn4u_field_off_ready(void){return false;}
uint32_t tc_tn4u_bump_rf_state(void){return 0;}
void tc_tn4u_field(Emu*e,bool on){(void)e;mock_rf=on;}
static Emu emu;
static void step(long long us){fake_now+=us;tn4u_ble_service(&emu,fake_now);}
static void poll_step(long long us){if(!model_reserved)model_released=0;fake_poll++;step(us);}
static void queued_control(void){assert(queued==control);void(*f)(void*)=queued;void*a=queued_arg;queued=NULL;queued_arg=NULL;f(a);}
static void host_start(void){assert(state==1);queued_control();assert(queued==host);queued=NULL;queued_arg=NULL;atomic_store(&state,2);sync_cb();assert(advertised);}
static void host_stop(void){assert(state==3);queued_control();assert(state==4);step(1000);assert(state==0&&!allocs&&!mu&&!mock_peer.rx&&!mock_card.armed);}
static void screen(unsigned ns){model_released=0;assert(native_profile);const tn4u_native_profile*p=native_profile;memset(emu.a0ram,0,sizeof emu.a0ram);emu.sp=0x4ef0;emu.a0ram[p->stage]=1;emu.a0ram[p->room.idle]=ns?0:1;emu.a0ram[p->room.comm]=ns?1:0;emu.a0ram[p->session]=ns==1?8:0;put_le32(emu.a0ram+0x4ffc,p->root);if(ns)put_le32(emu.a0ram+emu.sp,ns==1?p->app_return:p->spot_return);mock_rf=ns!=0;}
static void begin(const char*path,unsigned ns){memset(&emu,0,sizeof emu);emu.lcd.disp_on=emu.lcd.sleep_out=true;fake_now=1000000;tn4u_ble_begin(&emu,path);assert(known_r07);screen(ns);step(1);step(800000);}
static void connect_app(unsigned handle){struct ble_gap_event e={.type=BLE_GAP_EVENT_CONNECT,.connect={0,handle}};advertised=false;gap(&e,NULL);e=(struct ble_gap_event){.type=BLE_GAP_EVENT_SUBSCRIBE,.subscribe={txh,handle,true}};gap(&e,NULL);assert(conn==handle&&sub&&!pending&&!malformed);}
static void write_frame(uint8_t code,const uint8_t*p,size_t n){struct os_mbuf m={.n=n+5};assert(tn4u_header(m.data,code,n));if(n)memcpy(m.data+5,p,n);struct ble_gatt_access_ctxt c={BLE_GATT_ACCESS_OP_WRITE_CHR,&m};assert(access_chr(conn,rxh,&c,NULL)==0);step(1000);}
static void disconnect_app(void){struct ble_gap_event e={.type=BLE_GAP_EVENT_DISCONNECT,.disconnect={19}};gap(&e,NULL);step(1000);assert(state==3);}
static void app_transfer(unsigned h){connect_app(h);uint8_t v=1;unsigned prev=notifications;write_frame(TN4U_HELLO,&v,1);assert(phase==1&&tap==1&&negotiated==1&&notifications==prev+2);const uint8_t ndef[]={0xd2,1,1,'x','y'};write_frame(TN4U_PHONE_DATA,ndef,sizeof ndef);assert(phase==2&&mock_peer.armed);/* Native peer completion mocked; actual BLE response service runs. */memcpy(mock_peer.rx,ndef,sizeof ndef);mock_peer.rx_len=sizeof ndef;mock_peer.ack=mock_peer.done=true;step(1000);assert(phase==4&&peer_acked&&!mock_peer.armed);}
static void app_transfer_two(unsigned h){
 app_transfer(h);poll_step(1000);assert(phase==1&&tap==2);
 const uint8_t ndef[]={0xd2,1,1,'x','z'};
 write_frame(TN4U_PHONE_DATA,ndef,sizeof ndef);
 assert(phase==2&&mock_peer.armed);
 memcpy(mock_peer.rx,ndef,sizeof ndef);mock_peer.rx_len=sizeof ndef;
 mock_peer.ack=mock_peer.done=true;step(1000);
 assert(phase==4&&peer_acked&&tap==2&&!mock_peer.armed);
}
static void normal_test(const char*path){unsigned initial=host_inits;begin(path,1);assert(r44_normal_4u());host_start();for(unsigned i=0;i<12;i++){app_transfer(7+i);if(i%2==0)tn4u_ble_cancel();disconnect_app();/* While teardown is pending, new polling must not start host. */poll_step(10000);assert(state==3&&queued==control);host_stop();assert(native_screen==1&&native_attempted&&r44_rearm_pending);assert(!negotiated&&tap==1&&!peer_acked&&!tx_len&&!tx_pos);step(2100000);assert(state==0);/* no fresh poll */poll_step(1);assert(state==1);host_start();}assert(host_inits-initial==13);/* Return to room before restart: do not advertise. */disconnect_app();screen(0);host_stop();poll_step(3000000);assert(state==0&&!r44_rearm_pending);/* New entry works normally. */screen(1);step(1);host_start();connect_app(80);disconnect_app();host_stop();/* Stale poll does not cause start after cooldown. */poll_step(10);step(2200000);assert(state==0);poll_step(1);host_start();screen(0);tn4u_ble_cancel();step(1);host_stop();tn4u_ble_end();assert(!allocs&&state==0);puts("PASS 12 successive APP transfers, clean disconnect/cancel, fresh poll, stale poll, idle and re-entry");}
static void failure_test(const char*path){begin(path,1);fail_init=1;queued_control();assert(state==5);step(1);assert(state==0&&!allocs&&r44_rearm_pending);poll_step(3000000);assert(state==0);poll_step(2100000);host_start();connect_app(9);disconnect_app();host_stop();fail_alloc=1;poll_step(2100000);assert(state==0&&!allocs&&r44_rearm_pending);poll_step(5100000);host_start();screen(0);tn4u_ble_cancel();step(1);host_stop();tn4u_ble_end();assert(!allocs);puts("PASS clean init/allocation failure retry and backoff");}
static void unchanged_test(const char*path,unsigned ns){begin(path,ns);assert(state==1);host_start();connect_app(9);disconnect_app();host_stop();assert(!r44_rearm_pending);poll_step(3000000);assert(state==0);screen(0);step(1);screen(ns);step(1);host_start();screen(0);tn4u_ble_cancel();step(1);host_stop();tn4u_ble_end();assert(!allocs);puts("PASS original Plus/Spot one-start-per-entry behavior");}
static void set_heap(size_t total,size_t before,size_t after){
 model_heap=true;model_free=total;model_before=before;model_after=after;model_released=0;
}
static void measured_failure_test(const char*path){
 const size_t values[][3]={{36011,13312,12288},{36059,13312,9728}};
 for(unsigned i=0;i<2;i++){
  set_heap(values[i][0],values[i][1],values[i][2]);unsigned old=host_inits;
  begin(path,1);assert(!r45_start_reserve);queued_control();assert(state==5);
  step(1);assert(state==0&&!allocs&&host_inits==old);
  screen(0);tn4u_ble_end();assert(!allocs);
 }
 puts("PASS actual R44 fragmented-heap values replayed: controller start refused safely (unchanged minimum)");
 model_heap=false;
}
static void improved_heap_test(const char*path){
 /* Synthetic low-memory model: we do NOT claim it is a physical heap trace.
  * Before setup there is an 18 KiB span; setup would otherwise fragment it
  * into 12 KiB. Reserve it while creating our worker/PM/mutex. */
 set_heap(43000,18*1024,12288);
 unsigned old=host_inits, reserved=reserve_count, freed=reserve_freed;
 begin(path,1);assert(r45_start_reserve&&model_reserved);host_start();assert(!model_reserved);
 for(unsigned i=0;i<20;i++){
  app_transfer_two(100+i);disconnect_app();screen(0);host_stop();
  screen(1);step(2100000);assert(state==1&&model_reserved);host_start();
 }
 screen(0);tn4u_ble_cancel();step(1);host_stop();tn4u_ble_end();
 assert(host_inits-old==21&&reserve_count-reserved==21&&reserve_freed-freed==21&&!allocs);
 puts("PASS 20 sequential two-tap APP transfers in synthetic fragmented heap; each protected block released");
 model_heap=false;
}
static void reserve_failure_test(const char*path){
 set_heap(40000,15360,12288);
 /* 16 KiB cannot fit; 14 KiB fallback can. */
 begin(path,1);assert(model_reserve_size==14*1024);host_start();
 screen(0);tn4u_ble_cancel();step(1);host_stop();tn4u_ble_end();
 set_heap(31000,18*1024,12288);unsigned old=host_inits;
 begin(path,1);queued_control();assert(state==5);step(1);assert(!allocs&&host_inits==old);
 tn4u_ble_end();
 set_heap(41000,18*1024,15360);fail_task=1;begin(path,1);
 assert(state==1&&!model_reserved);host_start();screen(0);tn4u_ble_cancel();step(1);host_stop();tn4u_ble_end();
 assert(!allocs);model_heap=false;
 puts("PASS reserve 14KiB fallback; total RAM guard; control task allocation fallback");
}
static void unsafe_teardown_test(const char*path){begin(path,1);host_start();connect_app(9);disconnect_app();fail_deinit=1;queued_control();assert(state==6&&allocs);unsigned old=host_inits;for(int i=0;i<10;i++)poll_step(3000000);assert(state==6&&host_inits==old&&!r44_rearm_pending);/* Deliberately last: state 6 retains live/unknown resources. */puts("PASS failed teardown does not reinitialize or free unconfirmed host");}
int main(int argc,char**argv){assert(argc==4);normal_test(argv[1]);normal_test(argv[2]);failure_test(argv[2]);unchanged_test(argv[3],1);unchanged_test(argv[2],2);measured_failure_test(argv[2]);improved_heap_test(argv[1]);improved_heap_test(argv[2]);reserve_failure_test(argv[2]);assert(host_inits==host_deinits);printf("PASS balanced mock host init/deinit=%u and no outstanding allocations\n",host_inits);unsafe_teardown_test(argv[2]);return 0;}
