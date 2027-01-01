// SPDX-License-Identifier: GPL-3.0-or-later
// S1C33 colour RTC, including non-minute events and early input.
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
static uint32_t reset=0x024fdfe6;
uint32_t mem_read32(Emu *e,uint32_t addr)
{
    assert(e==&game && addr==game.dev.ttbr_reset);return reset;
}
static bool serial_idle=true;
bool tc_ir_uart_idle(Emu *e){(void)e;return serial_idle;}
bool tc_ir_gpio_idle(Emu *e){return serial_idle && !(e->ioram[0x274]&0x80);}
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
        int64_t left=ps_elapsed_ns(phase*1000000LL+gns,take+1,game.cmu.mclk_hz)-1;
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
        assert(ps_refresh_step(&n,&game,0,false,true,COLOR_RTC_PS));
        game.a0ram[0x145a]++;
        assert(ps_refresh_step(&n,&game,1,true,true,COLOR_RTC_PS) && n.armed);
        if(test==5){assert(ps_refresh_press(&n,1) && !n.armed);continue;}
        game.a0ram[0x1455]=25;
        assert(ps_refresh_step(&n,&game,5000001,true,true,COLOR_RTC_PS));
        if(test==0){assert(ps_refresh_press(&n,4) && !n.hidden);continue;}
        if(test==1)game.ioram[0x1180]=1;
        if(test==2)game.a0ram[0x12b9]=1;
        if(test==3)game.a0ram[0x12ac]--;
        assert(!ps_refresh_step(&n,&game,test==4?10005000001ULL:6000000,true,true,COLOR_RTC_PS));
    }
    for(unsigned plus=0;plus<=1;plus++){
        game=before;
        game.dev.nfc_pn512=true;
        const ColorRtc kind=plus?COLOR_RTC_4UP:COLOR_RTC_4U;
        game.pc=plus?0x0240adc0:0x0240acfc;
        unsigned h=plus?0x11a1:0x12a9,phase=plus?0x1426:0x151a,comm=plus?0xe84:0xf8c;
        reset=plus?0x024c680a:0x024f6256;
        assert(!ps_event_run(&b,&game,0,100,NULL));
        reset=plus?0x024f6256:0x024c680a;
        assert(color_rtc_kind(&game,reset)==kind);
        game.a0ram[comm]=1;assert(!ps_event_ready(&game));
        game.a0ram[comm]=0;
        game.ioram[0xb15]=1;assert(!ps_event_ready(&game));
        game.ioram[0xb15]=0;
        game.a0ram[h]=6;game.a0ram[h+7]=95;game.a0ram[h+0x41]=3;
        game.a0ram[phase+4]=176;game.a0ram[phase+5]=4;
        before=game;
        for(unsigned t=0;t<1000;t++){
            game=before; game.rtc_cyc=t;
            uint64_t ns=(999-t)*1000u+999;
            calls=0;due=1+t%197;
            unsigned n=ps_event_run(&b,&game,ns,900,NULL);
            assert(n==due-1 && calls==due && !game.a0ram[5] && !tc_mix_probe);
            int64_t rest=ps_elapsed_ns(t*1000000LL+ns,n/2+1,game.cmu.mclk_hz)-1;
            calls=0;
            assert(ps_event_apply(&game,&b,ns,n,&rest)==n/2 && game.a0ram[5]==n/2);
            assert(!game.lcd.disp_on && !tc_mix_probe);
        }
        for(unsigned t=0;t<10;t++){
            game=before; MixNight hold={0};
            assert(ps_refresh_step(&hold,&game,0,false,true,kind));
            game.a0ram[phase+4]=game.a0ram[phase+5]=0;
            assert(ps_refresh_step(&hold,&game,5000000,true,true,kind));
            if(t<3){assert(ps_refresh_press(&hold,1<<t));continue;}
            game.a0ram[phase-1]=25;
            game.ioram[0xb15]=1;  // routine PN512 UART while awake
            assert(ps_refresh_step(&hold,&game,8000000,true,true,kind) && hold.hidden);
            if(t==3)game.ioram[0x1180]=1;
            if(t==4)game.a0ram[comm]=1;
            if(t==5)game.a0ram[h+7]--;
            if(t==6)game.a0ram[h+12]=0x40;
            if(t==7)game.a0ram[h+23]=1;
            assert(!ps_refresh_step(&hold,&game,t==8?9000000000ULL:10000000,t!=9,true,kind));
        }
    }
    for(unsigned i=COLOR_RTC_ID;i<COLOR_RTC_COUNT;i++){
        const ColorRtc kind=(ColorRtc)i;
        const ColorRtcProfile *profile=&color_clocks[i];
        const unsigned h=profile->hunger, phase=profile->phase;
        game=(Emu){0};
        const bool gpio=i>=COLOR_RTC_PLUS;
        game.dev.ir_gpio=gpio;
        game.dev.ir_gpio_rx_bit=gpio?5:0;
        game.dev.debug_strap_high=i==COLOR_RTC_PLUS;
        game.dev.ttbr_reset=(i<=COLOR_RTC_IDM || gpio) ? 0xc00000u:0x2400000u;
        game.pc=profile->halt;
        game.halted=game.halt_hard=true;
        game.cmu.mclk_hz=gpio?32768:16384;game.ioram[0x1904]=7;game.ioram[0x277]=6;
        // No P's or 4U address is meaningful on these ROMs.
        game.a0ram[0xdb3]=game.a0ram[0xf8c]=game.a0ram[0xe84]=1;
        game.dstram[h]=3;game.dstram[h+7]=6;
        game.dstram[h+(!gpio && i>=COLOR_RTC_IDL_15?0x31:0x2d)]=2;
        game.dstram[phase+4]=gpio?16:176;game.dstram[phase+5]=gpio?14:4;
        reset=profile->reset;
        assert(color_rtc_kind(&game,reset)==kind && ps_event_ready(&game));
        before=game;
        game.pc=reset+0x352;assert(!ps_event_ready(&game)); // clock transition
        game=before;game.dev.ir_gpio=!gpio;assert(!ps_event_ready(&game));
        game=before;game.cmu.mclk_hz=gpio?16384:32768;assert(!ps_event_ready(&game));
        if(gpio){
            game=before;game.ioram[0x274]=0x80;assert(!ps_event_ready(&game));
            game=before;game.dev.ir_gpio_rx_bit=3;assert(!ps_event_ready(&game));
            game=before;game.dev.debug_strap_high^=1;assert(!ps_event_ready(&game));
            game=before;game.pc=0xc37b10;assert(ps_event_ready(&game)==(kind==COLOR_RTC_PLUS));
            game.pc=0xc37b12;assert(ps_event_ready(&game)==(kind==COLOR_RTC_PLUS));
            game=before;game.dstram[phase+4]=176;game.dstram[phase+5]=4;
            MixNight hold={0};assert(!ps_refresh_step(&hold,&game,0,false,true,kind));
            game=before;game.dstram[h+0x2d]=5;
            assert(ps_refresh_step(&hold,&game,0,false,true,kind));
            game.dstram[h+0x2d]=6;
            assert(!ps_refresh_step(&hold,&game,1,false,true,kind));
        }
        game=before;game.dev.nfc_pn512=true;assert(!ps_event_ready(&game));
        game=before;game.dev.ttbr_reset^=1;assert(!ps_event_ready(&game));
        game=before;game.ioram[0xb15]=1;assert(!ps_event_ready(&game));
        game=before;serial_idle=false;assert(!ps_event_ready(&game));
        serial_idle=true;reset++;assert(!ps_event_ready(&game));reset--;
        for(unsigned t=0;t<1000;t++){
            game=before;game.rtc_cyc=t;
            uint64_t ns=999999-t;
            calls=0;due=2+t%151;
            unsigned n=ps_event_run(&b,&game,ns,900,NULL);
            assert(n==due-1 && calls==due && !tc_mix_probe && !game.a0ram[5]);
            int64_t left=ps_elapsed_ns(t*1000000LL+ns,n/2+1,game.cmu.mclk_hz)-1;calls=0;
            assert(ps_event_apply(&game,&b,ns,n,&left)==n/2);
            assert(game.a0ram[5]==n/2 && !game.lcd.disp_on && !tc_mix_probe);
        }
        for(unsigned t=0;t<11;t++){
            game=before;MixNight hold={0};
            assert(ps_refresh_step(&hold,&game,0,false,true,kind));
            game.dstram[phase+4]++;
            assert(ps_refresh_step(&hold,&game,1,true,true,kind));
            game.dstram[phase-1]=25;
            assert(ps_refresh_step(&hold,&game,3000000,true,true,kind) && hold.hidden);
            if(gpio && t==9){
                game.dstram[phase+4]=7;game.dstram[phase+5]=0;
                game.dstram[phase-1]=31;
                MixNight saved=hold;
                uint64_t late=hold.until_ns+182000000;
                assert(ps_refresh_step(&hold,&game,late,true,true,kind)==(kind==COLOR_RTC_PLUS));
                if(kind==COLOR_RTC_PLUS){
                    assert(ps_refresh_step(&hold,&game,saved.until_ns+312000000,true,true,kind));
                    assert(ps_refresh_press(&hold,2));
                    hold=saved;game.dstram[phase+4]=8;
                    assert(!ps_refresh_step(&hold,&game,late,true,true,kind));
                    hold=saved;game.dstram[phase+4]=7;game.ioram[0x274]=0x80;
                    assert(!ps_refresh_step(&hold,&game,late,true,true,kind));
                    hold=saved;game.ioram[0x274]=0;game.ioram[0x1180]=1;
                    assert(!ps_refresh_step(&hold,&game,late,true,true,kind));
                    hold=saved;game.ioram[0x1180]=0;game.dstram[phase-1]=30;
                    assert(!ps_refresh_step(&hold,&game,late,true,true,kind));
                    hold=saved;game.dstram[phase-1]=31;
                    assert(!ps_refresh_step(&hold,&game,saved.until_ns+1000000000,true,true,kind));
                }
                continue;
            }
            if(t<3){assert(ps_refresh_press(&hold,1<<t));continue;}
            if(t==3)game.ioram[0x1180]=1;
            if(t==4)serial_idle=false;
            if(t==5)game.dstram[h+7]--;
            if(t==6)game.dstram[h+12]=1;
            if(t==7)game.dstram[h+23]=1;
            if(t==8)game.ioram[0x277]|=8;
            assert(!ps_refresh_step(&hold,&game,t==9?11000000000ULL:4000000,t!=10,true,kind));
            serial_idle=true;
        }
    }
    puts("P's, 4U, iD, iD L, Plus Color and Hexagontchi: 12000 RTC phases, early wakes, communication and panel guards passed");
}
