/* TamaNest classic devices: glue for the E0C6200 core (see classic_game.h).
 * The core (classic/epson6200.h) is Rurounik's native C E0C6200, written after azya52's BrickEmuPy hardware
 * model (CC0); TamaNest only drives it: time, buttons, buzzer, the LCD picture and saves. */
#include "classic_game.h"
#include "classic/epson6200.h"
#include "classic/classic_icons.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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

/* The 13 classics of step 1 (exact dumps by CRC-32, from Rurounik's ROM list). Tamaotch (motion sensor) and
 * Yasashii (touch buttons, lamps) come later. Shell colours are only a starting point (SHELL picks others). */
static const ClsInfo KNOWN[] = {
    { "P1",             "1997", 0x5c864cb1u, 12288, 1600000, CLS_TAMA_ALT, false, 168, 200, 232, CLS_CLK_24, CLS_ICO_TAMA },
    { "P1 JAPAN",       "1996", 0x15647a14u, 12288, 1600000, CLS_TAMA_ALT, false, 236, 184, 204, CLS_CLK_24, CLS_ICO_TAMA },
    { "P2",             "1997", 0x9f97539eu, 12288, 1600000, CLS_TAMA_ALT, false, 176, 220, 188, CLS_CLK_24, CLS_ICO_TAMA },
    { "ANGEL",          "1997", 0x87bcb59fu, 16384, 1060000, CLS_TAMA_ALT, true,  214, 200, 236, CLS_CLK_24, CLS_ICO_TAMA2 },
    { "MORINO",         "1997", 0x647ea772u, 16384, 1060000, CLS_TAMA_ALT, true,  190, 214, 160, CLS_CLK_24, CLS_ICO_MORINO },
    { "UMINO",          "1997", 0xbaae4199u, 16384, 1060000, CLS_TAMA,     true,  160, 206, 220, CLS_CLK_UMI, CLS_ICO_TAMA2 },
    { "GENJINTCHI",     "1997", 0xbbf6b4feu, 16384, 1060000, CLS_TAMA,     true,  222, 196, 160, CLS_CLK_12, CLS_ICO_TAMA2 },
    { "MOTHRA",         "1997", 0x85e4bee9u, 16384, 1060000, CLS_TAMA,     false, 232, 210, 150, CLS_CLK_12, CLS_ICO_TAMA2 },
    { "DIGIMON V1",     "1997", 0xbd56e590u, 16384, 1060000, CLS_DIGI,     false, 186, 190, 196, CLS_CLK_12, CLS_ICO_DIGI },
    { "DIGIMON V1 JP",  "1997", 0x08ffac1bu, 16384, 1060000, CLS_DIGI,     false, 186, 190, 196, CLS_CLK_12, CLS_ICO_DIGI },
    { "DIGIMON V2",     "1997", 0x19a9e54eu, 16384, 1060000, CLS_DIGI,     false, 186, 190, 196, CLS_CLK_12, CLS_ICO_DIGI },
    { "DIGIMON V3",     "1998", 0x3000cf30u, 16384, 1060000, CLS_DIGI,     false, 186, 190, 196, CLS_CLK_12, CLS_ICO_DIGI },
    { "DIGIMON V4",     "1998", 0x27df4fd6u, 16384, 1060000, CLS_DIGI,     false, 186, 190, 196, CLS_CLK_12, CLS_ICO_DIGI },
};
#define NKNOWN ((int)(sizeof KNOWN / sizeof KNOWN[0]))
int cls_known_count(void) { return NKNOWN; }
const ClsInfo *cls_known(int i) { return i >= 0 && i < NKNOWN ? &KNOWN[i] : NULL; }

uint32_t cls_crc32(const void *p, uint32_t n)
{
    const uint8_t *b = p;
    uint32_t c = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < n; i++) {
        c ^= b[i];
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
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

bool cls_open(const ClsInfo *ci, const uint8_t *rom)
{
    cls_close();
    s_c = CLS_ALLOC_FAST(sizeof *s_c);
    s_snap = CLS_ALLOC_BIG(sizeof *s_snap);
    if (!s_c || !s_snap) { cls_close(); return false; }
    s_ci = ci; s_rom = rom;
    cls_reset();
    return true;
}
void cls_close(void)
{
    CLS_FREE(s_sk_bg); s_sk_bg = NULL; s_sk_has_icons = false; s_keyed = false;
    CLS_FREE(s_c); s_c = NULL;
    CLS_FREE(s_snap); s_snap = NULL;
    s_ci = NULL; s_rom = NULL;
}
static void cls_rebase(void) { s_base = s_c->s.ticks; s_us = 0; s_hz = ep_hz(s_c); s_force = true; cls_clock_follow_reset(); }
void cls_reset(void)
{
    if (!s_c) return;
    ep_reset_profile(s_c, s_rom, s_ci->size, s_ci->osc3);
    cls_rebase();
}

static unsigned map_keys(uint8_t k)
{
    /* A B C -> the toy's K02 K01 K00; a "tap" toy's 4th input (K03) is A and C together */
    if (s_ci->tap && (k & 5) == 5) return 8;
    return (unsigned)(((k & 1) << 2) | (k & 2) | ((k & 4) >> 2));
}
void cls_run_us(uint32_t us, uint8_t keys, void (*tone)(uint64_t ns, unsigned hz))
{
    if (!s_c) return;
    ep_keys(s_c, map_keys(keys));
    s_us += us;
    const uint64_t target = s_base + ep_profile_wall_ticks(s_us, s_ci->osc3);
    while (s_c->s.ticks < target) {
        ep_step(s_c);
        unsigned hz = ep_hz(s_c);
        if (hz != s_hz) { s_hz = hz; if (tone) tone(ep_profile_ns(s_c->s.ticks - s_base, s_ci->osc3), hz); }
        if (s_c->s.illegal) break;
    }
}
uint64_t cls_time_ns(void) { return s_c ? ep_profile_ns(s_c->s.ticks - s_base, s_ci->osc3) : 0; }
unsigned cls_tone_hz(void) { return s_hz; }

/* ---- The game's own clock (see CLS_CLK_* in classic_game.h) ---- */
bool cls_clock_get(int *secs)
{
    if (!s_c || !s_ci || !s_ci->clk) return false;
    const uint8_t *r = s_c->s.ram;
    int h;
    const int o = s_ci->clk == CLS_CLK_UMI ? 0x011 : s_ci->clk == CLS_CLK_12 ? 0x01a : 0x010;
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
    if (!s_c || !s_ci || !s_ci->clk) return;
    secs %= 86400; if (secs < 0) secs += 86400;
    uint8_t *r = s_c->s.ram;
    const int h = secs / 3600, m = secs / 60 % 60, sec = secs % 60;
    const int o = s_ci->clk == CLS_CLK_UMI ? 0x011 : s_ci->clk == CLS_CLK_12 ? 0x01a : 0x010;
    r[o] = sec % 10; r[o + 1] = sec / 10; r[o + 2] = m % 10; r[o + 3] = m / 10;
    if (s_ci->clk == CLS_CLK_24) { r[o + 4] = h & 15; r[o + 5] = h >> 4; }
    else if (s_ci->clk == CLS_CLK_12) { const int h12 = h % 12 ? h % 12 : 12; r[o + 4] = h12; r[o + 5] = h >= 12; }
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
bool cls_screen_on(void) { return s_c && !(s_c->s.io[0x71] & 8); }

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
    case CLS_ICO_MORINO: return CLS_ICONS_MORINO;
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
bool cls_picture(uint16_t *pic)
{
    if (!s_c) return false;
    uint32_t rows[16]; uint8_t icons;
    if (s_ci->kind == CLS_DIGI) ep_frame_digimon(s_c, rows, &icons);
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
    if (!s_c || !s_snap || s_c->s.illegal) return false;
    *s_snap = s_c->s;
    return true;
}
bool cls_write_snapshot(const char *path)
{
    if (!s_snap || !s_ci) return false;
    char tmp[200];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return false;
    ClsHdr h = { CLS_MAGIC, 1, s_ci->crc, (uint32_t)sizeof(ep_state) };
    uint32_t crc = cls_crc32(s_snap, sizeof *s_snap);
    bool ok = fwrite(&h, sizeof h, 1, f) == 1 && fwrite(s_snap, sizeof *s_snap, 1, f) == 1 && fwrite(&crc, 4, 1, f) == 1;
    if (fclose(f) != 0) ok = false;
    if (!ok) { remove(tmp); return false; }
    remove(path);
    return rename(tmp, path) == 0;
}
bool cls_load(const char *path)
{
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
