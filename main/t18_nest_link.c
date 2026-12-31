/* ON/Meets native UART over the R24 ESP-NOW transport. The T18 virtual
 * Bluetooth module is independent. No menu positions or button roles. */
#include "t18_nest_link.h"
#include "t18_game.h"
#include "t18_ble.h"
#include "t18_peer_turn.h"
#include "mix_now.h"
#include "esp_timer.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include <stddef.h>

static const char *TAG="NestNOW";
bool t18_bt_shrink_memory(size_t need);
void t18_bt_unshrink_memory(void);
bool t18_bt_lend_memory(void);
void t18_bt_unlend_memory(void);

enum { IDLE, OPENING, ACTIVE, CLOSING };
static int state;
static bool pending,phone,home,shrunk,lent,retried,completed;
static unsigned armed;
static int64_t last_arm;
static int64_t next_poll,last_io,loan_until,started;
static uint64_t wait_cycle;
static NestNowView air;
/* R70: keep the R63 discovery budget in PSRAM until the peer is bound.
 * 30 s of 28-byte HELLOs every 180 ms already exceeds 4 KiB. */
static EXT_RAM_BSS_ATTR uint8_t early[8192];
_Static_assert(sizeof early<=NEST_IR_CAP,"pending traffic must fit the TX ring");
static unsigned saved,overflow;
static tn_turn turn,received;
static bool fast,io;
static unsigned rx_budget,tx_budget,sent_bytes,read_bytes,holds;

bool t18link_peer_active(void) { return state!=IDLE; }
bool t18link_on(void) { return t18link_peer_active() || t18ble_on(); }
bool t18link_peer_waiting(void) { return fast && turn.paused; }

/* The ROM configures its receive port again on entry to WAITING.
 * The same register can stay enabled in the room and in the App menu.
 * Capture the write, even if the enable bit never changed. */
void tg18_link_ir_arm(void) { if (armed<3) armed++; }
int tg18_link_ir_fast(void) { return fast; }
unsigned tg18_link_ir_tx_room(void) { return tx_budget; }
int tg18_link_ir_avail(void) { return rx_budget!=0; }

unsigned tg18_link_ir_in_many(uint8_t *data,unsigned n)
{
    if (n>rx_budget) n=rx_budget;
    if (!n) return 0;
    unsigned got=nest_ir_peek(air.rx,data,n);
    nest_ir_consume(air.rx,got);
    rx_budget-=got;
    /* Observe framing only. All data and checksums reach the ROM intact. */
    for (unsigned i=0;i<got;i++) tn_turn_tx(&received,data[i]);
    read_bytes+=got;
    if (got) io=true;
    return got;
}
int tg18_link_ir_in(uint8_t *b) { return tg18_link_ir_in_many(b,1)!=0; }

void tg18_link_ir_out(uint8_t b)
{
    if (phone) return;
    io=true;
    if (fast && air.tx) {
        if (!nest_ir_push(air.tx,&b,1)) {overflow++;return;}
        tn_turn_tx(&turn,b);
        if (tx_budget) tx_budget--;
        sent_bytes++;
    } else {
        /* First burst may precede both service() and worker creation. */
        pending=true;
        if (saved<sizeof early) early[saved++]=b;
        else overflow++;
    }
}

static void detach(void)
{
    fast=false;
    rx_budget=tx_budget=0;
    turn=received=(tn_turn){0};
    air=(NestNowView){0};
}
static void restore(void)
{
    if (lent) {t18_bt_unlend_memory();lent=false;}
    if (shrunk) {t18_bt_unshrink_memory();shrunk=false;}
}
static void close_peer(int64_t now,bool preempt)
{
    if (state!=CLOSING) {
        ESP_LOGI(TAG,"R26 | UART closed | TX %u RX %u holds %u expired %u overflow %u",
                 sent_bytes,read_bytes,holds,turn.expired,overflow);
        detach();
        pending=io=false;
        saved=overflow=0;
        state=CLOSING;
    }
    if (!nest_now_poll(false,false,preempt,now).closing) {
        state=IDLE;
        restore();
    }
}

static void start_peer(int64_t now)
{
    started=last_io=now;
    loan_until=0;
    state=OPENING;
    retried=pending=completed=false;
    sent_bytes=read_bytes=holds=0;
    ESP_LOGI(TAG,"R26 | native IR requested");
}

/* Snapshot once per ARM slice. A packet arriving during idle-loop
 * memoization is visible on the next slice. The guest clock runs during
 * discovery, even after an early B. Retain the R12 data-turn guard only
 * for a live peer and a numbered information frame. */
static void begin_slice(int64_t now)
{
    fast=air.paired;
    tx_budget=fast ? NEST_IR_CAP-nest_ir_count(air.tx) : 0;
    rx_budget=fast ? nest_ir_count(air.rx) : 0;
    if (!fast) {turn=received=(tn_turn){0};return;}
    bool was=turn.paused;
    bool gone=(int32_t)((uint32_t)(now/1000)-air.seen_ms)>=900;
    bool pause=tn_turn_wait(&turn,rx_budget!=0 || gone,t18g_cycles(),T18G_HZ,now);
    if (pause && !was) holds++;
}

static void service_peer(int64_t now)
{
    if (state==OPENING) {
        /* Let a tap or an 800 ms A hold select online before opening
         * ESP-NOW. A native transmit always bypasses this grace period. */
        if(!saved && now-started<950000)return;
        if(!loan_until)loan_until=now+100000;
        /* Do not wait for the display task on the emulator thread. */
        if (!t18_peer_dma_ready() && now<loan_until) return;
        unsigned caps=MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT;
        if (heap_caps_get_free_size(caps)<50u*1024u ||
            heap_caps_get_largest_free_block(caps)<15u*1024u)
            shrunk=t18_bt_shrink_memory(0);
        /* Preserve the main translator whenever possible. The R24 worker
         * consumes another 5 KiB before Wi-Fi initialization. */
        if (heap_caps_get_free_size(caps)<46u*1024u ||
            heap_caps_get_largest_free_block(caps)<14u*1024u)
            lent=t18_bt_lend_memory();
        state=ACTIVE;
    }
    air=nest_now_poll(true,true,false,now);
    if (air.failed || overflow) {
        /* Never replay a partial byte stream after a driver failure. */
        /* R64. A transient init failure may precede any UART data.
         * Retry once even if all available XJIT memory is already lent. */
        if (!overflow && !retried && !sent_bytes && !read_bytes) {
            if(!lent)lent=t18_bt_lend_memory();
            retried=true;
            detach();
            (void)nest_now_poll(false,false,true,now);
            return;
        }
        ESP_LOGW(TAG,"R26 | transport unavailable");
        close_peer(now,true);
        return;
    }
    if (saved && air.paired && air.tx) {
        if (!nest_ir_push(air.tx,early,saved)) {overflow++;close_peer(now,true);return;}
        for (unsigned i=0;i<saved;i++) tn_turn_tx(&turn,early[i]);
        sent_bytes+=saved;saved=0;last_io=now;
    }
    begin_slice(now);
}

void t18link_service(void)
{
    int64_t now=esp_timer_get_time();
    phone=t18g_ble_discoverable()!=0;
    if (phone) {
        /* SPI has priority even if the UART is still armed. Never allow
         * stale RX, timers or discovery hints into the next activity. */
        armed=0;pending=io=completed=false;
        saved=overflow=0;
        if (state!=IDLE) close_peer(now,true);
        if (state==IDLE) t18ble_service(true,false);
        return;
    }
    if (io) {last_io=now;io=false;}
    if ((armed && (state==IDLE || state==CLOSING)) ||
        ((state==OPENING || state==ACTIVE) && now>=next_poll)) {
        next_poll=now+20000;
        int menu=t18g_ir_menu();
        bool rx=t18g_ir_rx_enabled()!=0;
        uint32_t room=t18g_home_byte();
        home=menu==0 && room && t18g_ram_rd(room)==1;
        /* The cleanup after DISC can re-enable RX once. A fresh IR
         * setup writes it repeatedly. Accept a split setup on successive
         * slices, or the first actual TX unconditionally. */
        bool cleanup=completed && menu>0 && armed==1 && now-last_arm>20000;
        if (armed) last_arm=now;
        if (home) completed=false;
        /* Require UART activity, not just the shared Connection menu.
         * Unknown editions still work through real receiver or TX events. */
        if ((state==IDLE || state==CLOSING) && rx && armed && !cleanup &&
            (menu>0 || (!home && t18g_screen_on() && t18g_cycles()>3ULL*T18G_HZ &&
             !(menu==0 && t18g_param_addr() && t18g_param_rd(0x52,1)==0)))) {
            pending=true;
            last_io=now;
        }
    }
    armed=0;
    if (state==CLOSING) close_peer(now,false);
    if (state==IDLE) {
        /* Drain BLE asynchronously before borrowing any Wi-Fi memory. */
        t18ble_service(false,pending);
        if (!pending || t18ble_on()) return;
        if (now-last_io>5000000) {pending=false;saved=overflow=0;return;}
        start_peer(now);
    }
    if (state==CLOSING) return;
    bool lost=air.paired && (int32_t)((uint32_t)(now/1000)-air.seen_ms)>2400;
    /* IrLAP DISC and UA complete a native exchange. Stop polling the
     * radio once both frames have passed the guest and the final bytes
     * have drained, even during the following visit animation. */
    bool done=fast && ((turn.last==0x53 && received.last==0x73) ||
                       (turn.last==0x73 && received.last==0x53)) &&
              !nest_ir_count(air.tx) && !nest_ir_count(air.rx);
    if (((home || done) && now-last_io>=500000) || now-last_io>=30000000 ||
        (!air.paired && now-started>=30000000) || lost) {
        ESP_LOGI(TAG,"R64 | peer end | complete %d lost %d home %d",
                 (int)done,(int)lost,(int)home);
        completed=done;
        close_peer(now,false);
        return;
    }
    service_peer(now);
}

void t18link_stop_now(void)
{
    if (state!=IDLE) {
        detach();
        mix_now_shutdown();
        state=IDLE;
        restore();
    }
    t18ble_stop_now();
    next_poll=last_io=loan_until=started=0;
    pending=phone=home=io=retried=completed=false;
    armed=0;last_arm=0;wait_cycle=0;
    saved=overflow=0;
}

#include "t18_wifi.inc"
