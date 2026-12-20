/* Meets / On: the toy's Bluetooth over the ESP32-S3's BLE (see t18_ble.h). TamaNest's own implementation of the design in
 * Rurounik's tg18_ble (TamaNest contribution, GPL-3.0): NimBLE peripheral "TMGC_meets", service 0xFFF0, 0xFFF1 notify
 * (game -> phone), 0xFFF2 write / write without response (phone -> game), queues in PSRAM, on only while the game wants to
 * be found. Every NimBLE callback runs in the NimBLE host task (core 0) and only touches queues and flags; the emulator
 * is only called from the emulator task (t18ble_service). */
#include "t18_ble.h"
#include "t18_game.h"
#include "t18_nest_link.h"
#include "t18_peer_turn.h"
#include "nest_bt_budget.h"
#include <string.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

static const char *TAG = "TamaNest";

/* main.c: lend the translator's fast memory to Bluetooth when it does not start without it, and take it back */
bool t18_bt_lend_memory(void);
void t18_bt_unlend_memory(void);
bool t18_bt_shrink_memory(void);
void t18_bt_unshrink_memory(void);
#define BT_NEED_FREE (44 * 1024)               /* internal RAM free before a start without lending (start took ~28 KB) */

#define RX_N 1024u          /* phone -> game: up to 60 bytes per write (MyMeets sends 20-byte chunks ~15 ms apart) */
#define RX_SZ 61u
#define TX_N 256u           /* game -> phone: up to 78 bytes per message (ATT MTU 81) */
#define TX_SZ 80u
static uint8_t *s_rx, *s_tx;                       /* PSRAM: [len][data] slots */
static volatile uint32_t s_rx_h, s_rx_t, s_tx_h, s_tx_t;
static volatile uint32_t s_rx_lost, s_tx_lost, s_rx_n, s_tx_n;

static volatile int s_conn = 0, s_sub = 0, s_synced = 0;
static volatile uint16_t s_conn_h = BLE_HS_CONN_HANDLE_NONE, s_mtu = 23;
static uint16_t s_tx_handle, s_rx_handle;
static uint8_t s_own_addr;
static volatile int s_state;                       /* 0 off, 1 on, 2 stopping (link closing), 3 starting, 4 stopped (helper done) */
static volatile int s_busy, s_start_ok;           /* (the helper task switches Bluetooth on / off: the emulator never waits for it) */
static int s_game_conn;                            /* what the game was told */
static bool s_lent, s_shrunk;   /* (translator memory lent / its extra pieces given back while Bluetooth is on) */
static int64_t s_retry_at, s_off_since, s_stop_at;
/* One shared NimBLE owner. Phone mode retains the original FFF0 service.
 * Peer mode is activated only by the native connection dispatcher/actual UART. */
enum { BLE_MODE_NONE, BLE_MODE_PHONE, BLE_MODE_PEER };
static int s_mode;
#define IR_GRACE_US 12000000LL
#define IR_HOLD_US 5500000LL
static int64_t s_ir_poll_at,s_ir_wanted_at,s_ir_retry_at,s_ir_early_at,s_ir_fallback_until,s_ir_hold_until;
static bool s_ir_hold_used;
/* Emulator task only. The host may receive more bytes during an ARM slice,
 * but the virtual UART sees them on the next slice, not mid-idle memo. */
static tn_turn s_turn;
static unsigned s_turn_holds;
static int64_t s_turn_since;
static bool s_ir_fast_slice;
static unsigned s_ir_rx_budget,s_ir_tx_budget;
static unsigned s_ir_fast_rx,s_ir_fast_tx,s_ir_fast_batches,s_ir_fast_max_batch;
static int64_t s_ir_fast_report;
static unsigned s_ir_fast_tx_seen,s_ir_fast_rx_seen;
void t18ble_peer_slice(void) {
    bool fast=s_mode==BLE_MODE_PEER && t18nest_ready();
    if(!fast && !s_ir_fast_slice)return;
    int64_t now=esp_timer_get_time();
    if(fast!=s_ir_fast_slice){
        s_turn=(tn_turn){0};s_turn_holds=0;s_turn_since=0;
        ESP_LOGI(TAG,"NestIR: R12 virtual FIFO %s",fast?"enabled":"disabled");
        s_ir_fast_rx=s_ir_fast_tx=s_ir_fast_batches=s_ir_fast_max_batch=0;
        s_ir_fast_report=now+5000000;
    }
    if(fast && (s_ir_fast_tx!=s_ir_fast_tx_seen || s_ir_fast_rx!=s_ir_fast_rx_seen))s_ir_wanted_at=now;
    s_ir_fast_rx_seen=s_ir_fast_rx;
    s_ir_fast_tx_seen=s_ir_fast_tx;
    s_ir_fast_slice=fast;
    s_ir_rx_budget=fast?t18nest_rx_count():0;
    s_ir_tx_budget=fast?t18nest_tx_space():0;
    if(fast){
        bool prev=s_turn.paused;
        bool pause=tn_turn_wait(&s_turn,s_ir_rx_budget!=0,t18g_cycles(),T18G_HZ,now);
        if(pause && !prev){s_turn_holds++;s_turn_since=now;}
        if(prev && !pause && (now-s_turn_since>=100000 || s_turn.expired)){
            ESP_LOGI(TAG,"NestIR: R12 turn %02x/%02x wait %lld ms, %s, TX %u RX %u",
                     (unsigned)s_turn.addr,(unsigned)s_turn.ctrl,(long long)((now-s_turn_since)/1000),
                     s_ir_rx_budget?"reply":"released",s_ir_fast_tx,s_ir_fast_rx);
        }
    }
    if(fast && now>=s_ir_fast_report){
        ESP_LOGI(TAG,"NestIR: R12 holds %u expired %u paused %d",s_turn_holds,s_turn.expired,(int)s_turn.paused);
        ESP_LOGI(TAG,"NestIR: R12 virtual FIFO RX %u TX %u, RX batches %u max %u, RX pending %u TX space %u",
                 s_ir_fast_rx,s_ir_fast_tx,s_ir_fast_batches,s_ir_fast_max_batch,s_ir_rx_budget,s_ir_tx_budget);
        s_ir_fast_report=now+5000000;
    }
}
int tg18_link_ir_fast(void){return s_ir_fast_slice;}
unsigned tg18_link_ir_tx_room(void){return s_ir_tx_budget;}
unsigned tg18_link_ir_in_many(uint8_t *d,unsigned n){
    if(!s_ir_fast_slice)return 0;
    if(n>s_ir_rx_budget)n=s_ir_rx_budget;
    if(!n)return 0;
    unsigned got=t18nest_rx_many(d,n);
    if(!got){s_ir_rx_budget=0;return 0;}
    s_ir_rx_budget-=got;
    s_ir_fast_rx+=got;s_ir_fast_batches++;
    if(got>s_ir_fast_max_batch)s_ir_fast_max_batch=got;
    return got;
}
static bool s_ir_rx_prev,s_ir_arm_pending;
static uint8_t s_ir_early[256];
static unsigned s_ir_early_n;
static bool s_ir_early_overflow;
bool t18ble_peer_ready(void) { return s_mode==BLE_MODE_PEER && t18nest_ready(); }
bool t18ble_peer_active(void) { return s_mode==BLE_MODE_PEER && s_state!=0; }
/* Hold during initial discovery or during a bounded native data turn.
 * Never hold it while the user is choosing an operation, or for phone BLE. */
bool t18ble_peer_waiting(void) {
    if(s_mode==BLE_MODE_PEER && s_ir_fast_slice && t18nest_ready())return s_turn.paused;
    return s_mode==BLE_MODE_PEER && t18nest_active() && !t18nest_ready() &&
        s_ir_hold_until && esp_timer_get_time()<s_ir_hold_until;
}

bool t18ble_on(void) { return s_state != 0; }
void t18ble_stats(uint32_t *rx, uint32_t *tx, int *connected, int *subscribed) { *rx = s_rx_n; *tx = s_tx_n; *connected = s_conn; *subscribed = s_sub; }

static void rx_push(const uint8_t *d, uint32_t n)  /* host task */
{
    if (!s_rx || n == 0 || n > RX_SZ - 1u) return;
    if (s_rx_h - s_rx_t >= RX_N) { s_rx_lost++; return; }
    uint8_t *p = s_rx + (s_rx_h % RX_N) * RX_SZ;
    p[0] = (uint8_t)n; memcpy(p + 1, d, n);
    __asm__ volatile("memw");
    s_rx_h = s_rx_h + 1;
}
/* the core calls this (emulator task) with data the game sends to the phone */
void tg18_link_out(const uint8_t *d, int n)
{
    if (s_mode!=BLE_MODE_PHONE || !s_tx || n <= 0) return;
    if (n > (int)TX_SZ - 2 || s_tx_h - s_tx_t >= TX_N) { s_tx_lost++; return; }
    uint8_t *p = s_tx + (s_tx_h % TX_N) * TX_SZ;
    p[0] = (uint8_t)n; memcpy(p + 1, d, (size_t)n);
    s_tx_h = s_tx_h + 1;
}
/* The UART has no physical IR LED: bridge its raw bytes to the peer BLE stream.
 * Guest CPU owns these hooks. Buffer only a small, fresh early burst until discovery starts;
 * never fabricate acknowledgement or loop the byte back into this guest. */
void tg18_link_ir_arm(void) {
    /* Hot guest UART hook: no GAP calls, no timer or heap work. */
    s_ir_arm_pending=true;
}
void tg18_link_ir_out(uint8_t b) {
    if(s_mode==BLE_MODE_PHONE)return;
    /* Established peer: timestamp once per slice, not once per UART byte. */
    if(s_ir_fast_slice && t18nest_ready()){
        tn_turn_tx(&s_turn,b);
        t18nest_tx(b);
        if(s_ir_tx_budget)s_ir_tx_budget--;
        s_ir_fast_tx++;
        return;
    }
    int64_t now=esp_timer_get_time();
    s_ir_wanted_at=now;
    if(!s_ir_hold_used && !t18nest_ready()){
        s_ir_hold_used=true;s_ir_hold_until=now+IR_HOLD_US;
    }
    if(t18nest_active()){
        t18nest_tx(b);
        if(s_ir_fast_slice){if(s_ir_tx_budget)s_ir_tx_budget--;s_ir_fast_tx++;}
        return;
    }
    if(s_state!=0)return;
    if(!s_ir_early_n || now-s_ir_early_at>IR_HOLD_US){
        s_ir_early_n=0;s_ir_early_at=now;s_ir_early_overflow=false;
    }
    if(s_ir_early_n<sizeof s_ir_early && !s_ir_early_overflow)s_ir_early[s_ir_early_n++]=b;
    else s_ir_early_overflow=true;
}
int tg18_link_ir_in(uint8_t *b) {
    if(s_ir_fast_slice)return tg18_link_ir_in_many(b,1)!=0;
    if(s_mode==BLE_MODE_PEER && t18nest_rx(b)){s_ir_wanted_at=esp_timer_get_time();return 1;}
    return 0;
}
int tg18_link_ir_avail(void) { return s_ir_fast_slice ? s_ir_rx_budget!=0 : s_mode==BLE_MODE_PEER && t18nest_rx_avail(); }

static int chr_access(uint16_t conn, uint16_t attr, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn; (void)arg;
    if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR && attr == s_rx_handle) {
        uint16_t len = OS_MBUF_PKTLEN(ctxt->om), got = 0;
        uint8_t buf[RX_SZ - 1];
        if (len < 1 || len > sizeof buf) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        if (ble_hs_mbuf_to_flat(ctxt->om, buf, sizeof buf, &got) != 0) return BLE_ATT_ERR_UNLIKELY;
        rx_push(buf, got);
        return 0;
    }
    return BLE_ATT_ERR_UNLIKELY;
}
static const struct ble_gatt_svc_def s_svcs[] = {
    {   .type = BLE_GATT_SVC_TYPE_PRIMARY, .uuid = BLE_UUID16_DECLARE(0xFFF0),
        .characteristics = (struct ble_gatt_chr_def[]) {
            { .uuid = BLE_UUID16_DECLARE(0xFFF1), .access_cb = chr_access, .flags = BLE_GATT_CHR_F_NOTIFY, .val_handle = &s_tx_handle },
            { .uuid = BLE_UUID16_DECLARE(0xFFF2), .access_cb = chr_access, .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP, .val_handle = &s_rx_handle },
            { 0 } } },
    { 0 } };

static int gap_event(struct ble_gap_event *ev, void *arg);
static void adv_start(void)
{
    if (!s_synced || s_conn || s_state != 1) return;
    struct ble_hs_adv_fields f; memset(&f, 0, sizeof f);
    static const char name[] = "TMGC_meets";
    f.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    f.name = (const uint8_t *)name; f.name_len = sizeof name - 1; f.name_is_complete = 1;
    static ble_uuid16_t u = BLE_UUID16_INIT(0xFFF0);
    f.uuids16 = &u; f.num_uuids16 = 1; f.uuids16_is_complete = 1;
    if (ble_gap_adv_set_fields(&f) != 0) return;
    struct ble_gap_adv_params p; memset(&p, 0, sizeof p);
    p.conn_mode = BLE_GAP_CONN_MODE_UND; p.disc_mode = BLE_GAP_DISC_MODE_GEN;
    p.itvl_min = 32; p.itvl_max = 48;              /* 20-30 ms (default 30-60): the MyMeets app only searches for ~1 s,
                                                   * Windows missed TamaNest (idea from Rurounik's design, 2026-12-07) */
    ble_gap_adv_start(s_own_addr, NULL, BLE_HS_FOREVER, &p, gap_event, NULL);
}
static int gap_event(struct ble_gap_event *ev, void *arg)
{
    (void)arg;
    switch (ev->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (ev->connect.status == 0) { s_conn_h = ev->connect.conn_handle; s_conn = 1; s_mtu = 23; }
        else adv_start();
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        s_conn = 0; s_sub = 0; s_conn_h = BLE_HS_CONN_HANDLE_NONE;
        adv_start();
        break;
    case BLE_GAP_EVENT_SUBSCRIBE:
        if (ev->subscribe.attr_handle == s_tx_handle) s_sub = ev->subscribe.cur_notify ? 1 : 0;
        break;
    case BLE_GAP_EVENT_MTU:
        s_mtu = ev->mtu.value;
        break;
    case BLE_GAP_EVENT_ADV_COMPLETE:
        adv_start();
        break;
    default: break;
    }
    return 0;
}
static void on_sync(void)
{
    int rc=ble_hs_util_ensure_addr(0);
    if(!rc)rc=ble_hs_id_infer_auto(0, &s_own_addr);
    if(rc){if(s_mode==BLE_MODE_PEER)t18nest_reset();return;}
    s_synced = 1;
    if(s_mode==BLE_MODE_PEER)t18nest_sync(s_own_addr);
    else adv_start();
}
static void on_reset(int reason) { (void)reason; s_synced = 0; if(s_mode==BLE_MODE_PEER)t18nest_reset(); }
static void host_task(void *p) { (void)p; nimble_port_run(); nimble_port_freertos_deinit(); }

void t18ble_release(void)     /* (game end, Bluetooth already off: the queues' PSRAM back) */
{
    heap_caps_free(s_rx); s_rx = NULL; heap_caps_free(s_tx); s_tx = NULL;
}
static bool ble_start(void)
{
    size_t f0 = heap_caps_get_free_size(MALLOC_CAP_INTERNAL), l0 = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
    if(s_mode==BLE_MODE_PHONE){
        if (!s_rx) s_rx = heap_caps_malloc(RX_N * RX_SZ, MALLOC_CAP_SPIRAM);
        if (!s_tx) s_tx = heap_caps_malloc(TX_N * TX_SZ, MALLOC_CAP_SPIRAM);
        if (!s_rx || !s_tx) return false;
    }
    s_rx_h = s_rx_t = s_tx_h = s_tx_t = 0; s_conn = s_sub = s_synced = 0; s_conn_h = BLE_HS_CONN_HANDLE_NONE; s_game_conn = 0;
    bool peer=s_mode==BLE_MODE_PEER;
    /* Only peer mode needs additional controller activities. The R05 log
     * shows successful scan but HCI 0x207 from connectable advertising.
     * 6 instances need ~3.3 KiB beyond the old two; check after helper setup. */
    if(peer){
        size_t free8=heap_caps_get_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
        size_t largest8=heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
        ESP_LOGI(TAG,"NestIR: R06 peer RAM preflight (free %u largest %u)",(unsigned)free8,(unsigned)largest8);
        if(free8<48u*1024u || largest8<16u*1024u){
            ESP_LOGW(TAG,"NestIR: R06 peer RAM preflight refused");
            return false;
        }
    }
    if(peer)nest_bt_budget_begin();
    esp_err_t e = nimble_port_init();
    bool peer_budget_ok=peer?nest_bt_budget_end():true;
    if (e != ESP_OK) {
        ESP_LOGW(TAG, "MyMeets: Bluetooth did not start (%s; internal RAM free %u, largest %u)", esp_err_to_name(e), (unsigned)f0, (unsigned)l0);
        return false;
    }
    if(!peer_budget_ok){
        /* Fail closed instead of silently repeating the R05 scan-only loop
         * if a future SDK bypasses the wrapped controller init. */
        ESP_LOGW(TAG,"NestIR: R06 controller budget hook not applied; no discovery");
        nimble_port_deinit();return false;
    }
    ble_hs_cfg.sync_cb = on_sync; ble_hs_cfg.reset_cb = on_reset;
    ble_svc_gap_init(); ble_svc_gatt_init();
    if(s_mode==BLE_MODE_PEER){
        /* Identical runtime MTU preference used by the successful 4U Plus BLE path. */
        int mtu_rc=ble_att_set_preferred_mtu(247);
        ESP_LOGI(TAG,"NestIR: R12 preferred MTU 247 rc=%d",mtu_rc);
        if(mtu_rc)(void)ble_att_set_preferred_mtu(81);
        if(!t18nest_register()){
            ESP_LOGW(TAG,"NestIR: peer service not added");
            nimble_port_deinit();return false;
        }
        ble_svc_gap_device_name_set("NEST-IR");
    }else{
        if (ble_gatts_count_cfg(s_svcs) != 0 || ble_gatts_add_svcs(s_svcs) != 0) ESP_LOGW(TAG, "MyMeets: Bluetooth service not added");
        ble_svc_gap_device_name_set("TMGC_meets");
    }
    s_state = 1;
    nimble_port_freertos_init(host_task);
    ESP_LOGI(TAG, "%s: Bluetooth on%s | internal RAM free %u -> %u (largest %u)", s_mode==BLE_MODE_PEER?"NestIR":"MyMeets TMGC_meets", s_lent ? " (translator paused: its memory lent)" : "",
             (unsigned)f0, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
    return true;
}
static void ble_end(void)                         /* (helper task, or the UI task when the game ends) */
{
    nimble_port_stop();
    nimble_port_deinit();
    s_conn = s_sub = s_synced = 0; s_conn_h = BLE_HS_CONN_HANDLE_NONE;
    if(s_mode==BLE_MODE_PEER){t18nest_release();return;}
    ESP_LOGI(TAG, "MyMeets: Bluetooth off (%lu to the game, %lu to the phone, lost %lu / %lu) | internal RAM free %u", (unsigned long)s_rx_n, (unsigned long)s_tx_n,
             (unsigned long)s_rx_lost, (unsigned long)s_tx_lost, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
}
static void ctl_task(void *arg)
{
    if ((intptr_t)arg == 1) s_start_ok = ble_start(); else ble_end();
    s_busy = 0;
    vTaskDelete(NULL);
}
static bool ctl(int op)
{
    s_busy = 1;
    if (xTaskCreatePinnedToCore(ctl_task, "mymeets", 4096, (void *)(intptr_t)op, 5, NULL, 0) != pdPASS) { s_busy = 0; return false; }
    return true;
}
/* the game ended (UI task; the emulator task has stopped): Bluetooth off now */
void t18ble_stop_now(void)
{
    while (s_busy) vTaskDelay(pdMS_TO_TICKS(10));
    if (s_state == 1 || s_state == 2) {
        if(s_mode==BLE_MODE_PEER)t18nest_close();
        else{
            uint16_t h = s_conn_h;
            ble_gap_adv_stop();
            if (s_conn && h != BLE_HS_CONN_HANDLE_NONE) ble_gap_terminate(h, BLE_ERR_REM_USER_CONN_TERM);
        }
        ble_end();
    }
    if(s_mode==BLE_MODE_PEER)t18nest_release();
    if(s_game_conn){t18g_ble_connect(0);s_game_conn=0;}
    s_state = 0; s_mode=BLE_MODE_NONE;
    s_ir_poll_at=s_ir_wanted_at=s_ir_retry_at=s_ir_early_at=s_ir_fallback_until=s_ir_hold_until=0;
    s_turn=(tn_turn){0};s_turn_holds=0;s_turn_since=0;
    s_ir_hold_used=false;s_ir_fast_slice=false;s_ir_fast_tx_seen=s_ir_fast_rx_seen=0;s_ir_rx_budget=s_ir_tx_budget=0;
    s_ir_early_n=0;s_ir_early_overflow=false;s_ir_rx_prev=false;s_ir_arm_pending=false;s_retry_at=0;
    if (s_lent) { t18_bt_unlend_memory(); s_lent = false; }
    if (s_shrunk) { t18_bt_unshrink_memory(); s_shrunk = false; }
}

void t18ble_service(void)
{
    if (s_busy) return;                            /* (the helper is switching Bluetooth on / off) */
    int64_t now = esp_timer_get_time();
    int disc = t18g_ble_discoverable();
    if(now>=s_ir_poll_at){
        s_ir_poll_at=now+20000; /* early startup, without scanning the guest stack on every 2-ms step */
        int menu=t18g_ir_menu();
        bool rx=t18g_ir_rx_enabled()!=0;
        bool rearm=s_ir_arm_pending;s_ir_arm_pending=false;
        if(menu>0 || disc)s_ir_fallback_until=0;
        /* RX may toggle during a native operation; keep one discovery session
         * rather than closing the controller immediately on a short RX gap. */
        if(!disc && menu<=0 && rx && (!s_ir_rx_prev || rearm) &&
             now>=s_ir_fallback_until && t18g_screen_on() && t18g_cycles()>3ULL*T18G_HZ){
            s_ir_fallback_until=now+30000000;
            s_ir_wanted_at=now;
            ESP_LOGI(TAG,"NestIR: native UART receiver opened (menu=%d)",menu);
        }
        if(!disc && menu>0)s_ir_wanted_at=now;
        s_ir_rx_prev=rx;
    }
    bool want_peer=!disc && ((s_ir_wanted_at && now-s_ir_wanted_at<(t18ble_peer_ready()?20000000LL:IR_GRACE_US)) || now<s_ir_fallback_until);
    if (s_state == 0) {
        if ((disc && now >= s_retry_at) || (want_peer && now>=s_ir_retry_at)) {
            s_mode=disc?BLE_MODE_PHONE:BLE_MODE_PEER;
            if(s_mode==BLE_MODE_PEER){
                if(!t18nest_prepare()){ESP_LOGW(TAG,"NestIR: no PSRAM for UART queues");s_mode=BLE_MODE_NONE;s_ir_retry_at=now+2000000;s_ir_hold_used=false;s_ir_hold_until=0;return;}
                ESP_LOGI(TAG,"NestIR: native IR requested, starting automatic BLE discovery");
                if(!s_ir_early_overflow && now-s_ir_early_at<IR_HOLD_US)
                    for(unsigned i=0;i<s_ir_early_n;i++)t18nest_tx(s_ir_early[i]);
                s_ir_early_n=0;s_ir_early_overflow=false;
            }else{s_ir_early_n=0;s_ir_early_overflow=false;s_ir_hold_used=false;s_ir_hold_until=0;}
            /* Bluetooth needs ~30 KB of internal RAM: when that is short, borrow the translator's memory first instead
             * of letting the start fail half-way (2026-12-07: a failed start could take TamaNest down) */
            /* (2026-12-16) first the translator's extra pieces (it keeps running in its main block), the main block only
             * if that is still not enough */
            size_t need=s_mode==BLE_MODE_PEER?56u*1024u:BT_NEED_FREE;
            uint32_t need_caps=MALLOC_CAP_INTERNAL|(s_mode==BLE_MODE_PEER?MALLOC_CAP_8BIT:0);
            if (!s_lent && !s_shrunk && heap_caps_get_free_size(need_caps) < need && t18_bt_shrink_memory()) {
                s_shrunk = true;
                ESP_LOGI(TAG, "MyMeets: translator gave back its extra pieces before Bluetooth starts (internal RAM free %u)",
                         (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
            }
            if (!s_lent && heap_caps_get_free_size(need_caps) < need && t18_bt_lend_memory()) {
                s_lent = true;
                ESP_LOGI(TAG, "MyMeets: internal RAM short - translator memory lent before Bluetooth starts");
            }
            s_state = 3; s_off_since = 0;s_start_ok=0;
            if (!ctl(1)) {
                if(s_mode==BLE_MODE_PEER){t18nest_release();s_ir_retry_at=now+2000000;s_ir_hold_used=false;s_ir_hold_until=0;}
                s_state=0;s_mode=BLE_MODE_NONE;s_retry_at=now+2000000;
                if(s_lent){t18_bt_unlend_memory();s_lent=false;}
                if(s_shrunk){t18_bt_unshrink_memory();s_shrunk=false;}
            }
        }
        return;
    }
    if (s_state == 3) {                            /* the helper has tried */
        if (s_start_ok) { s_state = 1; return; }
        s_state = 0;
        if(s_mode==BLE_MODE_PEER){
            t18nest_release();s_mode=BLE_MODE_NONE;s_ir_retry_at=now+2000000;s_ir_hold_used=false;s_ir_hold_until=0;
            if(s_lent){t18_bt_unlend_memory();s_lent=false;}
            if(s_shrunk){t18_bt_unshrink_memory();s_shrunk=false;}
            return;
        }
        s_mode=BLE_MODE_NONE;
        if (!s_lent && t18_bt_lend_memory()) { s_lent = true; s_retry_at = now; }   /* not enough fast memory: the translator's, then again */
        else { s_retry_at = now + 2000000; if (s_lent) { t18_bt_unlend_memory(); s_lent = false; } if (s_shrunk) { t18_bt_unshrink_memory(); s_shrunk = false; } }
        return;
    }
    if (s_state == 2) {
        if (now >= s_stop_at) {
            if (s_game_conn) { t18g_ble_connect(0); s_game_conn = 0; t18rec_ble(0, 0, 0); }
            s_state = 4; if (!ctl(2)) { ble_end(); s_busy = 0; }
        }
        return;
    }
    if (s_state == 4) {                            /* off: the memory back */
        s_state = 0;s_mode=BLE_MODE_NONE;
        s_ir_hold_used=false;s_ir_hold_until=0;
        if (s_lent) { t18_bt_unlend_memory(); s_lent = false; }
        if (s_shrunk) { t18_bt_unshrink_memory(); s_shrunk = false; }
        return;
    }
    if(s_mode==BLE_MODE_PEER){
        /* App mode always takes precedence: we never expose the MyMeets UUID on peer sessions
         * and never inject peer data into the guest SPI Bluetooth module. */
        bool transport_ok=t18nest_service(now);
        if(disc || !transport_ok || (!want_peer && t18nest_drained())){
            ESP_LOGI(TAG,"NestIR: closing session (%s)",disc?"phone requested":!transport_ok?"transport ended":"native operation ended");
            t18nest_close();
            s_ir_retry_at=now+5000000;s_ir_wanted_at=0;s_ir_fallback_until=0;s_ir_rx_prev=t18g_ir_rx_enabled()!=0;s_ir_arm_pending=false;s_ir_early_n=0;s_ir_early_overflow=false;s_ir_hold_until=0;s_ir_hold_used=false;
            s_state=2;s_stop_at=now+100000;
        }
        return;
    }
    /* the game learns of a phone when it connects (before it subscribes, as with the real module) */
    int c = s_conn;
    if (c != s_game_conn) { t18g_ble_connect(c); s_game_conn = c; t18rec_ble(c, 0, 0); ESP_LOGI(TAG, "MyMeets: phone %s", c ? "connected" : "disconnected"); }
    /* phone -> game, in order; when the game's module queue is full the rest waits */
    for (int k = 0; k < 4 && s_rx_t != s_rx_h; k++) {
        const uint8_t *p = s_rx + (s_rx_t % RX_N) * RX_SZ;
        if (!t18g_ble_from_phone(p + 1, p[0])) break;
        t18rec_ble(2, p + 1, p[0]);
        s_rx_t = s_rx_t + 1; s_rx_n++;
    }
    /* game -> phone: notifications once the phone listens; kept while the stack is busy */
    if (!c) s_tx_t = s_tx_h;                       /* nobody to send to */
    else if (s_sub)
        for (int k = 0; k < 8 && s_tx_t != s_tx_h; k++) {
            const uint8_t *p = s_tx + (s_tx_t % TX_N) * TX_SZ;
            if (p[0] + 3u > s_mtu) { s_tx_lost++; s_tx_t = s_tx_t + 1; ESP_LOGW(TAG, "MyMeets: message of %u bytes, the phone's limit is %u", p[0], (unsigned)(s_mtu - 3)); continue; }
            struct os_mbuf *om = ble_hs_mbuf_from_flat(p + 1, p[0]);
            if (!om) break;
            int rc = ble_gatts_notify_custom(s_conn_h, s_tx_handle, om);
            if (rc != 0) break;                    /* (busy: again next time) */
            s_tx_t = s_tx_t + 1; s_tx_n++;
        }
    /* the game no longer wants to be found: 2 s for the last answers, then off */
    if (disc) s_off_since = 0;
    else if (!s_off_since) s_off_since = now;
    else if (now - s_off_since > 2000000 && (s_tx_t == s_tx_h || !c)) {
        uint16_t h = s_conn_h;
        ble_gap_adv_stop();
        if (c && h != BLE_HS_CONN_HANDLE_NONE) ble_gap_terminate(h, BLE_ERR_REM_USER_CONN_TERM);
        s_state = 2; s_stop_at = now + 300000;
    }
}
