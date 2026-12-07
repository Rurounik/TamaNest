/* TamaNest classic devices: glue for the E0C6200 core (see classic_game.h).
 * The core (classic/epson6200.h) is Rurounik's native C E0C6200, written after azya52's BrickEmuPy hardware
 * model (CC0); TamaNest only drives it: time, buttons, buzzer, the LCD picture and saves. */
#include "classic_game.h"
#include "classic/epson6200.h"
#include "classic/mini191x.h"
#include "classic/v3/v3cpu.h"
#include "classic/v3/v3lcd.inc"
#include "classic/t7/tn_6502_api.h"
#include "classic/t7/tn_t7_port.h"
/* (from classic/t7/t7.h; not included whole: its FLAG_* names would clash) */
uint16_t t7_rtc_sec_addr(void);
uint8_t t7_ram_read(uint16_t addr);
void t7_ram_write(uint16_t addr, uint8_t val);
#include "classic/classic_icons.h"
#include "classic/paramix_icons.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifdef CLS_HOST
#define CLS_ALLOC_FAST(n) calloc(1, n)
#define CLS_ALLOC_BIG(n)  calloc(1, n)
#define CLS_FREE(p)       free(p)
#else
#include "esp_heap_caps.h"
#include <unistd.h>
#define CLS_ALLOC_FAST(n) heap_caps_calloc(1, n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)
#define CLS_ALLOC_BIG(n)  heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM)
#define CLS_FREE(p)       heap_caps_free(p)
#endif

/* The classics (exact dumps by CRC-32, from Rurounik's ROM list). Shell colours are only a starting point
 * (SHELL picks others). */
static const ClsInfo KNOWN[] = {
    { "P1",             "1997", 0x5c864cb1u, 12288, 1600000, CLS_TAMA_ALT, false, 168, 200, 232, CLS_CLK_24, CLS_ICO_TAMA, 0 },
    { "P1 JAPAN",       "1996", 0x15647a14u, 12288, 1600000, CLS_TAMA_ALT, false, 236, 184, 204, CLS_CLK_24, CLS_ICO_TAMA, 0 },
    { "P2",             "1997", 0x9f97539eu, 12288, 1600000, CLS_TAMA_ALT, false, 176, 220, 188, CLS_CLK_24, CLS_ICO_TAMA, 0 },
    { "ANGEL",          "1997", 0x87bcb59fu, 16384, 1060000, CLS_TAMA_ALT, true,  214, 200, 236, CLS_CLK_24, CLS_ICO_TAMA2, 0 },
    { "MORINO",         "1998", 0x647ea772u, 16384, 1060000, CLS_TAMA_ALT, true,  190, 214, 160, CLS_CLK_24, CLS_ICO_MORINO, 0 },
    { "UMINO",          "1998", 0xbaae4199u, 16384, 1060000, CLS_TAMA,     true,  160, 206, 220, CLS_CLK_UMI, CLS_ICO_TAMA2, 0 },
    { "GENJINTCHI",     "1997", 0xbbf6b4feu, 16384, 1060000, CLS_TAMA,     true,  222, 196, 160, CLS_CLK_12, CLS_ICO_TAMA2, 0 },
    { "MOTHRA",         "1997", 0x85e4bee9u, 16384, 1060000, CLS_TAMA,     false, 232, 210, 150, CLS_CLK_12, CLS_ICO_TAMA2, 0 },
    { "DIGIMON V1",     "1997", 0xbd56e590u, 16384, 1060000, CLS_DIGI,     false, 186, 190, 196, CLS_CLK_12, CLS_ICO_DIGI, 0 },
    { "DIGIMON V1 JP",  "1997", 0x08ffac1bu, 16384, 1060000, CLS_DIGI,     false, 186, 190, 196, CLS_CLK_12, CLS_ICO_DIGI, 0 },
    { "DIGIMON V2",     "1997", 0x19a9e54eu, 16384, 1060000, CLS_DIGI,     false, 186, 190, 196, CLS_CLK_12, CLS_ICO_DIGI, 0 },
    { "DIGIMON V3",     "1998", 0x3000cf30u, 16384, 1060000, CLS_DIGI,     false, 186, 190, 196, CLS_CLK_12, CLS_ICO_DIGI, 0 },
    { "DIGIMON V4",     "1998", 0x27df4fd6u, 16384, 1060000, CLS_DIGI,     false, 186, 190, 196, CLS_CLK_12, CLS_ICO_DIGI, 0 },
    /* Tamaotch (1998, themed on actress Tamao Nakamura): its 4th menu item is a shake activity, read from a
     * vibration switch on K03 (CLS_MOT_OTCH) */
    { "TAMAOTCH",       "1998", 0xa491fb55u, 16384, 1060000, CLS_TAMA,     false, 240, 196, 178, CLS_CLK_OTCH, CLS_ICO_OTCH, CLS_MOT_OTCH },
    /* Yasashii (1998, "kind" Tamagotchi): six buttons with lamps that light when the pet wants something, plus
     * Select / Cancel; no LCD icons (CLS_YAS) */
    { "YASASHII",       "1998", 0x0549477au, 16384, 1060000, CLS_YAS,      false, 236, 206, 110, CLS_CLK_12, CLS_ICO_TAMA, 0 },
    /* (2026-12-07) GPL191X toys: Rurounik's mini191x.c core (after BrickEmuPy's GPL191X model, CC0); osc3 = the
     * oscillator. No icons, clocks not mapped yet. */
    { "MINI 2017",      "2017", 0x00200c10u, 262144, 1500000, CLS_MINI,     false, 240, 190, 210, CLS_CLK_MINI, CLS_ICO_TAMA, 0 },
    { "D-TECTOR",       "2002", 0x09ff669fu, 262144, 2400000, CLS_DTECT,    false, 150, 170, 200, CLS_CLK_NONE, CLS_ICO_TAMA, CLS_MOT_DTECT },
    /* Connection v3 (US/EU dump): Paramix Studio's V3 core */
    { "CONNECTION V3",  "2005", 0x301f0e87u, 524288, 4000000, CLS_V3,       false, 120, 200, 230, CLS_CLK_V3,   CLS_ICO_TAMA, 0 },
    /* Tamagotchi Friends (768 KB) and Tama-Go (640 KB): Paramix Studio's T7 core */
    { "FRIENDS",        "2014", 0xe9b7ab38u, 786432, 3030300, CLS_T7,       false, 246, 186, 210, CLS_CLK_T7,   CLS_ICO_TAMA, 0 },
    { "TAMA-GO",        "2016", 0x57401bedu, 655360, 3030300, CLS_T7,       false, 150, 214, 236, CLS_CLK_T7,   CLS_ICO_TAMA, 0 },
};
#define NKNOWN ((int)(sizeof KNOWN / sizeof KNOWN[0]))
int cls_known_count(void) { return NKNOWN; }
const ClsInfo *cls_known(int i) { return i >= 0 && i < NKNOWN ? &KNOWN[i] : NULL; }

uint32_t cls_crc32_add(uint32_t crc, const void *p, uint32_t n)
{
    const uint8_t *b = p;
    uint32_t c = ~crc;
    for (uint32_t i = 0; i < n; i++) {
        c ^= b[i];
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}
uint32_t cls_crc32(const void *p, uint32_t n) { return cls_crc32_add(0, p, n); }
bool cls_known_size(uint32_t size)
{
    for (int i = 0; i < NKNOWN; i++) if (KNOWN[i].size == size) return true;
    return false;
}
const ClsInfo *cls_identify(uint32_t crc, uint32_t size)
{
    for (int i = 0; i < NKNOWN; i++) if (KNOWN[i].crc == crc && KNOWN[i].size == size) return &KNOWN[i];
    return NULL;
}

static ep_cpu *s_c;                 /* internal RAM: touched by every instruction */
static ep_state *s_snap;            /* PSRAM: copy for saving while the game runs */
static const ClsInfo *s_ci;
static const uint8_t *s_rom;
static uint64_t s_base, s_us;       /* ticks at the start, game microseconds run since */
static unsigned s_hz;
static uint32_t s_rows[16]; static uint8_t s_icons; static bool s_force = true;
static uint16_t *s_sk_bg;                       /* PSRAM: the player's screen picture (NULL = plain) */
static uint16_t s_sk_icons[8][16]; static bool s_sk_has_icons, s_keyed;
/* GPL191X toys (CLS_MINI, CLS_DTECT): the core keeps its state itself (mini191x.c, ~1 KB); s_g = one is open */
static bool s_g;
static uint8_t *s_gsnap;                        /* PSRAM: copy for saving */
static uint8_t s_gkeys;
static bool gpl(const ClsInfo *ci) { return ci && (ci->kind == CLS_MINI || ci->kind == CLS_DTECT); }
/* Connection v3 (CLS_V3): the core keeps its state itself (v3cpu.c, ~3 KB incl. its 1 KB EEPROM) */
static bool s_v3;
static uint8_t *s_vsnap;                        /* PSRAM: copy for saving */
/* Tama-Go / Friends (CLS_T7): the core keeps its state itself (classic/t7); a save = its state + the toy's EEPROM
 * (16 pages of 256 bytes, kept in RAM by Rurounik's adapter) */
static bool s_t7;
static uint8_t *s_tsnap;                        /* PSRAM: copy for saving */
static uint32_t s_tcore;                        /* the core's state size (the EEPROM follows it) */
static uint64_t s_tcyc;                         /* T7 cycles run since cls_rebase */
#define T7_SAVE_SIZE (s_tcore + TN_T7_EE_BYTES)
/* start the core (ee = the toy's EEPROM from a save, NULL = fresh); the order is Rurounik's (classic_6502.inc) */
static bool t7_start(const uint8_t *ee)
{
    t7_release();
    tn_t7_bind(s_rom, s_ci->size);
    if (ee) tn_t7_ee_import(ee);
    t7_snd_set_mode(0);
    if (!t7_init()) { t7_release(); return false; }
    if (t7_is_friends() != (s_ci->size == 786432)) { t7_release(); return false; }
    t7_figure_set(0); t7_ir_bridge_enable(0); t7_snd_capture(0);
    t7_snd_config(s_ci->osc3, 32000); t7_snd_set_mode(1);
    return true;
}

static void cls_rebase(void);
bool cls_open(const ClsInfo *ci, const uint8_t *rom)
{
    cls_close();
    if (ci->kind == CLS_V3) {
        s_vsnap = CLS_ALLOC_BIG(v3_state_size());
        if (!s_vsnap) return false;
        s_ci = ci; s_rom = rom; s_v3 = true;
        v3_init(rom, ci->size);                 /* (a fresh EEPROM; a save brings its own) */
        cls_rebase();
        return true;
    }
    if (ci->kind == CLS_T7) {
        s_ci = ci; s_rom = rom;
        if (!t7_start(NULL)) { s_ci = NULL; s_rom = NULL; return false; }
        s_tcore = t7_serialize_state(NULL, 0);
        s_tsnap = CLS_ALLOC_BIG(T7_SAVE_SIZE);
        if (!s_tsnap) { t7_release(); tn_t7_bind(NULL, 0); s_ci = NULL; s_rom = NULL; return false; }
        s_t7 = true;
        cls_rebase();
        return true;
    }
    if (gpl(ci)) {
        s_gsnap = CLS_ALLOC_BIG(mini_state_size());
        if (!s_gsnap) return false;
        s_ci = ci; s_rom = rom; s_g = true;
        cls_reset();
        if (!s_g) { cls_close(); return false; }   /* (the core refused the ROM) */
        return true;
    }
    s_c = CLS_ALLOC_FAST(sizeof *s_c);
    s_snap = CLS_ALLOC_BIG(sizeof *s_snap);
    if (!s_c || !s_snap) { cls_close(); return false; }
    s_ci = ci; s_rom = rom;
    cls_reset();
    return true;
}
static uint16_t *s_pad_art; static uint8_t *s_pad_a;   /* PSRAM: the player's buttons.png (12 cells of 64x64) */
void cls_close(void)
{
    CLS_FREE(s_sk_bg); s_sk_bg = NULL; s_sk_has_icons = false; s_keyed = false;
    CLS_FREE(s_pad_art); s_pad_art = NULL; CLS_FREE(s_pad_a); s_pad_a = NULL;
    CLS_FREE(s_c); s_c = NULL;
    CLS_FREE(s_snap); s_snap = NULL;
    CLS_FREE(s_gsnap); s_gsnap = NULL; s_g = false;
    CLS_FREE(s_vsnap); s_vsnap = NULL; s_v3 = false;
    if (s_t7) { t7_snd_set_mode(0); t7_release(); tn_t7_bind(NULL, 0); }
    CLS_FREE(s_tsnap); s_tsnap = NULL; s_t7 = false;
    s_ci = NULL; s_rom = NULL;
}
/* (motion, see cls_shake) */
static uint8_t s_sh_left, s_sh_phase;      /* pulses still to send; 1 = waiting to switch on, 2 = on */
static uint64_t s_sh_next, s_sh_until;     /* (ticks) next pulse may start / give the pulse up */
static uint8_t s_keys_prev;
static void cls_rebase(void)
{
    s_base = s_g || s_v3 || s_t7 ? 0 : s_c->s.ticks; s_us = 0; s_tcyc = 0;
    s_hz = s_t7 ? t7_snd_tone_hz(NULL) : s_v3 ? v3_tone_hz() : s_g ? mini_tone() : ep_hz(s_c);
    s_force = true; s_sh_left = 0; s_keys_prev = 0; s_gkeys = 0; cls_clock_follow_reset();
}
void cls_reset(void)
{
    if (s_v3) { v3_reset(); cls_rebase(); return; }   /* (its EEPROM stays, like the real toy's) */
    if (s_t7) {                                       /* restart with the EEPROM kept, like the real toy's */
        static uint8_t ee[TN_T7_EE_BYTES];
        t7_eeprom_flush(); tn_t7_ee_export(ee);
        if (!t7_start(ee)) { s_t7 = false; return; }
        cls_rebase();
        return;
    }
    if (s_g) {
        s_g = s_ci->kind == CLS_DTECT ? dt_init(s_rom, s_ci->size) : mini_init(s_rom, s_ci->size);
        if (s_g) cls_rebase();
        return;
    }
    if (!s_c) return;
    ep_reset_profile(s_c, s_rom, s_ci->size, s_ci->osc3);
    cls_rebase();
}

/* ---- Motion: Tamaotch (2026-12-07, Mac tests tools/classic/shake.c). Its shake activity (menu item 4, mode
 * byte 0x120/0x121 = 0x0e) asks a few questions, then waits (state byte 0x1a0 = 8) for the toy to be shaken.
 * The toy has a vibration switch on K03; the game reads it in a sampling loop (ROM 0x8f7..0x8fd, X = 0xf40,
 * Y = 0x149) that counts a switch that closes and opens again within a few samples - a held K03 does nothing.
 * As Rurounik found, a pulse is delivered exactly there: K03 on at one visit of 0x8f8, off at the next. The
 * game needs 2-3 such pulses within ~0.15 s (a real switch rattles several times per shake), so one shake =
 * a burst of SHAKE_PULSES pulses SHAKE_GAP_MS apart. */
#define SHAKE_PULSES 3
#define SHAKE_GAP_MS 40
static bool otch_mode(const ep_state *s) { return (s->ram[0x120] | (s->ram[0x121] << 4)) == 0x0e; }
static bool otch_listen(const ep_state *s) { return otch_mode(s) && s->ram[0x1a0] == 8; }
bool cls_motion_wanted(void) { return s_c && s_ci && s_ci->motion == CLS_MOT_OTCH && otch_mode(&s_c->s); }
bool cls_motion_listening(void) { return s_c && s_ci && s_ci->motion == CLS_MOT_OTCH && otch_listen(&s_c->s); }
void cls_shake(void)
{
    if (!cls_motion_listening() || s_sh_left) return;
    s_sh_left = SHAKE_PULSES; s_sh_phase = 1;
    s_sh_next = s_c->s.ticks;
    s_sh_until = s_c->s.ticks + ep_profile_wall_ticks(180000, s_ci->osc3);
}
/* ---- Yasashii's lamp buttons (2026-12-07). Inputs from BrickEmuPy's TamagotchiYasashii.brick (as Rurounik
 * mapped them): food K13, smile K12, heart K11, duck K10, bulb K03, scale K02, Select K01, Cancel K00. The six lamps
 * are the core's P0 P1 P2 R2 R1 R0 outputs, active low, in the same order as the buttons. TamaNest: the buttons are
 * tapped on the screen or picked with an A cursor (main.c); B = Select, C = Cancel. */
static const uint8_t PAD_K[6] = { 0x80, 0x40, 0x20, 0x10, 0x08, 0x04 };
static volatile uint8_t s_pad; static volatile int s_cursor = -1;
int cls_pad_count(void) { return s_ci && s_ci->kind == CLS_YAS ? 6 : 0; }
static volatile uint8_t s_lamps;
void cls_set_pad(uint8_t down, int cursor) { s_pad = down; s_cursor = cursor; }
void cls_pad_state(uint8_t *lamps, uint8_t *held, int *cursor) { *lamps = s_lamps; *held = s_pad; *cursor = s_cursor; }
void cls_set_pad_art(const uint16_t *rgb, const uint8_t *alpha)
{
    CLS_FREE(s_pad_art); s_pad_art = NULL; CLS_FREE(s_pad_a); s_pad_a = NULL;
    if (rgb && alpha && (s_pad_art = CLS_ALLOC_BIG(12 * 64 * 64 * 2)) && (s_pad_a = CLS_ALLOC_BIG(12 * 64 * 64))) {
        memcpy(s_pad_art, rgb, 12 * 64 * 64 * 2); memcpy(s_pad_a, alpha, 12 * 64 * 64);
    } else { CLS_FREE(s_pad_art); s_pad_art = NULL; }
}
static unsigned map_keys(uint8_t k)
{
    if (s_ci->kind == CLS_YAS) {                  /* A is the cursor (main.c); B Select, C Cancel, plus the buttons */
        unsigned v = ((k & 2) ? 2u : 0u) | ((k & 4) ? 1u : 0u);
        const uint8_t pad = s_pad;
        for (int i = 0; i < 6; i++) if (pad & (1u << i)) v |= PAD_K[i];
        return v;
    }
    if (s_ci->motion == CLS_MOT_OTCH && (k & 5) == 5) return 0;   /* A and C together = a shake (cls_run_us) */
    /* A B C -> the toy's K02 K01 K00; a "tap" toy's 4th input (K03) is A and C together */
    if (s_ci->tap && (k & 5) == 5) return 8;
    return (unsigned)(((k & 1) << 2) | (k & 2) | ((k & 4) >> 2));
}
/* GPL191X: the core counts time in ticks of 1/1024 oscillator cycle. Run in pieces of GPL_PIECE_US so buzzer
 * changes get a time to within that. */
#define GPL_PIECE_US 125
static uint64_t gpl_ticks(uint64_t us)          /* game microseconds -> core ticks */
{
    const uint64_t per_s = (uint64_t)s_ci->osc3 * 1024u;
    return us / 1000000u * per_s + us % 1000000u * per_s / 1000000u;
}
static uint8_t s_gx;                             /* D-Tector: step / light sensor / trigger bits (cls_extra) */
void cls_extra(uint8_t bits) { s_gx = bits & 0x38; }
static void gpl_run_us(uint32_t us, uint8_t keys, void (*tone)(uint64_t ns, unsigned hz))
{
    /* A B C -> the toy's three keys (bits 0..2, as in Rurounik's adapter; Mini: B = select), D-Tector extras 3..5 */
    const uint8_t kk = (uint8_t)((keys & 7) | s_gx);
    if (kk != s_gkeys) { s_gkeys = kk; mini_keys(kk); }
    while (us) {
        const uint32_t n = us > GPL_PIECE_US ? GPL_PIECE_US : us;
        const uint64_t a = gpl_ticks(s_us), b = gpl_ticks(s_us + n);
        s_us += n; us -= n;
        if (!mini_run((uint32_t)(b - a))) { s_g = false; return; }   /* (an opcode the core does not know: stop) */
        const unsigned hz = mini_tone();
        if (hz != s_hz) { s_hz = hz; if (tone) tone(s_us * 1000u, hz); }
    }
}
/* Connection v3: ticks of 1/128 cycle at 4 MHz = 512 per microsecond; same pieces as GPL191X for the buzzer */
static void v3_run_us(uint32_t us, uint8_t keys, void (*tone)(uint64_t ns, unsigned hz))
{
    if ((keys & 7) != s_gkeys) { s_gkeys = keys & 7; v3_set_keys(s_gkeys); }   /* bit 0 left (A), 1 middle, 2 right */
    while (us) {
        const uint32_t n = us > GPL_PIECE_US ? GPL_PIECE_US : us;
        s_us += n; us -= n;
        (void)v3_run((uint64_t)n * (V3_CLOCK / 1000000u * V3_TICKS));   /* (the core carries its own overrun on) */
        const unsigned hz = v3_tone_hz();
        if (hz != s_hz) { s_hz = hz; if (tone) tone(s_us * 1000u, hz); }
    }
}
/* Tama-Go / Friends: cycles at osc3 (3.03 MHz), in the same pieces for the buzzer; t7_step_cycles may run a little
 * over, which is carried on (s_tcyc counts what really ran) */
static void t7_run_us(uint32_t us, uint8_t keys, void (*tone)(uint64_t ns, unsigned hz))
{
    if ((keys & 7) != s_gkeys) { s_gkeys = keys & 7; t7_set_buttons(s_gkeys); }   /* bit 0 A, 1 B, 2 C */
    while (us) {
        const uint32_t n = us > GPL_PIECE_US ? GPL_PIECE_US : us;
        s_us += n; us -= n;
        const uint64_t want = s_us * s_ci->osc3 / 1000000u;
        if (want > s_tcyc) {
            const uint32_t did = t7_step_cycles((uint32_t)(want - s_tcyc));
            if (!did) { s_t7 = false; return; }
            s_tcyc += did;
        }
        const unsigned hz = t7_snd_tone_hz(NULL);
        if (hz != s_hz) { s_hz = hz; if (tone) tone(s_us * 1000u, hz); }
    }
}
void cls_run_us(uint32_t us, uint8_t keys, void (*tone)(uint64_t ns, unsigned hz))
{
    if (s_t7) { t7_run_us(us, keys, tone); return; }
    if (s_v3) { v3_run_us(us, keys, tone); return; }
    if (s_g) { gpl_run_us(us, keys, tone); return; }
    if (!s_c) return;
    const unsigned base = map_keys(keys);
    if (s_ci->motion == CLS_MOT_OTCH) {
        if ((keys & 5) == 5 && (s_keys_prev & 5) != 5) cls_shake();
        else if (base) s_sh_left = 0;                               /* a button press ends a shake */
    }
    s_keys_prev = keys;
    ep_keys(s_c, base | (s_sh_left && s_sh_phase == 2 ? 8 : 0));
    s_us += us;
    const uint64_t target = s_base + ep_profile_wall_ticks(s_us, s_ci->osc3);
    while (s_c->s.ticks < target) {
        if (s_sh_left) {
            ep_state *st = &s_c->s;
            if (!otch_listen(st) || st->ticks >= s_sh_until) { s_sh_left = 0; ep_keys(s_c, base); }
            else if (st->ticks >= s_sh_next && st->pc == 0x08f8 && st->x == 0xf40 && st->y == 0x149) {
                if (s_sh_phase == 1) { ep_keys(s_c, base | 8); s_sh_phase = 2; }
                else {
                    ep_keys(s_c, base);
                    s_sh_phase = 1;
                    if (--s_sh_left) {
                        s_sh_next = st->ticks + ep_profile_wall_ticks(SHAKE_GAP_MS * 1000, s_ci->osc3);
                        s_sh_until = s_sh_next + ep_profile_wall_ticks(180000, s_ci->osc3);
                    }
                }
            }
        }
        ep_step(s_c);
        unsigned hz = ep_hz(s_c);
        if (hz != s_hz) { s_hz = hz; if (tone) tone(ep_profile_ns(s_c->s.ticks - s_base, s_ci->osc3), hz); }
        if (s_c->s.illegal) break;
    }
}
uint64_t cls_time_ns(void) { return s_g || s_v3 || s_t7 ? s_us * 1000u : s_c ? ep_profile_ns(s_c->s.ticks - s_base, s_ci->osc3) : 0; }
unsigned cls_tone_hz(void) { return s_hz; }

/* ---- The game's own clock (see CLS_CLK_* in classic_game.h) ---- */
/* GPL191X clocks: the core has no RAM access of its own, so read / change its saved state (RAM is the last
 * 0x340 bytes of it, guest addresses 0x40..0x37f) */
static uint8_t s_gst[1024];
#define GPL_RAM(a) s_gst[mini_state_size() - 0x340 + (a) - 0x40]
static bool gpl_clock_get(int *secs)
{
    if (mini_state_size() > sizeof s_gst) return false;
    mini_save(s_gst);
    const int hs = GPL_RAM(0x97), m = GPL_RAM(0x98), h = GPL_RAM(0x99);
    if (hs > 119 || m > 59 || h > 23) return false;
    *secs = h * 3600 + m * 60 + hs / 2;
    return true;
}
static void gpl_clock_set(int secs)
{
    if (mini_state_size() > sizeof s_gst) return;
    mini_save(s_gst);
    GPL_RAM(0x97) = (uint8_t)(secs % 60 * 2); GPL_RAM(0x98) = (uint8_t)(secs / 60 % 60); GPL_RAM(0x99) = (uint8_t)(secs / 3600);
    mini_load(s_gst, mini_state_size());
    s_force = true;
}
/* Connection V3 (found by mameise, Paramix V3Emu): seconds 0x81 (ones) 0x82 (tens), minutes 0x83 0x84, hour 0x85
 * (1..12, 0 = never set: the clock stands until it is set once in the game), 0x86 PM, day 0x13D (ones) 0x13E (tens),
 * month 0x13F (1..12) */
static int s_ck_mo, s_ck_day;
void cls_clock_date(int month, int day) { s_ck_mo = month; s_ck_day = day; }
#define V3R(a) v3_ram()[(a) - 0x40]
static bool v3_clock_get(int *secs)
{
    const int s1 = V3R(0x81), s10 = V3R(0x82), m1 = V3R(0x83), m10 = V3R(0x84), h12 = V3R(0x85), pm = V3R(0x86);
    if (s1 > 9 || s10 > 5 || m1 > 9 || m10 > 5 || h12 < 1 || h12 > 12 || pm > 1) return false;
    *secs = (h12 % 12 + 12 * pm) * 3600 + (m10 * 10 + m1) * 60 + s10 * 10 + s1;
    return true;
}
static void v3_clock_set(int secs)
{
    const int h = secs / 3600, m = secs / 60 % 60, sec = secs % 60;
    V3R(0x81) = (uint8_t)(sec % 10); V3R(0x82) = (uint8_t)(sec / 10); V3R(0x83) = (uint8_t)(m % 10); V3R(0x84) = (uint8_t)(m / 10);
    V3R(0x85) = (uint8_t)(h % 12 ? h % 12 : 12); V3R(0x86) = (uint8_t)(h >= 12);
    if (s_ck_mo >= 1 && s_ck_mo <= 12 && s_ck_day >= 1 && s_ck_day <= 31) {
        V3R(0x13D) = (uint8_t)(s_ck_day % 10); V3R(0x13E) = (uint8_t)(s_ck_day / 10); V3R(0x13F) = (uint8_t)s_ck_mo;
    }
    s_force = true;
}
#define T7_H 0x0306
#define T7_M 0x0307
#define T7_D 0x0305
#define T7_MO 0x0304
static bool t7_clock_get(int *secs)
{
    const int h = t7_ram_read(T7_H), m = t7_ram_read(T7_M), sec = t7_ram_read(t7_rtc_sec_addr());
    if (h > 23 || m > 59 || sec > 59) return false;   /* (hour 255: the game asks for the time) */
    *secs = h * 3600 + m * 60 + sec;
    return true;
}
static void t7_clock_set(int secs)
{
    t7_ram_write(T7_H, (uint8_t)(secs / 3600)); t7_ram_write(T7_M, (uint8_t)(secs / 60 % 60));
    t7_ram_write(t7_rtc_sec_addr(), (uint8_t)(secs % 60));
    if (s_ck_mo >= 1 && s_ck_mo <= 12 && s_ck_day >= 1 && s_ck_day <= 31) {
        t7_ram_write(T7_MO, (uint8_t)s_ck_mo); t7_ram_write(T7_D, (uint8_t)s_ck_day);
    }
    s_force = true;
}
bool cls_clock_get(int *secs)
{
    if (s_t7) return s_ci->clk == CLS_CLK_T7 && t7_clock_get(secs);
    if (s_v3) return s_ci->clk == CLS_CLK_V3 && v3_clock_get(secs);
    if (s_g) return s_ci->clk == CLS_CLK_MINI && gpl_clock_get(secs);
    if (!s_c || !s_ci || !s_ci->clk) return false;
    const uint8_t *r = s_c->s.ram;
    int h;
    const int o = s_ci->clk == CLS_CLK_OTCH ? 0x102 : s_ci->clk == CLS_CLK_UMI ? 0x011 : s_ci->clk == CLS_CLK_12 ? 0x01a : 0x010;
    const int s1 = r[o] & 15, s10 = r[o + 1] & 15, m1 = r[o + 2] & 15, m10 = r[o + 3] & 15;
    if (s1 > 9 || s10 > 5 || m1 > 9 || m10 > 5) return false;
    const int a = r[o + 4] & 15, b = r[o + 5] & 15;
    if (s_ci->clk == CLS_CLK_24) {
        if (b > 1) return false;                         /* (2 = not set yet) */
        h = a + 16 * b;
        if (h > 23) return false;
    } else if (s_ci->clk == CLS_CLK_12) {
        if (a < 1 || a > 12 || b > 1) return false;
        h = a % 12 + 12 * b;
    } else if (s_ci->clk == CLS_CLK_OTCH) {
        if (a > 9 || (b & 6) || a + 10 * (b & 1) > 11) return false;
        h = a + 10 * (b & 1) + ((b & 8) ? 12 : 0);
    } else {
        const int h12 = a + 10 * b, c = r[o + 6] & 15, d = r[o + 7] & 15, pm = r[0x010] & 15;
        if (a > 9 || b > 1 || c > 9 || d > 2 || pm > 1) return false;
        h = c + 10 * d;
        if (h > 23 || h12 < 1 || h12 > 12 || h12 % 12 != h % 12 || pm != (h >= 12)) return false;
    }
    *secs = h * 3600 + (m10 * 10 + m1) * 60 + s10 * 10 + s1;
    return true;
}
void cls_clock_set(int secs)
{
    secs %= 86400; if (secs < 0) secs += 86400;
    if (s_t7) { if (s_ci->clk == CLS_CLK_T7) t7_clock_set(secs); return; }
    if (s_v3) { if (s_ci->clk == CLS_CLK_V3) v3_clock_set(secs); return; }
    if (s_g) { if (s_ci->clk == CLS_CLK_MINI) gpl_clock_set(secs); return; }
    if (!s_c || !s_ci || !s_ci->clk) return;
    uint8_t *r = s_c->s.ram;
    const int h = secs / 3600, m = secs / 60 % 60, sec = secs % 60;
    const int o = s_ci->clk == CLS_CLK_OTCH ? 0x102 : s_ci->clk == CLS_CLK_UMI ? 0x011 : s_ci->clk == CLS_CLK_12 ? 0x01a : 0x010;
    r[o] = sec % 10; r[o + 1] = sec / 10; r[o + 2] = m % 10; r[o + 3] = m / 10;
    if (s_ci->clk == CLS_CLK_24) { r[o + 4] = h & 15; r[o + 5] = h >> 4; }
    else if (s_ci->clk == CLS_CLK_12) { const int h12 = h % 12 ? h % 12 : 12; r[o + 4] = h12; r[o + 5] = h >= 12; }
    else if (s_ci->clk == CLS_CLK_OTCH) { r[o + 4] = h % 12 % 10; r[o + 5] = (h % 12 >= 10) | (h >= 12 ? 8 : 0); }
    else {
        const int h12 = h % 12 ? h % 12 : 12;
        r[0x010] = h >= 12; r[o + 4] = h12 % 10; r[o + 5] = h12 / 10; r[o + 6] = h % 10; r[o + 7] = h / 10;
    }
}
static int s_ck_prev = -1, s_ck_run;
static uint64_t s_ck_t;
static bool s_ck_synced, s_ck_jumped;
void cls_clock_follow_reset(void) { s_ck_prev = -1; s_ck_run = 0; s_ck_synced = s_ck_jumped = false; }
static int day_diff(int a, int b) { int d = (a - b) % 86400; if (d > 43200) d -= 86400; if (d < -43200) d += 86400; return d; }
bool cls_clock_follow(int board, int *was)
{
    int g;
    const uint64_t t = cls_time_ns();
    if (s_t7 && s_ci->clk == CLS_CLK_T7) {
        /* Tama-Go / Friends ask for the time with hour 255 (setup after a fresh start); as Paramix's T7Emu, fill in
         * the board's date and time once it was seen twice, so the player only confirms it (the game takes the time
         * only once the hour changed, so midnight could not be entered otherwise) */
        static int asked;
        if (t7_ram_read(T7_H) == 255) {
            if (board >= 0 && ++asked == 2) { t7_clock_set(board); if (was) *was = 0; s_ck_prev = -1; s_ck_run = 0; return true; }
            return false;
        }
        asked = 0;
    }
    if (!cls_clock_get(&g)) { s_ck_prev = -1; s_ck_run = 0; return false; }
    if (s_ck_prev >= 0) {
        const int el = (int)((t - s_ck_t + 500000000ULL) / 1000000000ULL);   /* game seconds since the last look */
        const int d = day_diff(g, s_ck_prev + el);
        if (d > 2 || d < -2) s_ck_jumped = true;                             /* the game changed its own clock */
        s_ck_run = g != s_ck_prev ? s_ck_run + 1 : 0;                       /* standing still: being set */
    }
    s_ck_prev = g; s_ck_t = t;
    if ((s_ck_synced && !s_ck_jumped) || s_ck_run < 2 || board < 0) return false;
    s_ck_synced = true; s_ck_jumped = false;
    const int d = day_diff(board, g);
    if (d >= -1 && d <= 1) return false;
    cls_clock_set(board);
    if (was) *was = g;
    s_ck_prev = board % 86400;
    return true;
}
static bool v3_screen_on(void) { int m; v3_vram(&m); return m != 0; }
bool cls_screen_on(void) { return s_t7 ? true : s_v3 ? v3_screen_on() : s_g ? dt_lcd_on() : s_c && !(s_c->s.io[0x71] & 8); }

/* ---- The picture: the toy's LCD drawn on the 128x128 game screen. 32x16 dots at a 4 px pitch (3x3 dot,
 * 1 px gap) in the middle (y 32..95), four icons above and four below (16x16, our own art). Dots and icons
 * that are off show faintly, like an LCD. */
#define RGB565(r, g, b) (uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3))
#define PAPER RGB565(196, 204, 182)
#define GHOST RGB565(188, 196, 174)
#define INK   RGB565(34, 38, 40)
static void fill(uint16_t *pic, int x, int y, int w, int h, uint16_t c)
{
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) pic[j * 128 + i] = c;
}
void cls_force_picture(void) { s_force = true; }
static uint16_t mix565(uint16_t a, uint16_t b, int wa, int wt)   /* (a * wa + b * (wt - wa)) / wt per channel */
{
    int r = ((a >> 11) * wa + (b >> 11) * (wt - wa)) / wt;
    int g = (((a >> 5) & 63) * wa + ((b >> 5) & 63) * (wt - wa)) / wt;
    int bl = ((a & 31) * wa + (b & 31) * (wt - wa)) / wt;
    return (uint16_t)(r << 11 | g << 5 | bl);
}
void cls_set_keyed(bool on) { s_keyed = on; s_force = true; }
static bool s_sk_icons_off;                     /* (developer builds: show the built-in icons instead of the skin's) */
void cls_skin_icons_off(bool off) { s_sk_icons_off = off; s_force = true; }
bool cls_skin_icons_have(void) { return s_sk_has_icons; }
const uint16_t (*cls_icon_art(void))[16]
{
    if (s_sk_has_icons && !s_sk_icons_off) return (const uint16_t (*)[16])s_sk_icons;
    switch (s_ci ? s_ci->icons : CLS_ICO_TAMA) {   /* each toy lights its icons in its own order (bug report 2026-12-07: Umino) */
    case CLS_ICO_DIGI:   return CLS_ICONS_DIGI;
    case CLS_ICO_TAMA2:  return CLS_ICONS_TAMA2;
    case CLS_ICO_MORINO: return CLS_ICONS_MORINO; case CLS_ICO_OTCH: return CLS_ICONS_TAMAOTCH;
    default:             return CLS_ICONS_TAMA;
    }
}
void cls_set_skin(const uint16_t *bg, const uint8_t *alpha, const uint16_t (*icons)[16])
{
    CLS_FREE(s_sk_bg); s_sk_bg = NULL;
    if (bg && (s_sk_bg = CLS_ALLOC_BIG(128 * 128 * 2)))
        for (int i = 0; i < 128 * 128; i++) s_sk_bg[i] = alpha && alpha[i] < 255 ? mix565(bg[i], PAPER, alpha[i], 255) : bg[i];
    s_sk_has_icons = icons != NULL;
    if (icons) memcpy(s_sk_icons, icons, sizeof s_sk_icons);
    s_force = true;
}
/* Yasashii's buttons as 64x64 sprites for the panel's full resolution (owner 2026-12-07: smoother, and outside the
 * LCD picture - main.c draws them in the shell border). Built-in look: a round face (r 25.5) with a rim (to 28.5)
 * and our own picture, its 16x16 pixels enlarged 3x with Scale3x and softened at the edges; a lit lamp turns the
 * face red, a held button is a little darker, the A cursor is a dark ring (28.5..32). Or the player's buttons.png. */
static inline float clampf(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static void icon36(const uint16_t ic[16], uint8_t out36[36 * 36])
{
    static uint8_t *big;                               /* (PSRAM, kept: 4.6 KB is too much for the display task's stack) */
    if (!big && !(big = CLS_ALLOC_BIG(48 * 48 * 2))) { memset(out36, 0, 36 * 36); return; }
    uint8_t *out = big + 48 * 48;
#define B(x, y) ((x) >= 0 && (x) < 16 && (y) >= 0 && (y) < 16 && (ic[(y)] & (0x8000 >> (x))) ? 1 : 0)
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            const int A = B(x - 1, y - 1), Bb = B(x, y - 1), C = B(x + 1, y - 1), D = B(x - 1, y), E = B(x, y), F = B(x + 1, y);
            const int G = B(x - 1, y + 1), H = B(x, y + 1), I = B(x + 1, y + 1);
            int e[9];
            for (int k = 0; k < 9; k++) e[k] = E;
            if (Bb != H && D != F) {                   /* Scale3x */
                e[0] = D == Bb ? D : E;
                e[1] = (D == Bb && E != C) || (Bb == F && E != A) ? Bb : E;
                e[2] = Bb == F ? F : E;
                e[3] = (D == Bb && E != G) || (D == H && E != A) ? D : E;
                e[5] = (Bb == F && E != I) || (H == F && E != C) ? F : E;
                e[6] = D == H ? D : E;
                e[7] = (D == H && E != I) || (H == F && E != G) ? H : E;
                e[8] = H == F ? F : E;
            }
            for (int k = 0; k < 9; k++) big[(y * 3 + k / 3) * 48 + x * 3 + k % 3] = (uint8_t)e[k];
        }
#undef B
    for (int y = 0; y < 48; y++)                       /* soften: centre counts 4, neighbours 1 */
        for (int x = 0; x < 48; x++) {
            int sum = 0;
            for (int j = -1; j <= 1; j++)
                for (int i = -1; i <= 1; i++) {
                    const int u = x + i, v = y + j;
                    if (u >= 0 && u < 48 && v >= 0 && v < 48) sum += big[v * 48 + u] * (i == 0 && j == 0 ? 4 : 1);
                }
            out[y * 48 + x] = (uint8_t)(sum * 255 / 12);
        }
    for (int y = 0; y < 36; y++)                       /* 48 -> 36 (bilinear) so it sits inside the face */
        for (int x = 0; x < 36; x++) {
            const float u = (x + 0.5f) * 48 / 36 - 0.5f, v = (y + 0.5f) * 48 / 36 - 0.5f;
            const int u0 = (int)u, v0 = (int)v, u1 = u0 < 47 ? u0 + 1 : 47, v1 = v0 < 47 ? v0 + 1 : 47;
            const float fu = u - u0, fv = v - v0;
            const float t = out[v0 * 48 + u0] * (1 - fu) * (1 - fv) + out[v0 * 48 + u1] * fu * (1 - fv)
                          + out[v1 * 48 + u0] * (1 - fu) * fv + out[v1 * 48 + u1] * fu * fv;
            out36[y * 36 + x] = (uint8_t)(t + 0.5f);
        }
}
static uint16_t mixf(uint16_t a, uint16_t b, float t)   /* t of a over b */
{
    const int w = (int)(t * 256 + 0.5f);
    return mix565(a, b, w, 256);
}
void cls_pad_sprite(int k, bool lit, bool held, bool cur, uint16_t *rgb, uint8_t *alpha)
{
    static uint8_t icon[36 * 36]; static int icon_k = -1, ox = 14, oy = 14;
    if (!s_pad_art && icon_k != k) {
        icon36(CLS_ICONS_YASASHII[k], icon); icon_k = k;
        int x0 = 16, x1 = -1, y0 = 16, y1 = -1;        /* centre the drawn part, not the 16x16 cell (owner 2026-12-07) */
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++)
                if (CLS_ICONS_YASASHII[k][y] & (0x8000 >> x)) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
        ox = x1 < 0 ? 14 : 14 + (int)lroundf((16 - (x0 + x1 + 1)) * 36.0f / 32.0f);
        oy = y1 < 0 ? 14 : 14 + (int)lroundf((16 - (y0 + y1 + 1)) * 36.0f / 32.0f);
    }
    const uint16_t RING = RGB565(40, 44, 52);
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
            const float dx = x - 31.5f, dy = y - 31.5f, d = sqrtf(dx * dx + dy * dy);
            uint16_t c = RING; float a = 0;
            if (s_pad_art) {                           /* the player's picture: cells by row (unlit / lit), column */
                const int i = (((k / 3) * 2 + lit) * 64 + y) * 192 + (k % 3) * 64 + x;
                const float pa = s_pad_a[i] / 255.0f;
                if (pa > 0) { c = s_pad_art[i]; a = pa; }
            } else {
                const float rim = clampf(28.5f - d), face = clampf(25.5f - d);
                if (rim > 0) { c = RGB565(150, 124, 40); a = rim; }
                if (face > 0) {
                    const int t = y < 6 ? 0 : y > 57 ? 51 : y - 6;              /* 0..51 top to bottom */
                    uint16_t f = lit ? mix565(RGB565(255, 160, 150), RGB565(232, 72, 72), 51 - t, 51)
                                     : mix565(RGB565(214, 202, 172), RGB565(172, 160, 132), 51 - t, 51);
                    const int ix = x - ox, iy = y - oy;
                    if (ix >= 0 && ix < 36 && iy >= 0 && iy < 36 && icon[iy * 36 + ix])
                        f = mix565(lit ? RGB565(110, 30, 30) : RGB565(72, 64, 52), f, icon[iy * 36 + ix], 255);
                    c = mixf(f, c, face);
                }
            }
            if (held) c = mix565(RGB565(0, 0, 0), c, 1, 6);
            if (cur) {                                 /* the A cursor: a dark ring on top, 28.5..32 */
                const float rc = clampf(32.0f - d) * clampf(d - 27.5f);
                if (rc > 0) { c = a > 0 ? mixf(RING, c, rc) : RING; a = rc + a * (1 - rc); }
            }
            rgb[y * 64 + x] = c; alpha[y * 64 + x] = (uint8_t)(clampf(a) * 255 + 0.5f);
        }
}
/* GPL191X picture: a plain dot matrix, centred. Mini 2017 16x16 at a 7 px pitch (6x6 dots), D-Tector 30x32 at
 * 4 px (3x3), like the E0C6200 toys. Same three looks: keyed, the player's picture, plain. */
static uint8_t s_gpix[960];
static bool gpl_picture(uint16_t *pic)
{
    uint8_t px[960];
    const bool dt = s_ci->kind == CLS_DTECT;
    const int w = dt ? 30 : 16, h = dt ? 32 : 16, pitch = dt ? 4 : 7, dot = pitch - 1;
    const int ox = (128 - (w * pitch - 1)) / 2, oy = (128 - (h * pitch - 1)) / 2;
    if (dt) dt_display(px); else mini_display(px);
    if (!s_force && !memcmp(px, s_gpix, (size_t)(w * h))) return false;
    s_force = false; memcpy(s_gpix, px, (size_t)(w * h));
    if (s_keyed) for (int i = 0; i < 128 * 128; i++) pic[i] = CLS_KEY_BG;
    else if (s_sk_bg) memcpy(pic, s_sk_bg, 128 * 128 * 2);
    else for (int i = 0; i < 128 * 128; i++) pic[i] = PAPER;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const bool on = px[y * w + x] != 0;
            for (int j = 0; j < dot; j++)
                for (int i = 0; i < dot; i++) {
                    uint16_t *q = &pic[(oy + y * pitch + j) * 128 + ox + x * pitch + i];
                    *q = on ? INK : s_keyed ? CLS_KEY_GH : s_sk_bg ? mix565(INK, *q, 3, 64) : GHOST;
                }
        }
    return true;
}
/* mameise's 20x20 icons (Paramix Studio, GPL-3.0; classic/paramix_icons.h), five above and five below the picture,
 * spread over the 128 px like Paramix's icon_x(). Level v: 3 = full ink, 1..2 = lighter shades, 0 = off (faint). */
#define PX_IX(k) (((k) % 5) * 128 / 5 + 2)
static void px_icon(uint16_t *pic, const uint32_t *art, int ox, int oy, int v)
{
    for (int y = 0; y < 20; y++) {
        if (oy + y < 0 || oy + y > 127 || !art[y]) continue;
        for (int x = 0; x < 20; x++)
            if (art[y] & (0x80000u >> x)) {
                uint16_t *q = &pic[(oy + y) * 128 + ox + x];
                *q = v == 3 ? INK : v ? mix565(INK, s_keyed ? PAPER : *q, v * 21, 64)
                   : s_keyed ? CLS_KEY_GH : s_sk_bg ? mix565(INK, *q, 3, 64) : GHOST;
            }
    }
}
/* Connection v3 picture: 32x30 dots at a 3 px pitch (2x2 dots) in the middle (x 16..110, y 19..107), five icons
 * above and five below (mameise's 20x20 icons, CLS_PX_V3), lit by the LCD segments the face of BrickEmuPy names
 * (byte, bit; as Paramix Studio's V3Emu). With a screen picture (keyed) the icons are drawn as ink / off-segment keys. */
static const uint8_t V3_SEG[10][2] = { { 0, 7 }, { 1, 0 }, { 1, 1 }, { 1, 2 }, { 1, 3 }, { 6, 3 }, { 6, 2 }, { 6, 1 }, { 6, 0 }, { 5, 7 } };
static uint8_t s_vpix[30 * 32 / 8 + 2]; static int s_vmode = -1;
static bool v3_picture(uint16_t *pic)
{
    int mode; const uint8_t *v = v3_vram(&mode);
    uint8_t bits[sizeof s_vpix];
    memset(bits, 0, sizeof bits);
    for (int y = 0; y < 30; y++)
        for (int x = 0; x < 32; x++) {
            const int k = V3_LCD[y][x];
            if (mode == 2 || (mode == 1 && ((v[k >> 3] >> (k & 7)) & 1))) bits[(y * 32 + x) >> 3] |= (uint8_t)(1u << (x & 7));
        }
    uint16_t ic = 0;
    for (int i = 0; i < 10; i++) if (mode == 2 || (mode == 1 && ((v[V3_SEG[i][0]] >> V3_SEG[i][1]) & 1))) ic |= (uint16_t)(1u << i);
    bits[sizeof bits - 2] = (uint8_t)ic; bits[sizeof bits - 1] = (uint8_t)(ic >> 8);
    if (!s_force && mode == s_vmode && !memcmp(bits, s_vpix, sizeof bits)) return false;
    s_force = false; s_vmode = mode; memcpy(s_vpix, bits, sizeof bits);
    if (s_keyed) for (int i = 0; i < 128 * 128; i++) pic[i] = CLS_KEY_BG;
    else if (s_sk_bg) memcpy(pic, s_sk_bg, 128 * 128 * 2);
    else for (int i = 0; i < 128 * 128; i++) pic[i] = PAPER;
    for (int y = 0; y < 30; y++)
        for (int x = 0; x < 32; x++) {
            const bool on = (bits[(y * 32 + x) >> 3] >> (x & 7)) & 1;
            for (int j = 0; j < 2; j++)
                for (int i = 0; i < 2; i++) {
                    uint16_t *q = &pic[(19 + y * 3 + j) * 128 + 16 + x * 3 + i];
                    *q = on ? INK : s_keyed ? CLS_KEY_GH : s_sk_bg ? mix565(INK, *q, 3, 64) : GHOST;
                }
        }
    for (int k = 0; k < 10; k++) px_icon(pic, CLS_PX_V3[k], PX_IX(k), k < 5 ? -2 : 109, (ic >> k) & 1 ? 3 : 0);
    return true;
}
/* Tama-Go / Friends picture: 48x31 dots in four shades as 2x2 game pixels (96x62) in the middle (x 16..111,
 * y 33..94), five icons above and five below like the v3 (mameise's icons: CLS_PX_TAMAGO / _FRIENDS, in the T7
 * core's icon order). Shade 0 = off (faint), 1..3 = light grey .. full ink. */
static uint8_t s_tpix[48 * 31 + 10];
static bool t7_picture(uint16_t *pic)
{
    uint8_t cur[sizeof s_tpix];
    t7_get_display(cur); t7_get_icons(cur + 48 * 31);
    for (unsigned i = 0; i < sizeof cur; i++) cur[i] &= 3;
    if (!s_force && !memcmp(cur, s_tpix, sizeof cur)) return false;
    s_force = false; memcpy(s_tpix, cur, sizeof cur);
    if (s_keyed) for (int i = 0; i < 128 * 128; i++) pic[i] = CLS_KEY_BG;
    else if (s_sk_bg) memcpy(pic, s_sk_bg, 128 * 128 * 2);
    else for (int i = 0; i < 128 * 128; i++) pic[i] = PAPER;
    for (int y = 0; y < 31; y++)
        for (int x = 0; x < 48; x++) {
            const int v = cur[y * 48 + x];
            for (int j = 0; j < 2; j++)
                for (int i = 0; i < 2; i++) {
                    uint16_t *q = &pic[(33 + y * 2 + j) * 128 + 16 + x * 2 + i];
                    *q = v == 3 ? INK : v ? mix565(INK, s_keyed ? PAPER : *q, v * 21, 64)
                       : s_keyed ? CLS_KEY_GH : s_sk_bg ? mix565(INK, *q, 3, 64) : GHOST;
                }
        }
    const uint32_t (*art)[20] = s_ci->size == 786432 ? CLS_PX_FRIENDS : CLS_PX_TAMAGO;
    for (int k = 0; k < 10; k++) px_icon(pic, art[k], PX_IX(k), k < 5 ? 6 : 101, cur[48 * 31 + k]);
    return true;
}
bool cls_picture(uint16_t *pic)
{
    if (s_t7) return t7_picture(pic);
    if (s_v3) return v3_picture(pic);
    if (s_g) return gpl_picture(pic);
    if (!s_c) return false;
    uint32_t rows[16]; uint8_t icons;
    if (s_ci->kind == CLS_YAS) { uint8_t l; ep_frame_yas(s_c, rows, &l); icons = (uint8_t)((l ^ 0x3f) & 0x3f); }   /* lamps */
    else if (s_ci->kind == CLS_DIGI) ep_frame_digimon(s_c, rows, &icons);
    else ep_frame(s_c, s_ci->kind == CLS_TAMA_ALT, rows, &icons);
    if (!s_force && icons == s_icons && !memcmp(rows, s_rows, sizeof rows)) return false;
    s_force = false; memcpy(s_rows, rows, sizeof rows); s_icons = icons;
    if (s_keyed) {                              /* the caller fills in its full-resolution picture */
        for (int i = 0; i < 128 * 128; i++) pic[i] = CLS_KEY_BG;
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 32; x++)
                fill(pic, x * 4, 32 + y * 4, 3, 3, (rows[y] >> x) & 1 ? INK : CLS_KEY_GH);
    } else if (s_sk_bg) {                       /* the player's picture: dots that are off darken it a little */
        memcpy(pic, s_sk_bg, 128 * 128 * 2);
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 32; x++)
                for (int j = 0; j < 3; j++)
                    for (int i = 0; i < 3; i++) {
                        uint16_t *q = &pic[(32 + y * 4 + j) * 128 + x * 4 + i];
                        *q = (rows[y] >> x) & 1 ? INK : mix565(INK, *q, 3, 64);
                    }
    } else {
        for (int i = 0; i < 128 * 128; i++) pic[i] = PAPER;
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 32; x++)
                fill(pic, x * 4, 32 + y * 4, 3, 3, (rows[y] >> x) & 1 ? INK : GHOST);
    }
    if (s_ci->kind == CLS_YAS) { s_lamps = icons; return true; }   /* (no LCD icons; the buttons are drawn by main.c) */
    const uint16_t (*art)[16] = cls_icon_art();
    for (int k = 0; k < 8; k++) {
        int ox = (k & 3) * 32 + 8, oy = k < 4 ? 8 : 104;
        const bool on = (icons >> k) & 1;
        if (s_keyed) { fill(pic, ox, oy, 16, 16, on ? CLS_KEY_ION : CLS_KEY_IOFF); continue; }   /* the caller draws the icon */
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++)
                if (art[k][y] & (0x8000 >> x)) {
                    uint16_t *q = &pic[(oy + y) * 128 + ox + x];
                    *q = on ? INK : s_keyed ? CLS_KEY_GH : s_sk_bg ? mix565(INK, *q, 3, 64) : GHOST;
                }
    }
    return true;
}

/* ---- Saves: "TNC1", version, ROM CRC-32, state size, the core's state, CRC-32 of the state. Written to a .tmp
 * file first, then renamed, so a power cut never leaves half a save. */
typedef struct { uint32_t magic, version, rom_crc, size; } ClsHdr;
#define CLS_MAGIC 0x31434E54u   /* "TNC1" */
bool cls_snapshot(void)
{
    if (s_g) { if (!s_gsnap) return false; mini_save(s_gsnap); return true; }
    if (s_v3) { if (!s_vsnap) return false; v3_state_save(s_vsnap); return true; }
    if (s_t7) {
        if (!s_tsnap) return false;
        t7_eeprom_flush();
        if (t7_serialize_state(s_tsnap, s_tcore) != s_tcore) return false;
        tn_t7_ee_export(s_tsnap + s_tcore);
        return true;
    }
    if (!s_c || !s_snap || s_c->s.illegal) return false;
    *s_snap = s_c->s;
    return true;
}
bool cls_write_snapshot(const char *path)
{
    if (!s_ci) return false;
    const bool g = gpl(s_ci), v = s_ci->kind == CLS_V3, t = s_ci->kind == CLS_T7;
    const void *data = t ? (const void *)s_tsnap : v ? (const void *)s_vsnap : g ? (const void *)s_gsnap : (const void *)s_snap;
    const uint32_t size = t ? T7_SAVE_SIZE : v ? v3_state_size() : g ? mini_state_size() : (uint32_t)sizeof(ep_state);
    if (!data) return false;
    char tmp[200];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return false;
    ClsHdr h = { CLS_MAGIC, 1, s_ci->crc, size };
    uint32_t crc = cls_crc32(data, size);
    bool ok = fwrite(&h, sizeof h, 1, f) == 1 && fwrite(data, size, 1, f) == 1 && fwrite(&crc, 4, 1, f) == 1;
    if (fclose(f) != 0) ok = false;
    if (!ok) { remove(tmp); return false; }
    remove(path);
    return rename(tmp, path) == 0;
}
static bool gpl_load(const char *path)
{
    if (!s_gsnap) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    ClsHdr h; uint32_t crc = 0;
    const uint32_t size = mini_state_size();
    bool ok = fread(&h, sizeof h, 1, f) == 1 && h.magic == CLS_MAGIC && h.version == 1 && h.rom_crc == s_ci->crc
              && h.size == size && fread(s_gsnap, size, 1, f) == 1 && fread(&crc, 4, 1, f) == 1
              && crc == cls_crc32(s_gsnap, size);
    fclose(f);
    if (!ok || !mini_load(s_gsnap, size)) return false;   /* (mini_load checks the state itself too) */
    mini_keys(0);
    cls_rebase();
    return true;
}
static bool v3_load(const char *path)
{
    if (!s_vsnap) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    ClsHdr h; uint32_t crc = 0;
    const uint32_t size = v3_state_size();
    bool ok = fread(&h, sizeof h, 1, f) == 1 && h.magic == CLS_MAGIC && h.version == 1 && h.rom_crc == s_ci->crc
              && h.size == size && fread(s_vsnap, size, 1, f) == 1 && fread(&crc, 4, 1, f) == 1
              && crc == cls_crc32(s_vsnap, size);
    fclose(f);
    if (!ok || !v3_state_load(s_vsnap, size)) return false;
    s_gkeys = 0; v3_set_keys(0);
    cls_rebase();
    return true;
}
static bool t7_load(const char *path)
{
    if (!s_tsnap) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    ClsHdr h; uint32_t crc = 0;
    const uint32_t size = T7_SAVE_SIZE;
    bool ok = fread(&h, sizeof h, 1, f) == 1 && h.magic == CLS_MAGIC && h.version == 1 && h.rom_crc == s_ci->crc
              && h.size == size && fread(s_tsnap, size, 1, f) == 1 && fread(&crc, 4, 1, f) == 1
              && crc == cls_crc32(s_tsnap, size);
    fclose(f);
    if (!ok) return false;
    /* the EEPROM goes in before the core starts (it reads it at start), then the state */
    if (!t7_start(s_tsnap + s_tcore) || !t7_deserialize_state(s_tsnap, s_tcore)) {
        t7_start(NULL);                                   /* (back to a fresh toy rather than a half-loaded one) */
        cls_rebase();
        return false;
    }
    s_gkeys = 0; t7_set_buttons(0);
    cls_rebase();
    return true;
}
bool cls_load(const char *path)
{
    if (s_t7) return t7_load(path);
    if (s_v3) return v3_load(path);
    if (s_g) return gpl_load(path);
    if (!s_c || !s_snap) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    ClsHdr h; uint32_t crc = 0;
    bool ok = fread(&h, sizeof h, 1, f) == 1 && h.magic == CLS_MAGIC && h.version == 1 && h.rom_crc == s_ci->crc
              && h.size == sizeof(ep_state) && fread(s_snap, sizeof *s_snap, 1, f) == 1 && fread(&crc, 4, 1, f) == 1
              && crc == cls_crc32(s_snap, sizeof *s_snap) && s_snap->pc < 0x2000 && !s_snap->illegal;
    fclose(f);
    if (!ok) return false;
    s_c->s = *s_snap;
    ep_keys(s_c, 0);
    cls_rebase();
    return true;
}
