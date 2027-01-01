// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "mix_minute.h"

/* m!x room scheduler. A preview may read the cartridge, never advance
 * the live pet. Throw it away on a key and recompute just the elapsed
 * prefix. No extra fields in Emu or in the SD save format. */
typedef struct {
    Emu cpu;
    TcProf prof;
    uint8_t pool[OVL_SLOTS * OVL_SIZE];
    unsigned redraws, ticks;
} MixPreview;

#define MIX_EVENT_LIMIT (12u * 3600u)
#define MIX_SECOND_NS INT64_C(1000000000)

static bool mix_event_ready(Emu *e,const MixPet *m)
{
    bool room=mix_pet_valid(e,m) && mix_room(e,m) && e->pc==0x02000000u+m->room_halt;
    return (room || mix_ghost_idle(e,m)) && mix_sleep_quiet(e) && mix_sleep_halted(e) &&
        e->cycles==e->last_tick && !e->flash_state && !e->flash_autoselect &&
        e->dev.osc3_hz==30000000 && (!e->cmu.mclk_hz || e->cmu.mclk_hz==30000000) &&
        e->ovl.mem[0] && e->rtc_cyc<1000 && (e->ioram[0x1904]&13)==5 &&
        !(e->ioram[0x1908]&2) && !(e->ioram[0x190c]&1) &&
        (e->ioram[0x1910]&15)<=9 && e->ioram[0x1910]<=0x59 &&
        mix_call_counter(e,m)<=1200;
}

static void mix_event_call(Emu *e,const MixPet *m,unsigned k)
{
    e->a0ram[m->seconds+4]=(uint8_t)k;
    e->a0ram[m->seconds+5]=(uint8_t)(k>>8);
}

/* Both minute boundaries run the real interrupt handler, as do all
 * active short countdowns. Only the interior of a proven quiet run
 * advances arithmetically. Leave its last IRQ to the ROM as well. */
static unsigned mix_event_span(Emu *e,const MixPet *m,unsigned left)
{
    const uint8_t *p=e->a0ram+m->param;
    unsigned sec=e->ioram[0x1910], pet=e->a0ram[m->seconds];
    sec=(sec>>4)*10+(sec&15);
    if(p[0x79]!=sec || e->a0ram[m->seconds+6] ||
       (p[0x26] && (e->a0ram[m->sleep]!=4 || p[0x52]<2)))return 0;
    unsigned n=59-(sec>pet?sec:pet);
    unsigned call=1200-mix_call_counter(e,m);
    if(n>call)n=call;
    return n<left?n:left;
}

static void mix_event_skip(Emu *e,const MixPet *m,unsigned n)
{
    unsigned sec=(e->a0ram[m->param+0x79]+=n);
    e->ioram[0x1910]=(uint8_t)((sec/10)*16+sec%10);
    // The ghost ISR advances wall time and the periodic call counter,
    // but its pet minute divider stays frozen at zero.
    if(!(e->a0ram[m->param+0x16]&0x10))e->a0ram[m->seconds]+=n;
    mix_event_call(e,m,mix_call_counter(e,m)+n);
    uint32_t cycles=30000000u*n;
    e->cycles+=cycles;
    periph_tick(e,cycles);
    e->last_tick=e->cycles;
}

typedef bool (*MixStop)(void);

/* Each successful iteration ends exactly 1 ms beyond an RTC edge.
 * The probe bus accepts only the RTC read latch and IRQ acknowledge.
 * LCD, audio, flash, IR and clock writes stop the preview before I/O.
 * A transition or an unfamiliar return PC is also a wake deadline. */
static __attribute__((noinline)) unsigned mix_event_run(MixPreview *buf,Emu *live,
        const MixPet *m,uint64_t gns,unsigned limit,MixStop stop)
{
    buf->redraws=buf->ticks=0;
    if(!limit || limit>MIX_EVENT_LIMIT || tc_mix_probe || tc_io_write_hook ||
       tc_pc_hook || !mix_event_ready(live,m) || !periph_rtc_get(live))return 0;
    Emu *e=&buf->cpu;
    memcpy(e,live,sizeof *e);
    memcpy(buf->pool,live->ovl.mem[0],sizeof buf->pool);
    for(unsigned i=0;i<MIX_SLOTS;i++)e->ovl.mem[i]=buf->pool+i*OVL_SIZE;
    e->fw_len=0;
    e->fw_lo=UINT32_MAX;
    buf->prof=tc_prof;
    uint32_t sleeps=tc_sleeps, idle=tc_idle_events;
    tc_mix_probe=e;
    unsigned done=0;
    uint32_t phase=live->rtc_cyc*1000000u+(uint32_t)(gns%1000000);
    uint32_t pet=m->param;
    while(done<limit){
        if(stop && !(buf->ticks&15) && stop())break;
        unsigned span=done?mix_event_span(e,m,limit-done):0;
        if(span>1)mix_event_skip(e,m,span-1);
        /* Test a periodic room repaint without its display request.
         * If another event shares this second the normal live handler
         * will still run, with the ORIGINAL counter and all side effects. */
        bool repaint=mix_call_counter(e,m)==1200;
        if(repaint)mix_event_call(e,m,1199);
        uint8_t care=e->a0ram[pet+12], stage=e->a0ram[pet+0x52];
        tc_run(e,e->cycles+((1000000000u-phase)*30ULL+999)/1000);
        e->rtc_cyc=999;
        periph_rtc_ms(e);
        tc_run(e,e->cycles+30000);
        periph_rtc_ms(e);
        buf->ticks++;
        if(!mix_event_ready(e,m) || e->pc!=live->pc || e->rtc_cyc!=1 ||
           e->a0ram[pet+0x52]!=stage || (e->a0ram[pet+12]&~care))break;
        if(repaint){
            if(mix_call_counter(e,m)!=1200)break;
            mix_event_call(e,m,0);
            buf->redraws++;
        }
        phase=1000000;
        done+=span?span:1;
    }
    tc_mix_probe=NULL;
    tc_prof=buf->prof;
    tc_sleeps=sleeps;
    tc_idle_events=idle;
    return done;
}

/* Commit only an entirely verified elapsed prefix. Restore ALL live
 * pointers before publishing it. No speculative pixels or flash pages. */
static void mix_event_apply(Emu *live,MixPreview *buf)
{
    Emu *e=&buf->cpu;
    e->fw_ptr=NULL;
    e->fw_len=0;
    e->fw_lo=UINT32_MAX;
    for(unsigned i=0;i<MIX_SLOTS;i++)e->ovl.mem[i]=live->ovl.mem[i];
    memcpy(tc_mix_ram(live),buf->pool+MIX_SLOTS*OVL_SIZE,32768);
    memcpy(live,e,sizeof *live);
}

static unsigned mix_event_elapsed(unsigned verified,int64_t phase,int64_t elapsed)
{
    int64_t ends=elapsed+phase-1000000;
    if(ends<MIX_SECOND_NS)return 0;
    unsigned ticks=(unsigned)(ends/MIX_SECOND_NS);
    return ticks<verified?ticks:verified;
}
