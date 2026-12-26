// SPDX-License-Identifier: GPL-3.0-or-later
// cc -std=gnu17 -DTC_HOST -Icomponents/tama_core tests/ps_accessories.c -o /tmp/testps && /tmp/testps
// Test the actual LCD controller with synthetic pixels. No ROM or SDK needed.
#include <assert.h>
#include <stddef.h>
#include "tc.h"
#include "../main/ps_visit.h"

static Emu machine;
static TcPsState state;
TcPsState *tc_ps_state=&state;
static uint32_t commits, g_lcd_px, g_lcd_full, g_lcd_2c;
uint32_t g_lcd_wdone;
static uint32_t descriptor[4];

/* Standalone fixture for a saved page with no direct block mapping. */
static uint8_t page[8192];
static unsigned exports;
void tc_rom_export(Emu *e,uint32_t off,uint8_t *dst,uint32_t n)
{
    assert(e==&machine && off<e->dev.rom_size && n<=e->dev.rom_size-off);
    exports++;
    while (n--) {
        const uint8_t *blk=e->rom_blk[off>>16];
        *dst++=blk ? blk[off&0xffff] : page[off&8191];
        off++;
    }
}

static uint32_t ioram_r32(Emu *e,uint32_t a)
{
    assert(a>=0x300000 && a-0x300000<=IORAM_MAX-4);
    uint32_t word;
    memcpy(&word,e->ioram+(a-0x300000),4);
    return word;
}
uint32_t mem_read32(Emu *e,uint32_t a)
{
    assert(e==&machine && a>=0x84000 && a<=0x8400c && !(a&3));
    return descriptor[(a-0x84000)/4];
}
static void mark_all(Lcd *l) { assert(l==&machine.lcd); }
static void publish(Emu *e,int x,int y,int r,int b)
{
    assert(e==&machine && x==0 && y==0 && r==GRAM_W-1 && b==GRAM_H-1);
    commits++;
}
void (*tc_lcd_done_hook)(Emu *,int,int,int,int)=publish;
#include "tc_ps_lcd.inc"

static void reg(unsigned cmd,unsigned value)
{
    machine.lcd.cmd=cmd;
    ps_lcd_write(&machine,value>>8);
    ps_lcd_write(&machine,value);
}
static void window(int x,int y,int w,int h)
{
    reg(0x36,TC_PS_H-1-y);
    reg(0x37,TC_PS_H-y-h);
    reg(0x38,x+w-1);
    reg(0x39,x);
    reg(0x20,TC_PS_H-1-y);
    reg(0x21,x);
    machine.lcd.cmd=0x22;
}
static void put(unsigned off,uint32_t word) { memcpy(machine.ioram+off,&word,4); }
static void designer_overlay(void)
{
    static uint16_t copy[TC_PS_H][TC_PS_W];
    static uint8_t block[65536];
    for (unsigned i=1;i<sizeof pd_words/sizeof pd_words[0];i++)
        assert(pd_words[i-1].key<pd_words[i].key);
    assert(!strcmp(pd_lookup(0x95351174u),"SEND"));

    pd_clear();
    memset(state.frame,0xff,sizeof state.frame);
    memcpy(copy,state.frame,sizeof copy);
    pd_record(21,19,0x0206465c);
    pd_record(40,19,0x020673ac);
    pd_record(59,19,0x0206659c);
    pd_record(166,132,0x0228ab6c);
    tc_pd_overlay(copy);
    assert(!memcmp(copy,state.frame,sizeof copy)); /* unfinished frame */
    pd_end_frame(true);
    tc_pd_overlay(copy);
    assert(memcmp(copy[29],state.frame[29],sizeof copy[29]));
    assert(copy[136][170]==PD_BLUE && state.frame[136][170]==0xffff);
    pd_record(12,39,0x02355218);
    pd_end_frame(true);
    memcpy(copy,state.frame,sizeof copy);
    tc_pd_overlay(copy);
    assert(copy[136][170]==PD_BLUE); /* cursor blink preserves the last menu */

    pd_clear();
    machine.rom_blk[0x48]=block;
    block[0x5010]=1; block[0x5011]=0x3b; block[0x5012]=0x29;
    pd_line(&machine,6,7,0x0248fff5); /* crosses a bank */
    assert(pd_count==0);
    pd_line(&machine,6,7,0x02485010);
    assert(pd_count==3);
    pd_end_frame(true);
    memcpy(copy,state.frame,sizeof copy);
    tc_pd_overlay(copy);
    assert(memcmp(copy[7],state.frame[7],sizeof copy[7]));
    for (unsigned i=0;i<=PD_CAP;i++) pd_record(0,0,0x0228ab6c);
    pd_end_frame(true);
    assert(!pd_ready);
    pd_clear();
    machine.rom_blk[0x48]=NULL;
}

static void unrelated_visit(void)
{
    static uint8_t other[65536];
    memset(&machine,0,sizeof machine);
    machine.halted=true;
    machine.pc=0x025166bcu; machine.sp=0x4eb4;
    machine.r[1]=0xe58u;
    machine.dev.rom_base=0x02000000u; machine.dev.rom_size=0x800000u;
    machine.dev.ttbr_reset=0x02400000u;
    uint32_t slots[]={0,46,0x0250f766u,0,0xe30u,0x02501222u};
    memcpy(machine.a0ram+machine.sp,slots,sizeof slots);
    machine.flash_busy=1;
    assert(ps_visit_finish(&machine)==PS_VISIT_PENDING);
    machine.flash_busy=0;
    machine.ioram[0xb15]=1;
    assert(ps_visit_finish(&machine)==PS_VISIT_PENDING);
    machine.ioram[0xb15]=0;
    assert(!ps_visit_code(&machine,0x7ffffe,5,0));
    assert(!ps_visit_code(&machine,0x50f75e,49,0));
    assert(!ps_visit_code(&machine,0x50f75e,0,0));
    assert(exports==0);
    memcpy(page+0x175e,"hello",5);
    assert(ps_visit_code(&machine,0x50f75e,5,0x4f9f2cabu));
    assert(ps_visit_finish(&machine)==PS_VISIT_UNKNOWN_CODE);
    assert(exports==2);
    machine.rom_blk[0x50]=machine.rom_blk[0x51]=other;
    assert(!ps_visit_code(&machine,0x50f75e,5,0x4f9f2cabu));
    assert(ps_visit_finish(&machine)==PS_VISIT_UNKNOWN_CODE);
    assert(!memcmp(machine.a0ram+machine.sp,slots,sizeof slots));
    machine.rom_blk[0x50]=machine.rom_blk[0x51]=NULL;
}

int main(void)
{
    _Static_assert(sizeof(DeviceProfile)==72,"pre-accessory save layout");
    _Static_assert(offsetof(DeviceProfile,ps_unit)==71,"former padding byte");
    machine.dev.lcd_data_addr=0x600001;
    machine.dev.ps_unit=TC_PS_STATION;
    reg(3,0x1028);
    put(0x1100,0x84000);
    descriptor[1]=TC_PS_PIXELS*2;
    descriptor[2]=0x109744;
    descriptor[3]=machine.dev.lcd_data_addr;
    window(0,0,TC_PS_W,TC_PS_H);
    for (unsigned i=0;i<TC_PS_PIXELS;i++) {
        state.ram[0x9744+2*i]=i>>8;
        state.ram[0x9745+2*i]=i;
    }
    tc_ps_dma(&machine);
    assert(commits==1 && g_lcd_full==1);
    for (unsigned y=0;y<TC_PS_H;y++) for (unsigned x=0;x<TC_PS_W;x++)
        assert(state.frame[y][x]==y*TC_PS_W+x);

    // The station also uses overlapping tiles and narrow overlays.
    window(26,29,43,112);
    descriptor[1]=9632;
    tc_ps_dma(&machine);
    assert(commits==2 && g_lcd_full==1);
    for (int y=0;y<TC_PS_H;y++) for (int x=0;x<TC_PS_W;x++) {
        int rect=x>=26 && x<69 && y>=29 && y<141;
        assert(state.frame[y][x]==(rect?(y-29)*43+x-26:y*TC_PS_W+x));
    }
    descriptor[1]--;
    tc_ps_dma(&machine);
    descriptor[1]++;
    descriptor[2]=0x13fffe;
    tc_ps_dma(&machine);
    put(0x1100,0x84ff4);
    tc_ps_dma(&machine);
    assert(commits==2);

    // Designer uses the opposite red/blue order and direct DMA registers.
    machine.dev.ps_unit=TC_PS_DESIGNER;
    reg(3,0x28);
    window(1,2,2,1);
    put(0x1120,4);
    put(0x1124,0x100000);
    put(0x1128,machine.dev.lcd_data_addr);
    state.ram[0]=0xf8;
    state.ram[3]=0x1f;
    tc_ps_dma(&machine);
    assert(commits==3 && state.frame[2][1]==0x001f && state.frame[2][2]==0xf800);
    window(0,1,2,2);
    reg(0x22,0x1f); reg(0x22,0x7e0); reg(0x22,0xf800);
    assert(commits==3);
    reg(0x22,0xffff);
    assert(commits==4 && state.frame[1][0]==0xf800 && state.frame[1][1]==0x7e0);
    assert(state.frame[2][0]==0x1f && state.frame[2][1]==0xffff);
    reg(7,3); reg(0x10,0);
    assert(commits==5 && machine.lcd.disp_on && machine.lcd.sleep_out);
    designer_overlay();
    unrelated_visit();
    return 0;
}
