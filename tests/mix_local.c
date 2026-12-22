#include <assert.h>
#include <stddef.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <sys/stat.h>
#include "tc.h"
#include "../components/pix/pix_cart.h"
#define PG_PAGES 252
#define SAVE_GRAM_BYTES (GRAM_W * GRAM_H * 2)
#define SAVE_POOL_BYTES (OVL_SLOTS * OVL_SIZE)
#define OSC3_4U 30000000u
#define EXT_RAM_BSS_ATTR
#define heap_caps_malloc(n,...) malloc(n)
#define ESP_LOGI(...)
#define ESP_LOGW(...)
#define ESP_LOGE(...)
#define pet_grab_colour(...)
static bool s_pg_on=true, s_pg_nomem_said, s_pg_snap_bad;
static uint32_t s_pg_snap_n;
static uint8_t *s_pg_snap[PG_PAGES];
static Emu guest, *s_emu=&guest;
static uint8_t rom[0x800000], s_ovl_pool[SAVE_POOL_BYTES];
static uint16_t s_gram[GRAM_H][GRAM_W];
static uint8_t s_snap[sizeof(Emu)+SAVE_POOL_BYTES+SAVE_GRAM_BYTES];
static void rom_path(char *out,size_t n,const char *file) { snprintf(out,n,"%s",file); }
#include "launcher.inc"

static uint32_t last_tone, changes, tones=2166136261u;
static void monitor(Emu *e)
{
    uint32_t hz=periph_tone_hz(e);
    if (hz!=last_tone) { changes++; last_tone=hz; tones=(tones^hz)*16777619u; }
}
static void begin(void)
{
    tc_init(&guest,rom,s_gram,s_ovl_pool,OVL_SLOTS);
    tc_big_erase=pg_big_erase;
    tc_ovl_evict=pg_evict;
}
static void run_ms(unsigned ms, int buttons)
{
    periph_buttons(&guest,buttons);
    uint64_t until=guest.cycles;
    while (ms--) {
        until+=guest.dev.osc3_hz/1000;
        while (guest.cycles<until) {
            uint64_t next=guest.cycles+20000;
            assert(!tc_run(&guest, next<until ? next : until));
        }
        periph_rtc_ms(&guest);
    }
    assert(!guest.stopped && !guest.flash_lost_writes);
}
static void press(int b) { run_ms(120,b); run_ms(380,0); }
static uint32_t pixels(void) { return rs_fnv((uint8_t *)s_gram,sizeof s_gram); }
/* Compare the completed display transactions, not a partially sent row
 * sampled at a fixed millisecond during an animation. */
static uint32_t windows, frames=2166136261u;
static void display(Emu *e,int x0,int y0,int x1,int y1)
{
    (void)e; (void)x0; (void)y0; (void)x1; (void)y1;
    frames=(frames^pixels())*16777619u;
    windows++;
}
static uint32_t flash_state(void)
{
    static uint8_t buf[sizeof rom];
    tc_rom_export(&guest,0,buf,sizeof buf);
    return rs_fnv(buf,sizeof buf);
}
static void roundtrip(void)
{
    uint32_t before=pixels(), flash=flash_state(), pc=guest.pc;
    uint32_t ram=rs_fnv(tc_mix_ram(&guest),32768);
    snap_capture();
    assert(!s_pg_snap_bad);
    memset(s_gram,0,sizeof s_gram);
    memset(s_ovl_pool,0,sizeof s_ovl_pool);
    for (unsigned k=0;k<PG_PAGES;k++) {
        free(tc_pg_page[k]);
        tc_pg_page[k]=NULL;
    }
    begin();
    for (unsigned k=0;k<s_pg_snap_n;k++)
        if (s_pg_snap[k]) memcpy(pg_page(k),s_pg_snap[k],OVL_SIZE);
    /* An R13 snapshot may have the panel BGR bit set. */
    s_snap[offsetof(Emu,lcd)+offsetof(__typeof__(guest.lcd),madctl)] |= 8;
    snap_restore(&guest,s_snap);
    assert(!(guest.lcd.madctl & 8));
    assert(guest.pc==pc && pixels()==before && flash_state()==flash);
    assert(rs_fnv(tc_mix_ram(&guest),32768)==ram);
}
static void synthetic(void)
{
    _Static_assert(sizeof(guest.t16)>=sizeof(guest.mix_timer),"save ABI");
    tc_profile_idl(&guest.dev); begin();
    assert(!tc_is_mix(&guest) && guest.ovl.mem[7]);
    tc_profile_mix(&guest.dev); begin();
    assert(guest.ovl.mem[3] && !guest.ovl.mem[4]);
    mem_write32(&guest,0x7ffe,0x12345678);
    assert(mem_read32(&guest,0x7ffe)==0x12345678);
    mem_write8(&guest,0xffff,0x5a);
    for (int i=0;i<8;i++) {
        uint32_t a=0x7f0000+i*OVL_SIZE;
        uint8_t value=0x80+i;
        assert(!tc_flash_erase(&guest,a));
        assert(!tc_flash_program(&guest,a,&value,1));
    }
    roundtrip();
    assert(s_pg_snap_n && mem_read8(&guest,0xffff)==0x5a);
    for (int i=0;i<8;i++) assert(mem_read8(&guest,0x027f0000+i*OVL_SIZE)==0x80+i);
    periph_rtc_set(&guest,1709164799u);
    for (int i=0;i<1000;i++) periph_rtc_ms(&guest);
    assert(periph_rtc_get(&guest)==1709164800u && periph_read8(&guest,0x300a07)==0x29);
    for (int b=1;b<=4;b*=2) {
        periph_buttons(&guest,b);
        assert((periph_read8(&guest,0x300302)&28)==(28^(b<<2)));
    }
    puts("PASS bank boundary, eight flash sectors, paged snapshot, RTC leap day and A/B/C");
}
int main(int argc,char **argv)
{
    if (argc==1) { synthetic(); return 0; }
    FILE *f=fopen(argv[1],"rb");
    assert(f && fread(rom,1,sizeof rom,f)==sizeof rom && fgetc(f)==EOF);
    fclose(f);
    RomInfo info;
    rom_identify(argv[1],&info);
    assert(info.known && info.family==2 && info.m==M_MIX);
    assert(rom_base(argv[1])==M_MIX && !strcmp(rom_folder_of(argv[1]),"MIX"));
    rom_profile(argv[1],&guest.dev);
    assert(tc_is_mix(&guest) && !guest.dev.nfc_pn512 && tc_cyc_word==1);
    char title[24];
    rom_display_name(argv[1],title,sizeof title);
    begin();
    if (getenv("MIX_VERIFY")) tc_hle_mode=2;
    tc_io_write_hook=monitor;
    tc_lcd_done_hook=display;
    assert(guest.pc==info.rv);
    run_ms(9500,0);
    assert(guest.lcd.sleep_out && guest.lcd.disp_on && guest.lcd_writes>150000);
    assert(!(guest.lcd.madctl & 8));
    uint32_t first=pixels();
    press(1);
    assert(first!=pixels());
    for (int i=0;i<7;i++) press(2);
    assert(guest.lcd_writes>500000);
    roundtrip();
    for (int i=7;i<32;i++) press(2);
    run_ms(8000,0);
    uint32_t egg=pixels();
    uint32_t t=periph_rtc_get(&guest);
    assert(t && guest.lcd_writes>1500000);
    run_ms(68000,0);
    assert(periph_rtc_get(&guest)==t+68);
    roundtrip();
    uint32_t before=pixels();
    run_ms(120,1); run_ms(500,0);
    assert(before!=pixels());
    uint32_t menu=pixels();
    run_ms(120,1); run_ms(450,0);
    run_ms(120,2); run_ms(700,0);
    run_ms(120,2); run_ms(700,0);
    run_ms(120,2); run_ms(600,0);
    uint32_t feed_start=windows;
    run_ms(6500,0);
    press(4);
    run_ms(800,0);
    assert(menu!=pixels() && guest.lcd_writes>3000000);
    assert(feed_start && windows>feed_start);
    printf("CHECK %08x %08x %u %08x %08x\n",egg,menu,windows,frames,tones);
    printf("Native %u  verified %u  different %u  cycle deviations %u  fallback %u  tone changes %u\n",
           tc_hle.done,tc_hle.match,tc_hle.mismatch,tc_hle.cyc_mismatch,tc_hle.bail,changes);
    fflush(stdout);
    assert(changes && !(guest.lcd.madctl & 8));
    if (tc_hle_mode==2) assert(tc_hle.match && !tc_hle.mismatch);
    else assert(tc_hle.done);
    printf("PASS %-17s %08x  LCD writes %llu  lost writes %u  two snapshot restores\n",
           title,info.rv,(unsigned long long)guest.lcd_writes,guest.flash_lost_writes);
}
