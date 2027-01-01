// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "mix_event.h"

// P's is the retail S1C33, not the Station or Pocket Designer. Its RTC
// interrupts once per second. Pet minutes, clock minutes and repeat calls
// have independent phases. Ask the ROM which interrupt leaves the room.
#define PS_HALT_HZ 16384u
#define PS_SETTLE_NS 250000000LL
static inline bool ps_sleep_quiet(Emu *e)
{
    return !(e->lcd.disp_on && e->lcd.sleep_out) && !e->a0ram[0xdb3] &&
           !e->ioram[0xb15] && !(e->ioram[0x277]&8) && !periph_tone_hz(e);
}
static bool ps_event_ready(Emu *e)
{
    return e && e->dev.ttbr_reset==0x02400000 && !e->dev.ps_unit &&
           !e->dev.nfc_pn512 && e->pc==0x0240bccc && e->cmu.mclk_hz==PS_HALT_HZ &&
           (e->ioram[0x1904]&13)==5 && (e->ioram[0x277]&4) &&
           !(e->ioram[0x1908]&2) && !(e->ioram[0x190c]&1) && e->rtc_cyc<1000 &&
           !e->flash_state && !e->flash_autoselect &&
           e->cycles==e->last_tick && ps_sleep_quiet(e) && mix_sleep_halted(e);
}

// Round the first distance up to the first low-speed cycle at the edge.
// Later edges are exactly 16384 cycles apart. Account for that same
// fraction on return, including a press just after a second boundary.
static inline int64_t ps_first_edge(int64_t phase)
{
    return ((MIX_SECOND_NS-phase)*PS_HALT_HZ+MIX_SECOND_NS-1)/MIX_SECOND_NS;
}
static inline int64_t ps_elapsed_ns(int64_t phase,unsigned ticks)
{
    return ps_first_edge(phase)*MIX_SECOND_NS/PS_HALT_HZ+
           ((int64_t)ticks-1)*MIX_SECOND_NS+PS_SETTLE_NS;
}

// A dry run uses private RAM, an isolated pixel plane and a read-only
// cartridge. The core blocks external effects (including the live IR
// receive queue). An unfamiliar I/O write ends the preview BEFORE the
// corresponding second. Never mask an alert or replace a ROM counter.
static __attribute__((noinline)) unsigned ps_event_run(MixPreview *b,Emu *live,
                                         uint64_t gns,unsigned limit,MixStop stop)
{
    b->ticks=b->redraws=0;
    if(!limit || limit>MIX_EVENT_LIMIT || tc_mix_probe || tc_pc_hook ||
       !ps_event_ready(live) || mem_read32(live,0x02400000)!=0x024fdfe6u ||
       !periph_rtc_get(live))return 0;
    Emu *e=&b->cpu;
    memcpy(e,live,sizeof *e);
    _Static_assert(sizeof b->pool>=GRAM_H*GRAM_W*sizeof(uint16_t),"P's private display");
    e->lcd.gram=(uint16_t (*)[GRAM_W])b->pool;
    e->fw_len=0;
    e->fw_lo=UINT32_MAX;
    b->prof=tc_prof;
    uint32_t sleeps=tc_sleeps, idle=tc_idle_events;
    tc_mix_probe=e;
    unsigned done=0;
    uint64_t step=ps_first_edge(e->rtc_cyc*1000000LL+(gns%1000000));
    while(done<limit){
        if(stop && !(done&7) && stop())break;
        tc_run(e,e->cycles+step);
        if(!ps_event_ready(e))break;
        e->rtc_cyc=999;
        periph_rtc_ms(e);
        b->ticks++;
        // A quarter of one RTC period bounds the work even if a modified
        // handler never returns. Advance only fully silent HALT intervals.
        uint64_t end=e->cycles+PS_HALT_HZ/4;
        tc_run(e,end);
        if(!ps_event_ready(e) || e->cycles!=end)break;
        e->rtc_cyc=250;
        step=PS_HALT_HZ*3/4;
        done++;
    }
    tc_mix_probe=NULL;
    tc_prof=b->prof;
    tc_sleeps=sleeps;
    tc_idle_events=idle;
    return done;
}

static unsigned ps_event_apply(Emu *live,MixPreview *b,uint64_t gns,
                               unsigned verified,int64_t *remaining)
{
    int64_t phase=live->rtc_cyc*1000000LL+(gns%1000000);
    int64_t first=ps_elapsed_ns(phase,1);
    if(*remaining<first || !verified)return 0;
    unsigned n=1+(unsigned)((*remaining-first)/MIX_SECOND_NS);
    if(n>verified)n=verified;
    // Re-run from the unmodified state. The original preview may include
    // the start of a real alert, or be ahead of a physical button.
    if(ps_event_run(b,live,gns,n,NULL)!=n)return 0;
    b->cpu.lcd.gram=live->lcd.gram;
    b->cpu.fw_ptr=NULL;
    b->cpu.fw_len=0;
    b->cpu.fw_lo=UINT32_MAX;
    memcpy(live,&b->cpu,sizeof *live);
    *remaining-=ps_elapsed_ns(phase,n);
    return n;
}

// Every 1201st count, the room can redraw for nine seconds without
// signalling the owner. Keep running the full display routine, including
// its own counter reset and any real calls. Suppress only panel power.
// The worker checks the stock code hash before enabling this filter.
static bool ps_refresh_step(MixNight *n,Emu *e,uint64_t ns,bool lit,bool idle)
{
    if(!idle)goto clear;
    const uint8_t *p=e->a0ram;
    const unsigned count=p[0x145a]+256u*p[0x145b];
    if(!n->hidden && !n->armed && (lit || count!=1200))return false;
    if(p[0x12de]<2 || p[0x12de]>4 || !p[0x12ac] || !p[0x12b4] ||
       p[0x12b9] || p[0x12c4] || p[0xdb3] || e->ioram[0xb15] ||
       periph_tone_hz(e))goto clear;
    const uint8_t care=(uint8_t)(p[0x12ac]*32+p[0x12b4]);
    if(!lit && count==1200 && ps_event_ready(e)){
        *n=(MixNight){.armed=true,.stage=p[0x12de],.care=care};
        return true;
    }
    if(n->stage!=p[0x12de] || n->care!=care)goto clear;
    if(n->armed && (count==1200 || count==1201)){
        if(!lit)return true;
        if(count!=1201)goto clear;
        // DISPON precedes the short room timeout by one slow-clock
        // slice. Cover that edge only, then require the exact timeout.
        if(!p[0x1455]){
            if(!n->until_ns)n->until_ns=ns+30000000;
            if(ns<n->until_ns)return true;
        }
        if(p[0x1455]!=25)goto clear;
        n->armed=false;
        n->hidden=true;
        n->until_ns=ns+10000000000ULL;
    }
    if(n->hidden && lit && ns<n->until_ns)return true;
clear:
    *n=(MixNight){0};
    return false;
}

static inline bool ps_refresh_press(MixNight *n,uint8_t keys)
{
    // During the short timeout handshake the virtual LCD may already
    // be on. The first tap should still wake only the physical panel.
    if(!keys || (!n->hidden && !(n->armed && n->until_ns)))return false;
    *n=(MixNight){0};
    return true;
}
