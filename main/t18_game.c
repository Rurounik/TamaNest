/* Tamagotchi Meets / On (TG18) games in TamaNest (2026-11-26). See t18_game.h.
 *
 * Flash: the ROM is read straight from the ROM store (t18_fblk = the 64 KB blocks). When the game writes its flash
 * (its own save, photos, diary, items), the block is copied into PSRAM first and the copy is used from then on.
 * Saves (SD:/saves/<rom>.sav): the core's state, the 128 KB guest RAM and every 4 KB flash sector that differs from
 * the ROM. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "t18soc.h"
#include "t18_game.h"
#include "colour_window.h"
#include "t18cpu.h"
#include "r64.h"

static const char *TAG = "TamaNest";

#define SAV_MAGIC 0x53383154u        /* "T18S" */
#define SAV_VER 1u
#define SEC 0x1000u

static tg18_t *T;
static bool s_state_own;              /* T was allocated here (not the caller's memory) */
static const uint8_t *s_orig[128];    /* the ROM's blocks as given (NULL = erased) */
static uint8_t *s_cow[128];           /* written blocks (PSRAM copies) */
EXT_RAM_BSS_ATTR static const uint8_t *s_base[128];    /* (2026-12-21) the ROM store's blocks, before the English-patch fix below */
EXT_RAM_BSS_ATTR static uint8_t *s_fix[128];           /* (2026-12-21) PSRAM copies of blocks with the animation fix (they become s_orig) */
static uint16_t *s_pic;               /* private capture buffer */
/* In seamless mode only, the previous published frame is immutable.
 * The display owns it and the emulator can compare against it. */
static const uint16_t *s_published;
static volatile bool s_pic_new;
static bool s_pic_delivered;          /* false on every capture or ownership change */
static volatile bool s_clock_set;
static bool s_written;
extern int t18_wg_cart;
bool t18g_wonder(void) { return t18_wg_cart != 0; }
static uint32_t s_rom_fp;             /* fingerprint of the ROM's first block (saves belong to one ROM) */
static uint8_t *s_snap; static uint32_t s_snap_len;
static uint64_t s_hle_look;           /* next look for the native picture fill (master ticks) */
static int s_hle_tries;               /* (2026-12-16) looks without a fill: the other native routines are looked for anyway */

/* ---- the guest's flash ---- */
static uint32_t s_cow_fail;           /* (2026-12-18) flash writes lost: no PSRAM for the block copy */
uint32_t t18g_cow_fails(void) { return s_cow_fail; }
/* Wi-Fi checkpoint, owned by the parked T18 task. Keep the old bank
 * alive until both guests have finished. SD snapshots are independent. */
typedef struct {
    uint8_t *bank[128];
    bool written;
    uint8_t bytes[];
} T18Checkpoint;
static T18Checkpoint *checkpoint;
static uint8_t *copy_bank(uint32_t b)
{
    if(b>=128u)return NULL;
    t18_search_banks[b]=0; /* Covers normal writes, erase, DLC and imported sectors. */
    if (s_cow[b] && (!checkpoint || checkpoint->bank[b]!=s_cow[b])) return s_cow[b];
    uint8_t *p = heap_caps_malloc(0x10000, MALLOC_CAP_SPIRAM);
    if (!p) return NULL;
    if (s_cow[b]) memcpy(p,s_cow[b],0x10000);
    else if (s_orig[b]) memcpy(p, s_orig[b], 0x10000); else memset(p, 0xFF, 0x10000);
    s_cow[b] = p; t18_fblk[b] = p;
    return p;
}
static uint8_t *cow(uint32_t b)
{
    uint8_t *p=copy_bank(b);
    if (!p) { if (!s_cow_fail++) ESP_LOGE(TAG, "T18: no PSRAM for a flash block the game writes (PSRAM free %u KB)", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024)); return NULL; }
    return p;
}
uint8_t t18_flash_rd(uint32_t a) { a &= 0x7FFFFF; const uint8_t *b = t18_fblk[a >> 16]; return b ? b[a & 0xFFFF] : 0xFF; }
void t18_flash_prog(uint32_t a, uint8_t v) { a &= 0x7FFFFF; uint8_t *p = cow(a >> 16); if (p) p[a & 0xFFFF] &= v; s_written = true; }
void t18_flash_erase(uint32_t a, uint32_t size)
{
    a &= 0x7FFFFF;
    for (uint32_t o = 0; o < size; o += 0x10000) {
        uint32_t x = a + o, n = size - o < 0x10000 ? size - o : 0x10000;
        uint8_t *p = cow(x >> 16); if (p) memset(p + (x & 0xFFFF), 0xFF, n);
    }
    s_written = true;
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
static int ir_dispatch(void)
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
        if(w==s_away_ret[2])return (int)o;
    }
    return 0;
}
int t18g_ir_menu(void)
{
    int offset=ir_dispatch();
    return offset>0 ? 1 : offset;
}
/* Read the active connection descriptor through its live dispatcher
 * frame. ON, Meets and translated editions relocate both the stack
 * and the request pointer. Never guess from the cursor or translated text. */
char t18g_ir_activity(void)
{
    int first=ir_dispatch();
    if(first<=0)return 0;
    for(unsigned i=first<0x178a0 ? 0x178a0u : (unsigned)first;i<0x17a00;i+=4){
        if(t18_sram_rd(i,4)!=s_away_ret[2])continue;
        for(unsigned j=i-0x60;j>=i-0xa0;j-=4){
            uint32_t a=t18_sram_rd(j,4)-0xf8000000u;
            if(a<0x10000 || a>0x15ff8 || (a&3))continue;
            const uint8_t *d=t18_sram+a;
            if(d[0] || d[1] || d[2]!=1)continue;
            if(!d[4] && (d[3]==2 || d[3]==4))return d[3]==2?'L':'D';
            if(d[3]==14 && d[4]==17)return 'I';
            if(d[3]==15 && d[4]==18)return 'V';
            if(!d[4] && d[3]>=13 && d[3]<=16)return "PGRM"[d[3]-13];
            if(d[3]==19)return 'T';
        }
    }
    return 0;
}
int t18g_ir_rx_enabled(void) { return T ? tg18_ir_rx_enabled(T) : 0; }

int t18g_ram_rd(uint32_t a) { a -= 0xF8000000u; return t18_sram && a < T18_SRAM_SIZE ? t18_sram[a] : -1; }

/* DLC (dlc.c): bytes put straight into the flash (not flash programming: the slot was filled with 0xFF first). The
 * native-code translator and the polling memo are told, like after the game's own writes. */
extern uint32_t t18_flash_gen, t18_flash_wm[4], t18_flash_wn;
static void flash_told(uint32_t a, uint32_t n)
{
    for (uint32_t b = a >> 16; b <= ((a + n - 1u) >> 16) && b < 128u; b++) t18_flash_wm[b >> 5] |= 1u << (b & 31);
    t18_flash_wn++; t18_flash_gen++; s_written = true;
}
/* The game is paused during a DLC edit. Reserve both the record and
 * parameter blocks before changing either. A failed reservation leaves
 * the live slot and all counters unchanged. */
static inline uint32_t dlc_span(uint32_t a,uint32_t n)
{
    uint32_t room=0x10000u-(a&0xffffu);
    return n<room?n:room;
}
bool t18g_flash_prepare(uint32_t a,uint32_t n,uint32_t param)
{
    if(!T || !n || a>=0x800000u || n>0x800000u-a || param>=0x800000u)return false;
    const uint32_t last=(a+n-1u)>>16;
    uint32_t fresh[4]={0};
    for(uint32_t i=a>>16;i<=last+1u;i++){
        uint32_t b=i>last?(param>>16):i;
        if(s_cow[b])continue;
        if(!copy_bank(b)){
            /* Reservation failed before any write. Release only our new
             * copies. A cancelled DLC install must not poison saving. */
            for(unsigned j=0;j<128;j++)if(fresh[j>>5]&(1u<<(j&31))){
                t18_fblk[j]=s_orig[j];
                free(s_cow[j]);
                s_cow[j]=NULL;
            }
            return false;
        }
        fresh[b>>5]|=1u<<(b&31);
    }
    return true;
}
const uint8_t *t18g_flash_view(uint32_t a,uint32_t n)
{
    if(!T || !n || a>=0x800000u || n>0x10000u-(a&0xffffu))return NULL;
    const uint8_t *bank=t18_fblk[a>>16];
    return bank ? bank+(a&0xffffu) : NULL;
}
bool t18g_flash_matches(uint32_t a,const uint8_t *d,uint32_t n)
{
    if(!d || !n || a>=0x800000u || n>0x800000u-a)return false;
    while(n){
        const uint8_t *p=t18_fblk[a>>16];
        unsigned k=dlc_span(a,n);
        if(p){
            if(memcmp(p+(a&0xffffu),d,k))return false;
        }else for(unsigned i=0;i<k;i++)if(d[i]!=0xffu)return false;
        a+=k;d+=k;n-=k;
    }
    return true;
}
static void dlc_write(uint32_t a,const uint8_t *d,uint8_t value,uint32_t n)
{
    if(!t18g_flash_prepare(a,n,a))return;
    for(unsigned i=0;i<n;){
        const uint32_t pos=a+i,k=dlc_span(pos,n-i);
        unsigned bank=pos>>16;
        t18_search_banks[bank]=0;
        uint8_t *out=s_cow[bank]+(pos&0xffffu);
        if(d)memmove(out,d+i,k);
        else memset(out,value,k);
        i+=k;
    }
    flash_told(a,n);
}
void t18g_flash_put(uint32_t a,const uint8_t *d,uint32_t n)
{
    if(d)dlc_write(a,d,0,n);
}
void t18g_flash_fill(uint32_t a,uint8_t v,uint32_t n)
{
    dlc_write(a,NULL,v,n);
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

/* Label colour numbers (Paramix T18_RAW_LABEL): a label routine writes colour table numbers into the picture first
 * (a dark blue box behind a name / after key presses) and the real colours later. Those pixels keep what was shown
 * until the label routine has been quiet for ~5 s. Its store is found in the firmware's RAM code: a call (bl), then
 * "strh r0,[r5]; adds r6,#1". */
extern uint32_t t18_raw_pc;
extern volatile uint32_t t18_raw_n, t18_raw_lo, t18_raw_hi;
extern uint16_t t18_raw_v[4];
static uint32_t s_raw_seen; static uint64_t s_raw_t, s_raw_look;
static void raw_find(void)
{
    for (uint32_t o = 4; o + 4 <= T18_SRAM_SIZE; o += 2) {
        const uint16_t *p = (const uint16_t *)(t18_sram + o);
        if (p[0] == 0x8028u && p[1] == 0x3601u && (p[-2] & 0xF800u) == 0xF000u && (p[-1] & 0xF800u) == 0xF800u) {
            t18_raw_pc = 0xF8000000u + o;
            ESP_LOGI(TAG, "T18: label routine at 0x%08lx", (unsigned long)t18_raw_pc);
            return;
        }
    }
}
/* FAST MENUS home tick shortcut (2026-12-16, find_home_tick below) */
static uint32_t s_tick_timer, s_tick_flag;           /* guest addresses, 0 = not found */
static uint64_t s_tick_since; static uint16_t s_tick_prev_t; static uint8_t s_tick_prev_f; static bool s_tick_valid;
static int s_draw_mode = 2;
static bool r65_fast=true;
static struct {
    uint32_t window;
    uint64_t key, clock_back;
    uint16_t countdown;
    uint8_t buttons, page;
    bool known, home, back, wake;
} r65_room;
void t18g_fast_menus(bool enabled) { r65_fast=enabled; }
static uint32_t s_fill_seen;                       /* t18_hle_done at the last picture taken */
static uint64_t s_pic_cyc;                         /* when the last picture was taken (master ticks) */
static uint16_t *s_probe;
static uint32_t s_probe_src, s_probe_len;
static uint64_t s_probe_due;
static bool s_probe_valid;
static unsigned s_native_rate = 40;
extern uint32_t t18_wg_windows,t18_wg_area;
static r02_colour_gate_t wg_gate;
static uint32_t wg_area;
static struct {
    uint64_t deadline,selected;
    uint8_t target;
} wg_key;
#define WG_PAGE 0xd804u
static uint64_t wg_scan;
extern unsigned t18_wg_accelerate;
static struct {
    uint64_t expires, quiet;
    uint8_t from,to;
    bool done, published;
    uint64_t select_by;
} wg_turn;
bool t18g_wg_presented(void) { return wg_turn.published; }
static void wg_cancel(void)
{
    wg_turn.expires=wg_turn.quiet=0;
    wg_turn.done=false;
    t18_wg_accelerate=0;
}
static void wg_reset_gate(void)
{
    wg_cancel();
    wg_turn.published=false;
    wg_gate=(r02_colour_gate_t){0};
    wg_area=0; wg_scan=0; wg_key.deadline=0;
}
/* A code change can disable native drawing during a slice. Legacy
 * captures can be partial and need the complete preceding image. */
static inline void r69_detach_frame(void)
{
    if(!s_published)return;
    memcpy(s_pic,s_published,T18G_W*T18G_H*sizeof(*s_pic));
    s_published=NULL;
}
static void frame_probe_reset(void) { s_probe_valid = false; s_probe_due = 0; }
void t18g_set_native_rate(unsigned hz)
{
    if (hz != 0 && hz != 40) hz = 40;
    if (s_native_rate != hz) { s_native_rate = hz; frame_probe_reset(); wg_reset_gate(); }
}
void t18g_set_draw_mode(int mode) { extern uint32_t t18_pres_hz; if (s_draw_mode != mode) { frame_probe_reset(); wg_reset_gate(); } s_draw_mode = mode; t18_pres_hz = mode == 0 || (mode == 2 && s_probe) ? 60u : 30u; }
static uint32_t s_lcd_src, s_lcd_len;               /* the LCD controller's picture (latest refresh) */
static void capture(uint32_t src, uint32_t len);
static uint32_t r64_boot;
static uint64_t r64_boot_time;
static bool r64_need_first;
/* The settings UI can query this flag from the other core. */
static uint32_t r64_active;
bool t18g_seamless(void) { return __atomic_load_n(&r64_active,__ATOMIC_RELAXED)!=0; }
static void r64_set_active(bool active)
{
    __atomic_store_n(&r64_active,(uint32_t)active,__ATOMIC_RELAXED);
}
bool t18g_item_selector(void) { return t18_r64.choice && !t18_r64.radio; }
int64_t t18g_alarm_us(void) { return T && !checkpoint && !s_clock_set ? tg18_alarm_us(T) : 0; }
bool t18g_off(void) { return T && !tg18_power(T); }
void t18g_radio_busy(bool busy) { t18_r64.radio=busy; }

/* R63 window handoff. Keep the displayed picture owned by the host
 * until the emulator finishes writing its replacement. One full fill
 * can leave on the next scan. Small adjacent changes share a scan. */
static void r64_present(uint32_t src,uint32_t len)
{
    R64Window *v=&t18_r64;
    if (!v->pending || v->job || v->invalid || (r64_need_first && v->room_since) ||
        src!=v->source || len<32768 ||
        (src&1u) || src-0xf8000000u>T18_SRAM_SIZE-32768u || !t18g_screen_on())return;
    uint64_t now=tg18_cycles(T);
    if(!v->full){
        /* The label and highlight can be separate ROM calls 10 ms apart.
         * Share M!X's settling rule, keeping partial progress private. */
        const unsigned area=(v->call[1]-v->call[0]+1u)*(v->call[3]-v->call[2]+1u);
        const unsigned wait=s_draw_mode==2 && !v->radio ? colour_settle_ms(area) : 4u;
        if(now-v->changed<(T18G_HZ/1000u)*wait && now-v->started<T18G_HZ/25u)return;
    }
    unsigned rate=s_draw_mode==0?60u:s_draw_mode==1?30u:s_native_rate;
    if(!r64_need_first && rate && now-s_pic_cyc<T18G_HZ/rate)return;
    const uint8_t *frame=t18_sram+(src-0xf8000000u);
    if(r64_need_first || memcmp(s_published?s_published:s_pic,frame,32768)){
#ifdef R64_CAPTURE_TEST
        extern void r64_check_source(const uint8_t *frame);
        r64_check_source(frame);
#endif
        s_published=NULL;
        memcpy(s_pic,frame,32768);
        s_pic_cyc=now;s_pic_delivered=false;s_pic_new=true;
        r64_need_first=false;
        wg_turn.published=t18_wg_cart && v->full;
    }
    v->pending=false;
}
static void r64_new_boot(void)
{
    s_published=NULL;
    r64_set_active(false);
    memset(&r65_room,0,sizeof r65_room);
    r64_boot=tg18_boot_count(T);
    r64_boot_time=tg18_cycles(T);
    r64_need_first=true;
    s_pic_cyc=0;s_pic_delivered=false;s_pic_new=false;
    s_lcd_src=0;s_lcd_len=0;s_hle_look=0;s_hle_tries=0;
    s_raw_seen=0;s_raw_look=0;t18_raw_pc=1u;t18_raw_n=0;
    s_tick_timer=0;s_tick_valid=false;
    wg_reset_gate();frame_probe_reset();
}

static void present(void *u, uint32_t src, uint32_t len)
{
    (void)u;
    if (!s_pic) return;
    if(r64_boot!=tg18_boot_count(T))return;
    /* During a Wi-Fi checkpoint only the room card can be presented.
     * The guest LCD keeps running. Keep its source for the first
     * visible frame and leave any unfinished native window pending. */
    if(checkpoint){s_lcd_src=src;s_lcd_len=len;return;}
    if(t18_r64.fill){
        s_lcd_src=src;s_lcd_len=len;
        r64_present(src,len);
        return;
    }
    r69_detach_frame();
    /* With T18_PRES_PARA this runs on every refresh of the game's LCD controller (max 30/s). AUTHENTIC: every refresh.
     * BALANCED: not while the native fill is in the middle of a full-screen redraw (t18_hle_busy). SMOOTH (2026-12-02):
     * taken in t18g_run_us when the game waits for its next frame (all drawing done: no half-drawn sprites or label
     * boxes); here only when the game has not waited for 120 ms (a scene that never waits), with the BALANCED rule. */
    int t18_hle_busy(void);
    if (s_lcd_src != src || s_lcd_len != len) { frame_probe_reset(); wg_reset_gate(); }
    s_lcd_src = src; s_lcd_len = len;
    if (tg18_cycles(T)-r64_boot_time<T18G_HZ/2 && !t18_r64.fill) {
        extern uint32_t t18_hle_pc;
        if(t18_hle_pc==1u)return;
    }
    if ((s_probe || t18_wg_cart) && s_draw_mode >= 2) return;
    { int t18_hle_en(void); if (t18_hle_en()) return; }      /* (English patcher: finished fills only, fill_done_cb) */
    /* (2026-12-03, owner: the real On never shows half-drawn pictures) no picture in the middle of a full-screen redraw in
     * any mode; AUTHENTIC = every refresh otherwise, up to 60 a second like the real panel */
    if (t18_hle_busy()) return;                              /* mid-redraw */
    if (s_draw_mode >= 2 && s_native_rate && tg18_cycles(T) - s_pic_cyc < (uint64_t)T18G_HZ / s_native_rate) return;
    capture(src, len);
}
static void capture(uint32_t src, uint32_t len)
{
    r69_detach_frame();
    s_pic_cyc = tg18_cycles(T);
    uint32_t o = src - 0xF8000000u;
    if (len > T18G_W * T18G_H * 2) len = T18G_W * T18G_H * 2;
    if (o >= T18_SRAM_SIZE || T18_SRAM_SIZE - o < len) return;
    const uint16_t *g = (const uint16_t *)(t18_sram + o);
    uint32_t n = len / 2, r0 = 1, r1 = 0;           /* pixel range that may hold label numbers */
    if (t18_raw_n) {
        uint64_t now = tg18_cycles(T);
        if (t18_raw_n != s_raw_seen) { s_raw_seen = t18_raw_n; s_raw_t = now; }
        if (now - s_raw_t > (uint64_t)T18G_HZ * 5) { t18_raw_n = 0; s_raw_seen = 0; memset(t18_raw_v, 0, sizeof t18_raw_v); }
        else if (t18_raw_lo >= src && t18_raw_lo < src + len) { r0 = (t18_raw_lo - src) / 2 & ~127u; r1 = ((t18_raw_hi - src) / 2 | 127u) + 1; if (r1 > n) r1 = n; }
    }
    if (r0 >= r1) memcpy(s_pic, g, len);
    else {
        memcpy(s_pic, g, r0 * 2);
        for (uint32_t i = r0; i < r1; i++) {
            uint16_t v = g[i];
            if (v && (v == t18_raw_v[0] || v == t18_raw_v[1] || v == t18_raw_v[2] || v == t18_raw_v[3])) continue;   /* keep the old pixel */
            s_pic[i] = v;
        }
        memcpy(s_pic + r1, g + r1, (n - r1) * 2);
    }
    s_pic_delivered = false;
    s_pic_new = true;
}
/* (2026-12-03, menus scrolled with visible delays: redraws back to back, every refresh fell in the middle of one and was
 * skipped) a full redraw just finished: AUTHENTIC / BALANCED take it now (at most 60 / 30 a second) */
/* Frame14 + NativeTiming24-26: compare a candidate after 6 or 14 ms of guest
 * stability. The settling interval overlaps, not adds to, the selected ceiling.
 * No publication during an unfinished native fill. */
static void frame_probe(void)
{
    int t18_hle_busy(void);
    if (!T || !s_probe || !s_pic || !s_lcd_src || s_draw_mode < 2) return;
    if (t18_hle_busy()) { frame_probe_reset(); return; }
    const uint64_t now = tg18_cycles(T);
    const uint64_t period = s_native_rate ? (uint64_t)T18G_HZ / s_native_rate : 0;
    /* A fast label update and the matching highlight are two fills.
     * Allow both to settle before publishing at the selected rate. */
    extern uint32_t t18_hle_q;
    const uint64_t settle = (uint64_t)T18G_HZ * (t18_hle_q == T18G_MENU_Q ? 14u : 6u) / 1000u;
    const uint64_t age = now - s_pic_cyc;
    if ((period > settle && age < period - settle) || now < s_probe_due) return;
    const uint32_t off = s_lcd_src - 0xF8000000u;
    const uint32_t max = T18G_W * T18G_H * 2u;
    const uint32_t len = s_lcd_len < max ? s_lcd_len : max;
    if (!len || (len & 1u) || off >= T18_SRAM_SIZE || len > T18_SRAM_SIZE - off) {
        frame_probe_reset(); return;
    }
    const uint8_t *g = t18_sram + off;
    if (!s_probe_valid && !t18_raw_n && len == max && memcmp(s_pic, g, len) == 0) {
        const uint64_t heartbeat = period ? period : (uint64_t)T18G_HZ / 60u;
        if (age < heartbeat) {
            s_probe_due = period ? s_pic_cyc + period : now + settle;
            return;
        }
        s_pic_cyc = now; s_pic_new = true; return; /* retains wake counter */
    }
    if (s_probe_valid && s_probe_src == s_lcd_src && s_probe_len == len && memcmp(s_probe, g, len) == 0) {
        if (age < period) { s_probe_due = s_pic_cyc + period; return; }
        /* Room17 ownership swap: safe only for full raw-label-free images. */
        if (!t18_raw_n && len == max) {
            uint16_t *p = s_pic; s_pic = s_probe; s_probe = p;
            s_pic_cyc = now; s_pic_delivered = false; s_pic_new = true;
        } else capture(s_lcd_src, s_lcd_len);
        frame_probe_reset(); return;
    }
    memcpy(s_probe, g, len);
    s_probe_src = s_lcd_src; s_probe_len = len; s_probe_valid = true;
    s_probe_due = now + settle;
}
/* (2026-12-16) English-patched Meets: the patch's area routine (names in speech bubbles) writes finished colours
 * straight into the picture between fills - on its own the name showed before its bubble and over menus opened while
 * it was up. Like the Japanese firmware's colour numbers (capture), those writes are shown only with the next finished
 * fill: every finished fill is the picture (no rate limit: the display task sends the latest), nothing else is. */
/* A native fill corresponds to an M!X LCD window. Defer the copy
 * until the last window finishes, including adjacent labels and icons.
 * Direct ARM writes outside a recognised fill retain a periodic probe. */
static void wg_window_step(void)
{
    int t18_hle_busy(void);
    if (!s_pic || !s_lcd_src) return;
    const uint64_t now=tg18_cycles(T);
    const uint64_t ns=(now/12u)*125u; /* 96 MHz master */
    const bool complete=!t18_hle_busy();
    const uint64_t writes=((uint64_t)t18_wg_windows<<32) | t18_raw_n;
    bool ready=colour_window_ready(&wg_gate,ns,writes,complete,wg_area,s_native_rate!=0,0,0);
    /* Keep the displayed room stable until the ROM changes page AND
     * the matching full window has finished. An unrelated pending
     * sprite or the periodic SRAM probe must not escape this fence. */
    bool commit=false;
    if (wg_turn.expires) {
        unsigned page=t18_sram[WG_PAGE];
        /* A menu may consume B without selecting a new page. Give the
         * normal drawing path control again after 70 ms in that case. */
        if ((page==wg_turn.from && now>=wg_turn.select_by) ||
            now>=wg_turn.expires || !s_home_byte || t18g_ram_rd(s_home_byte)!=1 ||
            (page!=wg_turn.from && page!=wg_turn.to) || !t18g_screen_on()) wg_cancel();
        else if (!complete || !wg_turn.done || page!=wg_turn.to) return;
        else { commit=true; wg_cancel(); }
    }
    if (now<wg_turn.quiet && t18g_screen_on()) return;
    if (commit || ready) {
        if (!commit && s_native_rate && now-s_pic_cyc<T18G_HZ/s_native_rate) return;
        frame_probe_reset();
        /* Own the completed RGB565 image, including the very first one
         * after t18g_load. The game may reuse its SRAM on the next step. */
        capture(s_lcd_src,s_lcd_len);
        wg_turn.published=commit && s_pic_new;
        wg_gate.pending=wg_gate.meta_pending=false;
        wg_area=0;
        wg_scan=now+T18G_HZ/20;
    } else if (complete && !wg_gate.pending && now>=wg_scan) {
        /* Covers direct writes and wake notifications without scanning
         * the 32 KiB buffer every 2 ms between completed windows. */
        if (s_probe) frame_probe();
        else capture(s_lcd_src,s_lcd_len);
        if (!s_probe_valid) wg_scan=now+T18G_HZ/20;
    }
}
static uint64_t s_fill_cyc;
static void fill_done_cb(void)
{
    if(checkpoint || t18_r64.fill)return;
    int t18_hle_en(void);
    if (t18_wg_cart && s_draw_mode>=2 && !t18_hle_en()) {
        if (t18_wg_area>wg_area) wg_area=t18_wg_area;
        if (wg_turn.expires && t18_sram[WG_PAGE]==wg_turn.to &&
                t18_wg_area==T18G_W*T18G_H) wg_turn.done=true;
        return;
    }
    if (T && s_pic && s_lcd_src && t18_hle_en()) { s_fill_cyc = tg18_cycles(T); frame_probe_reset(); capture(s_lcd_src, s_lcd_len); return; }
    if (!T || !s_pic || !s_lcd_src || s_draw_mode >= 2) return;
    if (tg18_cycles(T) - s_pic_cyc < (uint64_t)T18G_HZ / (s_draw_mode == 0 ? 60u : 30u)) return;
    capture(s_lcd_src, s_lcd_len);
}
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
    if (!T || !s_sleep_fn || !s_param) return -1;
    arm7_t *c = tg18_cpu(T);
    const arm7_t sv = *c;
    const uint32_t sp = c->r[13];
    if (sp < 0xF8000100u || sp > 0xF8020000u) return -1;    /* (only with the stack in guest RAM) */
    uint32_t below[64];
    for (int k = 0; k < 64; k++) below[k] = c->rd(c->ctx, sp - 256 + 4 * k, 4);
    c->r[15] = s_sleep_fn & ~1u; c->cpsr |= 0x20u; c->r[14] = 0xF7000001u; c->watch = 0;
    int steps = 0;
    while ((c->r[15] & ~1u) != 0xF7000000u && steps < 4000 && !c->fault) { arm7_step(c); steps++; }
    const bool ok = (c->r[15] & ~1u) == 0xF7000000u && !c->fault;
    const uint32_t r0 = c->r[0];
    *c = sv;
    for (int k = 0; k < 64; k++) c->wr(c->ctx, sp - 256 + 4 * k, below[k], 4);
    return ok && r0 <= 3 ? (int)r0 : -1;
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

/* (2026-12-21) English-patched Meets ROMs (the fan "English patcher": Fantasy, Pastel, Sanrio, Sweets): the patch changes 20
   pet animation entries from frames 0x0b, 0x02 (every official Meets/On/Some ROM) to 0x19, 0x12, 0x13. A Meets pet mixed from
   two parents has no such frames: the game reads past the pet's pictures, its colour-swap loader writes beyond the palette
   tables over the layer list, and the room turns green / glitches (players saw it after EZGROW made the pet an adult). The
   real toy would do the same with this patch. Only when all 20 patched entries are found are the original bytes put back,
   in PSRAM copies of the blocks; the copies count as the ROM (saves still store only the game's own flash changes). */
static const uint8_t EN_ANIM[8] = { 0x01, 0x04, 0x19, 0x04, 0x12, 0x04, 0x13, 0x00 };
static const uint8_t JP_ANIM[8] = { 0x01, 0x04, 0x0b, 0x04, 0x02, 0x00, 0x00, 0x00 };
static void fix_en_anim(void)
{
    enum { B0 = 0x10, B1 = 0x30, NMAX = 32 };          /* the table sits at 0x1b8c00..0x1c3000 in all four patched ROMs */
    uint32_t at[NMAX]; int n = 0;
    for (int b = B0; b < B1 && n <= NMAX; b++) {
        const uint8_t *p = s_orig[b], *q = s_orig[b + 1];
        if (!p) continue;
        for (uint32_t i = 0; i < 0x10000 && n <= NMAX; i++) {
            if (p[i] != 0x01 || (i + 1 < 0x10000 ? p[i + 1] : q ? q[0] : 0xFF) != 0x04) continue;
            int k = 2;
            for (; k < 8; k++) { uint32_t j = i + k; uint8_t v = j < 0x10000 ? p[j] : q ? q[j - 0x10000] : 0xFF; if (v != EN_ANIM[k]) break; }
            if (k == 8) { if (n < NMAX) at[n] = ((uint32_t)b << 16) | i; n++; }
        }
    }
    if (n == 0) return;
    if (n != 20) { ESP_LOGW(TAG, "Meets/On: %d English-patch animation entries (expected 20) - left as they are", n); return; }
    for (int i = 0; i < n; i++)
        for (int k = 2; k < 8; k++) {
            uint32_t a = at[i] + k, b = a >> 16;
            if (!s_fix[b]) {
                s_fix[b] = heap_caps_malloc(0x10000, MALLOC_CAP_SPIRAM);
                if (!s_fix[b]) {
                    ESP_LOGW(TAG, "Meets/On: no PSRAM for the English-patch animation fix");
                    for (int c = 0; c < 128; c++) if (s_fix[c]) { free(s_fix[c]); s_fix[c] = NULL; s_orig[c] = t18_fblk[c] = s_base[c]; }
                    return;
                }
                memcpy(s_fix[b], s_orig[b], 0x10000);
                s_orig[b] = s_fix[b]; t18_fblk[b] = s_fix[b];
            }
            s_fix[b][a & 0xFFFF] = JP_ANIM[k];
        }
    ESP_LOGI(TAG, "Meets/On: English patch - 20 pet animation entries put back to the original frames (first at %06lx)", (unsigned long)at[0]);
}

/* Sanrio EN R37 RC1 placed two visit diary strings in writable bank
 * 57. A normal format erases that bank. Appending a string of erased
 * bytes would overwrite the guest's saved return address. Point only
 * the matching table at its identical immutable entry. This view lives
 * with the other translation overlays and never becomes a save sector. */
static bool fix_visit_text(void)
{
    const unsigned b=0x1c;
    const uint8_t *text=s_base[0x55],*copy=s_base[0x57];
    if(s_rom_fp!=0xa0a9e45eu || !text || !copy || !s_base[b] || !s_base[0x16] ||
       fnv(s_base[b],65536,2166136261u)!=0xc9d5c1e4u ||
       fnv(s_base[0x16],65536,2166136261u)!=0x67f0c64bu ||
       fnv(text,65536,2166136261u)!=0xa2c9ef82u ||
       memcmp(text+0xe4ec,copy+0x5790,28) || memcmp(text+0xe4ec,copy+0x57b0,28))
        return true;
    if(!s_fix[b]){
        s_fix[b]=heap_caps_malloc(65536,MALLOC_CAP_SPIRAM);
        if(!s_fix[b])return false;
        memcpy(s_fix[b],s_orig[b],65536);
        s_orig[b]=t18_fblk[b]=s_fix[b];
    }
    const uint32_t entry=0x2055e4ecu;
    memcpy(s_fix[b]+0x2d9c,&entry,4);
    memcpy(s_fix[b]+0x2da0,&entry,4);
    return true;
}

bool t18g_open(const uint8_t *const blk[128], void *state_mem)
{
    { void t18_idle_reset(void), t18_memo_reset(void); t18_idle_reset(); t18_memo_reset(); }
    t18g_close();
    memset(t18_search_banks,0,sizeof t18_search_banks);
    for (int b = 0; b < 128; b++) { s_base[b] = s_orig[b] = blk[b]; s_cow[b] = NULL; t18_fblk[b] = blk[b]; }
    s_cow_fail = 0;
    fix_en_anim();
    s_rom_fp = blk[0] ? fnv(blk[0], 0x10000, 2166136261u) : 0;
    if(!fix_visit_text()){t18g_close();return false;}
    /* Check immutable cartridge data, never a save's page overlays.
     * The reset block alone can be shared by different regional images. */
#ifndef T18_NO_WG
    t18_wg_cart = s_rom_fp==0xb231794bu && blk[0x12] && blk[0x13] && blk[0x14] && blk[0x15] &&
        fnv(blk[0x12],65536,2166136261u)==0x01a95d25u &&
        fnv(blk[0x13],65536,2166136261u)==0x21d74ca1u &&
        fnv(blk[0x14],65536,2166136261u)==0xb3c6631du &&
        fnv(blk[0x15],65536,2166136261u)==0xd50137feu;
#endif
    t18_sram = heap_caps_calloc(1, T18_SRAM_SIZE, MALLOC_CAP_SPIRAM);
    s_pic = heap_caps_calloc(T18G_W * T18G_H, 2, MALLOC_CAP_SPIRAM);
    s_state_own = state_mem == NULL;
    T = state_mem ? state_mem : heap_caps_calloc(1, tg18_struct_size(), MALLOC_CAP_SPIRAM);
    if (!t18_sram || !s_pic || !T) { ESP_LOGE(TAG, "T18: out of memory"); t18g_close(); return false; }
    s_probe = heap_caps_malloc(T18G_W * T18G_H * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
    frame_probe_reset();
    ESP_LOGI(TAG, "[R02] Frame14 stable probe %s", s_probe ? "ON" : "fallback (PSRAM)");
    tg18_init(T, blk[0] ? blk[0] : (const uint8_t *)"", 0x800000);   /* its address searches read through t18_fblk */
    s_param = find_param(blk);
    find_away(blk);
    s_age_sec = s_param ? find_age_sec(blk) : 0;
    ESP_LOGI(TAG, "Meets/On: age seconds counter at Param+0x%lx", (unsigned long)s_age_sec);
    s_sleep_fn = s_param ? find_sleep_fn(blk) : 0;
    ESP_LOGI(TAG, "Meets/On: sleep-state routine %s %08lx", s_sleep_fn ? "at" : "NOT found", (unsigned long)s_sleep_fn);
    find_loc_switch(blk);
    tg18_set_param_addr(T, s_param);
    ESP_LOGI(TAG, "Meets/On: pet data at %08lx", (unsigned long)s_param);
    tg18_set_present(T, present, NULL);
    { extern void (*t18_hle_done_fn)(void); t18_hle_done_fn = fill_done_cb; }
    tg18_set_rtc_cb(T, rtc_set_cb);
    extern uint32_t t18_hle_pc, t18_pix_pc;
    t18_hle_pc = t18_pix_pc = 1u;                                  /* look for the picture fill again (another ROM) */
    t18_raw_pc = 1u; t18_raw_n = 0; memset(t18_raw_v, 0, sizeof t18_raw_v); s_raw_seen = 0; s_raw_look = 0; s_lcd_src = 0; s_pic_cyc = 0;
    tg18_set_cpu_k(T, 4);
    r64_new_boot();
    s_hle_look = 0; s_hle_tries = 0; s_pic_delivered = false; s_pic_new = false; s_clock_set = false; s_written = false; s_tick_timer = 0; s_tick_valid = false;
    return true;
}

void t18g_close(void)
{
    r64_set_active(false);
    { void t18_wg_dispatch(int); t18_wg_dispatch(0); }
    t18_wg_cart = 0; wg_reset_gate(); t18_wg_windows=t18_wg_area=0;
    { extern void (*t18_hle_done_fn)(void); t18_hle_done_fn = NULL; }
    if (T && s_state_own) free(T);
    T = NULL;
    for (int b = 0; b < 128; b++) { free(s_cow[b]); s_cow[b] = NULL; free(s_fix[b]); s_fix[b] = NULL; s_orig[b] = s_base[b] = NULL; t18_fblk[b] = NULL; }
    free(t18_sram); t18_sram = NULL;
    s_published=NULL;
    free(s_pic); s_pic = NULL;
    free(s_probe); s_probe = NULL; frame_probe_reset();
    free(s_snap); s_snap = NULL; s_snap_len = 0;
}

void t18g_reset(void) { wg_reset_gate(); s_tick_timer = 0; s_tick_valid = false; if (T) { frame_probe_reset(); s_lcd_src = 0; s_pic_cyc = 0; s_pic_delivered = false; s_pic_new = false; tg18_reset(T); r64_new_boot(); extern uint32_t t18_hle_pc, t18_pix_pc; t18_hle_pc = t18_pix_pc = 1u; s_hle_look = 0; s_hle_tries = 0; t18_raw_pc = 1u; t18_raw_n = 0; s_raw_look = 0; } }

/* (2026-12-16) FAST MENUS: the home screen's half-second tick. The firmware's timer routine (RAM, found by its code) counts a
 * one-shot timer (u16, ms, taken down in 100 ms steps) and sets bit 0x20 of a flag byte when it runs out; the home loop draws
 * and animates on that tick and starts the timer again (500 ms). Coming back to the home screen (closing the icon menu with C,
 * leaving a list...) the loop starts the timer anew, so the room appears only ~0.5 s later - on the real toy too. With FAST
 * MENUS, right after a button press, that first wait is skipped: the tick is given at once, as the timer would when it ran
 * out. Recognised by its signature: the tick had stayed unused for >= 400 ms (the loop was away in a menu; a tick picked up late during a redraw waits < 0.4 s) and the timer is
 * started again. Same code and layout in every Meets/On/Some ROM checked (Sanrio at other addresses). */
static void find_home_tick(void)
{
    static const uint16_t PAT[] = { 0x4b10, 0x881b, 0x2b00, 0xd018, 0x4a0f, 0x8812, 0x2a63, 0xd917, 0x2b64, 0xd906, 0x3b64,
        0x041b, 0x0c1b, 0x4a0a, 0x8013, 0xd108, 0xe002, 0x2200, 0x4b07, 0x801a, 0x4a08, 0x7813, 0x2120, 0x430b, 0x7013 };
    s_tick_timer = s_tick_flag = 0; s_tick_valid = false;
    if (!t18_sram) return;
    uint32_t hit = 0; int n = 0;
    for (uint32_t o = 0; o + sizeof PAT + 0x40 <= T18_SRAM_SIZE; o += 2)
        if (t18_sram[o]==(uint8_t)PAT[0] && !memcmp(t18_sram + o, PAT, sizeof PAT)) { hit = o; n++; }
    if (n != 1) return;
    const uint32_t lt = ((hit + 4) & ~3u) + 0x40, lf = ((hit + 0x28 + 4) & ~3u) + 0x20;
    uint32_t t, f; memcpy(&t, t18_sram + lt, 4); memcpy(&f, t18_sram + lf, 4);
    if (t - 0xF8000000u >= T18_SRAM_SIZE - 1 || f - 0xF8000000u >= T18_SRAM_SIZE || (t & 1)) return;
    s_tick_timer = t; s_tick_flag = f;
}
/* Only the verified Wonder layout has this page register. A is menu
 * navigation and two-button chords remain native. Let the game choose
 * the page even if it plays a sound but refuses the requested action. */

void t18g_wg_input(bool playing,int before,int mask)
{
    void t18_wg_dispatch(int);
    if(t18_r64.fill){wg_key.deadline=0;wg_cancel();return;}
    t18_wg_dispatch(playing && t18_wg_cart && T && s_tick_valid && s_home_byte &&
                    t18g_ram_rd(s_home_byte)==1 && t18_sram[WG_PAGE]<=2);
    if (!t18_wg_cart || !T || !s_tick_valid || !s_home_byte || !playing ||
        s_tick_timer!=0xf800f9f8u) { wg_key.deadline=0; wg_cancel(); return; }
    t18_wg_accelerate=wg_turn.expires && t18_sram[WG_PAGE]==wg_turn.to &&
                      !wg_turn.done && tg18_cycles(T)<wg_turn.expires;
    if (!(mask&~before)) return;
    wg_key.deadline=0; wg_cancel();
    if (!before && (mask==1 || mask==2 || mask==4) && s_draw_mode==2 &&
        t18g_ram_rd(s_home_byte)==1 && t18g_away()==0)
        wg_turn.quiet=tg18_cycles(T)+36u*(T18G_HZ/1000u);
    if (before || mask!=2 || t18g_ram_rd(s_home_byte)!=1 || t18g_away()!=0) return;
    unsigned page=t18_sram[WG_PAGE];
    int stage=t18g_param_rd(0x52,1);
    if (page>2 || stage<2 || stage>4) return;
    if (s_draw_mode==2) {
        wg_turn.from=page; wg_turn.to=(page+1u)%3u;
        wg_turn.select_by=tg18_cycles(T)+70u*(T18G_HZ/1000u);
        wg_turn.expires=tg18_cycles(T)+T18G_HZ/6u;
    }
    if (page==1) return; /* clock redraw is already requested by the ROM */
    wg_key.target=page==0 ? 1 : 0;
    wg_key.selected=0;
    wg_key.deadline=tg18_cycles(T)+T18G_HZ/6;
}
static bool wg_draw_due(bool armed,uint64_t now,unsigned tm,unsigned pending)
{
    if (!wg_key.deadline) return false;
    if (!armed || now>=wg_key.deadline || t18g_ram_rd(s_home_byte)!=1) {
        wg_key.deadline=0;
    } else if (t18_sram[WG_PAGE]==wg_key.target) {
        /* Separate ARM writes set the page and reset the home timer.
         * Wait for the latter before requesting R17's single redraw. */
        if (!wg_key.selected) wg_key.selected=now;
        uint64_t wait=now-wg_key.selected;
        if (wait>=T18G_HZ/50u) wg_key.deadline=0;
        else if (wait>=T18G_HZ/250u && !pending && (tm==400 || tm==500)) {
            wg_key.deadline=0;
            return t18g_away()==0;
        }
    } else if (wg_key.selected) wg_key.deadline=0;
    return false;
}
bool t18g_home_shortcut(bool armed)
{
    if (t18_r64.fill || !T || !s_tick_timer) return false;
    const uint32_t ot = s_tick_timer - 0xF8000000u, of = s_tick_flag - 0xF8000000u;
    const uint16_t tm = (uint16_t)(t18_sram[ot] | t18_sram[ot + 1] << 8);
    const uint8_t fl = t18_sram[of] & 0x20u;
    const uint64_t now = tg18_cycles(T);
    bool done = false;
    if (s_tick_valid) {
        if (fl && !s_tick_prev_f) s_tick_since = now;
        if ((t18_wg_cart && wg_draw_due(armed,now,tm,fl)) ||
            (armed && s_tick_prev_t == 0 && tm != 0 && !fl && s_tick_prev_f &&
             now - s_tick_since >= (uint64_t)T18G_HZ * 4u / 10u)) {
            wg_key.deadline=0;
            t18_sram[ot] = 0; t18_sram[ot + 1] = 0; t18_sram[of] |= 0x20u;
            void t18rec_ble(int type, const uint8_t *d, int n);   /* (session recorder: the replay does the same) */
            const uint8_t d1[6] = { (uint8_t)s_tick_timer, (uint8_t)(s_tick_timer >> 8), (uint8_t)(s_tick_timer >> 16), (uint8_t)(s_tick_timer >> 24), 0, 0 };
            const uint8_t d2[5] = { (uint8_t)s_tick_flag, (uint8_t)(s_tick_flag >> 8), (uint8_t)(s_tick_flag >> 16), (uint8_t)(s_tick_flag >> 24), t18_sram[of] };
            t18rec_ble(3, d1, 6); t18rec_ble(3, d2, 5);
            done = true;
        }
    }
    s_tick_valid = true;
    s_tick_prev_t = done ? 0 : tm; s_tick_prev_f = done ? 0x20u : fl;
    if (done) s_tick_since = now;
    return done;
}

/* (2026-12-16) which native routines this firmware got (a missing one = that part runs interpreted) */
static void natives_log(void)
{
    find_home_tick();
    if (s_tick_timer) ESP_LOGI(TAG, "T18: home tick timer at %08lx, flag at %08lx (FAST MENUS shortcut)", (unsigned long)s_tick_timer, (unsigned long)s_tick_flag);
    else ESP_LOGW(TAG, "T18: home tick timer not found (FAST MENUS: no shortcut back to the home screen)");
    extern uint32_t t18_hle_pc, t18_memo_pc, t18_fp_pc, t18_lf_gb, t18_lf_c4, t18_spi_pc, t18_sx_pc, t18_mc_pc, t18_tw_pc;   /* (t18_core: T18_XJIT, T18_LEAF) */
    ESP_LOGI(TAG, "T18 natives: fill %s | polling memo %s | flash program %s, byte loop %s, send/receive %s, copy %s | leaves %s %s | timed wait %s",
             t18_hle_pc != 1u ? "yes" : "NO", t18_memo_pc ? "yes" : "no", t18_fp_pc ? "yes" : "NO", t18_spi_pc ? "yes" : "no",
             t18_sx_pc ? "yes" : "no", t18_mc_pc ? "yes" : "no", t18_lf_gb ? "yes" : "-", t18_lf_c4 ? "yes" : "-", t18_tw_pc ? "yes" : "no");
}

/* Wavie's FAST MENUS uses the home redraw event, found by the timer
 * routine's signature. Observe the page the ROM actually selected. An
 * input alone never selects a page or generates game input here. */
static void r65_refresh(int mask)
{
    R64Window *v=&t18_r64;
    if(!r65_fast || s_draw_mode!=2 || v->radio || !s_tick_timer ||
       !s_home_byte || !t18_room_page || !t18g_screen_on()){
        r65_room.clock_back=0;
        r65_room.known=false;
        v->room_since=0;
        r65_room.key=0;
        return;
    }
    const uint64_t now=tg18_cycles(T);
    const bool home=t18g_ram_rd(s_home_byte)==1;
    const unsigned page=t18g_ram_rd(t18_room_page);
    uint8_t *event=t18_sram+(s_tick_flag-0xf8000000u);
    const unsigned off=s_tick_timer-0xf8000000u;
    const unsigned tm=t18_sram[off] | (unsigned)t18_sram[off+1]<<8;
    if(mask & ~r65_room.buttons){
        r65_room.key=(!r65_room.buttons && (mask==2 || mask==4)) ? now : 0;
        r65_room.back=mask==4;
        r65_room.clock_back=0;
    }
    r65_room.buttons=mask;
    /* Leaving the icon strip can keep the same page and home byte.
     * In that case the ROM acknowledges C by rearming the room timer. */
    const bool resumed=r65_room.back && tm>r65_room.countdown && tm>=400 && !(*event&0x20u);
    if(r65_room.known && home && page<=1 &&
       (!r65_room.home || page!=r65_room.page || resumed) &&
       ((r64_need_first && r65_room.wake) || (r65_room.key && now-r65_room.key<T18G_HZ/4u))){
        v->room_since=now;
        r65_room.window=v->windows;
    }
    /* Only arm on the actual transition from clock to living room.
     * Do not infer a page from a B press on a menu or a wake. */
    if(r65_room.known && r65_room.home && home && r65_room.page==2 &&
       page==0 && r65_room.key && !r65_room.back && !r64_need_first &&
       now-r65_room.key<T18G_HZ/4u)r65_room.clock_back=now;
    if(!home || page!=0)r65_room.clock_back=0;
    r65_room.countdown=tm;
    r65_room.known=true;
    r65_room.home=home;
    r65_room.page=page;
    if(!v->room_since)return;
    const uint64_t age=now-v->room_since;
    if(!home || page>1 || v->windows!=r65_room.window || age>T18G_HZ/20u){
        v->room_since=0;
        return;
    }
    /* Leave an already-started refresh alone. Never change a timer,
     * advance the clock, skip a draw or renew a held button. */
    if(v->job || age<8u*(T18G_HZ/1000u))return;
    if((tm==400 || tm==500) && !(*event&0x20u) && t18g_away()==0){
        *event|=0x20u;
        r65_room.key=0;
    }
    v->room_since=0;
}

/* Called by the emulation worker once per submitted picture. */
bool t18g_take_clock_frame(void)
{
    uint64_t since=r65_room.clock_back;
    r65_room.clock_back=0;
    return since && T && t18_r64.full && !t18_r64.radio &&
           tg18_cycles(T)-since<T18G_HZ/8u;
}

static uint32_t frd32(uint32_t a) { return (uint32_t)t18_flash_rd(a) | (uint32_t)t18_flash_rd(a + 1) << 8 | (uint32_t)t18_flash_rd(a + 2) << 16 | (uint32_t)t18_flash_rd(a + 3) << 24; }

/* In the two-device wedding the visitor's generic wait is 640 x 100 ms.
 * The accelerated ceremony on the host sends the spouse home 29.1 s after
 * the wait begins. Match its departure and the start of both hatch scenes.
 * Verify the active guest frame, the 100 ms loop AND the caller loading
 * ten times field 0x76 of the marriage record. Neither the host nor
 * ordinary visits use this combination. Never edit the packet or flash. */
static void r66_wedding_return(arm7_t *c)
{
    const uint32_t *r=c->r;
    if(t18_r64.radio || !t18_r64.fill || !(c->cpsr&ARM7_T) ||
       r[4]!=32 || r[6]>=640u || !(r[14]&1u) ||
       (r[13]&3u) || r[13]-0xf8000000u>T18_SRAM_SIZE-24u)return;
    uint32_t loop=r[14]-1u;
    if(loop-0x20100020u>=0xfffc0u || r[15]-loop>4u ||
       fl16(loop-6)!=0x2064 || fl16(loop)!=0x782b || fl16(loop+2)!=0x421c ||
       fl16(loop+4)!=0xd0fc || fl16(loop+6)!=0x3601 ||
       fl16(loop+8)!=0x42be || fl16(loop+10)!=0xdbf6)return;
    uint32_t ret=t18_sram_rd(r[13]-0xf8000000u+20u,4);
    if(!(ret&1u) || ret-0x20100020u>=0xffbc0u)return;
    uint32_t call=ret-1u;
    static const uint16_t field[]={0x681a,0x2376,0x5ad0,0x0083,0x18c0,0x0440,0x0c00};
    for(unsigned i=0;i<sizeof field/sizeof field[0];++i)
        if(fl16(call-20u+i*2u)!=field[i])return;
    uint16_t src=fl16(call-22u),fn=fl16(call-6u);
    if((src&0xff00u)!=0x4b00u || (fn&0xff00u)!=0x4b00u ||
       (fl16(call-4u)&0xf800u)!=0xf000u || (fl16(call-2u)&0xf800u)!=0xf800u ||
       frd32(((call-2u)&~3u)+4u*(fn&255u))!=loop-26u+1u)return;
    uint32_t ptr=frd32(((call-18u)&~3u)+4u*(src&255u));
    if((ptr&3u) || ptr-0xf8000000u>T18_SRAM_SIZE-4u ||
       t18_sram_rd(ptr-0xf8000000u,4)!=0x207d0400u ||
       !t18_fblk[0x7d] || memcmp(t18_fblk[0x7d]+0x400,"TAMAGO",6) ||
       t18_flash_rd(0x7d045e)!=0x2a || fl16(0x7d0476)!=64 ||
       t18g_param_rd(0x52,1)!=4 || t18g_ir_menu()!=1)return;
    /* R7 is local to this Thumb call, restored by its own POP. R6
     * already counts elapsed ticks, including on an older snapshot. */
    c->r[7]=291u;
}

void t18g_run_us(uint32_t us, int mask)
{
    wg_turn.published=false;
    if (!T) return;
    extern uint32_t t18_hle_pc;
    int t18_hle_find(void); void t18_hle_find_others(void);
    if(r64_boot!=tg18_boot_count(T))r64_new_boot();
    /* The powered-off SoC needs only the RTC and the button latch.
     * off_run() still honours an alarm occurring inside this slice. */
    if(!mask && !tg18_power(T)){
        tg18_set_buttons(T,0);
        tg18_run_us(T,us);
        if(r64_boot!=tg18_boot_count(T))r64_new_boot();
        return;
    }
    /* the firmware's picture fill runs natively once found (it copies it into its RAM after start-up) */
    if (t18_hle_pc == 1u && tg18_cycles(T) >= s_hle_look) {
        bool early=tg18_cycles(T)-r64_boot_time<T18G_HZ/2;
        s_hle_look=tg18_cycles(T)+T18G_HZ/(early?60:2);
        if (t18_hle_find()) {
            t18_r64_bind();
            r64_set_active(t18_r64.fill!=0);
            ESP_LOGI(TAG,"R69 | seamless %d | rows %u",t18g_seamless(),t18_r64.layout);
            ESP_LOGI(TAG, "T18: native picture fill at 0x%08lx", (unsigned long)t18_hle_pc); natives_log(); }
        else if (!early && (++s_hle_tries == 6 || s_hle_tries == 20)) {   /* 3 s / 10 s: a patched drawing routine - the rest natively anyway */
            t18_hle_find_others();
            ESP_LOGW(TAG, "T18: picture fill NOT recognised (patched firmware?) - drawing runs slower");
            natives_log();
        }
    }
    if (t18_raw_pc == 1u && tg18_cycles(T) >= s_raw_look) { s_raw_look = tg18_cycles(T) + T18G_HZ; raw_find(); }
    if(t18_r64.fill){
        /* Only cache the repeated portion of a live home loop. A transfer,
         * a different room or an unknown image keeps the standard poll. */
        extern void t18_wg_dispatch(int on);
        t18_wg_dispatch(!t18_r64.radio && s_home_byte && t18g_ram_rd(s_home_byte)==1);
    }
    if(tg18_cpu(T)->r[7]==640u)r66_wedding_return(tg18_cpu(T));
    /* M!X limits its key response to one completed native window.
     * Never let an edge on a dark panel, a held key or an old queued
     * frame arm it. Keep the standard pacing during active transfers. */
    if(t18_r64.fill){
        R64Window *v=&t18_r64;
        if(!r65_fast || s_draw_mode!=2 || v->radio || v->choice || v->scroll_end ||
           v->key_until || (r65_room.known && !r65_room.home))
            v->response_until=0;
        else if(!r64_need_first && r65_room.known && !r65_room.buttons &&
                (mask==1 || mask==2 || mask==4) && !v->job && !v->pending &&
                !v->invalid && t18g_screen_on())
            v->response_until=tg18_cycles(T)+R69_RESPONSE_TICKS;
    }
    tg18_set_buttons(T, mask);
    uint64_t i0 = s_draw_mode >= 2 && !s_probe ? tg18_cpu(T)->idle_cycles : 0;
    tg18_run_us(T, us);
    if(r64_boot!=tg18_boot_count(T)){
        r64_new_boot();
        r65_room.wake=mask!=0;
        return;
    }
    if(t18_r64.fill){
        if(r64_need_first && mask)r65_room.wake=true;
        if(!r64_need_first)r65_room.wake=false;
        r65_refresh(mask);
        if(!t18g_screen_on()){
            r64_need_first=true;
            t18_r64.scroll_end=0;
            t18_r64.choice=0;
            t18_r64.choice_end=0;
            t18_r64.key_until=0;
            t18_r64.row_ticks=0;
            t18_r64.response_until=0;
        }else if(s_draw_mode==2 && t18_r64.pending && !t18_r64.radio && s_pic && s_lcd_src){
            /* The M!X producer hands off at the end of a CPU slice. Once
             * the LCD source is known, a finished frame need not wait
             * for another 60 Hz scan. Never offer a second frame twice. */
            r64_present(s_lcd_src,s_lcd_len);
        }
        return;
    }
    if(checkpoint)return;
    if(t18g_seamless()){r69_detach_frame();r64_set_active(false);} /* code signature changed */
    if(t18_hle_pc==1u && tg18_cycles(T)-r64_boot_time<T18G_HZ/2)return;
    /* (2026-12-26 battery) the game's screen is off: no picture work. The stable-frame probe still compared the 32 KB
     * picture buffer (PSRAM) ~40 times a second and handed the unchanged picture on to be compared again - ~7% of the
     * ESP all night while the On's own CPU was switched off. The first step with the screen lit starts afresh. */
    if (!tg18_power(T) || tg18_backlight(T) <= 0) { frame_probe_reset(); return; }
    {   int t18_hle_en(void);
        if (t18_hle_en()) {                         /* (English patcher: finished fills only; a scene without fills for 3 s
                                                     * - none seen - still gets its picture) */
            if (s_pic && s_lcd_src && tg18_cycles(T) - s_fill_cyc > (uint64_t)T18G_HZ * 3u && tg18_cycles(T) - s_pic_cyc > (uint64_t)T18G_HZ * 3u) {
                int t18_hle_busy(void);
                if (!t18_hle_busy()) capture(s_lcd_src, s_lcd_len);
            }
            return;
        }
    }
    /* SMOOTH: the picture when the game waits (>= 25% of this step idle), at most ~30 per second */
    if (t18_wg_cart && s_draw_mode >= 2 && t18_hle_pc>1u) wg_window_step();
    else if (s_probe && s_draw_mode >= 2) frame_probe();
    else if (s_draw_mode >= 2 && s_lcd_src && s_pic && (tg18_cpu(T)->idle_cycles - i0) * 4 > (uint64_t)us * (T18G_HZ / 1000000u)
        && s_native_rate && tg18_cycles(T) - s_pic_cyc >= (uint64_t)T18G_HZ / s_native_rate) {
        int t18_hle_busy(void);
        if (!t18_hle_busy()) capture(s_lcd_src, s_lcd_len);
    }
}
/* the toy's Bluetooth (t18_ble.c): the core's radio module side (T18_LINK in components/t18_core) */
void tg18_ble_connect(tg18_t *t, int on);
int tg18_ble_from_phone(tg18_t *t, const uint8_t *d, int n);
int tg18_ble_discoverable(tg18_t *t);
void t18g_ble_connect(int on) { if (T) tg18_ble_connect(T, on); }
int t18g_ble_from_phone(const uint8_t *d, int n) { return T ? tg18_ble_from_phone(T, d, n) : 1; }
int t18g_ble_discoverable(void) { return T ? tg18_ble_discoverable(T) : 0; }
uint64_t t18g_cycles(void) { return T ? tg18_cycles(T) : 0; }
uint64_t t18g_idle_ticks(void) { return T ? tg18_cpu(T)->idle_cycles : 0; }
uint32_t t18g_tone_hz(void) { return T ? tg18_tone_hz(T) : 0; }
bool t18g_screen_on(void) { return T && tg18_power(T) && tg18_backlight(T) > 0; }
uint16_t *t18g_exchange_view(uint16_t *spare)
{
    if(!spare || !s_pic || s_published || !s_pic_delivered || !t18g_seamless())return NULL;
    uint16_t *done=s_pic;
    s_pic=spare;
    s_published=done;
    return done;
}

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
void t18g_set_cpu_k(int k) { if (T) tg18_set_cpu_k(T, k); }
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

bool t18g_checkpoint(void)
{
    if(!T || checkpoint || s_cow_fail)return false;
    uint32_t n=tg18_state_size(T);
    T18Checkpoint *c=heap_caps_malloc(sizeof(*c)+T18_SRAM_SIZE+n,MALLOC_CAP_SPIRAM);
    if(!c)return false;
    if(tg18_save_state(T,c->bytes,n)!=(int)n){free(c);return false;}
    memcpy(c->bytes+n,t18_sram,T18_SRAM_SIZE);
    memcpy(c->bank,s_cow,sizeof s_cow);
    c->written=s_written;
    checkpoint=c;
    return true;
}
void t18g_checkpoint_end(bool keep)
{
    T18Checkpoint *c=checkpoint;
    if(!c)return;
    checkpoint=NULL;
    frame_probe_reset();
    for(unsigned b=0;b<128;b++){
        if(s_cow[b]==c->bank[b])continue;
        free(keep?c->bank[b]:s_cow[b]);
        if(!keep){
            s_cow[b]=c->bank[b];
            t18_fblk[b]=s_cow[b]?s_cow[b]:s_orig[b];
            t18_search_banks[b]=0;
        }
    }
    if(!keep){
        uint32_t n=tg18_state_size(T);
        tg18_load_state(T,c->bytes,n);
        memcpy(t18_sram,c->bytes+n,T18_SRAM_SIZE);
        /* A cancelled transfer may have run translated code against
         * temporary RAM and COW banks. Drop all dependent state. */
        { void t18_idle_reset(void),t18_memo_reset(void);
          t18_idle_reset();t18_memo_reset(); }
#ifdef ESP_PLATFORM
        { void t18_xjit_reset(void);t18_xjit_reset(); }
#endif
        r64_new_boot();
        s_cow_fail=0;
        s_written=c->written;
    }
    free(c);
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
    if(nt<0 || (size_t)nt>=sizeof tmp)return false;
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
    if (!f) return false;
    SavHdr h;
    bool ok = fread(&h, sizeof h, 1, f) == 1 && h.magic == SAV_MAGIC && h.ver == SAV_VER && h.sram_len == T18_SRAM_SIZE
              && h.state_len == tg18_state_size(T) && h.nsec <= 128 * 16;
    if (ok && h.rom_fp != s_rom_fp) { ESP_LOGW(TAG, "T18: %s belongs to another ROM - not loaded", path); ok = false; }
    uint8_t *st = ok ? heap_caps_malloc(h.state_len, MALLOC_CAP_SPIRAM) : NULL;
    if (ok) ok = st && fread(st, 1, h.state_len, f) == h.state_len;
    /* read everything before changing anything: a short file leaves the fresh start as it is */
    uint8_t *ram = ok ? heap_caps_malloc(T18_SRAM_SIZE, MALLOC_CAP_SPIRAM) : NULL;
    if (ok) ok = ram && fread(ram, 1, T18_SRAM_SIZE, f) == T18_SRAM_SIZE;
    uint8_t *secs = ok && h.nsec ? heap_caps_malloc((size_t)h.nsec * (4 + SEC), MALLOC_CAP_SPIRAM) : NULL;
    if (ok && (!st || !ram || (h.nsec && !secs))) s_load_nomem = true;
    if (ok && h.nsec) ok = secs && fread(secs, 4 + SEC, h.nsec, f) == h.nsec;
    fclose(f);
    if (ok && tg18_load_state(T, st, h.state_len) != 0) ok = false;
    if (ok) {
        r64_new_boot();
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
        const uint8_t *blk[128]; for (int b = 0; b < 128; b++) blk[b] = s_base[b];   /* (the fix copies are freed by the reopen) */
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
