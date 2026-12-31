/* Shared ESP-NOW worker. The M!X R24 wire protocol is unchanged. A short-lived worker owns the Wi-Fi station and ESP-NOW.
 * No IP connection, no stored credentials, no Bluetooth and no radio
 * driver calls from the ROM's UART or the speaker task. */
#include "mix_now.h"
#include "mix_air.h"
#include "wifi_update.h"
#include "esp_attr.h"
#include "driver/usb_serial_jtag.h"
#include <stdio.h>
#include "esp_heap_caps.h"
#include "esp_now.h"
#include "esp_wifi.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

/* Selected before task creation. Cleared only after the driver stops.
 * All guest sessions are mutually exclusive at the launcher. */
static bool t18_owner;
static uint8_t wire_service;
// Only link transitions go to USB. No identifiers, packet bytes or SD writes.
#define CONTACT_LOG(fmt, ...) do { if (wire_service && usb_serial_jtag_is_connected()) \
    printf("[DIGIVICE] R78 ESP-NOW service %u " fmt "\n", (unsigned)wire_service, ##__VA_ARGS__); } while(0)
#define TAG (wire_service >= TGZ_NOW_BASE ? "TgzNOW" : wire_service ? "DigiNOW" : t18_owner ? "NestNOW" : "MixNOW")
enum { CHANNEL=6, INBOX=16, DRAIN_MS=180, CLOSE_MS=550 };
_Static_assert(MIX_MTU<=ESP_NOW_MAX_DATA_LEN,"ESP-NOW packet too large");
typedef struct { uint8_t src[6],data[MIX_MTU]; unsigned n; } RxFrame;
/* No callback ever borrows an emulator allocation or keeps an SDK pointer. */
static EXT_RAM_BSS_ATTR RxFrame inbox[INBOX];
static uint32_t in_head,in_tail,excess,accepting,tx_busy,tx_failed;
static uint32_t live,opened,stopping,abort_now,peer_seen,peer_up,ever_paired;
static MixAir link_state;
static inline uint32_t read_flag(const uint32_t *p) {return __atomic_load_n(p,__ATOMIC_ACQUIRE);}
static inline void publish(uint32_t *p,uint32_t n) {__atomic_store_n(p,n,__ATOMIC_RELEASE);}
static inline uint32_t clock_ms(void) {return (uint32_t)(esp_timer_get_time()/1000);}

static void received(const esp_now_recv_info_t *info,const uint8_t *data,int n)
{
    if (!read_flag(&accepting) || !info || !info->src_addr || !data || n<MIX_HEADER || n>MIX_MTU) return;
    uint32_t h=read_flag(&in_head);
    if (h-read_flag(&in_tail)>=INBOX) {
        __atomic_add_fetch(&excess,1u,__ATOMIC_RELAXED);
        return;
    }
    RxFrame *f=&inbox[h%INBOX];
    memcpy(f->src,info->src_addr,6); memcpy(f->data,data,(size_t)n); f->n=(unsigned)n;
    publish(&in_head,h+1);
}
static void sent(const esp_now_send_info_t *info,esp_now_send_status_t result)
{
    (void)info;
    if (result!=ESP_NOW_SEND_SUCCESS) __atomic_add_fetch(&tx_failed,1u,__ATOMIC_RELAXED);
    publish(&tx_busy,0);
}

static esp_err_t add_peer(const uint8_t addr[6])
{
    esp_now_peer_info_t peer={0};
    memcpy(peer.peer_addr,addr,6);
    peer.ifidx=WIFI_IF_STA; peer.channel=CHANNEL; peer.encrypt=false;
    return esp_now_add_peer(&peer);
}

typedef struct { bool init,started,now,rx,tx; const char *stage; } Radio;
static void radio_close(Radio *r)
{
    publish(&accepting,0);
    if (r->rx) esp_now_unregister_recv_cb();
    if (r->tx) esp_now_unregister_send_cb();
    if (r->now) esp_now_deinit();
    if (r->started) esp_wifi_stop();
    if (r->init) esp_wifi_deinit();
}
static esp_err_t radio_open(Radio *r)
{
    static const uint8_t all[6]={255,255,255,255,255,255};
    r->stage="network";
    esp_err_t e=wifi_peer_prepare();
    if (e!=ESP_OK) return e;
    wifi_init_config_t cfg=WIFI_INIT_CONFIG_DEFAULT();
    /* Local settings only. Keep enough internal DMA RAM for gameplay.
     * This path sends one short frame at a time and never joins an AP. */
    cfg.nvs_enable=false;
    if (cfg.static_tx_buf_num>4) cfg.static_tx_buf_num=4;
    if (cfg.dynamic_tx_buf_num>6) cfg.dynamic_tx_buf_num=6;
    if (cfg.cache_tx_buf_num>4) cfg.cache_tx_buf_num=4;
    if (cfg.mgmt_sbuf_num>8) cfg.mgmt_sbuf_num=8;
    if (cfg.rx_mgmt_buf_num>3) cfg.rx_mgmt_buf_num=3;
    cfg.ampdu_tx_enable=cfg.ampdu_rx_enable=cfg.amsdu_tx_enable=0;
    cfg.rx_ba_win=0;
    r->stage="wifi_init";
    if ((e=esp_wifi_init(&cfg))!=ESP_OK) return e;
    r->init=true; r->stage="station";
    if ((e=esp_wifi_set_storage(WIFI_STORAGE_RAM))!=ESP_OK ||
        (e=esp_wifi_set_mode(WIFI_MODE_STA))!=ESP_OK ||
        (e=esp_wifi_start())!=ESP_OK) return e;
    r->started=true; r->stage="channel";
    if ((e=esp_wifi_set_channel(CHANNEL,WIFI_SECOND_CHAN_NONE))!=ESP_OK ||
        (e=esp_wifi_set_ps(WIFI_PS_NONE))!=ESP_OK) return e;
    r->stage="esp_now_init";
    if ((e=esp_now_init())!=ESP_OK) return e;
    r->now=true; r->stage="broadcast";
    if ((e=add_peer(all))!=ESP_OK) return e;
    publish(&in_head,0);publish(&in_tail,0);publish(&tx_busy,0);
    publish(&excess,0);publish(&tx_failed,0);
    r->stage="callbacks";
    if ((e=esp_now_register_send_cb(sent))!=ESP_OK) return e;
    r->tx=true;
    if ((e=esp_now_register_recv_cb(received))!=ESP_OK) return e;
    r->rx=true;
    publish(&accepting,1);
    return ESP_OK;
}

static void radio_run(uint32_t start)
{
    (void)start;
    MixAir *a=&link_state;
    bool known=false,closing=false,paired=false;
    uint32_t close_at=0,last_send=0,errors=0;
    uint8_t known_mac[6]={0},dst[6],packet[MIX_MTU];
    while (!read_flag(&abort_now)) {
        uint32_t now=clock_ms();
        uint32_t tail=read_flag(&in_tail),head=read_flag(&in_head);
        while (tail!=head) {
            const RxFrame *f=&inbox[tail%INBOX];
            mix_air_input(a,f->src,f->data,f->n,now);
            publish(&in_tail,++tail);
        }
        if (a->linked && read_flag(&peer_seen)!=a->seen_at) publish(&peer_seen,a->seen_at);
        if (paired!=a->linked) {
            paired=a->linked;
            if(paired)publish(&ever_paired,1);
            publish(&peer_up,paired ? (a->local>a->remote ? 2u : 1u) : 0u);
            CONTACT_LOG("paired %u", (unsigned)paired);
            ESP_LOGI(TAG,"peer %s | +%lu ms",paired?"ready":"searching",(unsigned long)(now-start));
        }
        if (!closing && read_flag(&stopping)) {closing=true;close_at=now;}
        if (closing && (!a->linked || now-close_at>=CLOSE_MS ||
            (now-close_at>=DRAIN_MS && !read_flag(&tx_busy) && mix_air_drained(a)))) break;

        if (!read_flag(&tx_busy)) {
            unsigned n=mix_air_output(a,dst,packet,now);
            if (n) {
                esp_err_t e=ESP_OK;
                if (dst[0]!=255 && (!known || memcmp(known_mac,dst,6))) {
                    if (known) {esp_now_del_peer(known_mac);known=false;}
                    e=add_peer(dst);
                    if (e==ESP_OK) {known=true;memcpy(known_mac,dst,6);}
                }
                if (e==ESP_OK) {
                    last_send=now;
                    publish(&tx_busy,1);
                    e=esp_now_send(dst,packet,n);
                    if (e!=ESP_OK) publish(&tx_busy,0);
                }
                if (e!=ESP_OK && !errors++) ESP_LOGW(TAG,"send %s",esp_err_to_name(e));
            }
        } else if (now-last_send>600) {
            ESP_LOGW(TAG,"missing send completion"); break;
        }
        vTaskDelay(1);
    }
    CONTACT_LOG("TX %u RX %u retries %u rejected %u",(unsigned)a->sent,(unsigned)a->received,
                (unsigned)a->retries,(unsigned)a->rejected);
    ESP_LOGI(TAG,"bytes TX %lu RX %lu | repeats %lu duplicates %lu | dropped %lu failed %lu errors %lu rejected %lu",
             (unsigned long)a->sent,(unsigned long)a->received,(unsigned long)a->retries,
             (unsigned long)a->duplicates,(unsigned long)read_flag(&excess),
             (unsigned long)read_flag(&tx_failed),(unsigned long)errors,(unsigned long)a->rejected);
}

static void radio_worker(void *arg)
{
    (void)arg;
    uint32_t start=clock_ms();
    for (int attempt=0;attempt<2;attempt++) {
        if (read_flag(&stopping) || read_flag(&abort_now)) break;
        Radio r={0};
        ESP_LOGI(TAG,"ESP-NOW start %d | internal %u largest %u",attempt+1,
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
                 (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
        CONTACT_LOG("start free %u largest %u",
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),
                 (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
        esp_err_t e=radio_open(&r);
        CONTACT_LOG("stage %s result %d",r.stage,(int)e);
        if (e==ESP_OK) {
            ESP_LOGI(TAG,"ESP-NOW ready | channel %u | +%lu ms",
                     (unsigned)CHANNEL,(unsigned long)(clock_ms()-start));
            radio_run(start);
        } else ESP_LOGW(TAG,"ESP-NOW start failed %s %s",r.stage,esp_err_to_name(e));
        radio_close(&r);
        if (e==ESP_OK || attempt || read_flag(&stopping) || read_flag(&abort_now)) break;
        /* Give the OS a chance to reclaim a recently released task or DMA
         * strip. The guest keeps the pending UART bytes and never waits. */
        vTaskDelay(pdMS_TO_TICKS(60));
    }
    ESP_LOGI(TAG,"ESP-NOW off");
    publish(&peer_up,0);
    publish(&live,0);
    vTaskDelete(NULL);
}

/* Emulator-owned state. A UART write can occur in the same slice that
 * opens the port. Capture it before the worker exists, never stall B. */
static uint8_t *storage;
// The single radio worker owns one transport at a time. Do not request
// a contiguous 64 KiB on a loaded Digivice, DMC, PenC or Tamagezi.
static EXT_RAM_BSS_ATTR uint8_t contact_io[2*MIX_CONTACT_CAP];
static EXT_RAM_BSS_ATTR uint8_t early[1024];
static unsigned early_n,overflow;
static bool bound,attempted;
static int64_t retry_us;
static unsigned attempts;
/* Only the emulator task touches this state. The worker publishes the time
 * of the latest valid peer packet. There is no button or role input. */
static unsigned turn_bytes,late_replies;
static bool heard,complete_block,timing_reply,late;
static uint32_t reply_at;
static void reply_reset(void)
{
    turn_bytes=0;
    complete_block=timing_reply=late=false;
}

static void check_reply(uint32_t now)
{
    /* A zero TX depth here means the peer acknowledged insertion into
     * its own receive queue. Don't change time before discovery, during
     * a send, for short control packets or after the first reply byte. */
    if (!bound || !complete_block || !read_flag(&live) ||
        nest_ir_count(&link_state.tx) || nest_ir_count(&link_state.rx)) {
        late=false;
        return;
    }
    if (!timing_reply) {reply_at=now;timing_reply=true;}
    uint32_t age=now-reply_at;
    /* The Wi-Fi task can publish a newer tick during this emulation
     * slice. Signed deltas also keep a recent peer live across wrap. */
    if (age>=5800u || (int32_t)(now-read_flag(&peer_seen))>=900) {
        reply_reset();
        return;
    }
    if (age>=120u && !late) {late=true;late_replies++;}
}
bool mix_now_reply_pending(void) {return late;}
bool mix_now_can_switch(bool automatic)
{
    return !t18_owner && !wire_service && !heard && !overflow &&
        (automatic || (!turn_bytes && !early_n)) &&
        (!bound || !nest_ir_count(&link_state.rx));
}
static void release_storage(void)
{
    bound=false;
    if (storage && storage!=contact_io) heap_caps_free(storage);
    storage=NULL;
}
bool mix_now_busy(void) {return read_flag(&opened) || read_flag(&live);}
void mix_now_tx(uint8_t b)
{
    if (bound) {
        if (!nest_ir_push(&link_state.tx,&b,1)) {overflow++;return;}
        if (complete_block) reply_reset();
        if (turn_bytes<64) turn_bytes++;
        /* The IR end marker is escaped inside a data payload. */
        if (b==0xc1 && heard && turn_bytes>=64) complete_block=true;
    } else if (early_n<sizeof early) early[early_n++]=b;
    else overflow++;
}
int mix_now_rx(uint8_t *b)
{
    if (!bound || !nest_ir_pop(&link_state.rx,b)) return 0;
    heard=true;
    reply_reset();
    return 1;
}
void mix_now_service(bool uart,bool memory_ready,int64_t now_us)
{
    if (!read_flag(&live) && storage) {
        release_storage();
        // A failed worker used to leave attempted latched until the
        // player left BATTLE. Retry only a cold start. Never re-pair a
        // live exchange or carry a gift over to a different device.
        if(uart && wire_service && attempted && !read_flag(&ever_paired) && attempts<3) {
            attempted=false;
            retry_us=now_us+250000*attempts;
        }
    }
    if (!uart) {
        if (read_flag(&opened)) {
            bound=false;
            publish(&stopping,1);publish(&opened,0);
            if (!t18_owner) ESP_LOGI(TAG,"extended replies %u",late_replies);
            if (overflow) ESP_LOGW(TAG,"UART overflow %u",overflow);
        }
        reply_reset();heard=false;late_replies=0;
        early_n=overflow=0;attempted=false;attempts=0;retry_us=0;
        return;
    }
    if (!t18_owner) check_reply((uint32_t)(now_us/1000));
    publish(&opened,1);
    if (!memory_ready || attempted || read_flag(&live) || now_us<retry_us) return;
    ++attempts;
    storage=wire_service ? contact_io : heap_caps_malloc(2*NEST_IR_CAP,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
    if (storage) {
        publish(&peer_seen,0);publish(&peer_up,0);
        publish(&ever_paired,0);
        if(wire_service)mix_air_init_contact(&link_state,storage,esp_random(),wire_service);
        else {
            mix_air_init(&link_state,storage,esp_random());
            if (early_n) nest_ir_push(&link_state.tx,early,early_n);
        }
        publish(&stopping,0);publish(&abort_now,0);publish(&live,1);
        if (xTaskCreatePinnedToCore(radio_worker,"mix_now",5120,NULL,5,NULL,0)==pdPASS) {
            attempted=bound=true;early_n=0;return;
        }
        publish(&live,0);release_storage();
    }
    ESP_LOGW(TAG,"no space for ESP-NOW worker or UART buffers");
    CONTACT_LOG("worker unavailable attempt %u",attempts);
    if (attempts>=3) attempted=true;
    retry_us=now_us+(wire_service?250000:50000);
}
void mix_now_shutdown(void)
{
    publish(&abort_now,1);publish(&stopping,1);
    while (read_flag(&live)) vTaskDelay(1);
    mix_now_service(false,false,0);
    release_storage();
    t18_owner=false; wire_service=0;
}

/* T18 uses the same worker and ACKs, but owns its virtual 16-byte FIFO
 * and turn timing. Only the emulator thread dereferences these queues.
 * A stop detaches it first, then drains the worker asynchronously. */
static NestNowView poll_stream(uint8_t service,bool open,bool memory_ready,bool preempt,int64_t now_us)
{
    NestNowView view={0};
    if (open && !mix_now_busy()) {t18_owner=true;wire_service=service;}
    if (!t18_owner || wire_service!=service) return view;
    if (preempt) publish(&abort_now,1);
    mix_now_service(open,memory_ready,now_us);
    if (!open) {
        /* A stopped worker can publish live=0 during the call above.
         * Reclaim the rings only after its final release store. */
        if (!read_flag(&live)) {
            release_storage();
            t18_owner=false; wire_service=0;
        }
        view.closing=t18_owner;
        return view;
    }
    const bool running=read_flag(&live);
    view.failed=attempted && !running && (!wire_service || attempts>=3 || read_flag(&ever_paired));
    if (bound && running) {
        view.tx=&link_state.tx;
        view.rx=&link_state.rx;
        const uint32_t peer=read_flag(&peer_up);
        view.paired=peer!=0;
        view.priority=peer==2;
        view.seen_ms=read_flag(&peer_seen);
    }
    return view;
}

NestNowView nest_now_poll(bool open,bool memory_ready,bool preempt,int64_t now_us)
{
    return poll_stream(0,open,memory_ready,preempt,now_us);
}

NestNowView digimon_now_poll(uint8_t service,bool open,bool memory_ready,bool preempt,int64_t now_us)
{
    return poll_stream(service,open,memory_ready,preempt,now_us);
}

NestNowView tamagezi_now_poll(uint8_t service,bool open,bool memory_ready,bool preempt,int64_t now_us)
{
    if (service<TGZ_NOW_BASE || service>TGZ_NOW_MARRY) return (NestNowView){0};
    return poll_stream(service,open,memory_ready,preempt,now_us);
}
