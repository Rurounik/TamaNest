/* Nest ON external storage, catalog and network adapter. The core has no SD, NVS or display driver dependency. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "nest.h"
#include "t18_game.h"
#define T18_LINK 1
#define mp_r map
#include "nest_gifts.h"
#undef mp_r
u32 nest_link_read(u32 pc,u32 op,const u32 *r,u32 b){
    return op==T18_BYE_OP?t18_gift_page(pc,op,r,b):t18_gift_read(pc,op,r,b);
}
static const char *TAG = "TamaNest";

#define SAV_MAGIC 0x53383154u        /* "T18S" */
#define SAV_VER 1u
#define SEC 0x1000u

tg18_t *nest_live;
#define T nest_live
static bool s_state_own;              /* T was allocated here (not the caller's memory) */
static const uint8_t *s_orig[128];    /* the ROM's blocks as given (NULL = erased) */
static uint8_t *s_cow[128];           /* written blocks (PSRAM copies) */
static uint16_t *s_pic;               /* last finished picture */
static volatile bool s_pic_new;
static bool s_pic_delivered;          /* false on every capture or ownership change */
static volatile bool s_clock_set;
static bool s_written;
static uint32_t s_rom_fp;             /* fingerprint of the ROM's first block (saves belong to one ROM) */
static uint8_t *s_snap; static uint32_t s_snap_len;
static uint32_t s_cow_fail;           /* (2026-12-18) flash writes lost: no PSRAM for the block copy */
uint32_t t18g_cow_fails(void) { return s_cow_fail; }
static uint8_t *cow(uint32_t b)
{
    if (s_cow[b]) return s_cow[b];
    uint8_t *p = heap_caps_malloc(0x10000, MALLOC_CAP_SPIRAM);
    if (!p) { if (!s_cow_fail++) ESP_LOGE(TAG, "T18: no PSRAM for a flash block the game writes (PSRAM free %u KB)", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024)); return NULL; }
    if (s_orig[b]) memcpy(p, s_orig[b], 0x10000); else memset(p, 0xFF, 0x10000);
    s_cow[b] = p; t18_fblk[b] = p;
    return p;
}
uint8_t t18_flash_rd(uint32_t a) { a &= 0x7FFFFF; const uint8_t *b = t18_fblk[a >> 16]; return b ? b[a & 0xFFFF] : 0xFF; }
void t18_flash_prog(uint32_t a, uint8_t v) { a &= 0x7FFFFF; uint8_t *p = cow(a >> 16); if (p) p[a & 0xFFFF] &= v; nest_cache_clear(); s_written = true; }
/* Program only the writable overlay. Reserve every bank before modifying
 * data. A ROM bank that is absent reads back as erased flash. */
bool nest_program(u32 dst,u32 src,u32 bytes)
{
    if(!bytes||bytes>65536||dst-CART>8388608-bytes||
       (src-CART>8388608-bytes&&src-NR>T18_SRAM_SIZE-bytes)||
       dst-src<bytes||src-dst<bytes)return false;
    u32 offset=dst-CART;
    if(!cow(offset>>16)||!cow((offset+bytes-1)>>16))return false;
    for(u32 left=bytes;left;){
        u32 count=65536-(offset&65535);
        if(count>left)count=left;
        if(src-CART<8388608&&count>65536-(src&65535))count=65536-(src&65535);
        const u8 *s=map(src,count);
        u8 *d=s_cow[offset>>16]+(offset&65535);
        if(s)for(u32 i=0;i<count;i++)d[i]&=s[i];
        left-=count;offset+=count;src+=count;
    }
    nest_cache_clear();s_written=true;
    return true;
}
void t18_flash_erase(uint32_t a, uint32_t size)
{
    a &= 0x7FFFFF;
    if (size>0x800000u-a) return;
    for (uint32_t o = 0; o < size;) {
        uint32_t x = a + o, n = 0x10000u - (x&0xffffu);
        if(n>size-o)n=size-o;
        o+=n;
        uint8_t *p = cow(x >> 16); if (p) memset(p + (x & 0xFFFF), 0xFF, n);
    }
    nest_cache_clear();s_written = true;
}

void t18g_ram_copy(uint8_t *dst) { memcpy(dst, t18_sram, T18_SRAM_SIZE); }
/* Away from home (2026-12-06, the owner's On Magic snapshots): the game's icon menu calls the outing (store, park, ...)
 * from icon 5 and the Tama Hotel from icon 6; while one runs, its return address sits in the dispatcher's frame on
 * the stack. The dispatcher is found in the ROM by its code (literal loads / calls / branches masked), so On Magic,
 * Fairy and Wondergarden all work. Return addresses = start + 0x23 (outing) / + 0x59 (hotel), Thumb (+1 included). */
static const uint16_t AWAY_V[] = {0x4b00, 0x701c, 0x4b00, 0x701c, 0x2352, 0x4a00, 0x5cd3, 0x2b01, 0xd000, 0x4b00, 0x0000, 0x0000, 0x2800, 0xd100, 0x4b00, 0x0000, 0x0000, 0x0023, 0x2800, 0xd100, 0x4b00, 0x781b, 0x4a00, 0x7013, 0xe000, 0x4b00, 0x701c, 0x4b00, 0x701c, 0x2352, 0x4a00, 0x5cd3, 0x2b01, 0xd100, 0xe000, 0x4b00, 0x0000, 0x0000, 0x2800, 0xd000, 0xe000, 0x4b00, 0x0000, 0x0000, 0x2800, 0xd000, 0x4b00, 0x701c, 0x4b00, 0x701c, 0x4b00, 0x0000, 0x0000};
static const uint16_t AWAY_M[] = {0xff00, 0xffff, 0xff00, 0xffff, 0xffff, 0xff00, 0xffff, 0xffff, 0xff00, 0xff00, 0x0000, 0x0000, 0xffff, 0xff00, 0xff00, 0x0000, 0x0000, 0xffff, 0xffff, 0xff00, 0xff00, 0xffff, 0xff00, 0xffff, 0xf800, 0xff00, 0xffff, 0xff00, 0xffff, 0xffff, 0xff00, 0xffff, 0xffff, 0xff00, 0xf800, 0xff00, 0x0000, 0x0000, 0xffff, 0xff00, 0xf800, 0xff00, 0x0000, 0x0000, 0xffff, 0xff00, 0xff00, 0xffff, 0xff00, 0xffff, 0xff00, 0x0000, 0x0000};
static uint32_t s_away_ret[3];
static uint32_t s_home_byte;                     /* RAM byte that is 1 while the home room is on screen, 0 = not found */
static uint16_t fhw(const uint8_t *const blk[128], uint32_t a)
{
    const uint8_t *b = blk[a >> 16];
    return b ? (uint16_t)(b[a & 0xFFFF] | b[(a & 0xFFFF) + 1] << 8) : 0xFFFF;
}
static void find_away(const uint8_t *const blk[128])
{
    s_away_ret[0] = s_away_ret[1] = s_away_ret[2] = 0; s_home_byte = 0;
    const int n = (int)(sizeof AWAY_V / sizeof AWAY_V[0]);
    for (uint32_t a = 0x100000; a < 0x200000; a += 2) {
        if ((fhw(blk, a) & AWAY_M[0]) != AWAY_V[0]) continue;
        int k = 1;
        while (k < n && (fhw(blk, a + 2u * (uint32_t)k) & AWAY_M[k]) == AWAY_V[k]) k++;
        if (k < n) continue;
        s_away_ret[0] = 0x20000000u + a + 0x23; s_away_ret[1] = 0x20000000u + a + 0x59;
        /* CONNECTION (4th icon, the game's case 3; the owner's snapshots in its menu, "TAMAGOTCHI DOWNLOAD APP" and
         * "PLEASE PLACE YOUR DEVICES..." all sit in the call at case-5 start - 0x32): "ldr r3; bl; movs r3,r4;
         * cmp r0,#0; bne; ldr r3; ldrb r3,[r3]" - its return is 0x2d before the outing case (all three On ROMs) */
        uint32_t c = a - 0x34;
        if ((fhw(blk, c) & 0xff00) == 0x4b00 && (fhw(blk, c + 2) & 0xf800) == 0xf000 && fhw(blk, c + 6) == 0x0023
            && fhw(blk, c + 8) == 0x2800 && fhw(blk, c + 10) == 0xd101 && fhw(blk, c + 14) == 0x781b)
            s_away_ret[2] = 0x20000000u + a - 0x2d;
        /* The home-room byte (2026-12-06): the outing case starts by loading its address ("ldr r3, [pc, #n]" 4 bytes
         * in). On D75F (all three), Meets Magic D7C6, Fantasy / Pastel / Sweets D74B, Sanrio D7C7, Some D833 -
         * checked against the literal pools of all nine ROMs on the Mac. */
        uint16_t ld = fhw(blk, a + 4);
        if ((ld & 0xF800) == 0x4800) {
            uint32_t lit = ((a + 8) & ~3u) + (ld & 0xFFu) * 4u;
            uint32_t w = (uint32_t)fhw(blk, lit) | (uint32_t)fhw(blk, lit + 2) << 16;
            if (w >= 0xF8000000u && w < 0xF8000000u + T18_SRAM_SIZE) s_home_byte = w;
        }
        ESP_LOGI(TAG, "Meets/On: outing calls at %08lx / %08lx, connection %08lx, home-room byte %08lx", (unsigned long)s_away_ret[0],
                 (unsigned long)s_away_ret[1], (unsigned long)s_away_ret[2], (unsigned long)s_home_byte);
        return;
    }
    ESP_LOGI(TAG, "Meets/On: outing menu not found (no away detection)");
}
uint32_t t18g_home_byte(void) { return s_home_byte; }
/* Downloaded locations (2026-12-13): two slots (flash 0x710000 / 0x720000), each with a switch byte in the pet data
 * (Param + off + slot, 1 = there). The game's "clear location n" routine stores 0 there, then copies the record's
 * catalogue number (+0x5A/0x5B) out: "adds r3,r4,r6; <off into r2>; mov r12,r2; add r3,r12; movs r2,#0; strb r2,[r3];
 * lsls r3,r6,#16; ldr r2; mov r12,r2; add r3,r12; movs r2,#0x5a; ldrb r1,[r3,r2]". off = 0x37C in On Magic / Fairy /
 * Wondergarden (movs/lsls), 0x36A in all five Meets and the Some (pc literal) - checked on the Mac. 0 = not found. */
static uint32_t s_loc_sw;
static void find_loc_switch(const uint8_t *const blk[128])
{
    s_loc_sw = 0;
    for (uint32_t a = 0x100000; a < 0x200000; a += 2) {
        if (fhw(blk, a) != 0x19a3) continue;
        uint16_t x = fhw(blk, a + 2), y = fhw(blk, a + 4);
        uint32_t off = 0, n;                         /* n = where "mov r12,r2" sits */
        if ((x & 0xFF00) == 0x4A00) { uint32_t lit = ((a + 6) & ~3u) + (x & 0xFFu) * 4u;
            off = (uint32_t)fhw(blk, lit) | (uint32_t)fhw(blk, lit + 2) << 16; n = a + 4; }
        else if ((x & 0xFF00) == 0x2200 && (y & 0xF83F) == 0x0012) {    /* movs r2,#imm; lsls r2,r2,#k */
            off = (uint32_t)(x & 0xFF) << ((y >> 6) & 31); n = a + 6; }
        else continue;
        if (fhw(blk, n) != 0x4694 || fhw(blk, n + 2) != 0x4463 || fhw(blk, n + 4) != 0x2200 || fhw(blk, n + 6) != 0x701a) continue;
        uint32_t m = n + 8;                          /* lsls r3,r6,#16; ldr r2,[pc]; mov r12,r2; add r3,r12; movs r2,#0x5a; ldrb r1,[r3,r2] */
        if (fhw(blk, m) != 0x0433 || (fhw(blk, m + 2) & 0xFF00) != 0x4A00 || fhw(blk, m + 8) != 0x225a || fhw(blk, m + 10) != 0x5c99) continue;
        if (off >= 0x200 && off < 0x600) s_loc_sw = off;
        break;
    }
    ESP_LOGI(TAG, "Meets/On: location switches at pet data +%03lx", (unsigned long)s_loc_sw);
}
uint32_t t18g_loc_switch(void) { return s_loc_sw; }
int t18g_away(void)
{
    if (!s_away_ret[0] || !t18_sram) return -1;
    for (uint32_t o = 0x17800; o < 0x17A00; o += 4) {     /* the main loop's frames (the stack's top part) */
        uint32_t w; memcpy(&w, t18_sram + o, 4);
        if (w == s_away_ret[0] || w == s_away_ret[1] || (s_away_ret[2] && w == s_away_ret[2])) return 1;
    }
    return 0;
}

/* Detect the ROM's own connection dispatcher, before its short IR handshake.
 * Unlike away(), ignore old return addresses below the currently live stack. */
int t18g_ir_menu(void)
{
    if (!T || !s_away_ret[2] || !t18_sram) return -1;
    arm7_t *c=tg18_cpu(T);
    uint32_t sp=c->r[13];
    if ((c->cpsr & 31u)==0x12u || (c->cpsr & 31u)==0x11u) sp=c->bank_usr[5];
    if (sp<0xF8000000u || sp>=0xF8020000u) return 0;
    uint32_t lo=(sp-0xF8000000u+3u)&~3u;
    if(lo<0x17800u)lo=0x17800u;
    for(uint32_t o=lo;o<0x17A00u;o+=4){
        uint32_t w;memcpy(&w,t18_sram+o,4);
        if(w==s_away_ret[2])return 1;
    }
    return 0;
}
int t18g_ir_rx_enabled(void) { return T ? tg18_ir_rx_enabled(T) : 0; }

int t18g_ram_rd(uint32_t a) { a -= 0xF8000000u; return t18_sram && a < T18_SRAM_SIZE ? t18_sram[a] : -1; }

static void flash_told(u32 start,u32 bytes){(void)start;(void)bytes;nest_cache_clear();s_written=true;}
void t18g_flash_put(uint32_t a, const uint8_t *d, uint32_t n)
{
    a &= 0x7FFFFF;
    if (!n || n>0x800000u-a) return;
    for (uint32_t i = 0; i < n; i++) { uint8_t *p = cow((a + i) >> 16); if (p) p[(a + i) & 0xFFFF] = d[i]; }
    flash_told(a, n);
}
void t18g_flash_fill(uint32_t a, uint8_t v, uint32_t n)
{
    a &= 0x7FFFFF;
    if (!n || n>0x800000u-a) return;
    for (uint32_t i = 0; i < n; i++) { uint8_t *p = cow((a + i) >> 16); if (p) p[(a + i) & 0xFFFF] = v; }
    flash_told(a, n);
}

static uint32_t fnv(const uint8_t *p, uint32_t n, uint32_t h) { while (n--) { h ^= *p++; h *= 16777619u; } return h; }

bool t18g_is_rom(const char *path)
{
    struct stat st;
    if (stat(path, &st) != 0 || st.st_size != 0x800000) return false;
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    char m[4] = { 0 };
    size_t n = fread(m, 1, 4, f);
    fclose(f);
    return n == 4 && !memcmp(m, "SPII", 4);
}

static unsigned rate=40;
static int mode=2;
static u64 last_flip;
static bool present(void *ctx,u32 src,u32 size){
    (void)ctx;
    if(!s_pic||size<32768||src-NR>T18_SRAM_SIZE-32768)return false;
    unsigned hz=mode==0?60:mode==1?30:rate;
    u64 now=T->cpu.cycles;
    if(last_flip&&now-last_flip<MASTER/hz)return false;
    const u8 *p=t18_sram+(src-NR);
    if(!last_flip||memcmp(s_pic,p,32768)){
        memcpy(s_pic,p,32768);
        s_pic_delivered=false;s_pic_new=true;last_flip=now;
    }
    return true;
}
void t18g_set_native_rate(unsigned hz){rate=hz&&hz<=120?hz:60;}
void t18g_set_draw_mode(int n){mode=n;}
static void rtc_set_cb(void *t) { (void)t; s_clock_set = true; }

uint32_t t18g_state_bytes(void) { return tg18_struct_size(); }

/* The game's Param block (the pet's data) in the guest SRAM, found like Paramix Studio does it (emu.js t18Param,
 * GPL-3.0): the literal pool of DispYobidashiIconInit holds the block's address right before the address of its debug
 * text. All three On ROMs: 0xF800D864. 0 = not found. */
static uint32_t s_param;
static uint32_t find_param(const uint8_t *const blk[128])
{
    static const char PAT[] = "DispYobidashiIconInit() pYobi";
    const size_t PL = sizeof PAT - 1;
    uint32_t s = 0;
    for (int b = 0; b < 64 && !s; b++) {                  /* first 4 MB (the text sits near 1.7 MB) */
        if (!blk[b]) continue;
        const uint8_t *m = memmem(blk[b], 0x10000, PAT, PL);
        if (m) s = (uint32_t)b << 16 | (uint32_t)(m - blk[b]);
    }
    if (!s) return 0;
    while (s > 0 && t18_flash_rd(s - 1) != 0) s--;        /* the start of the text */
    const uint32_t want = 0x20000000u + s;
    for (int b = 0; b < 64; b++) {
        if (!blk[b]) continue;
        const uint32_t *w = (const uint32_t *)blk[b];
        for (int i = 0; i < 0x4000; i++) if (w[i] == want) {
            uint32_t at = (uint32_t)b << 16 | (uint32_t)i * 4;
            if (at < 4) continue;
            uint32_t v = t18_flash_rd(at - 4) | t18_flash_rd(at - 3) << 8 | t18_flash_rd(at - 2) << 16 | (uint32_t)t18_flash_rd(at - 1) << 24;
            return v >= 0xF800C000u && v <= 0xF800F000u ? v : 0;
        }
    }
    return 0;
}
/* EZGROW (2026-12-18): the pet's age (Param +0x1C, minutes) ticks when its own seconds counter wraps at 60. That
 * counter's place differs per firmware (On +0x41B, Meets / Some +0x3FF or +0x403): read from the game's own code,
 * "ldr r1, =Param; ldr r2, =offset; ldrb r3, [r1, r2]; adds r3, #1; strb r3, [r1, r2]" (found in all 9 ROMs and the
 * English patches on the Mac). 0 = not found. */
static uint32_t s_age_sec;
static uint32_t find_age_sec(const uint8_t *const blk[128])
{
    static const uint8_t PAT[6] = { 0x8b, 0x5c, 0x01, 0x33, 0x8b, 0x54 };
    uint32_t found = 0; int n = 0;
    for (int b = 0x18; b < 0x22; b++) {                  /* (the code copied to RAM sits near 1.9 MB) */
        if (!blk[b]) continue;
        const uint8_t *p = blk[b], *e = blk[b] + 0x10000;
        while ((p = memmem(p, (size_t)(e - p), PAT, sizeof PAT)) != NULL) {
            const uint32_t at = (uint32_t)b << 16 | (uint32_t)(p - blk[b]);
            p++;
            if (at < 4) continue;
            const uint16_t l1 = (uint16_t)(t18_flash_rd(at - 4) | t18_flash_rd(at - 3) << 8), l2 = (uint16_t)(t18_flash_rd(at - 2) | t18_flash_rd(at - 1) << 8);
            if ((l1 >> 8) != 0x49 || (l2 >> 8) != 0x4a) continue;
            const uint32_t a1 = ((at - 4 + 4) & ~3u) + (l1 & 0xFFu) * 4, a2 = ((at - 2 + 4) & ~3u) + (l2 & 0xFFu) * 4;
            uint32_t v1 = 0, v2 = 0;
            for (int i = 0; i < 4; i++) { v1 |= (uint32_t)t18_flash_rd(a1 + i) << (8 * i); v2 |= (uint32_t)t18_flash_rd(a2 + i) << (8 * i); }
            if (v1 != s_param || v2 < 0x100u || v2 > 0x600u) continue;
            found = v2; n++;
        }
    }
    return n == 1 ? found : 0;
}
uint32_t t18g_age_sec_off(void) { return s_age_sec; }
/* (2026-12-18) The game's own sleep-state routine (On Magic EN 0x2015584c): 0 awake, 1 just woke up, 2 getting sleepy,
 * 3 asleep (bedtime / wake-up hour of the pet's character, baby naps at age 30..34). Found by its code (literals and
 * branch offsets masked; found once in all 9 Meets/On/Some ROMs and the English patches on the Mac, each with its own
 * Param address at +0xC); t18g_sleep_state runs it for a moment on a copy of the CPU and puts everything back. */
static const uint16_t SLEEP_PAT[90] = {
    0xb570,0x4b2c,0xf000,0xf992,0x0004,0x2352,0x4a2a,0x5cd3,0x2000,0x2b00,0xd034,0x2b01,
    0xd02c,0x4a27,0x8811,0x4a27,0x4291,0xd82d,0x4a24,0x7d92,0x2000,0x0752,0xd428,0x2b03,
    0xd829,0x2100,0x3001,0x4b22,0xf000,0xf978,0x0005,0x7deb,0x2003,0x429c,0xd31c,0x7e2a,
    0x42a2,0xd919,0x429c,0xd021,0x7e2b,0x3b01,0x2000,0x42a3,0xd112,0x4b17,0x7d9b,0x2b00,
    0xd10e,0x4b18,0xf000,0xf962,0x232c,0x4283,0x4180,0x4240,0x0040,0xe005,0x69d3,0x3b1e,
    0x3003,0x2b04,0xd900,0x2000,0xbc70,0xbc02,0x4708,0x2100,0x2000,0x4b0d,0xf000,0xf94e,
    0x0005,0xe7d4,0x4b08,0x7d9b,0x2000,0x2b00,0xd1f0,0x4b09,0xf000,0xf944,0x1e43,0x061b,
    0x0e1b,0x2001,0x2b0e,0xd8cf,0xe7e6,0x46c0,
};
static uint16_t sp_mask(uint16_t h)
{
    if ((h & 0xF800) == 0x4800) return 0xFF00;          /* ldr rX, [pc, #n] */
    if ((h & 0xF000) == 0xF000) return 0x0000;          /* bl halves */
    if ((h & 0xF000) == 0xD000) return 0xFF00;          /* conditional branch offsets */
    if ((h & 0xF800) == 0xE000) return 0xF800;          /* branch offsets */
    return 0xFFFF;
}
static uint16_t fl16(uint32_t a) { return (uint16_t)(t18_flash_rd(a) | t18_flash_rd(a + 1) << 8); }
static uint32_t s_sleep_fn;
static uint32_t find_sleep_fn(const uint8_t *const blk[128])
{
    uint32_t found = 0; int n = 0;
    for (int b = 0x10; b < 0x1E; b++) {
        if (!blk[b]) continue;
        for (uint32_t o = 0; o < 0x10000; o += 2) {
            if (blk[b][o] != 0x70 || blk[b][o + 1] != 0xb5) continue;
            const uint32_t at = (uint32_t)b << 16 | o;
            int i = 1;
            for (; i < 90; i++) { const uint16_t m = sp_mask(SLEEP_PAT[i]); if ((fl16(at + 2 * i) & m) != (SLEEP_PAT[i] & m)) break; }
            if (i < 90) continue;
            const uint16_t l = fl16(at + 0xC);
            const uint32_t la = ((at + 0xC + 4) & ~3u) + (l & 0xFFu) * 4;
            uint32_t v = 0; for (int k = 0; k < 4; k++) v |= (uint32_t)t18_flash_rd(la + k) << (8 * k);
            if (v != s_param) continue;
            found = 0x20000000u | at | 1u; n++;
        }
    }
    return n == 1 ? found : 0;
}
int t18g_sleep_state(void)
{
    return T&&s_sleep_fn&&s_param?nest_query(T,s_sleep_fn):-1;
}
uint32_t t18g_param_addr(void) { return s_param; }
int t18g_param_rd(uint32_t off, int n)
{
    if (!s_param || !t18_sram) return -1;
    uint32_t v = 0, a = s_param - 0xF8000000u + off;
    for (int i = 0; i < n; i++) v |= t18_sram_rd(a + (uint32_t)i, 1) << (8 * i);
    return (int)v;
}
void t18g_param_wr(uint32_t off, uint32_t v, int n)
{
    if (!s_param || !t18_sram) return;
    uint32_t a = s_param - 0xF8000000u + off;
    for (int i = 0; i < n; i++) t18_sram_wr(a + (uint32_t)i, (v >> (8 * i)) & 0xFFu, 1);
    {   void t18rec_ble(int type, const uint8_t *d, int n);   /* (session recorder, main.c: the replay writes the same) */
        const uint32_t g = a + 0xF8000000u; uint8_t d[8] = { (uint8_t)g, (uint8_t)(g >> 8), (uint8_t)(g >> 16), (uint8_t)(g >> 24) };
        for (int i = 0; i < n && i < 4; i++) d[4 + i] = (uint8_t)(v >> (8 * i));
        t18rec_ble(3, d, 4 + (n < 4 ? n : 4)); }
}

bool t18g_open(const uint8_t *const blk[128], void *state_mem){
    t18g_close();
    for(unsigned i=0;i<128;i++)s_orig[i]=t18_fblk[i]=blk[i];
    s_cow_fail=0;
    s_rom_fp=blk[0]?fnv(blk[0],65536,2166136261u):0;
    t18_sram=heap_caps_calloc(1,T18_SRAM_SIZE,MALLOC_CAP_SPIRAM);
    s_pic=heap_caps_calloc(16384,2,MALLOC_CAP_SPIRAM);
    s_state_own=!state_mem;
    T=state_mem?state_mem:heap_caps_calloc(1,sizeof(*T),MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    if(!T)T=heap_caps_calloc(1,sizeof(*T),MALLOC_CAP_SPIRAM);
    if(!T||!s_pic||!t18_sram){t18g_close();return false;}
    tg18_init(T);
    T->window=present;T->changed=rtc_set_cb;
    s_param=find_param(blk);find_away(blk);find_loc_switch(blk);
    s_age_sec=s_param?find_age_sec(blk):0;
    s_sleep_fn=s_param?find_sleep_fn(blk):0;
    last_flip=0;s_clock_set=false;s_pic_new=false;s_written=false;
    return true;
}
void t18g_close(void){
    nest_cache_bind(NULL,0);
    if(s_state_own)free(T);
    T=NULL;
    for(int i=0;i<128;i++){
        free(s_cow[i]);s_cow[i]=NULL;
        s_orig[i]=t18_fblk[i]=NULL;
    }
    free(t18_sram);t18_sram=NULL;
    free(s_pic);s_pic=NULL;
    free(s_snap);s_snap=NULL;s_snap_len=0;
}
void t18g_reset(void){if(T){tg18_reset(T);s_pic_new=false;last_flip=0;}}
void t18g_run_us(u32 us,int mask){tg18_run_us(T,us,mask);}
u32 t18g_windows(void){return T?T->v.count:0;}
u32 t18g_errors(void){return T?T->code_faults:0;}
u32 t18g_raster(void){return T?T->v.fill:0;}
void t18g_ble_connect(int on) { if (T) tg18_ble_connect(T, on); }
int t18g_ble_from_phone(const uint8_t *d, int n) { return T ? tg18_ble_from_phone(T, d, n) : 1; }
int t18g_ble_discoverable(void) { return T ? tg18_ble_discoverable(T) : 0; }
uint64_t t18g_cycles(void) { return T ? tg18_cycles(T) : 0; }
uint64_t t18g_idle_ticks(void){return T?T->idle:0;}
uint32_t t18g_tone_hz(void) { return T ? tg18_tone_hz(T) : 0; }
bool t18g_screen_on(void) { return T && tg18_power(T) && tg18_backlight(T) > 0; }
const uint16_t *t18g_take_view(bool *repeat)
{
    if (!s_pic_new || !s_pic) return NULL;
    *repeat = s_pic_delivered;
    s_pic_new = false;
    s_pic_delivered = true;
    return s_pic;
}
bool t18g_take_picture(uint16_t *dst)
{
    bool repeat;
    const uint16_t *pic = t18g_take_view(&repeat);
    if (!pic) return false;
    memcpy(dst, pic, T18G_W * T18G_H * sizeof(*pic));
    return true;
}
void t18g_set_time(int y, int mo, int d, int h, int mi, int s) { if (T) tg18_set_time(T, y, mo, d, h, mi, s); }
bool t18g_clock_was_set(void) { bool r = s_clock_set; s_clock_set = false; return r; }
bool t18g_flash_written(void) { bool r = s_written; s_written = false; return r; }
uint32_t t18g_flash_blocks(void) { uint32_t n = 0; for (int b = 0; b < 128; b++) n += s_cow[b] != NULL; return n; }

/* ---- saves ---- */
typedef struct { uint32_t magic, ver, rom_fp, state_len, sram_len, nsec; } SavHdr;

static bool sec_changed(uint32_t b, uint32_t s)
{
    const uint8_t *now = s_cow[b] + s * SEC, *orig = s_orig[b] ? s_orig[b] + s * SEC : NULL;
    if (orig) return memcmp(now, orig, SEC) != 0;
    for (uint32_t i = 0; i < SEC; i += 4) if (*(const uint32_t *)(now + i) != 0xFFFFFFFFu) return true;
    return false;
}

bool t18g_snapshot(void)
{
    if (!T || s_cow_fail) return false;
    uint32_t nsec = 0;
    for (uint32_t b = 0; b < 128; b++) if (s_cow[b]) for (uint32_t s = 0; s < 16; s++) nsec += sec_changed(b, s);
    uint32_t st = tg18_state_size(T);
    uint32_t len = sizeof(SavHdr) + st + T18_SRAM_SIZE + nsec * (4 + SEC);
    free(s_snap); s_snap = heap_caps_malloc(len, MALLOC_CAP_SPIRAM); s_snap_len = 0;
    if (!s_snap) { ESP_LOGE(TAG, "T18: no PSRAM for a save (%lu bytes)", (unsigned long)len); return false; }
    SavHdr h = { SAV_MAGIC, SAV_VER, s_rom_fp, st, T18_SRAM_SIZE, nsec };
    uint8_t *p = s_snap;
    memcpy(p, &h, sizeof h); p += sizeof h;
    tg18_save_state(T, p, st); p += st;
    memcpy(p, t18_sram, T18_SRAM_SIZE); p += T18_SRAM_SIZE;
    for (uint32_t b = 0; b < 128; b++) if (s_cow[b])
        for (uint32_t s = 0; s < 16; s++) if (sec_changed(b, s)) {
            uint32_t idx = b * 16 + s;
            memcpy(p, &idx, 4); memcpy(p + 4, s_cow[b] + s * SEC, SEC); p += 4 + SEC;
        }
    s_snap_len = len;
    return true;
}

bool t18g_write_snapshot(const char *path)
{
    if (!s_snap || !s_snap_len) return false;
    char tmp[200];
    int nt=snprintf(tmp,sizeof tmp,"%s.tmp",path);
    if(nt<0||(size_t)nt>=sizeof tmp)return false;
    FILE *f = fopen(tmp, "wb");
    if (!f) { ESP_LOGE(TAG, "T18: cannot write %s", tmp); return false; }
    bool ok = fwrite(s_snap, 1, s_snap_len, f) == s_snap_len;
    ok = fclose(f) == 0 && ok;
    if (ok) {
        /* FatFs cannot replace a live file with rename. Keep one temporary
         * rollback name until the replacement is safely in place. */
        char old[200];
        int copied=snprintf(old,sizeof old,"%s.swap",path);
        struct stat info;
        bool exists=stat(path,&info)==0;
        ok=copied>=0 && (size_t)copied<sizeof old;
        if(ok && exists){
            remove(old);
            ok=rename(path,old)==0;
        }
        if(ok && rename(tmp,path)!=0){
            ok=false;
            if(exists)rename(old,path);
        }
        if(ok&&exists)remove(old);
    }
    if (ok) ESP_LOGI(TAG, "T18: saved %s (%lu KB, %lu changed flash sectors)", path, (unsigned long)(s_snap_len / 1024),
                     (unsigned long)((SavHdr *)s_snap)->nsec);
    else { ESP_LOGE(TAG, "T18: save %s failed", path); remove(tmp); }
    free(s_snap); s_snap = NULL; s_snap_len = 0;
    return ok;
}

static bool s_load_nomem;
bool t18g_load_nomem(void) { return s_load_nomem; }
/* (2026-12-18) how many 64 KB flash blocks a save changes (each needs a PSRAM copy while playing); -1 = no usable save */
int t18g_save_blocks(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    SavHdr h;
    int n = -1;
    if (fread(&h, sizeof h, 1, f) == 1 && h.magic == SAV_MAGIC && h.nsec <= 128 * 16 &&
        fseek(f, (long)(sizeof h + h.state_len + h.sram_len), SEEK_SET) == 0) {
        uint8_t seen[16] = { 0 };
        n = 0;
        for (uint32_t i = 0; i < h.nsec; i++) {
            uint32_t idx;
            if (fread(&idx, 4, 1, f) != 1 || fseek(f, SEC, SEEK_CUR) != 0 || idx >= 128 * 16) { n = -1; break; }
            uint32_t b = idx / 16;
            if (!(seen[b >> 3] & (1 << (b & 7)))) { seen[b >> 3] |= (uint8_t)(1 << (b & 7)); n++; }
        }
    }
    fclose(f);
    return n;
}
bool t18g_load(const char *path)
{
    if (!T) return false;
    s_load_nomem = false;
    FILE *f = fopen(path, "rb");
    if(!f){
        char old[200];
        int copied=snprintf(old,sizeof old,"%s.swap",path);
        if(copied>0 && (size_t)copied<sizeof old)f=fopen(old,"rb");
    }
    if (!f) return false;
    SavHdr h;
    bool ok = fread(&h, sizeof h, 1, f) == 1 && h.magic == SAV_MAGIC && h.ver == SAV_VER && h.sram_len == T18_SRAM_SIZE
              && h.state_len == tg18_state_size(T) && h.nsec <= 128 * 16;
    if (ok && h.rom_fp != s_rom_fp) { ESP_LOGW(TAG, "T18: %s belongs to another ROM - not loaded", path); ok = false; }
    uint8_t *st = ok ? heap_caps_malloc(h.state_len, MALLOC_CAP_SPIRAM) : NULL;
    if (ok && !st) s_load_nomem=true;
    if (ok) ok = st && fread(st, 1, h.state_len, f) == h.state_len;
    /* read everything before changing anything: a short file leaves the fresh start as it is */
    uint8_t *ram = ok ? heap_caps_malloc(T18_SRAM_SIZE, MALLOC_CAP_SPIRAM) : NULL;
    if (ok && !ram) s_load_nomem=true;
    if (ok) ok = ram && fread(ram, 1, T18_SRAM_SIZE, f) == T18_SRAM_SIZE;
    uint8_t *secs = ok && h.nsec ? heap_caps_malloc((size_t)h.nsec * (4 + SEC), MALLOC_CAP_SPIRAM) : NULL;
    if (ok && (!st || !ram || (h.nsec && !secs))) s_load_nomem = true;
    if (ok && h.nsec) ok = secs && fread(secs, 4 + SEC, h.nsec, f) == h.nsec;
    fclose(f);
    if (ok && tg18_load_state(T, st, h.state_len) != 0) ok = false;
    if(ok){
        /* Start a loaded image against the original cartridge even when
         * loading twice without closing the session. */
        for(unsigned i=0;i<128;i++){
            free(s_cow[i]);s_cow[i]=NULL;t18_fblk[i]=s_orig[i];
        }
        s_cow_fail=0;
    }
    if (ok) {
        last_flip=0;
        memcpy(t18_sram, ram, T18_SRAM_SIZE);
        for (uint32_t i = 0; i < h.nsec && ok; i++) {
            uint32_t idx; memcpy(&idx, secs + i * (4 + SEC), 4);
            if (idx >= 128 * 16) { ok = false; break; }
            uint8_t *p = cow(idx / 16);
            if (!p) { ok = false; s_load_nomem = true; break; }
            memcpy(p + (idx % 16) * SEC, secs + i * (4 + SEC) + 4, SEC);
        }
        ESP_LOGI(TAG, "T18: loaded %s (%lu changed flash sectors)%s", path, (unsigned long)h.nsec, ok ? "" : " - FAILED");
    } else ESP_LOGW(TAG, "T18: %s could not be read - fresh start", path);
    free(st); free(ram); free(secs);
    if (!ok) {                                         /* half applied: back to a clean power-on */
        const uint8_t *blk[128]; for (int b = 0; b < 128; b++) blk[b] = s_orig[b];
        void *mem = s_state_own ? NULL : T;
        if (!t18g_open(blk, mem)) ESP_LOGE(TAG, "[R02] T18 reopen after load failure failed");
    }
    s_pic_delivered = false; s_pic_new = false;
    return ok;
}

/* CHARACTER NAMES (2026-12-22): every Meets/On/Some ROM holds a table of (character number u32, pointer to its name u32),
 * numbers rising from 0 (babies), adults from 16 (MAMETCHI), ended by 0xFFFF; the names are 16-bit big-endian letters.
 * On English: A = 0x08E0, space 0x086C; the fan English patch of the Meets: A = 0x0401, space 0x0440, ' 0x042F,
 * - 0x0425. Japanese (kana) and Korean (hangul) names are not letters: no names there. The pet's number is Param +0x00
 * (checked against Paramix Studio's adult numbers: 16 Mametchi .. 35 Pompomtchi). Nothing is copied: the names are read
 * from the player's own ROM. */
static uint32_t frd32(uint32_t a) { return (uint32_t)t18_flash_rd(a) | (uint32_t)t18_flash_rd(a + 1) << 8 | (uint32_t)t18_flash_rd(a + 2) << 16 | (uint32_t)t18_flash_rd(a + 3) << 24; }
static int32_t s_ntab = -1;                           /* file offset of the table, 0 = none, -1 = not looked yet */
static uint16_t s_nlo;                                /* the letter A: 0x08E0 or 0x0401 */
static int name_at(uint32_t ptr, uint16_t lo, char *out, int n)   /* letters written, 0 = not a letter name */
{
    if (ptr < 0x20000000u || ptr >= 0x20800000u) return 0;
    uint32_t a = ptr - 0x20000000u;
    const uint16_t sp = lo == 0x08E0 ? 0x086C : 0x0440;
    int k = 0;
    for (; k < n - 1; k++, a += 2) {
        const uint16_t w = (uint16_t)(t18_flash_rd(a) << 8 | t18_flash_rd(a + 1));
        if (!w) break;
        if (w >= lo && w < lo + 26) out[k] = (char)('A' + (w - lo));
        else if (w == sp) out[k] = ' ';
        else if (lo == 0x0401 && w == 0x0425) out[k] = '-';
        else if (lo == 0x0401 && w == 0x042F) out[k] = '\'';
        else return 0;
    }
    out[k] = 0;
    return k > 0 && k < n - 1 ? k : 0;
}
static void ntab_find(void)
{
    s_ntab = 0;
    char nm[24];
    for (uint32_t off = 0x100000; off + 8 * 12 < 0x800000; off += 4) {   /* (the tables sit at ~0x1b0000..0x1d0000) */
        if (frd32(off) != 0) continue;
        uint32_t prev = 0; bool ok = true;
        for (int k = 0; k < 12 && ok; k++) {
            const uint32_t id = frd32(off + 8u * k), p = frd32(off + 8u * k + 4);
            if ((k && id <= prev) || id > 64 || p < 0x20000000u || p >= 0x20800000u) ok = false;
            prev = id;
        }
        if (!ok) continue;
        static const uint16_t LO[2] = { 0x08E0, 0x0401 };
        for (int e = 0; e < 2; e++) {
            int tchi = 0;
            for (int k = 0; k < 12; k++) {
                const int l = name_at(frd32(off + 8u * k + 4), LO[e], nm, sizeof nm);
                if (l >= 4 && !strcmp(nm + l - 4, "TCHI")) tchi++;
            }
            if (tchi >= 6) { s_ntab = (int32_t)off; s_nlo = LO[e]; return; }
        }
        return;                                       /* the table is there, but its names are not letters (JP / KO) */
    }
}
bool t18g_char_name(char *out, int n)
{
    if (!T) return false;
    if (s_ntab < 0) ntab_find();
    if (!s_ntab) return false;
    const int id = t18g_param_rd(0x00, 2);
    if (id < 0) return false;
    for (uint32_t a = (uint32_t)s_ntab; a < (uint32_t)s_ntab + 8u * 400; a += 8) {
        const uint32_t i = frd32(a);
        if (i == 0xFFFFu || i == 0xFFFFFFFFu) return false;
        if (i == (uint32_t)id) return name_at(frd32(a + 4), s_nlo, out, n) > 0;
    }
    return false;
}
void t18g_char_name_reset(void) { s_ntab = -1; }
