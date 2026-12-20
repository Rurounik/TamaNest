/* Two independent compiled copies of the production link, with a simulated
 * radio which rejects simultaneous advertising/scanning (HCI 519).
 * R06: also model persistent controller reservations matching the observed
 * R04/R05 error. This is a hypothesis model, not the ESP controller.
 * Payloads are synthetic; this is NOT a test of any Bandai game operation. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "host/ble_hs.h"
#include "t18_nest_link.h"
#include "nest_bt_budget.h"
#define API(P) \
 bool P##prepare(void);bool P##register(void);void P##sync(uint8_t); \
 void P##close(void);void P##release(void);bool P##service(int64_t); \
 bool P##ready(void);void P##tx(uint8_t);int P##rx(uint8_t*);
API(a_)
API(b_)
static struct {
 bool (*prepare)(void),(*reg)(void);void (*sync)(uint8_t),(*close)(void),(*release)(void);
 bool (*service)(int64_t),(*ready)(void);void (*tx)(uint8_t);int (*rx)(uint8_t*);
} api[]={
 {a_prepare,a_register,a_sync,a_close,a_release,a_service,a_ready,a_tx,a_rx},
 {b_prepare,b_register,b_sync,b_close,b_release,b_service,b_ready,b_tx,b_rx}
};
enum { OFF,SCAN,ADV,CONNECTING,LINKED };
struct endpoint {
 int mode;int64_t expiry;
 bool started,scan_reserved,adv_reserved;
 uint8_t addr[6];uint8_t ad[16];
 gap_fn *gap;
 const struct ble_gatt_chr_def *chr;
 const ble_uuid_t *svc;
 struct os_mbuf mbuf;
};
static struct endpoint dev[2];
static int side,allocations;
static int64_t now_us;
static unsigned matches,collisions,capacity_errors,mtu_size=247,max_payload;
static unsigned controller_capacity=NEST_BT_PEER_ACTIVITIES;
#define ME dev[side]
#define OTHER dev[1-side]
static void emit(int i,struct ble_gap_event e){
 int old=side;side=i;assert(ME.gap);ME.gap(&e,NULL);side=old;
}
int64_t esp_timer_get_time(void){return now_us;}
void *heap_caps_malloc(size_t n,unsigned caps){assert(caps==3);allocations++;return malloc(n);}
void heap_caps_free(void *p){if(p)allocations--;free(p);}
int ble_uuid_cmp(const ble_uuid_t*a,const ble_uuid_t*b){
 if(a->type!=b->type)return 1;
 if(a->type==16)return ((const ble_uuid16_t*)a)->value!=((const ble_uuid16_t*)b)->value;
 return memcmp(((const ble_uuid128_t*)a)->value,((const ble_uuid128_t*)b)->value,16);
}
int ble_gatts_count_cfg(const struct ble_gatt_svc_def*s){assert(s[0].type==1);return 0;}
int ble_gatts_add_svcs(const struct ble_gatt_svc_def*s){ME.chr=s[0].characteristics;ME.svc=s[0].uuid;*ME.chr->val_handle=9;return 0;}
int ble_hs_id_copy_addr(uint8_t t,uint8_t *a,int*nr){(void)t;(void)nr;memcpy(a,ME.addr,6);return 0;}
int ble_hs_adv_parse_fields(struct ble_hs_adv_fields*f,const uint8_t*d,uint8_t n){
 static ble_uuid128_t parsed;assert(n==16);parsed.u.type=128;memcpy(parsed.value,d,n);f->uuids128=&parsed;f->num_uuids128=1;return 0;
}
int ble_hs_mbuf_to_flat(const struct os_mbuf*m,void*d,uint16_t max,uint16_t*n){if(m->len>max)return 1;memcpy(d,m->d,m->len);*n=m->len;return 0;}
struct os_mbuf *ble_hs_mbuf_from_flat(const void*d,uint16_t n){assert(n<=244);ME.mbuf.len=n;memcpy(ME.mbuf.d,d,n);return &ME.mbuf;}
int ble_gap_adv_set_fields(const struct ble_hs_adv_fields*f){assert(f->num_uuids128==1);memcpy(ME.ad,f->uuids128->value,16);return 0;}
static int begin_slot(int mode,int32_t duration,gap_fn*cb){
 if(ME.mode!=OFF){collisions++;return 519;}
 /* Mimic a controller which retains scan/adv instances after a finite slot;
  * connectable adv reserves an activity for a connection as well.
  * At capacity 2, scan-first and adv-first both fail to start the other role. */
 unsigned reserved=(ME.scan_reserved||mode==SCAN?1u:0u)+(ME.adv_reserved||mode==ADV?2u:0u);
 if(reserved>controller_capacity){capacity_errors++;return 519;}
 if(mode==SCAN)ME.scan_reserved=true;else ME.adv_reserved=true;
 assert(duration>0);ME.mode=mode;ME.expiry=now_us+1000LL*duration;ME.gap=cb;return 0;
}
int ble_gap_adv_start(uint8_t t,const ble_addr_t*a,int32_t d,const struct ble_gap_adv_params*p,gap_fn*cb,void*arg){(void)t;(void)a;(void)p;(void)arg;return begin_slot(ADV,d,cb);}
int ble_gap_disc(uint8_t t,int32_t d,const struct ble_gap_disc_params*p,gap_fn*cb,void*arg){(void)t;(void)p;(void)arg;return begin_slot(SCAN,d,cb);}
int ble_gap_adv_active(void){return ME.mode==ADV;}
int ble_gap_disc_active(void){return ME.mode==SCAN;}
int ble_gap_conn_active(void){return ME.mode==CONNECTING;}
static int end_mode(int mode){if(ME.mode!=mode)return BLE_HS_EALREADY;ME.mode=OFF;return 0;}
int ble_gap_adv_stop(void){return end_mode(ADV);}
int ble_gap_disc_cancel(void){return end_mode(SCAN);}
int ble_gap_conn_cancel(void){return end_mode(CONNECTING);}
int ble_gap_connect(uint8_t t,const ble_addr_t*a,int32_t d,const struct ble_gap_conn_params*p,gap_fn*cb,void*arg){
 (void)t;(void)p;(void)arg;assert(!memcmp(a->val,OTHER.addr,6));
 if(ME.mode!=OFF){collisions++;return 519;}
 if((ME.scan_reserved?1u:0u)+(ME.adv_reserved?2u:0u)+1u>controller_capacity){capacity_errors++;return 519;}
 ME.mode=CONNECTING;ME.expiry=now_us+1000LL*d;ME.gap=cb;return 0;
}
int ble_gap_terminate(uint16_t h,uint8_t why){(void)why;assert(h==77);ME.mode=OFF;return 0;}
int ble_gap_set_data_len(uint16_t h,uint16_t octets,uint16_t time){
 assert(h==77&&octets==251&&time==2120);return 0;
}
int ble_gattc_exchange_mtu(uint16_t h,ble_gatt_mtu_fn*cb,void*arg){
 assert(h==77);
 struct ble_gap_event e={.type=BLE_GAP_EVENT_MTU,.mtu={.conn_handle=h,.value=mtu_size}};
 emit(1-side,e);emit(side,e);
 struct ble_gatt_error ok={0};cb(h,&ok,(uint16_t)mtu_size,arg);return 0;
}
int ble_gattc_disc_svc_by_uuid(uint16_t h,const ble_uuid_t*u,svc_fn*cb,void*arg){
 assert(h==77&&!ble_uuid_cmp(u,OTHER.svc));
 struct ble_gatt_error ok={0},done={BLE_HS_EDONE};struct ble_gatt_svc s={.start_handle=7,.end_handle=11};
 cb(h,&ok,&s,arg);cb(h,&done,NULL,arg);return 0;
}
int ble_gattc_disc_all_chrs(uint16_t h,uint16_t st,uint16_t en,chr_fn*cb,void*arg){
 assert(st==7&&en==11);struct ble_gatt_error ok={0},done={BLE_HS_EDONE};
 struct ble_gatt_chr c={.val_handle=9};c.uuid.u128=*(const ble_uuid128_t*)OTHER.chr->uuid;
 cb(h,&ok,&c,arg);cb(h,&done,NULL,arg);return 0;
}
int ble_gattc_disc_all_dscs(uint16_t h,uint16_t st,uint16_t en,dsc_fn*cb,void*arg){
 assert(st==9&&en==11);struct ble_gatt_error ok={0},done={BLE_HS_EDONE};
 struct ble_gatt_dsc d={.handle=10,.uuid={.u16={{16},0x2902}}};
 cb(h,&ok,9,&d,arg);cb(h,&done,9,NULL,arg);return 0;
}
int ble_gattc_write_flat(uint16_t h,uint16_t val,const void*d,uint16_t n,attr_fn*cb,void*arg){
 assert(h==77&&n<=244&&ME.mode==LINKED&&OTHER.mode==LINKED);
 struct ble_gatt_error ok={0};
 if(val==10){
  assert(n==2&&((const uint8_t*)d)[0]==2);
  emit(1-side,(struct ble_gap_event){.type=BLE_GAP_EVENT_SUBSCRIBE,.subscribe={.conn_handle=77,.attr_handle=9,.cur_indicate=1}});
 }else{
  assert(val==9&&n<=mtu_size-3);if(n>max_payload)max_payload=n;struct os_mbuf m={.len=n};memcpy(m.d,d,n);
  struct ble_gatt_access_ctxt c={.op=BLE_GATT_ACCESS_OP_WRITE_CHR,.om=&m};
  int saved=side;side=1-side;assert(ME.chr->access_cb(77,9,&c,NULL)==0);side=saved;
 }
 cb(h,&ok,NULL,arg);return 0;
}
int ble_gatts_indicate_custom(uint16_t h,uint16_t val,struct os_mbuf*m){
 assert(h==77&&val==9&&ME.mode==LINKED&&OTHER.mode==LINKED);
 assert(m->len<=mtu_size-3);if(m->len>max_payload)max_payload=m->len;
 emit(1-side,(struct ble_gap_event){.type=BLE_GAP_EVENT_NOTIFY_RX,.notify_rx={.conn_handle=77,.attr_handle=9,.indication=1,.om=m}});
 emit(side,(struct ble_gap_event){.type=BLE_GAP_EVENT_NOTIFY_TX,.notify_tx={.conn_handle=77,.attr_handle=9,.status=BLE_HS_EDONE,.indication=1}});return 0;
}
static void start(int i){
 side=i;ME.started=true;assert(api[i].prepare());assert(api[i].reg());api[i].sync(0);
}
static void tick(void){
 for(int i=0;i<2;i++){
   side=i;if(!ME.started)continue;
   if((ME.mode==SCAN||ME.mode==ADV)&&now_us>=ME.expiry){
     int old=ME.mode;ME.mode=OFF;emit(i,(struct ble_gap_event){.type=old==SCAN?BLE_GAP_EVENT_DISC_COMPLETE:BLE_GAP_EVENT_ADV_COMPLETE});
   }
   assert(api[i].service(now_us));
 }
 for(int i=0;i<2;i++){
   side=i;
   if(ME.mode==SCAN&&OTHER.mode==ADV){
     struct ble_gap_event e={.type=BLE_GAP_EVENT_DISC,.disc={.length_data=16,.data=OTHER.ad}};
     memcpy(e.disc.addr.val,OTHER.addr,6);emit(i,e);
   }
   if(ME.mode==CONNECTING&&OTHER.mode==ADV){
     ME.mode=OTHER.mode=LINKED;
     struct ble_gap_event e={.type=BLE_GAP_EVENT_CONNECT,.connect={.conn_handle=77}};
     emit(1-i,e);emit(i,e);matches++;
   }
 }
 now_us+=10000;
}
static void scenario(unsigned seq,int64_t late){
 memset(dev,0,sizeof dev);dev[0].addr[0]=(uint8_t)(seq+1);dev[1].addr[0]=(uint8_t)(seq+2);
 dev[0].addr[5]=dev[1].addr[5]=0xf8;
 now_us=100000+(int64_t)seq*123457;int64_t t0=now_us;start(0);
 /* The first guest can start transmitting BEFORE BLE discovery. */
 api[0].tx(0x91);
 while(now_us-t0<late)tick();
 start(1);api[1].tx(0x72);
 while(!(api[0].ready()&&api[1].ready())&&now_us-t0<5500000)tick();
 assert(api[0].ready()&&api[1].ready());
 /* Synthetic short handshake, visit-size payload and large bidirectional
  * item/travel-sized streams. These are byte-volume tests, not ROM tests. */
 uint8_t b;
 for(unsigned chunk=0;chunk<8;chunk++){
  for(unsigned n=0;n<8192;n++){api[0].tx((uint8_t)(n+chunk));api[1].tx((uint8_t)(n^0x5a^chunk));}
  for(unsigned n=0;n<(8193+mtu_size-4)/(mtu_size-3)+2;n++)tick();
  if(!chunk){assert(api[0].rx(&b)&&b==0x72);assert(api[1].rx(&b)&&b==0x91);}
  for(unsigned n=0;n<8192;n++){
    assert(api[0].rx(&b)&&b==(uint8_t)(n^0x5a^chunk));
    assert(api[1].rx(&b)&&b==(uint8_t)(n+chunk));
  }
  assert(!api[0].rx(&b)&&!api[1].rx(&b));
 }
 assert(max_payload==mtu_size-3);
 for(int i=0;i<2;i++){side=i;api[i].close();api[i].release();}
 assert(!allocations);assert(!collisions);
}
static void old_capacity_failure(void){
 memset(dev,0,sizeof dev);controller_capacity=2;
 dev[0].addr[0]=1;dev[1].addr[0]=2;
 now_us=100000;start(0);start(1);
 for(unsigned i=0;i<500;i++)tick();
 assert(capacity_errors>0 && matches==0 && !api[0].ready() && !api[1].ready());
 for(int i=0;i<2;i++){side=i;api[i].close();api[i].release();}
 assert(!allocations && !collisions);
 printf("PASS replay of R05 capacity hypothesis: %u simulated advertisement 519 errors at 2 activities\n",capacity_errors);
 capacity_errors=0;controller_capacity=NEST_BT_PEER_ACTIVITIES;
}
int main(void){
 old_capacity_failure();
 for(unsigned i=0;i<48;i++){mtu_size=(i%3==0?23:i%3==1?81:247);max_payload=0;scenario(i,(int64_t)(i%7)*300000);}
 assert(matches==48 && capacity_errors==0);printf("PASS %u two-endpoint scenarios, 64 KiB per direction at MTU 23/81/247, both streams intact, zero GAP overlap\n",matches);
 return 0;
}
