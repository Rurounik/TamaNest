/* Nest-to-Nest UART bridge. Alternate passive scan and connectable advertising.
 * The scanning Nest is central, independently of the guest IR roles.
 * Host->central indications and central->host acknowledged writes carry the exact UART bytes. */
#include "t18_nest_link.h"
#include "t18_nest_stream.h"
#include <string.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "host/ble_hs.h"
#include "host/util/util.h"

#define NL_TAG "NestIR"
#define NL_CHUNK 244u /* MTU 247 minus the 3-byte ATT header */
#define NL_DEFAULT_CHUNK 20u
#define NL_REPORT_US 5000000LL
#define NL_SETUP_US 30000000LL
#define NL_ACK_US 5000000LL
#define NL_IDLE_US 120000000LL
#define NL_QUEUE_AGE_US 6000000LL /* matches the bounded native handshake hold */
enum { NL_OFF, NL_DISCOVER, NL_READY, NL_FAULT, NL_CLOSING };
enum { ROLE_AUTO, ROLE_SERVER, ROLE_CLIENT };
enum { ACK_IDLE, ACK_WAIT, ACK_DONE, ACK_ERROR };
enum { RADIO_OFF, RADIO_IDLE, RADIO_SCAN, RADIO_ADV, RADIO_CONNECT };
static ble_uuid128_t svc_uuid=BLE_UUID128_INIT(0x31,0xa2,0x3d,0x1e,0x88,0x02,0x4f,0x9c,0xa7,0x26,0xb8,0x5d,0x49,0x4e,0x52,0xdc);
static const ble_uuid128_t chr_uuid=BLE_UUID128_INIT(0x32,0xa2,0x3d,0x1e,0x88,0x02,0x4f,0x9c,0xa7,0x26,0xb8,0x5d,0x49,0x4e,0x52,0xdc);
static uint8_t *buffers;
static nest_ir_ring rx,tx;
static int phase,role,ack,payload_limit;
static uint16_t conn=BLE_HS_CONN_HANDLE_NONE;
static uint16_t local_val,remote_val,svc_start,svc_end,cccd;
static uint8_t own_type,own_val[6];
static int radio; /* only one GAP procedure at a time; host callbacks publish completion */
static bool next_scan; /* emulator task only, after sync */
static uint32_t slot_rng;
static int64_t radio_retry_at;
static unsigned inflight;
static uint32_t rx_bytes,tx_bytes,last_rx,last_tx,scan_slots,adv_slots,scan_errors,adv_errors;
static uint32_t rx_packets,rx_peak,rx_max_packet,tx_packets,tx_peak,tx_max_packet;
static int64_t start_us,last_io,ack_us,queued_us,report_at;
static uint32_t report_rx,report_tx;
static void update_mtu(uint16_t mtu);
static inline int get(const int *p){return __atomic_load_n(p,__ATOMIC_ACQUIRE);}
static inline void put(int *p,int v){__atomic_store_n(p,v,__ATOMIC_RELEASE);}
static inline uint16_t get_conn(void){return __atomic_load_n(&conn,__ATOMIC_ACQUIRE);}
static inline void set_conn(uint16_t v){__atomic_store_n(&conn,v,__ATOMIC_RELEASE);}
static void fault(const char *why,int rc){
    int p=get(&phase);
    if(p!=NL_OFF && p!=NL_CLOSING && p!=NL_FAULT){
        put(&phase,NL_FAULT);ESP_LOGW(NL_TAG,"%s (%d)",why,rc);
    }
}
bool t18nest_active(void){int p=get(&phase);return p==NL_DISCOVER||p==NL_READY;}
bool t18nest_ready(void){return get(&phase)==NL_READY;}
static void update_mtu(uint16_t mtu){
    unsigned n=mtu>=23 ? (unsigned)mtu-3u : NL_DEFAULT_CHUNK;
    if(n>NL_CHUNK)n=NL_CHUNK;
    put(&payload_limit,(int)n);
    ESP_LOGI(NL_TAG,"R12 ATT MTU %u, UART block <= %u", (unsigned)mtu,n);
}
static void ready(void){
    if(get(&phase)==NL_DISCOVER){
        put(&phase,NL_READY);
        ESP_LOGI(NL_TAG,"Peer channel ready (%s), native UART, block %d",get(&role)==ROLE_CLIENT?"central":"peripheral",get(&payload_limit));
    }
}
bool t18nest_prepare(void){
    if(buffers)return false;
    buffers=heap_caps_malloc(2*NEST_IR_CAP,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if(!buffers)return false;
    nest_ir_init(&rx,buffers);nest_ir_init(&tx,buffers+NEST_IR_CAP);
    set_conn(BLE_HS_CONN_HANDLE_NONE);put(&role,ROLE_AUTO);put(&ack,ACK_IDLE);put(&payload_limit,NL_DEFAULT_CHUNK);
    local_val=remote_val=svc_start=svc_end=cccd=0;
    put(&radio,RADIO_OFF);next_scan=true;slot_rng=1;radio_retry_at=0;
    __atomic_store_n(&rx_bytes,0,__ATOMIC_RELAXED);tx_bytes=last_rx=last_tx=0;scan_slots=adv_slots=scan_errors=adv_errors=0;
    __atomic_store_n(&rx_packets,0,__ATOMIC_RELAXED);
    __atomic_store_n(&rx_peak,0,__ATOMIC_RELAXED);
    __atomic_store_n(&rx_max_packet,0,__ATOMIC_RELAXED);
    tx_packets=tx_peak=tx_max_packet=report_rx=report_tx=0;
    inflight=0;start_us=last_io=esp_timer_get_time();ack_us=queued_us=report_at=0;
    put(&phase,NL_DISCOVER);return true;
}
static bool rx_packet(struct os_mbuf *om){
    uint8_t b[NL_CHUNK];uint16_t got=0;
    if(!om || OS_MBUF_PKTLEN(om)<1 || OS_MBUF_PKTLEN(om)>sizeof b || OS_MBUF_PKTLEN(om)>(unsigned)get(&payload_limit) ||
       ble_hs_mbuf_to_flat(om,b,sizeof b,&got)!=0 || !got ||
       !nest_ir_push(&rx,b,got)){fault("UART RX overflow/invalid packet",0);return false;}
    uint32_t n=__atomic_load_n(&rx_bytes,__ATOMIC_RELAXED);
    __atomic_store_n(&rx_bytes,n+got,__ATOMIC_RELEASE);
    __atomic_add_fetch(&rx_packets,1,__ATOMIC_RELAXED);
    unsigned depth=nest_ir_count(&rx);
    if(depth>__atomic_load_n(&rx_peak,__ATOMIC_RELAXED))__atomic_store_n(&rx_peak,depth,__ATOMIC_RELAXED);
    if(got>__atomic_load_n(&rx_max_packet,__ATOMIC_RELAXED))__atomic_store_n(&rx_max_packet,got,__ATOMIC_RELAXED);
    return true;
}
static int access_cb(uint16_t h,uint16_t attr,struct ble_gatt_access_ctxt *ctxt,void *arg){
    (void)arg;
    if(h==get_conn() && attr==local_val && get(&role)==ROLE_SERVER && t18nest_ready() &&
       ctxt->op==BLE_GATT_ACCESS_OP_WRITE_CHR)
        return rx_packet(ctxt->om)?0:BLE_ATT_ERR_UNLIKELY;
    return BLE_ATT_ERR_UNLIKELY;
}
static const struct ble_gatt_chr_def chars[]={
    {.uuid=&chr_uuid.u,.access_cb=access_cb,.flags=BLE_GATT_CHR_F_WRITE|BLE_GATT_CHR_F_INDICATE,.val_handle=&local_val},
    {0}
};
static const struct ble_gatt_svc_def services[]={
    {.type=BLE_GATT_SVC_TYPE_PRIMARY,.uuid=&svc_uuid.u,.characteristics=chars},
    {0}
};
bool t18nest_register(void){return ble_gatts_count_cfg(services)==0 && ble_gatts_add_svcs(services)==0;}
static bool same_connection(uint16_t h){return get(&phase)==NL_DISCOVER && h==get_conn() && get(&role)==ROLE_CLIENT;}
static int cccd_written(uint16_t h,const struct ble_gatt_error *e,struct ble_gatt_attr *a,void *arg){
    (void)a;(void)arg;
    if(same_connection(h)){if(e->status==0)ready();else fault("subscribe",e->status);}
    return 0;
}
static int dsc_found(uint16_t h,const struct ble_gatt_error *e,uint16_t value,const struct ble_gatt_dsc *d,void *arg){
    (void)value;(void)arg;
    if(!same_connection(h))return 0;
    if(e->status==0 && d && ble_uuid_cmp(&d->uuid.u,BLE_UUID16_DECLARE(0x2902))==0)cccd=d->handle;
    else if(e->status==BLE_HS_EDONE){
        static const uint8_t enable[2]={2,0};
        if(!cccd){fault("CCCD missing",0);return 0;}
        int rc=ble_gattc_write_flat(h,cccd,enable,sizeof enable,cccd_written,NULL);
        if(rc)fault("CCCD write start",rc);
    }else if(e->status!=0)fault("descriptor discovery",e->status);
    return 0;
}
static int chr_found(uint16_t h,const struct ble_gatt_error *e,const struct ble_gatt_chr *c,void *arg){
    (void)arg;
    if(!same_connection(h))return 0;
    if(e->status==0 && c && ble_uuid_cmp(&c->uuid.u,&chr_uuid.u)==0)remote_val=c->val_handle;
    else if(e->status==BLE_HS_EDONE){
        if(!remote_val || remote_val>=svc_end){fault("peer characteristic missing",0);return 0;}
        int rc=ble_gattc_disc_all_dscs(h,remote_val,svc_end,dsc_found,NULL);
        if(rc)fault("descriptor discovery start",rc);
    }else if(e->status!=0)fault("characteristic discovery",e->status);
    return 0;
}
static int svc_found(uint16_t h,const struct ble_gatt_error *e,const struct ble_gatt_svc *s,void *arg){
    (void)arg;
    if(!same_connection(h))return 0;
    if(e->status==0 && s){svc_start=s->start_handle;svc_end=s->end_handle;}
    else if(e->status==BLE_HS_EDONE){
        if(!svc_start || svc_end<=svc_start){fault("peer service missing",0);return 0;}
        int rc=ble_gattc_disc_all_chrs(h,svc_start,svc_end,chr_found,NULL);
        if(rc)fault("characteristic discovery start",rc);
    }else if(e->status!=0)fault("service discovery",e->status);
    return 0;
}
static void discover_service(uint16_t h){
    int rc=ble_gattc_disc_svc_by_uuid(h,&svc_uuid.u,svc_found,NULL);
    if(rc)fault("service discovery start",rc);
}
static int mtu_done(uint16_t h,const struct ble_gatt_error *e,uint16_t mtu,void *arg){
    (void)arg;
    if(same_connection(h)){
        if(!e->status)update_mtu(mtu);
        else ESP_LOGW(NL_TAG,"R12 MTU exchange (%d), retaining negotiated block %d",e->status,get(&payload_limit));
        discover_service(h);
    }
    return 0;
}
static int data_written(uint16_t h,const struct ble_gatt_error *e,struct ble_gatt_attr *a,void *arg){
    (void)a;(void)arg;
    if(h==get_conn() && t18nest_ready() && get(&ack)==ACK_WAIT)
        put(&ack,e->status==0?ACK_DONE:ACK_ERROR);
    return 0;
}
static int gap_cb(struct ble_gap_event *ev,void *arg);
static int start_adv(int32_t duration_ms){
    struct ble_hs_adv_fields f={0};
    static const uint8_t name[]="NEST-IR";
    f.flags=BLE_HS_ADV_F_DISC_GEN|BLE_HS_ADV_F_BREDR_UNSUP;
    f.name=name;f.name_len=sizeof name-1;f.name_is_complete=1;
    f.uuids128=&svc_uuid;f.num_uuids128=1;f.uuids128_is_complete=1;
    int rc=ble_gap_adv_set_fields(&f);
    if(rc){ESP_LOGW(NL_TAG,"Advertising data setup (%d)",rc);return rc;}
    struct ble_gap_adv_params p={0};
    p.conn_mode=BLE_GAP_CONN_MODE_UND;p.disc_mode=BLE_GAP_DISC_MODE_GEN;p.itvl_min=32;p.itvl_max=48;
    return ble_gap_adv_start(own_type,NULL,duration_ms,&p,gap_cb,NULL);
}
static bool peer_report(const struct ble_gap_disc_desc *d){
    struct ble_hs_adv_fields f={0};
    if(d->event_type!=BLE_HCI_ADV_RPT_EVTYPE_ADV_IND ||
       ble_hs_adv_parse_fields(&f,d->data,d->length_data))return false;
    for(unsigned i=0;i<f.num_uuids128;i++)if(ble_uuid_cmp(&f.uuids128[i].u,&svc_uuid.u)==0)return true;
    return false;
}
static int gap_cb(struct ble_gap_event *ev,void *arg){
    (void)arg;
    int p=get(&phase);
    if(p!=NL_DISCOVER && p!=NL_READY){
        if(p==NL_CLOSING && ev->type==BLE_GAP_EVENT_CONNECT && ev->connect.status==0)
            ble_gap_terminate(ev->connect.conn_handle,BLE_ERR_REM_USER_CONN_TERM);
        return 0;
    }
    switch(ev->type){
    case BLE_GAP_EVENT_DISC:
        if(p==NL_DISCOVER && get(&radio)==RADIO_SCAN && get(&role)==ROLE_AUTO &&
           peer_report(&ev->disc) && nest_ir_addr_order(own_val,ev->disc.addr.val)!=0){
            ble_addr_t peer=ev->disc.addr;
            /* NimBLE central pattern: cancel this scan before initiating. The other
             * Nest is advertising, so address ordering is not required. */
            put(&radio,RADIO_CONNECT);put(&role,ROLE_CLIENT);
            ESP_LOGI(NL_TAG,"Peer found, connecting (%02x:%02x:%02x:%02x:%02x:%02x)",
                peer.val[5],peer.val[4],peer.val[3],peer.val[2],peer.val[1],peer.val[0]);
            int rc=ble_gap_disc_cancel();
            if(rc && rc!=BLE_HS_EALREADY){
                ESP_LOGW(NL_TAG,"Cancel scan (%d), retrying",rc);
                put(&role,ROLE_AUTO);put(&radio,RADIO_SCAN);break;
            }
            struct ble_gap_conn_params cp={.scan_itvl=32,.scan_window=32,.itvl_min=6,.itvl_max=12,
                .latency=0,.supervision_timeout=400,.min_ce_len=0,.max_ce_len=0};
            rc=ble_gap_connect(own_type,&peer,1800,&cp,gap_cb,NULL);
            if(rc){
                ESP_LOGW(NL_TAG,"Peer connect start (%d), retrying discovery",rc);
                put(&role,ROLE_AUTO);put(&radio,RADIO_IDLE);
            }
        }
        break;
    case BLE_GAP_EVENT_DISC_COMPLETE:
        if(get(&radio)==RADIO_SCAN)put(&radio,RADIO_IDLE);
        break;
    case BLE_GAP_EVENT_ADV_COMPLETE:
        if(get(&radio)==RADIO_ADV)put(&radio,RADIO_IDLE);
        break;
    case BLE_GAP_EVENT_CONNECT:
        if(ev->connect.status){
            ESP_LOGW(NL_TAG,"Peer connect (%d), retrying discovery",ev->connect.status);
            put(&role,ROLE_AUTO);put(&radio,RADIO_IDLE);break;
        }
        set_conn(ev->connect.conn_handle);put(&radio,RADIO_CONNECT);
        ESP_LOGI(NL_TAG,"GAP connected, establishing UART channel");
        if(get(&role)==ROLE_CLIENT){
            /* Data Length Extension: 251 LL octets fit one 247-byte ATT MTU
             * plus the L2CAP header. Failure only reduces throughput. */
            int dle_rc=ble_gap_set_data_len(get_conn(),251,2120);
            ESP_LOGI(NL_TAG,"R12 DLE 251/2120 request rc=%d",dle_rc);
            int rc=ble_gattc_exchange_mtu(get_conn(),mtu_done,NULL);
            if(rc){
                ESP_LOGW(NL_TAG,"R12 MTU exchange start (%d), using default block",rc);
                discover_service(get_conn());
            }
        }else put(&role,ROLE_SERVER);
        break;
    case BLE_GAP_EVENT_MTU:
        if(ev->mtu.conn_handle==get_conn())update_mtu(ev->mtu.value);
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        set_conn(BLE_HS_CONN_HANDLE_NONE);fault("peer disconnected",ev->disconnect.reason);break;
    case BLE_GAP_EVENT_SUBSCRIBE:
        if(get(&role)==ROLE_SERVER && ev->subscribe.conn_handle==get_conn() && ev->subscribe.attr_handle==local_val){
            if(ev->subscribe.cur_indicate)ready();
            else if(p==NL_READY)fault("peer unsubscribed",0);
        }
        break;
    case BLE_GAP_EVENT_NOTIFY_RX:
        if(get(&role)==ROLE_CLIENT && ev->notify_rx.conn_handle==get_conn() &&
           ev->notify_rx.attr_handle==remote_val && ev->notify_rx.indication)
            rx_packet(ev->notify_rx.om);
        break;
    case BLE_GAP_EVENT_NOTIFY_TX:
        if(get(&role)==ROLE_SERVER && ev->notify_tx.conn_handle==get_conn() &&
           ev->notify_tx.attr_handle==local_val && ev->notify_tx.indication && get(&ack)==ACK_WAIT &&
           ev->notify_tx.status!=0)
            put(&ack,ev->notify_tx.status==BLE_HS_EDONE?ACK_DONE:ACK_ERROR);
        break;
    default:break;
    }
    return 0;
}
/* Start the next finite slot from the emulator task, not from ADV_COMPLETE.
 * Some ESP32-S3 controller builds cannot reserve scan + connectable adv at
 * the same time (R04 log: peer scan returned 519). Never overlap activities.
 * Jitter breaks symmetry even when both devices select CONNECT simultaneously. */
static uint32_t slot_random(void){
    slot_rng ^= slot_rng << 13;slot_rng ^= slot_rng >> 17;slot_rng ^= slot_rng << 5;
    return slot_rng;
}
static void discovery_step(int64_t now){
    if(get(&radio)!=RADIO_IDLE || now<radio_retry_at ||
       get_conn()!=BLE_HS_CONN_HANDLE_NONE || get(&role)!=ROLE_AUTO ||
       ble_gap_adv_active() || ble_gap_disc_active() || ble_gap_conn_active())return;
    bool scan=next_scan;next_scan=!next_scan;
    uint32_t jitter=slot_random()%450u;
    int rc;
    if(scan){
        struct ble_gap_disc_params d={0};
        d.passive=1;d.itvl=32;d.window=32;d.filter_duplicates=0;
        put(&radio,RADIO_SCAN);
        rc=ble_gap_disc(own_type,350+(int32_t)jitter,&d,gap_cb,NULL);
    }else{
        put(&radio,RADIO_ADV);
        rc=start_adv(650+(int32_t)jitter);
    }
    if(rc){
        /* Controller resource errors must not tear down NimBLE/cache on every
         * native menu poll. Try the complementary standalone operation. */
        if(scan)scan_errors++;else adv_errors++;
        ESP_LOGW(NL_TAG,"Standalone %s (%d%s), retrying",scan?"scan":"advertising",rc,
                 rc==0x207?", controller capacity":"");
        radio_retry_at=now+150000+(int64_t)(slot_random()%200u)*1000;
        put(&radio,RADIO_IDLE);
    }else{
        /* Useful to distinguish a standalone scan failure from R04's overlap. */
        if(scan)scan_slots++;else adv_slots++;
        ESP_LOGI(NL_TAG,"Discovery slot: %s",scan?"scan":"advertise");
    }
}
void t18nest_sync(uint8_t addr_type){
    if(get(&phase)!=NL_DISCOVER)return;
    own_type=addr_type;
    if(ble_hs_id_copy_addr(own_type,own_val,NULL)!=0){fault("BLE identity",0);return;}
    slot_rng=(uint32_t)esp_timer_get_time();
    for(unsigned i=0;i<sizeof own_val;i++)slot_rng=slot_rng*16777619u^own_val[i];
    if(!slot_rng)slot_rng=1;
    next_scan=true;
    put(&radio,RADIO_IDLE); /* publish own identity and RNG to the emulator task */
    ESP_LOGI(NL_TAG,"Native connection: alternating scan and advertising (R12)");
}
void t18nest_reset(void){fault("NimBLE host reset",0);}
void t18nest_close(void){
    put(&phase,NL_CLOSING);
    if(ble_gap_disc_active())ble_gap_disc_cancel();
    if(ble_gap_adv_active())ble_gap_adv_stop();
    if(ble_gap_conn_active())ble_gap_conn_cancel();
    uint16_t h=get_conn();if(h!=BLE_HS_CONN_HANDLE_NONE)ble_gap_terminate(h,BLE_ERR_REM_USER_CONN_TERM);
}
void t18nest_release(void){
    if(!buffers)return;
    put(&phase,NL_OFF);set_conn(BLE_HS_CONN_HANDLE_NONE);
    ESP_LOGI(NL_TAG,"R12 discovery summary: scans %lu, advertisements %lu, scan errors %lu, adv errors %lu",
             (unsigned long)scan_slots,(unsigned long)adv_slots,(unsigned long)scan_errors,(unsigned long)adv_errors);
    ESP_LOGI(NL_TAG,"Closed: UART sent %lu received %lu",
        (unsigned long)tx_bytes,(unsigned long)__atomic_load_n(&rx_bytes,__ATOMIC_ACQUIRE));
    ESP_LOGI(NL_TAG,"R12 packets TX %lu RX %lu, largest blocks TX %lu RX %lu, queue peaks TX %lu RX %lu, pending TX %u RX %u",
        (unsigned long)tx_packets,(unsigned long)__atomic_load_n(&rx_packets,__ATOMIC_RELAXED),
        (unsigned long)tx_max_packet,(unsigned long)__atomic_load_n(&rx_max_packet,__ATOMIC_RELAXED),
        (unsigned long)tx_peak,(unsigned long)__atomic_load_n(&rx_peak,__ATOMIC_RELAXED),
        nest_ir_count(&tx),nest_ir_count(&rx));
    nest_ir_init(&rx,NULL);nest_ir_init(&tx,NULL);
    heap_caps_free(buffers);buffers=NULL;
}
void t18nest_tx(uint8_t byte){
    if(!t18nest_active())return;
    if(!nest_ir_count(&tx)){
        queued_us=esp_timer_get_time();
        if(!tx_bytes && get(&phase)==NL_DISCOVER)ESP_LOGI(NL_TAG,"Native UART initiation queued while discovering");
    }
    if(!nest_ir_push(&tx,&byte,1))fault("UART TX overflow",0);
    else {unsigned n=nest_ir_count(&tx);if(n>tx_peak)tx_peak=n;}
}
int t18nest_rx(uint8_t *b){return t18nest_ready() && nest_ir_pop(&rx,b);}
int t18nest_rx_avail(void){return t18nest_ready() && nest_ir_count(&rx)>0;}
unsigned t18nest_rx_count(void){return t18nest_ready()?nest_ir_count(&rx):0;}
bool t18nest_drained(void){return t18nest_ready() && get(&ack)==ACK_IDLE && !nest_ir_count(&tx) && !nest_ir_count(&rx);}
unsigned t18nest_tx_space(void){return t18nest_ready()?NEST_IR_CAP-nest_ir_count(&tx):0;}
unsigned t18nest_rx_many(uint8_t *data,unsigned n){
    if(!t18nest_ready())return 0;
    n=nest_ir_peek(&rx,data,n);
    nest_ir_consume(&rx,n);
    return n;
}
bool t18nest_service(int64_t now){
    int p=get(&phase);
    if(p==NL_DISCOVER){
        if(now-start_us>NL_SETUP_US){fault("peer discovery timed out",0);return false;}
        discovery_step(now);
        /* Do not replay expired handshakes when the other toy opens its connection screen much later. */
        if(nest_ir_count(&tx) && now-queued_us>NL_QUEUE_AGE_US){
            ESP_LOGW(NL_TAG,"Expired UART initiation while finding peer; ROM can retry");
            nest_ir_consume(&tx,nest_ir_count(&tx));
        }
        return true;
    }
    if(p!=NL_READY)return false;
    uint32_t nr=__atomic_load_n(&rx_bytes,__ATOMIC_ACQUIRE);
    if(nr!=last_rx||tx_bytes!=last_tx){last_io=now;last_rx=nr;last_tx=tx_bytes;}
    if(!report_at)report_at=now+NL_REPORT_US;
    else if(now>=report_at){
        if(nr!=report_rx || tx_bytes!=report_tx || nest_ir_count(&rx) || nest_ir_count(&tx))
            ESP_LOGI(NL_TAG,"R12 transfer TX %lu (+%lu) RX %lu (+%lu), pending TX %u RX %u, block %d, largest TX %lu RX %lu",
                (unsigned long)tx_bytes,(unsigned long)(tx_bytes-report_tx),(unsigned long)nr,(unsigned long)(nr-report_rx),
                nest_ir_count(&tx),nest_ir_count(&rx),get(&payload_limit),
                (unsigned long)tx_max_packet,(unsigned long)__atomic_load_n(&rx_max_packet,__ATOMIC_RELAXED));
        report_rx=nr;report_tx=tx_bytes;report_at=now+NL_REPORT_US;
    }
    if(now-last_io>NL_IDLE_US){fault("peer idle timeout",0);return false;}
    int a=get(&ack);
    if(a==ACK_DONE){nest_ir_consume(&tx,inflight);tx_bytes+=inflight;tx_packets++;if(inflight>tx_max_packet)tx_max_packet=inflight;inflight=0;put(&ack,ACK_IDLE);}
    else if(a==ACK_ERROR||(a==ACK_WAIT && now-ack_us>NL_ACK_US)){fault("peer acknowledgement failed",0);return false;}
    else if(a==ACK_WAIT)return true;
    uint8_t data[NL_CHUNK];unsigned n=nest_ir_peek(&tx,data,(unsigned)get(&payload_limit));
    if(!n)return true;
    /* Avoid delivering expired UART initiation traffic right after a slow BLE discovery. */
    if(!tx_bytes && now-queued_us>NL_QUEUE_AGE_US){
        ESP_LOGW(NL_TAG,"Expired UART initiation after discovery; ROM can retry");
        nest_ir_consume(&tx,nest_ir_count(&tx));return true;
    }
    uint16_t h=get_conn();if(h==BLE_HS_CONN_HANDLE_NONE)return false;
    inflight=n;ack_us=now;put(&ack,ACK_WAIT);
    int rc;
    if(get(&role)==ROLE_CLIENT)rc=ble_gattc_write_flat(h,remote_val,data,n,data_written,NULL);
    else{
        struct os_mbuf *om=ble_hs_mbuf_from_flat(data,n);
        rc=om?ble_gatts_indicate_custom(h,local_val,om):BLE_HS_ENOMEM;
    }
    if(rc){
        put(&ack,ACK_IDLE);inflight=0;
        if(rc!=BLE_HS_ENOMEM && rc!=BLE_HS_EBUSY && rc!=BLE_HS_EAGAIN){fault("peer send",rc);return false;}
    }
    return true;
}
