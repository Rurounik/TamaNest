// SPDX-License-Identifier: GPL-3.0-or-later
// P's synthetic RTC, including non-minute events and early input.
#include <assert.h>
#include <stdio.h>
#include "tc.h"
static uint32_t rs_fnv(const uint8_t *p,size_t n){(void)p;(void)n;return 0;}
#include "mix_pet.h"
#include "ps_sleep.h"

Emu *tc_mix_probe;
TcProf tc_prof;
volatile uint32_t tc_sleeps,tc_idle_events;
void (*tc_pc_hook)(uint32_t);
void (*tc_io_write_hook)(Emu *);
bool tc_mix_ir_enabled(const Emu *e){return e->ioram[0xe14]!=0;}
uint32_t periph_tone_hz(Emu *e){return e->ioram[0x1180];}
uint32_t periph_next(Emu *e){(void)e;return UINT32_MAX;}
uint32_t periph_rtc_get(Emu *e){(void)e;return 1800000000;}
void periph_tick(Emu *e,uint32_t n){(void)e;assert(n<=1770000000u);}
static Emu game, before;
static MixPreview b;
static unsigned calls,due;
uint32_t mem_read32(Emu *e,uint32_t addr)
{
    assert(e==&game && addr==0x02400000);return 0x024fdfe6;
}
void periph_rtc_ms(Emu *e)
{
    assert(e==tc_mix_probe && e->rtc_cyc==999);
    e->rtc_cyc=0;e->pending_irq=33;
}
bool tc_run(Emu *e,uint64_t to)
{
    assert(e==tc_mix_probe && e!=&game);
    if(e->pending_irq){
        e->pending_irq=0;
        if(++calls==due)e->lcd.disp_on=e->lcd.sleep_out=true;
        e->a0ram[5]++;
    }
    e->last_tick=e->cycles=to;
    return false;
}
static bool cancel(void){return calls>=3;}
int main(void)
{
    game.dev.ttbr_reset=0x02400000;
    game.halted=game.halt_hard=true;
    game.pc=0x0240bccc; game.cmu.mclk_hz=16384;
    game.ioram[0x1904]=7;game.ioram[0x277]=6;
    game.a0ram[0x12ac]=game.a0ram[0x12b4]=4;
    game.a0ram[0x12de]=2;
    before=game;
    for(unsigned phase=0;phase<1000;phase++){
        game=before;game.rtc_cyc=phase;uint64_t gns=999999-phase;
        due=1+phase%191;calls=0;
        unsigned ok=ps_event_run(&b,&game,gns,43200,NULL);
        assert(ok==due-1 && calls==due && !game.a0ram[5] && !game.lcd.disp_on && !tc_mix_probe);
        unsigned take=ok/2;
        int64_t left=ps_elapsed_ns(phase*1000000LL+gns,take+1)-1;
        calls=0;assert(ps_event_apply(&game,&b,gns,ok,&left)==take);
        assert(game.a0ram[5]==take && !game.lcd.disp_on && !tc_mix_probe);
        if(take)assert(left==999999999);
    }
    game=before;due=1000;calls=0;
    assert(ps_event_run(&b,&game,0,900,cancel)==8 && !tc_mix_probe);
    game.a0ram[0xdb3]=1;assert(!ps_event_ready(&game));
    game=before;game.ioram[0xb15]=1;assert(!ps_event_ready(&game));
    game=before;game.ioram[0x277]|=8;assert(!ps_event_ready(&game));
    game=before;game.ioram[0x1908]=2;assert(!ps_event_ready(&game));
    game=before;game.dev.ps_unit=1;assert(!ps_event_ready(&game));
    game=before;game.flash_busy=1;assert(!ps_event_ready(&game));
    game=before;game.pending_irq=1;assert(!ps_event_ready(&game));
    for(unsigned test=0;test<6;test++){
        game=before;
        MixNight n={0};
        game.a0ram[0x145a]=176;game.a0ram[0x145b]=4;
        assert(ps_refresh_step(&n,&game,0,false,true));
        game.a0ram[0x145a]++;
        assert(ps_refresh_step(&n,&game,1,true,true) && n.armed);
        if(test==5){assert(ps_refresh_press(&n,1) && !n.armed);continue;}
        game.a0ram[0x1455]=25;
        assert(ps_refresh_step(&n,&game,5000001,true,true));
        if(test==0){assert(ps_refresh_press(&n,4) && !n.hidden);continue;}
        if(test==1)game.ioram[0x1180]=1;
        if(test==2)game.a0ram[0x12b9]=1;
        if(test==3)game.a0ram[0x12ac]--;
        assert(!ps_refresh_step(&n,&game,test==4?10005000001ULL:6000000,true,true));
    }
    puts("P's: 1000 phase and early-wake cases, IR guards and panel release passed");
}
