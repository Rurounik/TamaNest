/* Test the actual bridge, with a deterministic NimBLE stand-in.
 * Server and central execute real callbacks, without a proprietary ROM or radio. */
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include "../main/t18_nest_link.c"
static int64_t now_us=100000;
static uint8_t myaddr[6];
static bool advertising,scanning,connecting;
static gap_fn *gap;
static svc_fn *svc_cb;static chr_fn *chr_cb;static dsc_fn *dsc_cb;static attr_fn *write_cb;
static unsigned writes,indications,terminations,allocs,freed;static uint8_t payload[244];static unsigned payload_n;
static uint16_t write_handle;
static struct os_mbuf msg;
static int send_error,scan_error,connect_error;
int64_t esp_timer_get_time(void){return now_us;}
void *heap_caps_malloc(size_t n,unsigned caps){assert(caps==3);allocs++;return malloc(n);}
void heap_caps_free(void *p){if(p)freed++;free(p);}
int ble_uuid_cmp(const ble_uuid_t *a,const ble_uuid_t *b){
 if(a->type!=b->type)return 1;
 if(a->type==16)return ((const ble_uuid16_t*)a)->value!=((const ble_uuid16_t*)b)->value;
 return memcmp(((const ble_uuid128_t*)a)->value,((const ble_uuid128_t*)b)->value,16);
}
int ble_gatts_count_cfg(const struct ble_gatt_svc_def *s){assert(s[0].type==1);return 0;}
int ble_gatts_add_svcs(const struct ble_gatt_svc_def *s){*s[0].characteristics[0].val_handle=9;return 0;}
int ble_hs_id_copy_addr(uint8_t ty,uint8_t *p,int *nr){(void)ty;(void)nr;memcpy(p,myaddr,6);return 0;}
int ble_hs_adv_parse_fields(struct ble_hs_adv_fields*f,const uint8_t *d,uint8_t n){(void)n;if(*d){f->uuids128=&svc_uuid;f->num_uuids128=1;}return 0;}
int ble_hs_mbuf_to_flat(const struct os_mbuf *m,void*d,uint16_t max,uint16_t *n){if(m->len>max)return 1;memcpy(d,m->d,m->len);*n=m->len;return 0;}
struct os_mbuf *ble_hs_mbuf_from_flat(const void *d,uint16_t n){assert(n<=244);msg.len=n;memcpy(msg.d,d,n);return &msg;}
int ble_gap_adv_set_fields(const struct ble_hs_adv_fields*f){assert(f->num_uuids128==1&&f->name_len==7);return 0;}
int ble_gap_adv_start(uint8_t ty,const ble_addr_t *a,int32_t d,const struct ble_gap_adv_params *p,gap_fn* cb,void*arg){(void)ty;(void)a;(void)p;(void)arg;assert(d>=650&&d<=1099);assert(!scanning&&!connecting);advertising=true;gap=cb;return 0;}
int ble_gap_adv_stop(void){if(!advertising)return BLE_HS_EALREADY;advertising=false;return 0;}
int ble_gap_adv_active(void){return advertising;}
int ble_gap_disc(uint8_t ty,int32_t d,const struct ble_gap_disc_params*p,gap_fn*cb,void*arg){(void)ty;(void)arg;assert(d>=350&&d<=799);assert(p->passive&&p->itvl==p->window);assert(!advertising&&!connecting);if(scan_error){int rc=scan_error;scan_error=0;return rc;}scanning=true;gap=cb;return 0;}
int ble_gap_disc_active(void){return scanning;}
int ble_gap_disc_cancel(void){if(!scanning)return BLE_HS_EALREADY;scanning=false;return 0;}
int ble_gap_connect(uint8_t ty,const ble_addr_t*a,int32_t d,const struct ble_gap_conn_params *p,gap_fn*cb,void*arg){(void)ty;(void)d;(void)arg;assert(!scanning&&!advertising&&a->val[0]!=myaddr[0]&&p->itvl_min==6);if(connect_error){int rc=connect_error;connect_error=0;return rc;}connecting=true;gap=cb;return 0;}
int ble_gap_conn_active(void){return connecting;}
int ble_gap_conn_cancel(void){connecting=false;return 0;}
int ble_gap_terminate(uint16_t h,uint8_t why){assert(h==77&&why==BLE_ERR_REM_USER_CONN_TERM);terminations++;return 0;}
static int fake_mtu=23,mtu_error;
int ble_gap_set_data_len(uint16_t h,uint16_t octets,uint16_t time){
 assert(h==77&&octets==251&&time==2120);return 0;
}
int ble_gattc_exchange_mtu(uint16_t h,ble_gatt_mtu_fn*cb,void*arg){
 struct ble_gatt_error e={mtu_error};
 cb(h,&e,(uint16_t)fake_mtu,arg);return 0;
}
int ble_gattc_disc_svc_by_uuid(uint16_t h,const ble_uuid_t*u,svc_fn*cb,void*arg){(void)arg;assert(h==77&&!ble_uuid_cmp(u,&svc_uuid.u));svc_cb=cb;return 0;}
int ble_gattc_disc_all_chrs(uint16_t h,uint16_t st,uint16_t en,chr_fn*cb,void*arg){(void)arg;assert(h==77&&st==7&&en==11);chr_cb=cb;return 0;}
int ble_gattc_disc_all_dscs(uint16_t h,uint16_t st,uint16_t en,dsc_fn*cb,void*arg){(void)arg;assert(h==77&&st==9&&en==11);dsc_cb=cb;return 0;}
int ble_gattc_write_flat(uint16_t h,uint16_t val,const void*d,uint16_t n,attr_fn*cb,void*arg){
 (void)arg;assert(h==77&&n<=244);if(send_error)return send_error;write_handle=val;payload_n=n;memcpy(payload,d,n);write_cb=cb;writes++;return 0;
}
int ble_gatts_indicate_custom(uint16_t h,uint16_t val,struct os_mbuf*m){
 assert(h==77&&val==9);if(send_error)return send_error;payload_n=m->len;memcpy(payload,m->d,m->len);indications++;return 0;
}
static void report(uint8_t other,bool match){uint8_t v=match;struct ble_gap_event e={.type=BLE_GAP_EVENT_DISC,.disc={.addr={.val={other}},.data=&v,.length_data=1}};gap(&e,NULL);}
static void connect(void){advertising=false;connecting=false;struct ble_gap_event e={.type=BLE_GAP_EVENT_CONNECT,.connect={.conn_handle=77}};gap(&e,NULL);}
static void notify_ack(int status){struct ble_gap_event e={.type=BLE_GAP_EVENT_NOTIFY_TX,.notify_tx={.conn_handle=77,.attr_handle=9,.status=status,.indication=1}};gap(&e,NULL);}
static void start(uint8_t addr){
 myaddr[0]=addr;assert(t18nest_prepare());assert(t18nest_register());t18nest_sync(0);assert(!advertising&&!scanning&&!t18nest_ready());assert(t18nest_service(now_us));
}
static void end_slot(void){
 assert(advertising!=scanning);
 struct ble_gap_event e={.type=scanning?BLE_GAP_EVENT_DISC_COMPLETE:BLE_GAP_EVENT_ADV_COMPLETE};
 advertising=scanning=false;gap(&e,NULL);assert(t18nest_service(now_us));
}
static void stop(void){t18nest_close();t18nest_release();assert(!advertising&&!scanning&&!connecting&&!t18nest_active());assert(allocs==freed);}
static void server_ready(void){
 start(1);assert(scanning&&!advertising);end_slot();assert(advertising&&!scanning);connect();assert(!scanning);
 struct ble_gap_event e={.type=BLE_GAP_EVENT_SUBSCRIBE,.subscribe={.conn_handle=77,.attr_handle=9,.cur_indicate=1}};gap(&e,NULL);assert(t18nest_ready());
}
static void server(void){
 server_ready();for(unsigned i=0;i<30;i++)t18nest_tx((uint8_t)i);
 assert(t18nest_service(now_us)&&indications==1&&payload_n==20&&payload[19]==19);
 notify_ack(0);assert(t18nest_service(now_us)&&indications==1);
 notify_ack(BLE_HS_EDONE);assert(t18nest_service(now_us)&&indications==2&&payload_n==10&&payload[0]==20&&payload[9]==29);
 notify_ack(BLE_HS_EDONE);assert(t18nest_service(now_us)&&nest_ir_count(&tx)==0&&tx_bytes==30);
 struct os_mbuf in={.len=3,.d={0xaa,0,0xff}};
 struct ble_gatt_access_ctxt ctxt={.op=BLE_GATT_ACCESS_OP_WRITE_CHR,.om=&in};
 assert(access_cb(77,9,&ctxt,NULL)==0);
 uint8_t b;assert(t18nest_rx_avail());assert(t18nest_rx(&b)&&b==0xaa);assert(t18nest_rx(&b)&&b==0);assert(t18nest_rx(&b)&&b==0xff);assert(!t18nest_rx(&b));
 stop();
}
static void client(void){
 start(2);report(1,false);assert(!connecting);report(3,true);assert(connecting&&!scanning&&!advertising);
 connect();assert(svc_cb);
 struct ble_gatt_error ok={0},done={BLE_HS_EDONE};
 struct ble_gatt_svc s={.start_handle=7,.end_handle=11};svc_cb(77,&ok,&s,NULL);svc_cb(77,&done,NULL,NULL);assert(chr_cb);
 struct ble_gatt_chr c={.val_handle=9,.uuid={.u128=chr_uuid}};
 chr_cb(77,&ok,&c,NULL);chr_cb(77,&done,NULL,NULL);assert(dsc_cb);
 struct ble_gatt_dsc d={.handle=10,.uuid={.u16={{16},0x2902}}};
 dsc_cb(77,&ok,9,&d,NULL);dsc_cb(77,&done,9,NULL,NULL);
 assert(writes==1&&write_handle==10&&payload_n==2&&payload[0]==2&&!t18nest_ready());
 write_cb(77,&ok,NULL,NULL);assert(t18nest_ready());
 t18nest_tx(0x72);t18nest_tx(0xeb);send_error=BLE_HS_EBUSY;assert(t18nest_service(now_us)&&writes==1&&nest_ir_count(&tx)==2);send_error=0;
 assert(t18nest_service(now_us)&&writes==2&&write_handle==9&&payload_n==2&&payload[0]==0x72);
 write_cb(77,&ok,NULL,NULL);assert(t18nest_service(now_us)&&tx_bytes==2);
 struct os_mbuf in={.len=2,.d={1,2}};struct ble_gap_event e={.type=BLE_GAP_EVENT_NOTIFY_RX,.notify_rx={.conn_handle=77,.attr_handle=9,.indication=1,.om=&in}};
 gap(&e,NULL);uint8_t b;assert(t18nest_rx(&b)&&b==1);assert(t18nest_rx(&b)&&b==2);
 stop();
}
static void fast_blocks(void){
 server_ready();
 struct ble_gap_event e={.type=BLE_GAP_EVENT_MTU,.mtu={.conn_handle=77,.value=247}};
 gap(&e,NULL);assert(get(&payload_limit)==244);
 unsigned n0=indications;
 assert(t18nest_tx_space()==NEST_IR_CAP);
 for(unsigned i=0;i<600;i++)t18nest_tx((uint8_t)i);
 assert(t18nest_tx_space()==NEST_IR_CAP-600);
 assert(t18nest_service(now_us)&&indications==n0+1&&payload_n==244&&payload[243]==243);
 notify_ack(BLE_HS_EDONE);
 assert(t18nest_service(now_us)&&indications==n0+2&&payload_n==244&&payload[0]==244);
 notify_ack(BLE_HS_EDONE);
 assert(t18nest_service(now_us)&&indications==n0+3&&payload_n==112&&payload[0]==(uint8_t)488);
 notify_ack(BLE_HS_EDONE);assert(t18nest_service(now_us)&&tx_bytes==600&&t18nest_tx_space()==NEST_IR_CAP);
 struct os_mbuf in={.len=244};
 for(unsigned i=0;i<244;i++)in.d[i]=(uint8_t)i;
 struct ble_gatt_access_ctxt c={.op=BLE_GATT_ACCESS_OP_WRITE_CHR,.om=&in};
 assert(access_cb(77,9,&c,NULL)==0);
 assert(t18nest_rx_count()==244);
 uint8_t b[16];unsigned offset=0;
 while(t18nest_rx_count()){
   unsigned n=t18nest_rx_many(b,sizeof b);assert(n&&n<=16);
   for(unsigned i=0;i<n;i++)assert(b[i]==(uint8_t)(offset+i));
   offset+=n;
 }
 assert(offset==244&&t18nest_rx_many(b,sizeof b)==0);
 e.mtu.value=81;gap(&e,NULL);assert(get(&payload_limit)==78);
 e.mtu.value=23;gap(&e,NULL);assert(get(&payload_limit)==20);
 stop();
}
static void mtu_failure(void){
 fake_mtu=247;mtu_error=BLE_HS_EBUSY;svc_cb=NULL;
 start(2);report(3,true);assert(connecting);connect();
 assert(svc_cb&&get(&payload_limit)==20);
 stop();mtu_error=0;fake_mtu=23;
}
static void fault_cases(void){
 start(1);t18nest_tx(5);now_us+=2000000;assert(t18nest_service(now_us)&&nest_ir_count(&tx)==1);
 now_us+=4100000;assert(t18nest_service(now_us)&&nest_ir_count(&tx)==0);
 now_us+=31000000;assert(!t18nest_service(now_us));stop();
 server_ready();t18nest_tx(1);assert(t18nest_service(now_us));now_us+=6000000;assert(!t18nest_service(now_us));stop();
 server_ready();for(unsigned i=0;i<=NEST_IR_CAP;i++)t18nest_tx((uint8_t)i);assert(!t18nest_service(now_us));stop();
 server_ready();struct ble_gap_event e={.type=BLE_GAP_EVENT_DISCONNECT,.disconnect={.reason=19}};gap(&e,NULL);assert(!t18nest_ready()&&!t18nest_service(now_us));stop();
}
static void recovery(void){
 /* Exact R04 failure: standalone scan resource error is retried in the
  * same session, rather than tearing down radio/translator on every poll. */
 scan_error=519;start(1);assert(t18nest_active()&&!scanning&&!advertising);
 now_us+=400000;assert(t18nest_service(now_us)&&advertising&&!scanning);
 end_slot();assert(scanning&&!advertising);
 connect_error=519;report(3,true);assert(t18nest_active()&&!connecting);
 assert(t18nest_service(now_us)&&advertising&&!scanning);
 end_slot();assert(scanning);report(1,true);assert(!connecting); /* own MAC */
 report(2,true);assert(connecting);connecting=false;
 struct ble_gap_event e={.type=BLE_GAP_EVENT_CONNECT,.connect={.status=519}};gap(&e,NULL);
 assert(t18nest_active());assert(t18nest_service(now_us)&&advertising);
 stop();
}
int main(void){server();client();fast_blocks();mtu_failure();fault_cases();recovery();assert(allocs==freed);puts("PASS native peer server/client discovery, exclusive alternating slots, 519 recovery, ordered UART, ACK, backpressure, timeout, overflow, cleanup");return 0;}
