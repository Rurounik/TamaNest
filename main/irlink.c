/* Infrared between two TamaNest boards (2026-12-20) - the colour games' own connection menus over ESP-NOW.
 *
 * The games talk infrared as bytes through their IR UART (iD, iD L, P's: Paramix Studio's link in tc_periph.c,
 * TC_IRLINK). Here the bytes go to the other board by ESP-NOW (direct Wi-Fi frames, no router, no pairing):
 *  - the radio switches on by itself when the game first uses its infrared (sends a byte or arms its receiver) and
 *    off again after IRL_IDLE_US without either;
 *  - while bytes flow, both boards send a frame every game millisecond with how many game ms they have run plus the
 *    bytes of that ms; the board that is more than IRL_SLACK ms ahead waits for the other (Paramix's LK_SYNC idea:
 *    two iD L / P's only connect when each answers within ~10 ms of the other's game time; measured on the Mac with
 *    two P's 2026-12-20: up to 10 ms works, 11 ms fails);
 *  - the first board heard with bytes becomes the partner until the radio goes off (others are ignored).
 * Bytes received go straight to the core's receiver (it paces them at the byte time the game set). */
#include <string.h>
#include <stdatomic.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_now.h"
#include "esp_wifi.h"
#include "esp_heap_caps.h"
#include "esp_attr.h"
#include "tc.h"
#include "plus_wire.h"
#include "id_wire.h"
#include "ps_wire.h"
PsLink *irl_ps;
IdLink *irl_id;
PcLink *irl_plus;  /* Set only with the emulator parked and ESP-NOW stopped. */
static bool plus_sent;
#include "wifi_update.h"
#include "irlink.h"

static const char *TAG = "TamaNest";

#define IRL_CH      1                  /* Wi-Fi channel both boards use */
#define IRL_BATCH   2                  /* game ms per frame */
#define IRL_DELAY   6                  /* (2026-12-20) every byte reaches the other game exactly this many game ms after it was sent
                                          (+ up to 1 ms of batching), like a fixed cable. Before, bytes were handed over on arrival:
                                          -7..+7 ms (too early is impossible on a real link) and the games' send/listen rhythm missed
                                          each other on first attempts. The P's fails at 11 ms. */
#define IRL_SLACK   (s_gpio ? s_delay - IRL_BATCH : s_delay) /* (Plus Color: marks need their whole frame in time) */          
#define IRL_ACTIVE_US 2000000          /* lockstep while bytes flowed within the last 2 s */
#define IRL_IDLE_US 12000000           /* radio off after 12 s without infrared use */
#define IRL_MAXB    200
static int s_delay = 6;           /* game ms from sending to delivery (IRL_DELAY; 4 for the Plus Color) */
#define IRL_RXQ     256                /* (was 64 = ~128 ms of frames: overflowed while the emulator paused) */

typedef struct __attribute__((packed)) { uint32_t magic; uint32_t run; uint16_t seq; uint8_t n, kind; int32_t off; uint8_t lk; uint16_t ack; uint8_t d[IRL_MAXB]; } irl_frame_t;
#define IRL_MAGIC2   0x32494E54u        /* "TNI2" (2026-12-20: + ack, resending) - boards with the older frame ignore it */
#define IRL_HIST    128                /* frames kept for resending (256 ms) */
#define IRL_HDR 19                     /* (off/lk: the sender's view of the clock difference - the board with the lower MAC keeps
                                          time and the other adopts it; each side's own guess is skewed by the radio delay and they
                                          disagreed by 25-40 ms, so neither waited and bytes came far too late) */
typedef struct { uint8_t mac[6]; uint16_t len; irl_frame_t f; } irl_item_t;

static bool s_game;                    /* the running game uses the link */
static uint8_t s_kind, s_peer_kind;    /* models in the existing ESP-NOW header */
static TaskHandle_t s_emu;
static atomic_int s_radio;             /* 0 off, 1 starting, 2 on, 3 stopping, 4 failed this game */
static irl_item_t *s_q;                /* PSRAM ring, written by the Wi-Fi task, read by the emulator task */
static atomic_uint s_qh, s_qt;
static EXT_RAM_BSS_ATTR uint8_t s_tx[256]; static unsigned s_tx_n;
static EXT_RAM_BSS_ATTR uint8_t s_rx[2048]; static EXT_RAM_BSS_ATTR uint32_t s_rx_st[2048]; static unsigned s_rx_h, s_rx_t;   /* bytes + the local game ms they are due */
static uint32_t s_run;                 /* game ms run since the game started */
static uint64_t s_run_ns;
static int64_t s_use_t, s_act_t, s_last_rx_t;
static bool s_lk_on; static int32_t s_off; static uint32_t s_peer_run;
static uint8_t s_peer[6], s_me[6]; static bool s_have_peer, s_me_ok;
static uint16_t s_seq;
/* (2026-12-20) resending: radio frames get lost (up to 31 per 3 s on one board) and their bytes with them. Every frame now
 * says which frame of the partner's came last in order (ack, lk bit 1 = "one is missing"); a frame out of order is not used,
 * the board waits (lockstep) and the partner sends again from ack+1. */
static irl_frame_t *s_hist;            /* PSRAM: the last IRL_HIST frames sent, by seq */
static EXT_RAM_BSS_ATTR uint16_t s_hist_len[IRL_HIST];
static uint16_t s_ack;                 /* the partner's last frame taken in order */
static bool s_nak;                     /* a partner frame came out of order since our last frame */
static int64_t s_nak_t;                /* when the oldest missing frame was first noticed */
static int64_t s_resend_t; static uint16_t s_resend_from;
static uint32_t n_resent, n_giveup, n_dup;
static const uint8_t BCAST[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
/* log counters */
static volatile uint32_t n_qfull; static uint32_t n_gap, n_gap0, n_qfull0; static uint16_t s_peer_seq; static bool s_peer_seq_ok;
static uint32_t n_lost_pre, n_gated0, n_resync;           /* (2026-12-20 diag) bytes dropped before the radio was on; tc_ir_gated at the last log */
static uint32_t n_txf, n_rxf, n_txb, n_rxb, n_wait, n_send_err, n_other; static int64_t t_wait, t_wait_max;

/* ---- Plus Color / Hexagontchi (GPIO infrared, 2026-12-20) ----
 * The core reports the IR LED's bursts (marks) in guest cycles; they travel as 5-byte events {0xE0 | on, u32 link us}
 * and the other board replays them on its receiver pin at the sender's time + IRL_DELAY, each mark 150 us longer (the
 * receiver chip's stretch: the game decodes bits by comparing gaps with 1.5 x the average mark; without it every 0 read
 * as 1). Checked on the Mac 2026-12-20: two Plus Colors connected and played. */
static bool s_gpio;
static uint32_t n_late;   /* marks that arrived after their time */
static uint64_t s_c0; static uint32_t s_hz = 20000000; static int64_t s_us0;   /* the chunk running now: its first cycle, MCLK, link us */
#define IRG_STRETCH_US 150
static EXT_RAM_BSS_ATTR struct { int64_t s, e; } s_mk[256]; static unsigned s_mh, s_mt;
static uint32_t n_mk_in, n_mk_out;
static inline int64_t link_us(uint64_t c) { return s_us0 + ((int64_t)c - (int64_t)s_c0) * 1000000 / (int64_t)s_hz; }
static void head_calc(void);
void irl_chunk_begin(uint64_t c0, uint32_t hz) { s_c0 = c0; s_hz = hz ? hz : 20000000; s_us0 = (int64_t)s_run * 1000 + (int64_t)(s_run_ns / 1000); if (s_gpio) head_calc(); }
void tc_irg_tx(int on, uint64_t c)
{
    if(irl_plus){pc_mark(irl_plus,on,c);return;}
    plus_sent=true;
    const int64_t us = link_us(c);
    if (s_tx_n + 5 <= sizeof s_tx) { s_tx[s_tx_n] = (uint8_t)(0xE0 | (on & 1)); uint32_t u = (uint32_t)us; memcpy(s_tx + s_tx_n + 1, &u, 4); s_tx_n += 5; }
    n_mk_out++;
    s_use_t = s_act_t = esp_timer_get_time();
}
/* the head mark in guest cycles of the running chunk (marks only arrive between chunks, so this is worked out once per
 * chunk and after a mark ends; the game reads the pin up to ~50,000 times a second while it decodes) */
static uint64_t s_hs_c, s_he_c; static bool s_h_ok;
static uint64_t us_to_c(int64_t us) { int64_t d = us - s_us0; return d <= 0 ? s_c0 - (uint64_t)((-d) * (int64_t)s_hz / 1000000) : s_c0 + (uint64_t)(d * (int64_t)s_hz / 1000000); }
static void head_calc(void)
{
    s_h_ok = s_mh != s_mt;
    if (!s_h_ok) return;
    s_hs_c = us_to_c(s_mk[s_mh & 255].s);
    s_he_c = s_mk[s_mh & 255].e == INT64_MAX ? UINT64_MAX : us_to_c(s_mk[s_mh & 255].e + IRG_STRETCH_US);
}
static inline void mk_drop(uint64_t c) { while (s_h_ok && c >= s_he_c) { s_mh++; head_calc(); } }
int tc_irg_rx_low(uint64_t c)
{
    if(irl_plus)return pc_low(irl_plus,c);
    mk_drop(c);
    return s_h_ok && c >= s_hs_c;
}
uint64_t tc_irg_rx_next(uint64_t c)
{
    if(irl_plus)return pc_next(irl_plus,c);
    mk_drop(c);
    if (!s_h_ok) return 0;
    if (c < s_hs_c) return s_hs_c - c;
    return s_he_c == UINT64_MAX ? 0 : s_he_c - c;
}
static void mk_take(const uint8_t *d, unsigned n, int32_t off)   /* events from a frame, in the sender's link us */
{
    for (unsigned i = 0; i + 5 <= n; i += 5) {
        uint32_t u; memcpy(&u, d + i + 1, 4);
        const int64_t t = (int64_t)(int32_t)u - (int64_t)off * 1000 + (int64_t)s_delay * 1000;
        n_mk_in++;
        if (t < (int64_t)s_run * 1000 + (int64_t)(s_run_ns / 1000)) n_late++;
        if (d[i] & 1) { if (s_mt - s_mh < 256) { s_mk[s_mt & 255].s = t; s_mk[s_mt & 255].e = INT64_MAX; s_mt++; } }
        else if (s_mh != s_mt && s_mk[(s_mt - 1) & 255].e == INT64_MAX) s_mk[(s_mt - 1) & 255].e = t;
    }
}

/* ---- core side (emulator task) ---- */
static inline bool rx_due(void) { return s_rx_h != s_rx_t && (int32_t)(s_run - s_rx_st[s_rx_h % sizeof s_rx]) >= 0; }
int tc_ir_avail(void) { return irl_ps ? ps_avail(irl_ps) : irl_id ? id_avail(irl_id) : rx_due(); }
int tc_ir_in(void) { if(irl_ps)return ps_get(irl_ps); if(irl_id)return id_get(irl_id); if (!rx_due()) return -1; n_rxb++; return s_rx[s_rx_h++ % sizeof s_rx]; }
void tc_ir_out(uint8_t b)
{
    if(irl_ps){ps_tx(irl_ps,b);return;}
    if(irl_id){id_tx(irl_id,b);return;}
    if (s_tx_n < sizeof s_tx) s_tx[s_tx_n++] = b;
    n_txb++;
    s_use_t = s_act_t = esp_timer_get_time();
}

/* ---- radio (Wi-Fi task / helper task) ---- */
static void on_recv(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    if (len < IRL_HDR || len > (int)sizeof(irl_frame_t) || ((const irl_frame_t *)data)->magic != IRL_MAGIC2) return;
    unsigned h = atomic_load(&s_qh), t = atomic_load(&s_qt);
    if (t - h >= IRL_RXQ) { n_qfull++; return; }   /* full: dropped (counted) */
    irl_item_t *it = &s_q[t % IRL_RXQ];
    memcpy(it->mac, info->src_addr, 6); it->len = (uint16_t)len; memcpy(&it->f, data, len);
    atomic_store(&s_qt, t + 1);
    if (s_emu) xTaskNotifyGive(s_emu);
}
void irl_strip_release(bool off);                 /* main.c: the screen's second strip (12 KB) gives way to the radio */
static volatile int64_t s_fail_t;                 /* when the radio last failed to start (tried again 5 s later) */
static void radio_task(void *arg)
{
    const int on = (int)(intptr_t)arg;
    if (on) {
        irl_strip_release(true);
        size_t f0 = heap_caps_get_free_size(MALLOC_CAP_INTERNAL), l0 = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
        g_wifi_lean = true;                          /* 6 Wi-Fi send buffers: enough for ESP-NOW frames */
        esp_err_t e = wifi_on();
        g_wifi_lean = false;
        if (e == ESP_OK) e = esp_wifi_set_channel(IRL_CH, WIFI_SECOND_CHAN_NONE);
        if (e == ESP_OK) s_me_ok = esp_wifi_get_mac(WIFI_IF_STA, s_me) == ESP_OK;
        if (e == ESP_OK) e = esp_now_init();
        if (e == ESP_OK) e = esp_now_register_recv_cb(on_recv);
        if (e == ESP_OK) { esp_now_peer_info_t p = { .channel = IRL_CH, .ifidx = WIFI_IF_STA }; memcpy(p.peer_addr, BCAST, 6); e = esp_now_add_peer(&p); }
        ESP_LOGI(TAG, "Infrared link: radio %s (internal RAM %u -> %u bytes free, largest %u -> %u; PSRAM free %u KB, largest %u KB)", e == ESP_OK ? "on" : esp_err_to_name(e),
                 (unsigned)f0, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)l0,
                 (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                 (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024), (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) / 1024));
        if (e != ESP_OK) { esp_now_deinit(); wifi_off(); irl_strip_release(false); s_fail_t = esp_timer_get_time(); atomic_store(&s_radio, 4); }
        else atomic_store(&s_radio, 2);
    } else {
        esp_now_deinit();
        wifi_off();
        irl_strip_release(false);
        ESP_LOGI(TAG, "Infrared link: radio off");
        atomic_store(&s_radio, 0);
    }
    vTaskDelete(NULL);
}
static void radio(bool on)
{
    int st = atomic_load(&s_radio);
    if (on ? st != 0 : st != 2) return;
    atomic_store(&s_radio, on ? 1 : 3);
    if (xTaskCreatePinnedToCore(radio_task, on ? "irlink-on" : "irlink-off", 4096, (void *)(intptr_t)on, 5, NULL, 0) != pdPASS)
        atomic_store(&s_radio, on ? 0 : 2);
}
static void peer_set(const uint8_t *mac)
{
    memcpy(s_peer, mac, 6); s_have_peer = true; s_peer_kind = 0; s_peer_seq_ok = false; s_nak = false; s_nak_t = 0;
    esp_now_peer_info_t p = { .channel = IRL_CH, .ifidx = WIFI_IF_STA }; memcpy(p.peer_addr, mac, 6);
    esp_now_add_peer(&p);
    esp_now_rate_config_t rc = { .phymode = WIFI_PHY_MODE_11G, .rate = WIFI_PHY_RATE_24M };
    esp_err_t e = esp_now_set_peer_rate_config(mac, &rc);
    ESP_LOGI(TAG, "Infrared link: partner %02x:%02x:%02x:%02x:%02x:%02x%s", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5],
             e == ESP_OK ? "" : " (rate not set)");
}

/* ---- game side ---- */
void irl_game_start(uint32_t mode_flag, uint32_t ctx_ptr, uint8_t kind, TaskHandle_t emu)
{
    if (!s_q) s_q = heap_caps_calloc(IRL_RXQ, sizeof(irl_item_t), MALLOC_CAP_SPIRAM);
    if (!s_hist) s_hist = heap_caps_calloc(IRL_HIST, sizeof(irl_frame_t), MALLOC_CAP_SPIRAM);
    if (!s_q || !s_hist) return;
    tc_ir_setup(mode_flag, ctx_ptr);
    plus_sent=false;
    s_game = true; s_kind = kind; s_peer_kind = 0; s_emu = emu;
    atomic_store(&s_qh, 0); atomic_store(&s_qt, 0);
    s_tx_n = 0; s_rx_h = s_rx_t = 0; s_run = 0; s_run_ns = 0;
    s_use_t = s_act_t = s_last_rx_t = 0; s_lk_on = false; s_have_peer = false; s_seq = 0; n_resync = 0; s_peer_seq_ok = false;
    s_ack = 0; s_nak = false; s_nak_t = 0; s_resend_t = 0; n_resent = n_giveup = n_dup = 0;
    s_mh = s_mt = 0; n_mk_in = n_mk_out = 0;
    n_txf = n_rxf = n_txb = n_rxb = n_wait = n_send_err = n_other = 0; t_wait = t_wait_max = 0;
    if (atomic_load(&s_radio) == 4) atomic_store(&s_radio, 0);
    ESP_LOGI(TAG, "Infrared link: ready for this game (%s %lx)", mode_flag ? "session byte" : "context", (unsigned long)(mode_flag ? mode_flag : ctx_ptr));
}
void irl_set_emu_task(TaskHandle_t emu) { s_emu = emu; }
void irl_set_gpio(bool on) { s_gpio = on; s_delay = on ? 5 : IRL_DELAY; }   /* (the Plus Color fails at 8 ms on the Mac) */
void irl_game_end(void)
{
    if (!s_game) { tc_ir_off(); return; }
    s_game = false; s_emu = NULL;
    tc_ir_off();
    for (int i = 0; i < 400 && (atomic_load(&s_radio) == 1 || atomic_load(&s_radio) == 3); i++) vTaskDelay(pdMS_TO_TICKS(10));
    if (atomic_load(&s_radio) == 2) { radio(false); for (int i = 0; i < 400 && atomic_load(&s_radio) == 3; i++) vTaskDelay(pdMS_TO_TICKS(10)); }
}
bool irl_radio_on(void) { int st = atomic_load(&s_radio); return s_game && (st == 1 || st == 2); }
uint8_t irl_peer_kind(void) { return s_game && s_have_peer ? s_peer_kind : 0; }
bool irl_busy(void) { return s_game && atomic_load(&s_radio) == 2 && s_lk_on; }
static void take_frames(int64_t now);
static int64_t s_ctl_t;
static void send_ctl(int64_t now)                 /* "I am missing frames after ack": while waiting, our own frames stop */
{
    if (!s_have_peer || now - s_ctl_t < 4000) return;
    s_ctl_t = now;
    irl_frame_t f; memset(&f, 0, IRL_HDR);
    f.magic = IRL_MAGIC2; f.seq = s_seq; f.kind = s_kind; f.lk = 4 | 2; f.ack = s_ack;
    esp_now_send(s_peer, (const uint8_t *)&f, IRL_HDR);
}
bool irl_hold(void)
{
    if (s_game && atomic_load(&s_radio) == 1) return true;   /* (2026-12-20) the radio is starting (~150 ms): the game waits, so
                                                              * its first bytes are not lost (first connection attempts failed) */
    if (!s_game || !s_lk_on) return false;
    int64_t now = esp_timer_get_time();
    if (atomic_load(&s_radio) == 2) { take_frames(now); if (s_nak) send_ctl(now); }   /* (the other board's progress, while we wait) */
    return now - s_last_rx_t < 500000 && (int32_t)(s_run + (uint32_t)s_off - s_peer_run) > IRL_SLACK;
}
void irl_wait(void)
{
    int64_t t0 = esp_timer_get_time();
    ulTaskNotifyTake(pdTRUE, 1);
    int64_t d = esp_timer_get_time() - t0;
    n_wait++; t_wait += d; if (d > t_wait_max) t_wait_max = d;
}
static esp_err_t s_send_e;                         /* last esp_now_send error (for the log) */
static void send_frame(void)
{
    irl_frame_t *f = &s_hist[s_seq % IRL_HIST];
    f->magic = IRL_MAGIC2; f->run = s_run; f->seq = s_seq; f->kind = s_kind; f->off = s_off;
    f->lk = (uint8_t)((s_lk_on ? 1 : 0) | (s_nak ? 2 : 0)); f->ack = s_ack;
    unsigned n = s_tx_n > IRL_MAXB ? IRL_MAXB : s_tx_n;
    if (s_gpio) n -= n % 5;                       /* (whole events) */
    f->n = (uint8_t)n; memcpy(f->d, s_tx, n);
    /* (2026-12-20) a send that fails (the driver's queue is full) keeps its bytes and its number for the next try: before,
     * the number was used up, the partner saw a gap, asked for it again and the re-sends filled the queue for good */
    const esp_err_t e = esp_now_send(s_have_peer ? s_peer : BCAST, (const uint8_t *)f, IRL_HDR + n);
    if (e != ESP_OK) { n_send_err++; s_send_e = e; return; }
    n_txf++;
    memmove(s_tx, s_tx + n, s_tx_n - n); s_tx_n -= n;
    s_hist_len[s_seq % IRL_HIST] = (uint16_t)(IRL_HDR + n); s_seq++;
    s_nak = false;
}
static void resend(uint16_t ack, int64_t now)      /* the partner misses our frames after ack */
{
    const uint16_t from = (uint16_t)(ack + 1);
    if (from == s_resend_from && now - s_resend_t < 8000) return;   /* sent again a moment ago: give them time to arrive */
    const uint16_t n = (uint16_t)(s_seq - from);
    if (!n || n > IRL_HIST) return;
    s_resend_from = from; s_resend_t = now;
    for (uint16_t k = 0; k < n; k++) {
        const uint16_t q = (uint16_t)(from + k);
        irl_frame_t *f = &s_hist[q % IRL_HIST];
        f->ack = s_ack; f->lk = (uint8_t)((f->lk & 1) | (s_nak ? 2 : 0));
        const esp_err_t e = esp_now_send(s_peer, (const uint8_t *)f, s_hist_len[q % IRL_HIST]);
        if (e != ESP_OK) { n_send_err++; s_send_e = e; break; }   /* (queue full: the rest next time) */
        n_resent++;
    }
}
static void take_frames(int64_t now)
{
    while (atomic_load(&s_qh) != atomic_load(&s_qt)) {
        unsigned h = atomic_load(&s_qh);
        const irl_item_t *it = &s_q[h % IRL_RXQ];
        if (s_have_peer && memcmp(it->mac, s_peer, 6)) n_other++;
        else if (!s_have_peer && !it->f.n && now - s_act_t > IRL_ACTIVE_US) n_other++;   /* (a partner: a board that sends bytes, or answers ours) */
        else if (it->f.lk & 4) {                   /* the partner waits for our frames after ack */
            if (s_have_peer && (it->f.lk & 2)) resend(it->f.ack, now);
        } else {
            if (!s_have_peer) peer_set(it->mac);
            n_rxf++;
            if (s_peer_seq_ok) {
                const int16_t d = (int16_t)(it->f.seq - (uint16_t)(s_peer_seq + 1));
                if (d < 0 && d > -1000) { n_dup++; atomic_store(&s_qh, h + 1); continue; }        /* a frame we already have */
                if (d > 0 && d < 1000) {                                                    /* one or more missing: wait for them */
                    if (!s_nak_t) s_nak_t = now;
                    if (now - s_nak_t < 300000) { s_nak = true; atomic_store(&s_qh, h + 1); continue; }
                    n_gap += (unsigned)d; n_giveup++;                                       /* not coming: go on without them */
                }
            }
            s_nak_t = 0;
            s_peer_seq = it->f.seq; s_peer_seq_ok = true; s_ack = it->f.seq;
            if (it->f.lk & 2) resend(it->f.ack, now);
            s_peer_run = it->f.run; s_last_rx_t = now;
            if (!s_lk_on) { s_lk_on = true; s_off = (int32_t)(it->f.run - s_run); }
            if ((it->f.lk & 1) && s_me_ok && memcmp(s_peer, s_me, 6) < 0 && s_off != -it->f.off) {   /* the partner keeps time */
                if (n_resync++ < 3) ESP_LOGI(TAG, "Infrared link: clock difference %ld -> %ld ms (the other board keeps time)", (long)s_off, (long)-it->f.off);
                s_off = -it->f.off;
            }
            if (it->f.n) { s_act_t = s_use_t = now; s_peer_kind = it->f.kind; }
            if (s_gpio) { if(it->f.n)plus_sent=true; mk_take(it->f.d, it->f.n, s_off); atomic_store(&s_qh, h + 1); continue; }
            const uint32_t due = it->f.run - (uint32_t)s_off + (uint32_t)s_delay;   /* the sender's ms in our time + the fixed delay */
            for (unsigned i = 0; i < it->f.n; i++) if (s_rx_t - s_rx_h < sizeof s_rx) { s_rx_st[s_rx_t % sizeof s_rx] = due; s_rx[s_rx_t++ % sizeof s_rx] = it->f.d[i]; }
        }
        atomic_store(&s_qh, h + 1);
    }
}
/* after each emulator chunk: ns of game time it ran; trig = the game's IR receiver is armed */
// Sample on the emulator task or while it is parked. Never take a local
// exchange away from the radio after a mark has been sent or received.
static bool plus_link_idle(void)
{
    return s_gpio && s_game && !s_lk_on && !plus_sent && !s_tx_n &&
        s_mh==s_mt && atomic_load(&s_qh)==atomic_load(&s_qt);
}
bool irl_plus_idle(bool armed)
{
    if(!armed)plus_sent=false;
    return armed && plus_link_idle();
}
bool irl_id_idle(void)
{
    return s_game && !s_gpio && !s_lk_on && !s_tx_n && s_rx_h==s_rx_t &&
        atomic_load(&s_qh)==atomic_load(&s_qt);
}
// Called only by the colour worker while no UI job is in progress.
// In particular, wait out the post-transfer radio shutdown timer.
bool irl_ps_sleep_ready(void)
{
    return !irl_id && !irl_ps && atomic_load(&s_radio)==0 && irl_id_idle() && !tc_ir_touched;
}
bool irl_plus_sleep_ready(void)
{
    return !irl_plus && atomic_load(&s_radio)==0 && !tc_ir_touched && plus_link_idle();
}
bool irl_plus_stopped(void)
{
    int r=atomic_load(&s_radio);
    return !s_game && (r==0 || r==4);
}
void irl_after_chunk(uint64_t ns, bool trig)
{
    if (!s_game) return;
    int64_t now = esp_timer_get_time();
    if (trig) s_use_t = now;
    const bool setup = tc_ir_touched; tc_ir_touched = 0;
    if (setup) s_use_t = now;                      /* (2026-12-20) the game set up its IR port (connection screen): radio now, before its first byte */
    int st = atomic_load(&s_radio);
    tc_ir_quiet = st == 2;                         /* (link session: IR status reads quiet, waiting loops retried soon) */
    if (st == 4 && now - s_fail_t > 5000000) { atomic_store(&s_radio, 0); st = 0; }
    if (st == 0 && s_use_t && now - s_use_t < 1000000) {
        ESP_LOGI(TAG, "Infrared link: the game %s - radio starting", trig ? "is listening for another toy" : setup ? "set up its infrared port" : "sent a byte");
        radio(true); return;                       /* (2026-12-20) bytes kept: irl_hold stops the game until the radio is on */
    }
    if (st == 1) return;
    if (st != 2) { n_lost_pre += s_tx_n; s_tx_n = 0; return; }           /* (not on yet: bytes lost, the game repeats them) */
    if (now - s_use_t > IRL_IDLE_US) { radio(false); s_lk_on = false; s_have_peer = false; return; }
    take_frames(now);
    if (s_lk_on && now - s_act_t > IRL_ACTIVE_US) s_lk_on = false;
    s_run_ns += ns;
    while (s_run_ns >= 1000000) {
        s_run_ns -= 1000000; s_run++;
        /* (2026-12-20) one frame per IRL_BATCH game ms: half the radio packets (each brings the Wi-Fi driver's code
         * into the shared code cache, which pushed the emulator's code out: ~31 cache stalls per guest cycle) */
        if ((s_lk_on || s_tx_n) && (s_run % IRL_BATCH == 0 || s_tx_n >= IRL_MAXB / 2)) send_frame();
    }
}
void irl_log(void)
{
    if (!s_game || atomic_load(&s_radio) != 2) return;
    if (!n_txf && !n_rxf && !n_txb) return;
    if (n_gap != n_gap0 || n_qfull != n_qfull0) ESP_LOGW(TAG, "Infrared link: FRAMES LOST: %lu never came (gave up %lu times), %lu dropped because the queue was full",
                                                      (unsigned long)(n_gap - n_gap0), (unsigned long)n_giveup, (unsigned long)(n_qfull - n_qfull0));
    if (n_resent || n_dup) ESP_LOGI(TAG, "Infrared link: frames sent again %lu, duplicates ignored %lu", (unsigned long)n_resent, (unsigned long)n_dup);
    n_resent = n_dup = 0;
    n_gap0 = n_gap; n_qfull0 = n_qfull;
    if (n_lost_pre || tc_ir_gated != n_gated0) ESP_LOGI(TAG, "Infrared link: bytes lost before the radio was on %lu, thrown away by the game's receiver (not listening) %lu",
                                              (unsigned long)n_lost_pre, (unsigned long)(tc_ir_gated - n_gated0));
    n_lost_pre = 0; n_gated0 = tc_ir_gated;
    if (s_gpio) { ESP_LOGI(TAG, "Infrared link: marks out %lu in %lu (late %lu)", (unsigned long)n_mk_out, (unsigned long)n_mk_in, (unsigned long)n_late); n_mk_out = n_mk_in = n_late = 0; }
    ESP_LOGI(TAG, "Infrared link: frames out %lu in %lu (others %lu, send errors %lu, last %s) | bytes out %lu in %lu | waited %lu times, %.1f ms, longest %.1f ms | %s, ahead %ld ms",
             (unsigned long)n_txf, (unsigned long)n_rxf, (unsigned long)n_other, (unsigned long)n_send_err, n_send_err ? esp_err_to_name(s_send_e) : "-", (unsigned long)n_txb, (unsigned long)n_rxb,
             (unsigned long)n_wait, t_wait / 1000.0, t_wait_max / 1000.0, s_lk_on ? "in step" : "idle", s_lk_on ? (long)(int32_t)(s_run + (uint32_t)s_off - s_peer_run) : 0L);
    n_txf = n_rxf = n_txb = n_rxb = n_wait = n_send_err = n_other = 0; t_wait = t_wait_max = 0;
}
