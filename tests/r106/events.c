// SPDX-License-Identifier: GPL-3.0-or-later
// Synthetic m!x idle ISR. Exercise the production planner without a cartridge.
#include <assert.h>
#include <stdio.h>
#include "tc.h"
static uint32_t rs_fnv(const uint8_t *p,size_t n){(void)p;(void)n;return 0;}
#include "mix_pet.h"
#include "mix_event.h"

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

static const MixPet pet={0,0,0x1504,0x193e,0x2b9c,0xc0ec,0x8d2c};
static Emu live,before;
static MixPreview preview;
static uint8_t pool[OVL_SLOTS*OVL_SIZE];
static unsigned alarm, transition;
void periph_rtc_ms(Emu *e)
{
    if(++e->rtc_cyc<1000)return;
    e->rtc_cyc=0;
    e->pending_irq=33;
    unsigned s=e->ioram[0x1910];
    s=((s>>4)*10+(s&15)+1)%60;
    e->ioram[0x1910]=(s/10)*16+s%10;
}
bool tc_run(Emu *e,uint64_t until)
{
    assert(e==tc_mix_probe && e!=&live && tc_mix_ram(e)!=tc_mix_ram(&live));
    e->last_tick=e->cycles=until;
    if(!e->pending_irq)return false;
    e->pending_irq=0;
    tc_sleeps++;
    uint8_t *p=e->a0ram+pet.param;
    p[0x79]=(p[0x79]+1)%60;
    uint8_t *s=e->a0ram+pet.seconds;
    if(!(p[0x16]&0x10)){
        *s=(*s+1)%60;
        if(!*s)p[0x1c]++;
    }
    if(transition && p[0x79]==transition){
        p[0x16]=0;
        e->pc=0x02000000+pet.room_halt;
    }
    if(s[6])s[6]--;
    mix_event_call(e,&pet,mix_call_counter(e,&pet)+1);
    if(p[0x1c]>=alarm){
        tc_mix_ram(e)[16]=42;
        e->stopped=true;
    }
    return e->stopped;
}
// R108: do not confer pet or menu privileges on the terminal wait.
// The RTC and repaint counter still advance. The pet divider must not.
static void final_wait(void)
{
    live.pc=0x02000000+pet.ghost_halt;
    live.ioram[0x1910]=0;
    live.a0ram[pet.seconds]=0;
    live.a0ram[pet.param+0x79]=0;
    live.a0ram[pet.param+0x1c]=0;
    mix_event_call(&live,&pet,0);
    assert(!mix_event_ready(&live,&pet));
    live.a0ram[pet.param+0x16]=0x9d;
    assert(mix_event_ready(&live,&pet));
    assert(!mix_pet_valid(&live,&pet) && !mix_care(&live,&pet));
    assert(mix_sleep_plan(&live,&pet,0,0,0,0,10).wake_us>0);
    before=live;
    transition=1;
    assert(!mix_event_run(&preview,&live,&pet,0,43200,NULL));
    assert(!memcmp(&live,&before,sizeof live));
    transition=0;
    assert(mix_event_run(&preview,&live,&pet,0,43200,NULL)==43200);
    assert(!memcmp(&live,&before,sizeof live) && !tc_mix_probe);
    assert(preview.redraws==43200/1201);
    mix_event_apply(&live,&preview);
    assert(live.a0ram[pet.seconds]==0 && mix_call_counter(&live,&pet)==43200%1201);
    assert(live.a0ram[pet.param+0x16]==0x9d && live.a0ram[pet.param+0x1c]==0);
    assert(!mix_pet_valid(&live,&pet));
    live.a0ram[pet.param+0x16]=0x1d;
    assert(mix_event_ready(&live,&pet));
    live.lcd.disp_on=live.lcd.sleep_out=true;
    assert(!mix_event_ready(&live,&pet) && !mix_at_home(&live,&pet));
    live.lcd.disp_on=false;
    live.ioram[0x1180]=1;
    assert(!mix_event_ready(&live,&pet));
    live.ioram[0x1180]=0;
    live.a0ram[pet.seconds+6]=2;
    assert(!mix_event_ready(&live,&pet));
    live.a0ram[pet.seconds+6]=0;
    live.a0ram[pet.seconds-3]|=0x20;
    assert(!mix_event_ready(&live,&pet));
    live.a0ram[pet.seconds-3]&=~0x20;
    assert(mix_event_ready(&live,&pet));
    live.pc=0x02000000+pet.room_halt;
    assert(!mix_event_ready(&live,&pet));
    assert(!mix_sleep_plan(&live,&pet,0,0,0,0,10).wake_us);
    assert(!mix_event_ready(&live,NULL));
    puts("PASS R108 m!x ghost HALT, RTC, transitions and guard conditions");
}
int main(void)
{
    live.dev.ttbr_reset=0x02000000;
    live.dev.osc3_hz=30000000;
    live.pc=0x02000000+pet.room_halt;
    live.halt_hard=live.halted=true;
    live.a0ram[pet.param+0x52]=2;
    live.ioram[0x1904]=5;
    for(unsigned i=0;i<MIX_SLOTS;i++)live.ovl.mem[i]=pool+i*OVL_SIZE;
    live.rtc_cyc=643;
    for(unsigned i=0;i<60;i++){
        live.a0ram[pet.seconds]=i;
        live.a0ram[pet.seconds+6]=7;
        mix_event_call(&live,&pet,1141+i);
        before=live;
        alarm=1;
        unsigned n=mix_event_run(&preview,&live,&pet,300000,43200,NULL);
        assert(n==59-i && !memcmp(&live,&before,sizeof live));
        assert(!tc_mix_probe && !tc_sleeps && !tc_mix_ram(&live)[16]);
        assert(mix_event_elapsed(50000,643300000,597357699999LL)==597);
        assert(mix_event_elapsed(50000,643300000,597357700000LL)==598);
    }
    live.a0ram[pet.seconds]=0;
    alarm=200;
    mix_event_call(&live,&pet,0);
    assert(mix_event_run(&preview,&live,&pet,0,43200,NULL)==11999);
    assert(mix_event_run(&preview,&live,&pet,0,7341,NULL)==7341);
    assert(preview.redraws==6);
    mix_event_apply(&live,&preview);
    assert(mix_call_counter(&live,&pet)==135 && live.a0ram[pet.seconds]==21);
    assert(live.a0ram[pet.param+0x1c]==122 && live.ovl.mem[0]==pool);
    assert(!live.fw_len && live.rtc_cyc==1);
    live.ioram[0xe14]=1;
    assert(!mix_event_ready(&live,&pet));
    live.ioram[0xe14]=0;
    live.pending_irq=33;
    assert(!mix_event_ready(&live,&pet));
    live.pending_irq=0;
    live.btn_mask=2;
    assert(!mix_event_ready(&live,&pet));
    live.btn_mask=0;
    live.pc+=2;
    assert(!mix_event_ready(&live,&pet));
    final_wait();
    puts("PASS m!x RTC phases, simultaneous events, isolated preview, early wake, guards");
}
